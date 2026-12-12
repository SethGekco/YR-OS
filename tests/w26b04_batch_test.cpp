// Wave 26, batch B04: the radar's small members (0x652CD0 .. 0x656E70 and
// the track hash 0x6558B0), the radiation site's no-init constructor
// (0x65B2A0), two false-only bodies by the reinforcements (0x65D8D0,
// 0x65E650), the rocket's destructor copy (0x661F30), the route server's
// constructor copy, channel by address and port blitz (0x6638E0, 0x663CD0,
// 0x664750), the co-operative campaign's CRC (0x679CC0), the saved game's
// time stream reader (0x682C70), the scenario's variables by name, their
// INI writer and counts (0x689790 .. 0x689D10), the waypoint helpers and
// the CD (0x68BF30 .. 0x68BFE0), the colour schemes' comparisons (0x68C960,
// 0x68C990) and the score's animation list, page copy, focus wait and
// sound search (0x68EB90, 0x68EC00, 0x690400 .. 0x690530). Expected
// values by hand from the disassembly.
// VERIFIES 0x652CD0
// VERIFIES 0x653F90
// VERIFIES 0x655050
// VERIFIES 0x655150
// VERIFIES 0x655890
// VERIFIES 0x6558B0
// VERIFIES 0x656CA0
// VERIFIES 0x656DC0
// VERIFIES 0x656E70
// VERIFIES 0x65B2A0
// VERIFIES 0x65D8D0
// VERIFIES 0x65E650
// VERIFIES 0x661F30
// VERIFIES 0x6638E0
// VERIFIES 0x663CD0
// VERIFIES 0x664750
// VERIFIES 0x679CC0
// VERIFIES 0x682C70
// VERIFIES 0x689790
// VERIFIES 0x689820
// VERIFIES 0x689A30
// VERIFIES 0x689AC0
// VERIFIES 0x689C60
// VERIFIES 0x689CF0
// VERIFIES 0x689D10
// VERIFIES 0x68BF30
// VERIFIES 0x68BF70
// VERIFIES 0x68BF90
// VERIFIES 0x68BFA6
// VERIFIES 0x68BFB0
// VERIFIES 0x68BFE0
// VERIFIES 0x68C960
// VERIFIES 0x68C990
// VERIFIES 0x68EB90
// VERIFIES 0x68EC00
// VERIFIES 0x690400
// VERIFIES 0x6904C0
// VERIFIES 0x690530
#include "w15u_memstorage.h"

#include "campaign/campaignclass.h"
#include "convert/colorscheme.h"
#include "file/ccfileclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "locomotion/rocketlocomotionclass.h"
#include "map/mapclass.h"
#include "platform/sleep.h"
#include "platform/storage.h"
#include "radar/radarclass.h"
#include "radsite/radsiteclass.h"
#include "rules/inicrc.h"
#include "rules/rulesclass.h"
#include "scenario/savegameinformation.h"
#include "scenario/scenarioclass.h"
#include "score/legacyscore.h"
#include "score/scoreanimclass.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "team/reinforcements.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool IsRect(RectangleStruct const & rect, int x, int y, int width)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == 1;
}

