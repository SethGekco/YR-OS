#include "game/game.h"

#include "winsock/winsockinterfaceclass.h"

#include "file/ramfileclass.h"
#include "game/globals.h"
#include "ipx/ipxmanagerclass.h"
#include "session/sessionclass.h"
#include "ini/iniclass.h"
#include "mix/mixfileclass.h"
#include "platform/com.h"
#include "platform/stricmp.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/pkey.h"
#include "ipx/nullmodemclass.h"
#include "movie/movie.h"
#include "movie/moviehandle.h"
#include "pending/seams_net.h"
#include "scenario/scenarioclass.h"
#include "session/wol.h"
#include "ui/progressscreenclass.h"
#include "audio/audiocontroller.h"
#include "building/buildingclass.h"
#include "command/commandclass.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "copyprotection/copyprotection.h"
#include "drawing/videomodeset.h"
#include "file/cdfileclass.h"
#include "file/filesystem.h"
#include "game/debugpages.h"
#include "game/gameclear.h"
#include "game/uicommands.h"
#include "graphics/abuffer.h"
#include "graphics/pipshapes.h"
#include "graphics/shpstruct.h"
#include "graphics/sidebarpalette.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "ini/cciniclass.h"
#include "ionblast/ionblastclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "lighting/lightconvertclass.h"
#include "particle/particleclass.h"
#include "planning/planningtokenclass.h"
#include "platform/module.h"
#include "platform/window.h"
#include "radar/radarclass.h"
#include "radar/radareventclass.h"
#include "runtime/buffer.h"
#include "sidebar/sidebarclass.h"
#include "spotlight/spotlightclass.h"
#include "tactical/tacticalclass.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "ui/loadprogressmanager.h"
#include "ui/ownerdraw.h"
#include "ui/sessionipb.h"
#include "ui/shapebuttonclass.h"
#include "ui/ui.h"
#include "unit/unitclass.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "beacon/beaconmanagerclass.h"
#include "color/colorscheme.h"
#include "event/netqueue.h"
#include "ipx/ipxaddressclass.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "runtime/fpu.h"
#include "runtime/systemtimer.h"
#include "session/framecrc.h"
#include "session/globalpackettype.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "text/convert.h"
#include "ui/netshare.h"
#include "winsock/udpinterfaceclass.h"

#include <cstdlib>
#include <cstring>
#include <ctime>

namespace Game {

// gamemd 0x48ACF0 Game::GetFloaterGravity()
double GetFloaterGravity()
{
	return static_cast<double>(RulesClass::Instance->Gravity) * 0.5;
}

// gamemd 0x48ACE0 Game::GetExplosionZAdjust(CoordStruct) (?)
int GetExplosionZAdjust(CoordStruct coords)
{
	(void)coords; // mov eax, -15; ret
	return -15;
}

// gamemd 0x544FF0 Game::AlwaysFalse() (?)
bool AlwaysFalse()
{
	return false;
}

// gamemd 0x532130 Game::PauseStub() (?)
void PauseStub()
{
}

// gamemd 0x6BEC50 Game::Exit(int) (?)
void Exit(int code)
{
	std::exit(code); // 0x7CBDDC
}

// gamemd 0x6BEC60 Game::ShutDown() (?)
void ShutDown()
{
	ShutdownState = 1; // 0xA8EDD8
	Platform_PostMessage(hWnd, 2, 0, 0); // PostMessageA 0x7E14AC: WM_DESTROY
	while (hWnd != nullptr) { // 0xB73550
		Message_Pump(); // 0x5D4D50
		if (ShutdownState != 1) {
			break;
		}
	}
	if (ActiveObjectRegistration != 0xFFFFFFFFul) { // 0x840A74
		Platform_RevokeActiveObject(ActiveObjectRegistration, nullptr); // OLEAUT32 ordinal 34
		ActiveObjectRegistration = 0xFFFFFFFFul;
	}
	Platform_CoDisconnectObject(&Application, 0); // 0x89A29C
	Platform_OleUninitialize();
	if (WWMouseClass::Instance != nullptr) { // 0x887640
		WWMouseClass::Instance->ReleaseMouse(); // slot 5
		if (WWMouseClass::Instance != nullptr) { // read again
			delete WWMouseClass::Instance; // slot 0, scalar deleting (1)
		}
	}
	WWMouseClass::Instance = nullptr;
	if (MouseShapeAllocated) { // 0xB0BCF4
		if (MouseShape != nullptr) { // 0xB0BCF0
			// The original deletes the shape as an array (delete[]) of
			// 0x24-byte objects: the dword before the block is taken for
			// their count, 0x69E500 runs on each from the last, and the
			// block four bytes early is freed. LoadWholeFileEx made it with
			// a plain operator new (no count before it), so that reads the
			// heap's own header and frees a pointer the heap never gave
			// out. Replaced by its observable intent: the block is freed.
			// The pointer is left as it is, as in the original.
			::operator delete(MouseShape);
		}
		MouseShapeAllocated = false;
	}
	Platform_PostQuitMessage(0); // 0x7E1444
	FreeNetworkInterface(); // 0x5DA720
	FreeGameData(); // 0x6BE1C0
}

// gamemd 0x5DA720 Game::FreeNetworkInterface() (?)
void FreeNetworkInterface()
{
	NetworkText[0] = 0; // 0xA8D610, a 16-bit store
	if (WinsockInterfaceClass::Instance != nullptr) { // 0x887628
		delete WinsockInterfaceClass::Instance; // slot 0 with 1
	}
	WinsockInterfaceClass::Instance = nullptr;
}

// gamemd 0x5DB6F0 Game::FreeNetworkAndPlaceholders() (?)
void FreeNetworkAndPlaceholders()
{
	NetShare::DeletePlaceholders(); // 0x5E8A20
	NetworkText[0] = 0; // 0xA8D610, a 16-bit store
	if (WinsockInterfaceClass::Instance != nullptr) { // 0x887628
		delete WinsockInterfaceClass::Instance; // slot 0 with 1
	}
	WinsockInterfaceClass::Instance = nullptr;
}

// gamemd 0x5DA6C0 Game::Network::Init()
bool Network::Init()
{
	if (IPXManagerClass::Instance.Init() == 0) { // 0xA8E9C0, 0x540A80
		return false;
	}
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode != 4 && session.HasDestNet != 0) { // +0x00, +0x23C4
		unsigned char network[4] = {};
		unsigned char node[6] = {}; // an 8-byte stack slot in the executable
		session.DestNet.Get(network, node); // +0x23C8; 0x53EDA0
		// The executable pushes the address of `network`; the callee does
		// not read its argument, so the number goes as an int here.
		int number = 0;
		std::memcpy(&number, network, sizeof number);
		IPXManagerClass::Instance.Clear_Global_Translation(number); // 0x542FC0
	}
	return true;
}

