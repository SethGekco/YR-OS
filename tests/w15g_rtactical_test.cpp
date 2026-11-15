// A click on the radar (wave 15g): RTacticalClass::Action on the wave 10a
// world. The radar's picture is at (10, 20), its scale 2 with
// unknown_1490 3 and unknown_1498 4, so the point (18, 32) is the cell
// (6, 5) (a = 8 / 2 - 3 = 1, b = 12 / 2 + 4 = 10; X = 11 / 2 + 0.5 -> 6,
// Y = 9 / 2 + 0.5 -> 5). The selected object to act (0x5353D0, converted
// in wave 15b) is the only one selected, the doer, read back from what it
// was asked. The planning mode's answer (Planning::SelectionMode,
// 0x639DA0, converted in wave 15b) is the real one, read from the
// selection. ConvertAction (0x4AAE90) and LeftMouseButtonUp (0x4AB9B0),
// converted in wave 15b, are the real ones; what they were handed is read
// back from what they do (both are verified on their own in
// w15l_displayaction_test): the action from the cursor ConvertAction
// shows for it (0x70F0B0, converted in wave 16a, passes it through: 0x35
// for 0x14, 0x32 for 0x26, 0x2F for 0x29, 0x54 for 0x48; Harvest 6 is
// 0x15 on a clear cell and the plain 0 in the shroud; all kept as radar
// cursors, which shows the radar flag), its cell from the planning
// waypoint being moved, which follows it (DisplayClass::PlanningMode with
// unknown_11BC set: the probe), its object from the tracked techno being
// marked under the mouse; the release's cell and action from the
// SpecialPlace event of the superweapon type of that action, and its
// object from the selected doer's order at it (every release ends by
// clearing Game::SelectionCommandFlag, 0x731CF0). The release's coordinates and
// its radar flag are not read by LeftMouseButtonUp: not checked. Expected
// values by hand from the disassembly; the view's jump is compared with
// TacticalClass::SetTacticalPosition (0x6D6070, verified on its own) at
// the held cell.
// VERIFIES 0x6539D0
#include "w10a_world.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/typeselecting.h"
#include "graphics/zbuffer.h"
#include "map/waypointpathclass.h"
#include "object/objectclass.h"
#include "planning/planningtokenclass.h"
#include "radar/radarclass.h"
#include "super/superweapontypeclass.h"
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

// A 16-bit surface for the mouse palette ConvertAction colours.
class FakeSurface : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
};

// The selected object asked what it would do: its answers are set; the
// orders of a release are recorded.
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
	bool CellClickedAction(int, CellStruct *, CellStruct *, bool) override
	{
		++Orders;
		OrderedObject = nullptr;
		return true;
	}
	bool ObjectClickedAction(int, ObjectClass * target, bool) override
	{
		++Orders;
		OrderedObject = target;
		return true;
	}
	int CellAction = 0;
	int ObjectAction = 0;
	int Orders = 0;
	ObjectClass * OrderedObject = nullptr;
	mutable CellStruct LastCell{-1, -1};
	mutable ObjectClass const * LastObject = nullptr;
	mutable int Asked = 0;
};

struct Converted
{
	CellStruct Cell;
	int Cursor; // the cursor shown for the action
	ObjectClass * Object;
	bool Unknown;
};

struct Released
{
	CellStruct Cell;
	ObjectClass * Object;
	int Action;
};

struct Record
{
	std::vector<Converted> Converts;
	std::vector<Released> Releases;
	void Clear();
};

bool SameCell(CellStruct a, int x, int y)
{
	return a.X == x && a.Y == y;
}

Mouse mouse;
InputManagerClass input;
Record record;
Doer * doer = nullptr;
FakeTechno * trackedObject = nullptr;

// The superweapon types whose actions the radar releases: the type's
// index tells the action.
int const ReleasedActions[4] = {0x14, 0x26, 0x29, 0x48};
int releasesSeen = 0;

// The doer's questions cleared too.
void Record::Clear()
{
	Converts.clear();
	Releases.clear();
	EventClass::OutList.Count = 0;
	EventClass::OutList.Head = 0;
	EventClass::OutList.Tail = 0;
	if (doer != nullptr) {
		doer->Asked = 0;
		doer->LastCell = CellStruct{-1, -1};
		doer->LastObject = nullptr;
	}
}

