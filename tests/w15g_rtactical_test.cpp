// A click on the radar (wave 15g): RTacticalClass::Action on the wave 10a
// world. The radar's picture is at (10, 20), its scale 2 with
// unknown_1490 3 and unknown_1498 4, so the point (18, 32) is the cell
// (6, 5) (a = 8 / 2 - 3 = 1, b = 12 / 2 + 4 = 10; X = 11 / 2 + 0.5 -> 6,
// Y = 9 / 2 + 0.5 -> 5). The callees still pending are seams with
// recording handlers: 0x5353D0 (the selected
// object to act), 0x639DA0 (the planning mode's answer), 0x4AAE90
// (ConvertAction) and 0x4AB9B0 (LeftMouseButtonUp). Expected values by
// hand from the disassembly; the view's jump is compared with
// TacticalClass::SetTacticalPosition (0x6D6070, verified on its own) at
// the held cell.
// VERIFIES 0x6539D0
#include "w10a_world.h"

#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/zbuffer.h"
#include "object/objectclass.h"
#include "planning/planningtokenclass.h"
#include "radar/radarclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <vector>

using namespace W10a;

namespace {

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override { ++Cursors; }
	int Cursors = 0;
};

// The selected object asked what it would do: its answers are set.
struct Doer : FakeObject
{
	int MouseOverCell(CellStruct const * cell, bool, bool) const override
	{
		LastCell = *cell;
		++Asked;
		return CellAction;
	}
	int MouseOverObject(ObjectClass const * object, bool) const override
	{
		LastObject = object;
		++Asked;
		return ObjectAction;
	}
	int CellAction = 0;
	int ObjectAction = 0;
	mutable CellStruct LastCell{-1, -1};
	mutable ObjectClass const * LastObject = nullptr;
	mutable int Asked = 0;
};

struct Converted
{
	CellStruct Cell;
	bool Shrouded;
	ObjectClass * Object;
	int Action;
	bool Unknown;
};

struct Released
{
	CoordStruct Coords;
	CellStruct Cell;
	ObjectClass * Object;
	int Action;
	unsigned Unknown;
};

struct Record
{
	std::vector<Converted> Converts;
	std::vector<Released> Releases;
	std::vector<CellStruct> Asks; // 0x5353D0 with a cell ((-1, -1) for none)
	std::vector<ObjectClass *> AskedFor;
	int PlanningAsked = 0;
	void Clear()
	{
		Converts.clear();
		Releases.clear();
		Asks.clear();
		AskedFor.clear();
		PlanningAsked = 0;
	}
};

bool SameCell(CellStruct a, int x, int y)
{
	return a.X == x && a.Y == y;
}

Mouse mouse;
InputManagerClass input;
Record record;
Doer * doer = nullptr;
int planningAnswer = -1;

// The point both where the mouse is and where the input manager kept the
// last mouse key (read for the key flags 0x55).
bool Click(unsigned flags, Point2D point)
{
	mouse.XY1 = point;
	input.field_0 = point.X;
	input.field_4 = point.Y;
	unsigned key = 0;
	return RTacticalClass::Instance.Action(flags, &key, KeyModifier::None);
}

// The mouse at `mouse`, the input manager's point at `kept`.
bool ClickApart(unsigned flags, Point2D atMouse, Point2D kept)
{
	mouse.XY1 = atMouse;
	input.field_0 = kept.X;
	input.field_4 = kept.Y;
	unsigned key = 0;
	return RTacticalClass::Instance.Action(flags, &key, KeyModifier::None);
}

void TestRefused(RadarClass & radar)
{
	record.Clear();
	DisplayClass & display = DisplayClass::Instance;
	Check("refused: flags 0x22", !Click(0x02, Point2D{18, 32}) && !Click(0x20, Point2D{18, 32}));
	radar.unknown_14B0 = 3;
	Check("refused: mode 3", !Click(0x08, Point2D{18, 32}));
	radar.unknown_14B0 = 1;
	radar.unknown_14AC = 0;
	Check("refused: not shown", !Click(0x08, Point2D{18, 32}));
	radar.unknown_14AC = 1;
	radar.unknown_14B0 = 2;
	Check("refused: mode 2", !Click(0x08, Point2D{18, 32}));
	radar.unknown_14B0 = 1;
	Check("refused: nothing asked", record.Converts.empty() && record.Releases.empty() && record.Asks.empty());

	// Outside the picture: the plain cursor (UpdateCursor 0), refused.
	display.MouseCursorIndex = 5;
	DisplayClass::CursorShown = false;
	Check("outside: refused", !Click(0x08, Point2D{9, 32}) && display.MouseCursorIndex == 0 && DisplayClass::CursorShown);
	display.MouseCursorIndex = 5;
	DisplayClass::CursorShown = false;
	Check("outside: right of it", !Click(0x08, Point2D{60, 32}) && display.MouseCursorIndex == 0);
	display.MouseCursorIndex = 5;
	DisplayClass::CursorShown = false;
	Check("outside: below it", !Click(0x08, Point2D{18, 70}) && display.MouseCursorIndex == 0);
	Check("outside: nothing asked", record.Converts.empty());
}

