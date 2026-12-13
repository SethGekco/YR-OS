#include "map/mapclass.h"

#include "display/displayclass.h"
#include "file/filesystem.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/shpstruct.h"
#include "library/alpha2cursor.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/wwmouseclass.h"

#include <new>

// The MouseClass layer of the map object (vtable 0x7E1964) and MapClass's
// crate upkeep. See map/mapclass.h.

// gamemd 0x5BDF50 MouseClass::Init_Clear() (?)
void MapClass::MouseInitClear()
{
	// 0x6A5030 on `this`, the one map object (the MouseClass body is a
	// MapClass member here; map/mouseclass.h).
	ScrollClass::Instance.SidebarClass::Init_Clear();
	DisplayClass * const display = static_cast<DisplayClass *>(this);
	display->MouseCursorIsMini = false;    // +0x555C
	display->MouseCursorLastIndex = 0;     // +0x5564
}

bool MapClass::MouseShapeOwned = false; // 0xABF2DC

namespace {

// The hot spot of a cursor entry over the mouse shape's frame size, as
// UpdateCursor (0x5BDC80) works it out: 0x3039 the middle (halved toward
// zero), 0xD431 the far edge, anything else 0. The executable reads the
// shape's size unchecked; a missing shape has no size here.
Point2D CursorHotSpot(DisplayClass::MouseCursor const & entry)
{
	SHPStruct const * const shape = DisplayClass::MouseShape; // 0xABF294
	int const width = shape != nullptr ? shape->Width : 0;    // +0x02
	int const height = shape != nullptr ? shape->Height : 0;  // +0x04
	Point2D hot{0, 0};
	if (entry.HotX == 0x3039) { // +0x14
		hot.X = width / 2;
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
	return hot;
}

// The mouse (0x887640) is called unchecked in the original.
void ShowCursorFrame(Point2D const & hot, int frame)
{
	if (WWMouseClass::Instance != nullptr) {
		WWMouseClass::Instance->SetCursor(&hot, DisplayClass::MouseShape, frame); // slot 1
	}
}

} // namespace

// gamemd 0x5BDF30 MouseClass::One_Time()
void MapClass::MouseOneTime()
{
	// 0x6D0260 (a jump to 0x6A5000) on `this`, the one map object: the
	// MouseClass body is a MapClass member here (map/mouseclass.h).
	TabClass::Instance.One_Time();
	DisplayClass::MouseShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("MOUSE.SHA", MouseShapeOwned)); // 0x82604C; 0xABF294, 0xABF2DC
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 compressed mouse.sha (0.1): the frames unpacked.
		DisplayClass::MouseShape = Library::Gamma1::Unpack_Mouse_Shape(DisplayClass::MouseShape, MouseShapeOwned);
	}
}

// gamemd 0x5BDDC0 MouseClass::Update(int const &, Point2D const &)
void MapClass::MouseUpdate(int const & key, Point2D const & mouse)
{
	DisplayClass * const display = static_cast<DisplayClass *>(this);
	DisplayClass::MouseCursor const * entryAt = nullptr;
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 [MousePointers] (1.05): a custom cursor; the
		// paradrop's animated.
		entryAt = Library::Alpha2::Cursor_Data(display->MouseCursorIndex);
	}
	if (entryAt == nullptr) {
		entryAt = &DisplayClass::Cursors[display->MouseCursorIndex]; // 0x82D028; +0x5560
	}
	DisplayClass::MouseCursor const & entry = *entryAt;
	if (entry.Interval != 0) { // +0x08
		// The timer's time left, inline (signed): a stopped timer has its
		// TimeLeft; a running one what the system clock leaves of it.
		CDTimerClass & timer = DisplayClass::CursorTimer; // 0xABF2A0
		int left = timer.TimeLeft; // 0xABF2A8
		if (timer.StartTime != -1) {
			int const passed = static_cast<int>(SystemTimer::GetTime()) - timer.StartTime; // 0x6C8C40
			left = passed < left ? left - passed : 0;
		}
		if (left == 0) {
			// The step. Quirk: the minimap count is used whenever the flag
			// is set, also for an entry without a minimap form (its
			// MiniCount, -1 for most, then gives frame 0).
			int const next = display->MouseCursorCurrentFrame + 1; // +0x5568
			int const count = display->MouseCursorIsMini ? entry.MiniCount : entry.Count; // +0x555C; +0x10, +0x04
			display->MouseCursorCurrentFrame = next % count;
			// Restarted on the system clock. (Its clock word, 0xABF2A4,
			// takes a stack word.)
			timer.StartTime = static_cast<int>(SystemTimer::GetTime());
			timer.TimeLeft = entry.Interval;
			int const first = MouseCursorFirstFrame(display->MouseCursorIndex, display->MouseCursorIsMini); // inline
			ShowCursorFrame(CursorHotSpot(entry), display->MouseCursorCurrentFrame + first);
		}
	}
	// 0x6922E0 on `this`, the one map object (the MouseClass body is a
	// MapClass member here; map/mouseclass.h).
	ScrollClass::Instance.Update(key, mouse);
}

