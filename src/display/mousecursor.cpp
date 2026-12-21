#include "display/displayclass.h"

#include "beacon/beaconmanagerclass.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "library/alpha2cursor.h"
#include "library/beta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "runtime/systemtimer.h"
#include "ui/wwmouseclass.h"

// The cursor table at 0x82D028, copied from the executable's data: Frame,
// Count, Interval, MiniFrame, MiniCount, HotX, HotY.
DisplayClass::MouseCursor const DisplayClass::Cursors[86] = {
	{0, 1, 0, 1, 1, 0x0, 0x0}, // 0
	{2, 1, 0, -1, -1, 0x3039, 0x0}, // 1
	{3, 1, 0, -1, -1, 0xd431, 0x0}, // 2
	{4, 1, 0, -1, -1, 0xd431, 0x3039}, // 3
	{5, 1, 0, -1, -1, 0xd431, 0xd431}, // 4
	{6, 1, 0, -1, -1, 0x3039, 0xd431}, // 5
	{7, 1, 0, -1, -1, 0x0, 0xd431}, // 6
	{8, 1, 0, -1, -1, 0x0, 0x3039}, // 7
	{9, 1, 0, -1, -1, 0x0, 0x0}, // 8
	{10, 1, 0, -1, -1, 0x3039, 0x0}, // 9
	{11, 1, 0, -1, -1, 0xd431, 0x0}, // 10
	{12, 1, 0, -1, -1, 0xd431, 0x3039}, // 11
	{13, 1, 0, -1, -1, 0xd431, 0xd431}, // 12
	{14, 1, 0, -1, -1, 0x3039, 0xd431}, // 13
	{15, 1, 0, -1, -1, 0x0, 0xd431}, // 14
	{16, 1, 0, -1, -1, 0x0, 0x3039}, // 15
	{17, 1, 0, -1, -1, 0x0, 0x0}, // 16
	{18, 13, 4, -1, -1, 0x3039, 0x3039}, // 17
	{31, 10, 4, 42, 10, 0x3039, 0x3039}, // 18
	{41, 1, 0, 52, 1, 0x3039, 0x3039}, // 19
	{53, 5, 4, 63, 5, 0x3039, 0x3039}, // 20
	{58, 5, 4, 63, 5, 0x3039, 0x3039}, // 21
	{68, 5, 4, 73, 5, 0x3039, 0x3039}, // 22
	{78, 10, 4, -1, 10, 0x3039, 0x3039}, // 23
	{88, 1, 0, -1, 1, 0x3039, 0x3039}, // 24
	{89, 10, 4, 100, 10, 0x3039, 0x3039}, // 25
	{99, 1, 0, 63, 1, 0x3039, 0x3039}, // 26
	{110, 9, 4, -1, -1, 0x3039, 0x3039}, // 27
	{119, 1, 0, -1, -1, 0x3039, 0x3039}, // 28
	{120, 9, 4, -1, -1, 0x3039, 0x3039}, // 29
	{129, 10, 4, -1, -1, 0x3039, 0x3039}, // 30
	{139, 10, 4, -1, -1, 0x3039, 0x3039}, // 31
	{149, 1, 0, -1, -1, 0x3039, 0x3039}, // 32
	{150, 20, 4, -1, -1, 0x3039, 0x3039}, // 33
	{170, 20, 4, -1, -1, 0x3039, 0x3039}, // 34
	{190, 1, 0, -1, -1, 0x3039, 0x3039}, // 35
	{191, 7, 0, -1, -1, 0x3039, 0x3039}, // 36
	{199, 5, 0, -1, -1, 0x3039, 0x3039}, // 37
	{204, 5, 0, -1, -1, 0x3039, 0x3039}, // 38
	{209, 5, 0, -1, -1, 0x3039, 0x3039}, // 39
	{214, 5, 0, -1, -1, 0x3039, 0x3039}, // 40
	{219, 5, 0, -1, -1, 0x3039, 0x3039}, // 41
	{224, 5, 0, -1, -1, 0x3039, 0x3039}, // 42
	{229, 5, 0, -1, -1, 0x3039, 0x3039}, // 43
	{234, 5, 0, -1, -1, 0x3039, 0x3039}, // 44
	{239, 10, 0, -1, -1, 0x3039, 0x3039}, // 45
	{249, 10, 0, -1, -1, 0x3039, 0x3039}, // 46
	{259, 10, 0, 516, -1, 0x3039, 0x3039}, // 47
	{269, 10, 0, -1, -1, 0x3039, 0x3039}, // 48
	{356, 1, 0, -1, -1, 0x3039, 0x3039}, // 49
	{279, 20, 4, 514, 1, 0x3039, 0x3039}, // 50
	{299, 10, 0, -1, -1, 0x3039, 0x3039}, // 51
	{309, 10, 4, -1, -1, 0x3039, 0x3039}, // 52
	{319, 10, 4, 513, 1, 0x3039, 0x3039}, // 53
	{329, 10, 0, -1, -1, 0x3039, 0x3039}, // 54
	{339, 6, 0, -1, -1, 0x3039, 0x3039}, // 55
	{345, 1, 0, -1, -1, 0x3039, 0x3039}, // 56
	{346, 5, 0, -1, -1, 0x3039, 0x3039}, // 57
	{357, 12, 0, -1, -1, 0x3039, 0x3039}, // 58
	{369, 15, 0, -1, -1, 0x3039, 0x3039}, // 59
	{384, 1, 0, -1, -1, 0x3039, 0x3039}, // 60
	{385, 1, 0, -1, -1, 0x3039, 0x3039}, // 61
	{386, 1, 0, -1, -1, 0x3039, 0x3039}, // 62
	{387, 1, 0, -1, -1, 0x3039, 0x3039}, // 63
	{388, 1, 0, -1, -1, 0x3039, 0x3039}, // 64
	{389, 1, 0, -1, -1, 0x3039, 0x3039}, // 65
	{390, 1, 0, -1, -1, 0x3039, 0x3039}, // 66
	{391, 1, 0, -1, -1, 0x3039, 0x3039}, // 67
	{392, 1, 0, -1, -1, 0x3039, 0x3039}, // 68
	{393, 1, 0, -1, -1, 0x3039, 0x3039}, // 69
	{394, 10, 4, -1, -1, 0x3039, 0x3039}, // 70
	{404, 9, 4, 63, 5, 0x3039, 0x3039}, // 71
	{413, 9, 4, -1, -1, 0x3039, 0x3039}, // 72
	{422, 9, 4, -1, -1, 0x3039, 0x3039}, // 73
	{431, 1, 0, -1, -1, 0x3039, 0x3039}, // 74
	{432, 1, 0, -1, -1, 0x3039, 0x3039}, // 75
	{433, 1, 0, -1, -1, 0x3039, 0x3039}, // 76
	{434, 1, 0, -1, -1, 0x3039, 0x3039}, // 77
	{435, 15, 4, -1, -1, 0x3039, 0x3039}, // 78
	{450, 10, 4, -1, 1, 0x3039, 0x3039}, // 79
	{460, 10, 4, -1, -1, 0x3039, 0x3039}, // 80
	{470, 10, 4, -1, -1, 0x3039, 0x3039}, // 81
	{480, 8, 4, -1, -1, 0x3039, 0x3039}, // 82
	{488, 8, 4, 516, -1, 0x3039, 0x3039}, // 83
	{496, 8, 4, 515, 1, 0x3039, 0x3039}, // 84
	{504, 8, 4, 512, 1, 0x3039, 0x3039}, // 85
};

