// VERIFIES 0x4C3C10
// VERIFIES 0x4C3D00
//
// Wave 23b, lower range: the credits screen's lines. The initializer of
// EgoClass::Array (0x4C3C10: an empty DynamicVectorClass, no storage,
// Count 0, Capacity 0, IsInitialized, not allocated, a growth step of 10;
// read first thing in main) and EgoClass::Render (0x4C3D00). Expected
// values by hand from the disassembly.
//
// Render is seen through the font it prints with: BitFont::Instance takes
// the colour (0x80FFFF as a pixel of the 5-6-5 format set here: 0xFFF0)
// and the band's bounds (OwnerDraw::PrintTextFixedLength 0x6211D0,
// verified in tests/w13s_ownerdraw_test.cpp). The texts are empty (the
// glyphless test font), so the alignment chosen by the flags is not seen.
#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "ego/egoclass.h"
#include "graphics/surface.h"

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

void TestInitializer()
{
	DynamicVectorClass<EgoClass *> const & array = EgoClass::Array;
	Check("array: empty, initialized, not allocated, growth 10", array.Items == nullptr && array.Capacity == 0
		&& array.IsInitialized && !array.IsAllocated && array.Count == 0 && array.CapacityIncrement == 10);
	Check("canvas: none", EgoClass::Canvas == nullptr);
}

void TestRender()
{
	BSurface temp(64, 400); // the bottom band: Y from 349 to 399
	BSurface canvas(640, 600);
	BitFont font;
	DSurface::Temp = &temp;
	EgoClass::Canvas = &canvas;
	BitFont::Instance = &font;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 100;
	DSurface::IsFocused = true;
	// The 5-6-5 pixel format's shifts.
	Drawing::RedShiftRight = 3;
	Drawing::RedShiftLeft = 11;
	Drawing::GreenShiftRight = 2;
	Drawing::GreenShiftLeft = 5;
	Drawing::BlueShiftRight = 3;
	Drawing::BlueShiftLeft = 0;

	EgoClass line;
	line.Text = const_cast<WideChar *>(u"");
	auto const drawnAt = [&](int y, bool force) {
		font.Color = 0;
		font.Bounds = LTRBStruct{};
		line.Y = y;
		line.Render(force);
		return font.Color != 0;
	};
	// The band: (640 - 520) / 2 = 60 across, 0x208 wide, from Y down 100.
	Check("bottom band: drawn", drawnAt(350, false) && font.Color == 0xFFF0);
	Check("bottom band: the bounds", font.Bounds.Left == 60 && font.Bounds.Top == 350 && font.Bounds.Right == 580
		&& font.Bounds.Bottom == 450);
	Check("bottom band: 399 drawn", drawnAt(399, false));
	Check("bottom band: 400 (the height) not", !drawnAt(400, false));
	Check("bottom band: 348 (height - 0x34) not", !drawnAt(348, false));
	Check("top band: -16 and 32 drawn", drawnAt(-16, false) && drawnAt(32, false) && font.Bounds.Top == 32);
	Check("top band: -17 and 33 not", !drawnAt(-17, false) && !drawnAt(33, false));
	Check("between: forced", drawnAt(200, true) && font.Bounds.Top == 200);
	line.Flags = 0x100;
	Check("centred: drawn alike", drawnAt(0, false) && font.Bounds.Left == 60);
	line.Flags = 0x200;
	Check("right: drawn alike", drawnAt(0, false));
	// An odd width: (641 - 520) / 2 = 60 (toward zero).
	Drawing::RenderWidth = 641;
	Check("odd width", drawnAt(0, false) && font.Bounds.Left == 60);
	// Without the focus: nothing, even forced.
	DSurface::IsFocused = false;
	Check("no focus: nothing", !drawnAt(0, true));

	DSurface::IsFocused = true;
	BitFont::Instance = nullptr;
	EgoClass::Canvas = nullptr;
	DSurface::Temp = nullptr;
	line.Text = nullptr;
}

} // namespace

int main()
{
	TestInitializer();
	TestRender();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w23l_ego: all passed\n");
	return 0;
}