Buffer * UnusedBuffer = nullptr; // 0xA83DB8 (runtime/buffer.h)

namespace {

// One object freed as FreeGameData frees each: deleted when not null
// (through its slot 0 with 1, or its destructor and the free, as its
// class has it), the pointer cleared either way.
template<class T>
void Delete_And_Clear(T *& object)
{
	if (object != nullptr) {
		delete object;
		object = nullptr;
	}
}

// A block freed with operator delete (0x7C8B3D, no destructor run) when not
// null, the pointer cleared.
template<class T>
void Free_And_Clear(T *& block)
{
	if (block != nullptr) {
		::operator delete(block);
		block = nullptr;
	}
}

// Every archive of `vector` deleted (slot 0 with 1) from the front, each
// slot taken out after its archive (DynamicVectorClass::RemoveItem(0) in
// line, the rest moved down); the storage is kept. MixFileClass::Array and
// Array_Alt, the same code twice.
void Delete_Archives_From_Front(DynamicVectorClass<MixFileClass *> & vector)
{
	while (vector.Count > 0) {
		if (vector.Items[0] != nullptr) {
			delete vector.Items[0];
		}
		vector.RemoveItem(0);
	}
}

} // namespace

// gamemd 0x6BE1C0 Game::FreeGameData() (?)
void FreeGameData()
{
	IsActive = false; // 0xA8E9A0
	Delete_And_Clear(FileSystem::GRFXTXT_SHP);     // 0xA8F794; 0x69E500, then the free
	Delete_And_Clear(FileSystem::GRFXTXT_Convert); // 0xA8F798; slot 0
	Free_And_Clear(FileSystem::GRFXTXT_PAL);       // 0xA8F790
	SessionClass::Instance.Free_Lists(); // 0x69A1F0 on 0xA8B238
	// The first scheme destroyed (0x68C8D0) and freed until none is left:
	// its destructor takes it out of the vector. Quirk kept: a null first
	// item would loop forever (only constructed schemes are listed).
	while (ColorScheme::Array.Count != 0) { // 0xB054E0
		ColorScheme * const scheme = ColorScheme::Array.Items[0]; // 0xB054D4
		if (scheme != nullptr) {
			delete scheme;
		}
	}
	ColorScheme::Array.Clear(); // in line
	Clear_All_Objects();          // 0x534450
	SHPReference::Delete_All();   // 0x69E180
	SHPReference::Clear_All();    // 0x69E210
	MixFileClass::DestroyCache(); // 0x5B4310
	// Each movie name freed (the runtime's free: _strdup copies) and taken
	// out from the front.
	while (MovieInfo::Array.Count != 0) { // 0xABF3A0
		std::free(const_cast<char *>(MovieInfo::Array.Items[0])); // 0xABF394; 0x7C93E8
		MovieInfo::Array.RemoveItem(0); // in line
	}
	MovieInfo::Array.Clear(); // in line
	for (int i = 0; i < CommandClass::Array.Count; ++i) { // 0x87F668
		if (CommandClass::Array.Items[i] != nullptr) {
			delete CommandClass::Array.Items[i]; // slot 0
		}
	}
	CommandClass::Array.Clear(); // 0x87F658, in line
	Delete_And_Clear(CCINIClass::INI_Rules); // 0x887048; slot 0
	CCINIClass::INI_AI.Clear(nullptr, nullptr);     // 0x887128; 0x5257C0
	CCINIClass::INI_Art.Clear(nullptr, nullptr);    // 0x887180
	CCINIClass::INI_UIMD.Clear(nullptr, nullptr);   // 0x887208
	CCINIClass::INI_Unused.Clear(nullptr, nullptr); // 0x887058
	CCINIClass::INI_RA2MD.Clear(nullptr, nullptr);  // 0x8870C0
	CCINIClass::INI_RA2MD.Clear(nullptr, nullptr);  // 0x8870C0 again
	SpotlightClass::FreeCache();   // 0x5FF800
	IonBlastClass::Free_Ripples(); // 0x53D550
	Delete_And_Clear(WWMouseClass::Instance); // 0x887640; slot 0
	MapClass::Instance.DestructCells();  // 0x565B00 on 0x87F7E8
	RadarClass::Instance.FreePictures(); // 0x655A90 on 0x87F7E8
	DirectDrawWrap::DisposeOfStuff();    // 0x6BB8E0
	if (ZBuffer::Instance != nullptr) { // 0x887644
		ZBuffer::Instance->ReleaseSurface(); // 0x7BCAE0, then the free
		delete ZBuffer::Instance;
		ZBuffer::Instance = nullptr;
	}
	if (ABuffer::Instance != nullptr) { // 0x87E8A4
		ABuffer::Instance->ReleaseSurface(); // 0x410E50, then the free
		delete ABuffer::Instance;
		ABuffer::Instance = nullptr;
	}
	// The BitText pointer at 0x89C4B8 (deleted through slot 0 and cleared
	// there): the printer is an object here with nothing to free
	// (bitfont/bitfont.h).
	Delete_And_Clear(FileSystem::x_PAL);             // 0x87F6B8
	Delete_And_Clear(ParticleClass::AnimPalette);    // 0x87F6C0 (YRpp ANIM_PAL)
	Delete_And_Clear(ShapeButtonClass::PalettePal);  // 0x87F6C4 (YRpp PALETTE_PAL)
	Delete_And_Clear(FileSystem::UNITx_PAL);         // 0x87F6B4
	Delete_And_Clear(WWMouseClass::MousePalette);    // 0x87F6C8 (YRpp MOUSE_PAL)
	Delete_And_Clear(FileSystem::SIDEBAR_PAL);       // 0x87F6CC
	Delete_And_Clear(FileSystem::OBSERVER_PAL);      // 0x87F6D0
	Delete_And_Clear(FileSystem::CAMEO_PAL);         // 0x87F6B0
	Delete_And_Clear(UnitClass::TerrainPaletteConvert); // 0xB1D140; slot 0
	Delete_And_Clear(UnitClass::TerrainPaletteSurface); // 0xB1D13C; slot 0
	Delete_And_Clear(BuildingClass::CloakMask);         // 0x89DDC0; slot 0
	Free_And_Clear(BuildingClass::BuildingZShape);      // 0x89DDBC
	MapClass::Instance.FreeZoneTables(); // 0x581090 on 0x87F7E8
	for (int i = 0; i < LightConvertClass::Array.Count; ++i) { // 0x87F6A8
		if (LightConvertClass::Array.Items[i] != nullptr) {
			delete LightConvertClass::Array.Items[i]; // slot 0
		}
	}
	LightConvertClass::Array.Clear(); // 0x87F698, in line
	Delete_And_Clear(MixFileClass::THEATER_TEMPERAT);   // 0x884E08
	Delete_And_Clear(MixFileClass::THEATER_TEMPERATMD); // 0x884E0C
	Delete_And_Clear(MixFileClass::THEATER_TEM);        // 0x884E10
	Delete_And_Clear(MixFileClass::GENERIC);            // 0x884E14
	Delete_And_Clear(MixFileClass::GENERMD);            // 0x884E18
	Delete_And_Clear(MixFileClass::THEATER_ISOTEMP);    // 0x884E1C
	Delete_And_Clear(MixFileClass::THEATER_ISOTEM);     // 0x884E20
	Delete_And_Clear(MixFileClass::ISOGEN);             // 0x884E24
	Delete_And_Clear(MixFileClass::ISOGENMD);           // 0x884E28
	Free_And_Clear(IsometricTileTypeClass::ShadowShape); // 0xABC554
	for (SHPStruct *& shape : IsometricTileTypeClass::SlopeDepthShapes) { // 0xAA1060 .. 0xAA106C
		Free_And_Clear(shape);
	}
	Delete_And_Clear(UnusedSurface);           // 0x887320; slot 0
	Delete_And_Clear(MixFileClass::MOVIES02D); // 0x884E2C
	Delete_And_Clear(MixFileClass::UNKNOWN_1); // 0x884E30
	Delete_And_Clear(MixFileClass::MAIN);      // 0x884E34
	Delete_And_Clear(MixFileClass::CONQUER);   // 0x884E3C
	Delete_And_Clear(MixFileClass::CONQMD);    // 0x884E38
	Delete_And_Clear(MixFileClass::CAMEO);     // 0x884E44
	Delete_And_Clear(MixFileClass::CAMEOMD);   // 0x884E40
	Delete_Archives_From_Front(MixFileClass::Array); // 0x884D90
	Delete_And_Clear(MixFileClass::CACHE);      // 0x884E4C
	Delete_And_Clear(MixFileClass::CACHEMD);    // 0x884E48
	Delete_And_Clear(MixFileClass::LOCAL);      // 0x884E54
	Delete_And_Clear(MixFileClass::LOCALMD);    // 0x884E50
	Delete_And_Clear(MixFileClass::Neutral);    // 0x884E5C
	Delete_And_Clear(MixFileClass::NeutralMD);  // 0x884E58
	Delete_And_Clear(MixFileClass::SideUnused); // 0x884E68
	Delete_And_Clear(MixFileClass::UNKNOWN_3);  // 0x884E6C
	Delete_Archives_From_Front(MixFileClass::Array_Alt); // 0x884DC0
	Delete_And_Clear(MixFileClass::MAPS02D);   // 0x884E64
	Delete_And_Clear(MixFileClass::MAPSMD02D); // 0x884E60
	Delete_And_Clear(MixFileClass::MULTI);     // 0x884DDC
	Delete_And_Clear(MixFileClass::MULTIMD);   // 0x884DD8
	Delete_And_Clear(MixFileClass::SideC);     // 0x884E74
	Delete_And_Clear(MixFileClass::SideCMD);   // 0x884E70
	Delete_And_Clear(MixFileClass::SideNC);    // 0x884E78
	Delete_And_Clear(MixFileClass::RA2);       // 0x884DFC
	Delete_And_Clear(MixFileClass::RA2MD);     // 0x884DF8
	Delete_And_Clear(MixFileClass::LANGUAGE);  // 0x884E00
	Delete_And_Clear(MixFileClass::LANGMD);    // 0x884E04
	Delete_And_Clear(TacticalClass::Instance); // 0x887324; slot 8 with 1
	RadarEventClass::FreeAll();                  // 0x65FD50
	TabClass::Instance.TabClass::DisposeOfArt(); // 0x6D0270 on 0x87F7E8
	PaletteSchemeTable::Destroy();               // 0x626FF0
	DebugPages::Destroy();                       // 0x5BC300
	FileSystem::Free_Pip_Shapes();               // 0x5F77F0
	FreeDataStub();                              // 0x60D440
	PlanningTokenClass::Clear_All();             // through the jump at 0x6370A0
	OwnerDraw::ReleaseAllArt();                  // 0x72AC40
	DeleteCommandSelection();                    // 0x730970
	LoadProgressManager::Delete_Instance();      // 0x552AA0 (ECX whatever is left there: not read)
	MapClass::FreeMouseShape();                  // 0x5BE940
	FreeNetworkAndPlaceholders();                // 0x5DB6F0
	VocClass::DeleteAll();                       // 0x7513F0
	VoxClass::DeleteAll();                       // 0x7531A0
	CDFileClass::ClearSearchPaths();             // 0x47ADC0
	Free_And_Clear(InputManagerClass::Instance); // 0x87F770; no destructor run
	FreeNetworkInterface();                      // 0x5DA720
	Delete_And_Clear(UnusedBuffer);              // 0xA83DB8; 0x43AE50, then the free
	Delete_And_Clear(RulesClass::Instance);      // 0x8871E0; 0x667A30, then the free
	// The scenario's destructor is inlined: its three vectors (+0x350C,
	// +0x34F0, then +0x34D4) give up their storage, then the free. The
	// members' destructors do that here.
	Delete_And_Clear(ScenarioClass::Instance); // 0xA8B230
	for (int i = 0; i < COMClasses.Count; ++i) { // 0xB0BC98
		Platform_CoRevokeClassObject(COMClasses.Items[i]); // 0xB0BC8C; 0x7E15CC
	}
	COMClasses.Clear(); // 0xB0BC88, in line
	Platform_RevokeActiveObject(ApplicationRegistration, nullptr); // 0xB0BCEC; OLEAUT32 ordinal 34, unchecked
	if (UI::ResourceModule != nullptr) { // 0x89F974
		Platform::Free_Library(UI::ResourceModule); // 0x7E1224; the pointer is kept
	}
	if (AutoPlayMutex != nullptr) { // 0xB0BCE8
		Platform::Close_Handle(AutoPlayMutex); // 0x7E11E0
		AutoPlayMutex = nullptr;
	}
	if (AppMutex != nullptr) { // 0xB0BCE4
		Platform::Close_Handle(AppMutex);
		AppMutex = nullptr;
	}
	SessionIpb::Take_Down();      // 0x53E1D0
	ThemeClass::Instance.Clear(); // 0x720770 on 0xA83D10
	::Audio::ShutDown();          // 0x406D40
	StringTable::Unload();        // 0x734D30
	::CopyProtection::ShutDown(); // 0x49F8B0
	WWMouseClass::StopMouseThread(); // a jump to 0x7B86B0
}

