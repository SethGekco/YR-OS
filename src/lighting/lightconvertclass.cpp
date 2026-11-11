#include "lighting/lightconvertclass.h"

#include "drawing/drawing.h"
#include "graphics/paletteblitters.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "super/chronoscreeneffect.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

// Defined by value until the generator emits its initializer (0x40C1B0: the
// empty vector growing by 10).
DynamicVectorClass<LightConvertClass *> LightConvertClass::Array; // 0x87F698

int LightConvertClass::ColorMode = -1; // 0x829D20

// The executable's bytes at 0x829C20: 256 ones.
unsigned char const LightConvertClass::DefaultTinted[256] = {
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
};

namespace {

// NEEDS ScenarioClass::IonLighting (+0x354C), ScenarioClass::NukeLighting
// (+0x3564) and ScenarioClass::DominatorLighting (+0x3580): YRpp's
// LightingStruct, whose first member is the colour the constructor reads
// (TintStruct Tint: red, green, blue ints at +0x00, +0x04, +0x08).
// scenario/scenarioclass.h does not declare them and is not this pass's
// file, so the reads below exist only once it does, under those names
// (MERGE: then the helpers can go). Both spellings of a TintStruct in this
// tree are taken: a struct with Red / Green / Blue, or int Tint[3].
template <typename Lighting>
void Read_Tint(Lighting const & lighting, int tint[3])
{
	if constexpr (requires { lighting.Tint.Red; lighting.Tint.Green; lighting.Tint.Blue; }) {
		tint[0] = lighting.Tint.Red;
		tint[1] = lighting.Tint.Green;
		tint[2] = lighting.Tint.Blue;
	} else {
		static_assert(requires { lighting.Tint[2]; },
			"ScenarioClass's effect lighting has a spelling lightconvertclass.cpp does not know");
		tint[0] = lighting.Tint[0];
		tint[1] = lighting.Tint[1];
		tint[2] = lighting.Tint[2];
	}
}

template <typename Scenario>
constexpr bool Has_Effect_Tints
	= requires(Scenario const * scenario) { scenario->IonLighting; scenario->NukeLighting; scenario->DominatorLighting; };

enum class ScreenEffect
{
	LightningStorm,
	NukeFlash,
	Dominator,
};

// The scenario's colour for a running screen effect. Nothing is invented
// while the fields are missing: the program stops with a message, as a
// pending seam does.
template <typename Scenario>
void Effect_Tint(Scenario const * scenario, ScreenEffect effect, int tint[3])
{
	if constexpr (Has_Effect_Tints<Scenario>) {
		switch (effect) {
		case ScreenEffect::LightningStorm:
			Read_Tint(scenario->IonLighting, tint); // +0x354C, +0x3550, +0x3554
			break;
		case ScreenEffect::NukeFlash:
			Read_Tint(scenario->NukeLighting, tint); // +0x3564, +0x3568, +0x356C
			break;
		case ScreenEffect::Dominator:
			Read_Tint(scenario->DominatorLighting, tint); // +0x3580, +0x3584, +0x3588
			break;
		}
	} else {
		(void)scenario;
		(void)effect;
		(void)tint;
		std::fputs("LightConvertClass::LightConvertClass (0x555DA0) NEEDS ScenarioClass::IonLighting (+0x354C), "
			"NukeLighting (+0x3564) and DominatorLighting (+0x3580)\n", stderr);
		std::abort();
	}
}

// A light component as the 16.16 factor of a row step: thousandths times
// 1000 (in 32 bits) times the double 0.065536 (0x7ED0B0) on the x87,
// truncated.
int Light_Factor(int thousandths)
{
	int const scaled = static_cast<int>(static_cast<unsigned>(thousandths) * 1000u);
	return FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(scaled), 0.065536));
}

// A component held to 0..2000 (2000 or more is 2000, 0 or less is 0).
int Clamp_Light(int value)
{
	if (value >= 2000) {
		value = 2000;
	}
	return value <= 0 ? 0 : value;
}

int Wrapping_Add(int a, int b)
{
	return static_cast<int>(static_cast<unsigned>(a) + static_cast<unsigned>(b));
}

