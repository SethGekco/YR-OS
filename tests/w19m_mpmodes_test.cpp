// The multiplayer modes' list helpers, the free-for-all dropdown and the
// siege's start points (wave 19b, middle range).
//
// Expected values by hand from the disassembly. The window messages are
// recorded by a SendMessage handler that answers CB_GETCOUNT with a set
// count and each add (CB_ADDSTRING, the owner-drawn list's 0x4CD) with the
// next item number. The start cells come from ScenarioClass::StartingCells
// (0x688380, converted): the scenario's first four waypoints, the lobby's
// players (fewer than four here) and no AI players asking for more.
// AssignStartingPositionsToHouse is the test mode's override, which records
// what it was given (the executable calls it through the vtable).
#include "w10a_world.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "mpgamemode/mpteam.h"
#include "platform/window.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/netshare.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

struct Sent
{
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;

	bool operator==(Sent const & other) const
	{
		return Window == other.Window && Message == other.Message && WParam == other.WParam
			&& LParam == other.LParam;
	}
};

std::vector<Sent> sent;
std::intptr_t comboCount = 0;
std::intptr_t nextItem = 0;

std::intptr_t Recorder(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	sent.push_back(Sent{window, message, wParam, lParam});
	if (message == 0x146) { // CB_GETCOUNT
		return comboCount;
	}
	if (message == 0x143 || message == 0x4CD) { // CB_ADDSTRING, the owner-drawn list's add
		return nextItem++;
	}
	return 0;
}

void Start(std::intptr_t count, std::intptr_t firstItem)
{
	sent.clear();
	comboCount = count;
	nextItem = firstItem;
}

bool Sends(std::vector<Sent> const & expected)
{
	if (sent.size() != expected.size()) {
		std::printf("  %zu messages, %zu expected\n", sent.size(), expected.size());
		for (Sent const & one : sent) {
			std::printf("    %p %#x %#llx %#llx\n", one.Window, one.Message,
				static_cast<unsigned long long>(one.WParam), static_cast<unsigned long long>(one.LParam));
		}
		return false;
	}
	for (std::size_t i = 0; i < sent.size(); ++i) {
		if (!(sent[i] == expected[i])) {
			std::printf("  message %zu: %#x %#llx %#llx\n", i, sent[i].Message,
				static_cast<unsigned long long>(sent[i].WParam), static_cast<unsigned long long>(sent[i].LParam));
			return false;
		}
	}
	return true;
}

std::intptr_t P(void const * pointer)
{
	return reinterpret_cast<std::intptr_t>(pointer);
}

bool Same(CellStruct const & a, CellStruct const & b)
{
	return a.X == b.X && a.Y == b.Y;
}

void * const combo = reinterpret_cast<void *>(0x5150);

// The slots still pure, filled so that a mode can be made.
template <class Base>
struct Rest : Base
{
	int FirstValidMapIndex() override { return 0; }
	int RandomHumanCountryIndex() override { return 0; }
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
};

// --- 0x5C5DD0 ---------------------------------------------------------------

void TestFreeForAllDropdown()
{
	Rest<MPFreeForAllClass> mode;
	MPTeam * const observers = new MPObserverTeam;
	MPTeam * const one = new MPCombatTeam(WideWstring(u"One"), 1);
	MPTeam * const two = new MPCombatTeam(WideWstring(u"Two"), 2);
	mode.MPTeams.AddItem(one);
	mode.MPTeams.AddItem(observers);
	mode.MPTeams.AddItem(two);

	// Player 2: the clearing (two old items, from the last), his team, the
	// observers, the first item selected.
	Start(2, 10);
	mode.PopulateTeamDropdownForPlayer(combo, 2);
	Check("free for all: the player's team and the observers, item 0 selected", Sends({
		{combo, 0x146, 0, 0}, {combo, 0x144, 1, 0}, {combo, 0x144, 0, 0},
		{combo, 0x143, 0, P(two->Title.PeekBuffer())}, {combo, 0x151, 10, 2},
		{combo, 0x143, 0, P(observers->Title.PeekBuffer())}, {combo, 0x151, 11, -1},
		{combo, 0x14E, 0, 0}}));
	Check("free for all: the teams kept (three of them)", mode.MPTeams.Count == 3 && mode.MPTeams.Items[0] == one);

	// A player without a team: the observers alone.
	Start(0, 0);
	mode.PopulateTeamDropdownForPlayer(combo, 7);
	Check("free for all: no team 7, the observers alone", Sends({
		{combo, 0x146, 0, 0},
		{combo, 0x143, 0, P(observers->Title.PeekBuffer())}, {combo, 0x151, 0, -1},
		{combo, 0x14E, 0, 0}}));

	// Fewer than three teams: made afresh by the base's slot 48 (the
	// observers, then one combat team per player up to MPlayerMax).
	int const oldMax = SessionClass::Instance.MPlayerMax;
	SessionClass::Instance.MPlayerMax = 3;
	mode.DeleteMPTeams();
	Start(0, 0);
	mode.PopulateTeamDropdownForPlayer(combo, 3);
	bool const made = mode.MPTeams.Count == 4 && mode.MPTeams.Items[0]->Index == -1
		&& mode.MPTeams.Items[3]->Index == 3;
	Check("free for all: the teams made afresh", made);
	if (made) {
		Check("free for all: team 3 and the observers from the new list", Sends({
			{combo, 0x146, 0, 0},
			{combo, 0x143, 0, P(mode.MPTeams.Items[3]->Title.PeekBuffer())}, {combo, 0x151, 0, 3},
			{combo, 0x143, 0, P(mode.MPTeams.Items[0]->Title.PeekBuffer())}, {combo, 0x151, 1, -1},
			{combo, 0x14E, 0, 0}}));
	}
	SessionClass::Instance.MPlayerMax = oldMax;
}

