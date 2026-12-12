// DisplayClass's battlefield mouse actions (wave 15b, lower range) on the
// wave 10a world: the mouse palette's planning colours (0x4AEA20), the
// cursor an action shows (0x4AAE90), a click's release (0x4AB9B0) with the
// selection's orders (0x4AE750) and the band's selection (0x4AC2B0), and
// the beacon a click selects (0x430F70).
//
// Expected values by hand from the pseudocode and the disassembly; the
// cursor of every answer of 0x70F0B0 from a small Python model that
// follows the executable's two jump tables to the cursor each block pushes
// (/tmp/w15l/w15l_cursor_model.py, its output pasted below). The colours
// are packed 5-6-5 by hand.
//
// The callees that were pending here are converted (wave 16a) and their
// effects checked: 0x70F0B0 passes the action through (no attack-move
// keys), so each action is its own answer; 0x731CF0 clears
// Game::SelectionCommandFlag, which every release sets first; 0x6D9FF0
// selects from TacticalSelectables inside the band; 0x639040 / 0x639130
// refuse in planning mode (a selection without a techno, or more than 128
// planned technos; Planning::WarningShown is kept set so nothing is told);
// 0x7327D0 / 0x732600 select and deselect the scene's techno by its type;
// 0x430BA0 allocates the beacon (a campaign: nobody is told).
//
// DisplayClass::CursorShown is set and MouseShape null, so SetCursor only
// stores MouseCursorLastIndex (and answers false) unless a case says
// otherwise. Test objects never have a techno kind unless they are
// technos: ConvertAction marks the techno under the mouse through its
// kind (AbstractClass::AsTechno).
// VERIFIES 0x4AEA20
// VERIFIES 0x4AAE90
// VERIFIES 0x4AB9B0
// VERIFIES 0x4AE750
// VERIFIES 0x4AC2B0
// VERIFIES 0x430F70
#include "w10a_world.h"

#include "beacon/beaconclass.h"
#include "beacon/beaconmanagerclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "game/initialvalues.h"
#include "game/typeselecting.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "map/waypointpathclass.h"
#include "planning/planningtokenclass.h"
#include "session/sessionclass.h"
#include "super/superweapontypeclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <cstring>

using namespace W10a;

namespace {

// A 16-bit surface for the mouse palette (ConvertClass reads its pixel
// size only).
class FakeSurface : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
};

// An object that records what the click code asks of it and orders it to
// do; its answers are set.
template<class Base>
struct Recorder : Base
{
	using Base::Base;

	int VisualCharacter(short, HouseClass *) const override { return Visual; }
	bool CanBeSelected() const override { return Selectable; }
	bool CanBeSelectedNow() const override { return SelectableNow; }
	// Selected the plain way: flagged and put on the list.
	bool Select() override
	{
		++Selects;
		if (!SelectResult) {
			return false;
		}
		this->IsSelected = true;
		ObjectClass::CurrentObjects.AddItem(static_cast<ObjectClass *>(this));
		return true;
	}
	// ObjectClass's body (off the list, the flag cleared), counted.
	void Deselect() override
	{
		++Deselects;
		this->ObjectClass::Deselect();
	}
	int MouseOverCell(CellStruct const * cell, bool, bool) const override
	{
		++Asked;
		AskedCell = *cell;
		return CellAction;
	}
	int MouseOverObject(ObjectClass const * object, bool) const override
	{
		++Asked;
		AskedObject = object;
		return ObjectAction;
	}
	bool CellClickedAction(int action, CellStruct * cell, CellStruct * cell2, bool) override
	{
		++Orders;
		OrderedAction = action;
		OrderedCell = *cell;
		OrderedCell2 = *cell2;
		OrderedObject = nullptr;
		FeedbackDuringOrder = TechnoClass::MoveFeedback;
		return true;
	}
	bool ObjectClickedAction(int action, ObjectClass * target, bool) override
	{
		++Orders;
		OrderedAction = action;
		OrderedObject = target;
		FeedbackDuringOrder = TechnoClass::MoveFeedback;
		return true;
	}
	void AssignPlanningPath(int path, signed char index) override
	{
		++Assigns;
		AssignedPath = path;
		AssignedIndex = index;
	}

	void Forget()
	{
		this->IsSelected = false;
		Selects = Deselects = Asked = Orders = Assigns = 0;
		AskedCell = CellStruct{-9, -9};
		AskedObject = nullptr;
		OrderedAction = -1;
		OrderedCell = CellStruct{-9, -9};
		OrderedCell2 = CellStruct{-9, -9};
		OrderedObject = nullptr;
		FeedbackDuringOrder = false;
		AssignedPath = -9;
		AssignedIndex = -9;
	}

	int Visual = 0;
	bool Selectable = true;
	bool SelectableNow = true;
	bool SelectResult = true;
	int CellAction = 0;
	int ObjectAction = 0;
	int Selects = 0;
	int Deselects = 0;
	mutable int Asked = 0;
	mutable CellStruct AskedCell{-9, -9};
	mutable ObjectClass const * AskedObject = nullptr;
	int Orders = 0;
	int OrderedAction = -1;
	CellStruct OrderedCell{-9, -9};
	CellStruct OrderedCell2{-9, -9};
	ObjectClass * OrderedObject = nullptr;
	bool FeedbackDuringOrder = false;
	int Assigns = 0;
	int AssignedPath = -9;
	int AssignedIndex = -9;
};

using Clickee = Recorder<FakeObject>;

// A selected foot that answers whether it is close enough to attack.
struct Mover : Recorder<FakeFoot>
{
	bool IsCloseEnoughToAttack(AbstractClass * target) const override
	{
		AttackAsked = target;
		return CloseEnough;
	}
	bool CloseEnough = false;
	mutable AbstractClass * AttackAsked = nullptr;
};

int const Special = -1; // a block that branches or returns before SetCursor

// From the model: the cursor for each answer 0 to 0x49 on a clear cell
// (0x16 is 0x731CC0's constant at 0x1A, 0x47 0x731CB0's at 0x3E / 0x3F).
// 0x70F0B0 answers the action itself here, so the index is the action.
int const ClearCursor[0x4A] = {
	0x0, 0x12, 0x13, 0x19, 0x1B, Special, 0x15, 0x11, 0x11, 0x19, 0x22, 0x19, 0x1E, 0x1F, 0x20, 0x23,
	0x34, 0x3C, 0x0, 0x0, 0x35, 0x0, 0x0, 0x0, 0x0, 0x0, 0x16, 0x3C, Special, 0x21, 0x1C, 0x1A,
	0x23, 0x3C, 0x3C, 0x19, 0x0, 0x39, 0x32, 0x3A, 0x3A, 0x2F, 0x3C, 0x3C, 0x3C, 0x3C, 0x3C, 0x3C,
	0x0, 0x3C, 0x3C, 0x3C, 0x1B, 0x26, 0x13, 0x34, 0x34, 0x3B, 0x0, 0x0, 0x4E, 0x11, 0x47, 0x47,
	0x34, 0x2F, 0x53, 0x55, 0x51, 0x4F, 0x50, 0x52, 0x54, 0x0,
};
// And in the shroud. 0x32's block sets 0x3C and then 0x4E: the second.
int const ShroudedCursor[0x4A] = {
	0x0, 0x12, Special, 0x0, 0x0, 0x12, 0x0, 0x0, 0x0, 0x0, 0x23, 0x0, 0x20, 0x20, 0x20, 0x23,
	0x0, 0x3C, 0x0, 0x0, 0x35, 0x0, 0x0, 0x0, 0x0, 0x0, 0x16, 0x3C, 0x0, 0x0, 0x1C, 0x1A,
	0x23, 0x3C, 0x3C, 0x0, 0x1A, 0x39, 0x32, 0x3A, 0x3A, 0x2F, 0x3C, 0x3C, 0x3C, 0x3C, 0x3C, 0x3C,
	0x0, 0x3C, 0x4E, 0x3C, 0x0, 0x0, 0x0, 0x0, 0x0, 0x3B, 0x0, 0x0, 0x4E, 0x11, 0x47, 0x47,
	0x0, 0x2F, 0x53, 0x55, 0x51, 0x4F, 0x50, 0x0, 0x54, 0x0,
};

