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

	// (?) The overlap of two inclusive boxes: when `a` and `b` share at
	// least one pixel `result` is `a` cut to `b` and the answer is true;
	// otherwise `result` is (0, 0, -1, -1) and the answer false. `result`
	// may be `a`. A member in the executable that never reads the font.
	// Named by behavior.
	static bool ClipBounds(LTRBStruct * result, LTRBStruct const * a, LTRBStruct const * b);

	// Locks `surface` for drawing: its pixels at (0, 0) (slot 23) become
	// pGraphBuffer and half its pitch (slot 29) PitchDiv2. Bounds that are
	// all zero become the whole surface, (0, 0) to (width - 1, height - 1);
	// others are cut to it (ClipBounds; bounds that miss the surface end as
	// (0, 0, -1, -1)). YRpp declares a bool; the register holds leftovers
	// (the height less one, or ClipBounds' answer), which no caller reads.
	void Lock(Surface * surface);

	// Draws one character with its top left at (`x`, `y`) of the locked
	// surface and answers where the next one goes: `x` plus the glyph's
	// width plus CharSpacing. `color` -1 draws in Color.
	//  - A tab draws nothing: the answer is the next stop, the stops being
	//    TabWidth apart counted from field_20 (where the text started).
	//  - A character the symbol table lacks is drawn as DefaultGlyph in
	//    the colour xor 0x5555; without a default glyph, and without a
	//    locked surface, nothing happens and the answer is `x`.
	//  - With field_41 set the glyph is cut to Bounds: one that misses
	//    them is not drawn (the pen still moves on).
	// A glyph is one byte of width, then FontHeight rows of GlyphRowBytes
	// bytes, the leftmost pixel in bit 7. Quirk kept: a glyph of width 0
	// still draws the first column of every row.
	int Blit(WideChar character, int x, int y, int color);

	// (?) Draws `text` from (`x`, `y`) character by character (CR and LF
	// are skipped, the rest goes through Blit in Color) and answers the
	// pen position after the last one; at most `maxChars` characters when
	// that is not 0. With `fade` not 0 only the first `fade` characters
	// are drawn, the last eight of them blended toward white (31/256 more
	// with each character, the last one 248/256), and the answer for a
	// longer text is the pen position plus the width of what was left out
	// (GetTextDimension of the rest, unwrapped). Color is as before
	// afterwards. Named by behavior.
	int PrintFaded(WideChar const * text, int x, int y, int maxChars, int fade);

	// (?) The width in pixels of `character`'s glyph (its first byte); 0
	// without a font or for a character the symbol table lacks (the
	// default glyph is not asked for). Named by behavior.
	unsigned char GetCharacterWidth(WideChar character) const;

	// (?) Makes DefaultGlyph: a block of FontHeight * Stride + 2 bytes
	// (the game's malloc, never freed here) that, when the font has a
	// glyph for 'X' (character 0x58), holds that glyph's width byte and
	// then its FontHeight rows of Stride bytes each inverted. Without that
	// glyph the block stays as allocated. Named by behavior; the font's
	// constructor calls it after loading. Without font data the executable
	// reads through a null pointer: nothing is allocated here.
	void MakeDefaultGlyph();

	// (?) Stores `value` in the flag at +0x41 and answers what it held.
	// Named after YRpp's field_41.
	bool SetField41(bool value);

	InternalData * InternalPTR = nullptr;     // +0x04
	unsigned char * DefaultGlyph = nullptr;   // +0x08  glyph used for characters the table lacks (?) YRpp: Pointer_8
	short * pGraphBuffer = nullptr;           // +0x0C  the locked surface's pixels
	int PitchDiv2 = 0;                        // +0x10  its pitch in 16-bit pixels
	int GlyphRowBytes = 0;                    // +0x18  (?) YRpp: field_18; bytes in one row of a glyph
	int LineHeight = 0;                       // +0x1C  (?) YRpp: field_1C
	int field_20 = 0;                         // +0x20  YRpp's name
	unsigned short Color = 0;                 // +0x24
	int TabWidth = 1;                         // +0x28  (?) YRpp: Unknown_28; tab stops every this many pixels
	int CharSpacing = 0;                      // +0x2C  (?) YRpp: State_2C; pixels added to every glyph's width
	LTRBStruct Bounds{};                      // +0x30
	bool field_41 = false;                    // +0x41  YRpp's name
};

// The text printer (YRpp BitText, the object at 0x89C4B8): it has no state
// the converted code reads.
class BitText
{
public:
	// Draws `text` on `surface` in `font` from (`x`, `y`): the font locks
	// the surface, notes `x` as the start of the line (SetField20), draws
	// (BitFont::PrintFaded with `maxChars` and `fade`) and unlocks; the
	// answer is the pen position afterwards, `x` without a font.
	int Print(BitFont * font, Surface * surface, WideChar const * text, int x, int y, int maxChars, int fade);

	// Draws `text` in `font` on `surface` in the box `width` by `height`
	// from (`x`, `y`), wrapped at `width` (0: no wrapping) at the last
	// space (else before the character that does not fit), each line
	// placed by `flags` (bit 0 centred, else bit 1 on the right) and
	// LineHeight below the one before; CR, LF and CR LF break lines, tabs
	// move to the font's TabWidth stops. The call ends when the finished
	// lines reach `height` (when not 0) or at the character that makes
	// `maxChars` (when not 0; that one is not drawn), the last `fade`
	// characters before it drawn moved toward white. Glyphs are drawn
	// with Blit in the font's Color, the font's line start set to `x`
	// (SetField20). False, with nothing locked, without a font or text;
	// true otherwise. YRpp's name; YRpp names the last three a8, a9 and
	// nColorAdjust.
	bool DrawText(BitFont * font, Surface * surface, WideChar const * text, int x, int y, int width, int height,
		char flags, int maxChars, int fade);

	static BitText Instance; // 0x89C4B8
};
