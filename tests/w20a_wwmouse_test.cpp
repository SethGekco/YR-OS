// The mouse's cursor upkeep: the picture under the cursor put back and
// saved, the round's Update, the active mouse's upkeep and the mouse
// thread's stop (wave 20a). Expected values worked out by hand from the
// pseudocode (and, for Update, the disassembly's x/y handling): frame 1 of
// the shape is stored at (2, 3), 5 x 4, and its bounds are moved by
// Unknown_14 - XY2; func_44 subtracts ConfiningRect's corner. The mutex is
// counted by the platform shim (each WaitForSingleObject one lock).
// VERIFIES 0x7B9040
// VERIFIES 0x7B8F30
// VERIFIES 0x7BA090
// VERIFIES 0x7B84D0
// VERIFIES 0x7B86B0
#include "ui/wwmouseclass.h"

#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "platform/mouse.h"
#include "platform/sleep.h"
#include "platform/thread.h"
#include "platform/window.h"
#include "platform/wintimer.h"
#include "ui/inputmanagerclass.h"
#include "ui/mousethreadclass.h"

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

// A surface that records what CopyFromPart (slot 2) was given and answers
// slot 26 as told, counting the asks.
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
	bool vt_entry_68(unsigned, unsigned) override
	{
		++Asks;
		return Ready;
	}
	int Copies = 0;
	RectangleStruct To{};
	RectangleStruct From{};
	Surface * Source = nullptr;
	bool Flag1 = true;
	bool Flag2 = false;
	bool Ready = true;
	int Asks = 0;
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
// image, so AllocateBuffers keeps them), frame 1, hot spot (3, 4) and the
// confining rectangle at (40, 30), 300 x 200.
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

void TestRestore()
{
	Rig rig;
	rig.mouse.SavedRect = RectangleStruct{5, 6, 7, 8};
	rig.mouse.RestoreUnderCursor();
	// The saved picture goes to SavedRect moved by (40, 30): (45, 36).
	Check("restore: one copy onto the screen", rig.screen.Copies == 1 && rig.background.Copies == 0);
	Check("restore: to the saved rectangle moved by the corner", Is(rig.screen.To, 45, 36, 7, 8));
	Check("restore: from the picture's origin", Is(rig.screen.From, 0, 0, 7, 8));
	Check("restore: the saved picture, false, true", rig.screen.Source == &rig.background && !rig.screen.Flag1
		&& rig.screen.Flag2);
	Check("restore: no lock of its own", Platform::Mouse_LockDepth == 0);
	rig.mouse.SavedRect.Width = 0;
	rig.mouse.RestoreUnderCursor();
	Check("restore: no width, no copy", rig.screen.Copies == 1);
	rig.mouse.SavedRect.Width = 7;
	rig.mouse.SavedRect.Height = 0;
	rig.mouse.RestoreUnderCursor();
	Check("restore: no height, no copy", rig.screen.Copies == 1);
	rig.mouse.SavedRect.Height = 8;
	rig.mouse.SavedBackground = nullptr;
	rig.mouse.RestoreUnderCursor();
	Check("restore: no saved picture, no copy", rig.screen.Copies == 1);
	rig.mouse.SavedBackground = &rig.background;
	rig.mouse.DrawSurface = nullptr;
	rig.mouse.RestoreUnderCursor();
	Check("restore: no surface, no copy", rig.screen.Copies == 1);
}

void TestSave()
{
	Rig rig;
	rig.mouse.Unknown_14 = Point2D{100, 50};
	int const locks = Platform::Mouse_LocksTaken;
	rig.mouse.SaveUnderCursor();
	// Frame bounds (2, 3) moved by (100 - 3, 50 - 4): (99, 49), 5 x 4; on
	// the screen moved by (40, 30): (139, 79).
	Check("save: the saved rectangle", Is(rig.mouse.SavedRect, 99, 49, 5, 4));
	Check("save: one copy into the saved picture", rig.background.Copies == 1 && rig.screen.Copies == 0);
	Check("save: to the picture's origin", Is(rig.background.To, 0, 0, 5, 4));
	Check("save: from the screen at the rectangle moved by the corner", Is(rig.background.From, 139, 79, 5, 4));
	Check("save: the screen, false, true", rig.background.Source == &rig.screen && !rig.background.Flag1
		&& rig.background.Flag2);
	Check("save: one lock (the bounds), released", Platform::Mouse_LocksTaken == locks + 1
		&& Platform::Mouse_LockDepth == 0);
	rig.mouse.DrawSurface = nullptr;
	rig.mouse.SavedRect = RectangleStruct{1, 1, 1, 1};
	rig.mouse.SaveUnderCursor();
	Check("save: no surface, nothing", rig.background.Copies == 1 && Is(rig.mouse.SavedRect, 1, 1, 1, 1));
	rig.mouse.DrawSurface = &rig.screen;
	rig.mouse.Image = nullptr;
	rig.mouse.SaveUnderCursor();
	Check("save: no image (no buffers), nothing", rig.background.Copies == 1 && Is(rig.mouse.SavedRect, 1, 1, 1, 1));
}

