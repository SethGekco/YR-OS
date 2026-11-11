// VERIFIES 0x6550C0 (RadarClass::GetCellRect)
// VERIFIES 0x65FB80 (RadarEventClass::RadarEventClass)
// VERIFIES 0x65FA70 (RadarEventClass::Create)
// VERIFIES 0x6E2BB0 (TActionClass::RadarEventAdd)
// Expected values worked out by hand from the disassembly (the distances
// are 3-4-5 and 6-8-10 triangles, away from the suppression limits).
#include "game/globals.h"
#include "radar/radarclass.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "trigger/tactionclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

bool Is(RectangleStruct const & rect, int x, int y)
{
	return rect.X == x && rect.Y == y && rect.Width == 1 && rect.Height == 1;
}

void DropEvents(int from)
{
	while (RadarEventClass::Array.Count > from) {
		delete RadarEventClass::Array.Items[RadarEventClass::Array.Count - 1];
		--RadarEventClass::Array.Count;
	}
}

void TestCellRect()
{
	RadarClass & radar = RadarClass::Instance;
	radar.RadarSizeFactor = 2.0f;
	radar.unknown_1490 = 100;
	radar.unknown_1498 = 20;
	radar.unknown_rect_149C = RectangleStruct{10, 30, 300, 200};
	RectangleStruct rect{};
	CellStruct cell{7, 5};
	// Column (100 - 5 + 7) * 2 + 10 = 214, row (5 - 20 + 7) * 2 + 30 = 14.
	Check("cell rect: answers its argument", radar.GetCellRect(&rect, &cell) == &rect);
	Check("cell rect: column and row", Is(rect, 214, 14));
	// A fraction is cut off: 102 * 0.75 + 10 = 86.5; -8 * 0.75 + 30 = 24.
	radar.RadarSizeFactor = 0.75f;
	radar.GetCellRect(&rect, &cell);
	Check("cell rect: truncated", Is(rect, 86, 24));
	// Toward zero for a negative sum: row (4 - 20 + 9) * 0.75 + 0 = -5.25.
	radar.unknown_rect_149C.Y = 0;
	cell = CellStruct{9, 4};
	radar.GetCellRect(&rect, &cell);
	CheckIs("cell rect: a negative row is cut toward zero", rect.Y, -5);
	// One left of the picture's edge is moved onto it: (0 - 1 + 0) * 1 +
	// 10 = 9 = 10 - 1. Two left is not.
	radar.RadarSizeFactor = 1.0f;
	radar.unknown_1490 = 0;
	cell = CellStruct{0, 1};
	radar.GetCellRect(&rect, &cell);
	CheckIs("cell rect: one left of the edge moves onto it", rect.X, 10);
	cell = CellStruct{0, 2};
	radar.GetCellRect(&rect, &cell);
	CheckIs("cell rect: two left stays", rect.X, 8);
	cell = CellStruct{0, 0};
	radar.GetCellRect(&rect, &cell);
	CheckIs("cell rect: on the edge", rect.X, 10);
	// Negative cell words are sign-extended.
	cell = CellStruct{-3, -4};
	radar.GetCellRect(&rect, &cell);
	Check("cell rect: negative cell", Is(rect, 0 + 4 - 3 + 10, -4 - 20 - 3 + 0));
}