void TestRadar()
{
	RadarClass & radar = RadarClass::Instance;
	MapClass & map = MapClass::Instance;
	RectangleStruct const savedMap = map.MapRect;
	RectangleStruct const savedVisible = map.VisibleRect;

	radar.Set_Closed();
	Check("closed: state 4, frame 25", radar.unknown_14AC == 4 && radar.unknown_14FC == 25);
	Check("closed: not open", !radar.Is_Open() && !radar.Is_Clickable() && !radar.Is_Showing_Movie());
	radar.unknown_14AC = 1;
	radar.unknown_14B0 = 1;
	Check("open, mode 1", radar.Is_Open() && radar.Is_Clickable() && !radar.Is_Showing_Movie());
	radar.unknown_14B0 = 3;
	Check("open, mode 3", radar.Is_Open() && !radar.Is_Clickable() && radar.Is_Showing_Movie());
	radar.unknown_14AC = 2;
	Check("state 2, mode 3", !radar.Is_Open() && !radar.Is_Clickable() && !radar.Is_Showing_Movie());
	radar.unknown_14AC = 0;
	radar.unknown_14B0 = 0;
	radar.unknown_14FC = 0;

	// The cell's radar rectangle: column 100 - Y + X, row Y - 20 + X.
	radar.unknown_1490 = 100;
	radar.unknown_1498 = 20;
	map.VisibleRect = RectangleStruct{0, 0, 60, 40};
	RectangleStruct rect{};
	CellStruct cell{7, 5};
	Check("radar rect: answers its argument", radar.Get_Cell_Radar_Rect(&rect, &cell) == &rect);
	Check("radar rect: two wide", IsRect(rect, 102, -8, 2));
	cell = CellStruct{0, 101}; // column -1
	radar.Get_Cell_Radar_Rect(&rect, &cell);
	Check("radar rect: column -1 as 0, one wide", IsRect(rect, 0, 81, 1));
	cell = CellStruct{19, 0}; // column 119, the last (2 * 60 - 1)
	radar.Get_Cell_Radar_Rect(&rect, &cell);
	Check("radar rect: the last column one wide", IsRect(rect, 119, -1, 1));

	// The pixel's cell: factor 2. (204, 4): a = 2, b = 22; X 12.5 -> 12,
	// Y 10.5 -> 10 (the cell whose column 102 and row 2 make the pixel).
	radar.RadarSizeFactor = 2.0f;
	Point2D pixel{204, 4};
	CellStruct found{};
	Check("pixel to cell: answers its argument", radar.Pixel_To_Cell(&found, &pixel) == &found);
	Check("pixel to cell", found.X == 12 && found.Y == 10);
	// (0, 0): a = -100, b = 20; X -39.5 -> -39 (toward zero), Y 60.5 -> 60.
	pixel = Point2D{0, 0};
	radar.Pixel_To_Cell(&found, &pixel);
	Check("pixel to cell: truncated toward zero", found.X == -39 && found.Y == 60);
	// Odd pixels: (205, 5) at factor 2: a = 2.5, b = 22.5; X 13, Y 10.5 -> 10.
	pixel = Point2D{205, 5};
	radar.Pixel_To_Cell(&found, &pixel);
	Check("pixel to cell: halves", found.X == 13 && found.Y == 10);
	radar.RadarSizeFactor = 0.0f;
	radar.unknown_1490 = 0;
	radar.unknown_1498 = 0;

	// The hashes: X + 251 Y.
	Check("point hash", RadarClass::PointHash(Point2D{3, 2}) == 505u);
	Check("point hash: wraps", RadarClass::PointHash(Point2D{-1, 0}) == 0xFFFFFFFFu);
	RadarClass::TrackedObject key{};
	key.Position = Point2D{7, 1};
	Check("track hash", RadarClass::TrackHash(key) == 258u);

	// The usable area (the level check on an empty cell array: the
	// invalid cell, level 0). Width 50, visible (0, 0, 50, 50).
	std::vector<CellClass *> cells(0x40000, nullptr);
	CellClass ** const savedCells = map.Cells.Items;
	map.Cells.Items = cells.data();
	map.MapRect = RectangleStruct{0, 0, 50, 50};
	map.VisibleRect = RectangleStruct{0, 0, 50, 50};
	CellStruct inside{30, 30};
	CellStruct before{10, 10};
	Check("usable: inside", radar.Is_Cell_Usable(&inside));
	Check("usable: before the edge", !radar.Is_Cell_Usable(&before));
	map.Cells.Items = savedCells;
	map.MapRect = savedMap;
	map.VisibleRect = savedVisible;
}

void TestRadSiteBody();

void TestRadSite()
{
	// The destructor clears its base cell's site: an empty cell array (the
	// invalid cell) for the site's life.
	std::vector<CellClass *> cells(0x40000, nullptr);
	CellClass ** const savedCells = MapClass::Instance.Cells.Items;
	MapClass::Instance.Cells.Items = cells.data();
	TestRadSiteBody();
	MapClass::Instance.Cells.Items = savedCells;
}