void TestModeAction()
{
	DisplayClass & display = DisplayClass::Instance;
	// Mode 0's action 0x14: converted (flag 8) and released (flag 4) at
	// the cell's centre, no object; not shrouded without a window.
	display.CurrentSWTypeIndex = 0;
	record.Clear();
	Check("mode 0: taken", Click(0x0C, Point2D{18, 32}));
	Check("mode 0: converted", record.Converts.size() == 1 && SameCell(record.Converts[0].Cell, 6, 5)
		&& !record.Converts[0].Shrouded && record.Converts[0].Object == nullptr && record.Converts[0].Action == 0x14
		&& record.Converts[0].Unknown);
	Check("mode 0: released", record.Releases.size() == 1 && record.Releases[0].Coords.X == 6 * 256 + 128
		&& record.Releases[0].Coords.Y == 5 * 256 + 128 && record.Releases[0].Coords.Z == 0
		&& SameCell(record.Releases[0].Cell, 6, 5) && record.Releases[0].Action == 0x14
		&& record.Releases[0].Unknown == 1 && record.Asks.empty());
	// A band just ended: not released.
	DisplayClass::BandJustEnded = true;
	record.Clear();
	Click(0x0C, Point2D{18, 32});
	Check("mode 0: no release after a band", record.Converts.size() == 1 && record.Releases.empty());
	DisplayClass::BandJustEnded = false;
	// Only the release flag.
	record.Clear();
	Click(0x04, Point2D{18, 32});
	Check("mode 0: release only", record.Converts.empty() && record.Releases.size() == 1);

	// With a window the cell's shroud counts: shrouded unless mapped.
	void * const savedWindow = Game::hWnd;
	int standIn = 0;
	Game::hWnd = &standIn;
	record.Clear();
	Click(0x08, Point2D{18, 32});
	Check("mode 0: shrouded", record.Converts.size() == 1 && record.Converts[0].Shrouded);
	CellClass * const cell = MapClass::Instance.GetCellAt(CellStruct{6, 5});
	cell->AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
	record.Clear();
	Click(0x08, Point2D{18, 32});
	Check("mode 0: mapped", record.Converts.size() == 1 && !record.Converts[0].Shrouded);
	cell->AltFlags &= ~static_cast<unsigned>(AltCellFlag::Mapped);
	Game::hWnd = savedWindow;

	// Mode 1's 0x25 and mode 9's 0x44 are not kept (the quirk): the
	// cursor only.
	display.CurrentSWTypeIndex = 1;
	display.MouseCursorLastIndex = 7;
	record.Clear();
	Check("mode 1: taken", Click(0x0C, Point2D{18, 32}));
	Check("mode 1: not kept, the cursor", record.Converts.empty() && record.Releases.empty()
		&& display.MouseCursorLastIndex == 0);
	display.CurrentSWTypeIndex = 9;
	record.Clear();
	Click(0x0C, Point2D{18, 32});
	Check("mode 9: not kept", record.Converts.empty());
	// Mode 0xB's 0x48 is kept.
	display.CurrentSWTypeIndex = 0xB;
	record.Clear();
	Click(0x08, Point2D{18, 32});
	Check("mode 0xB: kept", record.Converts.size() == 1 && record.Converts[0].Action == 0x48);

	// The point from the input manager with flags 0x55, less the view's
	// width on a sidebar to the right.
	display.CurrentSWTypeIndex = 0;
	record.Clear();
	Check("input: the kept point", ClickApart(0x04, Point2D{200, 200}, Point2D{18, 32}) && record.Releases.size() == 1);
	Check("input: not the mouse's", !ClickApart(0x04, Point2D{18, 32}, Point2D{200, 200}));
	Check("input: the mouse's without a key flag", ClickApart(0x08, Point2D{18, 32}, Point2D{200, 200})
		&& record.Converts.size() == 1);
	GameOptionsClass::Instance.SidebarMode = true;
	record.Clear();
	Click(0x08, Point2D{18 + 640, 32});
	Check("sidebar right: the view's width off", record.Converts.size() == 1 && SameCell(record.Converts[0].Cell, 6, 5));
	GameOptionsClass::Instance.SidebarMode = false;
}