// The radar's click, with what ConvertAction and LeftMouseButtonUp were
// handed read back: the cursor is shown anew so that its index and radar
// flag are kept; the planning waypoint being moved (the probe) takes
// ConvertAction's cell; the release's events are taken off the queue.
bool Act(unsigned flags)
{
	DisplayClass & display = DisplayClass::Instance;
	std::size_t const releases = record.Releases.size();
	int const orders = doer->Orders;
	DisplayClass::CursorShown = false;
	display.MouseCursorIndex = 0x77;
	WaypointClass probe{-1, -1, -1};
	display.PlanningMode = true;
	display.unknown_11BC = &probe;
	if (trackedObject != nullptr) {
		trackedObject->IsMouseHovering = false;
	}
	Game::SelectionCommandFlag = true;
	unsigned key = 0;
	bool const taken = RTacticalClass::Instance.Action(flags, &key, KeyModifier::None);
	display.PlanningMode = false;
	display.unknown_11BC = nullptr;
	if (probe.X != -1) {
		ObjectClass * const object = trackedObject != nullptr && trackedObject->IsMouseHovering ? trackedObject : nullptr;
		record.Converts.push_back(Converted{CellStruct{static_cast<short>(probe.X / 256), static_cast<short>(probe.Y / 256)},
			display.MouseCursorIndex, object, display.MouseCursorIsMini});
	}
	EventQueue<128> & queue = EventClass::OutList;
	for (int i = 0; i < queue.Count; ++i) {
		EventClass const & event = queue[(queue.Head + i) & 127];
		if (event.Type == EventType::SpecialPlace) {
			record.Releases.push_back(Released{event.SpecialPlace.Location,
				doer->Orders > orders ? doer->OrderedObject : nullptr, ReleasedActions[event.SpecialPlace.ID]});
		}
	}
	queue.Count = 0;
	queue.Head = 0;
	queue.Tail = 0;
	// Every release here places a superweapon type and ends by clearing
	// the flag; nothing else here clears it.
	bool const released = record.Releases.size() > releases;
	releasesSeen += released ? 1 : 0;
	Check("a release ends, nothing else does", Game::SelectionCommandFlag != released);
	Game::SelectionCommandFlag = false;
	return taken;
}

// The point both where the mouse is and where the input manager kept the
// last mouse key (read for the key flags 0x55).
bool Click(unsigned flags, Point2D point)
{
	mouse.XY1 = point;
	input.field_0 = point.X;
	input.field_4 = point.Y;
	return Act(flags);
}

// The mouse at `mouse`, the input manager's point at `kept`.
bool ClickApart(unsigned flags, Point2D atMouse, Point2D kept)
{
	mouse.XY1 = atMouse;
	input.field_0 = kept.X;
	input.field_4 = kept.Y;
	return Act(flags);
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
	Check("refused: nothing asked", record.Converts.empty() && record.Releases.empty() && doer->Asked == 0);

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
		&& record.Converts[0].Object == nullptr && record.Converts[0].Cursor == 0x35 && record.Converts[0].Unknown);
	Check("mode 0: released", record.Releases.size() == 1 && SameCell(record.Releases[0].Cell, 6, 5)
		&& record.Releases[0].Action == 0x14 && record.Releases[0].Object == nullptr && doer->Asked == 0);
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

	// With a window the cell's shroud counts: shrouded unless mapped. Seen
	// through the selected doer's Harvest (mode 3 has no action of its
	// own): 0x15 on a clear cell, 0 in the shroud.
	{
		ObjectClass * selection[1] = {doer};
		LentArray<ObjectClass *> selected(ObjectClass::CurrentObjects, selection, 1);
		doer->CellAction = 6;
		display.CurrentSWTypeIndex = 3;
		record.Clear();
		Click(0x08, Point2D{18, 32});
		Check("mode 3: clear without a window", record.Converts.size() == 1 && record.Converts[0].Cursor == 0x15);
		void * const savedWindow = Game::hWnd;
		int standIn = 0;
		Game::hWnd = &standIn;
		record.Clear();
		Click(0x08, Point2D{18, 32});
		Check("mode 3: shrouded", record.Converts.size() == 1 && record.Converts[0].Cursor == 0);
		CellClass * const cell = MapClass::Instance.GetCellAt(CellStruct{6, 5});
		cell->AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
		record.Clear();
		Click(0x08, Point2D{18, 32});
		Check("mode 3: mapped", record.Converts.size() == 1 && record.Converts[0].Cursor == 0x15);
		cell->AltFlags &= ~static_cast<unsigned>(AltCellFlag::Mapped);
		Game::hWnd = savedWindow;
		doer->CellAction = 0;
		display.CurrentSWTypeIndex = 0;
	}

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
	Check("mode 0xB: kept", record.Converts.size() == 1 && record.Converts[0].Cursor == 0x54);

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
	Check("no selection: the cursor", doer->Asked == 0 && record.Converts.empty() && display.MouseCursorLastIndex == 0);

	ObjectClass * selection[1] = {doer};
	LentArray<ObjectClass *> selected(ObjectClass::CurrentObjects, selection, 1);
	// The cell: the doer is found for it and asked about it (and asked
	// again by the release's order there).
	doer->CellAction = 0x26;
	record.Clear();
	Click(0x0C, Point2D{18, 32});
	Check("selection, cell: asked", doer->Asked == 2 && SameCell(doer->LastCell, 6, 5) && doer->LastObject == nullptr);
	Check("selection, cell: its action", record.Converts.size() == 1 && record.Converts[0].Cursor == 0x32
		&& record.Releases.size() == 1 && record.Releases[0].Action == 0x26 && SameCell(record.Releases[0].Cell, 6, 5)
		&& record.Releases[0].Object == nullptr);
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
	Check("selection, object: asked", doer->Asked == 2 && doer->LastObject == &tracked
		&& SameCell(doer->LastCell, -1, -1));
	Check("selection, object: converted with it", record.Converts.size() == 1 && record.Converts[0].Object == &tracked
		&& SameCell(record.Converts[0].Cell, 2, 3) && record.Converts[0].Cursor == 0x2F
		&& record.Releases.size() == 1 && record.Releases[0].Object == &tracked
		&& SameCell(record.Releases[0].Cell, 2, 3));
	// Not kept: neither the action nor the object.
	doer->ObjectAction = 0x25;
	record.Clear();
	Click(0x0C, Point2D{18, 32});
	Check("selection, object: not kept", record.Converts.empty() && record.Releases.empty());

	// Planning: the selection's answer is asked; the doer is not a techno,
	// so the answer is 2 and the action is held: the cursor.
	PlanningNodeClass::PlanningModeActive = true;
	doer->ObjectAction = 0x29;
	display.MouseCursorLastIndex = 7;
	record.Clear();
	Click(0x0C, Point2D{18, 32});
	Check("planning: held", doer->Asked == 1 && record.Converts.empty() && record.Releases.empty()
		&& display.MouseCursorLastIndex == 0);
	PlanningNodeClass::PlanningModeActive = false;

	delete[] radar.unknown_1258->Buckets;
	delete radar.unknown_1258;
	radar.unknown_1258 = nullptr;
}