void TestRadSiteBody()
{
	RadSiteClass site{};
	site.RadLevelTimer.Clock = 7;
	site.RadLevelTimer.TimeLeft = 40;
	site.RadLightTimer.TimeLeft = 50;
	site.RadLevelTimer.StartTime = 1;
	site.RadLightTimer.StartTime = 2;
	site.Spread = 3;
	int const frame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 1234;
	site.ConstructNoInit();
	Check("no-init: timers on this frame, nothing left", site.RadLevelTimer.StartTime == 1234
		&& site.RadLightTimer.StartTime == 1234 && site.RadLevelTimer.TimeLeft == 0
		&& site.RadLightTimer.TimeLeft == 0);
	Check("no-init: the rest kept", site.RadLevelTimer.Clock == 7 && site.Spread == 3);
	Unsorted::CurrentFrame = frame;
}

void TestSmallBodies()
{
	Check("reinforcements: false", !Reinforcements::Always_False() && !Reinforcements::Always_False(1, 2, 3));
	{
		RocketLocomotionClass rocket; // the non-deleting destructor at the end of the block
		Check("rocket: made", rocket.MissionState == 0);
	}
}

void TestOwnerTalk()
{
	using Record = OwnerTalkClass::ConnectionListStruct;
	OwnerTalkClass talk;
	Check("talk: empty list, growth 10", talk.Connections.Count == 0 && talk.Connections.Items == nullptr
		&& talk.Connections.Capacity == 0 && talk.Connections.CapacityIncrement == 10
		&& talk.Connections.IsInitialized && !talk.Connections.IsAllocated);
	Check("talk: flags clear", !talk.unknown_18 && talk.RouterProcess == nullptr);

	// The channel by address: the first record with the node's first four
	// bytes answers its Channel as it is.
	Record * const first = new Record{};
	first->ID = 1;
	unsigned char const firstAddress[4] = {10, 0, 0, 7};
	std::memcpy(first->Address, firstAddress, 4);
	first->Channel = 2;
	Record * const second = new Record{};
	second->ID = 2;
	unsigned char const secondAddress[4] = {10, 0, 0, 8};
	std::memcpy(second->Address, secondAddress, 4);
	second->Channel = 0;
	talk.Connections.AddItem(first);
	talk.Connections.AddItem(second);
	IPXAddressClass address;
	std::memset(address.NetworkNumber, 0, 4);
	unsigned char const node[6] = {10, 0, 0, 7, 0x55, 0x66};
	std::memcpy(address.NodeAddress, node, 6);
	Check("channel by address: the record's", talk.GetChannel(&address) == 2);
	address.NodeAddress[3] = 8;
	Check("channel by address: 0 as it is", talk.GetChannel(&address) == 0);
	address.NodeAddress[3] = 9;
	Check("channel by address: none, 0", talk.GetChannel(&address) == 0);
	Check("channel by address: null, -1", talk.GetChannel(static_cast<IPXAddressClass const *>(nullptr)) == -1);
	std::memset(address.NetworkNumber, 0xFF, 4);
	std::memset(address.NodeAddress, 0xFF, 6);
	Check("channel by address: broadcast, -1", talk.GetChannel(&address) == -1);

	// The port blitz: nothing without unknown_18; else kind 6 and the byte.
	IPXManagerClass & manager = IPXManagerClass::Instance;
	IPXGlobalConnClass router{4, 4, 0x200, 0x00BB, 0x4444};
	router.Init();
	manager.IPXGlobalConn2 = &router;
	manager.IPXStatus = 1;
	manager.Listening = 1;
	talk.Send_Port_Blitz(9);
	Check("blitz: nothing without the router", router.Queue->SendQueued == 0);
	talk.unknown_18 = true;
	talk.Send_Port_Blitz(9);
	bool sent = router.Queue->SendQueued == 1;
	if (sent) {
		CommBufferClass::SendEntry const * entry = router.Queue->Get_Send(0);
		sent = entry->BufLen - 0x10 == 0x152 && entry->Buffer[0x10] == 6 && entry->Buffer[0x11] == 9
			&& entry->Buffer[0x12] == 0;
	}
	Check("blitz: kind 6, the byte, 0x152 bytes", sent);
	manager.IPXGlobalConn2 = nullptr;
	manager.IPXStatus = 0;
	manager.Listening = 0;
	talk.unknown_18 = false;
}

