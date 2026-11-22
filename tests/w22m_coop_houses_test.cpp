// Wave 22b (middle range): the cooperative campaign's game mode
// (MPCooperativeClass) with houses: the start points (slot 33 with the
// helper 0x5C2D00), the alliances (slot 34) and the last game's players
// put back (slot 44).
//
// Expected values by hand from the disassembly. The start cells come from
// ScenarioClass::StartingCells (0x688380, verified elsewhere): the
// scenario's first four waypoints, no lobby asking for more. MakeAlly is
// called while a scenario is set up, so each call sets the bit in Allies
// (as in w11m_mpslots_test).
// VERIFIES 0x5C2EF0
// VERIFIES 0x5C3220
// VERIFIES 0x5C4CA0
// VERIFIES 0x5C2D00
#include "w10a_world.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/ipxaddressclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "ui/netshare.h"

#include <cstddef>
#include <cstring>
#include <string>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

unsigned Bit(int index) { return 1u << index; }

bool Same(CellStruct const & a, CellStruct const & b)
{
	return a.X == b.X && a.Y == b.Y;
}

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

struct Coop : MPCooperativeClass
{
	bool vt_entry_60() override { return false; }
	void vt_entry_A0(unsigned) override {}
	void vt_entry_A4(unsigned) override {}
	bool vt_entry_A8() override { return true; }
	void vt_entry_AC() override {}
};

std::vector<CellStruct> const startCells{{10, 11}, {20, 21}, {30, 31}, {40, 41}};

void SetStartWaypoints()
{
	ScenarioClass & scenario = *ScenarioClass::Instance;
	scenario.ClearWaypoints();
	for (std::size_t i = 0; i < startCells.size(); ++i) {
		scenario.Waypoints[i] = startCells[i];
	}
	NodeNameType::Array.Clear();
	SessionClass::Instance.Config.AIPlayers = 0;
}

// --- 0x5C2EF0, 0x5C2D00 -------------------------------------------------------------

void TestStartPoints()
{
	world.Reset();
	Seven seven;
	HouseClass * const h = seven.House;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	for (int k = 0; k < 16; ++k) {
		scenario.HouseIndices[k] = -1;
	}
	scenario.HouseIndices[0] = 0; // house 0 recorded at point 0
	scenario.NumCoopHumanStartSpots = 2;
	seven.Country[3].MultiplayPassive = true;
	h[1].IsHumanPlayer = true;
	h[2].IsHumanPlayer = true;
	SetStartWaypoints();
	// The lobby's player of house 1; house 2 has none (a computer slot).
	NodeNameType player{};
	player.HouseIndex = 1;
	player.SetStartPoint(-2);
	player.SetTeam(5);
	NodeNameType::Array.AddItem(&player);
	AISlotsStruct & slots = SessionClass::Instance.Config.AISlots;
	for (int k = 0; k < 8; ++k) {
		slots.Countries[k] = -1;
		slots.Starts[k] = -2;
		slots.Allies[k] = 0;
	}
	slots.Countries[1] = 5;
	Coop mode;
	Check("start points: true", mode.StartingPositionsToHouseBaseCells2(true));
	// House 0 at its recorded point; house 1: fewer points taken (1) than
	// human houses (2), a random human spot, the free one (1); house 2: the
	// first free point from the spots (2); house 4: 3; houses 5 and 6: the
	// count (quirk kept), past the cells (their spawn cells left alone).
	Check("start points: the cells", Same(h[0].BaseSpawnCell, startCells[0]) && Same(h[1].BaseSpawnCell, startCells[1])
		&& Same(h[2].BaseSpawnCell, startCells[2]) && Same(h[4].BaseSpawnCell, startCells[3]));
	Check("start points: the passive house and those past the cells untouched", Same(h[3].BaseSpawnCell, CellStruct{77, 77})
		&& Same(h[5].BaseSpawnCell, CellStruct{77, 77}) && Same(h[6].BaseSpawnCell, CellStruct{77, 77}));
	Check("start points: recorded", scenario.HouseIndices[0] == 0 && scenario.HouseIndices[1] == 1
		&& scenario.HouseIndices[2] == 2 && scenario.HouseIndices[3] == 4 && scenario.HouseIndices[4] == 6);
	Check("start points: the player's point and team 0", player.GetStartPoint() == 1 && player.GetTeam() == 0);
	Check("start points: the computer slot with a country and a random start", slots.Starts[1] == 2 && slots.Allies[1] == 1
		&& slots.Starts[0] == -2 && slots.Allies[0] == 0);
	// Deliberate: with no such slot left nothing is written.
	bool rest = true;
	for (int k = 2; k < 8; ++k) {
		rest = rest && slots.Starts[k] == -2 && slots.Allies[k] == 0;
	}
	Check("start points: no other slot", rest);

	// 0x5C2D00 with every human spot taken and more human houses than taken
	// points: round the spots once (deliberate), one of them.
	h[0].IsHumanPlayer = true;
	DynamicVectorClass<CellStruct> cells;
	for (CellStruct const & cell : startCells) {
		cells.AddItem(cell);
	}
	unsigned char taken[16] = {1, 1};
	int const point = MPCooperativeClass::Pick_Start_Point(3, &cells, taken);
	Check("0x5C2D00: all spots taken, one of them", (point == 0 || point == 1) && scenario.HouseIndices[point] == 3);
	// One spot free: that one, whatever the draw.
	bool free = true;
	for (int i = 0; i < 10; ++i) {
		unsigned char some[16] = {0, 1};
		free = free && MPCooperativeClass::Pick_Start_Point(4, &cells, some) == 0 && some[0] == 1;
	}
	Check("0x5C2D00: the free human spot", free);

	NodeNameType::Array.Clear();
	for (int k = 0; k < 16; ++k) {
		scenario.HouseIndices[k] = 0;
	}
	scenario.NumCoopHumanStartSpots = 0;
	scenario.ClearWaypoints();
}

