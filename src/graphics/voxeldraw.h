#pragma once

#include "core/basicstructures.h"
#include "graphics/matrix3d.h"

// The voxel renderer (gamemd 0x7539D0-0x758F70 and the hand-written span
// drawers at 0x7DF7C0-0x7DFE00): voxel sections are queued with their
// transform, then drawn one byte per pixel into a 256 x 256 buffer
// (BSurface::VoxelSurface) that the callers blit to the screen. YRpp names
// the two lighting set-ups (Drawing.h) and the surface (Surface.h); every
// other name here is by behavior.
//
// A frame of drawing: Begin, then AddSection for every section (and
// AddShadow for shadow outlines), lighting set up by one of the
// SetupVoxel*Lighting calls, then Draw (or DrawInto): it draws the
// shadows, sorts the sections by depth and runs a span drawer over each,
// and answers the part of the buffer drawn and where it sits relative to
// the voxels' center.

class BSurface;
class Surface;
class VoxLib;

namespace Drawing {

// Lights a section from one direction: `light` is turned into the
// section's own frame (by the transpose of `matrix`'s rotation) and
// VoxelDraw::Shades gets one level per normal of the section's normals
// mode (VoxelDraw::SingleShades). YRpp declares it __fastcall returning
// char; nothing is returned.
void SetupVoxelSingleLighting(VoxLib const * voxel, int headerIndex, int offset, Matrix3D const * matrix,
	Vector3D<float> const * light);

// The same with a highlight: `light` turned by the transpose of `matrix`,
// the view direction (0, 0, 1) by the transpose of `transform`, and
// VoxelDraw::DoubleShades gives each normal its diffuse level plus a
// specular one sharpened by `intensity`.
void SetupVoxelDoubleLighting(VoxLib const * voxel, int headerIndex, int offset, Matrix3D const * matrix,
	Matrix3D const * transform, Vector3D<float> const * light, float intensity);

} // namespace Drawing

