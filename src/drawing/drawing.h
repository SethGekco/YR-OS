#pragma once

#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class BitFont;

// One area of the view to redraw (YRpp Drawing.h), 0x14 bytes.
struct DirtyAreaStruct
{
	RectangleStruct Rect{};   // +0x00  in view pixels
	bool alphabool10 = false; // +0x10  the alpha layer needs redrawing there too (YRpp's name)
};

// Equal in all five fields, as the vector's own FindItemIndex (0x6DC970)
// compares them.
bool operator==(DirtyAreaStruct const & left, DirtyAreaStruct const & right);

// Rectangle arithmetic of the drawing code (YRpp Drawing.h). Both write
// their result through `result` and return nothing; YRpp declares them
// returning `result`.
namespace Drawing {

// The overlap of `rect1` and `rect2`, or an all-zero rectangle when they do
// not overlap or either is empty. When given, `deltaLeft` and `deltaTop`
// have the amount `rect2`'s origin moved added to them (zero or negative).
void Intersect(RectangleStruct * result, RectangleStruct const & rect1, RectangleStruct const & rect2,
	int * deltaLeft, int * deltaTop);

// The rectangle enclosing both; an empty argument yields the other one.
void Union(RectangleStruct * result, RectangleStruct const & rect1, RectangleStruct const & rect2);

// How the display's pixel format packs a colour (YRpp Drawing.h /
// Unsorted::ColorPackData at 0x8A0DD0): each component is shifted right
// to drop precision, then left into place. The display code sets them
// when the surface format is known; all zero until then.
extern int RedShiftLeft;    // 0x8A0DD0
extern int RedShiftRight;   // 0x8A0DD4
extern int BlueShiftLeft;   // 0x8A0DD8
extern int BlueShiftRight;  // 0x8A0DDC
extern int GreenShiftLeft;  // 0x8A0DE0
extern int GreenShiftRight; // 0x8A0DE4

// Packs an 8-bit-per-component colour into a pixel with the shifts above.
unsigned RGB_To_Int(int red, int green, int blue);

// The box `text` takes in the game's font (BitFont::Instance), drawn at
// `location` with text-printing style `flags` (YRpp's name; a __fastcall
// with `result` in ECX and `text` in EDX): its width (GetTextWidth with
// no limit) and the font's LineHeight, `paddingX` / `paddingY` more on
// every side. Style 0x100 centres the box on the location (half the
// width, toward zero), else 0x200 ends it there. Returns `result`.
RectangleStruct * GetTextDimensions(RectangleStruct * result, WideChar const * text, Point2D location, unsigned flags,
	int paddingX, int paddingY);

// (?) The font text is drawn with: BitFont::Instance (0x89C4D0), through
// the getter the text code calls. Named by behavior.
BitFont * GetFont();

// (?) The number the palette code asks for before it builds its tables
// (the int at 0x8205D0, -1 in the executable's data until the display
// code stores one; the palettes' constructors call the getter). Named by
// behavior: which pixel format each value stands for is not known from
// the converted code.
extern int ColorMode; // 0x8205D0
int GetColorMode();

// (?) Fills `levels` rows of 256 pixels at `table`: row i holds the 256
// colours of `palette` scaled by i * 0x20000 / (levels - 1) sixty-five
// thousandths (twice the colour in the last row; exactly the colour when
// there is one row only), each component cut to 255 once it passes 254,
// packed with the display's shifts (counts masked to five bits). Nothing
// for a level count below 1. Named by behavior.
void BuildShadedPalette(unsigned short * table, int levels, ColorStruct const * palette);

// The areas of the view to redraw this frame (YRpp Drawing::DirtyAreas);
// TacticalClass::RegisterDirtyArea fills it. Its initializer (0x6D1A60)
// builds the empty vector growing by 10.
extern DynamicVectorClass<DirtyAreaStruct> DirtyAreas; // 0xB0CE78

} // namespace Drawing
