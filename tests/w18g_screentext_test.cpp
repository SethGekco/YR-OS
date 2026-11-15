// The view's end-game graphic or screen text (wave 18g) and the tactical
// code's Point2D difference in place. Expected values by hand from the
// disassembly: in the view {10, 20, 300, 201} a 61 x 40 shape goes to
// ((300 - 61) / 2, (201 - 40) / 2) = (119, 80) of the clip, the pixel
// (129, 100); "HI" in the one-column font of tests/w15a_textspy.h is 2 x 8
// and goes to ((300 - 2) / 2 + 10, (201 - 8) / 2 + 20) = (159, 116). White
// packed 5-5-5 (shifts right 3, left 10 / 5 / 0) is 0x7FFF.
// VERIFIES 0x6D4E20
// VERIFIES 0x6DC4C0
#include "w12u_shapespy.h"
#include "w15a_textspy.h"

#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// Screens that say they are DirectDraw surfaces (slot 33): one whose
// locks point at the pixel asked for (the shape), one the text is read
// back from.
struct ShapeScreen : BSurface
{
	ShapeScreen() : BSurface(400, 300) {}
	bool IsDSurface() const override { return true; }
};

struct TextScreen : W15aText::Page
{
	TextScreen() : Page(400, 300) {}
	bool IsDSurface() const override { return true; }
};

// The pixel a run started at on `screen`.
Point2D PixelOf(ShapeSpy::Run const & run, ShapeScreen & screen)
{
	long const offset = static_cast<unsigned char *>(run.Dst) - static_cast<unsigned char *>(screen.Buffer.Block);
	int const pitch = screen.GetPitch();
	return Point2D{static_cast<int>(offset % pitch) / 2, static_cast<int>(offset / pitch)};
}