namespace VoxelDraw {

// The most sections and shadows a frame holds (the static tables'
// sizes; the executable does not check them).
inline constexpr int MaxEntries = 64;

// A queued section (0x88 bytes, 64 of them at 0xB2D958): which section, its
// bounding box's corners in view space (Y turned to point down the screen)
// and their extent.
struct SectionEntry
{
	VoxLib * Voxel = nullptr;           // +0x00
	int HeaderIndex = 0;                // +0x04
	int TailerOffset = 0;               // +0x08
	int NearCorner = 0;                 // +0x0C  the corner of least Z (CornerTable's row)
	Vector3D<float> Min{};              // +0x10
	Vector3D<float> Max{};              // +0x1C
	Vector3D<float> Corners[8]{};       // +0x28  the tailer's Bounds transformed
};

// A queued shadow (0x48 bytes, 64 of them at 0xB3FF78): the section's
// bottom four corners flattened (Z = 0), turned and moved; the ground
// surface its outline is cut by, and that surface's offset.
struct ShadowEntry
{
	VoxLib * Voxel = nullptr;           // +0x00
	int HeaderIndex = 0;                // +0x04
	int TailerOffset = 0;               // +0x08
	Vector3D<float> Corners[4]{};       // +0x0C
	Surface * Ground = nullptr;         // +0x3C  null: every column marks its pixels
	int X = 0;                          // +0x40  DrawShadow adds the center to both
	int Y = 0;                          // +0x44
};

// What a span drawer is handed (0x34 bytes on 0x756590's stack; the three
// pointers are wider in this build). Positions are 8.8 fixed point in the
// 256 x 256 buffer; Z is depth (its high byte is compared). The drawers
// change Index (and the assembly ones U and V) as they go.
struct SpanParams
{
	// The section's span tables: per column the offset of its spans from
	// Data (Starts) or of their last byte (Ends), -1 (any negative value
	// for the assembly drawers) for an empty column; read four bytes at a
	// time.
	unsigned char const * Starts = nullptr; // +0x00
	unsigned char const * Ends = nullptr;   // +0x04
	unsigned char const * Data = nullptr;   // +0x08
	int Index = 0;                          // +0x0C  the column drawn first
	int ColumnStep = 0;                     // +0x10  per column, +1 or -1
	int RowStep = 0;                        // +0x14  per row, +SizeX or -SizeX
	unsigned short U = 0;                   // +0x18
	unsigned short V = 0;                   // +0x1A
	unsigned short Z = 0;                   // +0x1C
	unsigned short ColumnU = 0;             // +0x1E  moving one column
	unsigned short ColumnV = 0;             // +0x20
	unsigned short ColumnZ = 0;             // +0x22
	unsigned short RowU = 0;                // +0x24  moving one row
	unsigned short RowV = 0;                // +0x26
	unsigned short RowZ = 0;                // +0x28
	unsigned short StepU = 0;               // +0x2A  moving one voxel up the column
	unsigned short StepV = 0;               // +0x2C
	unsigned short StepZ = 0;               // +0x2E
	unsigned char SizeX = 0;                // +0x30
	unsigned char SizeY = 0;                // +0x31
	unsigned char SizeZ = 0;                // +0x32
};

// What Draw answers (six ints through a hidden result pointer): the
// voxels' center less half the drawn size, which the callers add to the
// screen position, and the part of the buffer drawn.
struct DrawnArea
{
	Point2D Offset;         // +0x00
	RectangleStruct Rect;   // +0x08
};

// The buffers: one palette index per pixel and one depth byte per pixel
// (the second, read only when UseBuffer is set), each behind a BSurface of
// one byte per pixel (BSurface::VoxelSurface and DepthSurface).
extern unsigned char Pixels[0x10000];   // 0xB2FF78
extern unsigned char Depths[0x10000];   // 0xB1D5E0
extern BSurface DepthSurface;           // 0xB2D7F0

// The part of the buffer the last Draw touched, cleared by the next Begin
// (starts as the whole buffer: 0, 0, 255, 255).
extern RectangleStruct DirtyRect;       // 0xB2FB60

// Clear both buffers whole at the next Begin (set once, at start-up).
extern int ClearAll;                    // 0x8467E0
// Depth-test the sections and draw them nearest last (a type's UseBuffer
// sets it while its voxels are drawn).
extern int UseBuffer;                   // 0xB43180
// Shade colors by the lighting (Shades through Remap); set at start-up.
extern int UseShades;                   // 0xB43184

extern int SectionCount;                        // 0xB2D820
extern SectionEntry * Order[MaxEntries + 1];    // 0xB2D824  Draw's sorted sections
extern SectionEntry Sections[MaxEntries];       // 0xB2D958
extern SectionEntry * OtherOrder[MaxEntries];   // 0xB2FE78  DrawInto's sorted sections
extern int ShadowCount;                         // 0xB2FB70
extern ShadowEntry Shadows[MaxEntries];         // 0xB3FF78
// The extent of every queued corner (Z only from the sections).
extern Vector3D<float> Min;                     // 0xB2D5E0
extern Vector3D<float> Max;                     // 0xB2D948
// (?) The shift the technos' shadows are queued with (AddShadow's `shift`,
// TechnoClass::RenderVoxelShadow): X set by SetLightAngle, Y and Z 0.
// Named by behavior (wave 20b). YRpp: Unsorted::VoxelShadowLightSource.
extern Vector3D<float> ShadowShift;             // 0x887420
// (?) The angle the voxel light was last turned by (SetLightAngle's
// argument; the start-up lighting set-up 0x754CB0 reads it). Named by
// behavior (wave 21a).
extern float LightAngle;                        // 0x88746C

// (?) Turns the voxel light: the direction (-0.70710599, -0.70710599, 0)
// rotated by `angle` about Y (an identity matrix through
// Matrix3D_RotateY, the game's sine and cosine tables) becomes
// Unsorted::VoxelLightSource; ShadowShift becomes (its X times -6, 0, 0),
// Y and Z written first, X stored to a float toward zero. The angle is
// kept in LightAngle. Called by the start-up lighting set-up (0x52BA60)
// with 0.785375 (the float at 0x7E1E68, about pi / 4). Named by behavior
// (wave 21a).
void SetLightAngle(float angle);

// The span drawers' step table: per skip count the (U, V) offset, U in the
// low word.
extern unsigned Steps[256];                     // 0xB45590
// The light level per normal index (SingleShades / DoubleShades; 253 to
// 255 are always 16).
extern unsigned char Shades[256];               // 0xB45990
// The voxel palette (from the .vpl file) and its shade table: per light
// level 256 palette indices (32 levels; DoubleShades can reach 32 and a
// scaled matrix more, past the table, where the original reads the
// globals after it, as the drawers here do as far as they are laid out).
extern unsigned char Palette[256][3];           // 0xB2FB78
extern unsigned char Remap[32][256];            // 0xB41178
// The palette in the display's 16-bit format (MakePalette16).
extern unsigned short Palette16[256];           // 0xB2D5EC

// Per near corner (0..7) the span drawers' set-up (0x8468C0): reversed
// (walk each column's spans from the end), the corners the start and the
// column, row and voxel steps are taken from, the start column's place
// and the column and row steps' signs.
struct CornerRow
{
	int Reversed;
	int Start;      // corner of the first voxel
	int Column;     // corner one column on
	int Row;        // corner one row on
	int Up;         // corner one voxel up
	int LastX;      // the start column: LastY * (SizeY - 1) * SizeX + LastX * (SizeX - 1)
	int LastY;
	int ColumnSign;
	int RowSign;
};
extern CornerRow const CornerTable[8];

// The normal vectors of each normals mode (0x8469E0 / 0x8469F4; modes 1
// to 4: 16, 36, 64 and 245 normals, the tables at 0x846A08 - 0x847AF4).
extern Vector3D<float> const * const NormalTables[5];
extern int const NormalCounts[5];

// One span drawer per (reversed | 2 UseBuffer | 4 UseShades | 8 one-byte
// voxels: normals mode 0 | 16), the table at 0x846840 (32 entries, up to
// CornerTable at 0x8468C0). Entries 16 to 31 are the same but for 0 / 1,
// 4 / 5 and 8 / 9 / 12 / 13, the Split drawers in place of the
// hand-written ones; they are never used: DrawSection's call at 0x756843
// is the table's one reader and its index is at most 15 (CornerTable's
// Reversed is 0 or 1), and nothing else refers to the six Split drawers.
using SpanDrawer = void (*)(SpanParams * params);
extern SpanDrawer const SpanDrawers[32];

// (?) BSurface::VoxelSurface.
BSurface * GetSurface();

// The code between the functions no caller reaches (wave 25b; named by
// behavior):
// (?) 0x753BD0: IdentityRemap made the identity (entry i is i).
void BuildIdentityRemap();
// (?) A table of 256 bytes at 0xB1D4E0 that only BuildIdentityRemap
// writes and nothing reads.
extern unsigned char IdentityRemap[256];
// (?) 0x753C60: the pixel buffer (Pixels).
unsigned char * GetPixels();
// (?) 0x754720 and 0x754840: the whole pixel or depth buffer zeroed.
void ClearAllPixels();
void ClearAllDepths();
// (?) 0x754740 (a __fastcall: x in ECX, y in EDX): `width` bytes of rows
// `y` to `y + height` (both included) of the pixel buffer zeroed; the
// whole buffer when the rectangle starts before 0 or ends past 255. A
// negative width writes past the buffer (four billion bytes, a fault;
// under Fixes only inside it). 0x754860 the same in the depth buffer,
// with no test of the rectangle (rows outside the buffer written as the
// executable writes them, left out under Fixes). Modelling: no caller
// reaches these four, so no mod sees them; Begin's clears are the
// reachable ones.
void ClearPixels(int x, int y, int width, int height);
void ClearDepths(int x, int y, int width, int height);
// (?) 0x7547C0 and 0x7548B0: Begin's clears of a rectangle (`width + 1`
// bytes of rows `y` to `y + height`), the pixels with the whole-buffer
// fallback, the depths with none; the rectangle is read again each row.
void ClearPixelsIn(RectangleStruct const * rect);
void ClearDepthsIn(RectangleStruct const * rect);

// (?) Starts a frame: no sections or shadows, the last frame's part of the
// buffer cleared (the whole buffer when DirtyRect is not inside it, both
// buffers the first time), and an empty extent.
void Begin();

// (?) Queues a shadow: the first four corners of the section's bounds
// turned by `matrix`, flattened (Z = 0), turned by `view` and moved by
// `shift`. Not queued past MaxEntries (the original overwrites the shade
// table).
void AddShadow(VoxLib * voxel, int headerIndex, int offset, Matrix3D const * view, Matrix3D const * matrix,
	Vector3D<float> const * shift, Surface * ground, int x, int y);

// (?) Queues a section drawn by `matrix`. Not queued past MaxEntries (the
// original overwrites what follows the table).
void AddSection(VoxLib * voxel, int headerIndex, int offset, Matrix3D const * matrix);

// (?) Draws the queued shadows and sections (sorted into Order) and
// answers the area drawn; DirtyRect becomes its rectangle.
DrawnArea Draw();

// (?) The same with the sections sorted into OtherOrder, answering the
// rectangle through `rect` and the offset through `x` and `y`.
void DrawInto(RectangleStruct * rect, int * x, int * y);

// (?) Draws one queued section through its span drawer, positions taken
// relative to `center` (thiscall on the VoxLib in the executable).
void DrawSection(VoxLib const * voxel, SectionEntry const * entry, Vector3D<float> const * center);

// (?) Marks a queued shadow's columns in the pixel buffer: 1 where the
// ground surface is blank (any pixel without a ground), else 0; two
// pixels a column. Moves the entry's X and Y by the center (thiscall on
// the VoxLib).
void DrawShadow(VoxLib const * voxel, ShadowEntry * entry, Vector3D<float> const * center);

// (?) Shades from one light: per normal of `normalsMode`, its dot product
// with `light` times 16, 0 when facing away.
void SingleShades(Vector3D<float> const * light, int normalsMode);

// (?) Shades from a light and a view direction: the diffuse dot product
// plus a specular term from the half vector, both floored at 0, times 16.
void DoubleShades(Vector3D<float> const * light, Vector3D<float> const * view, float intensity, int normalsMode);

// (?) 0x758880, no caller: the normal of `normalsMode` that faces
// `direction` most (the greatest dot product above 0, the first of equal
// ones; 0 when none is above 0), or 0xFF when `direction` is shorter than
// 0.2. A __fastcall (the direction in ECX, the mode in EDX). Named by
// behavior.
int NearestNormal(Vector3D<float> const * direction, int normalsMode);

// (?) Palette16 from Palette: each of an entry's three bytes shifted right
// by its first count and left by its second, the three or-ed (the first
// byte by the two fastcall arguments).
void MakePalette16(int firstRight, int firstLeft, int secondRight, int secondLeft, int thirdRight, int thirdLeft);

// The span drawers in use (0x846840's entries). The assembly ones step U
// and V as one 32-bit word (a carry out of U moves V) and draw one pixel a
// voxel; the depth-testing ones step them apart and draw two.
void Spans(SpanParams * params);                     // 0, forward
void SpansReversed(SpanParams * params);             // 1
void ShadedSpans(SpanParams * params);               // 4
void ShadedSpansReversed(SpanParams * params);       // 5
void ColorSpans(SpanParams * params);                // 8 and 12: one-byte voxels
void ColorSpansReversed(SpanParams * params);        // 9 and 13
void DepthSpans(SpanParams * params);                // 2
void DepthSpansReversed(SpanParams * params);        // 3
void DepthShadedSpans(SpanParams * params);          // 6
void DepthShadedSpansReversed(SpanParams * params);  // 7
void DepthColorSpans(SpanParams * params);           // 10 and 14
void DepthColorSpansReversed(SpanParams * params);   // 11 and 15

// (?) The drawers of table entries 16, 17, 20, 21, 24 / 28 and 25 / 29
// (never used, see SpanDrawers): the depth-testing drawers' walk (the step
// table filled for SizeZ entries, a column drawn when its table entry is
// not -1, U and V apart in 16 bits, each column and row started again from
// the saved U and V) with no depth: the pixel at the high bytes of U and V
// written with no test. The plain drawers write that one pixel; the
// shaded ones it and the next (see SplitShadedSpans); the color ones it
// and the one at its index | 1 (((V & 0xFF00) + 1) | U >> 8: the same
// pixel again when U's high byte is odd). Named by behavior (wave 25a).
void SplitSpans(SpanParams * params);                // 16, forward
void SplitSpansReversed(SpanParams * params);        // 17
void SplitShadedSpans(SpanParams * params);          // 20
void SplitShadedSpansReversed(SpanParams * params);  // 21
void SplitColorSpans(SpanParams * params);           // 24 and 28: one-byte voxels
void SplitColorSpansReversed(SpanParams * params);   // 25 and 29


// (?) Every light level of Shades set to 16 (0x10). No caller. Named by
// behavior.
void ResetShades();

} // namespace VoxelDraw