SHPStruct * DisplayClass::MouseShape = nullptr; // 0xABF294
bool DisplayClass::CursorShown = false;         // 0xABF2DD
// gamemd 0x5BD9F0 DisplayClass::CursorTimer initializer (?)
// gamemd 0x5BDA20 DisplayClass::CursorTimer exit routine (?)
// The timer started on the system clock with no time left; the clock word
// is not written. Its exit routine only sets a guard bit (0xABF250, bit 0)
// when it is clear: CDTimerClass has nothing to destroy. Modelling: no
// guard here.
CDTimerClass DisplayClass::CursorTimer{static_cast<int>(SystemTimer::GetTime()), 0, 0}; // 0xABF2A0

// gamemd 0x40D280 MouseClass::GetLastMouseCursor()
int DisplayClass::GetLastMouseCursor() const
{
	return MouseCursorLastIndex; // +0x5564
}

// gamemd 0x5BDA80 DisplayClass::SetCursor(MouseCursorType, bool) (?)
bool DisplayClass::SetCursor(int cursor, bool miniMap)
{
	MouseCursorLastIndex = cursor; // +0x5564
	return UpdateCursor(cursor, miniMap); // slot 19, a tail jump
}

// gamemd 0x5BDC80 DisplayClass::UpdateCursor(MouseCursorType, bool) (?)
bool DisplayClass::UpdateCursor(int cursor, bool miniMap)
{
	// The index is not checked against the 86 entries.
	MouseCursor const * entryAt = nullptr;
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 [MousePointers] (1.05): a custom cursor; the
		// paradrop's animated.
		entryAt = Library::Alpha2::Cursor_Data(cursor);
	}
	if (entryAt == nullptr) {
		entryAt = &Cursors[cursor];
	}
	MouseCursor const & entry = *entryAt;
	if (entry.MiniFrame == -1) { // +0x0C
		miniMap = false;
	}
	if (CursorShown // 0xABF2DD
		&& (MouseShape == nullptr || (cursor == MouseCursorIndex && miniMap == MouseCursorIsMini))) { // 0xABF294; +0x5560, +0x555C
		return false;
	}
	CursorShown = true;
	// The timer on the system clock: stamped, with the cursor's interval
	// to run. (Its clock word, 0xABF2A4, takes a stack word.)
	CursorTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0xABF2A0
	CursorTimer.TimeLeft = entry.Interval; // 0xABF2A8; +0x08
	MouseCursorCurrentFrame = 0; // +0x5568
	int frame = entry.Frame; // +0x00
	if (miniMap && entry.MiniFrame != -1) {
		frame = entry.MiniFrame;
	}
	// The hot spot from the mouse shape's size. The first cursor ever is
	// shown without the shape being looked at for null; a missing shape
	// has no size here.
	int const width = MouseShape != nullptr ? MouseShape->Width : 0;   // +0x02
	int const height = MouseShape != nullptr ? MouseShape->Height : 0; // +0x04
	Point2D hot{0, 0};
	if (entry.HotX == 0x3039) { // +0x14
		hot.X = width / 2; // toward zero
	}
	if (entry.HotX == 0xD431) {
		hot.X = width;
	}
	if (entry.HotY == 0x3039) { // +0x18
		hot.Y = height / 2;
	}
	if (entry.HotY == 0xD431) {
		hot.Y = height;
	}
	// The mouse (0x887640) is called unchecked in the original.
	if (WWMouseClass::Instance != nullptr) {
		WWMouseClass::Instance->SetCursor(&hot, MouseShape, frame); // slot 1
	}
	MouseCursorIndex = cursor;   // +0x5560
	MouseCursorIsMini = miniMap; // +0x555C
	return true;
}