void TestUpdate()
{
	KeyStateMode = 0;
	Platform::Cursor_ScreenPosition = Point2D{150, 90};
	DSurface::IsFocused = true;

	{
		WWMouseClass mouse;
		int const locks = Platform::Mouse_LocksTaken;
		mouse.Update();
		Check("update: no surface, nothing", Platform::Mouse_LocksTaken == locks && mouse.XY1.X == 0);
	}

	// Slot 26 false and no redraw due: the position (150 - 40, 90 - 30) =
	// (110, 60) kept, the redraw asked, one hold released.
	{
		Rig rig;
		rig.screen.Ready = false;
		WWMouseClass::NeedsRedraw = false;
		int const locks = Platform::Mouse_LocksTaken;
		rig.mouse.Update();
		Check("update, not ready: slot 26 asked once", rig.screen.Asks == 1);
		Check("update, not ready: XY1 from the system cursor", rig.mouse.XY1.X == 110 && rig.mouse.XY1.Y == 60);
		Check("update, not ready: Unknown_14 moved", rig.mouse.Unknown_14.X == 110 && rig.mouse.Unknown_14.Y == 60);
		Check("update, not ready: redraw asked", WWMouseClass::NeedsRedraw);
		Check("update, not ready: no copies", rig.screen.Copies == 0 && rig.background.Copies == 0);
		Check("update, not ready: one hold, released", Platform::Mouse_LocksTaken == locks + 1
			&& Platform::Mouse_LockDepth == 0);
	}

	// Slot 26 still false but the redraw due (NeedsRedraw set): the cursor
	// is taken off and put back though the position has not moved.
	{
		Rig rig;
		rig.screen.Ready = false;
		rig.mouse.Captured = true;
		rig.mouse.RefCount = 0;
		rig.mouse.Unknown_14 = Point2D{110, 60};
		rig.mouse.SavedRect = RectangleStruct{5, 6, 7, 8};
		WWMouseClass::NeedsRedraw = true;
		int const locks = Platform::Mouse_LocksTaken;
		rig.mouse.Update();
		Check("update, redraw due: the old picture put back", rig.screen.Copies == 1 && Is(rig.screen.To, 45, 36, 7, 8));
		// Bounds (2, 3) moved by (110 - 3, 60 - 4): (109, 59); on the screen
		// (149, 89).
		Check("update, redraw due: the new picture saved", rig.background.Copies == 1
			&& Is(rig.background.From, 149, 89, 5, 4) && Is(rig.mouse.SavedRect, 109, 59, 5, 4));
		Check("update, redraw due: redraw cleared", !WWMouseClass::NeedsRedraw);
		// Two holds, one round the restore, one round the save and one in
		// the save's bounds.
		Check("update, redraw due: five locks, all released", Platform::Mouse_LocksTaken == locks + 5
			&& Platform::Mouse_LockDepth == 0);
	}

	// Ready, the cursor moved: off at the old place, on at the new one.
	{
		Rig rig;
		rig.mouse.Captured = true;
		rig.mouse.Unknown_14 = Point2D{20, 20};
		rig.mouse.SavedRect = RectangleStruct{5, 6, 7, 8};
		WWMouseClass::NeedsRedraw = false;
		rig.mouse.Update();
		Check("update, moved: restore and save", rig.screen.Copies == 1 && rig.background.Copies == 1);
		Check("update, moved: Unknown_14 at the position", rig.mouse.Unknown_14.X == 110 && rig.mouse.Unknown_14.Y == 60);
		Check("update, moved: locks released", Platform::Mouse_LockDepth == 0);

		// The same position again with no redraw due: nothing drawn, two
		// holds only.
		int const locks = Platform::Mouse_LocksTaken;
		rig.mouse.Update();
		Check("update, still: no copies", rig.screen.Copies == 1 && rig.background.Copies == 1);
		Check("update, still: two holds", Platform::Mouse_LocksTaken == locks + 2 && Platform::Mouse_LockDepth == 0);
		Check("update, still: redraw stays clear", !WWMouseClass::NeedsRedraw);
	}

	// The game window without the focus, a hidden cursor or a mouse not
	// captured: the position moves, nothing is drawn.
	{
		Rig rig;
		rig.mouse.Captured = true;
		rig.mouse.SavedRect = RectangleStruct{5, 6, 7, 8};
		DSurface::IsFocused = false;
		rig.mouse.Update();
		Check("update, no focus: no copies", rig.screen.Copies == 0 && rig.background.Copies == 0);
		Check("update, no focus: Unknown_14 moved", rig.mouse.Unknown_14.X == 110 && rig.mouse.Unknown_14.Y == 60);
		DSurface::IsFocused = true;
		rig.mouse.Unknown_14 = Point2D{0, 0};
		rig.mouse.RefCount = -1;
		rig.mouse.Update();
		Check("update, hidden: no copies", rig.screen.Copies == 0 && rig.background.Copies == 0);
		rig.mouse.Unknown_14 = Point2D{0, 0};
		rig.mouse.RefCount = 0;
		rig.mouse.Captured = false;
		rig.mouse.Update();
		Check("update, not captured: no copies", rig.screen.Copies == 0 && rig.background.Copies == 0);
		Check("update, not captured: Unknown_14 moved", rig.mouse.Unknown_14.X == 110);
	}

	// While the session recorder plays back (or records), the position is
	// XY1 as it is: no system cursor, no func_44.
	{
		Rig rig;
		rig.screen.Ready = false;
		WWMouseClass::NeedsRedraw = false;
		rig.mouse.XY1 = Point2D{7, 8};
		KeyStateMode = 2;
		rig.mouse.Update();
		Check("update, playback: XY1 kept", rig.mouse.XY1.X == 7 && rig.mouse.XY1.Y == 8);
		Check("update, playback: Unknown_14 from XY1", rig.mouse.Unknown_14.X == 7 && rig.mouse.Unknown_14.Y == 8);
		KeyStateMode = 0;
	}
	WWMouseClass::NeedsRedraw = false;
}

