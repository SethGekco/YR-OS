// VERIFIES 0x704E40 (ObjectClass::DrawALinkTo)
// VERIFIES 0x7BA5E0 (XSurface::DrawLine)
//
// Wave 12a, foundation: the mind-control link, once a pending seam of
// CaptureManagerClass::DrawLinks, and the surface slot it draws with.
// Expected values by hand: the pieces' ends ((src * (32 - k) + dst * k) /
// 32, raised by 512 - 2 (k - 16)^2 leptons, the x87 arithmetic being exact
// here), their colours (c + (255 - c) * ratio / 256 a channel for the
// ratio (8k - phase) & 0x1F8 when it is 8 to 0xF8), and the pixels of the
// line. The screen points come from the converted
// TacticalClass::CoordsToClient (separately verified) on the wave 10a
// world's view, moved so the link is on screen.
#include "w10a_world.h"

#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "object/objectclass.h"
#include "platform/time.h"

#include <cstring>
#include <vector>

using namespace W10a;

namespace {

// A surface that records the dots and the lines drawn on it.
class Canvas : public Surface
{
public:
	struct Line
	{
		Point2D Start;
		Point2D End;
		unsigned Color;
	};
	struct Fill
	{
		RectangleStruct Rect;
		unsigned Color;
	};
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Fills.push_back(Fill{rect, color});
		return true;
	}
	bool DrawLine(Point2D const * start, Point2D const * end, unsigned color) override
	{
		Lines.push_back(Line{*start, *end, color});
		return true;
	}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	std::vector<Fill> Fills;
	std::vector<Line> Lines;
};

Point2D Client(CoordStruct const & coords)
{
	Point2D point;
	TacticalClass::Instance->CoordsToClient(&coords, &point);
	point.Y += DSurface::ViewBounds.Y;
	return point;
}

bool Same(Point2D const & a, Point2D const & b) { return a.X == b.X && a.Y == b.Y; }

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

unsigned char Toward(unsigned char channel, unsigned ratio)
{
	return static_cast<unsigned char>(channel + (255 - channel) * static_cast<int>(ratio) / 256);
}

// Draws the link with the clock's phase known: once more whenever the
// clock moved on to the next 16 milliseconds meanwhile. Answers the phase.
unsigned DrawKnown(Canvas & canvas, CoordStruct const & src, CoordStruct const & dst, ColorStruct color)
{
	for (;;) {
		canvas.Fills.clear();
		canvas.Lines.clear();
		unsigned const before = Platform_TimeGetTime() >> 4;
		ObjectClass::DrawALinkTo(src.X, src.Y, src.Z, dst.X, dst.Y, dst.Z, color);
		if ((Platform_TimeGetTime() >> 4) == before) {
			return before << 3;
		}
	}
}

