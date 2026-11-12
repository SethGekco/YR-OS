#include "pending/seams_surface.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x434CD0 BitText::DrawText(BitFont *, Surface *, wchar_t const *, int, int, int, int, char, int, int)
int BitText_DrawText(BitText * self, BitFont * font, Surface * surface, WideChar const * text, int x, int y,
	int width, int height, char flags, int unknown9, int colorAdjust)
{
	return Pending::Call<int>(0x434CD0, self, font, surface, text, x, y, width, height, flags, unknown9, colorAdjust);
}

// pending 0x7B4DA0 Wstring::operator+(char const *) const
Wstring * Wstring_Plus(Wstring const * self, Wstring * result, char const * text)
{
	return Pending::Call<Wstring *>(0x7B4DA0, self, result, text);
}

// pending 0x630310 Read_PCX_File(CCFileClass *, void *, void *, int)
Surface * Read_PCX_File(CCFileClass * file, void * palette, void * buffer, int size)
{
	return Pending::Call<Surface *>(0x630310, file, palette, buffer, size);
}

// pending 0x4A5A50 Draw_Box(RectangleStruct const *, int, bool) (?)
void Draw_Box(RectangleStruct const * rect, int style, bool filled)
{
	Pending::Call<void>(0x4A5A50, rect, style, filled);
}

// pending 0x6D1800 DisplayClass::GetToolTip(unsigned int)
WideChar const * DisplayClass_GetToolTip(DisplayClass * self, unsigned id)
{
	return Pending::Call<WideChar const *>(0x6D1800, self, id);
}

} // namespace Seam