int Wrapping_Multiply(int a, int b)
{
	return static_cast<int>(static_cast<unsigned>(a) * static_cast<unsigned>(b));
}

} // namespace

bool const LightConvertClass::HasScenarioEffectTints = Has_Effect_Tints<ScenarioClass>;

// gamemd 0x555DA0 LightConvertClass::LightConvertClass(BytePalette const *, BytePalette const *, Surface *, int, int, int, bool, unsigned char const *, int)
LightConvertClass::LightConvertClass(BytePalette const * palette1, BytePalette const * palette2, Surface * surface,
	int red, int green, int blue, bool skipBlitters, unsigned char const * indexesToIgnore, int shadeCount)
	: ConvertClass(*palette1, *palette2, surface, shadeCount, true)
{
	UsedPalette1 = palette1;
	UsedPalette2 = palette2;
	IndexesToIgnore = indexesToIgnore;
	RefCount = 0;
	Color1[0] = red;
	Color1[1] = green;
	Color1[2] = blue;
	Color2[0] = red;
	Color2[1] = green;
	Color2[2] = blue;
	Tinted = false;
	// Never true: ConvertClass's constructor makes it at least 1.
	if (ShadeCount < 1) {
		return;
	}
	if (indexesToIgnore == nullptr) {
		IndexesToIgnore = DefaultTinted;
	}
	if (ColorMode == -1) {
		ColorMode = Drawing::GetColorMode();
	}
	bool effectRuns = true;
	ScreenEffect effect = ScreenEffect::LightningStorm;
	if (LightningStorm::IsActive()) {
		effect = ScreenEffect::LightningStorm;
	} else if (NukeFlash::IsFadingIn() || ChronoScreenEffect::Active()) {
		effect = ScreenEffect::NukeFlash;
	} else if (PsyDom::Active()) {
		effect = ScreenEffect::Dominator;
	} else {
		effectRuns = false;
	}
	// The executable reads the effect's colour through the scenario
	// pointer unchecked; without a scenario the light is applied as if no
	// effect ran.
	if (effectRuns && ScenarioClass::Instance != nullptr) {
		if (red == -1) {
			Color1[0] = 1000;
			Color1[1] = 1000;
			Color1[2] = 1000;
		} else {
			Color1[0] = red;
			Color1[1] = green;
			Color1[2] = blue;
		}
		int tint[3] = {0, 0, 0};
		Effect_Tint(ScenarioClass::Instance, effect, tint);
		// Hundredths to thousandths: times 1000 in 32 bits, divided by
		// 100 signed.
		UpdateColors(Wrapping_Multiply(tint[0], 1000) / 100, Wrapping_Multiply(tint[1], 1000) / 100,
			Wrapping_Multiply(tint[2], 1000) / 100, true);
	} else {
		UpdateColors(red, green, blue, false);
	}
	if (!skipBlitters) {
		AllocateBlitters();
	}
}

// Restores the vtable, runs ConvertClass's body (0x490400), frees on flag
// 1.
// gamemd 0x556520 LightConvertClass::~LightConvertClass() (deleting)
LightConvertClass::~LightConvertClass()
{
}

