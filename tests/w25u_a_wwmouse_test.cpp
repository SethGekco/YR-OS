// The mouse's members no call in the executable reaches (wave 25b, the
// code between the functions): the cursor put on (0x7B9530) and taken off
// (0x7B9690) under the mutex as functions of their own, the image test
// 0x7B8C50, the system cursor's relative position 0x7B9DF0, the move
// 0x7B9E30, the mutex release 0x7BA2F0 and the mouse hold taken 0x6225E0. Expected values worked out by
// hand from the pseudocode: frame 1 of the shape is stored at (2, 3), 5 x
// 4, and its bounds are moved by Unknown_14 - XY2; func_44 subtracts
// ConfiningRect's corner. The mutex is counted by the platform shim (each
// WaitForSingleObject one lock). No MousePalette: the draw does nothing.
// VERIFIES 0x7B9530
// VERIFIES 0x7B9690
// VERIFIES 0x7B8C50
// VERIFIES 0x7B9DF0
// VERIFIES 0x7B9E30
// VERIFIES 0x7BA2F0
// VERIFIES 0x6225E0
#include "ui/wwmouseclass.h"

#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "platform/mouse.h"
#include "platform/wintimer.h"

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

bool Is(RectangleStruct const & r, int x, int y, int w, int h)
{
	return r.X == x && r.Y == y && r.Width == w && r.Height == h;
}

// A surface that records what CopyFromPart (slot 2) was given.
class Recorder : public Surface
{
public:
	Recorder() : Surface(640, 480) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool unknown1,
		bool unknown2) override
	{
		++Copies;
		To = *toRect;
		From = *fromRect;
		Source = source;
		Flag1 = unknown1;
		Flag2 = unknown2;
		return true;
	}
	int Copies = 0;
	RectangleStruct To{};
	RectangleStruct From{};
	Surface * Source = nullptr;
	bool Flag1 = true;
	bool Flag2 = false;
};

// A shape of two 12 x 10 frames; frame 1 is stored at (2, 3), 5 x 4.
struct Shape
{
	SHPStruct Head{0, 12, 10, 2};
	SHPFrame Frames[2]{};
	Shape()
	{
		Frames[1].Left = 2;
		Frames[1].Top = 3;
		Frames[1].Width = 5;
		Frames[1].Height = 4;
	}
};

// A mouse on `screen` with the three kept pictures (larger than the
// image), frame 1, hot spot (3, 4) and the confining rectangle at (40,
// 30), 300 x 200.
struct Rig
{
	Shape shape;
	Recorder screen;
	Recorder background;
	Recorder kept58;
	Recorder kept6C;
	WWMouseClass mouse;
	Rig()
	{
		mouse.Image = &shape.Head;
		mouse.ImageFrameIndex = 1;
		mouse.XY2 = Point2D{3, 4};
		mouse.ConfiningRect = RectangleStruct{40, 30, 300, 200};
		mouse.DrawSurface = &screen;
		mouse.SavedBackground = &background;
		mouse.Buffer58 = &kept58;
		mouse.Buffer6C = &kept6C;
	}
	~Rig()
	{
		mouse.DrawSurface = nullptr;
		mouse.SavedBackground = nullptr;
		mouse.Buffer58 = nullptr;
		mouse.Buffer6C = nullptr;
		mouse.Image = nullptr;
	}
};