// --- 0x5D7E50, 0x5D6130 -----------------------------------------------------

int modesDeleted = 0;

struct ListedMode : Rest<MPGameModeClass>
{
	ListedMode(char16_t const * name, int index, bool tourney, bool clan, bool slot47, bool slot16)
		: Slot47(slot47), Slot16(slot16)
	{
		UIName = WideWstring(name);
		MPModeIndex = index;
		wolTourney = tourney;
		wolClanTourney = clan;
	}
	~ListedMode() override { ++modesDeleted; }
	bool vt_entry_BC() override { return Slot47; }
	bool vt_entry_40() override { return Slot16; }
	bool Slot47;
	bool Slot16;
};

void TestModeList()
{
	DynamicVectorClass<MPGameModeClass *> & list = *MPGameModeClass::ModeList();
	list.Clear();
	// A: no tournament, B: no clan tournament, C: slot 47 false, D: slot 16
	// false, E: everything allowed.
	ListedMode * const a = new ListedMode(u"A", 4, false, true, true, true);
	ListedMode * const b = new ListedMode(u"B", 5, true, false, true, true);
	ListedMode * const c = new ListedMode(u"C", 6, true, true, false, true);
	ListedMode * const d = new ListedMode(u"D", 7, true, true, true, false);
	ListedMode * const e = new ListedMode(u"E", 8, true, true, true, true);
	for (MPGameModeClass * mode : {static_cast<MPGameModeClass *>(a), static_cast<MPGameModeClass *>(b),
			 static_cast<MPGameModeClass *>(c), static_cast<MPGameModeClass *>(d), static_cast<MPGameModeClass *>(e)}) {
		list.AddItem(mode);
	}
	void * const box = reinterpret_cast<void *>(0x6150);
	auto const added = [box](MPGameModeClass * mode, std::intptr_t item, bool selected) {
		std::vector<Sent> out{{box, 0x4CD, 0, P(mode->UIName.PeekBuffer())}};
		if (selected) {
			out.push_back({box, 0x186, static_cast<std::uintptr_t>(item), 0});
		}
		out.push_back({box, 0x19A, static_cast<std::uintptr_t>(item), P(mode)});
		return out;
	};
	auto const join = [](std::initializer_list<std::vector<Sent>> parts) {
		std::vector<Sent> out;
		for (std::vector<Sent> const & part : parts) {
			out.insert(out.end(), part.begin(), part.end());
		}
		return out;
	};

	int const oldMode = SessionClass::Instance.GameMode;
	int const oldRow = NetShare::ObserverRow;
	NodeNameType * const oldNode = SessionClass::Instance.PlayerRowNodes[0];
	unsigned const oldFlags = WOL::GameFlags;
	int const oldTourney = WOL::GameTournament;
	NodeNameType self{};
	self.SpectatorFlag = 0xFFFFFFFFu;
	SessionClass::Instance.PlayerRowNodes[0] = &self;

	// A LAN game, no observer row: every mode, the one numbered 6 selected.
	SessionClass::Instance.GameMode = 3;
	NetShare::ObserverRow = -1;
	Start(0, 0);
	MPGameModeClass::FillModeList(box, 6);
	Check("mode list: a LAN game lists them all, mode 6 selected", Sends(join({{{box, 0x184, 0, 0}},
		added(a, 0, false), added(b, 1, false), added(c, 2, true), added(d, 3, false), added(e, 4, false)})));

	// An internet tournament game with its teams locked: A and B left out.
	SessionClass::Instance.GameMode = 4;
	WOL::GameTournament = 1;
	WOL::GameFlags = 0x100;
	Start(0, 20);
	MPGameModeClass::FillModeList(box, 8);
	Check("mode list: a locked tournament leaves out A and B", Sends(join({{{box, 0x184, 0, 0}},
		added(c, 20, false), added(d, 21, false), added(e, 22, true)})));

	// An internet game that is neither: all of them.
	WOL::GameTournament = 0;
	WOL::GameFlags = 0;
	Start(0, 0);
	MPGameModeClass::FillModeList(box, 99);
	Check("mode list: an internet game without a tournament lists them all", sent.size() == 11);

	// The player an observer in observer row 0: C (slot 47 false) left
	// out; GameMode 5: D (slot 16 false) left out too.
	SessionClass::Instance.GameMode = 5;
	NetShare::ObserverRow = 0;
	Start(0, 0);
	MPGameModeClass::FillModeList(box, 4);
	Check("mode list: an observer in GameMode 5 sees A, B and E", Sends(join({{{box, 0x184, 0, 0}},
		added(a, 0, true), added(b, 1, false), added(e, 2, false)})));
	// Not an observer: C back.
	self.SpectatorFlag = 1;
	Start(0, 0);
	MPGameModeClass::FillModeList(box, 4);
	Check("mode list: a player in GameMode 5 sees all but D", sent.size() == 1 + 4 * 2 + 1);

	SessionClass::Instance.GameMode = oldMode;
	NetShare::ObserverRow = oldRow;
	SessionClass::Instance.PlayerRowNodes[0] = oldNode;
	WOL::GameFlags = oldFlags;
	WOL::GameTournament = oldTourney;

	// 0x5D7E50: every mode deleted, the list left as it was.
	modesDeleted = 0;
	list.AddItem(nullptr);
	MPGameModeClass::DeleteModes();
	Check("delete modes: the five deleted, the null entry passed over", modesDeleted == 5);
	Check("delete modes: the list keeps its entries", list.Count == 6 && list.Items[0] == a);
	list.Clear();
	MPGameModeClass::DeleteModes();
	Check("delete modes: an empty list, nothing", modesDeleted == 5);
}

