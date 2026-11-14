// VERIFIES 0x4AA440
// VERIFIES 0x4AAB30
// MapClass::PickCellOnEdge and its edge test IsEdgeCellClear (wave 13b,
// middle range), on the wave 10a ground with the visible area narrowed to
// {0, 0, 6, 4} (MapRect width 4): the usable area is then 4 < x + y <= 14,
// x - y < 8 and y - x < 4. Expected cells by hand from the disassembly's
// formulas, checked against a small Python model of the same arithmetic
// (the edge walks for every start along an edge); the random draws are the
// scenario generator's next ones, taken from a copy of it.
#include "w10a_world.h"

#include "game/initialvalues.h"

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

MapClass & Map() { return MapClass::Instance; }

bool At(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

constexpr int Wheel = 2;
constexpr int Winged = 4;

CellStruct const Zero{0, 0};

// What the scenario's generator will draw next for [min, max].
int NextDraw(int min, int max)
{
	Randomizer copy = ScenarioClass::Instance->Random;
	return copy.RandomRanged(min, max);
}

// A techno standing in a cell (the TechnoClass constructor sets the techno
// flag FindTechnoNearestTo asks for).
struct Standing
{
	FakeTechno Techno;
	CellClass * Cell = nullptr;
	void In(int x, int y)
	{
		Out();
		Cell = &world.At(x, y);
		Techno.Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
		Cell->FirstObject = &Techno;
	}
	void Out()
	{
		if (Cell != nullptr) {
			Cell->FirstObject = nullptr;
			Cell = nullptr;
		}
	}
	~Standing() { Out(); }
};

void Narrow()
{
	world.Reset();
	Map().VisibleRect = RectangleStruct{0, 0, 6, 4};
}

// --- 0x4AAB30 ---------------------------------------------------------------
void TestEdgeCellClear()
{
	Narrow();
	CellStruct const edge{1, 7};
	CellStruct const inner{2, 6};
	Standing blocker;
	Check("clear: both cells free", Map().IsEdgeCellClear(edge, inner, Wheel, -1, MovementZone::Normal));
	// Winged: always.
	blocker.In(1, 7);
	Check("clear: winged over anything", Map().IsEdgeCellClear(edge, inner, Winged, -1, MovementZone::Normal));
	// A techno on either cell.
	Check("not clear: a techno on the edge cell", !Map().IsEdgeCellClear(edge, inner, Wheel, -1, MovementZone::Normal));
	blocker.In(2, 6);
	Check("not clear: a techno on the inner cell", !Map().IsEdgeCellClear(edge, inner, Wheel, -1, MovementZone::Normal));
	blocker.Out();
	// Ground the speed cannot cross (water costs nothing for wheels here).
	world.At(1, 7).Land = LandType::Water;
	Check("not clear: the edge cell impassable", !Map().IsEdgeCellClear(edge, inner, Wheel, -1, MovementZone::Normal));
	world.At(1, 7).Land = LandType::Clear;
	world.At(2, 6).Land = LandType::Water;
	Check("not clear: the inner cell impassable", !Map().IsEdgeCellClear(edge, inner, Wheel, -1, MovementZone::Normal));
	world.At(2, 6).Land = LandType::Clear;
	// The zone is asked of the inner cell only: one that differs from the
	// inner cell's says no.
	int const zone = Map().GetMovementZoneType(inner, MovementZone::Normal, true);
	Check("clear: the inner cell's own zone", Map().IsEdgeCellClear(edge, inner, Wheel, zone, MovementZone::Normal));
	Check("not clear: another zone", !Map().IsEdgeCellClear(edge, inner, Wheel, zone + 1, MovementZone::Normal));
}

// --- 0x4AA440 ---------------------------------------------------------------
void TestFromStart()
{
	Narrow();
	CellStruct result{99, 99};
	// (5, 5): visible (2, 6), nearer the bottom: the south edge's columns
	// (4, 8), (7, 8), (8, 7), (9, 6), (10, 5), (11, 4); the nearest
	// (distance 3, the first of three) wins.
	CellStruct * answer = Map().PickCellOnEdge(&result, 0, CellStruct{5, 5}, Zero, Winged, false, MovementZone::Normal);
	Check("south from (5, 5): the nearest column", answer == &result && At(result, 4, 8));
	// (3, 5): visible (1, 4), nearer the west side: column -1 from row 4,
	// (1, 7) outside the usable area. The edge asked for is ignored.
	Map().PickCellOnEdge(&result, 1, CellStruct{3, 5}, Zero, Winged, false, MovementZone::Normal);
	Check("west from (3, 5)", At(result, 1, 7));
	// The fallback stands in for a zero start.
	Map().PickCellOnEdge(&result, 2, Zero, CellStruct{3, 5}, Winged, false, MovementZone::Normal);
	Check("west from the fallback (3, 5)", At(result, 1, 7));
	// (3, 3): visible (2, 2), nearer the top: row -1 from column 2.
	Map().PickCellOnEdge(&result, 2, CellStruct{3, 3}, Zero, Winged, false, MovementZone::Normal);
	Check("north from (3, 3)", At(result, 2, 1));
	// (7, 1): visible (5, 4), nearer the east side: column 6 from row 4.
	Map().PickCellOnEdge(&result, 3, CellStruct{7, 1}, Zero, Winged, false, MovementZone::Normal);
	Check("east from (7, 1)", At(result, 8, 0));

	// On the ground: a techno on (1, 7), or on the cell inside it (2, 6),
	// passes on to the next row's (2, 7).
	Standing blocker;
	Map().PickCellOnEdge(&result, 0, CellStruct{3, 5}, Zero, Wheel, false, MovementZone::Normal);
	Check("wheels, west from (3, 5), free", At(result, 1, 7));
	blocker.In(1, 7);
	Map().PickCellOnEdge(&result, 0, CellStruct{3, 5}, Zero, Wheel, false, MovementZone::Normal);
	Check("wheels, west from (3, 5), the edge cell taken", At(result, 2, 7));
	blocker.In(2, 6);
	Map().PickCellOnEdge(&result, 0, CellStruct{3, 5}, Zero, Wheel, false, MovementZone::Normal);
	Check("wheels, west from (3, 5), the inner cell taken", At(result, 2, 7));
	blocker.Out();
	// Validated: the start's zone, which the inner cells share.
	Map().PickCellOnEdge(&result, 0, CellStruct{3, 5}, Zero, Wheel, true, MovementZone::Normal);
	Check("wheels validated, west from (3, 5)", At(result, 1, 7));
	// The south edge on the ground: (4, 8) taken, (7, 8) is next nearest.
	blocker.In(4, 8);
	Map().PickCellOnEdge(&result, 0, CellStruct{5, 5}, Zero, Wheel, false, MovementZone::Normal);
	Check("wheels, south from (5, 5), the nearest taken", At(result, 7, 8));
	blocker.Out();
}

void TestNoStart()
{
	Narrow();
	CellStruct result{99, 99};
	// North (edge 0, and -1 for it): a random column of row 0; every cell
	// of that row is outside (x + y = 4).
	CellStruct const north[] = {{0, 4}, {1, 3}, {2, 2}, {3, 1}, {4, 0}, {5, -1}};
	for (int edge : {0, -1}) {
		int const drawn = NextDraw(1, 6);
		Map().PickCellOnEdge(&result, edge, Zero, Zero, Winged, false, MovementZone::Normal);
		Check(edge == 0 ? "north: the drawn column" : "edge -1: north", result.X == north[drawn - 1].X
			&& result.Y == north[drawn - 1].Y);
	}
	// East (1): column 6 from a random row of eight; all outside (x - y
	// of 8 or 9).
	CellStruct const east[] = {{6, -2}, {7, -2}, {7, -1}, {8, -1}, {8, 0}, {9, 0}, {9, 1}, {10, 1}};
	for (int i = 0; i < 4; ++i) {
		int const drawn = NextDraw(1, 8);
		Map().PickCellOnEdge(&result, 1, Zero, Zero, Winged, false, MovementZone::Normal);
		Check("east: the drawn row", result.X == east[drawn - 1].X && result.Y == east[drawn - 1].Y);
	}
	// West (3): column 0 (not -1, quirk kept), from a row drawn from 0 to
	// 8 less one (row -1 possible: C's remainder keeps it -1), walking on
	// past the cells inside the usable area. Indexed by the draw.
	CellStruct const west[] = {{0, 3}, {0, 4}, {1, 5}, {1, 5}, {2, 6}, {2, 6}, {3, 7}, {3, 7}, {0, 4}};
	for (int i = 0; i < 6; ++i) {
		int const drawn = NextDraw(0, 8);
		Map().PickCellOnEdge(&result, 3, Zero, Zero, Winged, false, MovementZone::Normal);
		Check("west: from the drawn row", result.X == west[drawn].X && result.Y == west[drawn].Y);
	}
	// South (2): a column drawn (unused), then one of the six columns'
	// cells at random.
	CellStruct const south[] = {{4, 8}, {7, 8}, {8, 7}, {9, 6}, {10, 5}, {11, 4}};
	for (int i = 0; i < 4; ++i) {
		Randomizer copy = ScenarioClass::Instance->Random;
		copy.RandomRanged(1, 6);
		int const pick = copy.RandomRanged(0, 5);
		Map().PickCellOnEdge(&result, 2, Zero, Zero, Winged, false, MovementZone::Normal);
		Check("south: a column at random", result.X == south[pick].X && result.Y == south[pick].Y);
	}
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	RectangleStruct const saved = Map().VisibleRect;
	TestEdgeCellClear();
	TestFromStart();
	TestNoStart();
	Map().VisibleRect = saved;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