void TestCoopCrc()
{
	CoopCampaignCRCRead = true;
	CoopCampaignCRC = 41;
	Check("coop CRC: kept", CoopCampaign_INI_CRC() == 41);
	// No file: the kept value, marked read.
	CoopCampaignCRCRead = false;
	Check("coop CRC: no file, kept", CoopCampaign_INI_CRC() == 41 && CoopCampaignCRCRead);
	// A file: its CRC.
	FILE * file = std::fopen("CoopCampMD.ini", "wb");
	if (file != nullptr) {
		std::fputs("[Coop]\nA=1\nB=two\n", file);
		std::fclose(file);
	}
	unsigned expected = 0;
	{
		CCINIClass ini;
		CCFileClass source("CoopCampMD.ini");
		Check("coop CRC: the file reads", ini.ReadCCFile(&source, false, false) != 0);
		expected = ini.GetCRC();
	}
	CoopCampaignCRCRead = false;
	Check("coop CRC: the file's", CoopCampaign_INI_CRC() == expected && expected != 41 && CoopCampaignCRCRead);
	std::remove("CoopCampMD.ini");
	CoopCampaignCRC = 0;
	CoopCampaignCRCRead = false;
}

void TestTimeStream()
{
	W15uStorage::MemoryStorage storage;
	unsigned const when[2] = {0x11223344, 0x55667788};
	unsigned time[2] = {1, 2};
	Check("time stream: written", SavegameInformation::WriteTimeStream(&storage, 10, when) == 0);
	Check("time stream: read", SavegameInformation::ReadTimeStream(&storage, 10, time) == 0
		&& time[0] == when[0] && time[1] == when[1]);
	time[0] = 3;
	time[1] = 4;
	Check("time stream: missing, its error, cleared",
		SavegameInformation::ReadTimeStream(&storage, 12, time) == Platform::StorageFileNotFound
		&& time[0] == 0 && time[1] == 0);
	Check("time stream: given back", storage.LiveStreams == 0);
}