bool Same(CellStruct a, int x, int y)
{
	return a.X == x && a.Y == y;
}

void Set565()
{
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
}

unsigned short * Colors()
{
	return static_cast<unsigned short *>(WWMouseClass::MousePalette->PaletteData);
}

// 5-6-5 by hand.
unsigned short Pack(ColorStruct const & color)
{
	return static_cast<unsigned short>(((color.R & 0xF8) << 8) | ((color.G & 0xFC) << 3) | (color.B >> 3));
}

// Colours 0 to 9 set to marks.
void Smudge()
{
	unsigned short * const colors = Colors();
	colors[0] = 0xAAAA;
	for (int i = 1; i <= 8; ++i) {
		colors[i] = 0x1111;
	}
	colors[9] = 0x5555;
}

// Colours 1 to 8 are WAYPOINT.PAL's from `first` on; 0 and 9 untouched.
bool ColorsFrom(int first)
{
	unsigned short const * const colors = Colors();
	if (colors[0] != 0xAAAA || colors[9] != 0x5555) {
		return false;
	}
	for (int i = 0; i < 8; ++i) {
		if (colors[i + 1] != Pack(FileSystem::WAYPOINT_PAL[(first + i) & 0xFF])) {
			return false;
		}
	}
	return true;
}

void ClearEvents()
{
	EventClass::OutList.Count = 0;
	EventClass::OutList.Head = 0;
	EventClass::OutList.Tail = 0;
}

int EventCount()
{
	return EventClass::OutList.Count;
}

EventClass const & Event(int index)
{
	return EventClass::OutList[(EventClass::OutList.Head + index) & 127];
}

// A target event of the player (house 2) about the object with `id`.
bool IsTargetEvent(EventClass const & event, EventType type, int id)
{
	return event.Type == type && event.HouseIndex == 2 && event.Target.Whom.ID == id && event.Target.Whom.RTTI == 52;
}

struct Scene
{
	explicit Scene(World & world) : World_(world)
	{
		Set565();
		palette = new ConvertClass(bytes, bytes, &surface, 1, true);
		savedPalette = WWMouseClass::MousePalette;
		WWMouseClass::MousePalette = palette;
		for (int i = 0; i < 256; ++i) {
			FileSystem::WAYPOINT_PAL[i] = ColorStruct{static_cast<unsigned char>(i), static_cast<unsigned char>(i * 3),
				static_cast<unsigned char>(255 - i)};
		}
		player = new HouseClass; // kept: the executable's houses live on
		player->ArrayIndex = 2;
		player->IsHumanPlayer = true;
		player->IsInPlayerControl = true; // the type selections' campaign rule
		enemy = new HouseClass;
		enemy->ArrayIndex = 3;
		HouseClass::CurrentPlayer = player;
		SessionClass::Instance.GameMode = 0; // a campaign: control is IsHumanPlayer
		// Path 4's second waypoint is in the cell (5, 5).
		player->PlanningPaths[4] = new WaypointPathClass(4);
		player->PlanningPaths[4]->Waypoints.AddItem(WaypointClass{3 * 256 + 10, 9 * 256 + 10, 0});
		player->PlanningPaths[4]->Waypoints.AddItem(WaypointClass{5 * 256 + 128, 5 * 256 + 200, 0});

		std::strcpy(infantryType.ID, "TESTER");
		infantryType.ArrayIndex = 7;
		for (Clickee * object : {&target, &mine, &doer, &other, &placed, &unit, &plane}) {
			object->TypePtr = &infantryType;
			object->InLimbo = false;
		}
		target.Owner = enemy;
		target.UniqueID = 0x1111;
		mine.Owner = player;
		mine.IsAlive = true;
		doer.Owner = player;
		doer.CellAction = 3;
		doer.ObjectAction = 5;
		other.Owner = enemy;
		unit.UniqueID = 0x2222;
		plane.UniqueID = 0x3333;
		mover.Owner = player;
		mover.TypePtr = &infantryType;
		mover.InLimbo = false;
		mover.IsAlive = true;
		building.Type = &buildingType;
		building.UniqueID = 0x4321;

		supers[0].Action = 0x14;
		supers[0].ArrayIndex = 6;
		supers[1].Action = 0x14;
		supers[1].ArrayIndex = 9;
		superItems[0] = &supers[0];
		superItems[1] = &supers[1];
		savedSuperItems = SuperWeaponTypeClass::ArrayItems;
		savedSuperCount = SuperWeaponTypeClass::ArrayCount;
		SuperWeaponTypeClass::ArrayItems = superItems;
		SuperWeaponTypeClass::ArrayCount = 2;

		DisplayClass::CursorShown = true;
		DisplayClass::MouseShape = nullptr;
	}

	~Scene()
	{
		ObjectClass::CurrentObjects.Clear();
		SuperWeaponTypeClass::ArrayItems = savedSuperItems;
		SuperWeaponTypeClass::ArrayCount = savedSuperCount;
		WWMouseClass::MousePalette = savedPalette;
		delete palette;
		HouseClass::CurrentPlayer = nullptr;
		Retire(building);
	}

	// Everything as each case starts it.
	void Fresh()
	{
		ObjectClass::CurrentObjects.Clear();
		for (Clickee * object : {&target, &mine, &doer, &other, &placed, &unit, &plane}) {
			object->Forget();
		}
		mover.Forget();
		mover.AttackAsked = nullptr;
		ClearEvents();
		DisplayClass & display = DisplayClass::Instance;
		display.unknown_bool_11D0 = true;
		display.MouseCursorLastIndex = 0x77;
		display.DraggingRectangle = false;
		display.PlanningMode = false;
		display.unknown_11BC = nullptr;
		TechnoClass::MoveFeedback = true;
		TechnoClass::Timer_B0EA80.StartTime = -5;
		TechnoClass::Timer_B0EA80.TimeLeft = 0;
		Game::TypeSelecting = false;
		Game::TypeSelectWholeMap = false;
		Game::SelectionCommandFlag = false;
		PlanningNodeClass::PlanningModeActive = false;
		Planning::WarningShown = true;
		PlanningTokenClass::PlannedCount[2] = 0;
	}

	static void Select(ObjectClass & object)
	{
		object.IsSelected = true;
		ObjectClass::CurrentObjects.AddItem(&object);
	}

	World & World_;
	FakeSurface surface;
	BytePalette bytes{};
	ConvertClass * palette = nullptr;
	ConvertClass * savedPalette = nullptr;
	HouseClass * player = nullptr;
	HouseClass * enemy = nullptr;
	InfantryTypeClass infantryType;
	BuildingTypeClass buildingType;
	Clickee target{AbstractType::Terrain};
	Clickee mine{AbstractType::Terrain};
	Clickee doer{AbstractType::Terrain};
	Clickee other{AbstractType::Terrain};
	Clickee placed{AbstractType::Infantry}; // only ever the building being placed
	Clickee unit{AbstractType::Unit};       // only ever sold
	Clickee plane{AbstractType::Aircraft};  // only ever sold
	Mover mover;
	FakeBuilding building;
	SuperWeaponTypeClass supers[2]{};
	SuperWeaponTypeClass * superItems[2] = {};
	SuperWeaponTypeClass ** savedSuperItems = nullptr;
	int savedSuperCount = 0;
};

