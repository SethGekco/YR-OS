#include "pending/seams_surface.h"

#include "bitfont/bitfont.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "graphics/readpcx.h"
#include "runtime/wstring.h"

#include <new>

namespace Seam {

// BitText::DrawText(BitFont *, Surface *, wchar_t const *, int, int, int, int, char, int, int)
// (0x434CD0, converted in wave 13b; its answer is a bool in AL)
int BitText_DrawText(BitText * self, BitFont * font, Surface * surface, WideChar const * text, int x, int y,
	int width, int height, char flags, int unknown9, int colorAdjust)
{
	return self->DrawText(font, surface, text, x, y, width, height, flags, unknown9, colorAdjust) ? 1 : 0;
}

// Wstring::operator+(char const *) const (0x7B4DA0, converted in wave 13b)
Wstring * Wstring_Plus(Wstring const * self, Wstring * result, char const * text)
{
	return new (result) Wstring(self->operator+(text));
}

// Read_PCX_File(CCFileClass *, void *, void *, int) (0x630310, converted in
// wave 13b)
Surface * Read_PCX_File(CCFileClass * file, void * palette, void * buffer, int size)
{
	return ::Read_PCX_File(file, palette, buffer, size);
}

// Draw_Box(RectangleStruct const *, int, bool) (0x4A5A50, converted in
// wave 13b)
void Draw_Box(RectangleStruct const * rect, int style, bool filled)
{
	::Draw_Box(rect, style, filled);
}

// DisplayClass::GetToolTip(unsigned int) (0x6D1800, converted in wave 13b)
WideChar const * DisplayClass_GetToolTip(DisplayClass * self, unsigned id)
{
	return self->GetToolTip(id);
}

} // namespace Seam
