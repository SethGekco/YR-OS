#pragma once

#include "convert/bytepalette.h"
#include "graphics/blitters.h"
#include "runtime/vectorclass.h"

class Surface;

// What a drawing call asks of the blitter it wants (YRpp
// GeneralDefinitions.h BlitterFlags; the names are YRpp's, the values are
// the bits ConvertClass::SelectPlainBlitter and SelectRLEBlitter test).
enum class BlitterFlags : unsigned
{
	None = 0x0,
	Darken = 0x1,
	TransLucent25 = 0x2,
	TransLucent50 = 0x4,
	TransLucent75 = 0x6,
	Warp = 0x8,
	ZRemap = 0x10,
	Plain = 0x20,
	bf_040 = 0x40,
	bf_080 = 0x80,
	MultiPass = 0x100,
	Centered = 0x200,
	bf_400 = 0x400,
	Alpha = 0x800,
	bf_1000 = 0x1000,
	Flat = 0x2000,
	ZRead = 0x3000,
	ZReadWrite = 0x4000,
	bf_8000 = 0x8000,
	Zero = 0x10000,
	Nonzero = 0x20000,
};

// The display's two translucency masks (YRpp Drawing.h): a pixel shifted
// right by one (two) and masked with HalfbrightMask (QuarterbrightMask) has
// every component halved (quartered). The display code sets them with the
// pixel format; zero until then. They belong with the shifts in
// drawing/drawing.h (MERGE: not this pass's file).
namespace Drawing {

extern unsigned short HalfbrightMask;    // 0x8A0DE8
extern unsigned short QuarterbrightMask; // 0x8A0DEA

} // namespace Drawing

// The screen surfaces the palette code is handed: YRpp's DSurface::Primary
// (0x887308) and DSurface::Alternate (0x887310). graphics/surface.h has
// only a stub of DSurface without these statics, and it is not this pass's
// file: NEEDS DSurface::Primary and DSurface::Alternate there. Until then
// the two pointers live here (MERGE: replace by the DSurface statics).
// Null until the display code makes the surfaces.
namespace ScreenSurface {

extern Surface * Primary;   // 0x887308
extern Surface * Alternate; // 0x887310

} // namespace ScreenSurface

