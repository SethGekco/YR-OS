// The scenario reader (Scenario.CPP): Read_Scenario and what it calls.

#include "library/delta3.h"
#include "library/delta4.h"
#include "scenario/scenarioclass.h"
#include "cddrive/cd.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "tube/tubeclass.h"

#include "beacon/beaconmanagerclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "campaign/campaignclass.h"
#include "cell/cellclass.h"
#include "convert/bytepalette.h"
#include "convert/palettefade.h"
#include "smudge/smudgeclass.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "event/netqueue.h"
#include "file/ccfileclass.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/sidemixfiles.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "ipx/ipxaddressclass.h"
#include "lighting/lightconvertclass.h"
#include "lighting/lightsourceclass.h"
#include "map/mapclass.h"
#include "mapseed/mapseedclass.h"
#include "messagelist/messagelistclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "overlay/overlayclass.h"
#include "platform/wprintf.h"
#include "radar/radarclass.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"
#include "runtime/gamenew.h"
#include "mission/missioncontrolclass.h"
#include "runtime/math.h"
#include "runtime/fpu.h"
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "serial/winmodemclass.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/netsharestarts.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "swizzle/swizzlemanagerclass.h"
#include "tactical/tacticalclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamtypeclass.h"
#include "terrain/terrainclass.h"
#include "terrain/veinholemonsterclass.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "text/stringtable.h"
#include "theater/theater.h"
#include "trigger/tagtypeclass.h"
#include "trigger/triggertypeclass.h"
#include "aitrigger/aitriggertypeclass.h"
#include "aircraft/aircraftclass.h"
#include "types/tiberiumclass.h"
#include "abstract/abstractclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/loadprogressmanager.h"
#include "ui/ownerdraw.h"
#include "ui/progressscreenclass.h"
#include "ui/wwmessagebox.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <optional>
#include <vector>

