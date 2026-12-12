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
		int ValidSymbolCount;        // +0x20  the characters the table maps
	};

	// A font with no data and the fields at their defaults (the tests'
	// fonts; not the executable's).
	BitFont() = default;

	// The font of `fileName`: Color 0x7FFF, the second colour 0x3555,
	// TabWidth 0x40, Bool_40 and field_41 set, GlyphRowBytes, LineHeight
	// and CharSpacing 1, no bounds (0, 0, 0, 0), then LoadFont's work in
	// line (the data's Stride and Lines, the default glyph). Without data
	// the defaults are stored again (the same values; an inlined
	// constructor, quirk kept).
	explicit BitFont(char const * fileName);

	// Slot 0 (the vtable 0x7E3A78 has nothing else): frees the default
	// glyph (the game's free; MakeDefaultGlyph mallocs it) and the font
	// data as FreeInternalData does (the symbol table, the glyphs and the
	// block, operator delete each). A font's data must therefore be its
	// own, made as LoadInternalData makes it (the tests' fonts use
	// tests/w15a_ownedfont.h).
	virtual ~BitFont();

	BitFont(BitFont const &) = delete;
	BitFont & operator=(BitFont const &) = delete;

	// Reads a font file into new font data (YRpp's __fastcall, the name in
	// ECX); null when the file is missing, cannot be opened or read, or is
	// neither kind. Two kinds, told by the first word:
	//  - "fonT" (0x546E6F66): a 0x1C-byte header (the word, then FontWidth,
	//    Stride, FontHeight, Lines, Count, SymbolDataSize), the 0x10000
	//    words of the symbol table, then Count glyphs of SymbolDataSize
	//    bytes;
	//  - "FoNt" (0x744E6F46): a 0x24-byte header (the word, FontWidth,
	//    Stride, FontHeight, Lines, the number of ranges, SymbolDataSize,
	//    where the ranges are, where the glyphs are); each range of three
	//    words (first glyph, first and last character) numbers its
	//    characters from the glyph's number plus 1 on (16 bits, not checked
	//    against the table's size) and Count is how many characters the
	//    ranges hold.
	// ValidSymbolCount counts the table's non-zero entries. Everything is
	// freed again on a failure (the file is closed either way).
	static InternalData * LoadInternalData(char const * fileName);

	// (?) Frees font data as LoadInternalData made it: the symbol table,
	// the glyphs, the block. Named by behavior; the name is in ECX.
	static void FreeInternalData(InternalData * data);

	// (?) Loads the font from `fileName` (LoadInternalData) into
	// InternalPTR; with data, GlyphRowBytes and LineHeight are its Stride
	// and Lines and the default glyph is made (MakeDefaultGlyph): true.
	// False, InternalPTR null, otherwise. Data held before is not freed.
	// Named by behavior.
	bool LoadFont(char const * fileName);

	// (?) GetTextWidth with CharSpacing 2 while Bool_40 is set; CharSpacing
	// is 1 afterwards then, whatever it was (quirk kept). Named by
	// behavior.
	int GetSpacedTextWidth(WideChar const * text, int maxWidth);

	// (?) GetTextDimension likewise, with its answer. Named by behavior.
	bool GetSpacedTextDimension(WideChar const * text, int * width, int * height, int maxWidth);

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

	// (?) Stores `color` as DefaultColor2 and answers Color (quirk: not
	// what DefaultColor2 held). No caller in the executable.
	unsigned short SetDefaultColor2(unsigned short color);

	// (?) Stores `value` in Bool_40 and answers what it held. No caller.
	bool SetBool40(bool value);

	// (?) Stores `width` as TabWidth and answers what it held. No caller.
	int SetTabWidth(int width);

	// (?) Flips the bits of 0x5555 in the word at `color` (when there is
	// one) and answers DefaultGlyph. No caller in the executable.
	unsigned char * ToggleColor(unsigned short * color) const;

	// (?) With font data: LineHeight one more and the width byte of the
	// space's glyph one more. A font without a space glyph makes the
	// executable increment the byte at address 0. No caller.
	void WidenSpace();

	// (?) With font data: LineHeight one more and, when the font has a
	// glyph for U+3000 (the ideographic space), its width byte set to twice
	// the space's (the font's FontWidth without a space glyph). No caller.
	void SetWideSpace();

	// (?) The defaults the constructor stores (twice when the file gives
	// no data): no data, glyph or pixels, Color 0x7FFF, DefaultColor2
	// 0x3555, TabWidth 0x40, both flags set, glyph rows and lines 1, the
	// line start 0, empty Bounds, CharSpacing 1. PitchDiv2 is not touched.
	// No caller besides the constructor, which has it in line.
	void SetDefaults();

	InternalData * InternalPTR = nullptr;     // +0x04
	unsigned char * DefaultGlyph = nullptr;   // +0x08  glyph used for characters the table lacks (?) YRpp: Pointer_8
	short * pGraphBuffer = nullptr;           // +0x0C  the locked surface's pixels
	int PitchDiv2 = 0;                        // +0x10  its pitch in 16-bit pixels
	int unknown_14 = 0;                       // +0x14  (?) nothing converted reads it
	int GlyphRowBytes = 0;                    // +0x18  (?) YRpp: field_18; bytes in one row of a glyph
	int LineHeight = 0;                       // +0x1C  (?) YRpp: field_1C
	int field_20 = 0;                         // +0x20  YRpp's name
	unsigned short Color = 0;                 // +0x24
	unsigned short DefaultColor2 = 0;         // +0x26  YRpp's name
	int TabWidth = 1;                         // +0x28  (?) YRpp: Unknown_28; tab stops every this many pixels
	int CharSpacing = 0;                      // +0x2C  (?) YRpp: State_2C; pixels added to every glyph's width
	LTRBStruct Bounds{};                      // +0x30
	bool Bool_40 = false;                     // +0x40  YRpp's name; the spaced measures widen the spacing to 2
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

	// What the executable's constructor does (the printer is an object
	// here, made with the program; the executable news it once at start-up,
	// 0x52BA60): its vtable (0x7E3A80) aside, the game font made from
	// GAME.FNT (0x818B98; BitFont(char const *)) into BitFont::Instance,
	// null when the allocation fails (only in the executable). A font held
	// before is not freed.
	static void Construct();

	// (?) What the executable's deleting destructor does (slot 0 of the
	// vtable 0x7E3A80): the vtable stored back, the game font
	// (BitFont::Instance) deleted when there is one (its slot 0 with 1) and
	// BitFont::Instance nulled when it still holds that font (BitFont's
	// destructor leaves it alone, so always); then, with bit 0 of `flags`, the
	// printer itself freed (operator delete). The answer is `this`. The
	// plain destructor (0x434B10, nothing calls it) has the same body
	// without the free (Destroy(0)). No caller in the executable: the
	// printer made at start-up is never deleted. Named by behavior.
	BitText * Destroy(unsigned flags);

	// (?) Draws the one `character` in `font` on `surface` at (`x`, `y`):
	// the font locks the surface, notes `x` as the line start, blits the
	// glyph in its own colour (-1) and unlocks; the answer is the pen
	// position afterwards, `x` without a font. No caller in the executable.
	int PrintChar(BitFont * font, Surface * surface, WideChar character, int x, int y);

	// (?) Print without a fade, made bold when the font's Bool_40 is set:
	// then CharSpacing 2, the text drawn at `x` and again at `x` + 1 (each
	// in its own lock), and CharSpacing 1 after (not what it held). The
	// answer is the pen position after the last pass, 0 without a font.
	// No caller in the executable.
	int PrintBold(BitFont * font, Surface * surface, WideChar const * text, int x, int y, int maxChars);

	// (?) DrawText with a shadow: the font's line start set to `x`, the
	// text drawn in DefaultColor2 at (`x` + 1, `y` + 1), then in the colour
	// the font had at (`x`, `y`). The answer is the second DrawText's,
	// false without a font. No caller in the executable.
	bool DrawTextShadowed(BitFont * font, Surface * surface, WideChar const * text, int x, int y, int width,
		int height, char flags, int maxChars, int fade);

	// (?) DrawText made bold as PrintBold makes Print: the line start set to
	// `x` first; with Bool_40 the text drawn at `x` and at `x` + 1 with
	// CharSpacing 2, then CharSpacing 1. The answer is the last DrawText's,
	// false without a font. No caller in the executable.
	bool DrawTextBold(BitFont * font, Surface * surface, WideChar const * text, int x, int y, int width, int height,
		char flags, int maxChars, int fade);

	// (?) The game font made from GAME.FNT into BitFont::Instance (null
	// when the allocation fails, only in the executable), as Construct.
	// No caller in the executable.
	static void MakeFont();

	// (?) BitFont::Instance deleted when there is one (its slot 0 with 1)
	// and nulled when it still holds that font. No caller.
	static void FreeFont();

	// (?) `font` deleted when there is one and BitFont::Instance nulled
	// when it held `font`. No caller in the executable.
	static void FreeFont(BitFont * font);

	static BitText Instance; // 0x89C4B8
};
