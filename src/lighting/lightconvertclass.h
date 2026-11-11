#pragma once

#include "convert/convertclass.h"

// A ConvertClass whose rows are the palette under a coloured light (YRpp
// ConvertClass.h, class LightConvertClass, 0x1B4 bytes): row 0 is dark, the
// last row is the palette at twice the light's colour. The terrain is drawn
// through these, one object per distinct light colour (InitLightConvert),
// and so are the house-coloured palettes (ColorScheme).
//
// The vtable (0x7ED0A4) has two slots: the destructor and UpdateColors.
class LightConvertClass : public ConvertClass
{
public:
	// The tables for `palette1` under the light (`red`, `green`, `blue`),
	// in thousandths. ConvertClass's constructor is told to skip its own
	// fill and the blitters (so it lists the object in ConvertClass::Array
	// and, on a 16-bit surface, leaves the rows for UpdateColors); then
	// the fields are stored (both colours start as the light given) and
	// UpdateColors fills the rows:
	// - with the light given, untinted, when no screen effect runs;
	// - else tinted with the scenario's colour for the effect, each
	//   component times 1000 / 100: the lightning storm's
	//   (ScenarioClass::IonLighting), else the nuclear flash's while it
	//   fades in or the chrono effect runs (NukeLighting), else the
	//   psychic dominator's (DominatorLighting). In that case a light of
	//   red -1 is first replaced by (1000, 1000, 1000).
	// `indexesToIgnore` is the 256 bytes saying which colours take the
	// light (see UpdateColors); null picks DefaultTinted. The display's
	// colour mode is fetched into ColorMode the first time. Unless
	// `skipBlitters` is set the blitters are made at the end. The object
	// does not list itself in LightConvertClass::Array (InitLightConvert
	// does that).
	LightConvertClass(BytePalette const * palette1, BytePalette const * palette2, Surface * surface, int red,
		int green, int blue, bool skipBlitters, unsigned char const * indexesToIgnore, int shadeCount);

	// Slot 0 (+0x00): nothing of its own, then ConvertClass's. The object
	// is not taken out of LightConvertClass::Array (kept).
	~LightConvertClass() override;

	// Slot 1 (+0x04). Fills all ShadeCount rows of FullColorData for a
	// light of (`red`, `green`, `blue`) thousandths, each held to 0..2000.
	// With `tinted` the light is remembered in Color2 and Tinted is set,
	// else it is remembered in Color1 and Tinted cleared; a `red` of -1
	// uses the remembered colour of that kind instead (and leaves `green`
	// and `blue` unread).
	//
	// A colour i whose IndexesToIgnore[i] is not zero takes the light: in
	// row n its components are multiplied by the light's times 2 n /
	// (ShadeCount - 1) (16.16 fixed point: twice the light in the last
	// row). The other colours are not lit: they are multiplied by a plain
	// factor that rises from 0 in row 0 to 1 in row `fade` and stays 1
	// above it, where fade is ShadeCount * 30 / 200 - 1, at least 0 and at
	// most (ShadeCount - 1) / 2. With a single row the light is applied
	// once and the plain factor is 1. Entry 0 of every row is 0.
	//
	// The row is built by the palette tinter for the display's ColorMode
	// (graphics/paletteblitters.h: 0 Tint555, 1 Tint556, 2 Tint565, 3
	// Tint655); any other mode packs with the display's shifts
	// (drawing/drawing.h), each component cut to 255.
	virtual void UpdateColors(int red, int green, int blue, bool tinted);

	// The object for terrain under the light (`red`, `green`, `blue`): the
	// first of Array for a light of exactly (1000, 1000, 1000) when there
	// is one; else the light is passed through
	// ScenarioClass::ScenarioLighting and the entry of Array from the
	// second on with that Color1 is answered; else a new one is made from
	// FileSystem::ISOx_PAL and TEMPERAT_PAL on ScreenSurface::Primary with
	// 27 rows when the three components sum to less than 2000 and 53
	// otherwise, with blitters only when it is the first, and appended to
	// Array (a null one too). Null without a primary surface. The first
	// entry's colour is never compared (kept). A __fastcall in the
	// executable.
	static LightConvertClass * InitLightConvert(int red, int green, int blue);

	// (?) Starts the terrain lights afresh: every object of Array is
	// deleted and removed, a plain one (ISOx_PAL and TEMPERAT_PAL on
	// ScreenSurface::Primary, light (1000, 1000, 1000), 53 rows, with
	// blitters) is made and appended (a null one too), the map's stand-in
	// cell (MapClass::InvalidCell) takes it with plain numbers
	// (CellClass::InitLightConvert) and every cell of the map forgets its
	// LightConvert. Defined in cell/celllighting.cpp. Named by behavior.
	static void ResetAll();

	// False while scenario/scenarioclass.h does not declare the three
	// effect colours the constructor reads (see lightconvertclass.cpp):
	// until then a constructor call during a screen effect stops the
	// program with a message naming them.
	static bool const HasScenarioEffectTints;

	static DynamicVectorClass<LightConvertClass *> Array; // 0x87F698

	// (?) The display's colour mode as Drawing::GetColorMode gave it the
	// first time an object was made; -1 before. Named by behavior.
	static int ColorMode; // 0x829D20

	// (?) The table a null `indexesToIgnore` stands for: 256 ones, every
	// colour takes the light. Named by behavior.
	static unsigned char const DefaultTinted[256]; // 0x829C20

	BytePalette const * UsedPalette1 = nullptr;      // +0x188  the colours the rows are made from
	BytePalette const * UsedPalette2 = nullptr;      // +0x18C
	unsigned char const * IndexesToIgnore = nullptr; // +0x190  YRpp's name: non-zero for a colour that takes the light
	int RefCount = 0;                                // +0x194
	int Color1[3] = {};                              // +0x198  YRpp TintStruct (red, green, blue): the untinted light
	int Color2[3] = {};                              // +0x1A4  the tinted light
	bool Tinted = false;                             // +0x1B0
};