Scene * scene = nullptr;

CellStruct const plain{3, 3};  // no waypoint
CellStruct const marked{5, 5}; // path 4's second waypoint
CellStruct const here{6, 5};
CoordStruct const origin{0, 0, 0};

void TestColorMouse()
{
	Smudge();
	DisplayClass::ColorMouseForPath(4);
	Check("path colours: path 4 from 32", ColorsFrom(32));
	Smudge();
	DisplayClass::ColorMouseForPath(-1);
	Check("path colours: none from 0", ColorsFrom(0));
	Smudge();
	DisplayClass::ColorMouseForPath(13);
	Check("path colours: 13 is path 1, from 8", ColorsFrom(8));
	Smudge();
	DisplayClass::ColorMouseForPath(11);
	Check("path colours: path 11 from 88", ColorsFrom(88));
	// Below -1 (no path of the game): -2 % 12 * 8 is -16, which reads
	// before the table in the executable; it wraps into it here.
	Smudge();
	DisplayClass::ColorMouseForPath(-2);
	Check("path colours: -2 wraps to 240", ColorsFrom(240));
}

// The cursor ConvertAction shows for `action` at `cell`: on a clear cell
// the cursor of the action it was mapped to (ClearCursor; 0x2D, 0x31 and
// 0x32 all show 0x3C).
int Mapped(CellStruct cell, int action)
{
	DisplayClass::Instance.ConvertAction(cell, false, nullptr, action, false);
	return DisplayClass::Instance.MouseCursorLastIndex;
}

void TestConvertColours()
{
	DisplayClass & display = DisplayClass::Instance;
	HouseClass & player = *scene->player;
	scene->Fresh();

	// The first time colour 1 is saved, unpacked through the shifts
	// without masks: 0x1234 gives R (0x02 << 3) 0x10, G (0x91 << 2) 0x44
	// (the byte keeps the red bits above green), B (0x34 << 3) 0xA0.
	Smudge();
	Colors()[1] = 0x1234;
	display.SavedMouseColor = ColorStruct{0, 0, 0};
	player.SelectedPathIndex = 5;
	bool const shown = display.ConvertAction(plain, false, nullptr, 1, false);
	Check("convert: cursor 0x12, nothing shown anew", !shown && display.MouseCursorLastIndex == 0x12);
	Check("convert: the band flag cleared", !display.unknown_bool_11D0);
	Check("convert: colour 1 saved", display.SavedMouseColor.R == 0x10 && display.SavedMouseColor.G == 0x44
		&& display.SavedMouseColor.B == 0xA0);
	Check("convert: plain colours", ColorsFrom(0));
	Check("convert: no path selected", player.SelectedPathIndex == -1);
	// Saved once.
	Colors()[1] = 0xFFFF;
	display.ConvertAction(plain, false, nullptr, 1, false);
	Check("convert: colour 1 saved once", display.SavedMouseColor.R == 0x10 && display.SavedMouseColor.G == 0x44
		&& display.SavedMouseColor.B == 0xA0);

	// A cursor not shown yet is shown: true, with the radar's flag (cursor
	// 0x12 has a radar frame).
	DisplayClass::CursorShown = false;
	display.MouseCursorIndex = 0;
	display.MouseCursorIsMini = false;
	Check("convert: shown anew", display.ConvertAction(plain, false, nullptr, 1, true) && display.MouseCursorIndex == 0x12
		&& display.MouseCursorIsMini && DisplayClass::CursorShown);
	DisplayClass::CursorShown = true;

	// Over a planning waypoint: moves 0x2D, attacks 0x31, guards and the
	// like 0x32; the waypoint's path selected and coloured.
	player.SelectedPathIndex = 0;
	Smudge();
	Check("waypoint: 1 is 0x2D", Mapped(marked, 1) == ClearCursor[0x2D]);
	Check("waypoint: its path selected and coloured", player.SelectedPathIndex == 4 && ColorsFrom(32));
	Check("waypoint: cursor 0x3C", display.MouseCursorLastIndex == 0x3C);
	Check("waypoint: 2 is 0x2D", Mapped(marked, 2) == ClearCursor[0x2D]);
	Check("waypoint: 5 and 6 are 0x31", Mapped(marked, 5) == ClearCursor[0x31] && Mapped(marked, 6) == ClearCursor[0x31]);
	Check("waypoint: 3, 9, 0xB are 0x32", Mapped(marked, 3) == ClearCursor[0x32] && Mapped(marked, 9) == ClearCursor[0x32]
		&& Mapped(marked, 0xB) == ClearCursor[0x32]);
	Smudge();
	Check("waypoint: 4 stays", Mapped(marked, 4) == ClearCursor[4] && ColorsFrom(0) && player.SelectedPathIndex == -1);
	Check("plain: 1 stays", Mapped(plain, 1) == ClearCursor[1]);

	// The selected path's colours for 0x2A, 0x2B and 0x2F.
	player.SelectedPathIndex = 2;
	Smudge();
	Check("selected path: 0x2A", Mapped(plain, 0x2A) == ClearCursor[0x2A] && ColorsFrom(16) && player.SelectedPathIndex == 2);
	Smudge();
	Check("selected path: 0x2B", Mapped(plain, 0x2B) == ClearCursor[0x2B] && ColorsFrom(16));
	Smudge();
	Check("selected path: 0x2F", Mapped(plain, 0x2F) == ClearCursor[0x2F] && ColorsFrom(16));
	// 0x2C off a waypoint: no path, -1.
	Smudge();
	Check("no waypoint: 0x2C", Mapped(plain, 0x2C) == ClearCursor[0x2C] && ColorsFrom(0) && player.SelectedPathIndex == -1);

	// In planning mode the selected path stays.
	display.PlanningMode = true;
	player.SelectedPathIndex = 7;
	Smudge();
	Check("planning: the waypoint's colours", Mapped(marked, 1) == ClearCursor[0x2D] && ColorsFrom(32)
		&& player.SelectedPathIndex == 7);
	Smudge();
	Check("planning: plain", Mapped(plain, 1) == ClearCursor[1] && ColorsFrom(0) && player.SelectedPathIndex == 7);

	// The waypoint being moved follows the mouse onto a usable cell with
	// no waypoint, at the ground's height (a bridge head's one bridge
	// higher; MapClass::GetZPos is verified on its own).
	World & world = scene->World_;
	WaypointClass moved{0, 0, 99};
	display.unknown_11BC = &moved;
	world.At(7, 6).Level = 2;
	Mapped(CellStruct{7, 6}, 1);
	Check("planning: the waypoint follows", moved.X == 7 * 256 + 128 && moved.Y == 6 * 256 + 128
		&& moved.Unknown_08 == MapClass::Instance.GetZPos(CoordStruct{7 * 256 + 128, 6 * 256 + 128, 0}));
	world.At(7, 6).Level = 0;
	world.At(8, 6).Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
	Mapped(CellStruct{8, 6}, 1);
	Check("planning: onto a bridge head", moved.X == 8 * 256 + 128 && moved.Y == 6 * 256 + 128
		&& moved.Unknown_08 == InitialValues::g_8a0730 + MapClass::Instance.GetZPos(CoordStruct{8 * 256 + 128, 6 * 256 + 128, 0}));
	world.At(8, 6).Flags &= ~static_cast<unsigned>(CellFlag::BridgeHead);
	Mapped(marked, 1);
	Check("planning: not onto a waypoint", moved.X == 8 * 256 + 128);
	display.PlanningMode = false;
	Mapped(CellStruct{7, 6}, 1);
	Check("planning off: not moved", moved.X == 8 * 256 + 128);
	display.unknown_11BC = nullptr;
}