namespace {

// The file named by the scenario code's string-table calls (0x83D838).
char const ScenarioCpp[] = "D:\\ra2mdpost\\Scenario.CPP";

// The empty strings at 0x887734 (wide) and 0x889F64 (narrow).
WideChar const EmptyWide[] = {0};
char const EmptyNarrow[] = "";

// strcpy (unbounded in the executable): cut at the field's end here.
void Copy_Name(char * field, std::size_t size, char const * name)
{
	std::size_t i = 0;
	for (; i + 1 < size && name[i] != '\0'; ++i) {
		field[i] = name[i];
	}
	field[i] = '\0';
}

// The low byte of unknown_3598 (+0x3598, a byte store).
void Set_Loading_Byte(ScenarioClass * scenario, bool value)
{
	scenario->unknown_3598 = (scenario->unknown_3598 & ~0xFF) | (value ? 1 : 0);
}

// The progress a scenario's load reports at its end: 100, or 200 for a
// random map (neg / sbb / and 0x64 / add 0x64 on IsRandom).
int Loaded_Percent()
{
	return ScenarioClass::Instance->IsRandom ? 200 : 100; // +0x34BD
}

// The side a campaign mission or a network game is played as: the
// campaign's idxCD (+0x98, read as the side) when there is a campaign,
// else 0; in a network game the side (+0xBC) of the first node's
// country, a random country (-3) counting as country 0.
int Player_Side(int campaignIndex)
{
	if (SessionClass::Instance.GameMode == 0) { // 0xA8B238
		if (campaignIndex == -1) {
			return 0;
		}
		return CampaignClass::ArrayItems[campaignIndex]->idxCD; // 0xA83CFC; +0x98
	}
	int country = NodeNameType::Array.Items[0]->Country; // 0xA8DA78; +0x4B
	if (country == -3) {
		country = 0;
	}
	return HouseTypeClass::ArrayItems[country]->SideIndex; // 0xA83C9C; +0xBC
}

// The ticks left on a timer of the system clock: TimeLeft less the ticks
// since StartTime, at least 0; the whole TimeLeft while it is stopped.
// (The executable inlines this.)
int Ticks_Left(int startTime, int timeLeft)
{
	if (startTime == -1) {
		return timeLeft;
	}
	int const elapsed = static_cast<int>(SystemTimer::GetTime()) - startTime; // 0x6C8C40
	return elapsed < timeLeft ? timeLeft - elapsed : 0;
}

// swprintf (0x7CA564) into a buffer of `capacity` characters (unbounded
// in the executable).
void Format_Wide(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

// _splitpath (0x7CB673) for the file name alone: what follows the drive
// ("X:") and the last '\\' or '/', up to the last '.' after them; cut at
// `size` - 1 characters (the executable's buffer is 28 bytes and not
// checked).
void File_Name_Of(char const * path, char * name, std::size_t size)
{
	if (path[0] != 0 && path[1] == ':') {
		path += 2;
	}
	char const * start = path;
	char const * dot = nullptr;
	for (char const * p = path; *p != 0; ++p) {
		if (*p == '/' || *p == '\\') {
			start = p + 1;
		} else if (*p == '.') {
			dot = p;
		}
	}
	char const * end = (dot != nullptr && dot >= start) ? dot : start + std::strlen(start);
	std::size_t length = static_cast<std::size_t>(end - start);
	if (length > size - 1) {
		length = size - 1;
	}
	std::memcpy(name, start, length);
	name[length] = 0;
}

// strcat (unbounded in the executable): cut at the buffer's end here.
void Append(char * buffer, std::size_t size, char const * tail)
{
	std::size_t length = std::strlen(buffer);
	for (; length + 1 < size && *tail != '\0'; ++length, ++tail) {
		buffer[length] = *tail;
	}
	buffer[length] = '\0';
}

// INIClass's present test inlined (GetSection for a null key, GetEntry
// otherwise; the keys here are never null).
bool Is_Present(INIClass & ini, char const * section, char const * key)
{
	return ini.GetEntry(section, key) != nullptr; // 0x526B10
}

// wcsncpy (0x7CA422): up to `count` characters, the rest padded with 0.
void Copy_Wide(WideChar * to, WideChar const * from, std::size_t count)
{
	std::size_t i = 0;
	for (; i < count && from[i] != 0; ++i) {
		to[i] = from[i];
	}
	for (; i < count; ++i) {
		to[i] = 0;
	}
}

// wcsncmp (0x7CB4CC).
int Compare_Wide(WideChar const * a, WideChar const * b, std::size_t count)
{
	for (std::size_t i = 0; i < count; ++i) {
		if (a[i] != b[i]) {
			return a[i] < b[i] ? -1 : 1;
		}
		if (a[i] == 0) {
			return 0;
		}
	}
	return 0;
}

// The map's MISSIONMD.INI entry, the section named after FileName: the
// shown name, the briefing (its label looked up), UIName with the name
// looked up and the saved game's label "<UIName>Sav", the loading
// screen's message, briefing, positions and pictures.
void Read_Mission_Entry(ScenarioClass * scenario, INIClass & mission)
{
	char const * const section = scenario->FileName; // +0x125C
	scenario->Name[0] = 0; // +0x1360
	if (Is_Present(mission, section, "Name")) { // 0x817854
		mission.ReadUnicodeString(section, "Name", EmptyWide, scenario->Name, 0x2D); // 0x528F00
	}
	scenario->Briefing[0] = 0; // +0x1450
	if (Is_Present(mission, section, "Briefing")) { // 0x839718
		mission.ReadString(section, "Briefing", EmptyNarrow, scenario->BriefingCSF, 0x20); // +0x1C50
		if (scenario->BriefingCSF[0] != '\0') { // repne scasb, compared with -2
			WideChar const * const text = StringTable::LoadString(scenario->BriefingCSF, nullptr, ScenarioCpp, 0xC5F); // 0x734E60
			Copy_Wide(scenario->Briefing, text, 0x400);
			scenario->Briefing[0x3FF] = 0; // +0x1C4E
		}
	}
	scenario->UIName[0] = '\0'; // +0x13BA
	if (Is_Present(mission, section, "UIName")) { // 0x81784C
		mission.ReadString(section, "UIName", EmptyNarrow, scenario->UIName, 0x20);
		if (scenario->UIName[0] != '\0') {
			WideChar const * const name = StringTable::LoadString(scenario->UIName, nullptr, ScenarioCpp, 0xC6B);
			Copy_Wide(scenario->Name, name, 0x2D);
			scenario->Name[0x2C] = 0; // +0x13B8
			char label[0x24]; // the stack buffer (36 bytes); sprintf "%sSav" (0x83DC4C), cut here
			std::snprintf(label, sizeof(label), "%sSav", scenario->UIName);
			WideChar const * const saved = StringTable::LoadString(label, nullptr, ScenarioCpp, 0xC6F);
			Copy_Wide(scenario->UINameLoaded, saved, 0x2D); // +0x13DA
			WideChar const missing[] = {'M', 'I', 'S', 'S', 'I', 'N', 'G', ':', 0}; // 0x83DC38
			if (Compare_Wide(scenario->UINameLoaded, missing, 8) == 0) {
				Copy_Wide(scenario->UINameLoaded, scenario->Name, 0x2D);
			}
			scenario->UINameLoaded[0x2C] = 0; // +0x1432
		}
	}
	scenario->LSLoadMessage[0] = '\0'; // +0x362C
	if (Is_Present(mission, section, "LSLoadMessage")) { // 0x83DC28
		mission.ReadString(section, "LSLoadMessage", EmptyNarrow, scenario->LSLoadMessage, 0x1F);
	}
	scenario->LSBrief[0] = '\0'; // +0x364B
	if (Is_Present(mission, section, "LSLoadBriefing")) { // 0x83DC18
		mission.ReadString(section, "LSLoadBriefing", EmptyNarrow, scenario->LSBrief, 0x1F);
	}
	if (Is_Present(mission, section, "LS640BriefLocX")) { // 0x83DC08
		scenario->LS640BriefLocX = mission.ReadInteger(section, "LS640BriefLocX", scenario->LS640BriefLocX); // +0x366C
	}
	if (Is_Present(mission, section, "LS640BriefLocY")) { // 0x83DBF8
		scenario->LS640BriefLocY = mission.ReadInteger(section, "LS640BriefLocY", scenario->LS640BriefLocY); // +0x3670
	}
	if (Is_Present(mission, section, "LS800BriefLocX")) { // 0x83DBE8
		scenario->LS800BriefLocX = mission.ReadInteger(section, "LS800BriefLocX", scenario->LS800BriefLocX); // +0x3674
	}
	if (Is_Present(mission, section, "LS800BriefLocY")) { // 0x83DBD8
		scenario->LS800BriefLocY = mission.ReadInteger(section, "LS800BriefLocY", scenario->LS800BriefLocY); // +0x3678
	}
	scenario->LS640BkgdName[0] = '\0'; // +0x367C
	if (Is_Present(mission, section, "LS640BkgdName")) { // 0x83DBC8
		mission.ReadString(section, "LS640BkgdName", EmptyNarrow, scenario->LS640BkgdName, 0x40);
	}
	scenario->LS800BkgdName[0] = '\0'; // +0x36BC
	if (Is_Present(mission, section, "LS800BkgdName")) { // 0x83DBB8
		mission.ReadString(section, "LS800BkgdName", EmptyNarrow, scenario->LS800BkgdName, 0x40);
	}
	scenario->LS800BkgdPal[0] = '\0'; // +0x36FC
	if (Is_Present(mission, section, "LS800BkgdPal")) { // 0x83DBA8
		mission.ReadString(section, "LS800BkgdPal", EmptyNarrow, scenario->LS800BkgdPal, 0x40);
	}
}

// The player's side in a campaign: the house [Basic] Player names
// (Americans by default), the side of its country; 0 for a name no house
// has or an index past the count (compared with ArrayCount, not below
// it: quirk kept, the index equal to the count reads the slot past the
// last house).
int Campaign_Player_Side(CCINIClass & ini)
{
	char player[0x20];
	ini.ReadString("Basic", "Player", "Americans", player, 0x20); // 0x82BF9C, 0x82BFA4, 0x83DB9C
	int const index = HouseClass::FindIndexByName(player); // 0x50C170
	if (index == -1 || HouseClass::ArrayCount < index) { // 0xA80238
		return 0;
	}
	return HouseClass::ArrayItems[index]->Type->SideIndex; // 0xA8022C; +0x34, +0xBC
}

} // namespace

// gamemd 0x684620 ScenarioClass::Read_Scenario(char const *) (?)
bool ScenarioClass::Read_Scenario(char const * scenarioName)
{
	char name[0x104]; // the 260-byte stack copy (unbounded there)
	Copy_Name(name, sizeof(name), scenarioName);
	Unsorted::CurrentFrame = 0; // 0xA8ED84
	Set_Loading_Byte(Instance, true); // 0xA8B230; +0x3598
	++Unsorted::ScenarioInit; // 0xA8E7AC
	std::size_t const length = std::strlen(name);
	// The last four characters against ".SED" (0x83DA88; _stricmp). A
	// name shorter than four characters is compared from before the
	// buffer in the executable; from its start here.
	char const * const tail = length >= 4 ? name + length - 4 : name;
	if (Game_stricmp(tail, ".SED") == 0) {
		Instance->IsRandom = true; // +0x34BD
		Debug::Log("Scen->IsRandom = true\n"); // 0x83DA70
	} else {
		Instance->IsRandom = false;
		Debug::Log("Scen->IsRandom = false\n"); // 0x83DA58
	}

	SessionClass & session = SessionClass::Instance; // 0xA8B238
	LoadProgressManager * manager = nullptr;
	if (!Unsorted::ArmageddonMode) { // 0xA8ED6B
		int players = 1;
		if (session.GameMode != 0 && session.GameMode != 5) {
			players = NodeNameType::Array.Count; // 0xA8DA84
		}
		ProgressScreenClass & screen = ProgressScreenClass::Instance; // 0xAC4F58
		screen.Start(100.0, static_cast<char>(players), nullptr); // 0x642A60
		WideChar caption[0x84]; // the 264-byte stack buffer
		void * startSpot = nullptr;
		if (session.GameMode == 4 && WOL::Tournament != 0) { // 0xB779C4
			WideChar const * const format = StringTable::LoadString("TXT_GAME_ID", nullptr, ScenarioCpp, 0x4AF); // 0x83DA4C
			Format_Wide(caption, sizeof(caption) / sizeof(caption[0]), format, WOL::WOLGameID); // 0x7CA564; 0xB779D4
			startSpot = caption;
		}
		LoadProgressManager::Make_Instance(); // 0x552A40 answers the manager
		manager = LoadProgressManager::Instance;
		manager->Layout(); // 0x552B10
		screen.Attach_Sink(manager); // 0x643E80
		int const side = Player_Side(Instance->CampaignIndex); // +0x34CC
		Instance->PlayerSideIndex = side; // +0x34B8
		screen.SetSide(side); // 0x642B10
		LoadProgressManager::Make_Instance();
		LoadProgressManager::Instance->LoadArchives(); // 0x552CC0
		if (session.GameMode == 0) {
			screen.LoadShape("SPLDBR.SHP", nullptr, reinterpret_cast<std::intptr_t>(OwnerDraw::GetSplashBarConvert())); // 0x83DA40; 0x72B380
		} else {
			screen.LoadShape("PROGBARM.SHP", nullptr, 0); // 0x83DA30
		}
		char const network = session.GameMode != 0;
		Point2D position;
		manager->BarPosition(&position); // 0x552BE0
		screen.SetLayout(position.X, position.Y, startSpot, network, network); // 0x642C80
		screen.SetField78(manager->BarLimit()); // 0x552C90, 0x642DF0
		WinsockInterfaceClass * const winsock = WinsockInterfaceClass::Instance; // 0x887628
		if (winsock != nullptr && session.GameMode == 4 && NodeNameType::Array.Count > 1) {
			Debug::Log("Setting addresses for UDP broadcast\n"); // 0x83DA08
			winsock->Slot_12(); // slot 12
			// The 32-byte buffer starts as "xxx.xxx.xxx.xxx" (0x82E108) and
			// zeros; the address formatted over it.
			char address[0x20] = "xxx.xxx.xxx.xxx";
			for (int i = 1; i < NodeNameType::Array.Count; ++i) {
				unsigned char network[4];
				unsigned char node[6];
				reinterpret_cast<IPXAddressClass const *>(NodeNameType::Array.Items[i]->Address)->Get(network, node); // +0x28; 0x53EDA0
				std::snprintf(address, sizeof(address), "%d.%d.%d.%d", node[0], node[1], node[2], node[3]); // 0x83D9FC
				Debug::Log("Adding broadcast address %s\n", address); // 0x83D9DC
				winsock->Slot_11(address, session.Ports[i]); // slot 11; 0xA8E2B2
			}
		}
	}

	bool read;
	if (!Instance->IsRandom) {
		read = Read_Scenario_INI(name, true); // 0x686730
	} else {
		read = MapSeedClass::Instance.Load(name); // 0xABDFD8; 0x597A10
		if (read) {
			MapSeedClass::Instance.Generate(false, nullptr); // 0x598960
			Prepare_Houses(true); // 0x686890
		}
		Copy_Name(Instance->FileName, sizeof(Instance->FileName), name); // +0x125C
	}
	if (!RulesClass::Instance->Shroud) { // 0x8871E0; +0x14AE
		MapClass::Instance.ClearShroud(nullptr); // 0x577F30
	}
	if (!read) {
		Debug::Log("Error - Unable to read scenario: %s\n", name); // 0x83D9B4
		Fade_Palette_To(FileSystem::TEMPERAT_PAL, 7, &Game::CallBack); // 0x4A3C30; 0x885780, 0x48D080
		WideChar const caption[] = {' ', 0}; // 0x82083C
		WWMessageBox box(caption);
		WideChar const * const button = StringTable::LoadString("TXT_OK", nullptr, ScenarioCpp, 0x50D); // 0x825FB0
		WideChar const * const text = StringTable::LoadString("TXT_UNABLE_READ_SCENARIO", nullptr, ScenarioCpp, 0x50D); // 0x831AF0
		box.Process(text, button, nullptr, nullptr, false); // 0x5D3490
		--Unsorted::ScenarioInit;
		Set_Loading_Byte(Instance, false);
		if (manager != nullptr) {
			ProgressScreenClass::Instance.Attach_Sink(nullptr);
			LoadProgressManager::Delete_Instance(); // 0x552AA0
		}
		return false;
	}

	RectangleStruct const & view = DSurface::ViewBounds; // 0x886FA0
	MessageListClass::Instance.Init(view.X + 3, view.Y, 6, 0x62, 0xE, -1, -1, 0, 0x14, 0x62, view.Width - 6); // 0xA8BC60; 0x5D3A60
	Finish_Start(); // 0x684C30
	if (session.GameMode == 3 || session.GameMode == 4) {
		session.SetProgress(99); // 0x69AE90
		if (session.GameMode == 4 && Game::Network::UseRouteServer) { // 0xA8DBA0
			OwnerTalkClass::Instance.Wait_For_Router(15000, true); // 0xB052D0; 0x664610
		}
	}
	session.SetProgress(Loaded_Percent());
	session.SawCompletion = false; // 0xA8B8C1
	session.OutOfSync = false;     // 0xA8B8C2
	bool const allThere = Wait_For_Players_Loaded(); // 0x684370
	if (session.GameMode == 4) {
		session.Ally_Tournament_Squads(); // 0x69B170
	}
	--Unsorted::ScenarioInit;
	if (!Unsorted::ArmageddonMode && allThere) {
		Game::CallBack(); // 0x48D080
		ProgressScreenClass & screen = ProgressScreenClass::Instance;
		// Every player's bar pushed to the end until the mean share is 1
		// (fcomp against 1.0 at 0x7E1718).
		while (screen.GetMeanShare() < 1.0) { // 0x6433D0
			for (int i = 0; i < NodeNameType::Array.Count; ++i) {
				screen.SetPlayerProgress(i, 100.0, -1, -1); // 0x643C50
			}
		}
	}
	Set_Loading_Byte(Instance, false);
	ProgressScreenClass::Instance.Stop(); // 0x642AD0
	if (manager != nullptr) {
		ProgressScreenClass::Instance.Attach_Sink(nullptr);
		// Quirk kept: here the manager's destructor body alone runs
		// (0x554370): the object is neither freed nor forgotten, so
		// LoadProgressManager::Instance keeps naming it, its pictures and
		// archives released and their pointers null.
		manager->~LoadProgressManager();
	}
	for (int i = HouseClass::ArrayCount - 1; i >= 0; --i) { // 0xA80238
		HouseClass::ArrayItems[i]->RecordStartingForces(); // 0x50D610
	}
	return true;
}

// gamemd 0x684370 ScenarioClass::Wait_For_Players_Loaded() (?)
bool ScenarioClass::Wait_For_Players_Loaded()
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode == 0 || session.GameMode == 5) {
		return true;
	}
	// Three reads of the clock: the first one's timer is overwritten
	// before it is used.
	SystemTimer::GetTime(); // 0x6C8C40
	int resendStart = static_cast<int>(SystemTimer::GetTime());
	int resendLeft = 300;
	int giveUpStart = static_cast<int>(SystemTimer::GetTime());
	int giveUpLeft = 3600;
	ProgressScreenClass & screen = ProgressScreenClass::Instance; // 0xAC4F58
	double last = screen.GetMeanShare(); // 0x6433D0
	for (;;) {
		InputManagerClass::Instance->Check(); // 0x87F770; 0x54F000
		Game::CallBack(); // 0x48D080
		if (session.GameMode == 1 && WinModemClass::Instance != nullptr) { // 0xB72D20
			if ((WinModemClass::Instance->Get_Modem_Status() & 0x80) == 0) { // slot 3
				Debug::Log("Carrier Detect is false. Aborting load wait\n"); // 0x83D984
				return false;
			}
		}
		if (Ticks_Left(giveUpStart, giveUpLeft) <= 0) {
			int player = 1;
			for (int i = 1; i < NodeNameType::Array.Count; ++i, ++player) { // 0xA8DA84
				if (screen.GetPlayerShare(player) < 0.999) { // 0x643E90; 0x7F0E68
					NodeNameType * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
					Debug::Log("Player %s failed to make it into the game. Dropping %s\n", WideToCharRing(node->Name),
						WideToCharRing(node->Name)); // 0x83D94C; 0x7350C0
					int const house = node->HouseIndex; // +0x6F
					SessionClass::Destroy_Connection(house, 1); // 0x5DA750
					if (session.Am_I_Master(HouseClass::ArrayItems[house])) { // 0x697E70
						session.MasterPlayerID = -1; // 0xA8E2AC
						for (WideChar & c : session.MasterPlayerName) { // 0xA8E258, 42 bytes
							c = 0;
						}
					}
					--i; // the node is gone: the next one moved into its place
				}
			}
			return false;
		}
		double const share = screen.GetMeanShare();
		if (!(share < 0.9995)) { // 0x7F0E70
			session.SetProgress(Loaded_Percent()); // 0x69AE90
			return true;
		}
		if (share != last) {
			giveUpStart = static_cast<int>(SystemTimer::GetTime());
			giveUpLeft = 7200;
			last = share;
		}
		if (Ticks_Left(resendStart, resendLeft) <= 0) {
			resendStart = static_cast<int>(SystemTimer::GetTime());
			resendLeft = 60;
			session.SetProgress(Loaded_Percent());
		}
	}
}