void TestScenario()
{
	static ScenarioClass scenario;
	ScenarioClass * const savedInstance = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;

	std::strcpy(scenario.GlobalVariables[3].Name, "Alpha");
	scenario.GlobalVariables[3].Value = true;
	std::strcpy(scenario.GlobalVariables[5].Name, "Beta");
	bool value = true;
	Check("global by name: set", scenario.GetGlobalVariableByName("Alpha", &value) && value);
	Check("global by name: clear", scenario.GetGlobalVariableByName("Beta", &value) && !value);
	value = true;
	Check("global by name: none, untouched", !scenario.GetGlobalVariableByName("Gamma", &value) && value);
	Check("global find", scenario.FindGlobalVariable("Beta") == 5 && scenario.FindGlobalVariable("alpha") == -1);

	std::strcpy(scenario.LocalVariables[0].Name, "A0");
	std::strcpy(scenario.LocalVariables[1].Name, "A1");
	std::strcpy(scenario.LocalVariables[7].Name, "Loc");
	scenario.LocalVariables[7].Value = true;
	value = false;
	Check("local by name: set", scenario.GetLocalVariableByName("Loc", &value) && value);
	Check("local by name: clear", scenario.GetLocalVariableByName("A1", &value) && !value);
	value = true;
	Check("local by name: none, untouched", !scenario.GetLocalVariableByName("Alpha", &value) && value);
	Check("local find", scenario.FindLocalVariable("Loc") == 7 && scenario.FindLocalVariable("LOC") == -1);
	Check("local count", scenario.CountLocalVariables() == 3);
	Check("first free local", scenario.FirstFreeLocalVariable() == 2);

	INIClass ini;
	ini.WriteString("VariableNames", "Old", "x");
	Check("variable names written", scenario.WriteVariableNames(ini));
	char text[0x80] = {};
	ini.ReadString("VariableNames", "7", "", text, sizeof text);
	Check("variable names: 7", std::strcmp(text, "Loc,1") == 0);
	ini.ReadString("VariableNames", "0", "", text, sizeof text);
	Check("variable names: 0", std::strcmp(text, "A0,0") == 0);
	Check("variable names: three, the old key gone", ini.GetKeyCount("VariableNames") == 3);

	for (ScenarioVariable & variable : scenario.LocalVariables) {
		std::strcpy(variable.Name, "N");
	}
	Check("all locals named", scenario.CountLocalVariables() == 100 && scenario.FirstFreeLocalVariable() == -1);
	for (ScenarioVariable & variable : scenario.LocalVariables) {
		variable = ScenarioVariable{};
	}
	for (ScenarioVariable & variable : scenario.GlobalVariables) {
		variable = ScenarioVariable{};
	}

	// The waypoints.
	for (CellStruct & waypoint : scenario.Waypoints) {
		waypoint = CellStruct{1, 1};
	}
	Check("no free waypoint: empty", std::strcmp(scenario.FirstFreeWaypointName(), "") == 0);
	scenario.ClearWaypoint(27);
	Check("waypoint cleared", scenario.Waypoints[27].X == UndefinedWaypointCell.X
		&& scenario.Waypoints[27].Y == UndefinedWaypointCell.Y);
	scenario.ClearWaypoint(30);
	Check("first free waypoint: AB", std::strcmp(scenario.FirstFreeWaypointName(), "AB") == 0);
	scenario.ClearWaypoint(0);
	Check("first free waypoint: A", std::strcmp(scenario.FirstFreeWaypointName(), "A") == 0);
	// The cell of waypoint 5 (the second copy of GetWaypointCell).
	scenario.Waypoints[5] = CellStruct{6, 9};
	std::vector<CellClass *> cells(0x40000, nullptr);
	MapClass & map = MapClass::Instance;
	CellClass ** const savedCells = map.Cells.Items;
	map.Cells.Items = cells.data();
	CellClass * const cell = scenario.GetWaypointCell(5);
	Check("waypoint cell: the invalid cell at it", cell == &MapClass::InvalidCell
		&& cell->MapCoords.X == 6 && cell->MapCoords.Y == 9);
	map.Cells.Items = savedCells;
	for (CellStruct & waypoint : scenario.Waypoints) {
		waypoint = UndefinedWaypointCell;
	}

	// The CD: the campaign's, or the first node's country's side.
	CampaignClass * const campaign = new CampaignClass("W26B04"); // type objects stay
	campaign->idxCD = 2;
	int const campaignIndex = CampaignClass::Array.FindItemIndex(campaign);
	SessionClass::Instance.GameMode = 0;
	scenario.CampaignIndex = campaignIndex;
	Check("CD: the campaign's", campaignIndex >= 0 && ScenarioClass::Required_CD() == 2);
	scenario.CampaignIndex = -1;
	Check("CD: no campaign, 0", ScenarioClass::Required_CD() == 0);
	HouseTypeClass * const allied = new HouseTypeClass();
	HouseTypeClass * const soviet = new HouseTypeClass();
	allied->SideIndex = 0;
	soviet->SideIndex = 1;
	HouseTypeClass * types[2] = {allied, soviet};
	HouseTypeClass ** const savedTypes = HouseTypeClass::ArrayItems;
	HouseTypeClass::ArrayItems = types;
	NodeNameType node{};
	node.Country = 1;
	NodeNameType::Array.AddItem(&node);
	SessionClass::Instance.GameMode = 3;
	Check("CD: the country's side", ScenarioClass::Required_CD() == 1);
	node.Country = -3;
	Check("CD: the random country as 0", ScenarioClass::Required_CD() == 0);
	NodeNameType::Array.Clear();
	HouseTypeClass::ArrayItems = savedTypes;
	SessionClass::Instance.GameMode = 0;
	scenario.CampaignIndex = 0;
	ScenarioClass::Instance = savedInstance;
}

void TestColorSchemes()
{
	ColorScheme gold;
	ColorScheme upper;
	ColorScheme blue;
	gold.ID = static_cast<char *>(std::malloc(8));
	upper.ID = static_cast<char *>(std::malloc(8));
	blue.ID = static_cast<char *>(std::malloc(8));
	std::strcpy(gold.ID, "Gold");
	std::strcpy(upper.ID, "GOLD");
	std::strcpy(blue.ID, "Blue");
	Check("schemes: equal without regard to case", (gold == upper) && !(gold != upper));
	Check("schemes: different", !(gold == blue) && (gold != blue));
}

void TestScoreList()
{
	LegacyScoreClass score;
	int marker = 0;
	ScoreAnimClass * const anim = reinterpret_cast<ScoreAnimClass *>(&marker);
	Check("score list: not there", score.Lacks_Animation(anim));
	Check("score list: added", score.Add_Animation(anim) && score.Animations.Count == 1);
	Check("score list: there", !score.Lacks_Animation(anim));
	score.Animations.Clear();
	LegacyScoreClass full;
	full.Animations.CapacityIncrement = 0;
	Check("score list: cannot grow, false", !full.Add_Animation(anim) && full.Animations.Count == 0);
}