void TestConvertCursors()
{
	DisplayClass & display = DisplayClass::Instance;
	scene->Fresh();
	for (int answer = 0; answer < 0x4A; ++answer) {
		for (int shrouded = 0; shrouded < 2; ++shrouded) {
			int const expected = shrouded != 0 ? ShroudedCursor[answer] : ClearCursor[answer];
			if (expected == Special) {
				continue;
			}
			display.MouseCursorLastIndex = 0x77;
			display.ConvertAction(plain, shrouded != 0, nullptr, answer, false);
			if (display.MouseCursorLastIndex != expected) {
				std::printf("FAIL cursor of answer 0x%X%s: got 0x%X, expected 0x%X\n", answer,
					shrouded != 0 ? " (shrouded)" : "", display.MouseCursorLastIndex, expected);
				++failures;
			}
		}
	}

	// The attack-move keys (here SelectionCommandFlag): a move shows
	// AttackMoveNav's cursor, an attack AttackMoveTar's (both 0x47), other
	// actions stay.
	Game::SelectionCommandFlag = true;
	display.ConvertAction(plain, false, nullptr, 1, false);
	Check("attack-move: 1 is 0x3E", display.MouseCursorLastIndex == 0x47);
	display.ConvertAction(plain, false, nullptr, 2, false);
	Check("attack-move: 2 stays", display.MouseCursorLastIndex == 0x13);
	Game::SelectionCommandFlag = false;
	display.ConvertAction(plain, false, nullptr, 1, false);
	Check("attack-move off: 1 stays", display.MouseCursorLastIndex == 0x12);

	// Library Alpha 2 (RockPatch 1.05): a custom action shows its own
	// cursor (86 on), shrouded or not; without the series the default.
	{
		CCINIClass pointers;
		pointers.WriteString("MousePointers", "NewPara", "259,10,4,516,-1");
		Library::Select(Library::Id::Alpha2);
		Library::Alpha2::Read_General(&pointers);
		display.ConvertAction(plain, false, nullptr, 73, false);
		Check("alpha2: the custom cursor", display.MouseCursorLastIndex == 86);
		display.ConvertAction(plain, true, nullptr, 73, false);
		Check("alpha2: the custom cursor, shrouded", display.MouseCursorLastIndex == 86);
		display.ConvertAction(plain, false, nullptr, 74, false);
		Check("alpha2: no such action: the default", display.MouseCursorLastIndex == 0);
		Library::Clear();
		display.ConvertAction(plain, false, nullptr, 73, false);
		Check("no library: the default", display.MouseCursorLastIndex == 0);
		display.ConvertAction(plain, false, nullptr, 1, false);
	}

	// Clear 0x1C sets no cursor and answers true.
	display.MouseCursorLastIndex = 0x77;
	Check("clear 0x1C: true, no cursor", display.ConvertAction(plain, false, nullptr, 0x1C, false)
		&& display.MouseCursorLastIndex == 0x77);

	// Shrouded 2: 0x12 when the first selected object is a techno whose
	// type may move into the shroud, else 0x13.
	display.ConvertAction(plain, true, nullptr, 2, false);
	Check("shrouded 2: nothing selected", display.MouseCursorLastIndex == 0x13);
	Scene::Select(scene->mover);
	scene->infantryType.MoveToShroud = true;
	display.ConvertAction(plain, true, nullptr, 2, false);
	Check("shrouded 2: MoveToShroud", display.MouseCursorLastIndex == 0x12);
	scene->infantryType.MoveToShroud = false;
	display.ConvertAction(plain, true, nullptr, 2, false);
	Check("shrouded 2: not MoveToShroud", display.MouseCursorLastIndex == 0x13);
	scene->Fresh();
	Scene::Select(scene->doer);
	scene->infantryType.MoveToShroud = true;
	display.ConvertAction(plain, true, nullptr, 2, false);
	Check("shrouded 2: not a techno", display.MouseCursorLastIndex == 0x13);
	scene->infantryType.MoveToShroud = false;

	// Clear 5: 0x14 when the one selected object, a techno, is close
	// enough to what the mouse is over (the object, else the cell).
	scene->Fresh();
	Scene::Select(scene->mover);
	scene->mover.CloseEnough = true;
	display.ConvertAction(plain, false, &scene->target, 5, false);
	Check("clear 5: close enough to the object", display.MouseCursorLastIndex == 0x14
		&& scene->mover.AttackAsked == &scene->target);
	display.ConvertAction(plain, false, nullptr, 5, false);
	Check("clear 5: close enough to the cell", display.MouseCursorLastIndex == 0x14
		&& scene->mover.AttackAsked == &scene->World_.At(3, 3));
	scene->mover.AttackAsked = nullptr;
	display.ConvertAction(CellStruct{0, 0}, false, nullptr, 5, false);
	Check("clear 5: over nothing", display.MouseCursorLastIndex == 0x15 && scene->mover.AttackAsked == nullptr);
	scene->mover.CloseEnough = false;
	display.ConvertAction(plain, false, &scene->target, 5, false);
	Check("clear 5: too far", display.MouseCursorLastIndex == 0x15);
	scene->mover.CloseEnough = true;
	Scene::Select(scene->doer);
	scene->mover.AttackAsked = nullptr;
	display.ConvertAction(plain, false, &scene->target, 5, false);
	Check("clear 5: two selected", display.MouseCursorLastIndex == 0x15 && scene->mover.AttackAsked == nullptr);
	scene->Fresh();
	Scene::Select(scene->doer);
	display.ConvertAction(plain, false, &scene->target, 5, false);
	Check("clear 5: not a techno", display.MouseCursorLastIndex == 0x15);
	scene->mover.CloseEnough = false;

	// The techno under the mouse is marked, not in Armageddon mode and not
	// a building invisible in the game.
	scene->Fresh();
	scene->mover.IsMouseHovering = false;
	display.ConvertAction(plain, false, &scene->mover, 6, false);
	Check("hover: a techno", scene->mover.IsMouseHovering);
	scene->mover.IsMouseHovering = false;
	Unsorted::ArmageddonMode = true;
	display.ConvertAction(plain, false, &scene->mover, 6, false);
	Unsorted::ArmageddonMode = false;
	Check("hover: not in Armageddon mode", !scene->mover.IsMouseHovering);
	scene->building.IsMouseHovering = false;
	scene->buildingType.InvisibleInGame = true;
	display.ConvertAction(plain, false, &scene->building, 6, false);
	Check("hover: not an invisible building", !scene->building.IsMouseHovering);
	scene->buildingType.InvisibleInGame = false;
	display.ConvertAction(plain, false, &scene->building, 6, false);
	Check("hover: a building", scene->building.IsMouseHovering);
	scene->building.IsMouseHovering = false;
}