// gamemd 0x556090 LightConvertClass::UpdateColors(int, int, int, bool)
void LightConvertClass::UpdateColors(int red, int green, int blue, bool tinted)
{
	if (ShadeCount < 1) {
		return;
	}
	if (IndexesToIgnore == nullptr) {
		IndexesToIgnore = DefaultTinted;
	}
	if (red != -1) {
		red = Clamp_Light(red);
		green = Clamp_Light(green);
		blue = Clamp_Light(blue);
	}
	int * const remembered = tinted ? Color2 : Color1;
	if (red == -1) {
		red = remembered[0];
		green = remembered[1];
		blue = remembered[2];
	} else {
		remembered[0] = red;
		remembered[1] = green;
		remembered[2] = blue;
	}
	Tinted = tinted;

	int const redFactor = Light_Factor(red);
	int const greenFactor = Light_Factor(green);
	int const blueFactor = Light_Factor(blue);

	// These three are worked out once; the loop reads ShadeCount again
	// after every row.
	int const count = ShadeCount;
	int const last = count - 1;
	int fade = Wrapping_Multiply(count, 30) / 200 - 1;
	if (fade <= 0) {
		fade = 0;
	}
	if (fade >= (last >> 1)) {
		fade = last >> 1;
	}

	// The executable writes ShadeCount rows of 512 bytes whatever the
	// surface's pixel size. On an 8-bit surface ConvertClass allocated
	// half of that, and the rest lands behind the block; here only the
	// bytes that fit are written.
	unsigned char * out = static_cast<unsigned char *>(FullColorData);
	long room = BytesPerPixel == 1 ? static_cast<long>(count) << 8 : static_cast<long>(count) << 9;

	int redSum = 0;
	int greenSum = 0;
	int blueSum = 0;
	int plainSum = 0;
	for (int shade = 0; shade <= ShadeCount - 1; ++shade) {
		int rowRed;
		int rowGreen;
		int rowBlue;
		int plain;
		if (ShadeCount < 2) {
			rowRed = redFactor;
			rowGreen = greenFactor;
			rowBlue = blueFactor;
			plain = 0x10000;
		} else {
			rowRed = redSum / last;
			rowGreen = greenSum / last;
			rowBlue = blueSum / last;
			if (shade > fade) {
				plain = 0x10000;
			} else if (fade == 0) {
				// Row 0 of a table of 2 to 13 rows: the executable divides
				// 0 by 0 here (a divide fault). The ramp has no length, so
				// the row is given the factor the ramp ends on.
				plain = 0x10000;
			} else {
				plain = plainSum / fade;
			}
		}

		unsigned short row[0x100];
		switch (ColorMode) {
		case 0:
			PaletteBlit::Tint555(&UsedPalette1->Entries[0].R, row, rowRed, rowGreen, rowBlue, plain, IndexesToIgnore);
			break;
		case 1:
			PaletteBlit::Tint556(&UsedPalette1->Entries[0].R, row, rowRed, rowGreen, rowBlue, plain, IndexesToIgnore);
			break;
		case 2:
			PaletteBlit::Tint565(&UsedPalette1->Entries[0].R, row, rowRed, rowGreen, rowBlue, plain, IndexesToIgnore);
			break;
		case 3:
			PaletteBlit::Tint655(&UsedPalette1->Entries[0].R, row, rowRed, rowGreen, rowBlue, plain, IndexesToIgnore);
			break;
		default:
			row[0] = 0;
			for (int i = 1; i < 0x100; ++i) {
				ColorStruct const & color = UsedPalette1->Entries[i];
				int r;
				int g;
				int b;
				if (IndexesToIgnore[i] == 0) {
					r = Wrapping_Multiply(color.R, plain);
					g = Wrapping_Multiply(color.G, plain);
					b = Wrapping_Multiply(color.B, plain);
				} else {
					r = Wrapping_Multiply(color.R, rowRed);
					g = Wrapping_Multiply(color.G, rowGreen);
					b = Wrapping_Multiply(color.B, rowBlue);
				}
				// Arithmetic shifts; only the top is cut (a negative
				// factor leaves a negative component, kept).
				r >>= 16;
				g >>= 16;
				b >>= 16;
				if (r >= 0xFF) {
					r = 0xFF;
				}
				if (g >= 0xFF) {
					g = 0xFF;
				}
				if (b >= 0xFF) {
					b = 0xFF;
				}
				row[i] = static_cast<unsigned short>(
					(static_cast<unsigned>(b >> (Drawing::BlueShiftRight & 0x1F)) << (Drawing::BlueShiftLeft & 0x1F))
					| (static_cast<unsigned>(g >> (Drawing::GreenShiftRight & 0x1F)) << (Drawing::GreenShiftLeft & 0x1F))
					| (static_cast<unsigned>(r >> (Drawing::RedShiftRight & 0x1F)) << (Drawing::RedShiftLeft & 0x1F)));
			}
			break;
		}
		long const bytes = room < static_cast<long>(sizeof(row)) ? room : static_cast<long>(sizeof(row));
		if (bytes > 0) {
			std::memcpy(out, row, static_cast<std::size_t>(bytes));
			out += bytes;
			room -= bytes;
		}

		redSum = Wrapping_Add(redSum, Wrapping_Multiply(redFactor, 2));
		greenSum = Wrapping_Add(greenSum, Wrapping_Multiply(greenFactor, 2));
		blueSum = Wrapping_Add(blueSum, Wrapping_Multiply(blueFactor, 2));
		plainSum = Wrapping_Add(plainSum, 0x10000);
	}
}