// A surface that keeps its last part copy.
struct CopyPage : Surface
{
	CopyPage() : Surface(0, 0) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool CopyFromPart(RectangleStruct const * to, Surface * source, RectangleStruct const * from, bool unknown1,
		bool unknown2) override
	{
		++Copies;
		To = *to;
		From = *from;
		Source = source;
		Flags = (unknown1 ? 1 : 0) | (unknown2 ? 2 : 0);
		return true;
	}
	int Copies = 0;
	RectangleStruct To{};
	RectangleStruct From{};
	Surface * Source = nullptr;
	int Flags = 0;
};

// An animation that counts its pauses and resumes.
struct PauseProbe : ScoreAnimClass
{
	PauseProbe() : ScoreAnimClass(0, 0, nullptr) {}
	bool Update(Surface *) override { return false; }
	void Pause() override { ++Paused; }
	void Resume() override { ++Resumed; }
	int Paused = 0;
	int Resumed = 0;
};

int Sleeps = 0;

// The focus comes back after the second wait of 500.
void FocusSleep(unsigned milliseconds)
{
	if (milliseconds == 500 && ++Sleeps == 2) {
		DSurface::IsFocused = true;
	}
}

void TestScorePage()
{
	CopyPage hidden;
	CopyPage primary;
	Surface * const savedHidden = DSurface::Hidden;
	Surface * const savedPrimary = DSurface::Primary;
	bool const savedFocus = DSurface::IsFocused;
	DSurface::Hidden = &hidden;
	DSurface::Primary = &primary;

	LegacyScoreClass score;
	score.X = 80;
	score.Y = 40;
	score.Copy_To_Screen();
	Check("page: copied once from the hidden page", primary.Copies == 1 && primary.Source == &hidden
		&& hidden.Copies == 0 && primary.Flags == 2);
	Check("page: 640 x 400 at the corner (0, 0) plus (X, Y)",
		primary.To.X == 80 && primary.To.Y == 40 && primary.To.Width == 640 && primary.To.Height == 400
		&& primary.From.X == 80 && primary.From.Y == 40 && primary.From.Width == 640 && primary.From.Height == 400);

	// The focus wait: nothing with the focus; else paused, waited, resumed.
	PauseProbe first;
	PauseProbe second;
	score.Animations.AddItem(&first);
	score.Animations.AddItem(&second);
	DSurface::IsFocused = true;
	score.Wait_For_Focus();
	Check("focus: kept, nothing paused", first.Paused == 0 && first.Resumed == 0);
	auto * const savedSleep = Platform::SleepHandler;
	Platform::SleepHandler = FocusSleep;
	DSurface::IsFocused = false;
	Sleeps = 0;
	score.Wait_For_Focus();
	Platform::SleepHandler = savedSleep;
	Check("focus: two waits", Sleeps == 2 && DSurface::IsFocused);
	Check("focus: every animation paused and resumed once", first.Paused == 1 && first.Resumed == 1
		&& second.Paused == 1 && second.Resumed == 1);
	score.Animations.Clear();

	// The sound search changes nothing (no device here either).
	score.Play_Sound(nullptr);
	score.Play_Sound("Bar");
	Check("sound search: nothing changed", score.Sounds.Count == 0 && primary.Copies == 1);

	DSurface::Hidden = savedHidden;
	DSurface::Primary = savedPrimary;
	DSurface::IsFocused = savedFocus;
}

} // namespace

int main()
{
	static RulesClass rules;
	RulesClass::Instance = &rules;
	mkdir("w26b04_batch.d", 0755);
	if (chdir("w26b04_batch.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	TestRadar();
	TestRadSite();
	TestSmallBodies();
	TestOwnerTalk();
	TestCoopCrc();
	TestTimeStream();
	TestScenario();
	TestColorSchemes();
	TestScoreList();
	TestScorePage();
	if (chdir("..") != 0) {
		std::printf("FAIL chdir back\n");
		return 1;
	}
	rmdir("w26b04_batch.d");
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