void TestSelected(RadarClass & radar, FakeTechno & tracked)
{
	DisplayClass & display = DisplayClass::Instance;
	display.CurrentSWTypeIndex = 3; // no action of its own
	// Nothing selected: the cursor only.
	display.MouseCursorLastIndex = 7;
	record.Clear();
	Check("no selection: taken", Click(0x0C, Point2D{18, 32}));
	Check("no selection: the cursor", record.Asks.empty() && record.Converts.empty() && display.MouseCursorLastIndex == 0);

	ObjectClass * selection[1] = {doer};
	LentArray<ObjectClass *> selected(ObjectClass::CurrentObjects, selection, 1);
	// The cell: the doer is found for it and asked about it.
	doer->CellAction = 0x26;
	record.Clear();
	Click(0x0C, Point2D{18, 32});
	Check("selection, cell: asked", record.Asks.size() == 1 && SameCell(record.Asks[0], 6, 5)
		&& record.AskedFor[0] == nullptr && SameCell(doer->LastCell, 6, 5));
	Check("selection, cell: its action", record.Converts.size() == 1 && record.Converts[0].Action == 0x26
		&& record.Releases.size() == 1 && record.Releases[0].Action == 0x26);
	// An action the radar does not keep: the cursor.
	doer->CellAction = 0x25;
	display.MouseCursorLastIndex = 7;
	record.Clear();
	Click(0x0C, Point2D{18, 32});
	Check("selection, cell: not kept", record.Converts.empty() && display.MouseCursorLastIndex == 0);

	// A tracked object at the point: the doer is found for it; the cell is
	// the object's place, (2, 3); the object goes along.
	radar.unknown_1258 = new RadarClass::TrackTable;
	radar.unknown_1258->Buckets = new DynamicVectorClass<RadarClass::TrackedObject>[256];
	radar.unknown_1258->BucketCount = 256;
	// x 8, y 12: bucket (8 - 60) & 0xFF = 204.
	radar.unknown_1258->Buckets[204].AddItem(RadarClass::TrackedObject{&tracked, Point2D{8, 12}, &tracked});
	doer->ObjectAction = 0x29;
	record.Clear();
	Click(0x0C, Point2D{18, 32});
	Check("selection, object: asked", record.Asks.size() == 1 && record.AskedFor[0] == &tracked
		&& SameCell(record.Asks[0], -1, -1) && doer->LastObject == &tracked);
	Check("selection, object: converted with it", record.Converts.size() == 1 && record.Converts[0].Object == &tracked
		&& SameCell(record.Converts[0].Cell, 2, 3) && record.Converts[0].Action == 0x29
		&& record.Releases.size() == 1 && record.Releases[0].Object == &tracked
		&& record.Releases[0].Coords.X == 2 * 256 + 128);
	// Not kept: neither the action nor the object.
	doer->ObjectAction = 0x25;
	record.Clear();
	Click(0x0C, Point2D{18, 32});
	Check("selection, object: not kept", record.Converts.empty() && record.Releases.empty());

	// Planning: asked; -1 lets the action through, anything else the
	// cursor.
	PlanningNodeClass::PlanningModeActive = true;
	doer->ObjectAction = 0x29;
	planningAnswer = 0;
	display.MouseCursorLastIndex = 7;
	record.Clear();
	Click(0x0C, Point2D{18, 32});
	Check("planning: held", record.PlanningAsked == 1 && record.Converts.empty() && display.MouseCursorLastIndex == 0);
	planningAnswer = -1;
	record.Clear();
	Click(0x0C, Point2D{18, 32});
	Check("planning: -1 lets it through", record.PlanningAsked == 1 && record.Converts.size() == 1);
	PlanningNodeClass::PlanningModeActive = false;

	delete[] radar.unknown_1258->Buckets;
	delete radar.unknown_1258;
	radar.unknown_1258 = nullptr;
}