// --- 0x5C3220 -----------------------------------------------------------------------

void TestAlliances()
{
	world.Reset();
	Seven seven;
	HouseClass * const h = seven.House;
	h[0].IsHumanPlayer = true;
	h[2].IsHumanPlayer = true;
	h[3].IsHumanPlayer = true;
	h[5].IsHumanPlayer = true;
	seven.Country[3].MultiplayPassive = true;
	h[0].Team = 4; // the teams are not read
	Unsorted::ScenarioInit = 1;
	Coop mode;
	Check("alliances: true", mode.AllyTeams());
	Check("alliances: the humans with each other", h[0].Allies == (Bit(2) | Bit(5)) && h[2].Allies == (Bit(0) | Bit(5))
		&& h[5].Allies == (Bit(0) | Bit(2)));
	Check("alliances: the others with each other", h[1].Allies == (Bit(4) | Bit(6)) && h[4].Allies == (Bit(1) | Bit(6))
		&& h[6].Allies == (Bit(1) | Bit(4)));
	Check("alliances: the passive house left out", h[3].Allies == 0);
	HouseClass::ArrayCount = 0;
	Check("alliances: no houses", mode.AllyTeams());
}

// --- 0x5C4CA0 -----------------------------------------------------------------------

void TestPlayersBack()
{
	world.Reset();
	Seven seven;
	HouseClass * const h = seven.House;
	std::memcpy(h[0].UIName, u"Al", sizeof(u"Al"));
	std::memcpy(h[2].UIName, u"Bo", sizeof(u"Bo"));
	std::memcpy(h[4].UIName, u"Bo", sizeof(u"Bo")); // the first house of the name wins
	Coop mode;
	unsigned char const network[4] = {1, 2, 3, 4};
	unsigned char const node[6] = {5, 6, 7, 8, 9, 10};
	auto saved = [&](char16_t const * name, int country) {
		NodeNameType * const node2 = new NodeNameType();
		std::memcpy(node2->Name, name, (std::char_traits<char16_t>::length(name) + 1) * sizeof(char16_t));
		node2->Country = country;
		node2->InitialCountry = -1;
		node2->Color = country + 1;
		node2->InitialColor = -2;
		node2->SpectatorFlag = 3;
		node2->HouseIndex = 33;
		node2->Time = 77;
		node2->unknown_int_77 = 6;
		node2->Clan = 9;
		node2->StartPoint = 4;
		std::memcpy(reinterpret_cast<unsigned char *>(node2) + 0x34, "S1", 3);
		reinterpret_cast<IPXAddressClass *>(node2->Address)->Set(network, node, 0x1234);
		return node2;
	};
	NodeNameType * const bo = saved(u"Bo", 2);
	NodeNameType * const zed = saved(u"Zed", 3);
	NodeNameType * const al = saved(u"al", 4);
	mode.Nodes.AddItem(bo);
	mode.Nodes.AddItem(zed);
	mode.Nodes.AddItem(al);
	NodeNameType::Array.AddItem(new NodeNameType()); // the old players go
	SessionClass::Instance.MPlayerCount = 9;
	mode.vt_entry_B0();
	Check("players back: the two with a house's name", NodeNameType::Array.Count == 2 && SessionClass::Instance.MPlayerCount == 2);
	Check("players back: the saved nodes get the house index", bo->HouseIndex == 2 && al->HouseIndex == 0 && zed->HouseIndex == 33);
	bool copied = NodeNameType::Array.Count == 2;
	for (int i = 0; copied && i < 2; ++i) {
		NodeNameType const * const made = NodeNameType::Array.Items[i];
		NodeNameType const * const from = i == 0 ? bo : al;
		copied = std::u16string(made->Name) == std::u16string(from->Name) && made->Country == from->Country
			&& made->InitialCountry == -1 && made->Color == from->Color && made->InitialColor == -2
			&& made->SpectatorFlag == 3 && made->Time == 77 && made->unknown_int_77 == 6 && made->Clan == 9
			&& std::strcmp(reinterpret_cast<char const *>(made) + 0x34, "S1") == 0;
		copied = copied && *reinterpret_cast<IPXAddressClass const *>(made->Address) == *reinterpret_cast<IPXAddressClass const *>(from->Address);
		// Not copied: the start point and the house index (left as
		// allocated in the executable; zero here).
		copied = copied && made->StartPoint == 0 && made->HouseIndex == 0;
	}
	Check("players back: the new nodes", copied);
	// None saved: none, the count 0.
	Coop empty;
	empty.vt_entry_B0();
	Check("players back: none", NodeNameType::Array.Count == 0 && SessionClass::Instance.MPlayerCount == 0);
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	TestStartPoints();
	TestAlliances();
	TestPlayersBack();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
