// Three more of wave 8b, expected values by hand from the pseudocode.
//
// VERIFIES 0x501540 (HouseClass::CanAlly)
// VERIFIES 0x5656D0 (MapClass::IsCellMapped, named by behavior)
// VERIFIES 0x56E7C0 (MapClass::IsBlockClearToMove, named by behavior)
#include "fakes.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "ground/groundtype.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"

#include <cstdio>
#include <memory>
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

struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(64)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
		MapClass::InvalidCell = CellClass{};
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
		MapClass::InvalidCell = CellClass{};
	}
	CellClass & Put(int x, int y)
	{
		CellClass & cell = Storage[static_cast<std::size_t>(Used++)];
		cell.MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		Cells[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
		return cell;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
};

void TestCanAlly()
{
	// Never freed: their destructor (0x512760, converted in wave 15b) tells
	// RulesClass::Instance, which is no rules at the end.
	static HouseTypeClass & country = *new HouseTypeClass;   // side 0
	static HouseTypeClass & passive = *new HouseTypeClass;   // takes no part
	static HouseTypeClass & civilians = *new HouseTypeClass; // the side FindIndex("Civilian") answers
	country.SideIndex = 0;
	passive.SideIndex = 0;
	passive.MultiplayPassive = true;
	civilians.SideIndex = SideClass::FindIndex("Civilian"); // -1 with no such side: still "the Civilian side"
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	int const savedInit = Unsorted::ScenarioInit;
	int const savedMode = SessionClass::Instance.GameMode;
	Unsorted::ScenarioInit = 0;
	SessionClass::Instance.GameMode = 1;

	std::unique_ptr<HouseClass> h[5];
	HouseClass * list[5];
	for (int i = 0; i < 5; ++i) {
		h[i] = std::make_unique<HouseClass>();
		h[i]->ArrayIndex = i;
		h[i]->Type = &country;
		list[i] = h[i].get();
	}
	h[4]->Type = &passive;
	HouseClass::ArrayItems = list;
	HouseClass::ArrayCount = 5;
	HouseClass & me = *h[0];

	// Four active houses, none allied: allying with one leaves two enemies.
	Check("ally: a free house", me.CanAlly(h[1].get()));
	Check("ally: not itself", !me.CanAlly(&me));
	me.Allies = 1u << 1;
	Check("ally: not an ally", !me.CanAlly(h[1].get()));
	Check("ally: another one while two enemies are left", me.CanAlly(h[2].get()));
	// Allied with 1 and 2: of four active houses three are in the
	// alliance; one more would leave none.
	me.Allies = (1u << 1) | (1u << 2);
	Check("ally: the last enemy", !me.CanAlly(h[3].get()));
	// A passive country is not counted either way.
	Check("ally: the passive house does not count as an enemy", !me.CanAlly(h[4].get()));
	// A defeated enemy does not count: with 3 defeated nobody is left, and
	// with 2 allied only (3 alive) one enemy is left: not enough.
	me.Allies = 1u << 1;
	h[3]->Defeated = true;
	Check("ally: defeated houses are not enemies", !me.CanAlly(h[2].get()));
	h[3]->Defeated = false;
	// A defeated house cannot ally at all.
	me.Allies = 0;
	me.Defeated = true;
	Check("ally: a defeated house", !me.CanAlly(h[1].get()));
	// While a scenario is set up anything goes (after the first tests).
	Unsorted::ScenarioInit = 1;
	Check("ally: during setup", me.CanAlly(h[1].get()));
	me.Defeated = false;
	me.Allies = (1u << 1) | (1u << 2);
	Check("ally: during setup even the last enemy", me.CanAlly(h[3].get()));
	Check("ally: during setup not an ally", !me.CanAlly(h[1].get()));
	// The Civilian side: never outside the campaign, even during setup.
	h[3]->Type = &civilians;
	Check("ally: a Civilian house in multiplayer", !me.CanAlly(h[3].get()));
	SessionClass::Instance.GameMode = 0;
	Check("ally: a Civilian house in the campaign", me.CanAlly(h[3].get()));
	h[3]->Type = &country;
	// The same index counts as allied (IsAlliedWith's first test).
	HouseClass twin;
	twin.ArrayIndex = 0;
	twin.Type = &country;
	Check("ally: a house with this house's index", !me.CanAlly(&twin));
	// An index of -1 has no bit.
	twin.ArrayIndex = -1;
	me.Allies = 0xFFFFFFFFu;
	Check("ally: index -1 is never an ally already", me.CanAlly(&twin));
	me.Allies = 0;
	// No house: the executable reads its country through null (a fault);
	// with the fix the count decides (FIX HouseCanAllyNullHouse).
	Unsorted::ScenarioInit = 0;
	if constexpr (Fixes::Enabled) {
		Check("ally: no house, enemies left", me.CanAlly(nullptr));
		me.Allies = (1u << 1) | (1u << 2);
		Check("ally: no house, one enemy left", !me.CanAlly(nullptr));
	}

	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	Unsorted::ScenarioInit = savedInit;
	SessionClass::Instance.GameMode = savedMode;
}

void TestMap()
{
	Board board;
	MapClass & map = MapClass::Instance;
	for (int y = 20; y < 24; ++y) {
		for (int x = 10; x < 14; ++x) {
			board.Put(x, y);
		}
	}

	// IsCellMapped: bit 3 of AltFlags.
	map.GetCellAt(CellStruct{10, 20})->AltFlags = 0x8;
	map.GetCellAt(CellStruct{11, 20})->AltFlags = 0xFFFFFFF7u;
	Check("mapped: the bit", map.IsCellMapped(CellStruct{10, 20}));
	Check("mapped: every other bit", !map.IsCellMapped(CellStruct{11, 20}));
	Check("mapped: off the map is the stand-in cell", !map.IsCellMapped(CellStruct{300, 300})
		&& MapClass::InvalidCell.MapCoords.X == 300 && MapClass::InvalidCell.MapCoords.Y == 300);
	MapClass::InvalidCell.AltFlags = 0x8;
	Check("mapped: whose flags count", map.IsCellMapped(CellStruct{301, 300}));
	MapClass::InvalidCell.AltFlags = 0;

	// IsBlockClearToMove. Winged movement (4) is always clear, so only the
	// overlay test decides.
	CellStruct const origin{10, 20};
	Check("block: winged over empty cells", map.IsBlockClearToMove(&origin, 4, 4, 4, -1, MovementZone::Normal, -1, false, true));
	map.GetCellAt(CellStruct{12, 23})->OverlayTypeIndex = 5;
	Check("block: an overlay in the block", !map.IsBlockClearToMove(&origin, 4, 4, 4, -1, MovementZone::Normal, -1, false, true));
	Check("block: overlays not asked about", map.IsBlockClearToMove(&origin, 4, 4, 4, -1, MovementZone::Normal, -1, false, false));
	// Width runs along X, height along Y: (12, 23) is the third column, the
	// fourth row.
	Check("block: two columns do not reach it", map.IsBlockClearToMove(&origin, 2, 4, 4, -1, MovementZone::Normal, -1, false, true));
	Check("block: three columns do", !map.IsBlockClearToMove(&origin, 3, 4, 4, -1, MovementZone::Normal, -1, false, true));
	Check("block: three rows do not reach it", map.IsBlockClearToMove(&origin, 4, 3, 4, -1, MovementZone::Normal, -1, false, true));
	Check("block: nothing to look at", map.IsBlockClearToMove(&origin, 0, 4, 4, -1, MovementZone::Normal, -1, false, true)
		&& map.IsBlockClearToMove(&origin, 4, 0, 0, -1, MovementZone::Normal, -1, false, true)
		&& map.IsBlockClearToMove(&origin, -1, -1, 0, -1, MovementZone::Normal, -1, false, true));
	map.GetCellAt(CellStruct{12, 23})->OverlayTypeIndex = -1;

	// Ground movement (speed type 0) asks each cell: occupation, level and
	// the bridge flag arrive where IsClearToMove expects them.
	float const savedCost = GroundType::Array[0].Cost[0];
	GroundType::Array[0].Cost[0] = 1.0f;
	Check("block: ground movement over free cells", map.IsBlockClearToMove(&origin, 2, 2, 0, -1, MovementZone::Normal, -1, false, false));
	map.GetCellAt(CellStruct{11, 21})->OccupationFlags = 0x20;
	Check("block: an occupied cell", !map.IsBlockClearToMove(&origin, 2, 2, 0, -1, MovementZone::Normal, -1, false, false));
	Check("block: it lies outside a one by two block", map.IsBlockClearToMove(&origin, 1, 2, 0, -1, MovementZone::Normal, -1, false, false));
	map.GetCellAt(CellStruct{11, 21})->OccupationFlags = 0;
	Check("block: the level asked for (0 is the cells')", map.IsBlockClearToMove(&origin, 2, 2, 0, -1, MovementZone::Normal, 0, false, false));
	Check("block: another level", !map.IsBlockClearToMove(&origin, 2, 2, 0, -1, MovementZone::Normal, 2, false, false));
	map.GetCellAt(CellStruct{10, 20})->Flags = 0x100; // a bridge head at ground level
	Check("block: under a bridge head without the bridge flag", !map.IsBlockClearToMove(&origin, 1, 1, 0, -1, MovementZone::Normal, 0, false, false));
	Check("block: with the bridge flag", map.IsBlockClearToMove(&origin, 1, 1, 0, -1, MovementZone::Normal, 0, true, false));
	GroundType::Array[0].Cost[0] = 0.0f;
	map.GetCellAt(CellStruct{10, 20})->Flags = 0;
	Check("block: ground that cannot be crossed", !map.IsBlockClearToMove(&origin, 1, 1, 0, -1, MovementZone::Normal, -1, false, false));
	GroundType::Array[0].Cost[0] = savedCost;
}

} // namespace

int main()
{
	TestCanAlly();
	TestMap();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