void TestBeacon()
{
	BeaconManagerClass & beacons = BeaconManagerClass::Instance;
	scene->Fresh();
	BeaconClass nearby;
	BeaconClass faraway;
	nearby.Coord = CoordStruct{1000, 2000, 300};
	faraway.Coord = CoordStruct{5000, 2000, 300};
	faraway.Bitfield = 2;
	beacons.Beacons[1][2] = &nearby;
	beacons.Beacons[0][0] = &faraway;
	Check("beacon: none allocated", !beacons.SelectBeaconAt(1000, 2000, 300) && (nearby.Bitfield & 2) == 0);
	beacons.AllocatedCount = 2;
	// 127 leptons off is nearby, 128 not; (91, 90) is 127.98, (91, 91) 128.7.
	Check("beacon: 128 off", !beacons.SelectBeaconAt(1128, 2000, 300) && (nearby.Bitfield & 2) == 0);
	Check("beacon: (91, 91) off", !beacons.SelectBeaconAt(1091, 2091, 300) && (nearby.Bitfield & 2) == 0);
	Check("beacon: z 128 off", !beacons.SelectBeaconAt(1000, 2000, 428));
	Scene::Select(scene->doer);
	Check("beacon: (91, 90) off", beacons.SelectBeaconAt(1091, 2090, 300));
	Check("beacon: selected alone", (nearby.Bitfield & 2) != 0 && (faraway.Bitfield & 2) == 0
		&& !scene->doer.IsSelected && scene->doer.Deselects == 1 && ObjectClass::CurrentObjects.Count == 0);
	nearby.Bitfield = 0;
	Check("beacon: 127 off in y", beacons.SelectBeaconAt(1000, 2127, 300) && (nearby.Bitfield & 2) != 0);
	nearby.Bitfield = 0;
	Check("beacon: 127 off in z", beacons.SelectBeaconAt(1000, 2000, 173) && (nearby.Bitfield & 2) != 0);
	// The first in house order: house 0's other beacon moved next to it.
	nearby.Bitfield = 0;
	faraway.Coord = CoordStruct{1010, 2000, 300};
	Check("beacon: house order", beacons.SelectBeaconAt(1005, 2000, 300) && (faraway.Bitfield & 2) != 0
		&& (nearby.Bitfield & 2) == 0);

	// A click with action 0x3D at the cell's centre, at its height.
	scene->Fresh();
	faraway.Coord = CoordStruct{5000, 2000, 300};
	faraway.Bitfield = 0;
	nearby.Bitfield = 0;
	World & world = scene->World_;
	int const level = InitialValues::g_8a0740;
	Check("beacon: a level is 64 leptons or more", level >= 64);
	nearby.Coord = CoordStruct{6 * 256 + 128 + 100, 5 * 256 + 128, level};
	world.At(6, 5).Level = 1;
	Scene::Select(scene->doer);
	Game::SelectionCommandFlag = true;
	DisplayClass::Instance.LeftMouseButtonUp(origin, here, nullptr, 0x3D, false);
	Check("click 0x3D: the beacon selected", (nearby.Bitfield & 2) != 0 && !scene->doer.IsSelected);
	Check("click 0x3D: nothing else", !Game::SelectionCommandFlag && scene->doer.Orders == 0
		&& EventCount() == 0 && !DisplayClass::Instance.unknown_bool_11D0 && TechnoClass::Timer_B0EA80.TimeLeft == 0);
	scene->Fresh();
	nearby.Bitfield = 0;
	world.At(6, 5).Level = 3;
	Scene::Select(scene->doer);
	Game::SelectionCommandFlag = true;
	DisplayClass::Instance.LeftMouseButtonUp(origin, here, nullptr, 0x3D, false);
	Check("click 0x3D: two levels off", (nearby.Bitfield & 2) == 0 && scene->doer.IsSelected && !Game::SelectionCommandFlag);
	world.At(6, 5).Level = 0;

	beacons.AllocatedCount = 0;
	beacons.Beacons[1][2] = nullptr;
	beacons.Beacons[0][0] = nullptr;
	ObjectClass::CurrentObjects.Clear();
}

void TestBandObject()
{
	scene->Fresh();
	Clickee & mine = scene->mine;
	DisplayClass::SelectBandObject(&mine);
	Check("band object: selected", mine.Selects == 1 && mine.IsSelected && !TechnoClass::MoveFeedback);
	scene->Fresh();
	mine.SelectResult = false;
	DisplayClass::SelectBandObject(&mine);
	Check("band object: refused, the voice stays", mine.Selects == 1 && TechnoClass::MoveFeedback);
	mine.SelectResult = true;
	scene->Fresh();
	DisplayClass::SelectBandObject(&scene->target);
	Check("band object: another house's", scene->target.Selects == 0);
	mine.Owner = nullptr;
	DisplayClass::SelectBandObject(&mine);
	Check("band object: no house", mine.Selects == 0);
	mine.Owner = scene->player;
	mine.Selectable = false;
	DisplayClass::SelectBandObject(&mine);
	Check("band object: not selectable", mine.Selects == 0);
	mine.Selectable = true;
	mine.SelectableNow = false;
	DisplayClass::SelectBandObject(&mine);
	Check("band object: not selectable now", mine.Selects == 0);
	mine.SelectableNow = true;
	mine.InLimbo = true;
	DisplayClass::SelectBandObject(&mine);
	Check("band object: in limbo", mine.Selects == 0 && TechnoClass::MoveFeedback);
	mine.InLimbo = false;
}

void TestOrderSelection()
{
	DisplayClass & display = DisplayClass::Instance;
	Clickee & doer = scene->doer;
	Mover & mover = scene->mover;

	// Every selected object takes the path of the waypoint there (none:
	// -1, 0); a foot forgets its flag 0x430; each is asked about the cell
	// and ordered there; only the first hears the voice; the voice is back
	// on at the end.
	scene->Fresh();
	Scene::Select(doer);
	Scene::Select(mover);
	mover.unknown_bool_430 = true;
	mover.CellAction = 0x63;
	display.OrderSelection(nullptr, here, 1);
	Check("order 1: paths", doer.Assigns == 1 && doer.AssignedPath == -1 && doer.AssignedIndex == 0
		&& mover.Assigns == 1 && mover.AssignedPath == -1);
	Check("order 1: the foot's flag", !mover.unknown_bool_430);
	Check("order 1: asked", doer.Asked == 1 && Same(doer.AskedCell, 6, 5) && mover.Asked == 1);
	Check("order 1: ordered there twice over", doer.Orders == 1 && doer.OrderedAction == 3 && Same(doer.OrderedCell, 6, 5)
		&& Same(doer.OrderedCell2, 6, 5) && mover.Orders == 1 && mover.OrderedAction == 0x63);
	Check("order 1: one voice", doer.FeedbackDuringOrder && !mover.FeedbackDuringOrder && TechnoClass::MoveFeedback);
	mover.CellAction = 0;

	scene->Fresh();
	Scene::Select(doer);
	display.OrderSelection(nullptr, here, 0x33);
	Check("order 0x33: there twice over", doer.Orders == 1 && Same(doer.OrderedCell2, 6, 5));
	scene->Fresh();
	Scene::Select(doer);
	display.OrderSelection(nullptr, here, 2);
	Check("order 2: there twice over", doer.Orders == 1 && Same(doer.OrderedCell2, 6, 5));
	scene->Fresh();
	Scene::Select(doer);
	display.OrderSelection(nullptr, here, 3);
	Check("order 3: no second cell", doer.Orders == 1 && Same(doer.OrderedCell, 6, 5) && Same(doer.OrderedCell2, -1, -1));

	// Path 4's second waypoint.
	scene->Fresh();
	Scene::Select(doer);
	display.OrderSelection(nullptr, marked, 1);
	Check("order: the waypoint's path", doer.AssignedPath == 4 && doer.AssignedIndex == 1);

	// The cell held to the usable area: (0, 0) is above the top edge and
	// walks down the screen to (1, 1).
	scene->Fresh();
	Scene::Select(doer);
	display.OrderSelection(nullptr, CellStruct{0, 0}, 1);
	Check("order: the cell held", Same(doer.AskedCell, 1, 1) && Same(doer.OrderedCell, 1, 1));

	// An object: asked about it and ordered at it.
	scene->Fresh();
	Scene::Select(doer);
	Scene::Select(mover);
	mover.ObjectAction = 0x64;
	display.OrderSelection(&scene->target, here, 5);
	Check("order object", doer.AskedObject == &scene->target && doer.Orders == 1 && doer.OrderedAction == 5
		&& doer.OrderedObject == &scene->target && mover.OrderedAction == 0x64 && mover.OrderedObject == &scene->target);
	Check("order object: one voice", doer.FeedbackDuringOrder && !mover.FeedbackDuringOrder && TechnoClass::MoveFeedback);
	mover.ObjectAction = 0;

	// Nothing in Armageddon mode; the voice is left as it was.
	scene->Fresh();
	Scene::Select(doer);
	TechnoClass::MoveFeedback = false;
	Unsorted::ArmageddonMode = true;
	display.OrderSelection(nullptr, here, 1);
	Unsorted::ArmageddonMode = false;
	Check("order: Armageddon", doer.Assigns == 0 && doer.Orders == 0 && !TechnoClass::MoveFeedback);
}