void TestUpdateActive()
{
	Rig rig;
	WWMouseClass * const active = WWMouseClass::ActiveMouse;
	int const running = WWMouseClass::MouseThreadRunning;
	KeyStateMode = 0;
	Platform::Cursor_ScreenPosition = Point2D{150, 90};

	WWMouseClass::ActiveMouse = &rig.mouse;
	WWMouseClass::MouseThreadRunning = 1;
	WWMouseClass::UpdateActive();
	Check("active: the mouse thread runs, no update", rig.screen.Asks == 0);
	WWMouseClass::MouseThreadRunning = 0;
	WWMouseClass::UpdateActive();
	Check("active: updated", rig.screen.Asks == 1 && rig.mouse.XY1.X == 110);
	WWMouseClass::ActiveMouse = nullptr;
	WWMouseClass::UpdateActive();
	Check("active: no active mouse, nothing", rig.screen.Asks == 1);

	WWMouseClass::ActiveMouse = active;
	WWMouseClass::MouseThreadRunning = running;
	WWMouseClass::NeedsRedraw = false;
}

char ThreadStandIn = 0;
char MutexStandIn = 0;
int Sleeps = 0;
void * WaitedOn = nullptr;
unsigned WaitedFor = 0;
void * ClosedThread = nullptr;
void * ClosedHandle = nullptr;
int Closes = 0;

void TestStopMouseThread()
{
	Platform::SleepHandler = [](unsigned milliseconds) {
		if (milliseconds == 0 && ++Sleeps == 3) {
			Game::MouseThread.IsStopped = 1; // the thread ends while waited for
		}
	};
	Platform::ThreadWaitHandler = [](void * thread, unsigned milliseconds) -> unsigned {
		WaitedOn = thread;
		WaitedFor = milliseconds;
		return 0;
	};
	Platform::ThreadCloseHandler = [](void * thread) -> int {
		ClosedThread = thread;
		return 1;
	};
	Platform::CloseHandleHandler = [](void * handle) {
		ClosedHandle = handle;
		++Closes;
	};

	MouseThreadClass const saved = Game::MouseThread;
	Game::MouseThread = MouseThreadClass{};
	Game::MouseThread.ThreadHandle = &ThreadStandIn;
	WWMouseClass::MouseThreadRunning = 1;
	WWMouseClass::MutexHandle = &MutexStandIn;
	WWMouseClass::StopMouseThread();
	Check("stop: the thread asked to end", Game::MouseThread.IsInactive == 1);
	Check("stop: Sleep(0) until it stopped", Sleeps == 3);
	Check("stop: waited five seconds for its handle", WaitedOn == &ThreadStandIn && WaitedFor == 5000);
	Check("stop: its handle closed", ClosedThread == &ThreadStandIn);
	Check("stop: not running", WWMouseClass::MouseThreadRunning == 0);
	Check("stop: the mutex closed and forgotten", ClosedHandle == &MutexStandIn && Closes == 1
		&& WWMouseClass::MutexHandle == nullptr);

	// Neither a thread nor a mutex: nothing.
	WaitedOn = nullptr;
	ClosedThread = nullptr;
	Game::MouseThread = MouseThreadClass{};
	WWMouseClass::StopMouseThread();
	Check("stop again: nothing", Sleeps == 3 && WaitedOn == nullptr && ClosedThread == nullptr && Closes == 1
		&& Game::MouseThread.IsInactive == 0);

	// No thread but a mutex: only the mutex.
	WWMouseClass::MutexHandle = &MutexStandIn;
	WWMouseClass::StopMouseThread();
	Check("stop, mutex only: closed", Closes == 2 && WaitedOn == nullptr && WWMouseClass::MutexHandle == nullptr);

	Game::MouseThread = saved;
	Platform::SleepHandler = nullptr;
	Platform::ThreadWaitHandler = nullptr;
	Platform::ThreadCloseHandler = nullptr;
	Platform::CloseHandleHandler = nullptr;
}

} // namespace

int main()
{
	TestRestore();
	TestSave();
	TestUpdate();
	TestUpdateActive();
	TestStopMouseThread();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
