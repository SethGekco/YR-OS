// The credits screen's lines (wave 23b, lower range). See ego/egoclass.h.
#include "ego/egoclass.h"

#include "graphics/surface.h"
#include "ui/ownerdraw.h"

#include <cwchar>

// gamemd 0x4C3C10 EgoClass::Array initializer (?)
// gamemd 0x4C3C50 EgoClass::Array exit routine (?)
DynamicVectorClass<EgoClass *> EgoClass::Array;
Surface * EgoClass::Canvas = nullptr; // 0x8A0F58
WideChar EgoClass::LineBuffer[0x140A] = {}; // 0x8A0F5C
int EgoClass::FrameDelay = 2;              // 0x820770

namespace {

int Length(WideChar const * text)
{
	int length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

} // namespace

// gamemd 0x4C3CE0 EgoClass::Scroll(int) (?)
bool EgoClass::Scroll(int pixels)
{
	Y -= pixels;    // +0x08
	return Y < -20; // signed
}

// gamemd 0x4C3D00 EgoClass::Render(bool) (?)
void EgoClass::Render(bool force)
{
	int const y = Y; // +0x08
	bool shows = false;
	if (y < DSurface::Temp->GetHeight() && y > DSurface::Temp->GetHeight() - 0x34) { // 0x887314, slot 32
		shows = true;
	} else if (y >= -16 && y <= 32) {
		shows = true;
	}
	if (!shows && !force) {
		return;
	}
	RectangleStruct rect{(Drawing::RenderWidth - 0x208) / 2, y, 0x208, Drawing::RenderHeight}; // 0x8A00A4, 0x8A00A8
	int align = 0;
	if ((Flags & 0x100) != 0) { // +0x0C
		align = 1;
	} else if ((Flags & 0x200) != 0) {
		align = 4;
	}
	if (!DSurface::IsFocused) { // 0xA8ED80
		return;
	}
	OwnerDraw::PrintTextFixedLength(0x80FFFF, nullptr, &rect, Text, Length(Text), align, 0, Canvas, 0); // 0x6211D0; wcslen 0x7CA405
}