// gamemd 0x60D440 Game::FreeDataStub() (?)
void FreeDataStub()
{
}

namespace {

// The scenario's byte +0x3598 (YRpp ScenarioClass::unknown_3598, a DWORD
// whose low byte the callers test): set while a modem game's loading
// screen is up.
bool ScenarioShowsProgress(ScenarioClass const * scenario)
{
	return static_cast<unsigned char>(scenario->unknown_3598) != 0; // +0x3598
}

// The modem part of CallBack and Service_Modem_Progress: the null-modem
// connection serviced and, while the loading screen is up, its waiting
// messages read (0x48D0E0 .. 0x48D15F and 0x48CFF5 .. 0x48D070, the same
// code twice).
void Read_Modem_Progress()
{
	NullModemClass::Instance.Service(); // 0xA8EA70; 0x5F1C60
	if (!ScenarioShowsProgress(ScenarioClass::Instance)) { // 0xA8B230
		return;
	}
	// The message buffer at esp+4 (0xFC bytes up to the frame's end) and
	// its length at esp+0.
	unsigned char message[0xFC] = {};
	int length = 0;
	while (NullModemClass::Instance.Get_Message(message, &length) > 0) { // 0x5F1C30
		int kind = 0;
		std::memcpy(&kind, message, sizeof kind);
		if (kind == 0x6C && message[0x18] != SessionClass::Instance.unknown_28F8) { // +0x28F8, an int compared
			int percent = 0;
			std::memcpy(&percent, message + 0x19, sizeof percent); // fild of the unaligned int at +0x19
			ProgressScreenClass::Instance.SetPlayerProgress(1, static_cast<double>(percent), -1, -1); // 0xAC4F58; 0x643C50
		}
	}
}

} // namespace

