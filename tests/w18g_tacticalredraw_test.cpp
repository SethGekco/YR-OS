// Render's building and terrain passes (wave 18g): the box over each visible
// cell, the dirty areas from the last to the first, then the whole view or
// the two given areas. Expected values by hand from the disassembly:
// CoordsToScreen of a cell corner (X 256 x, Y 256 y, Z 0) is (30 (x - y),
// 15 (x + y)), and a box is that less TacticalPos, 30 to the left and
// moved down by DSurface::ViewBounds.Y.
// VERIFIES 0x6D3870
// VERIFIES 0x6D3AC0
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "layer/layerclass.h"
#include "tactical/tacticalclass.h"
#include "terraintype/terraintypeclass.h"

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

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

// An object of the ground layer that covers the whole screen (slot 75)
// and keeps the bounds of every draw it is asked for (slot 65).
template<class Base>
struct Drawn : Base
{
	RectangleStruct * GetRenderDimensions(RectangleStruct * result) override
	{
		*result = RectangleStruct{-10000, -10000, 20000, 20000};
		return result;
	}
	bool DrawIfVisible(RectangleStruct * bounds, bool force, unsigned) override
	{
		Bounds.push_back(*bounds);
		AllForced = AllForced && force;
		return true;
	}
	std::vector<RectangleStruct> Bounds;
	bool AllForced = true;
};

template<class T>
struct Lent
{
	Lent(DynamicVectorClass<T> & vector, std::vector<T> & items)
		: Vector(vector), Items(vector.Items), Count(vector.Count), Capacity(vector.Capacity), Allocated(vector.IsAllocated)
	{
		vector.Items = items.data();
		vector.Count = static_cast<int>(items.size());
		vector.Capacity = static_cast<int>(items.size());
		vector.IsAllocated = false;
	}
	~Lent()
	{
		Vector.Items = Items;
		Vector.Count = Count;
		Vector.Capacity = Capacity;
		Vector.IsAllocated = Allocated;
	}
	DynamicVectorClass<T> & Vector;
	T * Items;
	int Count;
	int Capacity;
	bool Allocated;
};

bool Drew(std::vector<RectangleStruct> const & got, std::vector<RectangleStruct> const & want)
{
	if (got.size() != want.size()) {
		return false;
	}
	for (std::size_t i = 0; i < got.size(); ++i) {
		if (!Same(got[i], want[i])) {
			return false;
		}
	}
	return true;
}

void TestPasses(TacticalClass & tactical)
{
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 20, 200, 100};
	tactical.TacticalPos = Point2D{10, 5};

	// Two visible cells (the real constructor; only MapCoords is read).
	CellClass cellA;
	CellClass cellB;
	cellA.MapCoords = CellStruct{3, 1};
	cellB.MapCoords = CellStruct{1, 4};
	tactical.VisibleCells[0] = &cellA;
	tactical.VisibleCells[1] = &cellB;
	tactical.VisibleCellCount = 2;
	// Cell (3, 1): (60, 60) on the screen, the box {60 - 10 - 30, 60 - 5 +
	// 20} = {20, 75, 60, 30}. Had the centre (+128 leptons) been kept, Y
	// would be 75 and the box's Y 90. Cell (1, 4): (-90, 75), the box
	// {-130, 90, 60, 30}.
	RectangleStruct const boxA{20, 75, 60, 30};
	RectangleStruct const boxB{-130, 90, 60, 30};

	// Dirty areas, moved down by 20 and cut by the view {0, 20, 200, 100}:
	// {10, -15, 50, 20} becomes {10, 20, 50, 5}; {190, 0, 30, 10} becomes
	// {190, 20, 10, 10}; {300, 0, 10, 10} lies outside and is skipped.
	std::vector<DirtyAreaStruct> dirty(3);
	dirty[0].Rect = RectangleStruct{10, -15, 50, 20};
	dirty[1].Rect = RectangleStruct{190, 0, 30, 10};
	dirty[2].Rect = RectangleStruct{300, 0, 10, 10};
	Lent<DirtyAreaStruct> lentDirty(Drawing::DirtyAreas, dirty);
	RectangleStruct const cut0{10, 20, 50, 5};
	RectangleStruct const cut1{190, 20, 10, 10};

	BuildingTypeClass buildingType;
	TerrainTypeClass treeType;
	// Left alive in the test's world, as the layer scan tests leave theirs.
	auto * building = new Drawn<FakeBuilding>;
	building->Type = &buildingType;
	building->IsAlive = true;
	auto * tree = new Drawn<FakeTerrain>;
	tree->Type = &treeType;
	tree->IsAlive = true;
	std::vector<ObjectClass *> items{building, tree};
	Lent<ObjectClass *> lentGround(LayerArray[static_cast<int>(Layer::Ground)], items);

	RectangleStruct const first{5, 5, 10, 10};
	RectangleStruct const emptyWidth{0, 0, 0, 10};
	tactical.RedrawBuildings(&first, &emptyWidth, false);
	Check("buildings: the cells, the dirty areas last first, then the first area",
		Drew(building->Bounds, {boxA, boxB, cut1, cut0, first}) && building->AllForced);
	Check("buildings: no terrain drawn", tree->Bounds.empty());

	building->Bounds.clear();
	RectangleStruct const emptyHeight{5, 5, 10, -1};
	RectangleStruct const second{1, 2, 3, 4};
	tactical.RedrawTerrain(&emptyHeight, &second, false);
	Check("terrain: the same passes, the second area", Drew(tree->Bounds, {boxA, boxB, cut1, cut0, second})
		&& tree->AllForced);
	Check("terrain: no building drawn", building->Bounds.empty());

	// The whole view: the given areas are not read.
	tree->Bounds.clear();
	tactical.VisibleCellCount = 0;
	tactical.RedrawTerrain(&first, &second, true);
	Check("whole: the dirty areas, then the view", Drew(tree->Bounds, {cut1, cut0, DSurface::ViewBounds}));

	// Nothing visible, no dirty area: only the given areas.
	{
		std::vector<DirtyAreaStruct> none;
		Lent<DirtyAreaStruct> lentNone(Drawing::DirtyAreas, none);
		building->Bounds.clear();
		tactical.RedrawBuildings(&first, &first, false);
		Check("given only: each area as it is", Drew(building->Bounds, {first, first}));
	}

	tactical.VisibleCellCount = 0;
	tactical.VisibleCells[0] = nullptr;
	tactical.VisibleCells[1] = nullptr;
	DSurface::ViewBounds = savedView;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static TacticalClass tactical{};
	TestPasses(tactical);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
