#pragma once

#include "core/basicstructures.h"

// A bitmap font (YRpp BitFont.h). Glyphs are looked up through a symbol
// table indexed by the 16-bit character; each glyph's first byte is its
// width in pixels. Only the fields the converted functions touch are
// declared, with their original offsets.
class BitFont
{
public:
	struct InternalData
	{
		int FontWidth;               // +0x00
		int Stride;                  // +0x04
		int FontHeight;              // +0x08
		int Lines;                   // +0x0C
		int Count;                   // +0x10
		int SymbolDataSize;          // +0x14  bytes per glyph in Bitmaps
		unsigned short * SymbolTable; // +0x18  character -> 1-based glyph number, 0 for none
		unsigned char * Bitmaps;     // +0x1C
	};

	// Measures `text` laid out with word wrap at `maxWidth` pixels (0: no
	// wrap). Tabs, CR and LF are honoured. False (and zero sizes) without a
	// font or text.
	bool GetTextDimension(WideChar const * text, int * width, int * height, int maxWidth) const;

	// Sets the drawing colour and returns the previous one. (YRpp has this
	// inline; the executable has it as a function.)
	unsigned short SetColor(unsigned short color);

	InternalData * InternalPTR = nullptr;     // +0x04
	unsigned char * DefaultGlyph = nullptr;   // +0x08  glyph used for characters the table lacks (?) YRpp: Pointer_8
	int LineHeight = 0;                       // +0x1C  (?) YRpp: field_1C
	unsigned short Color = 0;                 // +0x24
	int TabWidth = 1;                         // +0x28  (?) YRpp: Unknown_28; tab stops every this many pixels
	int CharSpacing = 0;                      // +0x2C  (?) YRpp: State_2C; pixels added to every glyph's width
};
