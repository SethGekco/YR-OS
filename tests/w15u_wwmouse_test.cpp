// The mouse's constructor, its cursor setter and the cursor's bounds
// (wave 15b, upper range). Expected values by hand from the disassembly:
// the constructor's centre is divided toward zero (cdq, sub, sar 1); the
// mutex is counted by the platform shim (each WaitForSingleObject one
// lock).
// VERIFIES 0x7B8730
// VERIFIES 0x7B8A00
// VERIFIES 0x7B8E80
#include "ui/wwmouseclass.h"

#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "platform/mouse.h"
#include "platform/windowops.h"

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

char WindowStandIn = 0;
Point2D Client{301, 201};

void TestConstructor()
{
	Platform::ClientRectHandler = [](void *, LTRBStruct * rect) {
		*rect = LTRBStruct{0, 0, Client.X, Client.Y};
		return 1;
	};
	Platform::ClientToScreenHandler = [](void *, Point2D * point) {
		point->X += 40;
		point->Y += 30;
		return 1;
	};
	Platform::Mouse_CursorDisplayCount = 0;
	int const locks = Platform::Mouse_LocksTaken;
	Recorder screen;
	WWMouseClass mouse(&screen, &WindowStandIn);
	Check("ctor: surface and window", mouse.DrawSurface == &screen && mouse.Window == &WindowStandIn);
	Check("ctor: no image, hidden once, not captured", mouse.Image == nullptr && mouse.ImageFrameIndex == 0
		&& mouse.RefCount == -1 && !mouse.Captured && mouse.IsRefCountNegative());
	Check("ctor: positions zero", mouse.Unknown_14.X == 0 && mouse.Unknown_14.Y == 0 && mouse.XY1.X == 0
		&& mouse.XY1.Y == 0);
	Check("ctor: the client area confines it", Is(mouse.ConfiningRect, 40, 30, 301, 201));
	// 301 / 2 = 150 and 201 / 2 = 100 from the corner.
	Check("ctor: the hot spot at its centre", mouse.XY2.X == 190 && mouse.XY2.Y == 130);
	Check("ctor: no pictures, empty rectangles", mouse.SavedBackground == nullptr && mouse.Buffer58 == nullptr
		&& mouse.Buffer6C == nullptr && Is(mouse.SavedRect, 0, 0, 0, 0) && Is(mouse.Rect2, 0, 0, 0, 0)
		&& Is(mouse.Rect3, 0, 0, 0, 0) && Is(mouse.Rect4, 0, 0, 0, 0));
	Check("ctor: the two words", mouse.field_90 == -1 && mouse.field_94 == 0);
	Check("ctor: the active mouse", WWMouseClass::ActiveMouse == &mouse);
	Check("ctor: one lock, given back", Platform::Mouse_LocksTaken == locks + 1 && Platform::Mouse_LockDepth == 0);
	Check("ctor: the system cursor hidden once", Platform::Mouse_CursorDisplayCount == -1);

	// A negative width halves toward zero: -3 / 2 = -1, -5 / 2 = -2.
	Client = Point2D{-3, -5};
	WWMouseClass odd(&screen, nullptr);
	Check("ctor: toward zero", Is(odd.ConfiningRect, 40, 30, -3, -5) && odd.XY2.X == 39 && odd.XY2.Y == 28
		&& WWMouseClass::ActiveMouse == &odd);
	Check("ctor: hidden again", Platform::Mouse_CursorDisplayCount == -2);

	WWMouseClass::ActiveMouse = nullptr;
	Platform::ClientRectHandler = nullptr;
	Platform::ClientToScreenHandler = nullptr;
	Platform::Mouse_CursorDisplayCount = 0;
}