// gamemd 0x686730 ScenarioClass::Read_Scenario_INI(char const *, bool) (?)
bool ScenarioClass::Read_Scenario_INI(char const * name, bool)
{
	CD check; // on the stack, its vtable (0x7E4C30) alone written
	if (!check.ForceAvailable(Game::RequiredCD)) { // 0x81C1D0; slot 0 (0x4790E0) called directly
		return false;
	}
	Unsorted::CurrentFrame = 0; // 0xA8ED84
	CCINIClass ini;         // the constructor inline (0x52ACE0, 0x49EA10)
	CCFileClass file(name); // 0x4739F0
	Debug::Log("Read_Scenario_INI - Filename is %s\n", name); // 0x83DB6C
	if (ini.ReadCCFile(&file, true, false) == 0) { // 0x4741F0
		Debug::Log("Scenario ini load failed!\n"); // 0x83DB50
		return false;
	}
	Copy_Name(Instance->FileName, sizeof(Instance->FileName), name); // +0x125C
	return ReadScenarioINI(ini, false); // 0x686B20
}

namespace {

// ReadScenarioINI from the scenario flags' copy onward (the executable's
// one body; split here for its length): everything the map holds besides
// its header, then the houses, the inactive objects, the flags, the laser
// fences and the radar. `mission` and `file` are the frame's.
void Read_Remaining(CCINIClass & ini, bool random, CCINIClass & mission, CCFileClass & file)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode != 0 && !session.Config.BridgeDestruction) { // 0xA8B260
		EventClass::SpecialFlags &= ~static_cast<unsigned>(ScenarioFlag::DestroyableBridges); // and ah, 0x7F
	}
	ScenarioFlags::Nothing(EventClass::SpecialFlags); // 0x6B8B10, on 0xA8E960
	Game::CallBack(); // 0x48D080
	TeamTypeClass::LoadFromINIList(&CCINIClass::INI_AI, 1); // 0x887128; 0x6F19B0
	TeamTypeClass::LoadFromINIList(&ini, 0);
	ScriptTypeClass::LoadFromINIList(&CCINIClass::INI_AI, 1); // 0x691970
	ScriptTypeClass::LoadFromINIList(&ini, 0);
	TaskForceClass::LoadFromINIList(&CCINIClass::INI_AI, 1); // 0x6E8220
	TaskForceClass::LoadFromINIList(&ini, 0);
	TriggerTypeClass::LoadFromINIList(&ini); // 0x7275D0
	TagTypeClass::LoadFromINIList(&ini);     // 0x6E5ED0
	AITriggerTypeClass::LoadFromINIList(&CCINIClass::INI_AI, 1); // 0x41F2E0
	AITriggerTypeClass::LoadFromINIList(&ini, 0);
	TeamTypeClass::ProcessAllTaskforces(); // 0x6F2040
	session.SetProgress(0x3C); // 0x69AE90
	DisplayClass::Instance.DisplayClass::LoadFromINI(ini); // 0x87F7E8; 0x4ACE70
	Game::CallBack();
	TubeClass::Read_INI(ini); // 0x7283C0
	BuildingTypeClass::Init_ToTile(); // 0x465CC0
	MapClass::Instance.RedrawSidebar(2); // 0x4F42F0
	session.SetProgress(0x46);
	Game::CallBack();
	OverlayClass::Read_INI(ini); // 0x5FD2E0
	Game::CallBack();
	MapClass::Instance.CellIteratorReset(); // 0x578350
	for (CellClass * cell = MapClass::Instance.CellIteratorNext(); cell != nullptr; cell = MapClass::Instance.CellIteratorNext()) {
		cell->RecalcAttributes(-1); // 0x47D2B0
	}
	OverlayClass::Rebuild_Veins(); // 0x5FDDF0
	TerrainClass::Read_INI(ini);   // 0x71CA70
	Game::CallBack();
	VeinholeMonsterClass::InitVeinGrowthData(true); // 0x74DE90
	TiberiumClass::InitAllGrowthLogic(); // 0x722D00
	TiberiumClass::InitAllSpreadLogic(); // 0x722240
	session.SetProgress(0x48);
	RadarClass::Instance.sub_654650(); // 0x654650
	UnitClass::ReadINI(&ini); // 0x743270
	Game::CallBack();
	session.SetProgress(0x4A);
	AircraftClass::ReadINI(&ini); // 0x41B110
	Game::CallBack();
	InfantryClass::ReadINI(&ini); // 0x51FB00
	Game::CallBack();
	session.SetProgress(0x4C);
	// The buildings are read with relighting off (0x829AE4), then it is on.
	LightSourceClass::LightingEnabled = false;
	BuildingClass::ReadINI(&ini); // 0x44F820
	Game::CallBack();
	session.SetProgress(0x4E);
	LightSourceClass::LightingEnabled = true;
	Game::CallBack();
	SmudgeClass::Read_INI(ini); // 0x6B4C80
	Game::CallBack();
	if (session.GameMode == 5 && ScenarioClass::ReadSkirmishRules) { // 0xA8ED91
		file.Close(); // 0x473CE0
		file.SetFileName("TMCJ4F.INI"); // 0x83DB90
		if (file.Exists(false)) { // 0x473C50, compared with 1
			mission.ReadCCFile(&file, false, false); // 0x4741F0
			RulesClass::Instance->Read_File(&mission); // 0x668BF0
		}
	}
	session.SetProgress(0x52);
	Game::CallBack();
	MapClass::Instance.unknown_134 = MapClass::Instance.Overpass(false); // 0x568BB0; 0x87F91C
	session.SetProgress(0x56);
	Game::CallBack();
	BeaconManagerClass::Instance.LoadArt(); // 0x89C3B0; 0x4309D0
	session.SetProgress(0x5A);
	Game::CallBack();
	if (session.GameMode != 0 && !random) {
		ScenarioClass::Prepare_Houses(ini.ReadBool("Basic", "Official", false)); // 0x5295F0; 0x686890
	}
	Game::CallBack();
	SwizzleManagerClass::Instance.Reset(); // 0xB0C110; 0x6CF230
	session.SetProgress(0x60);
	Game::CallBack();
	AbstractClass::RemoveAllInactive(); // 0x725C70
	if (session.GameMode != 0) {
		ScenarioClass::Instance->SpecialFlags = EventClass::SpecialFlags; // +0x00; 0xA8E960
	}
	// The laser fences are built with ScenarioInit 0; it is put back one
	// lower (this function's own count).
	int const init = Unsorted::ScenarioInit; // 0xA8E7AC
	Unsorted::ScenarioInit = 0;
	BuildingClass::BuildAllLaserFences(); // 0x452D40
	Unsorted::ScenarioInit = init - 1;
	session.SetProgress(0x62);
	Game::CallBack();
	RadarClass::Instance.unknown_cells_1224.Clear(); // 0x880A0C, slot 3
	if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0) {
		MapClass::Instance.FogUnrevealedCells(); // 0x5866C0
	}
	RadarEventClass::FreeAllAgain(); // 0x660B00
	RadarClass::Instance.sub_657CE0(); // 0x657CE0
}

} // namespace

