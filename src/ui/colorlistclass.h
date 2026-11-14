#pragma once

#include "runtime/vectorclass.h"
#include "ui/listclass.h"

// A list whose lines each have their own colour scheme (YRpp
// ColorListClass.h), 0x194 bytes: a ListClass followed by the scheme index
// of every line and how the selected line is shown. Vtable 0x7E5054,
// ListClass's 51 slots and two of its own.
class ColorListClass : public ListClass
{
public:
	// ListClass's constructor; no colours, Style 1 and SelectColor 0.
	ColorListClass(unsigned id, int x, int y, int width, int height, unsigned flags, SHPStruct * upShape,
		SHPStruct * downShape);
	// The colours cleared and their memory freed (SelectColor zeroed on the
	// way, quirk kept), then ListClass's destructor.
	~ColorListClass() override;

	// Slot 34 (+0x88): slot 51 with colour 0.
	int AddItem(WideChar const * text) override;
	// Slot 42 (+0xA8): for any index but -1 the colour at `index` goes (when
	// there is one) and ListClass's RemoveItemAt follows. (-1: nothing at
	// all.)
	void RemoveItemAt(int index) override;
	// Slot 43 (+0xAC): the line that is `text` (searched with the list's
	// own FindItemIndex, slot 4): its colour goes (when there is one) and
	// ListClass's RemoveItem follows; a text not in the list changes
	// nothing. ListClass's RemoveItem removes through slot 42 (this class's
	// RemoveItemAt), so the colour then at that index goes too: the next
	// line's (quirk kept).
	void RemoveItem(WideChar const * text) override;
	// Slot 50 (+0xC8): an unselected line is printed in its own scheme
	// (Colors) with the list's style. A selected one by Style:
	//   0: as unselected;
	//   1: in the select scheme, the style with 0x2000 when it has 0x2 or
	//      0x4;
	//   2: a rectangle (DrawRect, slot 22) in the select scheme's +0x314
	//      shade at (x, y) with (x + width - 2, y + LineHeight - 2) as its
	//      last two words, then as unselected;
	//   3: a bar (FillRect, slot 5) in that shade, `width` by LineHeight
	//      when the style has 0x2 or 0x4 (the text then in style | 0x2000),
	//      one less each way when not; then the text in its own scheme;
	//   4: only the bar, `width` by LineHeight, in the line's own scheme's
	//      shade: no text;
	//   anything else: nothing.
	// The select scheme is SelectColor, or (quirk kept) the line's INDEX
	// when SelectColor is 0. The text goes through Tabbed_Text_Print_Wide
	// on DSurface::Temp over its whole rectangle, with the tab stops.
	void DrawEntry(int index, int x, int y, int width, bool selected) override;

	// Slot 51 (+0xCC): appends `color` (the scheme index of the line; not
	// when the vector cannot grow) and then `text` (ListClass::AddItem,
	// whose answer this is).
	virtual int AddItem(WideChar const * text, int color);
	// Slot 52 (+0xD0): how the selected line is shown (Style) and its
	// scheme.
	virtual void SetSelectedStyle(int style, int color);

	DynamicVectorClass<int> Colors; // +0x174  YRpp: DynamicVectorClass<DWORD>; scheme indexes (ColorScheme::Array)
	int Style = 1;                  // +0x18C  YRpp: Style
	int SelectColor = 0;            // +0x190  YRpp: SelectColor
};
