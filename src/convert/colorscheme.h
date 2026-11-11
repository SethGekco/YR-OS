#pragma once

#include "convert/bytepalette.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class ConvertClass;
class LightConvertClass;
class Surface;

// A house colour (YRpp ColorScheme.h, the [Colors] of the rules; 0x33C
// bytes): a palette whose entries 16 to 31 are sixteen shades of the base
// colour, and the LightConvertClass that draws through it. Most schemes
// exist twice, once per shade count (YRpp: 1 and 53); the pair of name and
// shade count identifies one. Every scheme the game makes lists itself in
// Array.
//
// The base colour's three bytes are hue, saturation and value, not red,
// green and blue (YRpp declares a ColorStruct; the shade code hands the
// bytes to HsvColor::ToRgb).
//
// (color/colorscheme.h holds PlayerColorToColorScheme, the table that maps
// a player colour slot to an index into Array.)
class ColorScheme
{
public:
	// (?) A scheme with a black palette, no name, no LightConvert and a
	// shade count of 1; the index fields from +0x314 on are left as the
	// block held them (zero here). It appends itself to Array (when the
	// vector takes it) and ArrayIndex becomes Array's count afterwards.
	ColorScheme();

	// The scheme `id` (a copy of the name is kept): Colors becomes `pal1`
	// with the sixteen shades of `baseColor` at 16 to 31, and LightConvert
	// a new LightConvertClass of `shadeCount` rows over Colors and `pal2`
	// on ScreenSurface::Primary, lit (1000, 1000, 1000), where the light
	// applies to every colour but 240 to 254 (RemapTinted). With
	// `addToArray` the scheme appends itself to Array (when the vector
	// takes it) and ArrayIndex becomes Array's count afterwards: one more
	// than its index (YRpp notes the same); without, ArrayIndex is left as
	// the block held it (zero here).
	ColorScheme(char const * id, ColorStruct const & baseColor, BytePalette const & pal1, BytePalette const & pal2,
		int shadeCount, bool addToArray);

	// Frees the name and the LightConvert and leaves Array.
	~ColorScheme();

	ColorScheme(ColorScheme const &) = delete;
	ColorScheme & operator=(ColorScheme const &) = delete;

	// (?) Throws the LightConvert away and makes it again, over `pal1`
	// and `pal2` as the constructor does, lit (`red`, `green`, `blue`).
	// Named by behavior.
	void RemakeLightConvert(BytePalette const * pal1, BytePalette const * pal2, int red, int green, int blue);

	// (?) What the constructor makes its LightConvert with: `colors`
	// becomes a copy of `source` whose entries 16 to 31 are the shades of
	// `baseColor` (see Shade), then a new LightConvertClass over `colors`
	// and `pal2` on `surface` with `shadeCount` rows, lit (`red`, `green`,
	// `blue`), blitters made, `indexesToIgnore` as given. Null when the
	// block cannot be had. A __fastcall in the executable (`baseColor` in
	// ECX, `source` in EDX). Named by behavior.
	static LightConvertClass * MakeLightConvert(ColorStruct const * baseColor, BytePalette const * source,
		BytePalette const * pal2, BytePalette * colors, Surface * surface, int shadeCount, int red, int green,
		int blue, unsigned char const * indexesToIgnore);

	// (?) The same shades in a copy of `source` kept on the stack, which
	// is also stored in `colorsOut` when that is given; answers a new
	// ConvertClass of one row over the copy and `eightBitPalette` on
	// `surface`, blitters made. Null when the block cannot be had. A
	// __fastcall in the executable; nothing in the pseudocode calls it.
	// Named by behavior.
	static ConvertClass * MakeConvert(ColorStruct const * baseColor, BytePalette const * source,
		BytePalette const * eightBitPalette, Surface * surface, BytePalette * colorsOut);

	// The index in Array of the scheme `id` with `shadeCount` rows; when
	// there is none it is made (with the arguments given, listed) and its
	// index answered. YRpp declares the result a pointer; the executable
	// answers the index. A __fastcall in the executable (`id` in ECX,
	// `baseColor` in EDX).
	static int FindByName(char const * id, ColorStruct const & baseColor, BytePalette const & pal1,
		BytePalette const & pal2, int shadeCount);

	// The scheme `id` with `shadeCount` rows, or null. A __fastcall in the
	// executable (YRpp spells it inline).
	static ColorScheme * Find(char const * id, int shadeCount);

	// Its index in Array, or -1.
	static int FindIndex(char const * id, int shadeCount);

	// (?) The colours a scheme's light applies to (the executable's bytes
	// at 0x83E1AC): every one but 240 to 254. Named by behavior.
	static unsigned char const RemapTinted[256];

	static DynamicVectorClass<ColorScheme *> Array; // 0xB054D0 (items 0xB054D4, count 0xB054E0)

	int ArrayIndex = 0;                        // +0x000  one more than the index in Array
	BytePalette Colors;                        // +0x004
	char * ID = nullptr;                       // +0x304  a malloc'ed copy
	ColorStruct BaseColor{0, 0, 0};            // +0x308  hue, saturation, value
	LightConvertClass * LightConvert = nullptr; // +0x30C
	int ShadeCount = 0;                        // +0x310
	// Ten palette entries of the shade range, fixed by the constructor
	// (the default constructor leaves them alone); the drawing code picks
	// the pixel of one of them from LightConvert's middle row. Only
	// MainShadeIndex has a name in YRpp.
	int unknown_314 = 0;                       // +0x314  16; CellClass 0x47BDB0 reads the pixel of this entry
	int unknown_318 = 0;                       // +0x318  15
	int unknown_31C = 0;                       // +0x31C  25
	int unknown_320 = 0;                       // +0x320  24
	int unknown_324 = 0;                       // +0x324  22
	int unknown_328 = 0;                       // +0x328  16
	int unknown_32C = 0;                       // +0x32C  19
	int MainShadeIndex = 0;                    // +0x330  16
	int unknown_334 = 0;                       // +0x334  16
	int unknown_338 = 0;                       // +0x338  21
};

// The schemes made for one extra palette, by the palette's name (YRpp
// ColorScheme.h; the executable keeps these in a hash table), 0x104 bytes.
struct SchemeNode
{
	// (?) Destroys and frees every scheme of Schemes (null entries are
	// passed over), then frees the vector itself and clears the pointer.
	// Nothing without a vector. Named by behavior.
	void DeleteSchemes();

	char Name[256] = {};                                  // +0x000
	DynamicVectorClass<ColorScheme *> * Schemes = nullptr; // +0x100
};