// A palette made ready for drawing (YRpp ConvertClass.h, 0x188 bytes): for
// each of ShadeCount brightness levels the 256 colours as screen pixels (or,
// on an 8-bit surface, as indices into the screen's palette), and the
// blitters that draw through those tables. Every object lists itself in
// Array.
//
// The blitter tables are filled by AllocateBlitters (0x48EBF0), which
// stores one object per entry; its vtable names the class. Blitters[n] is
// at +0x08 + 4 n, RLEBlitters[n] at +0xD0 + 4 n.
//
// On a 16-bit surface (T = unsigned short; `table` is PaletteData, `whole`
// FullColorData, `half` and `quarter` the two masks, `alpha` a reference to
// the AlphaLightingRemapClass of ShadeCount levels, `zremap`
// &CurrentZRemap):
//    0 BlitPlainXlat(table)                    25 BlitTransXlatAlpha(whole, alpha)
//    1 BlitTransXlat(table)                    26 BlitTransZRemapXlatAlpha(zremap, whole, alpha)
//    2 BlitTransDarken(half)                   27 BlitTransLucent75Alpha(whole, alpha, quarter)
//    3 BlitTransZRemapXlat(zremap, table)      28 BlitTransLucent50Alpha(whole, alpha, half)
//    4 BlitTransLucent75(table, quarter)       29 BlitTransLucent25Alpha(whole, alpha, quarter)
//    5 BlitTransLucent50(table, half)          30 BlitTransXlatWriteAlpha()
//    6 BlitTransLucent25(table, quarter)       31 BlitTransXlatMultWriteAlpha()
//    7 BlitPlainXlatZRead(table)               32 BlitTranslucentWriteAlpha(whole)
//    8 BlitTransXlatZRead(table)               33 BlitTranslucent50NonzeroAlpha(table, half)
//    9 BlitTransDarkenZRead(half)              34 BlitTranslucent50ZeroAlpha(table, half)
//   10 BlitTransZRemapXlatZRead(zremap, table) 35 BlitPlainXlatAlpha(whole, alpha)
//   11 BlitTransLucent75ZRead(table, quarter)  36 BlitTransXlatAlphaZRead(whole, alpha)
//   12 BlitTransLucent50ZRead(table, half)     37 BlitTransZRemapXlatAlphaZRead(zremap, whole, alpha)
//   13 BlitTransLucent25ZRead(table, quarter)  38 BlitTransLucent75AlphaZRead(whole, alpha, quarter)
//   14 BlitTransLucent75ZReadWarp(..quarter)   39 BlitTransLucent50AlphaZRead(whole, alpha, half)
//   15 BlitTransLucent50ZReadWarp(..half)      40 BlitTransLucent25AlphaZRead(whole, alpha, quarter)
//   16 BlitTransLucent25ZReadWarp(..quarter)   41 BlitTransLucent75AlphaZReadWarp(..quarter)
//   17 BlitPlainXlatZReadWrite(table)          42 BlitTransLucent50AlphaZReadWarp(..half)
//   18 BlitTransXlatZReadWrite(table)          43 BlitTransLucent25AlphaZReadWarp(..quarter)
//   19 BlitTransDarkenZReadWrite(half)         44 BlitPlainXlatAlpha(whole, alpha)
//   20 BlitTransZRemapXlatZReadWrite(..)       45 BlitTransXlatAlphaZReadWrite(whole, alpha)
//   21 BlitTransLucent75ZReadWrite(..quarter)  46 BlitTransZRemapXlatAlphaZReadWrite(zremap, whole, alpha)
//   22 BlitTransLucent50ZReadWrite(..half)     47 BlitTransLucent75AlphaZReadWrite(whole, alpha, quarter)
//   23 BlitTransLucent25ZReadWrite(..quarter)  48 BlitTransLucent50AlphaZReadWrite(whole, alpha, half)
//   24 BlitPlainXlatAlpha(whole, alpha)        49 BlitTransLucent25AlphaZReadWrite(whole, alpha, quarter)
// (entries 35 and 44, the plain alpha blitters "with depth test", are the
// class of entry 24 again: the executable has no such classes.)
// On an 8-bit surface (T = unsigned char) only 0 to 6 are made: 0
// BlitPlainXlat(table), 1 BlitTransXlat(table), 2
// BlitTransRemapDest(ByteColorData), 3 BlitTransZRemapXlat(zremap, table),
// 4, 5 and 6 BlitTransRemapXlat(ByteColorData, table).
//
// The run-length table, 16-bit (the classes take the arguments of the
// class without "RLE"; graphics/rleblitters.h has those without the alpha
// buffer, 0 to 20, graphics/rlealphablitters.h those with it, 21 to 38):
//    0 RLEBlitTransXlat            13 ..Lucent50ZReadWarp        26 RLEBlitTransXlatAlphaZRead
//    1 RLEBlitTransDarken          14 ..Lucent25ZReadWarp        27 ..ZRemapXlatAlphaZRead
//    2 RLEBlitTransZRemapXlat      15 RLEBlitTransXlatZReadWrite 28 ..Lucent75AlphaZRead
//    3 RLEBlitTransLucent75        16 ..ZRemapXlatZReadWrite     29 ..Lucent50AlphaZRead
//    4 RLEBlitTransLucent50        17 ..DarkenZReadWrite         30 ..Lucent25AlphaZRead
//    5 RLEBlitTransLucent25        18 ..Lucent75ZReadWrite       31 ..Lucent75AlphaZReadWarp
//    6 RLEBlitTransXlatZRead       19 ..Lucent50ZReadWrite       32 ..Lucent50AlphaZReadWarp
//    7 ..ZRemapXlatZRead           20 ..Lucent25ZReadWrite       33 ..Lucent25AlphaZReadWarp
//    8 ..DarkenZRead               21 RLEBlitTransXlatAlpha      34 RLEBlitTransXlatAlphaZReadWrite
//    9 ..Lucent75ZRead             22 ..ZRemapXlatAlpha          35 ..ZRemapXlatAlphaZReadWrite
//   10 ..Lucent50ZRead             23 ..Lucent75Alpha            36 ..Lucent75AlphaZReadWrite
//   11 ..Lucent25ZRead             24 ..Lucent50Alpha            37 ..Lucent50AlphaZReadWrite
//   12 ..Lucent75ZReadWarp         25 ..Lucent25Alpha            38 ..Lucent25AlphaZReadWrite
// and 8-bit: 0 RLEBlitTransXlat, 1 RLEBlitTransRemapDest, 2
// RLEBlitTransZRemapXlat, 3 to 5 RLEBlitTransRemapXlat, then the same six
// with ZRead at 6 to 11 and with ZReadWrite at 15 to 20.
class ConvertClass
{
public:
	// The tables for `palette` on `surface` (only its bytes per pixel are
	// asked for), `shadeCount` levels (at least one).
	//
	// 16-bit: FullColorData holds shadeCount rows of 256 pixels, built by
	// Drawing::BuildShadedPalette (row i is the palette at i * 2 /
	// (shadeCount - 1) of its brightness) unless `skipBlitters` is set, in
	// which case the rows are left as allocated (zero here) for the caller
	// to fill; the two translucency masks are copied from the display's.
	//
	// 8-bit: ByteColorData[i] is the entry of `palette` nearest to colour
	// i of `palette` at half its value; FullColorData holds shadeCount
	// rows of 256 indices into `eightBitPalette`: the nearest entry to
	// colour i of `palette` with its value scaled by 2 * row /
	// (shadeCount - 1) (kept in a byte, so more than double brightness
	// wraps), or, with a single row, to the colour as it is. Entry 0 of
	// every table is 0. The masks are not set (zero here; whatever the
	// block held in the executable).
	//
	// PaletteData points at row (shadeCount - 1) / 2. Unless
	// `skipBlitters` is set the blitters are made. The object appends
	// itself to Array (when the vector takes it).
	ConvertClass(BytePalette const & palette, BytePalette const & eightBitPalette, Surface * surface,
		int shadeCount, bool skipBlitters);