// --- 0x5D67B0 ---------------------------------------------------------------

void TestGetINI()
{
	{
		std::ofstream file("w19m_mode.ini");
		file << "[Basic]\nName=Siege test\n";
	}
	Rest<MPGameModeClass> mode;
	mode.INIFilename = Wstring("w19m_mode.ini");
	CCINIClass * const ini = mode.GetINI();
	char name[32] = {};
	Check("mode INI: made", ini != nullptr && mode.INI == ini);
	if (ini != nullptr) {
		ini->ReadString("Basic", "Name", "", name, sizeof name);
	}
	Check("mode INI: the file read", std::string(name) == "Siege test");
	Check("mode INI: the same one asked again", mode.GetINI() == ini);

	Rest<MPGameModeClass> missing;
	missing.INIFilename = Wstring("w19m_none.ini");
	CCINIClass * const empty = missing.GetINI();
	Check("mode INI: made empty without its file", empty != nullptr && empty->GetSection("Basic") == nullptr);
}

// --- 0x5CA800 ---------------------------------------------------------------

// Seven houses of indices 0 .. 6, lent to HouseClass's array.
struct Seven
{
	Seven()
	{
		for (int i = 0; i < 7; ++i) {
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
			House[i].BaseSpawnCell = CellStruct{77, 77};
			Items[i] = &House[i];
		}
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 7;
	}
	~Seven()
	{
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
		Unsorted::ScenarioInit = 0;
	}
	HouseTypeClass Country[7];
	HouseClass House[7];
	HouseClass * Items[7];
	HouseClass ** SavedItems;
	int SavedCount;
};

struct Assigned
{
	int House;
	int Cells;
	std::vector<unsigned char> Taken;
};

struct Siege : Rest<MPSiegeClass>
{
	// Records the call, takes start point 2 and answers a cell made from
	// the house's index.
	CellStruct * AssignStartingPositionsToHouse(CellStruct * result, int houseIndex,
		DynamicVectorClass<CellStruct> * cells, unsigned char * taken) override
	{
		Calls.push_back(Assigned{houseIndex, cells->Count, std::vector<unsigned char>(taken, taken + 16)});
		taken[2] = 1;
		*result = CellStruct{static_cast<short>(50 + houseIndex), 60};
		return result;
	}
	std::vector<Assigned> Calls;
};

std::vector<CellStruct> const startCells{{10, 11}, {20, 21}, {30, 31}, {40, 41}};

void SetStartWaypoints()
{
	ScenarioClass & scenario = *ScenarioClass::Instance;
	scenario.ClearWaypoints();
	for (std::size_t i = 0; i < startCells.size(); ++i) {
		scenario.Waypoints[i] = startCells[i];
	}
	SessionClass::Instance.Config.AIPlayers = 0;
}