// gamemd 0x5BDAA0 DisplayClass::RestoreCursor() (?)
bool DisplayClass::RestoreCursor()
{
	return UpdateCursor(MouseCursorLastIndex, false); // slot 19, a tail jump
}

// gamemd 0x4AC660 DisplayClass::SetSellMode(int)
void DisplayClass::SetSellMode(int mode)
{
	bool const now = SellMode; // +0x11B1
	bool want = now;
	if (mode == -1) {
		want = !now;
	} else if (mode == 0) {
		want = false;
	} else if (mode == 1) {
		want = true;
	}
	if (want == now || CurrentBuildingType != nullptr) { // +0x11A8
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Beta4 fix 89 (NPatch Extended): no superweapon aimed.
		if (want) {
			Library::Beta4::Drop_Super();
		}
	}
	SetCursor(0, false); // slot 18
	RepairMode = false;      // +0x11B0
	PowerToggleMode = false; // +0x11B2
	PlanningMode = false;    // +0x11B3
	PlaceBeaconMode = false; // +0x11B4
	// The player (0xA83D4C) is read unchecked; no player owns nothing here.
	if (want && HouseClass::CurrentPlayer != nullptr && (HouseClass::CurrentPlayer->OwnedBuildings > 0 // +0x2F0
		// LIBRARY Delta6 (Phobos 0.6): without a counted building too.
		|| (Library::Points && Library::Delta6::Modes_Always()))) {
		SellMode = true;
		MapClass::UnselectAll(); // 0x48DC90
		return;
	}
	SellMode = false;
	RestoreCursor(); // slot 20
}

// gamemd 0x4AC820 DisplayClass::SetTogglePowerMode(int)
void DisplayClass::SetTogglePowerMode(int mode)
{
	bool const now = PowerToggleMode; // +0x11B2
	bool want = now;
	if (mode == -1) {
		want = !now;
	} else if (mode == 0) {
		want = false;
	} else if (mode == 1) {
		want = true;
	}
	if (want == now || CurrentBuildingType != nullptr) { // +0x11A8
		return;
	}
	SetCursor(0, false); // slot 18
	RepairMode = false;      // +0x11B0
	SellMode = false;        // +0x11B1
	PlanningMode = false;    // +0x11B3
	PlaceBeaconMode = false; // +0x11B4
	// The player (0xA83D4C) is read unchecked; no player owns nothing here.
	if (want && HouseClass::CurrentPlayer != nullptr && HouseClass::CurrentPlayer->OwnedBuildings > 0) { // +0x2F0
		PowerToggleMode = true;
		MapClass::UnselectAll(); // 0x48DC90
		return;
	}
	PowerToggleMode = false;
	RestoreCursor(); // slot 20
}

