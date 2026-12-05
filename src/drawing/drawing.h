#pragma once

#include "graphics/matrix3d.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class BitFont;
class Buffer;
class Surface;

// One area of the view to redraw (YRpp Drawing.h), 0x14 bytes.
struct DirtyAreaStruct
{
	RectangleStruct Rect{};   // +0x00  in view pixels
	bool alphabool10 = false; // +0x10  the alpha layer needs redrawing there too (YRpp's name)
};

// Equal in all five fields, as the vector's own FindItemIndex (0x6DC970)
// compares them.
bool operator==(DirtyAreaStruct const & left, DirtyAreaStruct const & right);

// The vector members the executable has of its own for DirtyAreaStruct:
// SetCapacity builds every element as zeroes (the template's body leaves
// new storage raw). Defined in drawing/drawing.cpp.
template<>
bool VectorClass<DirtyAreaStruct>::SetCapacity(int capacity, DirtyAreaStruct * items);
template<>
bool DynamicVectorClass<DirtyAreaStruct>::SetCapacity(int capacity, DirtyAreaStruct * items);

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

// (?) ColorStruct's three-channel constructor as the executable has it (a
// __thiscall on the struct, 0x4355B0): stores `red`, `green` and `blue`
// in `color` and answers `color`. Named by behavior; a free function
// because the shared ColorStruct (runtime/structures.h) is an aggregate.
ColorStruct * MakeColor(ColorStruct * color, unsigned char red, unsigned char green, unsigned char blue);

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

// YRpp Drawing::VoxelTransformMatrix: the view transform every voxel
// section's own transform is put through before it is queued
// (VoxelDraw::AddSection). Set at start-up (the code around 0x52BDDD,
// not converted); zero until then.
extern Matrix3D VoxelTransformMatrix; // 0x887430

// (?) The number the palette code asks for before it builds its tables
// (the int at 0x8205D0, -1 in the executable's data until the display
// code stores one; the palettes' constructors call the getter). Named by
// behavior. DSurface::Create_Primary (0x4BA770) sets it from a 16-bit
// primary surface's shifts (left/right per component): 0 for 5-5-5 (red
// 10/3, green 5/3, blue 0/3), 2 for 5-6-5 (red 11/3, green 5/2, blue
// 0/3), 1 for red 11/3, green 6/3, blue 0/2 or for red 11/2, green 5/3,
// blue 0/3; -1 for any other.
extern int ColorMode; // 0x8205D0
int GetColorMode();

// The display's translucency masks (YRpp Drawing.h): a pixel shifted
// right by one (two, three) and masked with HalfbrightMask
// (QuarterbrightMask, EighthbrightMask) has every component halved
// (quartered, cut to an eighth). DSurface::Create_Primary (0x4BA770) sets
// them from a 16-bit primary surface's pixel format; zero until then.
extern unsigned short HalfbrightMask;    // 0x8A0DE8
extern unsigned short QuarterbrightMask; // 0x8A0DEA
extern unsigned short EighthbrightMask;  // 0x8A0DEC

// (?) Fills `levels` rows of 256 pixels at `table`: row i holds the 256
// colours of `palette` scaled by i * 0x20000 / (levels - 1) sixty-five
// thousandths (twice the colour in the last row; exactly the colour when
// there is one row only), each component cut to 255 once it passes 254,
// packed with the display's shifts (counts masked to five bits). Nothing
// for a level count below 1. Named by behavior.
void BuildShadedPalette(unsigned short * table, int levels, ColorStruct const * palette);

// (?) Two 16-bit display colours mixed by `percent` (a fastcall: `first`
// in ECX, `second` in EDX): 0 gives `second`; 50 the sum of both halved
// (each shifted right by one and masked with HalfbrightMask); 25 and 75
// both give `first` quartered and scaled back (shifted right by two,
// masked with QuarterbrightMask, shifted left by two: each component's
// low bits cut), `second` not read (quirk kept); any other percentage
// gives `first`. The words above the low 16 bits: for 0 the high word of
// `first` stays (the executable moves only DX into AX); the callers keep
// the low word only. Named by behavior; its one caller is
// PreviewClass::GeneratePreviewImage.
unsigned BlendColors(unsigned first, unsigned second, int percent);