// Planning with nothing selected: the answer is -1 and mode 0's action
// goes through as without the planning mode.
void TestPlanningThrough()
{
	DisplayClass & display = DisplayClass::Instance;
	display.CurrentSWTypeIndex = 0;
	PlanningNodeClass::PlanningModeActive = true;
	record.Clear();
	Click(0x0C, Point2D{18, 32});
	Check("planning: -1 lets it through", record.Converts.size() == 1 && record.Converts[0].Cursor == 0x35
		&& record.Releases.size() == 1);
	PlanningNodeClass::PlanningModeActive = false;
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
	// The clicks were worked out with the sidebar on the left; the
	// GameOptionsClass constructor (0x5FA350) puts it on the right.
	GameOptionsClass::Instance.SidebarMode = false;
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
	trackedObject = &tracked;

	// What ConvertAction and LeftMouseButtonUp need: the player's house,
	// the mouse palette (16-bit), the superweapon types of the released
	// actions.
	HouseClass * const player = new HouseClass; // kept: the executable's houses live on
	player->ArrayIndex = 0;
	HouseClass::CurrentPlayer = player;
	FakeSurface surface;
	BytePalette bytes{};
	ConvertClass * const palette = new ConvertClass(bytes, bytes, &surface, 1, true);
	ConvertClass * const savedPalette = WWMouseClass::MousePalette;
	WWMouseClass::MousePalette = palette;
	SuperWeaponTypeClass supers[4]{};
	SuperWeaponTypeClass * superItems[4] = {};
	for (int i = 0; i < 4; ++i) {
		supers[i].Action = ReleasedActions[i];
		supers[i].ArrayIndex = i;
		superItems[i] = &supers[i];
	}
	SuperWeaponTypeClass ** const savedSuperItems = SuperWeaponTypeClass::ArrayItems;
	int const savedSuperCount = SuperWeaponTypeClass::ArrayCount;
	SuperWeaponTypeClass::ArrayItems = superItems;
	SuperWeaponTypeClass::ArrayCount = 4;
	DisplayClass::MouseShape = nullptr;

	TestRefused(radar);
	TestModeAction();
	TestSelected(radar, tracked);
	TestPlanningThrough();
	TestJump();
	TestNothing();

	Check("releases happened", releasesSeen > 0);

	radar.unknown_14B0 = 0;
	radar.unknown_14AC = 0;
	SuperWeaponTypeClass::ArrayItems = savedSuperItems;
	SuperWeaponTypeClass::ArrayCount = savedSuperCount;
	WWMouseClass::MousePalette = savedPalette;
	delete palette;
	HouseClass::CurrentPlayer = nullptr;
	WWMouseClass::Instance = savedMouse;
	InputManagerClass::Instance = savedInput;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
