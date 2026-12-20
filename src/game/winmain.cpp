// The program's start (System::WinMain 0x6BB9A0, Startup.CPP; wave 23a,
// foundation) and the small pieces only it calls.
#include "game/winmain.h"

#include "library/beta4.h"
#include "library/delta2.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "library/performancegpu.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "audio/audiocontroller.h"
#include "cddrive/cddrivemanagerclass.h"
#include "convert/colorscheme.h"
#include "copyprotection/copyprotection.h"
#include "display/displayclass.h"
#include "drawing/direct3d.h"
#include "drawing/videomodeset.h"
#include "event/eventclass.h"
#include "file/cdfileclass.h"
#include "file/rawfileclass.h"
#include "game/debugpages.h"
#include "game/dllversion.h"
#include "game/exceptiondump.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/init.h"
#include "game/tiberiansunclassfactory.h"
#include "game/uicommands.h"
#include "game/videomode.h"
#include "graphics/abuffer.h"
#include "graphics/pipshapes.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "ini/cciniclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "map/mapclass.h"
#include "mix/mixfileclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "planning/planningtokenclass.h"
#include "platform/com.h"
#include "platform/crashprobe.h"
#include "platform/module.h"
#include "platform/systemcall.h"
#include "platform/osversion.h"
#include "platform/sleep.h"
#include "platform/storage.h"
#include "platform/systeminfo.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "radar/radareventclass.h"
#include "runtime/blowstraw.h"
#include "runtime/classfactories.h"
#include "runtime/gamenew.h"
#include "saveload/classids.h"
#include "session/sessionclass.h"
#include "shell/mainwindow.h"
#include "shell/msengine.h"
#include "sidebar/sidebarclass.h"
#include "text/stringtable.h"
#include "text/strtrim.h"
#include "theme/themeclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/loadprogressmanager.h"
#include "ui/ownerdraw.h"
#include "ui/sessionipb.h"
#include "ui/wolapioptions.h"
#include "ui/wwmouseclass.h"

#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <new>

// The class objects' members are instantiated once, in
// runtime/classfactories.cpp; WinMain only makes and registers them.
class AircraftClass;
class AircraftTypeClass;
class AirstrikeClass;
class AITriggerTypeClass;
class AlphaShapeClass;
class AnimClass;
class AnimTypeClass;
class BombClass;
class BuildingClass;
class BuildingLightClass;
class BuildingTypeClass;
class BulletClass;
class BulletTypeClass;
class CampaignClass;
class CaptureManagerClass;
class CellClass;
class CStreamClass;
class DiskLaserClass;
class DriveLocomotionClass;
class DropPodLocomotionClass;
class EMPulseClass;
class FactoryClass;
class FlyLocomotionClass;
class FoggedObjectClass;
class HouseClass;
class HouseTypeClass;
class HoverLocomotionClass;
class InfantryClass;
class InfantryTypeClass;
class IsometricTileTypeClass;
class JumpjetLocomotionClass;
class LightSourceClass;
class MechLocomotionClass;
class NeuronClass;
class OverlayTypeClass;
class ParasiteClass;
class ParticleClass;
class ParticleSystemClass;
class ParticleSystemTypeClass;
class ParticleTypeClass;
class RadSiteClass;
class RocketLocomotionClass;
class ScriptClass;
class ScriptTypeClass;
class ShipLocomotionClass;
class SideClass;
class SlaveManagerClass;
class SmudgeTypeClass;
class SpawnManagerClass;
class SuperClass;
class SuperWeaponTypeClass;
class TacticalClass;
class TActionClass;
class TagClass;
class TagTypeClass;
class TaskForceClass;
class TeamClass;
class TeamTypeClass;
class TeleportLocomotionClass;
class TemporalClass;
class TerrainClass;
class TerrainTypeClass;
class TEventClass;
class TiberiumClass;
class TriggerClass;
class TriggerTypeClass;
class TubeClass;
class TunnelLocomotionClass;
class UnitClass;
class UnitTypeClass;
class VoxelAnimClass;
class VoxelAnimTypeClass;
class WalkLocomotionClass;
class WarheadTypeClass;
class WaveClass;
class WaypointPathClass;
class WeaponTypeClass;
extern template class TClassFactory<CStreamClass>;
extern template class TClassFactory<WaveClass>;
extern template class TClassFactory<TerrainTypeClass>;
extern template class TClassFactory<TerrainClass>;
extern template class TClassFactory<SuperWeaponTypeClass>;
extern template class TClassFactory<SuperClass>;
extern template class TClassFactory<TacticalClass>;
extern template class TClassFactory<CellClass>;
extern template class TClassFactory<EMPulseClass>;
extern template class TClassFactory<LightSourceClass>;
extern template class TClassFactory<SideClass>;
extern template class TClassFactory<TiberiumClass>;
extern template class TClassFactory<TubeClass>;
extern template class TClassFactory<CampaignClass>;
extern template class TClassFactory<BuildingLightClass>;
extern template class TClassFactory<WaypointPathClass>;
extern template class TClassFactory<TemporalClass>;
extern template class TClassFactory<AirstrikeClass>;
extern template class TClassFactory<SpawnManagerClass>;
extern template class TClassFactory<SlaveManagerClass>;
extern template class TClassFactory<CaptureManagerClass>;
extern template class TClassFactory<DiskLaserClass>;
extern template class TClassFactory<ParasiteClass>;
extern template class TClassFactory<BombClass>;
extern template class TClassFactory<RadSiteClass>;
extern template class TClassFactory<TEventClass>;
extern template class TClassFactory<VoxelAnimTypeClass>;
extern template class TClassFactory<VoxelAnimClass>;
extern template class TClassFactory<TActionClass>;
extern template class TClassFactory<TriggerClass>;
extern template class TClassFactory<TriggerTypeClass>;
extern template class TClassFactory<ScriptClass>;
extern template class TClassFactory<ScriptTypeClass>;
extern template class TClassFactory<TagClass>;
extern template class TClassFactory<TagTypeClass>;
extern template class TClassFactory<TeamClass>;
extern template class TClassFactory<TeamTypeClass>;
extern template class TClassFactory<TaskForceClass>;
extern template class TClassFactory<UnitTypeClass>;
extern template class TClassFactory<BuildingTypeClass>;
extern template class TClassFactory<AircraftTypeClass>;
extern template class TClassFactory<InfantryTypeClass>;
extern template class TClassFactory<BulletTypeClass>;
extern template class TClassFactory<IsometricTileTypeClass>;
extern template class TClassFactory<OverlayTypeClass>;
extern template class TClassFactory<SmudgeTypeClass>;
extern template class TClassFactory<UnitClass>;
extern template class TClassFactory<BuildingClass>;
extern template class TClassFactory<AircraftClass>;
extern template class TClassFactory<InfantryClass>;
extern template class TClassFactory<AnimClass>;
extern template class TClassFactory<AnimTypeClass>;
extern template class TClassFactory<HouseTypeClass>;
extern template class TClassFactory<HouseClass>;
extern template class TClassFactory<DriveLocomotionClass>;
extern template class TClassFactory<JumpjetLocomotionClass>;
extern template class TClassFactory<HoverLocomotionClass>;
extern template class TClassFactory<RocketLocomotionClass>;
extern template class TClassFactory<TunnelLocomotionClass>;
extern template class TClassFactory<WalkLocomotionClass>;
extern template class TClassFactory<DropPodLocomotionClass>;
extern template class TClassFactory<FlyLocomotionClass>;
extern template class TClassFactory<TeleportLocomotionClass>;
extern template class TClassFactory<MechLocomotionClass>;
extern template class TClassFactory<ShipLocomotionClass>;
extern template class TClassFactory<BulletClass>;
extern template class TClassFactory<FactoryClass>;
extern template class TClassFactory<WarheadTypeClass>;
extern template class TClassFactory<WeaponTypeClass>;
extern template class TClassFactory<ParticleClass>;
extern template class TClassFactory<ParticleTypeClass>;
extern template class TClassFactory<ParticleSystemClass>;
extern template class TClassFactory<ParticleSystemTypeClass>;
extern template class TClassFactory<AITriggerTypeClass>;
extern template class TClassFactory<NeuronClass>;
extern template class TClassFactory<FoggedObjectClass>;
extern template class TClassFactory<AlphaShapeClass>;