// A release with SelectionCommandFlag set, which every way out of it
// clears (0x731CF0).
void Release(ObjectClass * object, int action)
{
	Game::SelectionCommandFlag = true;
	DisplayClass::Instance.LeftMouseButtonUp(origin, here, object, action, false);
}

// The click's common end: the flag cleared, the band flag cleared.
bool Ended()
{
	return !Game::SelectionCommandFlag && !DisplayClass::Instance.unknown_bool_11D0;
}

// Planning mode with both checks bound to refuse (the second for any
// selection: 129 planned technos), nothing told.
void PlanningRefuses()
{
	PlanningNodeClass::PlanningModeActive = true;
	PlanningTokenClass::PlannedCount[2] = 0x81;
}

bool TimerStarted()
{
	return TechnoClass::Timer_B0EA80.TimeLeft == 0x19 && TechnoClass::Timer_B0EA80.StartTime == Unsorted::CurrentFrame;
}

void TestReleaseOrders()
{
	DisplayClass & display = DisplayClass::Instance;
	Clickee & doer = scene->doer;
	Clickee & target = scene->target;

	// 0x14 with nothing selected: ordered (no one), the timer, the first
	// superweapon of the action placed at the cell.
	scene->Fresh();
	Release(nullptr, 0x14);
	Check("release 0x14: ended", Ended());
	Check("release 0x14: the timer", TimerStarted());
	Check("release 0x14: the superweapon placed", EventCount() == 1 && Event(0).Type == EventType::SpecialPlace
		&& Event(0).HouseIndex == 2 && Event(0).SpecialPlace.ID == 6 && Same(Event(0).SpecialPlace.Location, 6, 5));
	scene->Fresh();
	PlanningRefuses();
	Release(nullptr, 0x14);
	Check("release 0x14: no planning asked", Ended() && EventCount() == 1 && TimerStarted());

	// A move asks both planning checks and is refused when either says no:
	// the first refuses a selection without a techno, the second more than
	// 128 planned technos (the player's 128 and the selected techno with
	// no path).
	scene->Fresh();
	Scene::Select(doer);
	PlanningNodeClass::PlanningModeActive = true;
	Release(nullptr, 1);
	Check("move: the first refuses", Ended() && doer.Orders == 0 && doer.Assigns == 0
		&& TechnoClass::Timer_B0EA80.TimeLeft == 0 && EventCount() == 0);
	scene->Fresh();
	Scene::Select(scene->mover);
	PlanningNodeClass::PlanningModeActive = true;
	PlanningTokenClass::PlannedCount[2] = 0x80;
	Release(nullptr, 1);
	Check("move: the second refuses", Ended() && scene->mover.Asked == 0 && scene->mover.Orders == 0);
	scene->Fresh();
	Scene::Select(scene->mover);
	PlanningNodeClass::PlanningModeActive = true;
	PlanningTokenClass::PlannedCount[2] = 0x7F;
	Release(nullptr, 1);
	Check("move: 128 planned pass", Ended() && scene->mover.Asked == 1);
	scene->Fresh();
	Scene::Select(doer);
	Release(nullptr, 1);
	Check("move: ordered", Ended() && doer.Assigns == 1 && doer.Asked == 1 && Same(doer.AskedCell, 6, 5)
		&& doer.Orders == 1 && doer.OrderedAction == 3 && Same(doer.OrderedCell2, 6, 5));
	Check("move: the timer, no event", TimerStarted() && EventCount() == 0);

	// An attack on an object.
	scene->Fresh();
	Scene::Select(doer);
	Release(&target, 5);
	Check("attack: ordered at the object", Ended() && doer.AskedObject == &target
		&& doer.OrderedObject == &target && doer.OrderedAction == 5);
	// One the player cannot see (VisualCharacter 5) counts as none in a
	// running game.
	scene->Fresh();
	Scene::Select(doer);
	target.Visual = 5;
	Game::ScenarioStarted = true;
	Game::IsActive = true;
	Release(&target, 5);
	Check("attack: an unseen object is none", doer.Orders == 1 && doer.OrderedObject == nullptr
		&& Same(doer.OrderedCell, 6, 5) && Same(doer.OrderedCell2, -1, -1));
	Game::IsActive = false;
	scene->Fresh();
	Scene::Select(doer);
	target.Visual = 5;
	Release(&target, 5);
	Check("attack: seen outside a running game", doer.OrderedObject == &target);
	Game::ScenarioStarted = false;
	target.Visual = 0;
	(void)display;
}

