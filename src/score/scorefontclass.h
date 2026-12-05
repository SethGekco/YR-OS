#pragma once

#include "core/basicstructures.h"

class ConvertClass;
class Surface;
struct SHPStruct;

// The old score screen's shape fonts (RTTI ScoreFontClass,
// ScoreFullFontClass, ScoreBigFontClass; YRpp has none of them, so the
// field and slot names are chosen by behavior). The old score screen
// (the RA2 one, 0x68CD20) is no longer reached in this executable:
// ScoreClass::Presentation (0x6C8E80) shows the campaign score through a
// dialog instead.
//
// A font is 0x18 bytes (vtable 0x7F0EF0; the full and the big font differ
// only in their deleting destructors): the glyphs of its shape, three
// frames a character from '!' on (frame 3n + 2 measures character '!' +
// n, frames 3n and 3n + 1 are the same glyph brighter, for the typing),
// drawn through a palette the caller gives. Every font made also loads
// the three typing sounds (Load_Sounds) and is counted; the last one's
// destruction forgets the sounds.
//
// Characters go through the Win32 ANSI-to-OEM conversion (CharToOemBuffA,
// the import at 0x7E14FC) before they are looked up: this port takes the
// two code pages as the same (as MSFont does), every Windows pair agreeing
// below 0x80, where the glyphs are.
class ScoreFontClass
{
public:
	// The fields cleared (the shape's loaded flag is left as the memory
	// had it: false here), the sounds loaded (Load_Sounds) and the font
	// counted in.
	// gamemd 0x690580 ScoreFontClass::ScoreFontClass() (?)
	ScoreFontClass();

	// Slot 0 (plain 0x6905F0; the deleting ones are 0x691040 for this
	// class, 0x6910A0 for ScoreFullFontClass and 0x691100 for
	// ScoreBigFontClass, the same body each): a shape read from disk
	// (ShapeAllocated) is freed and Shape and the flag cleared, then the
	// font is counted out; the last one clears the three sounds' pairs.
	// Quirk kept: the sounds' data are not freed, whether read from disk
	// or found in an archive.
	virtual ~ScoreFontClass();

	// Slot 1 (+0x04): the width of the character whose low byte is that of
	// `character` (only the low byte is converted and looked up): 8 for a
	// space (the whole 16-bit value compared), else the measuring frame's
	// width. Quirk kept: an OEM byte from 0x80 on, and each control
	// character, gives a negative glyph number (only 0 and the numbers
	// beyond 0xD8 are corrected), whose frame has no size.
	virtual int GetCharWidth(WideChar character);

	// Slot 2 (+0x08): the sum over `text` of each character's width and
	// one (slot 1). No line breaks; `text` must not be null.
	virtual int GetTextWidth(WideChar const * text);

	// Slot 3 (+0x0C): `text` on `surface` from (`x`, `y`): each character
	// but the space drawn as frame 3n + `frameOffset` at the pen less the
	// measuring frame's left edge (DrawGlyph), and the pen advanced by
	// GetCharWidth (slot 1) and one.
	virtual void Print(Surface * surface, WideChar const * text, int x, int y, int frameOffset);

	// Slot 4 (+0x10): the single character `character` (unless it is a
	// space after conversion) on `surface` at (`x`, `y`) as Print draws
	// one. `unused` is not read.
	virtual void DrawChar(Surface * surface, char character, int x, int y, int frameOffset, int unused);

	// (?) The three typing sounds (TEXT1.AUD to TEXT3.AUD) loaded into
	// Sounds when there is a sound device (Audio::HasDevice): each found
	// in the archives (MixFileClass::Retrieve), else read whole from a
	// file of that name and marked as read. Quirk kept: every font made
	// loads them again (nothing is asked of the count), losing what the
	// pairs held. Named by behavior.
	// gamemd 0x690640 ScoreFontClass::Load_Sounds() (?)
	static void Load_Sounds();

	int Width = 0;                    // +0x04  the glyphs' cell width (not read by these slots)
	int Height = 0;                   // +0x08  the line height the score screen reads
	SHPStruct * Shape = nullptr;      // +0x0C
	bool ShapeAllocated = false;      // +0x10  Shape was read from disk
	ConvertClass * Convert = nullptr; // +0x14

	// The fonts alive (0xB0558C).
	static int InstanceCount;

	// The three typing sounds (0xB05590 to 0xB055A8): the data and
	// whether it was read from disk (rather than found in an archive).
	struct Sound
	{
		void * Data; // +0x00
		bool Read;   // +0x04
	};
	static Sound Sounds[3];

protected:
	// (?) A font with that shape and palette (0x6905B0, no caller in the
	// executable): the four stored, the sounds loaded and the font counted
	// in. The shape's loaded flag is left as the memory had it (false
	// here).
	ScoreFontClass(int width, int height, SHPStruct * shape, ConvertClass * convert);
};

// The score screen's body font (vtable 0x7F0F08): FULLFNT3.SHP, 11 by 21.
class ScoreFullFontClass : public ScoreFontClass
{
public:
	// (?) The font with FULLFNT3.SHP (0x690A10; the base's work in line):
	// the shape found in the archives (MixFileClass::Retrieve), else read
	// from disk (CCFileClass::ReadWholeFile, ShapeAllocated set), then
	// 11 by 21 with `convert`.
	explicit ScoreFullFontClass(ConvertClass * convert);

	// Not a game function: a font with the shape it is given (tests).
	ScoreFullFontClass(SHPStruct * shape, ConvertClass * convert) : ScoreFontClass(11, 21, shape, convert) {}
	~ScoreFullFontClass() override;
};

// The score screen's title font (vtable 0x7F0F20): 20 by 35.
class ScoreBigFontClass : public ScoreFontClass
{
public:
	// (?) The font with BIGFONT.SHP (0x690AE0), as ScoreFullFontClass's:
	// 20 by 35.
	explicit ScoreBigFontClass(ConvertClass * convert);

	// Not a game function: a font with the shape it is given (tests).
	ScoreBigFontClass(SHPStruct * shape, ConvertClass * convert) : ScoreFontClass(20, 35, shape, convert) {}
	~ScoreBigFontClass() override;
};