// The areas of the view to redraw this frame (YRpp Drawing::DirtyAreas);
// TacticalClass::RegisterDirtyArea fills it. Its initializer (0x6D1A60)
// builds the empty vector growing by 10.
extern DynamicVectorClass<DirtyAreaStruct> DirtyAreas; // 0xB0CE78

// (?) Empties DirtyAreas by removing its first area until none is left
// (RemoveItem(0) in line, in a loop): the storage is kept, each pass
// moving the rest down one, so the last area ends up in every slot that
// was in use but the last. Called when a scenario starts and ends
// (0x599650, 0x6851F0). Named by behavior.
void ClearDirtyAreas();

// (?) `rect` of `surface` copied into `buffer`'s block: a surface of the
// rectangle's size and `surface`'s pixel size over the block (a block of
// its own, freed after, when `buffer` has none) takes it through
// XSurface's CopyFromPart (called directly; not transparent, the last
// flag set); its answer. False, nothing done, for a rectangle without
// width or height. A __fastcall (`surface` in ECX, `rect` in EDX).
// Named by behavior.
bool SaveRect(Surface * surface, RectangleStruct const & rect, Buffer const & buffer);

// (?) The bytes a saved rectangle of `width` x `height` pixels of
// `surface` takes: its pixel size (slot 28) x `width` x `height`, as
// SaveRect sizes its block in line. A __fastcall (`surface` in ECX,
// `width` in EDX). No caller in the executable. Named by behavior.
int SaveRectBytes(Surface * surface, int width, int height);

// (?) The other way: `buffer`'s block, as such a surface, back onto
// `rect` of `surface` through its CopyFromPart (slot 2, from the
// block's (0, 0)); its answer. Named by behavior.
bool RestoreRect(Surface * surface, RectangleStruct const & rect, Buffer const & buffer);

// (?) How many lines `text` takes in BitFont::Instance laid out as wide
// as `columns` times the width of 'W' (GetTextDimension, 0x433CF0): its
// width and height into `*width` and `*height` (both cleared first), the
// answer the height over the font's LineHeight (unchecked). 0, the sizes
// 0, without text or a font. A __fastcall (the text in ECX). No caller in
// the executable. Named by behavior.
int GetTextLines(WideChar const * text, int columns, int * width, int * height);

} // namespace Drawing

// (?) A dialog box of style `style` around `rect` on DSurface::Temp, in
// the shades of the gadgets' colour scheme (GadgetClass::GetColorScheme)
// looked up in its LightConvert. Each style has four shades: the scheme's
// +0x320, +0x328, +0x31C and +0x324 (0), +0x320, +0x31C, +0x328 and
// +0x324 (1), the palette entries 13, 15, 12, 13 (2) and 13,
// 12, 14, 13 (3), and +0x320, +0x32C, +0x32C, +0x320 (4 and 5). With
// `filled` the rectangle is filled with the first (slot 5). Styles 4 and
// 5 then draw the rectangle's outline (slot 22) in the third, 5 one pixel
// in from the top left. The others draw the bottom and right edges in the
// second, the top and left edges in the third (slot 12; each edge from X
// to X + Width or Y to Y + Height inclusive), then the bottom-left and
// top-right corners in the fourth (slot 9). A style outside 0 to 5 reads
// its shades past the executable's stack table (FIX DrawBoxStyleBound, see
// Draw_Box: nothing is drawn then). A __fastcall in the
// executable (`rect` in ECX, `style` in EDX).
// Named by behavior (TS's dialog code calls it Draw_Box).
void Draw_Box(RectangleStruct const * rect, int style, bool filled);