void TestSiegeStartPoints()
{
	world.Reset();
	SetStartWaypoints();
	NodeNameType nodes[3] = {};
	nodes[0].SpectatorFlag = 2;
	nodes[0].HouseIndex = 0;
	nodes[1].SpectatorFlag = 1; // the defender
	nodes[1].HouseIndex = 4;
	nodes[2].SpectatorFlag = 1; // a second one: the first wins
	nodes[2].HouseIndex = 5;
	NodeNameType::Array.Clear();
	for (NodeNameType & node : nodes) {
		NodeNameType::Array.AddItem(&node);
	}

	{
		Seven seven;
		HouseClass * const h = seven.House;
		seven.Country[3].MultiplayPassive = true;
		Siege mode;
		Check("siege starts: true", mode.StartingPositionsToHouseBaseCells2(false));
		Check("siege starts: the defender at the first point", Same(h[4].BaseSpawnCell, startCells[0]));
		Check("siege starts: the others assigned in order, the passive house and the defender skipped",
			mode.Calls.size() == 5 && mode.Calls[0].House == 0 && mode.Calls[1].House == 1
				&& mode.Calls[2].House == 2 && mode.Calls[3].House == 5 && mode.Calls[4].House == 6);
		Check("siege starts: assigned cells", Same(h[0].BaseSpawnCell, CellStruct{50, 60})
			&& Same(h[5].BaseSpawnCell, CellStruct{55, 60}) && Same(h[6].BaseSpawnCell, CellStruct{56, 60}));
		Check("siege starts: the assigner sees the four cells", mode.Calls.size() == 5 && mode.Calls[0].Cells == 4);
		std::vector<unsigned char> first(16, 0);
		first[0] = 1;
		std::vector<unsigned char> later = first;
		later[2] = 1;
		Check("siege starts: point 0 taken, the marks shared between the calls", mode.Calls.size() == 5
			&& mode.Calls[0].Taken == first && mode.Calls[1].Taken == later && mode.Calls[4].Taken == later);
		Check("siege starts: the passive house untouched", Same(h[3].BaseSpawnCell, CellStruct{77, 77}));
	}

	// The defender's house passive, outside the houses, or no defender at
	// all: false, nothing set.
	struct Case
	{
		char const * What;
		int HouseIndex;
		bool Passive;
		unsigned Flag;
	};
	Case const cases[] = {
		{"siege starts: a passive defender, false", 4, true, 1},
		{"siege starts: the defender's house past the houses, false", 7, false, 1},
		{"siege starts: a negative house index, false", -1, false, 1},
		{"siege starts: no defender, false", 4, false, 2},
	};
	for (Case const & one : cases) {
		Seven seven;
		seven.Country[4].MultiplayPassive = one.Passive;
		nodes[1].HouseIndex = one.HouseIndex;
		nodes[1].SpectatorFlag = one.Flag;
		nodes[2].SpectatorFlag = one.Flag;
		nodes[2].HouseIndex = one.HouseIndex;
		Siege mode;
		bool untouched = true;
		bool const answer = mode.StartingPositionsToHouseBaseCells2(true);
		for (HouseClass const & house : seven.House) {
			untouched = untouched && Same(house.BaseSpawnCell, CellStruct{77, 77});
		}
		Check(one.What, !answer && untouched && mode.Calls.empty());
	}
	NodeNameType::Array.Clear();
	ScenarioClass::Instance->ClearWaypoints();

	// CreateMPTeams' tail (the ledger's 0x5CAA50): the attackers' team
	// appended after the observers' and the defender's.
	Siege mode;
	DynamicVectorClass<MPTeam *> teams;
	mode.CreateMPTeams(&teams);
	Check("siege teams: three, the attackers' last", teams.Count == 3
		&& dynamic_cast<MPSiegeAttackerTeam *>(teams.Items[2]) != nullptr);
	for (int i = 0; i < teams.Count; ++i) {
		delete teams.Items[i];
	}
	teams.Clear();
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	std::filesystem::create_directories("w19m_mpmodes.d");
	std::filesystem::current_path("w19m_mpmodes.d");
	Platform::SendMessageHandler = Recorder;
	// VERIFIES 0x5C5DD0
	TestFreeForAllDropdown();
	// VERIFIES 0x5D6130
	// VERIFIES 0x5D7E50
	TestModeList();
	// VERIFIES 0x5D67B0
	TestGetINI();
	// VERIFIES 0x5CA800
	// VERIFIES 0x5CAA50
	TestSiegeStartPoints();
	Platform::SendMessageHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