// gamemd 0x48D080 Game::CallBack()
void CallBack()
{
	Audio::Service(); // 0x406F70
	if (InGameMovies.Count > 0 && InGameMovies.Items[0] != nullptr) { // 0xB45B68, 0xB45B5C
		InGameMovies.Items[0]->Waiting(); // slot 2; the answer dropped
	}
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode == 3 || session.GameMode == 4) {
		Service_Global_Channel(); // 0x48D1E0
	}
	if (session.GameMode == 1) { // read again
		if ((session.ModemFlags & 1) == 0) { // +0x2880, 0xA8DAB8
			return;
		}
		Read_Modem_Progress();
	} else if (session.GameMode == 2) {
		Read_Modem_Progress();
	}
	if (session.GameMode == 4 && !WOL::PumpHeld) { // 0xB77DC2
		// The C runtime's time (0x7CA67F): seconds since 1970, a 32-bit
		// value in the executable.
		if (static_cast<int>(std::time(nullptr)) != WOL::LastPumpTime) { // 0x89E9B0
			if (WOL::Chat != nullptr && WOL::ChatHeld == 0) { // 0xAC116C, 0xB77DCC
				WOL::Chat->PumpMessages(); // slot 3
			}
			if (WOL::NetUtil != nullptr) { // 0xAC1170
				WOL::NetUtil->PumpMessages(); // slot 7
			}
			WOL::LastPumpTime = static_cast<int>(std::time(nullptr)); // asked again
		}
	}
}

