#pragma once

#include "convert/bytepalette.h"
#include "core/basicstructures.h"

class ConvertClass;
class Surface;
struct SHPStruct;

// The main menu's shape font (RTTI MSFont; YRpp has none of it, so the
// field and slot names are chosen by behavior): the glyphs of FULLFNT3.SHP,
// three frames a character from '!' on (frame 3n + 2 measures character
// '!' + n), drawn through a palette of their own (vtable 0x7EEC64, 0x20
// bytes). The fonts alive are counted; only the first loads anything, and
// only the last one's destruction frees.
//
// Characters go through the Win32 ANSI-to-OEM conversion (CharToOemBuffA,
// the import at 0x7E14FC) before they are looked up; see OemOf in the
// source for this port's reading of it.
class Wstring;

class MSFont
{
public:
	// Counts the font in; the first font loads the shape and the palette
	// (SIDEFNT3.PAL when `sidebar`, else FULLFNT3.PAL).
	explicit MSFont(bool sidebar);

	// Slot 0 (deleting 0x5D3450, plain 0x5D2E30): counts the font out;
	// the last one clears Slots and frees the convert and (when it was
	// read from disk) the shape.
	virtual ~MSFont();

	// Slot 1 (+0x04): the advance of the character whose low byte is that
	// of `character`: 8 for a space, nothing for the control characters,
	// else the measuring frame's width and one. (Only the low byte is
	// read: the callers push the 16-bit character in a register whose
	// upper half they never cleared.)
	virtual int GetCharWidth(WideChar character);

	// Slot 2 (+0x08): the widest line of `text` (lines end at '\n'); 0 for
	// null.
	virtual int GetTextWidth(WideChar const * text);

	// Slot 3 (+0x0C): `text` on `surface` from (`x`, `y`): each character
	// above the space drawn as frame 3n + `frameOffset` at the pen less the
	// measuring frame's left edge; a '\n' moves down by Height and back to
	// `x`; every other character advances the pen by GetCharWidth (slot 1).
	// Quirk: an OEM byte from 0x80 on is taken as signed here, which gives
	// a negative frame number and draws nothing.
	virtual void Print(Surface * surface, WideChar const * text, int x, int y, int frameOffset);

	// Slot 4 (+0x10): the single character `character` (above the space
	// after conversion) on `surface` at (`x`, `y`) as Print draws one.
	// `unused` is not read.
	virtual void DrawChar(Surface * surface, char character, int x, int y, int frameOffset, int unused);

	// (?) The size of `text` into `result` (0x5D30C0, a thiscall of two
	// words), answered: at (0, 0), as wide as its widest line (the widths
	// of its characters, slot 1, up to a line break) plus Width, as high as
	// Height and Height more for each line break. All zero for a null or
	// empty text. Named by behavior.
	RectangleStruct * GetTextRect(WideChar const * text, RectangleStruct * result);

	int Width = 0;                    // +0x04  the shape's width
	int Height = 0;                   // +0x08  the shape's height; the line advance
	unsigned char Red = 0;            // +0x0C  palette entry 68, scaled to 8 bits
	unsigned char Green = 0;          // +0x0D
	unsigned char Blue = 0;           // +0x0E
	int Color = 0;                    // +0x10  entry 68 packed with the Drawing shifts
	SHPStruct * Shape = nullptr;      // +0x14
	ConvertClass * Convert = nullptr; // +0x18
	bool ShapeAllocated = false;      // +0x1C  Shape was read from disk

	// The fonts alive (0xABFBE0).
	static int InstanceCount;

	// Three pairs the last destructor clears and nothing else in the
	// executable touches (0xABFBE8 to 0xABFC00).
	struct Slot
	{
		void * Pointer; // +0x00
		bool Flag;      // +0x04
	};
	static Slot Slots[3];

	// The font's palette (0x886080). MERGE: also read by 0x52FF90 and
	// written by Load_Palette (0x5CB590).
	static BytePalette Palette;

	// (?) The palette file `name` read into Palette and a drawer made for
	// it: null for a name with no text (Wstring == null), a file that is
	// not there or cannot be read whole. Each of the file's first 0x300
	// bytes is moved up two bits (8-bit arithmetic: the top bits are
	// lost) into Palette's entries (its own rule for the index, which
	// is the plain index for 0 to 255), the data freed, then a new
	// ConvertClass of Palette for both palettes, on DSurface::Primary,
	// one shade, blitters made. The file's own destructor either way.
	// Named by behavior (the name arrives in ECX); the WDT and the
	// graphic menu screens call it.
	static ConvertClass * Load_Palette(Wstring const & name);

private:
	// 0x5D2E90: the loading, done by the first font only (answers true
	// at once for the others). Whether the shape, the palette and the
	// convert were all had.
	bool Load(bool sidebar);
};