void TestScreenText(TacticalClass & tactical)
{
	RectangleStruct const savedView = DSurface::ViewBounds;
	Surface * const savedComposite = DSurface::Composite;
	ZBuffer * const savedDepth = ZBuffer::Instance;
	ABuffer * const savedAlpha = ABuffer::Instance;
	int const shifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::BlueShiftLeft,
		Drawing::BlueShiftRight, Drawing::GreenShiftLeft, Drawing::GreenShiftRight};
	DSurface::ViewBounds = RectangleStruct{10, 20, 300, 201};
	ZBuffer::Instance = nullptr;
	ABuffer::Instance = nullptr;
	Drawing::RedShiftRight = 3;
	Drawing::RedShiftLeft = 10;
	Drawing::GreenShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::BlueShiftRight = 3;
	Drawing::BlueShiftLeft = 0;

	W15aText::Font font;
	ShapeSpy::Palette palette;
	ShapeSpy::Sprite sprite(61, 40, 3, 2);
	ShapeScreen shapeScreen;
	TextScreen textScreen;
	W15aText::Page plain(400, 300);
	ShapeSpy::Runs().clear();
	WideChar const text[] = u"HI";
	WideChar const empty[1] = {0};

	auto fresh = [&]() {
		ShapeSpy::Runs().clear();
		textScreen.Clear();
		plain.Clear();
		font.Instance.field_41 = false;
		font.Instance.Color = 0;
		font.Instance.Bounds = LTRBStruct{};
	};

	// Nothing drawn: Armageddon mode; no text and no frame; a Composite
	// that is no DirectDraw surface.
	FileSystem::GRFXTXT_SHP = sprite.Get();
	FileSystem::GRFXTXT_Convert = palette.Get();
	DSurface::Composite = &textScreen;
	tactical.EndGameGraphicsFrame = 1;
	Unsorted::ArmageddonMode = true;
	fresh();
	tactical.DrawScreenText(text);
	Unsorted::ArmageddonMode = false;
	Check("Armageddon: nothing drawn", ShapeSpy::Runs().empty() && textScreen.Empty() && !font.Instance.field_41);
	tactical.EndGameGraphicsFrame = -1;
	fresh();
	tactical.DrawScreenText(nullptr);
	tactical.DrawScreenText(empty);
	Check("no text, no frame: nothing drawn", ShapeSpy::Runs().empty() && textScreen.Empty() && !font.Instance.field_41);
	DSurface::Composite = &plain;
	tactical.EndGameGraphicsFrame = 1;
	fresh();
	tactical.DrawScreenText(text);
	Check("not a DirectDraw surface: nothing drawn", ShapeSpy::Runs().empty() && plain.Empty()
		&& !font.Instance.field_41);

	// A frame GRFXTXT.SHP has: drawn centred, and the text not printed.
	DSurface::Composite = &shapeScreen;
	tactical.EndGameGraphicsFrame = 2;
	fresh();
	tactical.DrawScreenText(text);
	{
		auto const & runs = ShapeSpy::Runs();
		int frame = -1;
		int column = -1;
		bool const one = runs.size() == 1;
		Point2D const pixel = one ? PixelOf(runs[0], shapeScreen) : Point2D{};
		Check("frame: one run of frame 2, at (129, 100)", one && sprite.Owns(runs[0].Src, frame, column) && frame == 2
			&& column == 0 && runs[0].Length == 2 && pixel.X == 129 && pixel.Y == 100);
		Check("frame: plain, brightness 1000", one && runs[0].Owner == &palette && runs[0].Entry == palette.EntryFor(0)
			&& runs[0].Brightness == 1000);
		Check("frame: the text not printed", !font.Instance.field_41 && font.Instance.Color == 0);
	}
	// The frame without any text too.
	fresh();
	tactical.DrawScreenText(nullptr);
	Check("frame, no text: drawn", ShapeSpy::Runs().size() == 1);

	// The text instead: a frame past the shape's, no drawer, no frame.
	DSurface::Composite = &textScreen;
	auto printed = [&](char const * what) {
		Check(what, ShapeSpy::Runs().empty() && textScreen.Text(159, 116) == u"HI" && textScreen.Ink(159, 116) == 0x7FFF
			&& textScreen.Column(158, 116) == 0 && font.Instance.field_41 && font.Instance.Color == 0x7FFF
			&& font.Instance.Bounds.Left == 10 && font.Instance.Bounds.Top == 20 && font.Instance.Bounds.Right == 310
			&& font.Instance.Bounds.Bottom == 221);
	};
	tactical.EndGameGraphicsFrame = 3;
	fresh();
	tactical.DrawScreenText(text);
	printed("text: a frame the shape lacks, centred, white, clipped to the view");
	tactical.EndGameGraphicsFrame = 1;
	FileSystem::GRFXTXT_Convert = nullptr;
	fresh();
	tactical.DrawScreenText(text);
	printed("text: no drawer");
	FileSystem::GRFXTXT_Convert = palette.Get();
	FileSystem::GRFXTXT_SHP = nullptr;
	fresh();
	tactical.DrawScreenText(text);
	printed("text: no shape");
	FileSystem::GRFXTXT_SHP = sprite.Get();
	tactical.EndGameGraphicsFrame = -1;
	fresh();
	tactical.DrawScreenText(text);
	printed("text: no frame");
	// A frame the shape lacks and no text: nothing.
	tactical.EndGameGraphicsFrame = 3;
	fresh();
	tactical.DrawScreenText(empty);
	Check("a frame the shape lacks, no text: nothing", ShapeSpy::Runs().empty() && textScreen.Empty()
		&& !font.Instance.field_41);

	ShapeSpy::Runs().clear();
	FileSystem::GRFXTXT_SHP = nullptr;
	FileSystem::GRFXTXT_Convert = nullptr;
	tactical.EndGameGraphicsFrame = -1;
	DSurface::ViewBounds = savedView;
	DSurface::Composite = savedComposite;
	ZBuffer::Instance = savedDepth;
	ABuffer::Instance = savedAlpha;
	Drawing::RedShiftLeft = shifts[0];
	Drawing::RedShiftRight = shifts[1];
	Drawing::BlueShiftLeft = shifts[2];
	Drawing::BlueShiftRight = shifts[3];
	Drawing::GreenShiftLeft = shifts[4];
	Drawing::GreenShiftRight = shifts[5];
}

void TestDifference()
{
	Point2D point{5, -3};
	Point2D & answer = point -= Point2D{8, -10};
	Check("Point2D -=: in place, answering the left", point.X == -3 && point.Y == 7 && &answer == &point);
}

} // namespace

int main()
{
	static TacticalClass tactical{};
	TestScreenText(tactical);
	TestDifference();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
