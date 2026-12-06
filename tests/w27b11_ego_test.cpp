// EgoClass::Blit (wave 27b, batch 11): a credits line's band copied onto
// DSurface::Temp. Expected values by hand from the disassembly
// (0x4C3DD0): BitFont::GetTextWidth (0x433ED0) of the text and 0 on
// Drawing::GetFont's font (ECX the line's Flags, not read), the answer
// dropped; then DSurface::Temp's (0x887314) slot 2 (+0x08, CopyFromPart)
// with one rectangle on the stack, {0, Y (+0x08), RenderWidth (0x8A00A4),
// 0x12}, as both the target and the source rectangle, `source`, 0 and 1.
// VERIFIES 0x4C3DD0
#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "ego/egoclass.h"
#include "graphics/surface.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct Copy
{
	RectangleStruct To;
	RectangleStruct From;
	bool SameRect;
	Surface * Source;
	bool First;
	bool Second;
};

struct CopyRecorder : BSurface
{
	CopyRecorder() : BSurface(8, 8) {}
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool first,
		bool second) override
	{
		Copies.push_back(Copy{*toRect, *fromRect, toRect == fromRect, source, first, second});
		return true;
	}
	std::vector<Copy> Copies;
};

bool Is(RectangleStruct const & r, int x, int y, int w, int h)
{
	return r.X == x && r.Y == y && r.Width == w && r.Height == h;
}

} // namespace

int main()
{
	CopyRecorder temp;
	BSurface source(4, 4);
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &temp;
	BitFont font; // no font data: the width it is asked is 0
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	int const savedWidth = Drawing::RenderWidth;
	Drawing::RenderWidth = 800;

	WideChar const text[] = u"Westwood";
	EgoClass line(7, 123, text, 0x100);
	line.Blit(&source);
	Check("blit: one copy", temp.Copies.size() == 1);
	if (temp.Copies.size() == 1) {
		Copy const & copy = temp.Copies[0];
		Check("blit: the band, x 0, the line's Y, the render width, 18 high", Is(copy.To, 0, 123, 800, 0x12));
		Check("blit: one rectangle for both", copy.SameRect && Is(copy.From, 0, 123, 800, 0x12));
		Check("blit: from the source", copy.Source == &source);
		Check("blit: false, then true", !copy.First && copy.Second);
	}
	line.Y = -40;
	Drawing::RenderWidth = 640;
	line.Blit(nullptr);
	Check("blit: a line above the screen, no source", temp.Copies.size() == 2
		&& Is(temp.Copies[1].To, 0, -40, 640, 0x12) && temp.Copies[1].Source == nullptr);

	Drawing::RenderWidth = savedWidth;
	BitFont::Instance = savedFont;
	DSurface::Temp = savedTemp;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