// The steps, in the executable's order:
//  1. ScenarioInit counted up. A campaign makes two passes over steps
//     2..6 (the first without Clear_Scenario); any other game one, after
//     Clear_Scenario.
//  2. The difficulty: the options' (campaign, FogOfWar cleared from the
//     flags and their copy) or the session's AIDifficulty (FogOfWar from
//     the session's option); InitTime and Official from [Basic].
//  3. In a campaign: on the second pass the map's own <name>.INI (when it
//     exists) read into the rules; then the map's MISSIONMD.INI entry.
//  4. The starting houses forgotten (HouseIndices -1).
//  5. In a network game: the waypoints, the random map's start cells
//     copied to waypoints 0..7, the rules' countries and general part,
//     every country's rules, AssignHouses, the map made ([Map] Size,
//     default 1,1,50,50), the start points (not for a random map), the
//     visible rectangle ([Map] LocalSize), the game mode's start
//     positions (slot 32, `official`) and its house base cells
//     (NetShare::Assign_Starting_Points, 0x5EE9D0, for game mode kind 2,
//     else slot 33).
//  6. The load-progress manager drawn, the progress 3.
//  7. The swizzle manager reset, a new tactical view (its bounds the
//     view's), the theater ([Map] Theater) set up, the advanced command
//     bar read (multiplayer outside a campaign or skirmish), Rules::Init
//     with the rules INI, the global variable names (the rules' first 50
//     [VariableNames]), the map's own rules read (Read_File).
//  8. The player's side (PlayerSideIndex) and its archives; the [Basic]
//     part (Read_Basic); in a campaign the side again from [Basic] Player
//     (the archives must load), else the game mode's slot 31.
//  9. Everything else of the map: the team types, scripts, task forces
//     (the AI INI's, then the map's), triggers, tags, AI triggers, the
//     views, tubes, building tiles, overlays, cells, veins, terrain,
//     tiberium, the radar, the objects (units, aircraft, infantry,
//     buildings without relighting, smudges), a skirmish's TMCJ4F.INI,
//     the overpasses, the beacon art, the houses' preparation, the swizzle
//     reset, the inactive objects removed, the flags from their copy, the
//     laser fences (ScenarioInit 0 meanwhile), the radar's dirty cells, the
//     fog, the radar events and the radar picture.
// gamemd 0x686B20 ScenarioClass::ReadScenarioINI(CCINIClass &, bool) (?)
bool ScenarioClass::ReadScenarioINI(CCINIClass & ini, bool random)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	bool firstPass = session.GameMode == 0; // the byte at +0x0E of the frame
	++Unsorted::ScenarioInit; // 0xA8E7AC
	Debug::Log("Clearing old scenario\n"); // 0x83DC74
	unsigned const fogOfWar = static_cast<unsigned>(ScenarioFlag::FogOfWar);

	bool official = false;
	// The mission INI and its file live on the frame from each pass's
	// start; a second pass destroys and makes them again.
	std::optional<CCINIClass> mission;
	std::optional<CCFileClass> file;
	for (;;) {
		if (!firstPass) {
			Clear_Scenario(); // 0x6851F0
		}
		ScenarioClass * const scenario = Instance; // 0xA8B230
		if (session.GameMode == 0) {
			int const difficulty = GameOptionsClass::Instance.Difficulty; // 0xA8EB64
			scenario->Difficulty1 = difficulty;     // +0x60C
			scenario->Difficulty2 = 2 - difficulty; // +0x610
			scenario->SpecialFlags &= ~fogOfWar;
			EventClass::SpecialFlags &= ~fogOfWar; // 0xA8E960
		} else {
			scenario->Difficulty1 = session.Config.AIDifficulty; // 0xA8B278
			scenario->Difficulty2 = 2 - scenario->Difficulty1;
			unsigned const fog = session.Config.FogOfWar ? fogOfWar : 0u; // 0xA8B31F, bit 0
			scenario->SpecialFlags = (scenario->SpecialFlags & ~fogOfWar) | fog;
			EventClass::SpecialFlags = (EventClass::SpecialFlags & ~fogOfWar) | fog;
		}
		scenario->InitTime = ini.ReadInteger("Basic", "InitTime", 10000); // 0x82BF9C, 0x83DC68; +0x359C
		official = ini.ReadBool("Basic", "Official", false); // 0x83DC5C
		mission.emplace(); // the CCINIClass constructor inline (vtable 0x7E1AF4)
		file.emplace();    // CCFileClass() 0x473A80
		if (session.GameMode == 0) {
			if (!firstPass) {
				char own[0x1C + 4]; // the 28-byte name buffer and the extension after it
				File_Name_Of(scenario->FileName, own, 0x1C); // _splitpath 0x7CB673
				Append(own, sizeof(own), ".INI"); // 0x83DC54
				file->SetFileName(own); // 0x473FC0
				if (file->Exists(false)) { // 0x473C50
					mission->ReadCCFile(&*file, false, false); // 0x4741F0
					RulesClass::Instance->Read_File(&*mission); // 0x668BF0
				}
				file->Close(); // 0x473CE0
			}
			file->SetFileName("MISSIONMD.INI"); // 0x839724
			if (file->Exists(false)) {
				mission->ReadCCFile(&*file, false, false);
				Read_Mission_Entry(scenario, *mission);
				if constexpr (Library::Points) {
					// LIBRARY Delta4 [Defaults] DefaultLS*=, Ranking.*= (Phobos 0.4).
					Library::Delta4::Mission_Entry(scenario, &*mission);
				}
			}
		}
		for (int & index : scenario->HouseIndices) { // +0x1180 .. +0x11C0
			index = -1;
		}
		if (session.GameMode != 0) {
			scenario->ReadWaypoints(ini); // 0x68BDC0
			if (scenario->IsRandom) {
				for (int i = 0; i < 8; ++i) { // +0x11C0 to +0x632, 0x20 bytes
					scenario->Waypoints[i] = scenario->HouseHomeCells[i];
				}
			}
			RulesClass::Instance->Read_Countries(CCINIClass::INI_Rules); // 0x887048; 0x6722F0
			RulesClass::Instance->Read_General(CCINIClass::INI_Rules); // 0x66D530
			for (int i = 0; i < HouseTypeClass::ArrayCount; ++i) { // 0xA83CA8
				HouseTypeClass::ArrayItems[i]->LoadFromINI(CCINIClass::INI_Rules); // slot 25
			}
			AssignHouses(); // 0x687F10
			int const size[4] = {1, 1, 50, 50};
			int rect[4];
			ini.Read4Integers(rect, "Map", "Size", size); // 0x81FFF0, 0x820178; 0x527CC0
			RectangleStruct const map{rect[0], rect[1], rect[2], rect[3]};
			RadarClass::Instance.RadarClass::CreateEmptyMap(map, true, 0, true); // 0x87F7E8; 0x653F50
			if (!Instance->IsRandom) {
				Instance->ReadStartPoints(ini); // 0x689D30
			}
			int local[4];
			ini.Read4Integers(local, "Map", "LocalSize", &MapClass::Instance.VisibleRect.X); // 0x820164; the map's VisibleRect (0x87F8E4) as the default
			RadarClass::Instance.SetVisibleRect(RectangleStruct{local[0], local[1], local[2], local[3]}); // 0x654490
			session.MPGameMode->StartingPositionsToHouseBaseCells(official); // 0xA8B23C; slot 32
			if (session.unknown_0C == 2) { // 0xA8B244
				NetShare::Assign_Starting_Points(official); // 0x5EE9D0
			} else {
				session.MPGameMode->StartingPositionsToHouseBaseCells2(official); // slot 33
			}
		}
		LoadProgressManager::Make_Instance(); // 0x552A40
		LoadProgressManager::Instance->Draw(); // 0x552D60
		session.SetProgress(3); // 0x69AE90
		if (!firstPass) {
			break;
		}
		firstPass = false;
		file.reset();    // 0x43AE50, 0x431B80
		mission.reset(); // 0x5256F0
	}

	SwizzleManagerClass::Instance.Reset(); // 0xB0C110; 0x6CF230
	if (TacticalClass::Instance != nullptr) { // 0x887324
		delete TacticalClass::Instance; // slot 8 with 1
	}
	TacticalClass::Instance = GameNew<TacticalClass>(); // 0xE18 bytes; 0x6D1C20
	TacticalClass::Instance->SetViewBound(&DSurface::ViewBounds); // 0x886FA0; 0x6D5F60, unchecked
	Instance->Theater = ini.ReadTheater("Map", "Theater", 0); // 0x818658; 0x475870; +0x1258
	Theater::Init(Instance->Theater); // 0x5349C0
	session.SetProgress(0x1E);
	bool const multiplayer = session.GameMode != 0 && session.GameMode != 5;
	RulesClass::Instance->Read_AdvancedCommandBar(&CCINIClass::INI_UIMD, multiplayer); // 0x887208; 0x674650
	session.SetProgress(0x1F);
	RulesClass::Instance->Init(CCINIClass::INI_Rules); // 0x6686C0
	session.SetProgress(0x23);
	Game::CallBack(); // 0x48D080
	{
		// The global variables' names from the rules INI (the first 50 of
		// [VariableNames], each key's atoi the index; not checked, as in
		// the executable: an index outside 0..49 writes past the array).
		ScenarioClass * const scenario = Instance;
		CCINIClass & rules = *CCINIClass::INI_Rules;
		int count = rules.GetKeyCount("VariableNames"); // 0x83D824; 0x526960
		if (count >= 0x32) {
			count = 0x32;
		}
		for (int i = 0; i < count; ++i) {
			char const * const key = rules.GetKeyName("VariableNames", i); // 0x526CC0
			int const index = std::atoi(key); // 0x7C9BFD
			if constexpr (Fixes::Enabled) {
				// FIX ReadScenarioVariableIndex: the executable writes the
				// name of a [VariableNames] key outside 0 .. 49 past the
				// global variables (into the scenario's fields after them);
				// this passes the key over.
				if (index < 0 || index >= GlobalVariableCount) {
					continue;
				}
			}
			rules.ReadString("VariableNames", key, nullptr, scenario->GlobalVariables[index].Name, 0x28); // +0x1C88, 0x29 each
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta3 unlimited variables (Phobos 0.3): every key.
			Library::Delta3::Read_Variable_Names(&rules, true);
		}
	}
	Game::CallBack();
	RulesClass::Instance->Read_File(&ini); // 0x668BF0
	session.SetProgress(0x2D);
	NetQueue::SyncKey = 0; // 0xA8E7A8
	int side = Player_Side(Instance->CampaignIndex); // +0x34CC (the Ghidra +0xD33 word)
	bool ready;
	if (session.GameMode == 0) {
		HouseClass::LoadFromINIList(&ini); // 0x5009B0
		side = Campaign_Player_Side(ini);
		Instance->PlayerSideIndex = side; // +0x34B8
		ready = Game::Prepare_Side_Mixfiles(side); // 0x534FA0
	} else {
		Instance->PlayerSideIndex = side;
		ready = Game::Prepare_Side_Mixfiles(side);
	}
	if (ready) {
		session.SetProgress(0x32);
		if (Instance->Read_Basic(ini)) { // 0x689E90
			session.SetProgress(0x3A);
			bool sideReady = true;
			if (session.GameMode == 0) {
				int const player = Campaign_Player_Side(ini);
				sideReady = Game::Prepare_Side_Mixfiles(player);
				if (sideReady) {
					Instance->PlayerSideIndex = player;
				}
			} else {
				Instance->PlayerSideIndex = side;
				if (session.MPGameMode != nullptr) { // 0xA8B23C
					session.MPGameMode->UnfixAlliances(); // slot 31
				}
			}
			if (sideReady) {
				Read_Remaining(ini, random, *mission, *file);
				// The frame's file and mission INI are destroyed after this.
				return true;
			}
		}
	}
	--Unsorted::ScenarioInit;
	return false;
}