void Test_Link()
{
	Canvas canvas;
	Surface * const savedComposite = DSurface::Composite;
	DSurface::Composite = &canvas;
	int const shifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 16;
	Drawing::GreenShiftLeft = 8;
	Drawing::BlueShiftLeft = 0;
	Drawing::RedShiftRight = Drawing::GreenShiftRight = Drawing::BlueShiftRight = 0;
	Point2D const savedPos = TacticalClass::Instance->TacticalPos;
	TacticalClass::Instance->TacticalPos = Point2D{-320, -200};

	// From 0,0,0 to 1024,0,64 (well inside the view): two dots, 32 pieces.
	CoordStruct const src{0, 0, 0};
	CoordStruct const dst{1024, 0, 64};
	ColorStruct const color{100, 40, 0};
	unsigned const phase = DrawKnown(canvas, src, dst, color);
	unsigned const pixel = 100u << 16 | 40u << 8;
	Point2D const a = Client(src);
	Point2D const b = Client(dst);
	Check("link: two dots", canvas.Fills.size() == 2);
	if (canvas.Fills.size() == 2) {
		Check("link: a 3 x 3 dot two pixels up and left of each end", Same(canvas.Fills[0].Rect, {a.X - 2, a.Y - 2, 3, 3})
			&& Same(canvas.Fills[1].Rect, {b.X - 2, b.Y - 2, 3, 3}));
		Check("link: the dots in the colour", canvas.Fills[0].Color == pixel && canvas.Fills[1].Color == pixel);
	}
	Check("link: 32 pieces", canvas.Lines.size() == 32);
	if (canvas.Lines.size() == 32) {
		CoordStruct last = src;
		bool ends = true;
		bool colours = true;
		int brighter = 0;
		for (int k = 1; k <= 32; ++k) {
			CoordStruct const next{dst.X * k / 32, 0, dst.Z * k / 32 + 512 - 2 * (k - 16) * (k - 16)};
			Canvas::Line const & line = canvas.Lines[static_cast<std::size_t>(k - 1)];
			ends = ends && Same(line.Start, Client(last)) && Same(line.End, Client(next));
			unsigned const ratio = (8u * static_cast<unsigned>(k) - phase) & 0x1F8;
			unsigned expected = pixel;
			if (ratio != 0 && ratio <= 0xF8) {
				expected = static_cast<unsigned>(Toward(100, ratio)) << 16 | static_cast<unsigned>(Toward(40, ratio)) << 8
					| Toward(0, ratio);
				++brighter;
			}
			colours = colours && line.Color == expected;
			last = next;
		}
		Check("link: each piece from the last end, raised along the arch", ends);
		Check("link: the middle end 512 leptons up", Same(canvas.Lines[15].End, Client(CoordStruct{512, 0, 32 + 512})));
		Check("link: the last end the destination", Same(canvas.Lines[31].End, b));
		// 32 of the 64 phases a cycle: 0 to 31 pieces brighter.
		Check("link: the band of brighter pieces with the clock", colours && brighter <= 31);
	}

	// From far off to the left: that dot is cut away (an all-zero
	// rectangle, still filled), the pieces off the view are left out.
	CoordStruct const far{0, 40000, 0};
	DrawKnown(canvas, far, dst, color);
	Check("off view: the far dot cut to nothing", canvas.Fills.size() == 2
		&& Same(canvas.Fills[0].Rect, {0, 0, 0, 0}) && Same(canvas.Fills[1].Rect, {b.X - 2, b.Y - 2, 3, 3}));
	Check("off view: fewer pieces, the last one still drawn", canvas.Lines.size() < 32 && !canvas.Lines.empty()
		&& Same(canvas.Lines.back().End, b));

	TacticalClass::Instance->TacticalPos = savedPos;
	Drawing::RedShiftLeft = shifts[0];
	Drawing::RedShiftRight = shifts[1];
	Drawing::GreenShiftLeft = shifts[2];
	Drawing::GreenShiftRight = shifts[3];
	Drawing::BlueShiftLeft = shifts[4];
	Drawing::BlueShiftRight = shifts[5];
	DSurface::Composite = savedComposite;
}

// XSurface::DrawLine: DrawLineEx with the whole surface as the clip.
void Test_DrawLine()
{
	unsigned char block[8 * 6];
	std::memset(block, 0, sizeof block);
	BSurface bytes(8, 6, 1, block);
	Point2D const from{1, 2};
	Point2D const to{5, 2};
	Check("draw line: true", bytes.DrawLine(&from, &to, 0x1234ABu));
	bool row = true;
	for (int x = 0; x < 8; ++x) {
		row = row && block[2 * 8 + x] == (x >= 1 && x <= 5 ? 0xAB : 0);
	}
	Check("draw line: 1..5 of row 2, the low byte", row && block[1 * 8 + 3] == 0);
	// Past the surface's edge: cut to it.
	Point2D const off{12, 4};
	Point2D const in{3, 4};
	bytes.DrawLine(&in, &off, 0x77u);
	Check("draw line: cut at the right edge", block[4 * 8 + 3] == 0x77 && block[4 * 8 + 7] == 0x77 && block[4 * 8 + 2] == 0);
}

} // namespace

int main()
{
	static World theWorld;
	Test_Link();
	Test_DrawLine();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
