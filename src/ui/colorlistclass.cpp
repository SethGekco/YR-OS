#include "ui/colorlistclass.h"

#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "graphics/surface.h"
#include "ui/shapebuttonclass.h"
#include "ui/tabbedtextprint.h"

namespace {

// The pixel of palette entry `index` in PALETTE_PAL (0x87F6C4): a byte of
// its table at 1 byte a pixel, else a word (inlined in the original).
unsigned PalettePixel(int index)
{
	ConvertClass const * const convert = ShapeButtonClass::PalettePal;
	if (convert->BytesPerPixel == 1) { // +0x04
		return static_cast<unsigned char const *>(convert->PaletteData)[index]; // +0x174
	}
	return static_cast<unsigned short const *>(convert->PaletteData)[index];
}

} // namespace

// gamemd 0x488760 ColorListClass::ColorListClass(unsigned int, int, int, int, int, TextPrintType, SHPStruct*, SHPStruct*)
ColorListClass::ColorListClass(unsigned id, int x, int y, int width, int height, unsigned flags,
	SHPStruct * upShape, SHPStruct * downShape)
	: ListClass(id, x, y, width, height, flags, upShape, downShape) // 0x557230
{
	// Colors: no storage, initialized, growing by 10 (its constructor
	// inlined); Style 1, SelectColor 0 by their initializers.
}

// gamemd 0x4887F0 ColorListClass::~ColorListClass()
// gamemd 0x488F00 ColorListClass::~ColorListClass() (deleting)
ColorListClass::~ColorListClass()
{
	Colors.Clear(); // slot 3
	// Quirk kept: the word written 0 after the clear is SelectColor.
	SelectColor = 0; // +0x190
	// The vector's destructor (its memory freed when its own) and
	// ListClass's (0x557600) follow.
}

// gamemd 0x488EE0 ColorListClass::AddItem(const wchar_t*)
int ColorListClass::AddItem(WideChar const * text)
{
	return AddItem(text, 0); // slot 51
}

// gamemd 0x488850 ColorListClass::AddItem(const wchar_t*, int)
int ColorListClass::AddItem(WideChar const * text, int color)
{
	Colors.AddItem(color); // inlined
	return ListClass::AddItem(text); // 0x5576A0
}

// gamemd 0x488910 ColorListClass::RemoveItemAt(int)
void ColorListClass::RemoveItemAt(int index)
{
	if (index == -1) {
		return;
	}
	Colors.RemoveItem(index); // inlined
	ListClass::RemoveItemAt(index); // 0x557730
}

// gamemd 0x4888B0 ColorListClass::RemoveItem(const wchar_t*)
void ColorListClass::RemoveItem(WideChar const * text)
{
	int const index = List.FindItemIndex(text); // +0x34, slot 4
	if (index == -1) {
		return;
	}
	Colors.RemoveItem(index); // inlined
	ListClass::RemoveItem(text); // 0x557800
}

// gamemd 0x488960 ColorListClass::SetSelectedStyle(int, int)
void ColorListClass::SetSelectedStyle(int style, int color)
{
	Style = style;       // +0x18C
	SelectColor = color; // +0x190
}

// gamemd 0x488980 ColorListClass::DrawEntry(int, int, int, int, bool)
void ColorListClass::DrawEntry(int index, int x, int y, int width, bool selected)
{
	Surface * const surface = DSurface::Temp; // 0x887314
	ColorScheme * const * const schemes = ColorScheme::Array.Items; // 0xB054D4
	// The text in `scheme` with `style`: Tabbed_Text_Print_Wide over the
	// surface's whole rectangle (slot 30) at (x, y), `width` wide, with the
	// tab stops. The item is not checked against the count.
	auto print = [&](ColorScheme * scheme, unsigned style) {
		Point2D const where = {x, y};
		RectangleStruct whole;
		Point2D printed;
		Tabbed_Text_Print_Wide(&printed, List.Items[index], surface, surface->GetRect(&whole), &where, scheme, 0, style,
			static_cast<unsigned>(width), Tabs); // 0x4A6500; +0x38, +0x2C, +0x30
	};
	// The line's own scheme, read only where the original reads it.
	auto own = [&]() { return schemes[Colors.Items[index]]; }; // +0x178
	if (!selected) {
		print(own(), TextFlags);
		return;
	}
	int const select = SelectColor != 0 ? SelectColor : index; // +0x190
	bool const shadowed = (TextFlags & 6) != 0;
	switch (Style) { // +0x18C, the jump table at 0x488EC0
	case 0:
		print(own(), TextFlags);
		break;
	case 1:
		print(schemes[select], shadowed ? TextFlags | 0x2000 : TextFlags);
		break;
	case 2: {
		unsigned const color = PalettePixel(schemes[select]->unknown_314);
		// The last two words are the far corner less 2, though the slot
		// takes a RectangleStruct (quirk kept).
		RectangleStruct const box = {x, y, x + width - 2, LineHeight + y - 2}; // +0x4C
		surface->DrawRect(&box, color); // slot 22
		print(own(), TextFlags);
		break;
	}
	case 3: {
		unsigned const color = PalettePixel(schemes[select]->unknown_314);
		if (shadowed) {
			surface->FillRect(RectangleStruct{x, y, width, LineHeight}, color); // slot 5
			print(own(), TextFlags | 0x2000);
		} else {
			surface->FillRect(RectangleStruct{x, y, width - 1, LineHeight - 1}, color);
			print(own(), TextFlags);
		}
		break;
	}
	case 4: {
		unsigned const color = PalettePixel(own()->unknown_314);
		surface->FillRect(RectangleStruct{x, y, width, LineHeight}, color);
		break;
	}
	default:
		break;
	}
}