// gamemd 0x544E70 LightConvertClass::InitLightConvert(int, int, int)
LightConvertClass * LightConvertClass::InitLightConvert(int red, int green, int blue)
{
	if (ScreenSurface::Primary == nullptr) {
		return nullptr;
	}
	if (red == 1000 && green == 1000 && blue == 1000 && Array.Count != 0) {
		return Array.Items[0];
	}
	ScenarioClass::ScenarioLighting(&red, &green, &blue);
	// From the second entry on: the first one's colour is never looked at.
	for (int i = 1; i < Array.Count; ++i) {
		LightConvertClass * const convert = Array.Items[i];
		if (convert->Color1[0] == red && convert->Color1[1] == green && convert->Color1[2] == blue) {
			return convert;
		}
	}
	int const shadeCount = Wrapping_Add(Wrapping_Add(red, green), blue) < 2000 ? 0x1B : 0x35;
	LightConvertClass * const made = new (std::nothrow) LightConvertClass(&FileSystem::ISOx_PAL,
		&FileSystem::TEMPERAT_PAL, ScreenSurface::Primary, red, green, blue, Array.Count != 0, nullptr, shadeCount);
	// DynamicVectorClass::AddItem, inline in the executable; a null result
	// is appended as well.
	Array.AddItem(made);
	return made;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for LightConvertClass *: each is a template
// body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x40C4F0 VectorClass<LightConvertClass *>::~VectorClass() (deleting)
// gamemd 0x40C540 DynamicVectorClass<LightConvertClass *>::~DynamicVectorClass() (deleting)
template VectorClass<LightConvertClass *>::~VectorClass();
// gamemd 0x40C290 VectorClass<LightConvertClass *>::operator==(VectorClass<LightConvertClass *> const &) const
template bool VectorClass<LightConvertClass *>::operator==(VectorClass<LightConvertClass *> const &) const;
// gamemd 0x40C2D0 VectorClass<LightConvertClass *>::SetCapacity(int, LightConvertClass * *)
template bool VectorClass<LightConvertClass *>::SetCapacity(int, LightConvertClass * *);
// gamemd 0x40C410 DynamicVectorClass<LightConvertClass *>::SetCapacity(int, LightConvertClass * *)
template bool DynamicVectorClass<LightConvertClass *>::SetCapacity(int, LightConvertClass * *);
// gamemd 0x40C380 VectorClass<LightConvertClass *>::Clear()
template void VectorClass<LightConvertClass *>::Clear();
// gamemd 0x40C230 DynamicVectorClass<LightConvertClass *>::Clear()
template void DynamicVectorClass<LightConvertClass *>::Clear();
// gamemd 0x40C3B0 VectorClass<LightConvertClass *>::FindItemIndex(LightConvertClass * const &) const
template int VectorClass<LightConvertClass *>::FindItemIndex(LightConvertClass * const &) const;
// gamemd 0x40C4C0 DynamicVectorClass<LightConvertClass *>::FindItemIndex(LightConvertClass * const &) const
template int DynamicVectorClass<LightConvertClass *>::FindItemIndex(LightConvertClass * const &) const;
// gamemd 0x40C3F0 VectorClass<LightConvertClass *>::GetItemIndex(LightConvertClass * const *) const
// gamemd 0x40C260 VectorClass<LightConvertClass *>::GetItemIndex(LightConvertClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<LightConvertClass *>::GetItemIndex(LightConvertClass * const *) const;
// gamemd 0x40C280 VectorClass<LightConvertClass *>::GetItem(int) const
template LightConvertClass * VectorClass<LightConvertClass *>::GetItem(int) const;