void TestJump()
{
	DisplayClass & display = DisplayClass::Instance;
	MapClass & map = MapClass::Instance;
	TacticalClass & tactical = *TacticalClass::Instance;
	display.CurrentSWTypeIndex = 0;
	// The map 8 by 12, the view 640 by 400: 6 cells either side, 6 rows.
	// The edge is 8 - 6 - 1 = 1, the top 6 + 1 + 8 = 15, the bottom 24 - 7
	// + 8 = 25. (6, 5): X - Y = 1 > 0 moves it to (5, 6); X + Y = 11 < 15
	// to (9, 10).
	RectangleStruct const savedMap = map.MapRect;
	map.MapRect = RectangleStruct{0, 0, 8, 12};
	CoordStruct expected;
	map.GetCellAt(CellStruct{9, 10})->GetCellCoords(&expected);
	tactical.TacticalPos = Point2D{0, 0};
	tactical.SetTacticalPosition(&expected);
	Point2D const there = tactical.TacticalPos;
	tactical.TacticalPos = Point2D{1, 1};
	ZBuffer depth{};
	depth.Unknown24 = 5;
	ZBuffer * const savedDepth = ZBuffer::Instance;
	ZBuffer::Instance = &depth;
	// Flag 0x10: no action (flags & 0x50), the jump.
	record.Clear();
	Check("jump: taken", Click(0x10, Point2D{18, 32}));
	Check("jump: no action", record.Converts.empty() && record.Releases.empty());
	Check("jump: the view at the held cell", tactical.TacticalPos.X == there.X && tactical.TacticalPos.Y == there.Y
		&& (there.X != 1 || there.Y != 1));
	Check("jump: the depth buffer reset", depth.Unknown24 == 0x8000);

	// The cursor path with flag 1: the action is not taken and the view
	// jumps too.
	display.CurrentSWTypeIndex = 3;
	tactical.TacticalPos = Point2D{1, 1};
	record.Clear();
	Click(0x01, Point2D{18, 32});
	Check("jump: after the cursor", tactical.TacticalPos.X == there.X && tactical.TacticalPos.Y == there.Y);
	// A kept action ends the click before the jump.
	display.CurrentSWTypeIndex = 0;
	tactical.TacticalPos = Point2D{1, 1};
	Click(0x01, Point2D{18, 32});
	Check("jump: not after an action", tactical.TacticalPos.X == 1 && tactical.TacticalPos.Y == 1);

	ZBuffer::Instance = savedDepth;
	map.MapRect = savedMap;
}

void TestNothing()
{
	// The cell (0, 0) (InitialValues g_b048c0 / g_b048c2) ends the click
	// at once: with unknown_1490 and unknown_1498 0, the picture's corner
	// (10, 20) gives a = b = 0, X = Y = 0.5 -> 0.
	RadarClass & radar = RadarClass::Instance;
	radar.unknown_1490 = 0;
	radar.unknown_1498 = 0;
	DisplayClass::Instance.CurrentSWTypeIndex = 0;
	DisplayClass::Instance.MouseCursorLastIndex = 7;
	record.Clear();
	Check("cell (0, 0): taken", Click(0x0D, Point2D{10, 20}));
	Check("cell (0, 0): nothing else", record.Converts.empty() && record.Releases.empty()
		&& DisplayClass::Instance.MouseCursorLastIndex == 7);
	radar.unknown_1490 = 3;
	radar.unknown_1498 = 4;
}

} // namespace

int main()
{
	static World world;
	RadarClass & radar = RadarClass::Instance;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	InputManagerClass * const savedInput = InputManagerClass::Instance;
	WWMouseClass::Instance = &mouse;
	InputManagerClass::Instance = &input;
	radar.unknown_14B0 = 1;
	radar.unknown_14AC = 1;
	radar.unknown_rect_149C = RectangleStruct{10, 20, 50, 50};
	radar.RadarSizeFactor = 2.0f;
	radar.unknown_1490 = 3;
	radar.unknown_1498 = 4;
	radar.unknown_1258 = nullptr;
	Doer theDoer;
	doer = &theDoer;
	FakeTechno tracked;
	tracked.Location = CoordStruct{2 * 256 + 100, 3 * 256 + 7, 0};

	Pending::Handler pick(0x5353D0, [](CellStruct const * cell, ObjectClass * target) -> ObjectClass * {
		record.Asks.push_back(cell != nullptr ? *cell : CellStruct{-1, -1});
		record.AskedFor.push_back(target);
		return doer;
	});
	Pending::Handler planning(0x639DA0, []() -> int {
		++record.PlanningAsked;
		return planningAnswer;
	});
	Pending::Handler convert(0x4AAE90, [](DisplayClass *, CellStruct const * cell, bool shrouded, ObjectClass * object,
		int action, bool unknown) -> bool {
		record.Converts.push_back(Converted{*cell, shrouded, object, action, unknown});
		return true;
	});
	Pending::Handler release(0x4AB9B0, [](DisplayClass *, CoordStruct const * coords, CellStruct const * cell,
		ObjectClass * object, int action, unsigned unknown) {
		record.Releases.push_back(Released{*coords, *cell, object, action, unknown});
	});

	TestRefused(radar);
	TestModeAction();
	TestSelected(radar, tracked);
	TestJump();
	TestNothing();

	radar.unknown_14B0 = 0;
	radar.unknown_14AC = 0;
	WWMouseClass::Instance = savedMouse;
	InputManagerClass::Instance = savedInput;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
