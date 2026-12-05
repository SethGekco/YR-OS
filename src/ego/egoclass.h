#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

class Surface;

// One line of the credits screen (the executable's RTTI names the class:
// the vector DynamicVectorClass<EgoClass *> at 0x8A3770). The credits
// (Show_Who_Was_Responsible 0x4C3E30, ego/credits.h since wave 24a) make
// one per phrase of CREDITSMD.TXT, 0x10 bytes (operator new 0x7C8E17), its
// text a block of its own (freed with the line, 0x7C8B3D), and scroll them
// up.
class EgoClass
{
public:
	// The credits make their lines with the fields set in line (and a
	// null check of operator new); this leaves them as declared.
	EgoClass() = default;

	// (?) 0x4C3C90: a line at (`x`, `y`) with `flags`, its text a copy of
	// `text` in a block of its own (wcslen + 1 characters, operator new,
	// unchecked; wcscpy). Nothing calls it (the credits have it in line).
	// Named by behavior.
	EgoClass(int x, int y, WideChar const * text, int flags);

	// (?) 0x4C3CD0: frees the text's block (0x7C8B3D). The credits' line
	// deleter has it in line. Named by behavior.
	~EgoClass();

	EgoClass(EgoClass const &) = delete;
	EgoClass & operator=(EgoClass const &) = delete;

	// (?) 0x4C3DD0: the line's band copied from `source` onto
	// DSurface::Temp (CopyFromPart, slot 2, the same rectangle on both:
	// x 0, the line's Y, RenderWidth wide, 18 high; the last two
	// arguments false and true). The text's width is asked first
	// (Drawing::GetFont, BitFont::GetTextWidth) and not used. Nothing
	// calls it. Named by behavior.
	void Blit(Surface * source);

	// (?) Draws the line on the credits' canvas (Canvas) when it shows:
	// its Y below the bottom of DSurface::Temp less 0x34 and above that
	// bottom (Temp's height, slot 32, asked twice), or from -16 to 32;
	// otherwise only when `force`. The text (its whole length, wcslen) in
	// the colour 0x80FFFF (a COLORREF) with BitFont::Instance within the
	// band 0x208 wide centred on the screen ((RenderWidth - 0x208) / 2,
	// toward zero), from the line's Y down RenderHeight; centred (1) with
	// flag 0x100, else ending at the right edge (4) with 0x200, else from
	// the left (0); vertically from the top; through
	// OwnerDraw::PrintTextFixedLength, and only while the game window has
	// the focus (DSurface::IsFocused, asked first here as there). Named
	// by behavior.
	void Render(bool force);

	// (?) The line `pixels` up (Y less them); whether it is then above
	// -20 (gone off the top). The credits loop has the same code in line
	// with 2; nothing calls this (0x4C3CE0, before Render). Named by
	// behavior.
	bool Scroll(int pixels);

	WideChar * Text = nullptr; // +0x00
	int X = 0;                 // +0x04 (?) set to 0, never read
	int Y = 0;                 // +0x08 the line's place on the screen
	int Flags = 0;             // +0x0C (?) 0x100 centred, 0x200 right; the credits' parser sets 0x20, 0x48, 0x80 too

	// The lines of the credits screen (0x8A3770; growth step 10). Made
	// empty by the initializer 0x4C3C10 (its destructor at exit, 0x4C3C50).
	static DynamicVectorClass<EgoClass *> Array;

	// (?) The surface the credits are drawn on (0x8A0F58): a DSurface the
	// credits make for the screen. Null until then; the credits delete it
	// at their end and leave the pointer as it is. Named by behavior.
	static Surface * Canvas;

	// (?) The credits' line in the making (0x8A0F5C): a phrase widened
	// byte by byte with its {LABEL}s replaced, copied into the line's own
	// block after. The executable gives it no bound; its size here is the
	// room up to the next global (Array, 0x8A3770). Named by behavior.
	static WideChar LineBuffer[0x140A];

	// (?) The credits' frame time in system timer ticks (0x820770, 2 in the
	// executable's data; nothing writes it). Named by behavior.
	static int FrameDelay;
};
static_assert(sizeof(void *) != 4 || sizeof(EgoClass) == 0x10);