void TestEvents()
{
	RulesClass * const savedRules = RulesClass::Instance;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	int const savedFrame = Unsorted::CurrentFrame;
	static RulesClass rules;
	static ScenarioClass scenario;
	RulesClass::Instance = &rules;
	ScenarioClass::Instance = &scenario;
	rules.RadarEventRotationSpeed = 0.25f;
	rules.RadarEventColorSpeed = 0.5f;
	Unsorted::CurrentFrame = 300;
	RadarClass & radar = RadarClass::Instance;
	radar.RadarSizeFactor = 1.0f;
	radar.unknown_1490 = 0;
	radar.unknown_1498 = 0;
	radar.unknown_rect_149C = RectangleStruct{10, 30, 300, 200};
	int const before = RadarEventClass::Array.Count;
	RadarEventClass::LastEventIndex = 6;
	RadarEventClass::LastEventCursor = 0;

	// The table of kinds is the executable's.
	Check("kinds: distances", RadarEventClass::Kinds[0].MinDistance == 8 && RadarEventClass::Kinds[4].MinDistance == 8
		&& RadarEventClass::Kinds[5].MinDistance == 6);
	Check("kinds: who suppresses", RadarEventClass::Kinds[0].SuppressNear && !RadarEventClass::Kinds[1].SuppressNear
		&& !RadarEventClass::Kinds[2].SuppressNear && RadarEventClass::Kinds[3].SuppressNear
		&& RadarEventClass::Kinds[4].SuppressNear && RadarEventClass::Kinds[5].SuppressNear);

	// The constructor. Cell (50, 20): column (50 - 20) + 10 = 40, row
	// (50 + 20) + 30 = 100: (30, 70) within the picture; the edges are
	// 270 and 130 away: 270 is the largest.
	{
		RadarEventClass * const event = new RadarEventClass(2, CellStruct{50, 20});
		Check("event: listed", RadarEventClass::Array.Count == before + 1 && RadarEventClass::Array.Items[before] == event);
		Check("event: kind and cell", event->Type == 2 && event->MapCoords.X == 50 && event->MapCoords.Y == 20);
		Check("event: rotation and colour", event->RotationValue == 0.7853981852531433f && event->RotationSpeed == 0.25f
			&& event->ColorValue == 0.0f && event->ColorSpeed == 0.5f);
		Check("event: both timers started now, empty", event->DurationTimer.StartTime == 300
			&& event->DurationTimer.TimeLeft == 0 && event->VisibilityTimer.StartTime == 300
			&& event->VisibilityTimer.TimeLeft == 0);
		Check("event: rotating and visible", event->Rotating && event->Visible);
		Check("event: its place in the picture", event->RadarX == 30 && event->RadarY == 70);
		Check("event: the largest distance to an edge", event->Speed == 270.0f);
		// The ring: slot (6 + 1) % 8 = 7.
		Check("event: noted in the ring", RadarEventClass::LastEventIndex == 7 && RadarEventClass::LastEventCursor == 7
			&& RadarEventClass::LastEventCells[7].X == 50 && RadarEventClass::LastEventCells[7].Y == 20);
	}
	// Cell (200, 10): (190, 210) in the picture; the edges 110 and -10
	// away: the row itself, 210, is the largest.
	{
		RadarEventClass * const event = new RadarEventClass(2, CellStruct{200, 10});
		Check("event: below the picture", event->RadarX == 190 && event->RadarY == 210 && event->Speed == 210.0f);
		Check("event: the ring wraps to slot 0", RadarEventClass::LastEventIndex == 0
			&& RadarEventClass::LastEventCells[0].X == 200 && RadarEventClass::LastEventCells[7].X == 50);
	}
	// Cell (150, -100): column 250 + 10, row 50 + 30: (250, 50) in the
	// picture; the edges 50 and 150 away: the column itself is the
	// largest.
	{
		RadarEventClass * const event = new RadarEventClass(2, CellStruct{150, -100});
		Check("event: far right", event->RadarX == 250 && event->RadarY == 50 && event->Speed == 250.0f);
	}
	// Cell (40, 30): column 10 + 10, row 70 + 30: (10, 70); the right
	// edge is 290 away, the bottom 130.
	{
		RadarEventClass * const event = new RadarEventClass(2, CellStruct{40, 30});
		Check("event: top left", event->RadarX == 10 && event->RadarY == 70 && event->Speed == 290.0f);
	}
	// Equal distances right and down: cell (155, 35): (120, 190): right
	// 180, bottom 10; the row 190 wins.
	{
		RadarEventClass * const event = new RadarEventClass(2, CellStruct{155, 35});
		Check("event: the row wins", event->RadarX == 120 && event->RadarY == 190 && event->Speed == 190.0f);
	}
	DropEvents(before);

	// Create: a kind that does not suppress always makes an event.
	Check("create: kind 1", RadarEventClass::Create(1, CellStruct{60, 60}) && RadarEventClass::Array.Count == before + 1);
	Check("create: kind 1 again on the same cell", RadarEventClass::Create(1, CellStruct{60, 60})
		&& RadarEventClass::Array.Count == before + 2);
	DropEvents(before);
	// A suppressing kind: nothing within 8 cells of an event of the kind.
	Check("create: kind 0", RadarEventClass::Create(0, CellStruct{60, 60}) && RadarEventClass::Array.Count == before + 1);
	Check("create: 5 cells away is suppressed: false", !RadarEventClass::Create(0, CellStruct{63, 64})
		&& RadarEventClass::Array.Count == before + 1);
	Check("create: 10 cells away is not", RadarEventClass::Create(0, CellStruct{66, 68})
		&& RadarEventClass::Array.Count == before + 2);
	// Another kind is not suppressed by them; kind 5 keeps 6 cells.
	Check("create: another kind nearby", RadarEventClass::Create(5, CellStruct{60, 60})
		&& RadarEventClass::Array.Count == before + 3);
	Check("create: kind 5, 5 cells away", !RadarEventClass::Create(5, CellStruct{57, 56})
		&& RadarEventClass::Array.Count == before + 3);
	Check("create: kind 5, 10 cells away", RadarEventClass::Create(5, CellStruct{54, 52})
		&& RadarEventClass::Array.Count == before + 4);
	// The differences are 16-bit: (-32760, 0) against (32760, 0) wraps to
	// a difference of 16: not suppressed... and (60, 60) against
	// (60 - 65536 + 3, 64) cannot be written as a cell; the wrap is seen
	// from the first pair.
	DropEvents(before);
	RadarEventClass::Create(0, CellStruct{32760, 0});
	Check("create: a wrapped difference counts as 16 cells", RadarEventClass::Create(0, CellStruct{-32760, 0})
		&& RadarEventClass::Array.Count == before + 2);
	DropEvents(before);

	// The map action: kind Value on the cell of waypoint Waypoint.
	static TActionClass action;
	scenario.Waypoints[9] = CellStruct{44, 33};
	action.Waypoint = 9;
	action.Value = 3;
	CellStruct const none{0, 0};
	Check("action: true", action.RadarEventAdd(nullptr, nullptr, nullptr, none));
	Check("action: the event", RadarEventClass::Array.Count == before + 1
		&& RadarEventClass::Array.Items[before]->Type == 3 && RadarEventClass::Array.Items[before]->MapCoords.X == 44
		&& RadarEventClass::Array.Items[before]->MapCoords.Y == 33);
	// Kind 3 suppresses: a second one on the same cell is not made (Create
	// answers false), the action is true all the same.
	Check("action: suppressed, still true", action.RadarEventAdd(nullptr, nullptr, nullptr, none)
		&& RadarEventClass::Array.Count == before + 1);
	DropEvents(before);

	RulesClass::Instance = savedRules;
	ScenarioClass::Instance = savedScenario;
	Unsorted::CurrentFrame = savedFrame;
}

} // namespace

int main()
{
	TestCellRect();
	TestEvents();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