void TestEraseAndPlace()
{
	WWMouseClass::MousePalette = nullptr;
	Rig rig;
	rig.mouse.SavedRect = RectangleStruct{5, 6, 7, 8};
	int locks = Platform::Mouse_LocksTaken;
	rig.mouse.EraseCursor();
	Check("erase: the saved picture onto the screen at the rectangle moved by the corner", rig.screen.Copies == 1
		&& Is(rig.screen.To, 45, 36, 7, 8) && Is(rig.screen.From, 0, 0, 7, 8) && rig.screen.Source == &rig.background
		&& !rig.screen.Flag1 && rig.screen.Flag2);
	Check("erase: one lock, released", Platform::Mouse_LocksTaken == locks + 1 && Platform::Mouse_LockDepth == 0);
	rig.mouse.SavedRect.Height = 0;
	rig.mouse.EraseCursor();
	Check("erase: no height, no copy", rig.screen.Copies == 1 && Platform::Mouse_LockDepth == 0);

	rig.mouse.Unknown_14 = Point2D{100, 50};
	locks = Platform::Mouse_LocksTaken;
	rig.mouse.PlaceCursor();
	// Frame bounds (2, 3) moved by (100 - 3, 50 - 4): (99, 49), 5 x 4; on
	// the screen moved by (40, 30): (139, 79).
	Check("place: the saved rectangle", Is(rig.mouse.SavedRect, 99, 49, 5, 4));
	Check("place: the screen saved into the picture", rig.background.Copies == 1
		&& Is(rig.background.To, 0, 0, 5, 4) && Is(rig.background.From, 139, 79, 5, 4)
		&& rig.background.Source == &rig.screen && !rig.background.Flag1 && rig.background.Flag2);
	Check("place: no palette, nothing drawn on the screen", rig.screen.Copies == 1);
	Check("place: two locks (its own and the bounds), released", Platform::Mouse_LocksTaken == locks + 2
		&& Platform::Mouse_LockDepth == 0);
	rig.mouse.Image = nullptr;
	locks = Platform::Mouse_LocksTaken;
	rig.mouse.PlaceCursor();
	Check("place: no image, nothing saved, one lock", rig.background.Copies == 1
		&& Platform::Mouse_LocksTaken == locks + 1 && Platform::Mouse_LockDepth == 0);
}

void TestSmallOnes()
{
	WWMouseClass mouse;
	Shape shape;
	Check("has image: none", !mouse.Has_Image());
	mouse.Image = &shape.Head;
	Check("has image: one", mouse.Has_Image());
	mouse.Image = nullptr;

	int const locks = Platform::Mouse_LocksTaken;
	mouse.LockMutex();
	Check("unlock: held after the lock", Platform::Mouse_LockDepth == 1);
	mouse.UnlockMutex();
	Check("unlock: released", Platform::Mouse_LockDepth == 0 && Platform::Mouse_LocksTaken == locks + 1);

	mouse.ConfiningRect = RectangleStruct{40, 30, 300, 200};
	Platform::Cursor_ScreenPosition = Point2D{150, 90};
	int x = -1;
	int y = -1;
	mouse.Get_Cursor_Position(&x, &y);
	Check("cursor position: relative to the corner", x == 110 && y == 60);
	// Past the right and bottom edges: held inside (Width - 1, Height - 1).
	Platform::Cursor_ScreenPosition = Point2D{1000, 1000};
	mouse.Get_Cursor_Position(&x, &y);
	Check("cursor position: kept inside", x == 299 && y == 199);
	Check("cursor position: XY1 not written", mouse.XY1.X == 0 && mouse.XY1.Y == 0);
}

