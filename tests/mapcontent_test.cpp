// VERIFIES 0x5683C0 (MapClass::AddContentAt), VERIFIES 0x5687F0
// (MapClass::RemoveContentAt) and VERIFIES 0x5F5B90
// (ObjectClass::GetFoundationData). Expected states worked out by hand
// from the disassembly of the two map functions.
//
// Both functions reach lower-range members that may not be declared yet
// (see the MERGE note in map/mapclass.h): the checks that need them are
// compiled only when the headers have them, and the test says which were
// left out. The cell walk of RemoveContentAt is checked on real cells only
// while CellClass::RecalcAttributes is absent (it needs tile data this
// test does not build).
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "types/objecttypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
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

// A building that says which layer it is in.
class LayerBuilding : public FakeBuilding
{
public:
	Layer InWhichLayer() const override { return Where; }
	Layer Where = Layer::Ground;
};

// A 0x40000-entry map with cells only where the test puts them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(64)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass & Put(short x, short y)
	{
		CellClass & cell = Storage[static_cast<std::size_t>(Used++)];
		cell.MapCoords = CellStruct{x, y};
		Cells[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
		return cell;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
};

// The checks of the cell walk, for as long as RecalcAttributes is absent.
template <typename Cell>
void WalkChecks()
{
	if constexpr (requires (Cell c) { c.RecalcAttributes(-1); }) {
		std::printf("note: the cell walk checks are off (CellClass::RecalcAttributes is declared)\n");
	} else {
		CellStruct const at{3, 7};

		// Two cells of a three-cell foundation exist; the third does not.
		{
			Board board;
			Cell & here = board.Put(3, 7);
			Cell & east = board.Put(4, 7);
			BuildingTypeClass type;
			type.AllowCellContent = true;
			CellStruct data[4] = {{0, 0}, {1, 0}, {0, 1}, {0x7FFF, 0x7FFF}};
			type.FoundationData = data;
			LayerBuilding building;
			building.Type = &type;
			FakeTechno other(AbstractType::Unit);
			here.FirstObject = &building;
			east.FirstObject = &other;
			other.NextObject = &building;
			east.AltObject = &building;
			MapClass::Instance.RemoveContentAt(&at, &building);
			Check("taken out of the head of one chain", here.FirstObject == nullptr);
			Check("and out of the middle of the other", east.FirstObject == &other && other.NextObject == nullptr);
			Check("the bridge chain is left alone", east.AltObject == &building);
			Check("a building gives back the bits of each cell that exists", building.Unmarks == 2
				&& building.LastUnmarked.X == 4 * 256 + 128 && building.LastUnmarked.Y == 7 * 256 + 128);

			// OnBridge picks the bridge chain.
			building.OnBridge = true;
			here.FirstObject = &building;
			MapClass::Instance.RemoveContentAt(&at, &building);
			Check("on a bridge: the bridge chain", east.AltObject == nullptr && here.FirstObject == &building);
			building.OnBridge = false;

			// The three refusals.
			type.AllowCellContent = false;
			MapClass::Instance.RemoveContentAt(&at, &building);
			Check("a type without AllowCellContent: nothing", here.FirstObject == &building);
			type.AllowCellContent = true;
			building.Where = Layer::Air;
			MapClass::Instance.RemoveContentAt(&at, &building);
			Check("not in the ground layer: nothing", here.FirstObject == &building);
			building.Where = Layer::Ground;
			MapClass::Instance.RemoveContentAt(&at, nullptr);
			Check("no object: nothing", here.FirstObject == &building);

			// A capacity that ends before the cell: skipped.
			MapClass::Instance.Cells.Capacity = 7 * 0x200 + 3;
			MapClass::Instance.RemoveContentAt(&at, &building);
			Check("a cell past the capacity is skipped", here.FirstObject == &building);
			MapClass::Instance.Cells.Capacity = 0x40000;
			MapClass::Instance.RemoveContentAt(&at, &building);
			Check("and taken once it is inside", here.FirstObject == nullptr);
		}

		// A list of 40 cells without an end inside the first 32: the 32nd
		// is overwritten by the terminator, so 31 cells are walked.
		{
			Board board;
			BuildingTypeClass type;
			type.AllowCellContent = true;
			CellStruct data[41];
			for (short i = 0; i < 40; ++i) {
				data[i] = CellStruct{i, 0};
			}
			data[40] = CellStruct{0x7FFF, 0x7FFF};
			type.FoundationData = data;
			LayerBuilding building;
			building.Type = &type;
			Cell * row[40];
			for (short i = 0; i < 40; ++i) {
				row[i] = &board.Put(static_cast<short>(3 + i), 7);
				row[i]->FirstObject = &building;
			}
			MapClass::Instance.RemoveContentAt(&at, &building);
			bool first31 = true;
			for (int i = 0; i < 31; ++i) {
				first31 = first31 && row[i]->FirstObject == nullptr;
			}
			bool rest = true;
			for (int i = 31; i < 40; ++i) {
				rest = rest && row[i]->FirstObject == &building;
			}
			Check("the first 31 cells of an overlong list", first31);
			Check("the rest of it is not reached", rest);
		}

		// A unit takes the one cell of ObjectTypeClass's own list.
		{
			Board board;
			Cell & here = board.Put(3, 7);
			Cell & east = board.Put(4, 7);
			UnitTypeClass type;
			type.AllowCellContent = true;
			FakeTechno unit(AbstractType::Unit);
			unit.TypePtr = &type;
			unit.Location = CoordStruct{900, 1900, 0};
			here.FirstObject = &unit;
			east.FirstObject = &unit;
			MapClass::Instance.RemoveContentAt(&at, &unit);
			Check("a unit: its own cell only", here.FirstObject == nullptr && east.FirstObject == &unit);
			Check("its bits given back under its position", unit.Unmarks == 1 && unit.LastUnmarked.X == 900);
		}
	}
}

// The counting of CellClass::OccupyHeightsCoveringMe, once the fields
// exist. The foundation cells themselves are left out of the map so that
// only the counting runs.
template <typename Type, typename Cell>
void HideChecks()
{
	if constexpr (requires (Type t, Cell c) {
		t.CanHideThings; t.OccupyHeight; t.RemoveOccupy; t.AddOccupy; c.OccupyHeightsCoveringMe; }) {
		Type type;
		type.AllowCellContent = true;
		type.CanHideThings = true;
		type.OccupyHeight = 4;
		for (int i = 0; i < 8; ++i) {
			type.RemoveOccupy[i] = Point2D{0xFFFF, 0xFFFF};
			type.AddOccupy[i] = Point2D{0xFFFF, 0xFFFF};
		}
		CellStruct data[3] = {{0, 0}, {1, 0}, {0x7FFF, 0x7FFF}};
		type.FoundationData = data;
		LayerBuilding building;
		building.Type = &type;
		CellStruct const at{10, 10};

		{
			// Height 4 hides three cells up the screen from each
			// foundation cell, the foundation cell itself first:
			// (10,10) (9,9) (8,8) and (11,10) (10,9) (9,8). The two
			// foundation cells are not on this map.
			Board board;
			Cell & a = board.Put(9, 9);
			Cell & b = board.Put(8, 8);
			Cell & c = board.Put(10, 9);
			Cell & d = board.Put(9, 8);
			Cell & beyond = board.Put(7, 7);
			MapClass::Instance.AddContentAt(&at, &building);
			Check("three cells up from each foundation cell", a.OccupyHeightsCoveringMe == 1 && b.OccupyHeightsCoveringMe == 1
				&& c.OccupyHeightsCoveringMe == 1 && d.OccupyHeightsCoveringMe == 1 && beyond.OccupyHeightsCoveringMe == 0);
			MapClass::Instance.AddContentAt(&at, &building);
			Check("a second building on top counts again", a.OccupyHeightsCoveringMe == 2 && d.OccupyHeightsCoveringMe == 2);
			b.OccupyHeightsCoveringMe = 0;
			MapClass::Instance.RemoveContentAt(&at, &building);
			Check("counted out again, never below zero", a.OccupyHeightsCoveringMe == 1 && b.OccupyHeightsCoveringMe == 0
				&& c.OccupyHeightsCoveringMe == 1 && d.OccupyHeightsCoveringMe == 1);

			type.CanHideThings = false;
			MapClass::Instance.AddContentAt(&at, &building);
			Check("a type that hides nothing", a.OccupyHeightsCoveringMe == 1);
			type.CanHideThings = true;
		}
		{
			// Cells shared by two foundation cells count once: (0,0) and
			// (1,1) give (10,10) (9,9) (8,8) and (11,11) (10,10) (9,9).
			Board board;
			Cell & a = board.Put(9, 9);
			Cell & b = board.Put(8, 8);
			CellStruct diagonal[3] = {{0, 0}, {1, 1}, {0x7FFF, 0x7FFF}};
			type.FoundationData = diagonal;
			MapClass::Instance.AddContentAt(&at, &building);
			Check("each cell once", a.OccupyHeightsCoveringMe == 1 && b.OccupyHeightsCoveringMe == 1);
			type.FoundationData = data;
		}
		{
			// OccupyHeight 1 (and anything lower) still covers one cell: the
			// foundation cell itself, which is not on this map; and the
			// walk stops at the map's edge.
			Board board;
			Cell & a = board.Put(9, 9);
			type.OccupyHeight = 1;
			MapClass::Instance.AddContentAt(&at, &building);
			Check("a height of one: the foundation cell alone", a.OccupyHeightsCoveringMe == 0);
			type.OccupyHeight = 9;
			Cell & corner = board.Put(0, 0);
			Cell & next = board.Put(1, 0);
			CellStruct const edge{1, 1};
			MapClass::Instance.AddContentAt(&edge, &building);
			// (1,1) (0,0) then off the map; (2,1) (1,0) then off the map.
			Check("the walk ends at the edge", corner.OccupyHeightsCoveringMe == 1 && next.OccupyHeightsCoveringMe == 1);
			type.OccupyHeight = 4;
		}
		{
			// The type's extra offsets: +0x1624 counts a cell in (and out
			// again on removal), +0x1664 counts one out on adding only.
			Board board;
			Cell & a = board.Put(9, 9);
			Cell & extra = board.Put(12, 10);
			Cell & untouched = board.Put(13, 10);
			type.RemoveOccupy[0] = Point2D{2, 0};
			type.AddOccupy[3] = Point2D{-1, -1};
			type.AddOccupy[4] = Point2D{3, 0};
			MapClass::Instance.AddContentAt(&at, &building);
			Check("the extra cell is counted in", extra.OccupyHeightsCoveringMe == 1);
			Check("a cell counted by the height is counted out", a.OccupyHeightsCoveringMe == 0);
			Check("a cell at zero stays there", untouched.OccupyHeightsCoveringMe == 0);
			a.OccupyHeightsCoveringMe = 5;
			MapClass::Instance.RemoveContentAt(&at, &building);
			Check("removal undoes the height and the extra cell only", a.OccupyHeightsCoveringMe == 4
				&& extra.OccupyHeightsCoveringMe == 0 && untouched.OccupyHeightsCoveringMe == 0);
		}
	} else {
		std::printf("note: the hide-count checks are off (lower-range fields not declared yet)\n");
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static RulesClass rules;
	RulesClass::Instance = &rules;

	// ObjectClass::GetFoundationData: the type's list, or a lone terminator.
	{
		FakeObject bare(AbstractType::Terrain);
		CellStruct const * const none = bare.GetFoundationData(false);
		Check("no type: a lone terminator", none != nullptr && none[0].X == 0x7FFF && none[0].Y == 0x7FFF);
		Check("the same cell every time", bare.GetFoundationData(true) == none);
		BuildingTypeClass type;
		CellStruct data[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
		type.FoundationData = data;
		bare.TypePtr = &type;
		Check("the type's list", bare.GetFoundationData(false) == data);
		FakeBuilding building;
		building.Type = &type;
		Check("a building asks its type", building.GetFoundationData(true) == data);
	}

	// The refusals of AddContentAt reach no cell at all.
	{
		Board board;
		CellClass & here = board.Put(3, 7);
		CellStruct const at{3, 7};
		BuildingTypeClass type;
		LayerBuilding building;
		building.Type = &type;
		type.AllowCellContent = false;
		MapClass::Instance.AddContentAt(&at, nullptr);
		MapClass::Instance.AddContentAt(&at, &building);
		type.AllowCellContent = true;
		building.Where = Layer::Top;
		MapClass::Instance.AddContentAt(&at, &building);
		Check("refused: the cell holds nothing", here.FirstObject == nullptr && here.AltObject == nullptr);
		// A foundation that lies off the map entirely.
		building.Where = Layer::Ground;
		CellStruct data[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
		type.FoundationData = data;
		CellStruct const nowhere{100, 100};
		MapClass::Instance.AddContentAt(&nowhere, &building);
		MapClass::Instance.RemoveContentAt(&nowhere, &building);
		CellStruct const negative{-5, -5};
		MapClass::Instance.AddContentAt(&negative, &building);
		MapClass::Instance.RemoveContentAt(&negative, &building);
		Check("cells that do not exist are skipped", here.FirstObject == nullptr && building.Unmarks == 0);
	}

	WalkChecks<CellClass>();
	HideChecks<BuildingTypeClass, CellClass>();

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