// (?) Nothing in the executable writes this byte (0 in its data); with it
// set, a skirmish also reads TMCJ4F.INI into the rules after its map
// (ReadScenarioINI).
bool ScenarioClass::ReadSkirmishRules = false; // 0xA8ED91

// gamemd 0x686890 ScenarioClass::Prepare_Houses(bool) (?)
void ScenarioClass::Prepare_Houses(bool official)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	RulesClass * const rules = RulesClass::Instance; // 0x8871E0
	if (NodeNameType::Array.Count + session.Config.AIPlayers < rules->Players && !Unsorted::ArmageddonMode) { // 0xA8DA84, 0xA8B274; +0x14D0; 0xA8ED6B
		for (int i = 0; i < HouseClass::ArrayCount; ++i) { // 0xA80238
			HouseClass * const house = HouseClass::ArrayItems[i]; // 0xA8022C
			if (!house->IsHumanPlayer && !house->Type->MultiplayPassive && session.Config.AIPlayers < 1) { // +0x1EC; +0x34, +0x1A6
				house->SDDTORAllAndTriggers(); // 0x4FB920
			}
		}
	}
	Game::CallBack(); // 0x48D080
	int const init = Unsorted::ScenarioInit; // 0xA8E7AC
	if (!Unsorted::ArmageddonMode) {
		Unsorted::ScenarioInit = 0;
		if (session.MPGameMode == nullptr) { // 0xA8B23C
			Create_Units(official); // 0x6886B0
		} else {
			session.MPGameMode->StartingPositionsToHouseBaseCells2(official); // slot 33 (+0x84)
			session.MPGameMode->CreateUnits(); // 0x5D6D80
		}
	}
	Unsorted::ScenarioInit = init;
	session.SetProgress(0x5D); // 0x69AE90
	Game::CallBack();
	if (session.Config.Crates) { // 0xA8B261
		int count = rules->CrateMinimum; // +0x1470
		if (count <= session.MPlayerCount) { // 0xA8B54C
			count = session.MPlayerCount;
		}
		if (rules->CrateMaximum <= count) { // +0x1474
			count = rules->CrateMaximum;
		}
		for (; count > 0; --count) {
			MapClass::Instance.PlaceRandomCrate(); // 0x87F7E8; 0x56BD40
		}
	}
	Game::CallBack();
	Center_Views(); // 0x4AC4F0
	HouseClass * const neutral = HouseClass::FindByCountryIndex(HouseTypeClass::FindIndexOfName("Special")); // 0x817318; 0x5117D0, 0x502D30
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i];
		house->Base.Owner = house; // +0x5774
		if (!house->IsHumanPlayer && !house->Type->MultiplayPassive) {
			// The first attack waits the difficulty's AIHateDelays from now.
			// The timer's Clock word gets a stack word nothing wrote (0 here).
			CDTimerClass & hate = house->Unknown_Timer_5640; // +0x5640
			hate.StartTime = Unsorted::CurrentFrame; // 0xA8ED84
			hate.Clock = 0;
			hate.TimeLeft = rules->AIHateDelays.Items[house->AIDifficulty]; // +0x1178; +0x184
			// fild MultiplayerAICM[difficulty]; fmul 0.01 (0x7E3808); fimul
			// the money; _ftol: chopped products, truncated.
			int const money = static_cast<int>(house->Available_Money()); // IHouse slot 6
			double const percent = FPU::Chop_Multiply(static_cast<double>(rules->MultiplayerAICM.Items[house->AIDifficulty]), 0.01); // +0x1308
			house->GiveMoney(FPU::Ftol(FPU::Chop_Multiply(percent, static_cast<double>(money)))); // 0x7C5F00; 0x4F9950
		}
		house->Type->WallOwner = !house->Type->MultiplayPassive; // +0x1A7
		if (house != neutral) {
			house->MakeAlly(neutral, false); // 0x4F9B70
			neutral->MakeAlly(house, false);
		}
	}
	if (session.MPGameMode != nullptr) {
		session.MPGameMode->AllyTeams();   // slot 34 (+0x88)
		session.MPGameMode->vt_entry_8C(); // slot 35 (+0x8C)
	}
	Instance->Assign_Secret_Labs(); // 0xA8B230; 0x68C050
	for (bool & recipient : session.ChatRecipients) { // 0xA8D108, two dword stores of 0x01010101
		recipient = true;
	}
}

// gamemd 0x68C050 ScenarioClass::Assign_Secret_Labs() (?)
void ScenarioClass::Assign_Secret_Labs()
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): each lab draws its own boon.
		if (Library::Gamma1::Assign_Secret_Labs()) {
			return;
		}
	}
	DynamicVectorClass<BuildingClass *> const & labs = BuildingClass::SecretLabs; // 0x8B41E0
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	int const sum = rules->SecretSum; // +0xD54
	if (labs.Count <= 0 || sum <= 0 || sum < labs.Count) {
		return;
	}
	// The executable fills a local DynamicVectorClass<int> with 0 .. sum - 1
	// (AddItem) and, per lab, takes out the entry at the drawn position;
	// but the position itself picks the boon, never the entry's value, so
	// only the list's count matters: it is kept here without the list
	// (the vector's blocks are freed before the return there).
	int left = sum;
	TechnoTypeClass * boon = nullptr; // edi: set once, kept across the labs
	for (int i = 0; i < labs.Count; ++i) {
		int index = Instance->Random.RandomRanged(0, left - 1); // +0x218; 0x65C7E0
		if (index < left) {
			--left;
		}
		// Quirk kept: an index past all three lists leaves the previous
		// lab's boon in place, which this lab is given as well.
		if (index + 1 <= rules->SecretInfantry.Count) { // +0xD10
			boon = rules->SecretInfantry.Items[index]; // +0xD04
		} else {
			index -= rules->SecretInfantry.Count;
			if (index + 1 <= rules->SecretUnits.Count) { // +0xD2C
				boon = rules->SecretUnits.Items[index]; // +0xD20
			} else {
				index -= rules->SecretUnits.Count;
				if (index + 1 <= rules->SecretBuildings.Count) { // +0xD48
					boon = rules->SecretBuildings.Items[index]; // +0xD3C
				}
			}
		}
		if (boon != nullptr) {
			labs.Items[i]->SecretProduction = boon; // 0x8B41E4; +0x6F4
		}
	}
}

namespace {

// A [Lighting] percentage kept in hundredths (or, with `scale` 1000, in
// thousandths): the default is the field over 100 (over 1000, the factor
// a float, 0.001f), the value read times 100 (1000) plus 0.01, truncated.
// Every step chops (FPU), the default too.
int Read_Light(CCINIClass & ini, char const * key, int field, bool thousandths)
{
	double const scale = thousandths ? 1000.0 : 100.0; // 0x7E4658, 0x7E2AC0
	double const factor = thousandths ? static_cast<double>(0.001f) : 0.01; // 0x7F0E78, 0x7E3808
	double const value = ini.ReadDouble("Lighting", key, FPU::Chop_Multiply(field, factor)); // 0x82BF88; 0x5283D0
	return FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(value, scale), 0.01)); // 0x7C5F00
}

} // namespace