	// Slot 0 (+0x00): frees the blitters and both tables and leaves Array.
	virtual ~ConvertClass();

	// (?) Makes every blitter of the two tables for this object's pixel
	// size (see the class comment). Nothing is freed first: the tables are
	// expected empty. Named by behavior.
	void AllocateBlitters();

	// (?) Frees every blitter and clears both tables. Named by behavior.
	void DeleteBlitters();

	// The blitter for drawing an uncompressed shape with `flags`; the
	// blitters are made first when there are none (Blitters[0] is null).
	// YRpp declares both selectors const. ZRemap decides first, then the
	// translucency (25, 50 or 75 percent), then Darken, then the rest;
	// within each the depth mode (ZReadWrite, else either ZRead bit) and
	// Alpha pick the entry. A plain draw with a depth test is answered
	// with the transparent blitter of that depth mode: entries 7, 17, 35
	// and 44 are never answered (kept). On an 8-bit surface only entries
	// 0 to 6 exist; the others answer null.
	Blitter * SelectPlainBlitter(BlitterFlags flags);

	// The same for a run-length compressed shape.
	RLEBlitter * SelectRLEBlitter(BlitterFlags flags);

	// (?) For when the display's pixel format has changed: in every
	// 16-bit object of Array the first 256 pixels of FullColorData are
	// taken apart with the old shifts given and packed again with the
	// display's current ones (drawing/drawing.h), the two masks are copied
	// anew and the blitters remade. Each old component is the pixel
	// shifted right by its `...Left` count (as 16 bits), of which the low
	// byte is shifted left by its `...Right` count (as 8 bits). Only row 0
	// of a table with several rows is repacked (kept). Named by behavior;
	// a __fastcall in the executable.
	static void RepackAll(int oldRedRight, int oldRedLeft, int oldGreenRight, int oldGreenLeft, int oldBlueRight,
		int oldBlueLeft);

	// Reads the 768-byte palette file `fileName` (6 bits a component: each
	// byte is shifted left by two) into a new BytePalette stored in
	// `palette`, and stores in `convert` a new ConvertClass of one shade
	// for it on ScreenSurface::Alternate. Nothing is stored when the file
	// cannot be read. A __fastcall in the executable.
	static void CreateFromFile(char const * fileName, BytePalette *& palette, ConvertClass *& convert);

	static DynamicVectorClass<ConvertClass *> Array; // 0x89ECF8

	int BytesPerPixel = 0;                  // +0x04
	Blitter * Blitters[50] = {};            // +0x08
	RLEBlitter * RLEBlitters[39] = {};      // +0xD0
	int ShadeCount = 0;                     // +0x16C
	void * FullColorData = nullptr;         // +0x170  ShadeCount rows of 256 pixels (or bytes)
	void * PaletteData = nullptr;           // +0x174  the middle row of FullColorData
	unsigned char * ByteColorData = nullptr; // +0x178  8-bit surfaces only: 256 bytes
	unsigned char * CurrentZRemap = nullptr; // +0x17C  set right before drawing (YRpp); the ZRemap blitters hold its address
	unsigned HalfTranslucencyMask = 0;      // +0x180  16-bit surfaces only
	unsigned QuatTranslucencyMask = 0;      // +0x184
};