// gamemd 0x48D1D0 Game::CallBack_False() (?)
bool CallBack_False()
{
	CallBack();
	return false;
}

// gamemd 0x48CFD0 Game::Service_Modem_Progress() (?)
void Service_Modem_Progress()
{
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode == 2 || (session.ModemFlags & 1) != 0) { // +0x2880
		Read_Modem_Progress();
	}
}

// gamemd 0x48DB70 PortProbeTimer exit routine (?)
// (registered on first use by Service_Global_Channel; a lone `ret`)
CDTimerClass PortProbeTimer;     // 0x89E920
bool PortProbeTimerMade = false; // bit 0 of 0x89E950

namespace {

// The probe period (the word at 0x81D4E4): 1,200 system clock ticks.
int const PortProbePeriod = 1200;

// A node's address as the IPX code takes it (its sockaddr bytes, +0x28).
IPXAddressClass & Node_Address(NodeNameType * node)
{
	return *reinterpret_cast<IPXAddressClass *>(node->Address);
}

// The player row whose node has the name of `node`: the two names
// narrowed (WideToCharRing 0x7350C0, the row's first) and compared without
// case (_stricmp 0x7C8D20), the rows from the first; -1 for none. An
// empty row (null) is narrowed to null (its Name is at +0) and compared;
// FIX GameRowOfNodeNullRow (see Service_Global_Channel) passes it over.
int Row_Of_Node(NodeNameType const * node)
{
	for (int row = 0; row < 8; ++row) {
		NodeNameType const * const held = SessionClass::Instance.PlayerRowNodes[row]; // 0xA8DA90
		if constexpr (Fixes::Enabled) {
			// FIX GameRowOfNodeNullRow (see Service_Global_Channel)
			if (held == nullptr) {
				continue;
			}
		}
		// The row's Name (+0x00): a null row's is null.
		WideChar const * const heldText = held == nullptr ? nullptr : held->Name;
		char const * const heldName = WideToCharRing(heldText); // null for null
		if (Platform_Stricmp(heldName, WideToCharRing(node->Name)) == 0) {
			return row;
		}
	}
	return -1;
}

// Whether the node is the sender's: the same computer as the packet's
// sender (IPXAddressClass::IsSameNode 0x53EF30) and the same name without
// case (the node's narrowed).
bool Is_Sender(NodeNameType * node)
{
	SessionClass & session = SessionClass::Instance;
	return Node_Address(node).IsSameNode(session.GlobalReceiveAddress) // 0xA8D804
		&& Platform_Stricmp(WideToCharRing(node->Name), session.GlobalReceivePacket.Name) == 0; // 0xA8D63C
}

// A chat's or a taunt's checks: with the session's unknown_23D5 set the
// packet's CRC (`crc`) must be Game::NetworkText's (Name_CRC 0x5DAC00);
// through the route server its channels (the byte at +0x2F) must include
// the first node's house's (OwnerTalkClass::GetChannel 0x663D60).
bool Takes_Chat(unsigned crc)
{
	SessionClass & session = SessionClass::Instance;
	if (session.unknown_23D5 && crc != Name_CRC(NetworkText)) { // 0xA8D60D; 0xA8D610
		return false;
	}
	if (Network::UseRouteServer) { // 0xA8DBA0
		char const channel = OwnerTalkClass::Instance.GetChannel(NodeNameType::Array.Items[0]->HouseIndex); // 0xB052D0; +0x6F
		if ((session.GlobalReceivePacket.ChatMask & static_cast<unsigned char>(channel)) == 0) { // 0xA8D667
			return false;
		}
	}
	return true;
}

// The bytes of the received packet at `offset`.
unsigned char const * Packet_Bytes(int offset)
{
	return reinterpret_cast<unsigned char const *>(&SessionClass::Instance.GlobalReceivePacket) + offset;
}

int Packet_Int(int offset)
{
	int value = 0;
	std::memcpy(&value, Packet_Bytes(offset), sizeof value);
	return value;
}

int Packet_Signed_Byte(int offset)
{
	return static_cast<signed char>(*Packet_Bytes(offset)); // movsx
}

// The port probes (NET_PORT_PROBE) of an internet game: see
// Service_Global_Channel in game.h. The debug prints ("Sending
// NET_PORT_PROBE packets in Call_Back", "Sending to %s", "No PORT_PROBE
// from %s in the last 40 seconds", "Sending to %s on mangled port from
// pserver") are compiled out.
void Send_Port_Probes()
{
	SessionClass & session = SessionClass::Instance;
	IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
	// The packet: 0x5B bytes on the stack, zeroed (rep stosd 0x16, a word
	// and a byte).
	unsigned char packet[0x5B] = {};
	int const command = 0x29;
	std::memcpy(packet, &command, sizeof command);
	// WideToCharString (0x735090) with no limit (-1) in the original; at
	// most 86 characters here, the room the packet has (a node's name is
	// twenty).
	WideToCharString(reinterpret_cast<char *>(packet + 4), NodeNameType::Array.Items[0]->Name, 0x5B - 4 - 1);
	NetQueue::Route_Off_Online(); // 0x646D70
	// The count is read again each round; nodes past the eighth have no
	// Ports entry and the executable reads on past the table (FIX
	// GameProbeSendPortsBound, see Service_Global_Channel, passes them
	// over).
	unsigned short const * const ports = session.Ports; // 0xA8E2B2, 8 entries
	for (int i = 1; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
		if constexpr (Fixes::Enabled) {
			// FIX GameProbeSendPortsBound (see Service_Global_Channel)
			if (i >= 8) {
				break;
			}
		}
		unsigned short const port = ports[i]; // unchecked
		if (port == 0) {
			continue;
		}
		ipx.Send_Global_Message(packet, 0x5B, 0, &Node_Address(NodeNameType::Array.Items[i]), port, 0); // 0x5410F0
		Message_Pump(); // 0x5D4D50
		ipx.Service(); // 0x541820
		NodeNameType * const node = NodeNameType::Array.Items[i]; // read again
		int const row = Row_Of_Node(node);
		if (row < 0) {
			continue;
		}
		if (TickStopwatch::Instance.Value() - session.PortProbeTimes[row] <= 0x960) { // 0x887338; 0xA8E284
			continue;
		}
		unsigned short mangled = 0;
		std::memcpy(&mangled, &node->unknown_byte_83, sizeof mangled); // +0x83, a word
		if (mangled != port && mangled >= 0x400) {
			ipx.Send_Global_Message(packet, 0x5B, 0, &Node_Address(node), mangled, 0);
		}
	}
	// Up to 120 ticks while the global channel has packets to send.
	CDTimerClass wait;
	wait.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	wait.TimeLeft = 0x78;
	while (ipx.Global_Num_Send() > 0) { // 0x5422D0
		if (wait.GetSystemTimeLeft() <= 0) { // in line
			break;
		}
		Message_Pump();
		ipx.Service();
	}
	PortProbeTimer.StartTime = static_cast<int>(SystemTimer::GetTime());
	PortProbeTimer.TimeLeft = PortProbePeriod;
	session.unknown_306C = false; // 0xA8E2A4
	ipx.Global_Route_On(); // 0x543090
}

// A NET_PORT_PROBE come in (command 0x29): see Service_Global_Channel in
// game.h. The prints ("Got NET_PORT_PROBE packet from %s - port = %d",
// "Strange port number in PORT_PROBE packet", "Adjusting port number for
// player %s from %d to %d") are compiled out.
void Take_Port_Probe()
{
	SessionClass & session = SessionClass::Instance;
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // read again each round
		NodeNameType * const node = NodeNameType::Array.Items[i];
		if (!Is_Sender(node)) {
			continue;
		}
		int const row = Row_Of_Node(node);
		if (row >= 0) {
			session.PortProbeTimes[row] = TickStopwatch::Instance.Value(); // 0xA8E284; 0x887338
		}
		// The sender's port: the first word of its address.
		unsigned short port = 0;
		std::memcpy(&port, &session.GlobalReceiveAddress, sizeof port); // 0xA8D804
		unsigned short nodePort = 0;
		std::memcpy(&nodePort, &Node_Address(node), sizeof nodePort); // +0x28
		// A node past the eighth has no Ports entry: the executable reads
		// and writes on past the table (FIX GameProbeTakePortsBound, see
		// Service_Global_Channel, leaves it as it is).
		if constexpr (Fixes::Enabled) {
			// FIX GameProbeTakePortsBound (see Service_Global_Channel)
			if (i >= 8) {
				continue;
			}
		}
		unsigned short * const ports = session.Ports; // 0xA8E2B2, 8 entries
		if (port == nodePort && port == ports[i]) { // unchecked
			continue;
		}
		if (port == 0) {
			port = 1234; // 0x4D2
		}
		ports[i] = port; // unchecked
		Node_Address(node).SetPort(port); // 0x53F200
	}
}

