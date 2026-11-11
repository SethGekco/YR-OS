#pragma once

#include "core/basicstructures.h"
#include "runtime/structures.h"

class Surface;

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

	// The glyph of a character, or null without a font or for a character
	// the symbol table lacks.
	unsigned char * GetCharacterBitmap(WideChar character) const;

	// Sets the clipping bounds, or clears them with null (YRpp inlines
	// this as SetBounds; the executable's FUN_00433CA0).
	void SetBounds(LTRBStruct const * bounds);

	// Ends a Lock on the surface and forgets the locked pixels; returns
	// what the surface's Unlock did.
	bool UnLock(Surface * surface);

	// (?) The width of `text` laid out as GetTextDimension lays it out
	// with `maxWidth` (only the width is asked for; 0 without a font or
	// text). Named by behavior.
	int GetTextWidth(WideChar const * text, int maxWidth) const;

	// (?) How many characters of `text` fit on one line `maxWidth` pixels
	// wide: characters are counted while the pen stays within the width
	// (a tab moves it to the next TabWidth stop, CR and LF do not move
	// it, any other character adds its glyph's width plus CharSpacing,
	// the default glyph's for a character the table lacks); the count
	// stops early at `maxChars` (when not 0), after a CR or LF when
	// `wholeWords`, and at the end of the text. When the line overflows
	// on a character above 0x20 and `wholeWords` is set, the count goes
	// back to just after the last character that is 0x20 or below, unless
	// the line holds no such character. 0 without a font or text. Named
	// by behavior; MessageListClass::AddMessage splits its lines with it.
	int FitTextLength(WideChar const * text, int maxWidth, int maxChars, int wholeWords) const;

	// The font text is drawn with (YRpp BitFont::Instance, the pointer at
	// 0x89C4D0); null until the font file is loaded.
	static BitFont * Instance;

	// Stores `value` at +0x20 (YRpp SetField20).
	void SetField20(int value);

	// (?) Stores `value` in the flag at +0x41 and answers what it held.
	// Named after YRpp's field_41.
	bool SetField41(bool value);

	InternalData * InternalPTR = nullptr;     // +0x04
	unsigned char * DefaultGlyph = nullptr;   // +0x08  glyph used for characters the table lacks (?) YRpp: Pointer_8
	short * pGraphBuffer = nullptr;           // +0x0C  the locked surface's pixels
	int PitchDiv2 = 0;                        // +0x10  its pitch in 16-bit pixels
	int LineHeight = 0;                       // +0x1C  (?) YRpp: field_1C
	int field_20 = 0;                         // +0x20  YRpp's name
	unsigned short Color = 0;                 // +0x24
	int TabWidth = 1;                         // +0x28  (?) YRpp: Unknown_28; tab stops every this many pixels
	int CharSpacing = 0;                      // +0x2C  (?) YRpp: State_2C; pixels added to every glyph's width
	LTRBStruct Bounds{};                      // +0x30
	bool field_41 = false;                    // +0x41  YRpp's name
};