// gamemd 0x689E90 ScenarioClass::Read_Basic(CCINIClass &) (?)
bool ScenarioClass::Read_Basic(CCINIClass & ini)
{
	ini.Reset(); // 0x526B00
	ScenarioFlags::Read(SpecialFlags, ini); // 0x6B8CA0 on +0x00

	// [Header]: the playable rectangle and the starting points
	// (Waypoint1 .. WaypointN, each defaulting to its current point).
	StartX = ini.ReadInteger("Header", "StartX", StartX); // 0x83DE68; 0x5276D0; +0x112C
	StartY = ini.ReadInteger("Header", "StartY", StartY); // +0x1130
	Width = ini.ReadInteger("Header", "Width", Width);    // +0x1134
	Height = ini.ReadInteger("Header", "Height", Height); // +0x1138
	NumberStartingPoints = ini.ReadInteger("Header", "NumberStartingPoints", NumberStartingPoints); // +0x113C
	NumCoopHumanStartSpots = ini.ReadInteger("Header", "NumCoopHumanStartSpots", NumCoopHumanStartSpots); // +0x11E4
	// Past the eighth point the default and the store run on past the
	// array (over HouseIndices and on), as in the executable; the points
	// are reached through the array's address so that the compiler keeps
	// those writes.
	Point2D * const points = StartingPoints; // +0x1140
	// LIBRARY Delta4 (Phobos 0.4): none in a campaign map.
	for (int i = 0; i < (Library::Points ? Library::Delta4::Header_Points(NumberStartingPoints) : NumberStartingPoints); ++i) {
		if constexpr (Fixes::Enabled) {
			// FIX ReadBasicPointsPastEight: the executable reads and writes
			// the points past the eighth past the array (over HouseIndices
			// and on), and prints a key past "Waypoint999" into a 12-byte
			// stack buffer (an overrun); this keeps eight points.
			if (i >= 8) {
				break;
			}
			char key[16];
			std::snprintf(key, sizeof(key), "Waypoint%d", i + 1); // 0x83DE24
			Point2D read;
			points[i] = ini.ReadPoint2D(read, "Header", key, points[i]); // 0x529880
			continue;
		}
		char key[12]; // the executable's stack buffer
		std::sprintf(key, "Waypoint%d", i + 1); // 0x83DE24; 0x7C8EF4, unbounded
		Point2D read;
		points[i] = ini.ReadPoint2D(read, "Header", key, points[i]); // 0x529880; past the eighth: past the array
	}

	// [Basic]. The two names default to themselves (the executable passes
	// the field as default and buffer; a copy is handed here, same result).
	char current[sizeof(NextScenario)];
	std::memcpy(current, NextScenario, sizeof(current));
	ini.ReadString("Basic", "NextScenario", current, NextScenario, sizeof(NextScenario)); // 0x82BF9C; 0x528A10; +0x04
	std::memcpy(current, AltNextScenario, sizeof(current));
	ini.ReadString("Basic", "AltNextScenario", current, AltNextScenario, sizeof(AltNextScenario)); // +0x108
	IntroMovie = ini.ReadMovie("Basic", "Intro", IntroMovie); // 0x4757D0; +0x1434
	BriefMovie = ini.ReadMovie("Basic", "Brief", BriefMovie); // +0x1438
	WinMovie = ini.ReadMovie("Basic", "Win", WinMovie);       // +0x143C
	LoseMovie = ini.ReadMovie("Basic", "Lose", LoseMovie);    // +0x1440
	ActionMovie = ini.ReadMovie("Basic", "Action", ActionMovie); // +0x1444
	PostScoreMovie = ini.ReadMovie("Basic", "PostScore", PostScoreMovie); // +0x1448
	PreMapSelectMovie = ini.ReadMovie("Basic", "PreMapSelect", PreMapSelectMovie); // +0x144C
	MultiplayerOnly = ini.ReadBool("Basic", "MultiplayerOnly", MultiplayerOnly); // 0x5295F0; +0x34BC
	TimerInherit = ini.ReadBool("Basic", "TimerInherit", TimerInherit); // +0x34AD
	EndOfGame = ini.ReadBool("Basic", "EndOfGame", EndOfGame);          // +0x34AC
	ThemeIndex = ini.ReadTheme("Basic", "Theme", ThemeIndex); // 0x4758F0; +0x1C70
	NewINIFormat = ini.ReadInteger("Basic", "NewINIFormat", 0); // 0xA8ED7C
	CarryOverMoney = ini.ReadDouble("Basic", "CarryOverMoney", CarryOverMoney); // 0x5283D0; +0x1C78
	if (CarryOverMoney >= 1.0) { // 0x7E1718; a NaN is kept
		CarryOverMoney = 1.0;
	}
	CarryOverCap = ini.ReadInteger("Basic", "CarryOverCap", CarryOverCap); // +0x1C80
	SkipScore = ini.ReadBool("Basic", "SkipScore", SkipScore);             // +0x34AE
	OneTimeOnly = ini.ReadBool("Basic", "OneTimeOnly", OneTimeOnly);       // +0x34AF
	SkipMapSelect = ini.ReadBool("Basic", "SkipMapSelect", SkipMapSelect); // +0x34B0
	TruckCrate = ini.ReadBool("Basic", "TruckCrate", TruckCrate);          // +0x34B1
	TrainCrate = ini.ReadBool("Basic", "TrainCrate", TrainCrate);          // +0x34A5
	FillSilos = ini.ReadBool("Basic", "FillSilos", FillSilos);             // +0x34B2
	IgnoreGlobalAITriggers = ini.ReadBool("Basic", "IgnoreGlobalAITriggers", IgnoreGlobalAITriggers); // +0x34B4
	Percent = ini.ReadInteger("Basic", "Percent", Percent); // +0x1C84
	StartingDropships = ini.ReadInteger("Basic", "StartingDropships", StartingDropships); // +0x34D0
	{
		// The lists with a copy of themselves as default (0x4764F0,
		// 0x475D70), assigned back.
		TypeList<TechnoTypeClass *> const defaults(AllowableUnits);
		TypeList<TechnoTypeClass *> list;
		AllowableUnits = *ini.ReadTechnoTypeList(&list, "Basic", "AllowableUnits", defaults); // +0x34D4
	}
	{
		TypeList<int> const defaults(AllowableUnitMaximums);
		TypeList<int> list;
		AllowableUnitMaximums = *ini.ReadIntegerList(&list, "Basic", "AllowableUnitMaximums", defaults); // +0x34F0
	}
	TiberiumGrowthEnabled = ini.ReadBool("Basic", "TiberiumGrowthEnabled", TiberiumGrowthEnabled); // +0x34A6
	VeinGrowthEnabled = ini.ReadBool("Basic", "VeinGrowthEnabled", VeinGrowthEnabled); // +0x34A7
	IceGrowthEnabled = ini.ReadBool("Basic", "IceGrowthEnabled", IceGrowthEnabled);    // +0x34A8
	TiberiumDeathToVisceroid = ini.ReadBool("Basic", "TiberiumDeathToVisceroid", TiberiumDeathToVisceroid); // +0x34B3
	FreeRadar = ini.ReadBool("Basic", "FreeRadar", FreeRadar); // +0x34A4
	HomeCell = ini.ReadInteger("Basic", "HomeCell", HomeCell); // +0x20C
	AltHomeCell = ini.ReadInteger("Basic", "AltHomeCell", AltHomeCell); // +0x210
	ini.ReadBool("Basic", "CivEvac", false); // 0x83DFD8: read, the answer dropped

	// Quirk kept: the maximums are padded with -1 while the loop count is
	// below the difference recomputed after each one, so only about half
	// the missing maximums are added (the rounded-up half).
	for (int i = 0; i < AllowableUnits.Count - AllowableUnitMaximums.Count; ++i) { // +0x34E4, +0x3500
		AllowableUnitMaximums.AddItem(-1);
	}
	// A count of 0 per maximum appended (to whatever the list held).
	for (int i = 0; i < AllowableUnitMaximums.Count; ++i) {
		DropshipUnitCounts.AddItem(0); // +0x350C
	}

	ReadVariableNames(ini); // 0x689B20
	Game::CallBack(); // 0x48D080

	// [Ranking]: the par times and the texts shown for them.
	ParTimeEasy = ini.ReadTime("Ranking", "ParTimeEasy", ParTimeEasy); // 0x83DFC4; 0x52A760; +0x35A4
	ParTimeMedium = ini.ReadTime("Ranking", "ParTimeMedium", ParTimeMedium); // +0x35A8
	ParTimeDifficult = ini.ReadTime("Ranking", "ParTimeHard", ParTimeDifficult); // +0x35AC
	ini.ReadString("Ranking", "UnderParTitle", "GUI:NoUnderParTitle", UnderParTitle, sizeof(UnderParTitle)); // +0x35B0
	ini.ReadString("Ranking", "UnderParMessage", "GUI:NoUnderParMessage", UnderParMessage, sizeof(UnderParMessage)); // +0x35CF
	ini.ReadString("Ranking", "OverParTitle", "GUI:NoOverParTitle", OverParTitle, sizeof(OverParTitle)); // +0x35EE
	ini.ReadString("Ranking", "OverParMessage", "GUI:NoOverParMessage", OverParMessage, sizeof(OverParMessage)); // +0x360D
	if constexpr (Library::Points) {
		// LIBRARY Delta4 missionmd.ini Ranking.*= (Phobos 0.4): over [Ranking].
		Library::Delta4::Mission_Ranking(this);
	}

	// [Lighting]. Ambient sets the original, current and target levels.
	int const ambient = Read_Light(ini, "Ambient", AmbientOriginal, false); // 0x82BF94; +0x3528
	AmbientOriginal = ambient;
	AmbientCurrent = ambient; // +0x352C
	AmbientTarget = ambient;  // +0x3530
	NormalLighting.Tint.Red = Read_Light(ini, "Red", NormalLighting.Tint.Red, false);       // +0x3534
	NormalLighting.Tint.Green = Read_Light(ini, "Green", NormalLighting.Tint.Green, false); // +0x3538
	NormalLighting.Tint.Blue = Read_Light(ini, "Blue", NormalLighting.Tint.Blue, false);    // +0x353C
	NormalLighting.Ground = Read_Light(ini, "Ground", NormalLighting.Ground, true);        // +0x3540
	NormalLighting.Level = Read_Light(ini, "Level", NormalLighting.Level, true);           // +0x3544
	IonAmbient = Read_Light(ini, "IonAmbient", IonAmbient, false);                        // +0x3548
	IonLighting.Tint.Red = Read_Light(ini, "IonRed", IonLighting.Tint.Red, false);         // +0x354C
	IonLighting.Tint.Green = Read_Light(ini, "IonGreen", IonLighting.Tint.Green, false);   // +0x3550
	IonLighting.Tint.Blue = Read_Light(ini, "IonBlue", IonLighting.Tint.Blue, false);      // +0x3554
	IonLighting.Ground = Read_Light(ini, "IonGround", IonLighting.Ground, true);          // +0x3558
	IonLighting.Level = Read_Light(ini, "IonLevel", IonLighting.Level, true);             // +0x355C
	// The nuke's levels are not read; its change rate is a plain number
	// (default the field, the value truncated).
	NukeAmbientChangeRate = FPU::Ftol(ini.ReadDouble("Lighting", "NukeAmbientChangeRate", NukeAmbientChangeRate)); // +0x3578
	DominatorAmbient = Read_Light(ini, "DominatorAmbient", DominatorAmbient, false);      // +0x357C
	DominatorLighting.Tint.Red = Read_Light(ini, "DominatorRed", DominatorLighting.Tint.Red, false);       // +0x3580
	DominatorLighting.Tint.Green = Read_Light(ini, "DominatorGreen", DominatorLighting.Tint.Green, false); // +0x3584
	DominatorLighting.Tint.Blue = Read_Light(ini, "DominatorBlue", DominatorLighting.Tint.Blue, false);    // +0x3588
	DominatorLighting.Ground = Read_Light(ini, "DominatorGround", DominatorLighting.Ground, true);        // +0x358C
	DominatorLighting.Level = Read_Light(ini, "DominatorLevel", DominatorLighting.Level, true);           // +0x3590
	// Quirk kept: unlike the nuke's, this rate is read as thousandths.
	DominatorAmbientChangeRate = Read_Light(ini, "DominatorAmbientChangeRate", DominatorAmbientChangeRate, true); // +0x3594

	SessionClass & session = SessionClass::Instance;
	session.SetProgress(0x37); // 0x69AE90
	Game::CallBack();

	// The player's house: in a campaign [Basic] Player (the first house
	// when it names none), else the spawner's assignment.
	if (session.GameMode == 0) { // 0xA8B238
		char name[0x14];
		ini.ReadString("Basic", "Player", "", name, sizeof(name)); // 0x889F64 ""
		int index = HouseClass::FindIndexByName(name); // 0x50C170
		if (index == -1) {
			index = 0;
		}
		HouseClass::CurrentPlayer = HouseClass::ArrayItems[index]; // 0xA8022C, 0xA83D4C
		HumanPlayerHouseTypeIndex = HouseClass::CurrentPlayer->Type->ArrayIndex; // +0x34, +0xB8; +0x1C74
	} else {
		AssignHouses(); // 0x687F10
	}
	HouseClass::CurrentPlayer->IsHumanPlayer = true;     // +0x1EC
	HouseClass::CurrentPlayer->IsInPlayerControl = true; // +0x1ED
	HouseClass::CurrentPlayer->CurrentDropshipIndex = 0; // +0x56F4
	session.SetProgress(0x3A);
	Game::CallBack();
	if (Unsorted::ArmageddonMode) { // 0xA8ED6B
		LightConvertClass::ResetAll(); // 0x545000
	}
	session.SetProgress(0x3C);
	Game::CallBack();
	return true;
}