void TestMove()
{
	WWMouseClass::MousePalette = nullptr;
	DSurface::IsFocused = true;
	// Captured, shown and focused: off at the old place, on at the new.
	{
		Rig rig;
		rig.mouse.Captured = true;
		rig.mouse.RefCount = 0;
		rig.mouse.Unknown_14 = Point2D{20, 20};
		rig.mouse.SavedRect = RectangleStruct{5, 6, 7, 8};
		int locks = Platform::Mouse_LocksTaken;
		rig.mouse.Move_Cursor(110, 60, false);
		Check("move: the old picture put back", rig.screen.Copies == 1 && Is(rig.screen.To, 45, 36, 7, 8));
		// Bounds (2, 3) moved by (110 - 3, 60 - 4): (109, 59); on the
		// screen (149, 89).
		Check("move: the new picture saved", rig.background.Copies == 1 && Is(rig.background.From, 149, 89, 5, 4)
			&& Is(rig.mouse.SavedRect, 109, 59, 5, 4));
		Check("move: Unknown_14 at the place", rig.mouse.Unknown_14.X == 110 && rig.mouse.Unknown_14.Y == 60);
		// One hold, one round the erase, two in the place (its own and the
		// bounds).
		Check("move: four locks, all released", Platform::Mouse_LocksTaken == locks + 4
			&& Platform::Mouse_LockDepth == 0);

		locks = Platform::Mouse_LocksTaken;
		rig.mouse.Move_Cursor(110, 60, false);
		Check("move, same place: nothing drawn, one lock", rig.screen.Copies == 1 && rig.background.Copies == 1
			&& Platform::Mouse_LocksTaken == locks + 1 && Platform::Mouse_LockDepth == 0);

		rig.mouse.Move_Cursor(110, 60, true);
		Check("move, same place forced: off and on again", rig.screen.Copies == 2 && rig.background.Copies == 2
			&& Platform::Mouse_LockDepth == 0);
	}
	// Not focused, hidden or not captured: the place moves, nothing drawn.
	{
		Rig rig;
		rig.mouse.Captured = true;
		rig.mouse.SavedRect = RectangleStruct{5, 6, 7, 8};
		DSurface::IsFocused = false;
		rig.mouse.Move_Cursor(110, 60, false);
		Check("move, no focus: no copies, moved", rig.screen.Copies == 0 && rig.background.Copies == 0
			&& rig.mouse.Unknown_14.X == 110 && rig.mouse.Unknown_14.Y == 60);
		DSurface::IsFocused = true;
		rig.mouse.RefCount = -1;
		rig.mouse.Move_Cursor(1, 2, false);
		Check("move, hidden: no copies, moved", rig.screen.Copies == 0 && rig.background.Copies == 0
			&& rig.mouse.Unknown_14.X == 1 && rig.mouse.Unknown_14.Y == 2);
		rig.mouse.RefCount = 0;
		rig.mouse.Captured = false;
		rig.mouse.Move_Cursor(3, 4, false);
		Check("move, not captured: no copies, moved", rig.screen.Copies == 0 && rig.background.Copies == 0
			&& rig.mouse.Unknown_14.X == 3 && rig.mouse.Unknown_14.Y == 4);
		Check("move: locks released", Platform::Mouse_LockDepth == 0);
	}
}

// A mouse whose capture is the test's (slots 7 and 5).
struct Probe : WWMouseClass
{
	bool IsCaptured() const override { return Captive; }
	void ReleaseMouse() override
	{
		++Releases;
		Captive = false;
	}
	bool Captive = false;
	int Releases = 0;
};

void TestTakeHold()
{
	WWMouseClass * const saved = WWMouseClass::Instance;
	int const savedHolds = MouseHolds;
	Probe probe;
	probe.Captive = true;
	WWMouseClass::Instance = &probe;
	MouseHolds = 0;
	Check("take hold: a captured mouse given back, one hold", Mouse_Take_Hold() == 1 && probe.Releases == 1
		&& MouseHolds == 1);
	Check("take hold: not captured, only the count", Mouse_Take_Hold() == 2 && probe.Releases == 1);
	WWMouseClass::Instance = nullptr;
	Check("take hold: no mouse, the count", Mouse_Take_Hold() == 3 && MouseHolds == 3);
	// Given back by Mouse_Release_Hold, down to none.
	Mouse_Release_Hold();
	Mouse_Release_Hold();
	Check("take hold: released again", Mouse_Release_Hold() == 0);
	WWMouseClass::Instance = saved;
	MouseHolds = savedHolds;
}

} // namespace

int main()
{
	TestEraseAndPlace();
	TestSmallOnes();
	TestMove();
	TestTakeHold();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25u_a_wwmouse: all checks passed\n");
	return 0;
}