void TestReleaseSelection()
{
	DisplayClass & display = DisplayClass::Instance;
	Clickee & doer = scene->doer;
	Clickee & target = scene->target;

	// Action 0 on a selectable object not selected: the rest deselected,
	// it selected, the plain cursor, the timer; nothing ordered.
	scene->Fresh();
	Scene::Select(doer);
	Release(&target, 0);
	Check("select: the rest deselected", doer.Deselects == 1 && !doer.IsSelected);
	Check("select: selected", target.Selects == 1 && target.IsSelected && ObjectClass::CurrentObjects.Count == 1
		&& ObjectClass::CurrentObjects.Items[0] == &target);
	Check("select: cursor, timer, end", display.MouseCursorLastIndex == 0 && TimerStarted() && Ended());
	Check("select: nothing ordered", doer.Orders == 0 && target.Orders == 0 && EventCount() == 0);
	// Already selected, not selectable, or none: only the end.
	scene->Fresh();
	Scene::Select(doer);
	Scene::Select(target);
	Release(&target, 0);
	Check("select: already selected", doer.Deselects == 0 && target.Selects == 0 && display.MouseCursorLastIndex == 0x77
		&& Ended() && TechnoClass::Timer_B0EA80.TimeLeft == 0);
	scene->Fresh();
	target.Selectable = false;
	Release(&target, 0);
	Check("select: not selectable", target.Selects == 0 && Ended());
	target.Selectable = true;
	scene->Fresh();
	Release(nullptr, 0);
	Check("select: nothing", Ended() && display.MouseCursorLastIndex == 0x77);

	// Action 7 selects whatever the object's state; none: only the end.
	scene->Fresh();
	Release(nullptr, 7);
	Check("7: nothing", Ended() && TechnoClass::Timer_B0EA80.TimeLeft == 0);
	scene->Fresh();
	Scene::Select(doer);
	Release(&target, 7);
	Check("7: selected", doer.Deselects == 1 && target.Selects == 1 && target.IsSelected && Ended() && doer.Orders == 0);
	// By type while selecting by type: the player's technos of the type
	// drawn this frame (the scene's techno, type TESTER).
	TacticalClass & tactical = *TacticalClass::Instance;
	TacticalClass::TacticalSelectables[0] = TacticalSelectableStruct{&scene->mover, 20, 20};
	tactical.SelectableCount = 1;
	scene->Fresh();
	Scene::Select(doer);
	Game::TypeSelecting = true;
	Release(&target, 7);
	Check("7: by type", doer.Deselects == 1 && target.Selects == 0 && scene->mover.Selects == 1
		&& scene->mover.IsSelected && TechnoClass::MoveFeedback);
	Game::TypeSelecting = false;

	// Action 8 with the player's selection: the object's selection toggled
	// (the rest kept), then the selection (with it) ordered at it.
	scene->Fresh();
	Scene::Select(doer);
	Release(&target, 8);
	Check("8: added", target.Selects == 1 && target.IsSelected && doer.Deselects == 0 && doer.IsSelected);
	Check("8: ordered", doer.OrderedObject == &target && doer.OrderedAction == 5 && target.OrderedObject == &target
		&& target.AskedObject == &target && TimerStarted() && Ended());
	scene->Fresh();
	Scene::Select(doer);
	Scene::Select(target);
	Release(&target, 8);
	Check("8: taken away", target.Deselects == 1 && !target.IsSelected && ObjectClass::CurrentObjects.Count == 1
		&& doer.OrderedObject == &target && target.Orders == 0 && Ended());
	scene->Fresh();
	Scene::Select(doer);
	Scene::Select(target);
	Game::TypeSelecting = true;
	Release(&target, 8);
	Check("8: taken away by type", target.Deselects == 0 && scene->mover.Deselects == 1 && doer.Orders == 1);
	scene->Fresh();
	Scene::Select(doer);
	Game::TypeSelecting = true;
	Release(&target, 8);
	Check("8: added by type", target.Selects == 0 && scene->mover.Selects == 1);
	Game::TypeSelecting = false;
	tactical.SelectableCount = 0;
	TacticalClass::TacticalSelectables[0] = TacticalSelectableStruct{};
	// Another house's selection, or none: action 7 (selected, not ordered).
	scene->Fresh();
	Scene::Select(scene->other);
	Release(&target, 8);
	Check("8: another house's selection", scene->other.Deselects == 1 && target.IsSelected && target.Orders == 0
		&& scene->other.Orders == 0 && Ended());
	scene->Fresh();
	Release(&target, 8);
	Check("8: no selection", target.IsSelected && target.Orders == 0 && Ended());
	scene->Fresh();
	Scene::Select(doer);
	Release(nullptr, 8);
	Check("8: no object", doer.IsSelected && doer.Orders == 0 && Ended() && TechnoClass::Timer_B0EA80.TimeLeft == 0);
}

void TestReleaseEvents()
{
	DisplayClass & display = DisplayClass::Instance;
	FakeBuilding & building = scene->building;

	// 0x21 turns a building's power off, or on.
	scene->Fresh();
	building.HasPower = true;
	Release(&building, 0x21);
	Check("power: off", EventCount() == 1 && IsTargetEvent(Event(0), EventType::PowerOff, 0x4321) && Ended()
		&& TimerStarted());
	scene->Fresh();
	building.HasPower = false;
	Release(&building, 0x21);
	Check("power: on", EventCount() == 1 && IsTargetEvent(Event(0), EventType::PowerOn, 0x4321));
	scene->Fresh();
	Release(&scene->target, 0x21);
	Check("power: not a building", EventCount() == 0 && Ended());

	// 0xA repairs a building.
	scene->Fresh();
	Release(&building, 0xA);
	Check("repair", EventCount() == 1 && IsTargetEvent(Event(0), EventType::Repair, 0x4321) && Ended());
	scene->Fresh();
	Release(&scene->target, 0xA);
	Check("repair: not a building", EventCount() == 0);

	// 0xD sells a unit or an aircraft.
	scene->Fresh();
	Release(&scene->unit, 0xD);
	Check("sell unit", EventCount() == 1 && IsTargetEvent(Event(0), EventType::Sell, 0x2222));
	scene->Fresh();
	Release(&scene->plane, 0xD);
	Check("sell aircraft", EventCount() == 1 && IsTargetEvent(Event(0), EventType::Sell, 0x3333));
	scene->Fresh();
	Release(&scene->target, 0xD);
	Check("sell 0xD: not a unit", EventCount() == 0);
	scene->Fresh();
	Release(nullptr, 0xD);
	Check("sell 0xD: nothing", EventCount() == 0 && Ended());

	// 0xC sells the object, else the cell.
	scene->Fresh();
	Release(&scene->target, 0xC);
	Check("sell 0xC: the object", EventCount() == 1 && IsTargetEvent(Event(0), EventType::Sell, 0x1111));
	scene->Fresh();
	Release(nullptr, 0xC);
	Check("sell 0xC: the cell", EventCount() == 1 && Event(0).Type == EventType::SellCell && Event(0).HouseIndex == 2
		&& Same(Event(0).SellCell.Location, 6, 5));

	// 0x3C places the player's beacon at the cell's centre and height
	// (not for an observer); the beacon mode ends with the plain cursor.
	World & world = scene->World_;
	world.At(6, 5).Level = 2;
	BeaconManagerClass & beacons = BeaconManagerClass::Instance;
	scene->Fresh();
	PlanningRefuses();
	display.PlaceBeaconMode = true;
	Release(nullptr, 0x3C);
	BeaconClass const * const placed = beacons.Beacons[2][0];
	Check("beacon placed", placed != nullptr && beacons.AllocatedCount == 1 && placed->HouseID == 2
		&& (placed->Bitfield & BeaconClass::HasHouse) != 0 && placed->Coord.X == 6 * 256 + 128
		&& placed->Coord.Y == 5 * 256 + 128 && placed->Coord.Z == 2 * InitialValues::g_8a0740);
	Check("beacon: the mode ended, no planning asked", !display.PlaceBeaconMode && display.MouseCursorLastIndex == 0
		&& Ended());
	beacons.Reset();
	scene->Fresh();
	SessionClass::Instance.MultiplayerObserver = 1;
	Release(nullptr, 0x3C);
	SessionClass::Instance.MultiplayerObserver = 0;
	Check("beacon: not for an observer", beacons.AllocatedCount == 0 && beacons.Beacons[2][0] == nullptr
		&& display.MouseCursorLastIndex == 0 && Ended());
	world.At(6, 5).Level = 0;
}