// gamemd 0x4AC960 DisplayClass::SetPlaceBeaconMode(int)
void DisplayClass::SetPlaceBeaconMode(int mode)
{
	bool want = RepairMode; // +0x11B0, quirk kept
	if (mode == -1) {
		want = !want;
	} else if (mode == 0) {
		want = false;
	} else if (mode == 1) {
		want = true;
	}
	if (want == PlaceBeaconMode || CurrentBuildingType != nullptr) { // +0x11B4; +0x11A8
		return;
	}
	// The player (0xA83D4C) is read unchecked; with no player the mode
	// cannot go on here.
	if (want && (HouseClass::CurrentPlayer == nullptr
			|| !BeaconManagerClass::Instance.CanPlaceBeacon(HouseClass::CurrentPlayer->ArrayIndex))) { // +0x30; 0x89C3B0, 0x430F30
		want = false;
	}
	SellMode = false;        // +0x11B1
	PowerToggleMode = false; // +0x11B2
	PlanningMode = false;    // +0x11B3
	RepairMode = false;      // +0x11B0
	SetCursor(0, false); // slot 18
	if (want) {
		PlaceBeaconMode = true;
		MapClass::UnselectAll(); // 0x48DC90
		return;
	}
	PlaceBeaconMode = false;
	RestoreCursor(); // slot 20
}

// gamemd 0x4AC700 DisplayClass::SetWaypointMode(int, bool)
void DisplayClass::SetWaypointMode(int mode, bool keepPath)
{
	bool const now = PlanningMode; // +0x11B3
	bool want = now;
	if (mode == -1) {
		want = !now;
	} else if (mode == 0) {
		want = false;
	} else if (mode == 1) {
		want = true;
	}
	if (want == now || CurrentBuildingType != nullptr) { // +0x11A8
		return;
	}
	RepairMode = false;      // +0x11B0
	SellMode = false;        // +0x11B1
	PowerToggleMode = false; // +0x11B2
	PlaceBeaconMode = false; // +0x11B4
	// The player (0xA83D4C) is used unchecked; without one there is no
	// path here.
	HouseClass * const player = HouseClass::CurrentPlayer;
	int const path = player != nullptr ? player->FindFreePlanningPath() : -1; // 0x5090A0
	if (want) {
		if (path == -1 && (!keepPath || player == nullptr || player->SelectedPathIndex == -1)) { // +0x20C
			PlanningMode = false;
			RestoreCursor(); // slot 20
			unknown_11BC = nullptr;
			return;
		}
		PlanningMode = true;
		if (!keepPath) {
			player->SelectedPathIndex = path;
		}
		MapClass::UnselectAll(); // 0x48DC90
		return;
	}
	PlanningMode = false;
	RestoreCursor(); // slot 20
	if (unknown_11BC != nullptr) {
		*unknown_11BC = MovedWaypointStart; // +0x11C0, three words
		unknown_11BC = nullptr;
		WWMouseClass::Instance->ShowCursor(); // 0x887640, slot 4
	}
}

// gamemd 0x4AC8C0 DisplayClass::SetRepairMode(int)
void DisplayClass::SetRepairMode(int mode)
{
	bool const now = RepairMode; // +0x11B0
	bool want = now;
	if (mode == -1) {
		want = !now;
	} else if (mode == 0) {
		want = false;
	} else if (mode == 1) {
		want = true;
	}
	if (want == now || CurrentBuildingType != nullptr) { // +0x11A8
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Beta4 fix 89 (NPatch Extended): no superweapon aimed.
		if (want) {
			Library::Beta4::Drop_Super();
		}
	}
	SellMode = false;        // +0x11B1
	PowerToggleMode = false; // +0x11B2
	PlanningMode = false;    // +0x11B3
	PlaceBeaconMode = false; // +0x11B4
	SetCursor(0, false); // slot 18
	if (want && HouseClass::CurrentPlayer != nullptr && (HouseClass::CurrentPlayer->OwnedBuildings > 0 // 0xA83D4C; +0x2F0
		// LIBRARY Delta6 (Phobos 0.6): without a counted building too.
		|| (Library::Points && Library::Delta6::Modes_Always()))) {
		RepairMode = true;
		MapClass::UnselectAll(); // 0x48DC90
		return;
	}
	RepairMode = false;
	RestoreCursor(); // slot 20
}