void TestSetCursor()
{
	Shape shape;
	SHPStruct * const image = &shape.Head;
	Recorder screen;
	WWMouseClass mouse;
	mouse.DrawSurface = &screen;
	Point2D const hot{3, 4};

	// No image: nothing.
	mouse.Image = image;
	mouse.SetCursor(&hot, nullptr, 1);
	Check("no image: nothing", mouse.Image == image && mouse.ImageFrameIndex == 0 && mouse.XY2.X == 0);

	// Not captured: only kept, no lock.
	mouse.Image = nullptr;
	int locks = Platform::Mouse_LocksTaken;
	mouse.SetCursor(&hot, image, 1);
	Check("not captured: kept", mouse.Image == image && mouse.ImageFrameIndex == 1 && mouse.XY2.X == 3
		&& mouse.XY2.Y == 4 && screen.Copies == 0 && Platform::Mouse_LocksTaken == locks);

	// Captured and shown: the old cursor erased, the new one placed. The
	// pictures are big enough to be kept.
	auto * const background = new Recorder();
	auto * const kept58 = new Recorder();
	auto * const kept6C = new Recorder();
	mouse.SavedBackground = background;
	mouse.Buffer58 = kept58;
	mouse.Buffer6C = kept6C;
	mouse.Captured = true;
	mouse.RefCount = 0;
	mouse.Image = nullptr;
	mouse.ImageFrameIndex = 0;
	mouse.XY2 = Point2D{0, 0};
	mouse.Unknown_14 = Point2D{10, 20};
	mouse.ConfiningRect = RectangleStruct{100, 200, 400, 300};
	mouse.SavedRect = RectangleStruct{1, 2, 6, 7};
	locks = Platform::Mouse_LocksTaken;
	mouse.SetCursor(&hot, image, 1);
	Check("captured: the image, frame and hot spot", mouse.Image == image && mouse.ImageFrameIndex == 1
		&& mouse.XY2.X == 3 && mouse.XY2.Y == 4);
	Check("captured: the picture put back where it was", screen.Copies == 1 && Is(screen.To, 101, 202, 6, 7)
		&& Is(screen.From, 0, 0, 6, 7) && screen.Source == background && !screen.Flag1 && screen.Flag2);
	// Frame 1 at (2, 3) moved by Unknown_14 - XY2 = (7, 16): (9, 19), 5 x 4.
	Check("captured: the new rectangle", Is(mouse.SavedRect, 9, 19, 5, 4));
	Check("captured: what it covers saved", background->Copies == 1 && Is(background->To, 0, 0, 5, 4)
		&& Is(background->From, 109, 219, 5, 4) && background->Source == &screen && !background->Flag1
		&& background->Flag2);
	Check("captured: the pictures kept", mouse.SavedBackground == background && mouse.Buffer58 == kept58
		&& mouse.Buffer6C == kept6C);
	// The setter's own lock, the erase's, the place's and the bounds'.
	Check("captured: four locks, all given back", Platform::Mouse_LocksTaken == locks + 4
		&& Platform::Mouse_LockDepth == 0);

	// Captured but hidden: kept under one lock, nothing drawn.
	mouse.RefCount = -1;
	locks = Platform::Mouse_LocksTaken;
	Point2D const other{0, 1};
	mouse.SetCursor(&other, image, 0);
	Check("hidden: kept, nothing drawn", mouse.ImageFrameIndex == 0 && mouse.XY2.X == 0 && mouse.XY2.Y == 1
		&& screen.Copies == 1 && background->Copies == 1 && Platform::Mouse_LocksTaken == locks + 1
		&& Platform::Mouse_LockDepth == 0);

	mouse.SavedBackground = nullptr;
	mouse.Buffer58 = nullptr;
	mouse.Buffer6C = nullptr;
	delete background;
	delete kept58;
	delete kept6C;
}

void TestCursorRect()
{
	Shape shape;
	WWMouseClass mouse;
	RectangleStruct rect{9, 9, 9, 9};
	int locks = Platform::Mouse_LocksTaken;
	Check("no image: empty at the origin, no lock", mouse.GetCursorRect(&rect) == &rect && Is(rect, 0, 0, 0, 0)
		&& Platform::Mouse_LocksTaken == locks);
	mouse.Image = &shape.Head;
	mouse.ImageFrameIndex = 1;
	mouse.XY2 = Point2D{1, 1};
	mouse.GetCursorRect(&rect);
	Check("frame 1 less the hot spot", Is(rect, 1, 2, 5, 4) && Platform::Mouse_LocksTaken == locks + 1
		&& Platform::Mouse_LockDepth == 0);
	// A frame out of range has empty bounds, still moved.
	mouse.ImageFrameIndex = 5;
	mouse.GetCursorRect(&rect);
	Check("no such frame: empty, moved", Is(rect, -1, -1, 0, 0));
}

} // namespace

int main()
{
	TestConstructor();
	TestSetCursor();
	TestCursorRect();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w15u_wwmouse: all passed\n");
	return 0;
}