namespace {

// "D:\ra2mdpost\Startup.CPP" (0x840E0C), the string loads' file name.
char const StartupFile[] = "D:\\ra2mdpost\\Startup.CPP";

// The table at 0x7F3710 (one entry up to 0x7F3718): the class a system
// DLL provides and the DLL that registers it.
struct DllClass
{
	ClassID const * Id;
	char const * Dll;
};

DllClass const DllClasses[] = {
	{&BlowfishEngine::CLSID_Blowfish, "blowfish.dll"}, // 0x7E9500; 0x840A78
};

// Not a game function: swprintf (0x7CA564) through the platform's wide
// formatter, into a buffer of `capacity` characters.
void Format_Wide(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

// Not a game function: what the platform's class registry runs for the
// automation factory (TiberianSunClassFactory::Instance's CreateInstance
// without an outer object).
long Create_Automation_Object(ClassID const & interfaceId, void ** out)
{
	return TiberianSunClassFactory::Instance.CreateInstance(nullptr, interfaceId, out);
}

// Not a game function: one of WinMain's class objects made (operator new
// with 8 and its constructor; null without memory) and registered
// (CoRegisterClassObject, CLSCTX_INPROC_SERVER, REGCLS_MULTIPLEUSE), its
// number added to Game::COMClasses (0x6C6400 on 0xB0BC88) whether or not
// the registration took. Quirk kept: a failed one adds the number the
// stack word still holds from the one before.
template<class T>
void Register_Class(ClassID const & id, unsigned long & number)
{
	TClassFactory<T> * const factory = GameNew<TClassFactory<T>>(); // 0x7C8E17 with 8
	Platform_CoRegisterClassObject(id, factory, &TClassFactory<T>::Create_Instance, 1, 1, &number); // 0x7E15D8
	Game::COMClasses.AddItem(number); // 0x6C6400
}

// Not a game function: the shared shutdown at 0x6BE0EB, where WinMain
// ends both after the game and when the command line is refused.
void Free_Start_Up()
{
	MPGameModeClass::DeleteModes();              // 0x5D7E50
	RadarEventClass::FreeAll();                  // 0x65FD50
	TabClass::Instance.TabClass::DisposeOfArt(); // 0x6D0270 on 0x87F7E8
	PaletteSchemeTable::Destroy();               // 0x626FF0
	DebugPages::Destroy();                       // 0x5BC300
	FileSystem::Free_Pip_Shapes();               // 0x5F77F0
	Game::FreeDataStub();                        // 0x60D440
	PlanningTokenClass::Clear_All();             // through the jump at 0x6370A0
	OwnerDraw::ReleaseAllArt();                  // 0x72AC40
	Game::DeleteCommandSelection();              // 0x730970
	LoadProgressManager::Delete_Instance();      // 0x552AA0
	MapClass::FreeMouseShape();                  // 0x5BE940
	Game::FreeNetworkAndPlaceholders();          // 0x5DB6F0
	if (Game::ActiveObjectRegistration != 0xFFFFFFFFul) { // 0x840A74
		Platform_RevokeActiveObject(Game::ActiveObjectRegistration, nullptr); // OLEAUT32 ordinal 34
		Game::ActiveObjectRegistration = 0xFFFFFFFFul;
	}
	Platform_CoDisconnectObject(&Game::Application, 0); // 0x7E15DC; 0x89A29C
	Platform_OleUninitialize();                         // 0x7E15D0
}

// Not a game function: _splitpath (0x7CB673) of `path` into its drive and
// directory, then _makepath (0x7C9FF0) of the two (no name or extension)
// into `out`: the drive letter and ':' when the path starts with one,
// then the directory up to and with its last '\\' or '/' (it ends in one,
// so _makepath adds none). `out` holds 260 bytes; the parts are cut to
// the executable's buffers (3 and 256 bytes).
void Program_Directory(char const * path, char * out)
{
	std::size_t length = 0;
	if (path[0] != 0 && path[1] == ':') {
		out[length++] = path[0];
		out[length++] = ':';
		path += 2;
	}
	std::size_t directory = 0;
	for (std::size_t i = 0; path[i] != 0; ++i) {
		if (path[i] == '\\' || path[i] == '/') {
			directory = i + 1;
		}
	}
	if (directory > 255) {
		directory = 255;
	}
	std::memcpy(out + length, path, directory);
	out[length + directory] = 0;
}

// Not a game function: the [Network] DestNet setting read (0x6BC179 ..
// 0x6BC28E) as -DESTNET reads its argument (Parse_Command_Line): split at
// '.' (strtok 0x7C9CC2), each part read as hex (sscanf "%x", 0x825BD4)
// and its low byte kept; with four or more the session takes the first
// four as its destination network, the node FF FF FF FF FF FF and socket
// 0 (IPXAddressClass 0x53ECE0; SessionClass::HasDestNet set). The
// executable stores the fifth and later bytes over the node it then fills
// with 0xFF, and past it on its stack (up into the setting's text that
// strtok has already passed) for more than ten parts: they change
// nothing. Modelling: here they are not stored. A part that is not hex
// repeats the one before it; before any, the executable's stack word,
// which is not initialized (see FIX DestNetFirstPartGarbage in WinMain).
void Read_Destination_Network()
{
	char text[0x200] = {}; // rep stos, 0x80 dwords
	if (CCINIClass::INI_RA2MD.ReadString("Network", "DestNet", nullptr, text, sizeof(text)) == 0 // 0x528A10; 0x833060, 0x83300C
		|| std::strlen(text) == 0) {
		return;
	}
	unsigned char network[4] = {};
	int count = 0;
	unsigned value; // not initialized
	if constexpr (Fixes::Enabled) {
		value = 0; // FIX DestNetFirstPartGarbage
	}
	for (char * part = std::strtok(text, "."); part != nullptr; part = std::strtok(nullptr, ".")) { // 0x826598
		std::sscanf(part, "%x", &value);
		if (count < 4) {
			network[count] = static_cast<unsigned char>(value);
		}
		++count;
	}
	if (count < 4) {
		return;
	}
	unsigned char const node[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
	SessionClass & session = SessionClass::Instance;
	session.HasDestNet = 1;                              // 0xA8D5FC
	session.DestNet = IPXAddressClass(network, node, 0); // 0x53ECE0; 0xA8D600 .. 0xA8D60B
}

// Not a game function: a string of Startup.CPP's (StringTable::LoadString
// 0x734E60 with its line).
WideChar const * Text(char const * label, int line)
{
	return StringTable::LoadString(label, nullptr, StartupFile, line);
}

// Not a game function: the colour depth the display mode is asked for, 16
// with Game::Switch16 (0x8175B0), else 8.
int Mode_Bits()
{
	return Game::Switch16 ? 16 : 8;
}

// Not a game function: the windowed start's sizes (DSurface::WindowBounds
// at the corner and Drawing's render size), the depth as Mode_Bits.
void Set_Windowed_Size(int width, int height)
{
	DSurface::WindowBounds = RectangleStruct{0, 0, width, height}; // 0x886FB0
	Drawing::RenderWidth = width;                                   // 0x8A00A4
	Drawing::RenderHeight = height;                                 // 0x8A00A8
	Drawing::RenderBitsPerPixel = Mode_Bits();                      // 0x8A00AC
}

// Not a game function: the display mode that could not be set (0x6BDAB1,
// 0x6BDC49): DirectDraw let go, TXT_VIDEO_ERROR over the window, and the
// program ends (exit 1).
[[noreturn]] void Video_Error(int line)
{
	Release_Direct_Draw(); // 0x4A40C0
	WideChar const * const caption = Text("TXT_SHORT_TITLE", line + 1); // 0x81D57C
	Game::Wide_Message_Box(Game::hWnd, Text("TXT_VIDEO_ERROR", line), caption, 0x30); // 0x840C1C; MB_ICONEXCLAMATION
	std::exit(1); // 0x7CBDDC
}

} // namespace

// gamemd 0x6BEDB0 UnknownPointer::CreateInstance(CLSID const &, IUnknown *, unsigned long) (?)
long UnknownPointer::CreateInstance(ClassID const & classId, void * outer, unsigned context)
{
	if (Pointer != nullptr) {
		Pointer->Release(); // slot 2; the pointer is kept
	}
	if ((context & 0x14) == 0) {
		void * made = Pointer;
		long const result = Platform_CoCreateInstance(classId, outer, context, LocomotionClass::IID_IUnknown, &made); // 0x7E15FC; 0x817BC0
		Pointer = static_cast<IBlowfish *>(made);
		return result;
	}
	void * made = nullptr;
	long result = Platform_CoCreateInstance(classId, outer, context, LocomotionClass::IID_IUnknown, &made);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	IBlowfish * const unknown = static_cast<IBlowfish *>(made);
	result = Platform_OleRun(unknown); // 0x7E1600
	if (static_cast<int>(result) >= 0) {
		void * asked = Pointer;
		result = unknown->QueryInterface(LocomotionClass::IID_IUnknown, &asked); // slot 0
		Pointer = static_cast<IBlowfish *>(asked);
	}
	unknown->Release(); // slot 2
	return result;
}

// gamemd 0x6C61C0 UnknownPointer::Release() (?)
void UnknownPointer::Release()
{
	if (Pointer != nullptr) {
		Pointer->Release(); // slot 2
	}
}

// gamemd 0x734FE0 Game::Wide_Message_Box(HWND, wchar_t const *, wchar_t const *, unsigned) (?)
int Game::Wide_Message_Box(void * window, WideChar const * text, WideChar const * caption, unsigned type)
{
	char narrowText[0x1400];
	char narrowCaption[0x800];
	Platform::Wide_To_Multi_Byte(text, -1, narrowText, sizeof(narrowText));          // 0x7E124C
	Platform::Wide_To_Multi_Byte(caption, -1, narrowCaption, sizeof(narrowCaption));
	if constexpr (Fixes::Enabled) {
		// FIX MessageBoxTextEnded: the executable hands MessageBoxA what
		// WideCharToMultiByte left, unended when the text does not fit (it
		// reads on past the buffer: stack bytes C++ cannot reproduce; the
		// default leaves the buffers as the call left them); this cuts and
		// ends both.
		narrowText[sizeof(narrowText) - 1] = 0;
		narrowCaption[sizeof(narrowCaption) - 1] = 0;
	}
	return Platform::Message_Box(window, narrowText, narrowCaption, type); // 0x7E1460
}

// gamemd 0x6BB990 Game::Unhandled_Exception_Filter(void const *) (?)
int Game::Unhandled_Exception_Filter(void const * pointers)
{
	auto const exception = static_cast<Exceptions::Pointers32 const *>(pointers);
	return Exceptions::Exception_Handler(exception->Record->Code, exception); // a jump to 0x4C8FE0
}

// gamemd 0x6BE068 Game::WinMain_Exception_Filter(EXCEPTION_POINTERS *) (?)
int Game::WinMain_Exception_Filter(void const * pointers)
{
	// The pointers from the frame (-0x14), the code from their record.
	auto const exception = static_cast<Exceptions::Pointers32 const *>(pointers);
	return Exceptions::Exception_Handler(exception->Record->Code, exception); // a jump to 0x4C8FE0
}

// gamemd 0x6BE075 Game::WinMain_Exception_Handler() (?)
int Game::WinMain_Exception_Handler()
{
	// The stack put back from the frame (-0x18), the try level -1.
	Platform::Set_Unhandled_Exception_Filter(&Game::Unhandled_Exception_Filter); // 0x7E1144; 0x6BB990
	if (!Fixes::Enabled || WWMouseClass::Instance != nullptr) { // (FIX StartupNoMouse, see WinMain)
		WWMouseClass::Instance->HideCursor(); // slot 3
	}
	if (!Fixes::Enabled || DSurface::Hidden != nullptr) { // (FIX ShutdownNoHidden, see WinMain)
		DSurface::Hidden->Fill(0); // slot 6
	}
	DisplayClass::UpdatePrimarySurface(true, DSurface::Hidden, nullptr); // 0x4F4780
	Game::ShutdownState = 1; // 0xA8EDD8
	ThemeClass::Instance.Clear(); // 0x720770 on 0xA83D10
	::Audio::ShutDown(); // 0x406D40
	Platform_PostMessage(Game::hWnd, 2, 0, 0); // 0x7E14AC; WM_DESTROY
	do {
		Message_Pump(); // 0x5D4D50
	} while (Game::ShutdownState == 1);
	Free_Start_Up(); // 0x6BE0EB
	return 0;
}

// (Game::Main_Game 0x48CCC0 is converted in game/maingame.cpp; wave 23b.)

// (0x6BB390 and 0x777C30 had forwarders here; converted in wave 23b by the
// upper range as MainWindow::Register_Server and MainWindow::Create,
// shell/mainwindow.h, which WinMain calls directly.)

// gamemd 0x6BB9A0 System::WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
int System::WinMain(void * instance, void * previous, char * commandLine, int show)
{
	(void)previous; // never read
	Game::hInstance = instance;                            // 0xB732F0
	Game::MainThreadId = Platform::Current_Thread_Id();    // 0x7E11D0; 0xB730E8
	// 56 "%d-%d" prints of class sizes (0x4068E0, compiled out): dropped.

	if (!CopyProtection::IsLauncherRunning()) { // 0x49F5C0
		// "Launcher not running....Bail!" (dropped).
		return 0;
	}

	// The game's own mutex; its name is also the window class it looks for.
	static char const AppName[] = "29e3bb2a-2f36-11d3-a72c-0090272fa661"; // 0x840F14
	unsigned lastError = 0;
	Game::AppMutex = Platform::Create_Mutex(AppName, &lastError); // 0x7E1248, then GetLastError 0x7E1200
	if (lastError == 0xB7) { // ERROR_ALREADY_EXISTS
		void * const running = Platform::Find_Window(AppName, nullptr); // 0x7E1448
		if (running != nullptr) {
			Platform::Set_Foreground_Window(running); // 0x7E14D0
			Platform::Show_Window(running, 9);        // 0x7E1498; SW_RESTORE
		}
		if (Game::AppMutex != nullptr) { // 0xB0BCE4
			Platform::Close_Handle(Game::AppMutex); // 0x7E11E0
			Game::AppMutex = nullptr;
		}
		// "TibSun is already running...Bail!" (dropped).
		return 0;
	}
	// "Create AppMutex okay." (dropped).

	// The autoplay program's mutex: waited for while it holds it, else
	// made; made by someone else in between, tried again after 2.5 s.
	static char const AutoPlayName[] = "01AF9993-3492-11d3-8F6F-0060089C05B1"; // 0x840EB0
	do {
		Game::AutoPlayMutex = Platform::Open_Mutex(AutoPlayName); // 0x7E114C; MUTEX_ALL_ACCESS; 0xB0BCE8
		if (Game::AutoPlayMutex != nullptr) {
			// "Waiting for Autoplay to quit!" (dropped).
			if (Platform::Wait_For_Object(Game::AutoPlayMutex, 30000) == 0xFFFFFFFFu) { // 0x7E11DC; WAIT_FAILED
				// "Failed waiting for AutoPlayMutex" (dropped).
				Platform::Close_Handle(Game::AutoPlayMutex);
				Game::AutoPlayMutex = nullptr;
			}
		}
		if (Game::AutoPlayMutex == nullptr) {
			Game::AutoPlayMutex = Platform::Create_Mutex(AutoPlayName, &lastError);
			if (lastError == 0xB7) {
				Platform::Close_Handle(Game::AutoPlayMutex);
				Game::AutoPlayMutex = nullptr;
				Platform::Sleep_For(2500); // 0x7E11F0
			}
			// else "Create AutoPlayMutex." (dropped).
		}
	} while (Game::AutoPlayMutex == nullptr);
	// "Got AutoPlayMutex okay." (dropped).

	// _controlfp(0x300, 0x300) (0x7CBF49) sets the x87 rounding to chop,
	// and 0x7C5EE4 keeps the control word for the fast _ftol: the host's
	// rounding stays to nearest, the converted code chopping where it
	// matters through runtime/fpu.h (which expects round to nearest).

	// The program's path (GetModuleFileNameA of `instance`, the game's
	// module, into 0x84 bytes) and the command line's words, at most 19,
	// each trimmed in place (strtrim answers its argument).
	char path[0x84];
	Platform::Module_File_Name(path, sizeof(path)); // 0x7E11A8
	char * argv[20];
	int argc = 1;
	argv[0] = path;
	char * word = std::strtok(commandLine, " "); // 0x7C9CC2; 0x830A14
	while (word != nullptr) {
		strtrim(word); // 0x727CF0
		argv[argc] = word;
		++argc;
		word = std::strtok(nullptr, " ");
		if (argc >= 20) {
			break;
		}
	}
	char directory[260];
	Program_Directory(argv[0], directory);       // 0x7CB673, 0x7C9FF0
	Platform::Set_Current_Directory(directory); // 0x7E1148

	int result = 1;
	if constexpr (Library::Points) {
		// LIBRARY: the libraries the game folder's manifest and then the
		// command line choose (docs/LIBRARIES.md); none unless named.
		Library::Select_From_Manifest(Library::ManifestName);
		Library::Select_From_Command_Line(argc, argv);
		Library::Start_Up(argc, argv);
	}
	if (!Game::Parse_Command_Line(argc, argv)) { // 0x52F620
		Free_Start_Up();
		return result;
	}

	// The settings: RA2MD.INI's file object lives until the intro flag is
	// written back below.
	RawFileClass * const settings = new (std::nothrow) RawFileClass("RA2MD.INI"); // 0x7C8E17 with 0x24; 0x65CA80; 0x826444
	CCINIClass & ini = CCINIClass::INI_RA2MD; // 0x8870C0
	// FIX StartupSettingsNoFile: the executable reads and writes the
	// settings through the file it allocated unchecked (through null when
	// the allocation fails); this skips both then.
	// FIX DestNetFirstPartGarbage: the executable reads a [Network]
	// DestNet part that is not hex as the stack word before it, which is
	// never set for the first part (garbage C++ cannot reproduce; the
	// default leaves it uninitialized); this takes 0.
	if (!Fixes::Enabled || settings != nullptr) { // FIX StartupSettingsNoFile
		ini.ReadCCFile(settings, false, false); // 0x4741F0
	}
	GameOptionsClass & options = GameOptionsClass::Instance; // 0xA8EB60
	// LIBRARY Beta4 fix 97 (NPatch Extended): the default is no.
	Game::VideoBackBuffer = ini.ReadBool("Video", "VideoBackBuffer",
		Library::Points ? Library::Beta4::Back_Buffer_Default() : true); // 0x5295F0; 0x840A6C
	Game::AllowModeToggle = ini.ReadBool("Video", "AllowModeToggle", false); // 0xA8ED63
	if constexpr (Library::Points) {
		// LIBRARY Performance (YR OS's own) [Performance] Renderer=, VSync=
		// and Threads=: the OpenGL renderer in place of DirectDraw.
		Library::Performance::Video_Settings(ini);
	}
	options.ScreenWidth = ini.ReadInteger("Video", "ScreenWidth", options.ScreenWidth);    // 0x5276D0; +0x24
	options.ScreenHeight = ini.ReadInteger("Video", "ScreenHeight", options.ScreenHeight); // +0x28
	int socket = ini.ReadInteger("Network", "Socket", 0);
	if (socket > 0) {
		socket += 0x4000;
		if (socket >= 0x4000 && socket < 0x8000) {
			IPXManagerClass::Instance.Set_Socket(socket); // 0x542430 on 0xA8E9C0
		}
	}
	Read_Destination_Network();

	InputManagerClass * const input = new (std::nothrow) InputManagerClass(); // 0x7C8E17 with 0x320; 0x54EE60
	if (input != nullptr) {
		input->unknown_31C = 1;
	}
	InputManagerClass::Instance = input; // 0x87F770

	if (Game::Free_Disk_Space() < 0x2000) { // 0x48DD50
		// The text is formatted with 0 (the free space is not passed).
		WideChar text[0x200];
		Format_Wide(text, 0x200, Text("TXT_CRITICALLY_LOW", 0x78B), 0); // 0x840DF8
		if (Game::Wide_Message_Box(nullptr, text, Text("TXT_SHORT_TITLE", 0x78C), 0x24) == 7) { // MB_YESNO | MB_ICONQUESTION; IDNO
			Platform_OleUninitialize(); // 0x7E15D0, before WinMain's OleInitialize (the start-up's, OleStartup 0x77B8A0, is closed)
			return 1;
		}
	}

	Platform_OleInitialize(nullptr); // 0x7E15D4

	// Each DLL's class made once; when that fails the DLL is loaded and
	// registered (DllRegisterServer) and the class made again.
	bool failed = false;
	for (DllClass const & entry : DllClasses) {
		UnknownPointer object;
		failed = static_cast<int>(object.CreateInstance(*entry.Id, nullptr, 7)) < 0; // 0x6BEDB0; CLSCTX_ALL
		if (failed) {
			failed = false;
			void * const module = Platform::Load_Library(entry.Dll); // 0x7E1220
			if (module == nullptr) {
				failed = true;
			} else {
				using RegisterProc = long (OPENYR_SYSTEM_CALL *)(); // STDAPI
				auto const registerServer = reinterpret_cast<RegisterProc>(
					Platform::Get_Proc_Address(module, "DllRegisterServer")); // 0x7E1250; 0x840DE4
				if (registerServer == nullptr) {
					failed = true;
				} else {
					registerServer();
					if (static_cast<int>(object.CreateInstance(*entry.Id, nullptr, 7)) < 0) {
						failed = true;
					}
				}
				Platform::Free_Library(module); // 0x7E1224
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta2 (Phobos 0.2): a DLL that cannot be registered
			// used in process.
			if (failed && Library::Delta2::Dll_In_Process(entry.Dll, *entry.Id)) {
				failed = static_cast<int>(object.CreateInstance(*entry.Id, nullptr, 7)) < 0;
			}
			// Delta6 (Phobos 0.5): no Blowfish.dll at all, YR OS's own
			// cipher.
			if (failed && Library::Delta6::Blowfish_Builtin(*entry.Id)) {
				failed = static_cast<int>(object.CreateInstance(*entry.Id, nullptr, 7)) < 0;
			}
		}
		if (failed) {
			object.Release(); // 0x6C61C0
			break;
		}
		// A class made without an object (S_OK with null) raises a COM
		// error (_com_issue_error 0x7DC720 with E_POINTER, which throws).
		if constexpr (Fixes::Enabled) {
			// FIX StartupComNullObject: the executable releases the made
			// object through the COM pointer, raising E_POINTER for S_OK
			// with null; this releases nothing then.
			if (object.Pointer != nullptr) {
				object.Pointer->Release(); // slot 2
			}
		} else {
			if (object.Pointer == nullptr) {
				ComSupport::Issue_Error(ComSupport::PointerError);
			}
			object.Pointer->Release(); // slot 2
		}
		object.Pointer = nullptr;
		object.Release(); // 0x6C61C0
	}

	MainWindow::Register_Server(); // 0x6BB390; its answer (0) not looked at

	unsigned long number = 0;
	Platform_CoRegisterClassObject(ClassIds::Application, &TiberianSunClassFactory::Instance, &Create_Automation_Object,
		1, 1, &number, true); // 0x7E15D8; 0xA8E8C8, binary COM
	Game::COMClasses.AddItem(number); // 0x6C6400 on 0xB0BC88
	Register_Class<CStreamClass>(ClassIds::CStream, number); // 0x6BEE40
	Register_Class<WaveClass>(ClassIds::Wave, number); // 0x6BEFC0
	Register_Class<TerrainTypeClass>(ClassIds::TerrainType, number); // 0x6BF140
	Register_Class<TerrainClass>(ClassIds::Terrain, number); // 0x6BF2C0
	Register_Class<SuperWeaponTypeClass>(ClassIds::SuperWeaponType, number); // 0x6BF440
	Register_Class<SuperClass>(ClassIds::Super, number); // 0x6BF5C0
	Register_Class<TacticalClass>(ClassIds::Tactical, number); // 0x6BF740
	Register_Class<CellClass>(ClassIds::Cell, number); // 0x6BF8C0
	Register_Class<EMPulseClass>(ClassIds::EMPulse, number); // 0x6BFA40
	Register_Class<LightSourceClass>(ClassIds::LightSource, number); // 0x6BFBC0
	Register_Class<SideClass>(ClassIds::Side, number); // 0x6BFD40
	Register_Class<TiberiumClass>(ClassIds::Tiberium, number); // 0x6BFEC0
	Register_Class<TubeClass>(ClassIds::Tube, number); // 0x6C0040
	Register_Class<CampaignClass>(ClassIds::Campaign, number); // 0x6C01C0
	Register_Class<BuildingLightClass>(ClassIds::BuildingLight, number); // 0x6C0340
	Register_Class<WaypointPathClass>(ClassIds::WaypointPath, number); // 0x6C04C0
	Register_Class<TemporalClass>(ClassIds::Temporal, number); // 0x6C0640
	Register_Class<AirstrikeClass>(ClassIds::Airstrike, number); // 0x6C07C0
	Register_Class<SpawnManagerClass>(ClassIds::SpawnManager, number); // 0x6C0940
	Register_Class<SlaveManagerClass>(ClassIds::SlaveManager, number); // 0x6C0AC0
	Register_Class<CaptureManagerClass>(ClassIds::CaptureManager, number); // 0x6C0C40
	Register_Class<DiskLaserClass>(ClassIds::DiskLaser, number); // 0x6C0DC0
	Register_Class<ParasiteClass>(ClassIds::Parasite, number); // 0x6C0F40
	Register_Class<BombClass>(ClassIds::Bomb, number); // 0x6C10C0
	Register_Class<RadSiteClass>(ClassIds::RadSite, number); // 0x6C1240
	Register_Class<TEventClass>(ClassIds::TEvent, number); // 0x6C13C0
	Register_Class<VoxelAnimTypeClass>(ClassIds::VoxelAnimType, number); // 0x6C1540
	Register_Class<VoxelAnimClass>(ClassIds::VoxelAnim, number); // 0x6C16C0
	Register_Class<TActionClass>(ClassIds::TAction, number); // 0x6C1840
	Register_Class<TriggerClass>(ClassIds::Trigger, number); // 0x6C19C0
	Register_Class<TriggerTypeClass>(ClassIds::TriggerType, number); // 0x6C1B40
	Register_Class<ScriptClass>(ClassIds::Script, number); // 0x6C1CC0
	Register_Class<ScriptTypeClass>(ClassIds::ScriptType, number); // 0x6C1E40
	Register_Class<TagClass>(ClassIds::Tag, number); // 0x6C1FC0
	Register_Class<TagTypeClass>(ClassIds::TagType, number); // 0x6C2140
	Register_Class<TeamClass>(ClassIds::Team, number); // 0x6C22C0
	Register_Class<TeamTypeClass>(ClassIds::TeamType, number); // 0x6C2440
	Register_Class<TaskForceClass>(ClassIds::TaskForce, number); // 0x6C25C0
	Register_Class<UnitTypeClass>(ClassIds::UnitType, number); // 0x6C2740
	Register_Class<BuildingTypeClass>(ClassIds::BuildingType, number); // 0x6C28C0
	Register_Class<AircraftTypeClass>(ClassIds::AircraftType, number); // 0x6C2A40
	Register_Class<InfantryTypeClass>(ClassIds::InfantryType, number); // 0x6C2BC0
	Register_Class<BulletTypeClass>(ClassIds::BulletType, number); // 0x6C2D40
	Register_Class<IsometricTileTypeClass>(ClassIds::IsometricTileType, number); // 0x6C2EC0
	Register_Class<OverlayTypeClass>(ClassIds::OverlayType, number); // 0x6C3040
	Register_Class<SmudgeTypeClass>(ClassIds::SmudgeType, number); // 0x6C31C0
	Register_Class<UnitClass>(ClassIds::Unit, number); // 0x6C3340
	Register_Class<BuildingClass>(ClassIds::Building, number); // 0x6C34C0
	Register_Class<AircraftClass>(ClassIds::Aircraft, number); // 0x6C3640
	Register_Class<InfantryClass>(ClassIds::Infantry, number); // 0x6C37C0
	Register_Class<AnimClass>(ClassIds::Anim, number); // 0x6C3940
	Register_Class<AnimTypeClass>(ClassIds::AnimType, number); // 0x6C3AC0
	Register_Class<HouseTypeClass>(ClassIds::HouseType, number); // 0x6C3C40
	Register_Class<HouseClass>(ClassIds::House, number); // 0x6C3DC0
	Register_Class<DriveLocomotionClass>(ClassIds::DriveLocomotion, number); // 0x6C3F40
	Register_Class<JumpjetLocomotionClass>(ClassIds::JumpjetLocomotion, number); // 0x6C40C0
	Register_Class<HoverLocomotionClass>(ClassIds::HoverLocomotion, number); // 0x6C4240
	Register_Class<RocketLocomotionClass>(ClassIds::RocketLocomotion, number); // 0x6C43C0
	Register_Class<TunnelLocomotionClass>(ClassIds::TunnelLocomotion, number); // 0x6C4540
	Register_Class<WalkLocomotionClass>(ClassIds::WalkLocomotion, number); // 0x6C46C0
	Register_Class<DropPodLocomotionClass>(ClassIds::DropPodLocomotion, number); // 0x6C4840
	Register_Class<FlyLocomotionClass>(ClassIds::FlyLocomotion, number); // 0x6C49C0
	Register_Class<TeleportLocomotionClass>(ClassIds::TeleportLocomotion, number); // 0x6C4B40
	Register_Class<MechLocomotionClass>(ClassIds::MechLocomotion, number); // 0x6C4CC0
	Register_Class<ShipLocomotionClass>(ClassIds::ShipLocomotion, number); // 0x6C4E40
	Register_Class<BulletClass>(ClassIds::Bullet, number); // 0x6C4FC0
	Register_Class<FactoryClass>(ClassIds::Factory, number); // 0x6C5140
	Register_Class<WarheadTypeClass>(ClassIds::WarheadType, number); // 0x6C52C0
	Register_Class<WeaponTypeClass>(ClassIds::WeaponType, number); // 0x6C5440
	Register_Class<ParticleClass>(ClassIds::Particle, number); // 0x6C55C0
	Register_Class<ParticleTypeClass>(ClassIds::ParticleType, number); // 0x6C5740
	Register_Class<ParticleSystemClass>(ClassIds::ParticleSystem, number); // 0x6C58C0
	Register_Class<ParticleSystemTypeClass>(ClassIds::ParticleSystemType, number); // 0x6C5A40
	Register_Class<AITriggerTypeClass>(ClassIds::AITriggerType, number); // 0x6C5BC0
	Register_Class<NeuronClass>(ClassIds::Neuron, number); // 0x6C5D40
	Register_Class<FoggedObjectClass>(ClassIds::FoggedObject, number); // 0x6C5EC0
	Register_Class<AlphaShapeClass>(ClassIds::AlphaShape, number); // 0x6C6040
	Platform_RegisterActiveObject(&Game::Application, ClassIds::Application, 1, &Game::ApplicationRegistration); // OLEAUT32 ordinal 33; 0x89A29C, 0xB0BCEC

	if (failed) {
		WideChar const * const caption = Text("TXT_SHORT_TITLE", 0x652);
		Game::Wide_Message_Box(nullptr, Text("TXT_PREPARECOM_FAILED", 0x652), caption, 0x30); // 0x840DCC
		std::exit(1); // 0x7CBDDC
	}

	Game::InitEncryptionKeys(); // 0x6BD71D .. 0x6BD7C5

	// The language archives opened with no CD wanted.
	int const required = Game::RequiredCD; // 0x81C1D0
	CDDriveManagerClass::SetRequiredCD(-2); // 0x4790B0
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): the expansion archives first.
		Library::Gamma1::Open_Expansions();
	}
	MixFileClass::LANGMD = new (std::nothrow) MixFileClass("LANGMD.MIX", &MixFileClass::ArchiveKey);     // 0x7C8E17 with 0x28; 0x5B3C20; 0x884E04
	MixFileClass::LANGUAGE = new (std::nothrow) MixFileClass("LANGUAGE.MIX", &MixFileClass::ArchiveKey); // 0x884E00
	CDDriveManagerClass::SetRequiredCD(required);
	std::atexit(&Game::FreeGameData); // 0x7C978A with 0x6BE1C0
	WWMouseClass::StartMouseThread(); // 0x7B84F0

	if (!StringTable::LoadFile("ra2md.str")) { // 0x7346A0; 0x840D40
		Platform::Message_Box(nullptr,
			"Unable to initialize 'ra2.csf', please reinstall Red Alert.\n"
			"Keine Initialisierung von 'ra2.csf' m\xF6glich. Bitte installieren Sie Red Alert erneut.\n"
			"Initialisation de 'ra2.csf' impossible. Veuillez r\xE9installer Red Alert.",
			"Red Alert 2", 0x10); // 0x7E1460; 0x840C58, 0x840D34; MB_ICONHAND
		return 0;
	}
	if (!Video_Check_Stub(true)) { // 0x4A3BF0
		return 0;
	}
	if (Platform::Get_System_Metrics(0x13) == 0 || Platform::Get_System_Metrics(0x2B) == 0) { // 0x7E13EC; SM_MOUSEPRESENT, SM_CMOUSEBUTTONS
		WideChar const * const caption = Text("TXT_SHORT_TITLE", 0x7CF);
		Game::Wide_Message_Box(nullptr, Text("TXT_MOUSE_REQUIRED", 0x7CF), caption, 0x10); // 0x840BC8
		std::exit(1);
	}
	if (Get_Dll_Version("comctl32.dll") < 0x40046) { // 0x4AECD0; 0x840C48; 4.70
		WideChar text[0x200];
		Format_Wide(text, 0x200, Text("TXT_DLL_INVALID", 0x7D9), "comctl32.dll", 4, 0x46, "comctl32.dll"); // 0x840C38
		Game::Wide_Message_Box(nullptr, text, Text("TXT_SHORT_TITLE", 0x7DA), 0x10);
		std::exit(1);
	}

	// The map object (0x87F7E8).
	Platform_RegisterActiveObject(static_cast<IGameMap *>(&DisplayClass::Instance), ClassIds::Application, 1, &Game::ActiveObjectRegistration); // ordinal 33; 0x840A74

	// No screen size in the settings: 800 x 600 on Windows NT 4 (the
	// major version compared signed) or with more than 2 MB of video
	// memory, else 640 x 480.
	if (options.ScreenWidth == -1 || options.ScreenHeight == -1) {
		OSVersionClass const & os = OSVersionClass::Instance; // 0x887598
		bool const nt4 = os.IsWinNT && static_cast<int>(os.Major) < 5; // +0x8D, +0x00
		if (nt4 || Video_Memory_Size() > 0x200000) { // 0x4A4130
			options.ScreenWidth = 800;
			options.ScreenHeight = 600;
		} else {
			options.ScreenWidth = 640;
			options.ScreenHeight = 480;
		}
	}

	if (Game::AllowModeToggle) {
		// The window at 640 x 480 whatever the settings say.
		MainWindow::Create(instance, show, 640, 480); // 0x777C30
		Prep_Direct_Draw(); // 0x4A3FD0
		if (DSurface::WindowedMode) { // 0x89F978
			Set_Windowed_Size(640, 480);
		} else {
			bool const set = Set_Video_Mode(Game::hWnd, 640, 480, Mode_Bits()); // 0x4A42F0
			DSurface::WindowBounds = RectangleStruct{0, 0, 640, 480};
			if (!set) {
				Video_Error(0x86F);
			}
		}
	} else {
		MainWindow::Create(instance, show, options.ShellWidth, options.ShellHeight); // +0x2C, +0x30
		Prep_Direct_Draw();
		if (DSurface::WindowedMode) {
			Set_Windowed_Size(options.ShellWidth, options.ShellHeight);
		} else {
			bool set = Set_Video_Mode(Game::hWnd, options.ShellWidth, options.ShellHeight, Mode_Bits());
			DSurface::WindowBounds = RectangleStruct{0, 0, options.ShellWidth, options.ShellHeight};
			if (!set) {
				// Once more at 640 x 480, unless the settings asked for it.
				if (options.ScreenWidth != 640 || options.ScreenHeight != 480) {
					options.ScreenWidth = 640;
					options.ScreenHeight = 480;
					set = Set_Video_Mode(Game::hWnd, 640, 480, Mode_Bits());
					DSurface::WindowBounds = RectangleStruct{0, 0, options.ScreenWidth, options.ScreenHeight};
				}
				if (!set) {
					Video_Error(0x8A7);
				}
			}
		}
	}

	// The session recording (-RECORD) or its playback (-PLAY).
	if (Game::RecordMode != 0 && SessionIpb::Set_Up(1000, 0x19000) != 0) { // 0xA8F784; 0x53DE00
		if (Game::RecordMode == 1) {
			SessionIpb::Start_Recording("session.ipb"); // 0x53E4F0; 0x840C2C
		} else if (Game::RecordMode == 2) {
			SessionIpb::Start_Playback("session.ipb"); // 0x53E550
		}
	}

	DSurface::Primary = DSurface::Create_Primary(nullptr); // 0x4BA770; 0x887308
	// Create_Primary answers null when the surface is refused; the depth
	// is asked through it unchecked.
	if constexpr (Fixes::Enabled) {
		// FIX StartupNoPrimary: the executable asks the primary surface's
		// depth (slot 28) and later fills it unchecked (through null when
		// Create_Primary failed); this counts no primary as not 16 bits
		// and fills nothing.
		Game::Switch16 = DSurface::Primary != nullptr && DSurface::Primary->GetBytesPerPixel() == 2;
	} else {
		Game::Switch16 = DSurface::Primary->GetBytesPerPixel() == 2; // slot 28; 0x8175B0
	}
	if (!Game::Switch16) {
		WideChar const * const caption = Text("TXT_SHORT_TITLE", 0x8C5);
		Game::Wide_Message_Box(Game::hWnd, Text("TXT_INVALIDMODE", 0x8C5), caption, 0x30); // 0x840C0C
		Game::ShutDown(); // 0x6BEC60, and on
	}

	// The messages pumped at least once, until the window has the focus.
	// Quirk kept: after Game::ShutDown above the start goes on here.
	do {
		Message_Pump(); // 0x5D4D50
	} while (!DSurface::IsFocused); // 0xA8ED80
	if (!CopyProtection::NotifyLauncher()) { // 0x49F620
		// "Failed to notify launcher" (dropped).
		std::exit(1);
	}
	do {
		Message_Pump();
	} while (!DSurface::IsFocused);

	MSEngine::RedrawPending = false; // 0x8A00A0
	if (!DSurface::WindowedMode && (!Fixes::Enabled || DSurface::Primary != nullptr)) { // FIX StartupNoPrimary
		DSurface::Primary->Fill(0); // slot 6
	}
	DebugPages::Init(Game::hInstance, Game::hWnd, DSurface::WindowedMode); // 0x5BC180
	Planning::ResetState(); // 0x637070
	// 0x52CB80, a lone `ret`, dropped. The Direct3D layer is tried here
	// and after the surfaces are made when DSurface::AllowDirect3D is set
	// (drawing/direct3d.h; nothing sets it, so in the game neither runs);
	// a failure tears it down and clears that flag and IsUseable.
	if (DSurface::AllowDirect3D) { // 0x8A0DEF
		if (Direct3D::Init() != 0) { // 0x4C1600
			Direct3D::Shutdown();    // 0x4C19B0
			DSurface::AllowDirect3D = false;
			Direct3D::IsUseable = false; // 0x8A0DF0
		}
	} else {
		Direct3D::IsUseable = false;
	}
	int const sidebarWidth = 168; // 0x7F5BF8, constant data
	int const width = DSurface::WindowBounds.Width;   // 0x886FB8
	int const height = DSurface::WindowBounds.Height; // 0x886FBC
	RectangleStruct composite{0, 0, width - sidebarWidth, height};
	RectangleStruct tile{0, 0, width - sidebarWidth, height};
	RectangleStruct sidebar{0, 0, sidebarWidth, height};
	Game::Allocate_Surfaces(&DSurface::WindowBounds, &composite, &tile, &sidebar, false); // 0x533FD0
	if (DSurface::AllowDirect3D && Direct3D::Create_Device() != 0) { // 0x8A0DEF; 0x4C16A0
		Direct3D::Shutdown(); // 0x4C19B0
		DSurface::AllowDirect3D = false;
		Direct3D::IsUseable = false; // 0x8A0DF0
	}
	DSurface::Temp = DSurface::Hidden; // 0x887314, 0x88730C
	DisplayClass::UpdatePrimarySurface(true, DSurface::Hidden, nullptr); // 0x4F4780

	// The z and alpha buffers over the battlefield's corner, 480 wide and
	// down to row 480.
	RectangleStruct const & view = DSurface::ViewBounds; // 0x886FA0
	ZBuffer::Instance = new (std::nothrow) ZBuffer(RectangleStruct{view.X, view.Y, 480, 480 - view.Y}); // 0x7C8E17 with 0x30; 0x7BC970; 0x887644
	// FIX StartupNoZBuffer: the executable writes the new z buffer's
	// word unchecked (through null when the allocation fails); this skips
	// it then.
	if (!Fixes::Enabled || ZBuffer::Instance != nullptr) {
		ZBuffer::Instance->Unknown24 = 0x8000; // +0x24, as the constructor left it
	}
	ABuffer::Instance = new (std::nothrow) ABuffer(RectangleStruct{view.X, view.Y, 480, 480 - view.Y}); // 0x410CE0; 0x87E8A4
	WWMouseClass::Instance = new (std::nothrow) WWMouseClass(DSurface::Primary, Game::hWnd); // 0x7C8E17 with 0x98; 0x7B8730; 0x887640
	// FIX StartupNoMouse: the executable hides the cursor through the new
	// mouse unchecked, here and after the game (through null when the
	// allocation fails); this skips it then.
	if (!Fixes::Enabled || WWMouseClass::Instance != nullptr) {
		WWMouseClass::Instance->HideCursor(); // slot 3
	}

	// The first CD drive, or none.
	CDDriveManagerClass & drives = CDDriveManagerClass::Instance; // 0xA8E8E8
	drives.unknown_6C = drives.Count != 0 ? 1 : 0;           // 0xA8E954, 0xA8E950
	CDFileClass::SetDrive(drives.Count != 0 ? drives.Drives[0] : -1); // 0x47ADA0
	Game::Machine_Rating(); // 0x5355D0

	// The intro is played when [Intro] Play says so (flag 4); flag 8 when
	// the WOL options have their three low bits set.
	unsigned const play = ini.ReadBool("Intro", "Play", true) ? 1u : 0u; // 0x8241C0, 0x840BE8
	EventClass::SpecialFlags = (play << 2) | (EventClass::SpecialFlags & ~4u); // 0xA8E960
	WOLAPIOptions wol;
	wol.Read(); // 0x5175F0
	if (!wol.IsBit0Clear() && !wol.IsBit2Clear() && !wol.IsBit1Clear()) { // 0x5176A0, 0x5176C0, 0x5176B0
		EventClass::SpecialFlags |= 8;
	}
	if (!Fixes::Enabled || settings != nullptr) { // FIX StartupSettingsNoFile
		if ((EventClass::SpecialFlags & 4) == 4) {
			// Quirk kept: the file is opened for reading before the
			// settings are written through it.
			ini.WriteBool("Intro", "Play", false); // 0x529560
			settings->Close(); // slot 13
			settings->Open(FileAccessMode::Read); // slot 7 with 1
			ini.WriteCCFile(settings, false); // 0x474430
		}
		settings->Close();
		delete settings; // slot 0 with 1
	}

	// The game. The executable runs it inside an exception frame whose
	// filter is Exceptions::Exception_Handler (0x6BE068) and whose handler
	// goes on below, unless the byte at 0xA8F7AC is set (it never is:
	// nothing writes it); the host has no structured exceptions, so it is
	// called plainly. "Main_Game" (dropped).
	Game::Main_Game(argc, argv); // 0x48CCC0
	Platform::Set_Unhandled_Exception_Filter(&Game::Unhandled_Exception_Filter); // 0x7E1144; 0x6BB990

	if (!Fixes::Enabled || WWMouseClass::Instance != nullptr) { // FIX StartupNoMouse
		WWMouseClass::Instance->HideCursor(); // slot 3
	}
	// FIX ShutdownNoHidden: the executable fills the hidden surface after
	// the game unchecked (through null when none was made); this skips it
	// then.
	if (!Fixes::Enabled || DSurface::Hidden != nullptr) {
		DSurface::Hidden->Fill(0); // slot 6
	}
	DisplayClass::UpdatePrimarySurface(true, DSurface::Hidden, nullptr);
	Game::ShutdownState = 1; // 0xA8EDD8
	ThemeClass::Instance.Clear(); // 0x720770 on 0xA83D10
	::Audio::ShutDown(); // 0x406D40
	Platform_PostMessage(Game::hWnd, 2, 0, 0); // 0x7E14AC; WM_DESTROY
	do {
		Message_Pump();
	} while (Game::ShutdownState == 1);
	result = 0;
	Free_Start_Up();
	return result;
}