// gamemd 0x5BDAB0 MouseClass::UpdateCursorMinimapState(bool)
void MapClass::MouseUpdateCursorMinimapState(bool miniMap)
{
	DisplayClass * const display = static_cast<DisplayClass *>(this);
	if (display->MouseCursorIsMini == miniMap) { // +0x555C
		return;
	}
	display->MouseCursorIsMini = miniMap;
	DisplayClass::MouseCursor const * entryAt = nullptr;
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 [MousePointers] (1.05): a custom cursor; the
		// paradrop's animated.
		entryAt = Library::Alpha2::Cursor_Data(display->MouseCursorIndex);
	}
	if (entryAt == nullptr) {
		entryAt = &DisplayClass::Cursors[display->MouseCursorIndex]; // 0x82D028; +0x5560
	}
	DisplayClass::MouseCursor const & entry = *entryAt;
	int const first = MouseCursorFirstFrame(display->MouseCursorIndex, miniMap); // inline
	ShowCursorFrame(CursorHotSpot(entry), display->MouseCursorCurrentFrame + first); // +0x5568
}

// gamemd 0x5BDB90 MouseClass::CursorFirstFrame(MouseCursorType, bool) (?)
int MapClass::MouseCursorFirstFrame(int cursor, bool miniMap)
{
	DisplayClass::MouseCursor const * entryAt = nullptr;
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 [MousePointers] (1.05): a custom cursor; the
		// paradrop's animated.
		entryAt = Library::Alpha2::Cursor_Data(cursor);
	}
	if (entryAt == nullptr) {
		entryAt = &DisplayClass::Cursors[cursor]; // 0x82D028
	}
	DisplayClass::MouseCursor const & entry = *entryAt;
	if (miniMap && entry.MiniFrame != -1) { // +0x0C
		return entry.MiniFrame;
	}
	return entry.Frame; // +0x00
}

// gamemd 0x5BDBC0 MouseClass::CursorFrame(MouseCursorType, bool) const (?)
int MapClass::MouseCursorFrame(int cursor, bool miniMap) const
{
	DisplayClass::MouseCursor const * entryAt = nullptr;
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 [MousePointers] (1.05): a custom cursor; the
		// paradrop's animated.
		entryAt = Library::Alpha2::Cursor_Data(cursor);
	}
	if (entryAt == nullptr) {
		entryAt = &DisplayClass::Cursors[cursor]; // 0x82D028, 0x1C bytes each
	}
	DisplayClass::MouseCursor const & entry = *entryAt;
	int const first = miniMap && entry.MiniFrame != -1 ? entry.MiniFrame : entry.Frame; // +0x0C, +0x00
	return static_cast<DisplayClass const *>(this)->MouseCursorCurrentFrame + first; // +0x5568
}

// gamemd 0x5BDC00 MouseClass::CursorHotSpot(Point2D *, MouseCursorType) (?)
Point2D * MapClass::MouseCursorHotSpot(Point2D * out, int cursor)
{
	SHPStruct const * const shape = DisplayClass::MouseShape; // 0xABF294
	DisplayClass::MouseCursor const * entryAt = nullptr;
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 [MousePointers] (1.05): a custom cursor; the
		// paradrop's animated.
		entryAt = Library::Alpha2::Cursor_Data(cursor);
	}
	if (entryAt == nullptr) {
		entryAt = &DisplayClass::Cursors[cursor]; // 0x82D028
	}
	DisplayClass::MouseCursor const & entry = *entryAt;
	// FIX MouseHotSpotNoShape: the executable reads the shape's size
	// unchecked; without a shape this takes it as 0.
	bool const missing = Fixes::Enabled && shape == nullptr;
	int x = 0;
	int y = 0;
	if (entry.HotX == 0x3039) { // +0x14
		x = missing ? 0 : shape->Width / 2; // +0x02, halved toward zero
	}
	if (entry.HotX == 0xD431) {
		x = missing ? 0 : shape->Width;
	}
	if (entry.HotY == 0x3039) { // +0x18
		y = missing ? 0 : shape->Height / 2; // +0x04
	}
	if (entry.HotY == 0xD431) {
		y = missing ? 0 : shape->Height;
	}
	out->X = x;
	out->Y = y;
	return out;
}

// gamemd 0x5BE940 MouseClass::FreeMouseShape() (?)
void MapClass::FreeMouseShape()
{
	SHPStruct * const shape = DisplayClass::MouseShape; // 0xABF294
	if (shape != nullptr) {
		// The original destroys and frees the shape whatever the flag says;
		// a shape found inside a cached archive (MouseShapeOwned clear) is
		// not a block of its own and freeing it would corrupt the heap.
		// Replaced by its observable result: such a shape is only let go.
		if (MouseShapeOwned) {
			shape->~SHPStruct(); // 0x69E500
			::operator delete(shape); // 0x7C8B3D
		}
		MouseShapeOwned = false; // 0xABF2DC
	}
	DisplayClass::MouseShape = nullptr;
}

// gamemd 0x56BBE0 MapClass::UpdateCrates()
void MapClass::UpdateCrates()
{
	if (SessionClass::Instance.GameMode == 0 || !Unsorted::Crates) { // 0xA8B238, 0xA8B261
		return;
	}
	CellStruct const nowhere{InitialValues::g_abd480, InitialValues::g_abd482}; // 0xABD480
	for (int index = 0; index < 0x100; ++index) {
		Crate & crate = Crates[index]; // +0x158
		if (crate.Location.X == nowhere.X && crate.Location.Y == nowhere.Y) {
			continue;
		}
		// The time left, inline: TimeLeft for a stopped timer, else what
		// the frames since StartTime leave of it (0 once used up).
		int left = crate.CrateTimer.TimeLeft;
		if (crate.CrateTimer.StartTime != -1) {
			int const passed = Unsorted::CurrentFrame - crate.CrateTimer.StartTime;
			left = passed < left ? left - passed : 0;
		}
		if (left != 0) {
			continue;
		}
		crate.Take();       // 0x4A1750
		PlaceRandomCrate(); // 0x56BD40, its answer dropped
	}
}