namespace {

// Whether `type` is one of the rules' BaseUnit types (the inline search of
// RulesClass +0xB20, by pointer).
bool Is_Base_Unit(TechnoTypeClass const * type)
{
	DynamicVectorClass<UnitTypeClass *> const & bases = RulesClass::Instance->BaseUnit; // 0x8871E0; +0xB20
	for (int i = 0; i < bases.Count; ++i) { // +0xB30
		if (bases.Items[i] == type) { // +0xB24
			return true;
		}
	}
	return false;
}

// A type a house may start with: AllowedToStartInMultiplayer, its
// TechLevel within the house's and the country's bit in its OwnerFlags.
bool Starts_With(TechnoTypeClass const * type, HouseClass const * house, unsigned mask)
{
	return type->AllowedToStartInMultiplayer   // +0x6D5
		&& type->TechLevel <= house->TechLevel // +0x634, +0x1D4
		&& (type->OwnerFlags & mask) != 0;     // +0x6CC
}

// HouseClass::FirstOwnedFromArray (0x505310) on the rules' BaseUnit
// list: the first type the house's parent country may own (the country's
// bit in OwnerFlags, the index taken modulo 32 by `shl`), or null. The
// executable calls that function with this unit list; its declaration
// here takes building lists only, so its body is repeated for the units.
UnitTypeClass * First_Owned_Base_Unit(HouseClass const * house)
{
	int const country = HouseTypeClass::FindIndexOfName(house->Type->ParentCountry); // +0x34, +0x98; 0x5117D0
	unsigned const mask = 1u << (static_cast<unsigned>(country) & 31u);
	DynamicVectorClass<UnitTypeClass *> const & bases = RulesClass::Instance->BaseUnit; // +0xB20
	for (int i = 0; i < bases.Count; ++i) {
		if ((bases.Items[i]->OwnerFlags & mask) != 0) { // +0x6CC
			return bases.Items[i];
		}
	}
	return nullptr;
}

} // namespace