// A NET_PORT_UNREACHABLE come in (command 0x2F; its print "Got
// NET_PORT_UNREACHABLE message from %s" is compiled out): in an internet
// game with a network interface, the sender's address by its name
// (OwnerTalkClass::Address_Of 0x6642A0, then IPXAddressClass::Get
// 0x53ED60) marked unreachable (the interface's slot 30 with the node's
// first four bytes and the port). The executable calls slot 30 of
// whatever interface is there (one that is not the UDP one has no slot
// 30); FIX GameUnreachableNotUdp (see Service_Global_Channel) leaves such
// an interface alone.
void Take_Port_Unreachable()
{
	if (SessionClass::Instance.GameMode != 4 || WinsockInterfaceClass::Instance == nullptr) { // 0x887628
		return;
	}
	IPXAddressClass const * const address
		= OwnerTalkClass::Instance.Address_Of(SessionClass::Instance.GlobalReceivePacket.Name); // 0xB052D0
	unsigned char network[4] = {};
	unsigned char node[8] = {}; // six written, eight on the stack
	unsigned short port = 0;
	address->Get(network, node, &port);
	// Unchecked: an interface that is not the UDP one is called as one.
	auto * udp = static_cast<UDPInterfaceClass *>(WinsockInterfaceClass::Instance);
	if constexpr (Fixes::Enabled) {
		// FIX GameUnreachableNotUdp (see Service_Global_Channel)
		udp = dynamic_cast<UDPInterfaceClass *>(WinsockInterfaceClass::Instance);
		if (udp == nullptr) {
			return;
		}
	}
	unsigned internet = 0;
	std::memcpy(&internet, node, sizeof internet);
	udp->Mark_Unreachable(&internet, port); // slot 30 (+0x78)
}

