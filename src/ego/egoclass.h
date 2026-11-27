#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

class Surface;

// One line of the credits screen (the executable's RTTI names the class:
// the vector DynamicVectorClass<EgoClass *> at 0x8A3770). The credits
// (Show_Who_Was_Responsible 0x4C3E30, not converted here) make one per
// line of CREDITSMD.TXT, 0x10 bytes (operator new 0x7C8E17), its text a
// block of its own (freed with the line, 0x7C8B3D), and scroll them up.
class EgoClass
{
public:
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

	WideChar * Text = nullptr; // +0x00
	int X = 0;                 // +0x04 (?) set to 0, never read
	int Y = 0;                 // +0x08 the line's place on the screen
	int Flags = 0;             // +0x0C (?) 0x100 centred, 0x200 right; the credits' parser sets 0x20, 0x48, 0x80 too

	// The lines of the credits screen (0x8A3770; growth step 10). Made
	// empty by the initializer 0x4C3C10 (its destructor at exit, 0x4C3C50).
	static DynamicVectorClass<EgoClass *> Array;

	// (?) The surface the credits are drawn on (0x8A0F58): a DSurface the
	// credits make for the screen. Null until then. Named by behavior.
	static Surface * Canvas;
};
static_assert(sizeof(void *) != 4 || sizeof(EgoClass) == 0x10);