void TestReleaseBand()
{
	DisplayClass & display = DisplayClass::Instance;
	TacticalClass & tactical = *TacticalClass::Instance;
	Clickee & doer = scene->doer;
	Clickee & mine = scene->mine;

	// Something in the band, the shift key up: the selection replaced by
	// the band's (SelectBandObject on each: the other house's object is
	// not taken), the click ends there.
	tactical.Band = LTRBStruct{10, 10, 40, 40};
	tactical.TacticalPos = Point2D{0, 0};
	TacticalClass::TacticalSelectables[0] = TacticalSelectableStruct{&mine, 20, 20};
	TacticalClass::TacticalSelectables[1] = TacticalSelectableStruct{&scene->target, 30, 40};
	tactical.SelectableCount = 2;
	scene->Fresh();
	scene->target.IsAlive = true;
	Scene::Select(doer);
	display.DraggingRectangle = true;
	tactical.Redrawing = false;
	DisplayClass::BandJustEnded = false;
	Release(nullptr, 0x14);
	Check("band: redrawn", tactical.Redrawing);
	Check("band: the selection replaced", doer.Deselects == 1 && mine.IsSelected && !scene->target.IsSelected
		&& ObjectClass::CurrentObjects.Count == 1);
	Check("band: asked of the other house's object", scene->target.Selects == 0);
	Check("band: forgotten", tactical.Band.Left == 0 && tactical.Band.Top == 0 && tactical.Band.Right == 40
		&& tactical.Band.Bottom == 40);
	Check("band: ended", !display.DraggingRectangle && display.MouseCursorLastIndex == 0 && DisplayClass::BandJustEnded
		&& TimerStarted() && Ended());
	// SelectBandObject turns the voice off after the first; the band's
	// scan (0x6DA5C0) turns it on again at its end.
	Check("band: the voice on again, no action", TechnoClass::MoveFeedback && EventCount() == 0 && doer.Orders == 0);
	scene->target.IsAlive = false;

	// Nothing in the band: the selection kept, the action goes on.
	tactical.Band = LTRBStruct{10, 10, 40, 40};
	tactical.SelectableCount = 0;
	scene->Fresh();
	Scene::Select(doer);
	display.DraggingRectangle = true;
	Release(nullptr, 0x14);
	Check("band, empty: kept and ordered", doer.Deselects == 0 && doer.IsSelected && tactical.Band.Left == 0
		&& doer.Orders == 1 && Same(doer.OrderedCell2, -1, -1));
	Check("band, empty: the action's event, one end", EventCount() == 1 && Event(0).Type == EventType::SpecialPlace
		&& !Game::SelectionCommandFlag);

	// The shift key down: the band adds, the click ends there.
	tactical.Band = LTRBStruct{10, 10, 40, 40};
	tactical.SelectableCount = 1;
	scene->Fresh();
	Scene::Select(doer);
	display.DraggingRectangle = true;
	KeyStateMode = 1;
	RecordedKeyStates[0x10] = -0x8000;
	Release(nullptr, 0x14);
	KeyStateMode = 0;
	RecordedKeyStates[0x10] = 0;
	Check("band, shift: added", doer.Deselects == 0 && doer.IsSelected && mine.IsSelected
		&& ObjectClass::CurrentObjects.Count == 2);
	Check("band, shift: no action", EventCount() == 0 && doer.Orders == 0 && Ended());

	tactical.SelectableCount = 0;
	TacticalClass::TacticalSelectables[0] = TacticalSelectableStruct{};
	TacticalClass::TacticalSelectables[1] = TacticalSelectableStruct{};
	tactical.Band = LTRBStruct{0, 0, 0, 0};
	DisplayClass::BandJustEnded = false;
}

void TestReleasePlacement()
{
	DisplayClass & display = DisplayClass::Instance;
	World & world = scene->World_;
	static CellStruct foundation[3] = {{0, 0}, {1, 0}, {0x7FFF, 0x7FFF}};

	auto const start = [&]() {
		scene->Fresh();
		display.CurrentBuilding = &scene->placed;
		display.CurrentBuildingType = &scene->infantryType;
		display.CurrentBuildingOwnerArrayIndex = 3;
		display.CurrentFoundation_CenterCell = here;
		display.CurrentFoundation_TopLeftOffset = CellStruct{1, 2};
		display.CurrentFoundation_Data = foundation;
		display.CurrentFoundationCopy_Data = nullptr;
		display.CurrentFoundationCopy_TopLeftOffset = CellStruct{9, 9};
		display.PlacementNearBase = true;
		display.PlacementUnshrouded = true;
		TechnoClass::SidebarTabObjects[0] = &scene->mover;
		TechnoClass::SidebarTabObjects[1] = &scene->mover;
		world.At(6, 5).AltFlags = 0;
	};

	// Placed: the Place event at the cell plus the offset (the type's
	// heap index, naval), the sidebar's tabs cleared (not a building), the
	// copies made and the placement over.
	start();
	scene->infantryType.Naval = true;
	Release(nullptr, 0x14);
	Check("place: the event", EventCount() == 1 && Event(0).Type == EventType::Place && Event(0).HouseIndex == 2
		&& Event(0).Place.RTTIType == static_cast<int>(AbstractType::Infantry) && Event(0).Place.HeapID == 7
		&& Event(0).Place.IsNaval == 1 && Same(Event(0).Place.Location, 7, 7));
	Check("place: the tabs cleared", TechnoClass::SidebarTabObjects[0] == nullptr && TechnoClass::SidebarTabObjects[1] == nullptr);
	Check("place: the copies", display.CurrentBuildingTypeCopy == &scene->infantryType
		&& display.CurrentBuildingCopy == &scene->placed && Same(display.CurrentFoundationCopy_CenterCell, 6, 5)
		&& display.CurrentBuildingOwnerArrayIndexCopy == 3);
	Check("place: the copy's foundation, the type's", display.CurrentFoundationCopy_Data == DisplayClass::FoundationCopyBuffer
		&& Same(DisplayClass::FoundationCopyBuffer[0], 0, 0) && Same(DisplayClass::FoundationCopyBuffer[1], 0x7FFF, 0x7FFF)
		&& Same(display.CurrentFoundationCopy_TopLeftOffset, 0, 0)
		&& (world.At(6, 5).AltFlags & static_cast<unsigned>(AltCellFlag::Unknown_4)) != 0);
	Check("place: over", display.CurrentBuilding == nullptr && display.CurrentBuildingType == nullptr
		&& display.CurrentBuildingOwnerArrayIndex == -1 && display.CurrentFoundation_Data == nullptr
		&& Same(display.CurrentFoundation_TopLeftOffset, 0, 0));
	Check("place: ended there", !Game::SelectionCommandFlag && display.unknown_bool_11D0 && TechnoClass::Timer_B0EA80.TimeLeft == 0);
	scene->infantryType.Naval = false;
	start();
	Release(nullptr, 0x14);
	Check("place: not naval", EventCount() == 1 && Event(0).Place.IsNaval == 0);

	// Refused away from the base or in the shroud: nothing changes.
	start();
	display.PlacementUnshrouded = false;
	Release(nullptr, 0x14);
	Check("place: in the shroud", EventCount() == 0 && display.CurrentBuilding == &scene->placed
		&& TechnoClass::SidebarTabObjects[0] == &scene->mover && !Game::SelectionCommandFlag);
	start();
	display.PlacementNearBase = false;
	Release(nullptr, 0x14);
	Check("place: away from the base", EventCount() == 0 && display.CurrentBuilding == &scene->placed);

	// In Armageddon mode the event and the tabs, no more.
	start();
	display.CurrentBuildingTypeCopy = nullptr;
	Unsorted::ArmageddonMode = true;
	Release(nullptr, 0x14);
	Unsorted::ArmageddonMode = false;
	Check("place: Armageddon", EventCount() == 1 && TechnoClass::SidebarTabObjects[0] == nullptr
		&& display.CurrentBuilding == &scene->placed && display.CurrentBuildingTypeCopy == nullptr
		&& !Game::SelectionCommandFlag);

	display.CurrentBuilding = nullptr;
	display.CurrentBuildingType = nullptr;
	display.CurrentFoundation_Data = nullptr;
	display.CurrentFoundationCopy_Data = nullptr;
	display.CurrentBuildingCopy = nullptr;
	display.CurrentBuildingTypeCopy = nullptr;
	world.At(6, 5).AltFlags = 0;
}

} // namespace

int main()
{
	static World world;
	static Scene theScene(world);
	scene = &theScene;

	TestColorMouse();
	TestConvertColours();
	TestConvertCursors();
	TestBeacon();
	TestBandObject();
	TestOrderSelection();
	TestReleaseOrders();
	TestReleaseSelection();
	TestReleaseEvents();
	TestReleaseBand();
	TestReleasePlacement();

	scene->Fresh();
	ObjectClass::CurrentObjects.Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