// A chat come in (command 0xC): see Service_Global_Channel in game.h.
void Take_Chat()
{
	SessionClass & session = SessionClass::Instance;
	GlobalPacketType const & packet = session.GlobalReceivePacket;
	if (!Takes_Chat(packet.NameCRC)) { // 0xA8D74C
		return;
	}
	WideChar const * const name = CharToWideRing(packet.Name); // 0x735120
	// MessageDelay x 900 (0x7E27F8), chopped (_ftol 0x7C5F00).
	int const timeout = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0)); // +0x14C0
	MessageListClass::Instance.AddMessage(name, packet.Color, packet.Message, PlayerColorToColorScheme(packet.Color),
		0x4046, timeout, false); // 0xA8BC60; 0x5D3BA0; 0x69A310
	VocClass::PlayGlobal(RulesClass::Instance->IncomingMessage, 0x2000, 1.0f, nullptr); // +0x6AC; 0x750920
	MapClass::Instance.RedrawSidebar(2); // 0x87F7E8; 0x4F42F0
	// wcscpy (0x7CA489) of the text; bounded by both buffers here.
	std::size_t n = 0;
	std::size_t const room = sizeof(session.LastMessage) / sizeof(WideChar);
	std::size_t const length = sizeof(packet.Message) / sizeof(WideChar);
	while (n + 1 < room && n < length && packet.Message[n] != 0) {
		session.LastMessage[n] = packet.Message[n];
		++n;
	}
	session.LastMessage[n] = 0; // 0xA8D112
}

// A beacon's text (command 0x22): the text at +0x31 (unaligned; up to
// its terminator within the packet, copied out here), the house the byte
// at +0x30, the slot the byte at +0x2F; not sent on.
void Take_Beacon_Text()
{
	int const room = (static_cast<int>(sizeof(GlobalPacketType)) - 0x31) / 2;
	WideChar text[(sizeof(GlobalPacketType) - 0x31) / 2 + 1] = {};
	for (int i = 0; i < room; ++i) {
		std::memcpy(&text[i], Packet_Bytes(0x31 + i * 2), sizeof(WideChar));
		if (text[i] == 0) {
			break;
		}
	}
	BeaconManagerClass::Instance.SetBeaconText(text, Packet_Signed_Byte(0x30), Packet_Signed_Byte(0x2F), false); // 0x89C3B0; 0x431450
}

} // namespace

// gamemd 0x48D1E0 Game::Service_Global_Channel() (?)
void Service_Global_Channel()
{
	if (!PortProbeTimerMade) { // bit 0 of 0x89E950
		PortProbeTimerMade = true;
		PortProbeTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
		PortProbeTimer.TimeLeft = PortProbePeriod; // 0x81D4E4
		// atexit (0x7C978A) of the destructor 0x48DB70: nothing to undo.
	}
	Message_Pump(); // 0x5D4D50
	IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
	ipx.Service(); // 0x541820
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode == 4) {
		if (session.InLobby) { // 0xA8D60E
			return;
		}
		if ((PortProbeTimer.GetSystemTimeLeft() == 0 || session.unknown_306C) // in line; 0xA8E2A4
			&& NodeNameType::Array.Count != 0) { // 0xA8DA84
			Message_Pump();
			ipx.Service();
			if (ipx.Global_Num_Send() == 0) { // 0x5422D0
				// FIX GameRowOfNodeNullRow: the executable narrows an empty player row (null) to null and compares it by name (_stricmp through null) when it looks for a node's row; this passes an empty row over.
				// FIX GameProbeSendPortsBound: the executable reads the Ports entry of nodes past the eighth on past the table; this passes those nodes over.
				Send_Port_Probes();
			}
		}
	}
	if (session.InLobby) {
		return;
	}
	GlobalPacketType & packet = session.GlobalReceivePacket; // 0xA8D638
	while (ipx.Get_Global_Message(&packet, &session.GlobalReceiveLength, &session.GlobalReceiveAddress,
			   &session.GlobalReceiveProductID) != 0) { // 0x541370; 0xA8D800, 0xA8D804, 0xA8D810
		if (session.GlobalReceiveProductID == 0xAA04) {
			switch (packet.Command) { // a jump table over 10 .. 0x2F
			case 10:
				// The count is read again each round.
				for (int i = 0; i < ipx.Num_Connections(); ++i) { // 0x540F90
					int const id = ipx.Connection_ID(i); // 0x540FA0
					if (session.GlobalReceiveAddress == *ipx.Connection_Address(id)) { // 0x541000; 0x53EE70
						SessionClass::Destroy_Connection(id, 0); // 0x5DA750
					}
				}
				break;
			case 0xC:
				Take_Chat();
				break;
			case 0xF:
				// "Processing NET_PROGRESS_REPORT" is compiled out.
				for (int i = 0; i < NodeNameType::Array.Count; ++i) {
					if (Is_Sender(NodeNameType::Array.Items[i])) {
						ProgressScreenClass::Instance.SetPlayerProgress(i, static_cast<double>(Packet_Int(0x2F)), -1,
							-1); // 0xAC4F58; 0x643C50
						break;
					}
				}
				break;
			case 0x10:
			case 0x13:
				break;
			case 0x1C:
				NetQueue::Keep_Packet(&packet); // 0x64AC90
				break;
			case 0x1D: {
				unsigned crc = 0;
				std::memcpy(&crc, Packet_Bytes(0x35), sizeof crc); // 0xA8D66D
				if (Takes_Chat(crc)
					&& ((session.LANTaunts && session.GameMode == 3) || (session.WOLTaunts && session.GameMode == 4))) { // 0xA8D110, 0xA8D111
					VoxClass::PlayTaunt(*Packet_Bytes(0x30)); // 0x752B70, the byte in CL
				}
				break;
			}
			case 0x20: {
				CoordStruct coords;
				coords.X = Packet_Int(0x2F);
				coords.Y = Packet_Int(0x33);
				coords.Z = Packet_Int(0x37);
				BeaconManagerClass::Instance.PlaceBeacon(Packet_Signed_Byte(0x3C), coords, Packet_Signed_Byte(0x3B)); // 0x430BA0
				break;
			}
			case 0x21:
				BeaconManagerClass::Instance.DeleteBeacon(Packet_Signed_Byte(0x3C), Packet_Signed_Byte(0x3B)); // 0x4311C0
				break;
			case 0x22:
				Take_Beacon_Text();
				break;
			case 0x27:
				// NET_IM_STILL_HERE (its print, with the connection's name
				// 0x540FC0, is compiled out).
				if (session.GameMode == 4 && Network::UseRouteServer) { // 0xA8DBA0
					for (int i = 0; i < ipx.Num_Connections(); ++i) {
						if (ipx.Connection_ID(i) == Packet_Int(0x2F)) { // 0xA8D667
							bool mark = true; // the executable marks any index
							if constexpr (Fixes::Enabled) {
								// FIX GameStillHereSlotBound: the executable marks the connection's index in NetQueue's seven timing records unchecked (one past the seventh writes on past the table); this marks nothing for such an index.
								mark = i < 7;
							}
							if (mark) {
								NetQueue::Mark_Heard(i); // 0x646DF0
							}
							break;
						}
					}
				}
				break;
			case 0x29:
				// FIX GameProbeTakePortsBound: the executable reads and writes the Ports entry of a node past the eighth on past the table; this leaves such a node as it is.
				// FIX GameRowOfNodeNullRow (as above)
				Take_Port_Probe();
				break;
			case 0x2F:
				// FIX GameUnreachableNotUdp: the executable calls slot 30 (+0x78) of the network interface whatever it is, past the vtable of one that is not the UDP one; C++ cannot reproduce that call (the default calls it as a UDP interface); this leaves such an interface alone.
				Take_Port_Unreachable();
				break;
			default:
				NetShare::Answer_Query(&packet, &session.GlobalReceiveAddress); // 0x5DFE00
				break;
			}
		}
		Message_Pump();
		ipx.Service();
	}
}