// gamemd 0x6886B0 ScenarioClass::Create_Units(bool) (?)
void ScenarioClass::Create_Units(bool official)
{
	// `official` is passed on to StartingCells in DL, which does not read
	// it.
	(void)official;
	SessionClass & session = SessionClass::Instance;
	int count = session.Config.UnitCount; // 0xA8B270
	if (session.Config.Bases) {           // 0xA8B258: the MCV is one of them
		--count;
	}
	// The randomizer is passed by value; the format prints its first word
	// (Disabled and the three bytes after it).
	unsigned seedWord = 0;
	std::memcpy(&seedWord, &Instance->Random, sizeof(seedWord)); // +0x218
	Debug::Log("Creating %d units - Random seed is %08x\n", count, seedWord); // 0x83DDA8
	Debug::Log("UniqueID is %08x\n", Instance->UniqueID); // 0x83DD94; +0x214

	// The average cost of everything a house could start with, the
	// BaseUnit types left out of the vehicles.
	int total = 0;
	int kinds = 0;
	for (int i = 0; i < UnitTypeClass::Array.Count; ++i) { // 0xA83CF0
		UnitTypeClass * const type = UnitTypeClass::Array.Items[i]; // 0xA83CE4
		if (type->AllowedToStartInMultiplayer && !Is_Base_Unit(type)) { // +0x6D5
			total += type->GetCost(); // slot 43
			++kinds;
		}
	}
	for (int i = 0; i < InfantryTypeClass::Array.Count; ++i) { // 0xA8E358
		InfantryTypeClass * const type = InfantryTypeClass::Array.Items[i]; // 0xA8E34C
		if (type->AllowedToStartInMultiplayer) {
			total += type->GetCost();
			++kinds;
		}
	}
	// Divided unchecked, as in the executable (a divide fault without any
	// such type).
	int budget;
	if constexpr (Fixes::Enabled) {
		// FIX StartUnitsNoKinds: the executable divides the cost by a count
		// of 0 when no type may start in multiplayer (a divide fault); this
		// gives no budget then.
		budget = kinds != 0 ? total / kinds * count : 0;
	} else {
		budget = total / kinds * count;
	}

	DynamicVectorClass<CellStruct> cells; // growth 10
	StartingCells(&cells); // 0x688380
	// Which start cells are taken. The executable keeps 16 flags and 26
	// distances on its stack; StartingCells gives at most eight cells
	// for the eight players, so the lists here are as long as the cells.
	std::vector<bool> taken(static_cast<std::size_t>(cells.Count > 0 ? cells.Count : 0), false);
	int takenCount = 0;

	for (int h = 0; h < HouseClass::ArrayCount; ++h) { // 0xA80238
		HouseClass * const house = HouseClass::ArrayItems[h]; // 0xA8022C
		if (house->Type->MultiplayPassive) { // +0x34, +0x1A6
			continue;
		}
		Debug::Log("Generating units for house %d (%s)\n", h, house->Type->ID); // 0x83DD70; +0x24

		// What this house may start with. Quirk kept: the shift count is
		// the country's index (+0xB4) taken modulo 32 by `shl`.
		unsigned const mask = 1u << (house->Type->TypeIndex & 31);
		DynamicVectorClass<UnitTypeClass *> vehicles;     // 0x5D8950, growth 10
		DynamicVectorClass<InfantryTypeClass *> soldiers; // 0x5D89A0, growth 10
		for (int i = 0; i < UnitTypeClass::Array.Count; ++i) {
			UnitTypeClass * const type = UnitTypeClass::Array.Items[i];
			if (Starts_With(type, house, mask) && !Is_Base_Unit(type)) {
				vehicles.AddItem(type); // inline; 0x4EDEA0 to grow
			}
		}
		for (int i = 0; i < InfantryTypeClass::Array.Count; ++i) {
			InfantryTypeClass * const type = InfantryTypeClass::Array.Items[i];
			if (Starts_With(type, house, mask)) {
				soldiers.AddItem(type); // inline; 0x4EE360 to grow
			}
		}

		// The start cell: a random one for the first house, then the free
		// cell farthest (summed distance) from the taken ones.
		CellStruct cell{};
		if (takenCount == 0) {
			int const pick = Instance->Random.RandomRanged(0, cells.Count - 1); // +0x218; 0x65C7E0
			taken[static_cast<std::size_t>(pick)] = true;
			takenCount = 1;
			cell = cells.Items[pick];
		} else {
			std::vector<int> distance(taken.size(), 0);
			for (int i = 0; i < cells.Count; ++i) {
				if (taken[static_cast<std::size_t>(i)]) {
					continue;
				}
				for (int j = 0; j < cells.Count; ++j) {
					if (!taken[static_cast<std::size_t>(j)]) {
						continue;
					}
					// Both differences as 16-bit values; the squares and
					// their sum are exact in a double.
					double const dy = static_cast<short>(cells.Items[i].Y - cells.Items[j].Y);
					double const dx = static_cast<short>(cells.Items[i].X - cells.Items[j].X);
					// Math::sqrt (0x4CAC40), _ftol (0x7C5F00), the low 16
					// bits sign-extended.
					distance[static_cast<std::size_t>(i)] += static_cast<short>(FPU::Ftol(Math::sqrt(dx * dx + dy * dy)));
				}
			}
			// Quirk kept: a cell replaces the best while the best is 0, so
			// with every free cell at distance 0 the last cell is taken,
			// taken already or not.
			int best = 0;
			int pick = 0;
			for (int i = 0; i < cells.Count; ++i) {
				int const d = distance[static_cast<std::size_t>(i)];
				if (d > best || best == 0) {
					best = d;
					pick = i;
				}
			}
			++takenCount;
			taken[static_cast<std::size_t>(pick)] = true;
			cell = cells.Items[pick];
		}
		house->SetBaseSpawnCell(cell); // 0x50E000

		if (session.Config.Bases) {
			// The MCV: the house's first BaseUnit type (0x505310), a new
			// UnitClass (0x8E8 bytes, 0x7353C0).
			UnitClass * const mcv = GameNew<UnitClass>(First_Owned_Base_Unit(house), house);
			// Slot 54 is called on a failed allocation (a fault), as in the
			// executable.
			bool made = true;
			if constexpr (Fixes::Enabled) {
				// FIX StartMcvAllocFailed: the executable calls Unlimbo
				// (slot 54) through a failed allocation of the MCV (a
				// fault); this places nothing then.
				made = mcv != nullptr;
			}
			if (made) {
				CoordStruct const where{cell.X * 0x100 + 0x80, cell.Y * 0x100 + 0x80, 0};
				if (mcv->Unlimbo(where, static_cast<DirType>(0)) || PlaceNear(mcv, cell, 1)) { // slot 54; 0x688ED0
					house->OurFlagCarrier = nullptr;                // +0x53DC
					house->OurFlagCoords = UndefinedWaypointCell;   // +0x53E0; 0xB05458
					if ((Instance->SpecialFlags & 0x10) != 0) {     // CTFMode
						house->PickedUpFlag(mcv, 1); // 0x4FC060
					}
				} else {
					delete mcv; // slot 8, deleting
				}
			}
		}

		// Modelling: the executable keeps each placed techno in a list
		// (vtable 0x7E17AC, growth 10) emptied before and after the loop
		// and never read; it is not kept here. No mod sees it: nothing
		// reads the list, and a failed growth only leaves an entry out.
		int spent = 0;
		while (spent < budget) {
			// Vehicles for the first two thirds of the budget, infantry for
			// the rest (or when there are no vehicles).
			TechnoTypeClass * type = nullptr;
			if (spent < budget * 2 / 3 && vehicles.Count > 0) {
				type = vehicles.Items[Instance->Random.RandomRanged(0, vehicles.Count - 1)];
			} else if (soldiers.Count > 0) {
				type = soldiers.Items[Instance->Random.RandomRanged(0, soldiers.Count - 1)];
			}
			if constexpr (Fixes::Enabled) {
				// FIX StartUnitsNoType: the executable calls CreateObject
				// (slot 35) on the null type when the house may start with
				// none (a fault); this gives the house nothing more.
				if (type == nullptr) {
					break;
				}
			}
			ObjectClass * const object = type->CreateObject(house); // slot 35, unchecked
			TechnoClass * const techno = AbstractClass::AsTechno(object); // 0x40DD70
			if (!PlaceNear(object, cell, 4)) { // 0x688ED0
				// Quirk kept: nothing is spent, so a house whose objects
				// never find room keeps trying.
				delete object; // slot 8, deleting (nothing for null)
				continue;
			}
			Debug::Log("House %s deployed object %s\n", house->Type->ID, type->ID); // 0x83DD50
			spent += type->GetCost(); // slot 43
			if ((Instance->SpecialFlags & 0x200) != 0) { // InitialVeteran
				techno->Veterancy.SetElite(true); // +0x150; 0x7500B0
			}
			techno->ForceMission(house->IsControlledByHuman() ? Mission::Guard : Mission::Area_Guard); // 0x50B730; slot 124
		}
	}
	Debug::Log("Finished unit generation. Random number is %d\n", Instance->Random.RandomRanged(0, 0xFFFF)); // 0x830990
}

// gamemd 0x6B8AF0 ScenarioFlags::Same(unsigned const &, unsigned const &) (?)
bool ScenarioFlags::Same(unsigned const & flags, unsigned const & other)
{
	unsigned const differ = flags ^ other;
	return (differ & 0xFF) == 0 && (differ & 0x7FF00) == 0; // the low byte, then bits 8 .. 18
}

// gamemd 0x6B8B10 ScenarioFlags::Nothing(unsigned &) (?)
void ScenarioFlags::Nothing(unsigned &)
{
	// A lone `ret`: ReadScenarioINI calls it on EventClass::SpecialFlags.
}

namespace {

// One [SpecialFlags] key (the section's name read through the pointer at
// 0x8401CC) into its bit, the bit's current state the default.
void Read_Flag(unsigned & flags, INIClass & ini, char const * key, ScenarioFlag flag)
{
	unsigned const bit = static_cast<unsigned>(flag);
	bool const value = ini.ReadBool("SpecialFlags", key, (flags & bit) != 0); // 0x5295F0
	flags = (flags & ~bit) | (value ? bit : 0u);
}

} // namespace

// gamemd 0x6B8CA0 ScenarioFlags::Read(unsigned &, INIClass &) (?)
void ScenarioFlags::Read(unsigned & flags, INIClass & ini)
{
	ini.Reset(); // 0x526B00
	Read_Flag(flags, ini, "TiberiumExplosive", ScenarioFlag::TiberiumExplosive); // 0x83AD2C
	Read_Flag(flags, ini, "MCVDeploy", ScenarioFlag::MCVDeploy);                 // 0x84023C
	Read_Flag(flags, ini, "InitialVeteran", ScenarioFlag::InitialVeteran);       // 0x84022C
	Read_Flag(flags, ini, "IonStorms", ScenarioFlag::IonStorms);                 // 0x8401F8
	Read_Flag(flags, ini, "Meteorites", ScenarioFlag::Meteorites);               // 0x8401EC
	Read_Flag(flags, ini, "Visceroids", ScenarioFlag::Visceroids);               // 0x8401E0
	if (SessionClass::Instance.GameMode == 0 || Unsorted::ArmageddonMode) { // 0xA8B238; 0xA8ED6B
		Read_Flag(flags, ini, "TiberiumGrows", ScenarioFlag::TiberiumGrows);           // 0x83D000
		Read_Flag(flags, ini, "TiberiumSpreads", ScenarioFlag::TiberiumSpreads);       // 0x84025C
		Read_Flag(flags, ini, "DestroyableBridges", ScenarioFlag::DestroyableBridges); // 0x840248
		Read_Flag(flags, ini, "FixedAlliance", ScenarioFlag::FixedAlliance);           // 0x84021C
		Read_Flag(flags, ini, "FogOfWar", ScenarioFlag::FogOfWar);                     // 0x83CF78
		Read_Flag(flags, ini, "Inert", ScenarioFlag::Inert);                           // 0x840204
		Read_Flag(flags, ini, "HarvesterImmune", ScenarioFlag::HarvesterImmune);       // 0x84020C
	}
}

// gamemd 0x6B8B30 ScenarioFlags::Write(unsigned const &, INIClass &) (?)
void ScenarioFlags::Write(unsigned const & flags, INIClass & ini)
{
	// The section's name read through the pointer at 0x8401C8 each time;
	// each bit as (flags >> n) & 1.
	char const * const section = "SpecialFlags";
	auto const write = [&](char const * key, ScenarioFlag flag) {
		ini.WriteBool(section, key, (flags & static_cast<unsigned>(flag)) != 0); // 0x529560
	};
	write("TiberiumGrows", ScenarioFlag::TiberiumGrows);           // 0x83D000, bit 6
	write("TiberiumSpreads", ScenarioFlag::TiberiumSpreads);       // 0x84025C, bit 7
	write("TiberiumExplosive", ScenarioFlag::TiberiumExplosive);   // 0x83AD2C, bit 14
	write("DestroyableBridges", ScenarioFlag::DestroyableBridges); // 0x840248, bit 15
	write("MCVDeploy", ScenarioFlag::MCVDeploy);                   // 0x84023C, bit 8
	write("InitialVeteran", ScenarioFlag::InitialVeteran);         // 0x84022C, bit 9
	write("FixedAlliance", ScenarioFlag::FixedAlliance);           // 0x84021C, bit 10
	write("HarvesterImmune", ScenarioFlag::HarvesterImmune);       // 0x84020C, bit 11
	write("FogOfWar", ScenarioFlag::FogOfWar);                     // 0x83CF78, bit 12
	write("Inert", ScenarioFlag::Inert);                           // 0x840204, bit 5
	write("IonStorms", ScenarioFlag::IonStorms);                   // 0x8401F8, bit 17
	write("Meteorites", ScenarioFlag::Meteorites);                 // 0x8401EC, bit 16
	write("Visceroids", ScenarioFlag::Visceroids);                 // 0x8401E0, bit 18
}