// No marker: a stretch of WinMain (see game.h).
void InitEncryptionKeys()
{
	// The key text at 0x7E1A80; the RAMFileClass is given its strlen.
	static char text[] = "[PublicKey]\n1=AihRvNoIbTn85FZRYNZRcT+i6KpU+maCsEqr3Q5q+LDB5tH7Tz2qQ38V\n\n";
	RAMFileClass file(text, static_cast<int>(std::strlen(text)));
	INIClass ini;
	ini.Load(file, false);
	MixFileClass::ArchiveKey = ini.GetPKey(true); // 0x81 dwords copied
	// The INIClass, then the RAMFileClass, die here.
}

} // namespace Game

// gamemd 0x4093B0 Game::AudioGetTime()
unsigned long long Game::AudioGetTime()
{
	// A 64-bit result (edx:eax) from the installed clock; nothing installed
	// answers 0.
	if (AudioGetTimeCallback != nullptr) {
		return AudioGetTimeCallback();
	}
	return 0;
}

#include "platform/cpu.h"

#include <cstring>

// gamemd 0x4E6150 Game::IdentifyProcessor(int *, bool *, char *, int) (?)
void Game::IdentifyProcessor(int * family, bool * hasMMX, char * vendor, int size)
{
	*hasMMX = CPU::DetectMMX();
	CPU::DetectCMOV();
	*family = static_cast<signed char>(CPU::Family); // movsx
	if (vendor != nullptr) {
		std::strncpy(vendor, CPU::Vendor, static_cast<std::size_t>(size));
	}
}

// gamemd 0x4E6190 Game::Processor_Kind() (?)
int Game::Processor_Kind()
{
	CPU::DetectMMX();  // 0x7C5F3D
	CPU::DetectCMOV(); // 0x7C5FFF
	int const family = static_cast<signed char>(CPU::Family); // 0x84E863, movsx
	char vendor[0x40];
	std::strncpy(vendor, CPU::Vendor, sizeof(vendor)); // 0x7C91D0; 0x84E865
	if (family == 0 || CPU::Model == 0) { // 0x84E864
		return -1;
	}
	if (Platform_Stricmp(vendor, "AuthenticAMD") == 0) { // 0x7C8D20; 0x822CD8
		return 7;
	}
	if (Platform_Stricmp(vendor, "CyrixInstead") == 0) { // 0x822CC8
		return 8;
	}
	switch (family) {
	case 4:
		return 0;
	case 5:
		return 1;
	case 6:
		break;
	default:
		return 6;
	}
	switch (static_cast<signed char>(CPU::Model)) { // movsx; the table at 0x4E6284
	case 3:
	case 5:
		return 3;
	case 6:
		return 5;
	case 7:
	case 8:
	case 10:
		return 4;
	default:
		return 2;
	}
}

// gamemd 0x4E62B0 Game::Processor_Name() (?)
char const * Game::Processor_Name()
{
	static char const * const names[9] = {"486", "Pentium", "Pentium Pro", "Pentium II", "Pentium III", "Celeron",
		"Pentium 4", "AMD", "Cyrix"}; // 0x822C54
	int const kind = Processor_Kind();
	if (kind > -1 && kind < 9) {
		return names[kind];
	}
	return "Unknown"; // 0x822CE8
}
