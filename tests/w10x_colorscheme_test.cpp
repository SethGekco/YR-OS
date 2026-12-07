// VERIFIES 0x68C650 (ColorScheme::ColorScheme())
// VERIFIES 0x68C710 (ColorScheme::ColorScheme(char const *, ...))
// VERIFIES 0x68C8D0 (ColorScheme::~ColorScheme)
// VERIFIES 0x68C860 (ColorScheme::RemakeLightConvert)
// VERIFIES 0x68C3B0 (ColorScheme::MakeLightConvert)
// VERIFIES 0x68C500 (ColorScheme::MakeConvert)
// VERIFIES 0x68C9C0 (ColorScheme::FindByName)
// VERIFIES 0x68CA50 (ColorScheme::Find)
// VERIFIES 0x68CAB0 (ColorScheme::FindIndex)
// VERIFIES 0x626370 (SchemeNode::DeleteSchemes)
//
// ColorScheme (convert/colorscheme.h).
//
// The sixteen shades of a base colour and the rows of the LightConvert made
// from them come from a small Python model: the shade loop of 0x68C3B0 from
// its disassembly (the x87 sums and products chopped, the game's sine table
// with its truncated index, the truncation to a byte, HsvColor::ToRgb) and
// the model of LightConvertClass::UpdateColors that
// tests/w10x_lightconvert_test.cpp uses; printed here as the shade colours
// and FNV-1a hashes of whole tables. The palettes are P[i] = (7 i + 3, 13 i
// + 50, 29 i + 101) and Q[i] = (5 i, 3 i + 17, 255 - i) modulo 256.
// Shade 0 of base (150, 200, 220) by hand: saturation 200 * sin(50
// degrees) = 153.2 -> 153, value 220 * cos(pi / 16) = 215.8 -> 215; shade
// 15 has saturation 200 * sin(90 degrees) = 200 and value 220 * cos(90
// degrees) = 0: black. The fields, the list handling and the searches are
// by hand.
#include "convert/colorscheme.h"

#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "lighting/lightconvertclass.h"
#include "runtime/fixes.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using Byte = unsigned char;
using Word = unsigned short;

class FakeSurface : public Surface
{
public:
	explicit FakeSurface(int bytesPerPixel) : BytesPerPixel(bytesPerPixel) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return BytesPerPixel; }
	int BytesPerPixel;
};

BytePalette MakeP()
{
	BytePalette palette;
	for (int i = 0; i < 256; ++i) {
		palette.Entries[i] = ColorStruct{static_cast<Byte>(i * 7 + 3), static_cast<Byte>(i * 13 + 50),
			static_cast<Byte>(i * 29 + 101)};
	}
	return palette;
}

BytePalette MakeQ()
{
	BytePalette palette;
	for (int i = 0; i < 256; ++i) {
		palette.Entries[i] = ColorStruct{static_cast<Byte>(i * 5), static_cast<Byte>(i * 3 + 17), static_cast<Byte>(255 - i)};
	}
	return palette;
}

unsigned Fnv(void const * data, std::size_t bytes)
{
	unsigned hash = 0x811C9DC5u;
	Byte const * p = static_cast<Byte const *>(data);
	for (std::size_t i = 0; i < bytes; ++i) {
		hash ^= p[i];
		hash *= 0x01000193u;
	}
	return hash;
}

unsigned TableHash(ConvertClass const & convert)
{
	return Fnv(convert.FullColorData, static_cast<std::size_t>(convert.ShadeCount) * 512);
}

void Set565()
{
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	Drawing::HalfbrightMask = 0x7BEF;
	Drawing::QuarterbrightMask = 0x39E7;
	Drawing::ColorMode = -1;
	LightConvertClass::ColorMode = -1;
}

bool Is(int const color[3], int red, int green, int blue)
{
	return color[0] == red && color[1] == green && color[2] == blue;
}

int CountBlitters(ConvertClass const & c)
{
	int count = 0;
	for (Blitter * blitter : c.Blitters) {
		count += blitter != nullptr;
	}
	return count;
}

// The base colours: hue, saturation, value.
ColorStruct const BaseA{150, 200, 220};
ColorStruct const BaseB{20, 255, 255};

// Their sixteen shades as red, green, blue (model).
Byte const ShadesA[16][3] = {
	{86, 146, 215},
	{75, 134, 199},
	{68, 126, 191},
	{61, 118, 182},
	{54, 109, 171},
	{48, 101, 160},
	{42, 91, 147},
	{35, 81, 133},
	{30, 71, 118},
	{25, 62, 103},
	{20, 52, 87},
	{16, 41, 70},
	{11, 31, 53},
	{7, 20, 35},
	{3, 10, 17},
	{0, 0, 0},
};
Byte const ShadesB[16][3] = {
	{250, 149, 58},
	{231, 134, 48},
	{222, 126, 40},
	{211, 116, 32},
	{199, 107, 25},
	{185, 97, 20},
	{170, 88, 15},
	{154, 78, 10},
	{137, 68, 7},
	{119, 58, 4},
	{101, 49, 2},
	{81, 39, 1},
	{61, 29, 0},
	{41, 19, 0},
	{20, 9, 0},
	{0, 0, 0},
};

BytePalette const P = MakeP();
BytePalette const Q = MakeQ();
FakeSurface Screen(2);

// `colors` is `source` with the shades at 16 to 31.
bool IsShaded(BytePalette const & colors, BytePalette const & source, Byte const shades[16][3])
{
	for (int i = 0; i < 256; ++i) {
		ColorStruct const & got = colors.Entries[i];
		if (i >= 16 && i < 32) {
			if (got.R != shades[i - 16][0] || got.G != shades[i - 16][1] || got.B != shades[i - 16][2]) {
				return false;
			}
		} else if (got.R != source.Entries[i].R || got.G != source.Entries[i].G || got.B != source.Entries[i].B) {
			return false;
		}
	}
	return true;
}

void TestMakeLightConvert()
{
	Set565();
	int const listed = ConvertClass::Array.Count;
	BytePalette colors(ColorStruct{9, 9, 9});
	BytePalette const before = P;
	LightConvertClass * const light = ColorScheme::MakeLightConvert(&BaseA, &P, &Q, &colors, &Screen, 2, 800, 900,
		1000, ColorScheme::RemapTinted);
	Check("make light: made", light != nullptr);
	Check("make light: colours are the source with the shades", IsShaded(colors, P, ShadesA));
	Check("make light: source untouched", std::memcmp(&before, &P, 0x300) == 0);
	if (light != nullptr) {
		Check("make light: palettes", light->UsedPalette1 == &colors && light->UsedPalette2 == &Q);
		Check("make light: rows, light, table", light->ShadeCount == 2 && Is(light->Color1, 800, 900, 1000)
			&& light->IndexesToIgnore == ColorScheme::RemapTinted && !light->Tinted);
		Check("make light: blitters made", CountBlitters(*light) == 50);
		Check("make light: table", TableHash(*light) == 0xC5702663u);
		Check("make light: listed as a ConvertClass", ConvertClass::Array.Count == listed + 1);
	}
	delete light;
	// The base colour may sit inside the palette being written: its bytes
	// are read first.
	BytePalette inside = P;
	inside.Entries[20] = BaseB;
	BytePalette const source = inside;
	LightConvertClass * const second = ColorScheme::MakeLightConvert(&inside.Entries[20], &source, &Q, &inside,
		&Screen, 1, 1000, 1000, 1000, ColorScheme::RemapTinted);
	Check("make light: base inside the palette", IsShaded(inside, source, ShadesB));
	delete second;
	Check("make light: unlisted", ConvertClass::Array.Count == listed);
}

void TestMakeConvert()
{
	Set565();
	int const listed = ConvertClass::Array.Count;
	BytePalette out(ColorStruct{9, 9, 9});
	ConvertClass * const convert = ColorScheme::MakeConvert(&BaseA, &P, &Q, &Screen, &out);
	Check("make convert: made", convert != nullptr);
	Check("make convert: the palette is handed out", IsShaded(out, P, ShadesA));
	if (convert != nullptr) {
		Check("make convert: one row with blitters", convert->ShadeCount == 1 && convert->BytesPerPixel == 2
			&& CountBlitters(*convert) == 50);
		// The row is the shaded palette as the display packs it.
		Check("make convert: row", TableHash(*convert) == 0xB000B8AAu);
		Word const * const row = static_cast<Word const *>(convert->FullColorData);
		// Shade 0 = (86, 146, 215): (86 >> 3) << 11 | (146 >> 2) << 5 |
		// 215 >> 3 = 0x5000 | 0x0480 | 0x1A.
		Check("make convert: shade 0 by hand", row[16] == 0x549A);
		Check("make convert: listed", ConvertClass::Array.Count == listed + 1);
	}
	delete convert;
	// Without a palette to hand out.
	ConvertClass * const quiet = ColorScheme::MakeConvert(&BaseA, &P, &Q, &Screen, nullptr);
	Check("make convert: no palette wanted", quiet != nullptr && TableHash(*quiet) == 0xB000B8AAu);
	delete quiet;
	Check("make convert: unlisted", ConvertClass::Array.Count == listed);
}

void TestConstructors()
{
	Set565();
	ScreenSurface::Primary = &Screen;
	int const schemes = ColorScheme::Array.Count;
	int const converts = ConvertClass::Array.Count;
	char name[8] = "Gold";
	ColorScheme * const gold = new ColorScheme(name, BaseA, P, Q, 3, true);
	Check("ctor: name copied", gold->ID != nullptr && gold->ID != name && std::strcmp(gold->ID, "Gold") == 0);
	Check("ctor: base colour", gold->BaseColor.R == 150 && gold->BaseColor.G == 200 && gold->BaseColor.B == 220);
	Check("ctor: colours", IsShaded(gold->Colors, P, ShadesA));
	Check("ctor: shade count", gold->ShadeCount == 3);
	Check("ctor: the ten entries", gold->unknown_314 == 16 && gold->unknown_318 == 15 && gold->unknown_31C == 25
		&& gold->unknown_320 == 24 && gold->unknown_324 == 22 && gold->unknown_328 == 16 && gold->unknown_32C == 19
		&& gold->MainShadeIndex == 16 && gold->unknown_334 == 16 && gold->unknown_338 == 21);
	Check("ctor: LightConvert", gold->LightConvert != nullptr);
	if (gold->LightConvert != nullptr) {
		LightConvertClass const & light = *gold->LightConvert;
		Check("ctor: LightConvert palettes", light.UsedPalette1 == &gold->Colors && light.UsedPalette2 == &Q);
		Check("ctor: LightConvert light and table", Is(light.Color1, 1000, 1000, 1000) && light.ShadeCount == 3
			&& light.IndexesToIgnore == ColorScheme::RemapTinted);
		Check("ctor: LightConvert blitters", CountBlitters(light) == 50);
		Check("ctor: LightConvert rows", TableHash(light) == 0x9821B3D9u);
		// The middle row: shade 0 under a light of 65535 / 65536 is (85,
		// 145, 214): 0x5000 | 0x0480 | 0x1A.
		Check("ctor: shade 0 in the middle row", static_cast<Word const *>(light.PaletteData)[16] == 0x549A);
	}
	// Listed, and ArrayIndex is the count afterwards: one more than the
	// index.
	Check("ctor: listed", ColorScheme::Array.Count == schemes + 1 && ColorScheme::Array.Items[schemes] == gold);
	Check("ctor: ArrayIndex is one too high", gold->ArrayIndex == schemes + 1);
	Check("ctor: one ConvertClass more", ConvertClass::Array.Count == converts + 1);

	// Not listed when not asked to; ArrayIndex is left alone (zero here).
	ColorScheme * const loose = new ColorScheme("Loose", BaseB, P, Q, 1, false);
	Check("ctor unlisted: not in the list", ColorScheme::Array.Count == schemes + 1 && loose->ArrayIndex == 0);
	Check("ctor unlisted: colours", IsShaded(loose->Colors, P, ShadesB));
	Check("ctor unlisted: rows", loose->LightConvert != nullptr && TableHash(*loose->LightConvert) == 0x44021FADu);

	// The default constructor: black, nameless, one shade, no
	// LightConvert, listed.
	ColorScheme * const blank = new ColorScheme;
	BytePalette const black;
	Check("default ctor: fields", std::memcmp(&blank->Colors, &black, 0x300) == 0 && blank->ID == nullptr
		&& blank->BaseColor.R == 0 && blank->BaseColor.G == 0 && blank->BaseColor.B == 0
		&& blank->LightConvert == nullptr && blank->ShadeCount == 1);
	Check("default ctor: listed", ColorScheme::Array.Count == schemes + 2 && ColorScheme::Array.Items[schemes + 1] == blank
		&& blank->ArrayIndex == schemes + 2);

	// RemakeLightConvert: the old object goes, a new one is made over the
	// palettes given with the light given; Colors follows the new source.
	gold->RemakeLightConvert(&Q, &P, 500, 600, 700);
	Check("remake: one ConvertClass for gold as before", ConvertClass::Array.Count == converts + 2);
	Check("remake: colours from the new source", IsShaded(gold->Colors, Q, ShadesA));
	Check("remake: LightConvert", gold->LightConvert != nullptr);
	if (gold->LightConvert != nullptr) {
		LightConvertClass const & light = *gold->LightConvert;
		Check("remake: palettes, light, rows", light.UsedPalette1 == &gold->Colors && light.UsedPalette2 == &P
			&& Is(light.Color1, 500, 600, 700) && light.ShadeCount == 3
			&& light.IndexesToIgnore == ColorScheme::RemapTinted);
		Check("remake: table", TableHash(light) == 0x3A2D3E25u);
	}
	// On a scheme without one it just makes one.
	blank->BaseColor = BaseB;
	blank->RemakeLightConvert(&P, &Q, 1000, 1000, 1000);
	Check("remake: from nothing", blank->LightConvert != nullptr && IsShaded(blank->Colors, P, ShadesB)
		&& blank->LightConvert->ShadeCount == 1 && TableHash(*blank->LightConvert) == 0x44021FADu);

	// The destructors: the LightConvert goes (its ConvertClass listing
	// with it), the scheme leaves the list and the gap closes.
	delete gold;
	Check("dtor: out of the list, gap closed", ColorScheme::Array.Count == schemes + 1
		&& ColorScheme::Array.Items[schemes] == blank);
	Check("dtor: LightConvert freed", ConvertClass::Array.Count == converts + 2);
	delete loose;
	Check("dtor: an unlisted scheme leaves the list alone", ColorScheme::Array.Count == schemes + 1
		&& ConvertClass::Array.Count == converts + 1);
	delete blank;
	Check("dtor: all gone", ColorScheme::Array.Count == schemes && ConvertClass::Array.Count == converts);
	ScreenSurface::Primary = nullptr;
}

void TestFind()
{
	Set565();
	ScreenSurface::Primary = &Screen;
	int const base = ColorScheme::Array.Count;
	ColorScheme * const blank = new ColorScheme; // no name: never matches
	if constexpr (!Fixes::Enabled) {
		// The executable hands a nameless scheme's null to _stricmp (a
		// fault): every scheme of the game has a name. FIX
		// ColorSchemeNullName matches nothing for it.
		blank->ID = static_cast<char *>(std::malloc(9));
		std::strcpy(blank->ID, "Nameless");
	}
	ColorScheme * const red1 = new ColorScheme("Red", BaseB, P, Q, 1, true);
	ColorScheme * const red53 = new ColorScheme("Red", BaseB, P, Q, 2, true);
	ColorScheme * const blue1 = new ColorScheme("Blue", BaseA, P, Q, 1, true);
	Check("find: listed", ColorScheme::Array.Count == base + 4);
	// Name without case, then the shade count.
	Check("find: by name and shades", ColorScheme::Find("Red", 1) == red1 && ColorScheme::Find("Red", 2) == red53
		&& ColorScheme::Find("Blue", 1) == blue1);
	Check("find: case does not matter", ColorScheme::Find("rEd", 2) == red53 && ColorScheme::Find("BLUE", 1) == blue1);
	Check("find: none", ColorScheme::Find("Blue", 2) == nullptr && ColorScheme::Find("Green", 1) == nullptr
		&& ColorScheme::Find("Re", 1) == nullptr);
	Check("find index: by name and shades", ColorScheme::FindIndex("Red", 1) == base + 1
		&& ColorScheme::FindIndex("red", 2) == base + 2 && ColorScheme::FindIndex("Blue", 1) == base + 3);
	Check("find index: none", ColorScheme::FindIndex("Blue", 2) == -1 && ColorScheme::FindIndex("Green", 1) == -1);
	if constexpr (Fixes::Enabled) {
		// The executable hands null names to _stricmp (a fault); FIX
		// ColorSchemeNullName matches nothing for them.
		Check("find: null name (fixed)", ColorScheme::Find(nullptr, 1) == nullptr
			&& ColorScheme::FindIndex(nullptr, 1) == -1);
	}

	// FindByName answers the index of a listed scheme and makes nothing.
	Check("find by name: listed", ColorScheme::FindByName("RED", BaseA, Q, Q, 2) == base + 2
		&& ColorScheme::Array.Count == base + 4);
	// One that is not listed is made with the arguments given, listed,
	// and its index answered.
	int const made = ColorScheme::FindByName("Blue", BaseA, P, Q, 2);
	Check("find by name: made", made == base + 4 && ColorScheme::Array.Count == base + 5);
	ColorScheme * const blue2 = ColorScheme::Array.Count == base + 5 ? ColorScheme::Array.Items[base + 4] : nullptr;
	if (blue2 != nullptr) {
		Check("find by name: the new scheme", std::strcmp(blue2->ID, "Blue") == 0 && blue2->ShadeCount == 2
			&& blue2->BaseColor.R == 150 && IsShaded(blue2->Colors, P, ShadesA) && blue2->LightConvert != nullptr
			&& blue2->LightConvert->UsedPalette2 == &Q && blue2->ArrayIndex == base + 5);
	}
	Check("find by name: found afterwards", ColorScheme::FindByName("blue", BaseB, Q, Q, 2) == made
		&& ColorScheme::Array.Count == base + 5);
	if constexpr (Fixes::Enabled) {
		// A null name: the executable faults (FIX ColorSchemeNullName
		// matches nothing) and then would make schemes forever; FIX
		// ColorSchemeFindByNameHang answers -1 and leaves nothing behind.
		int const converts = ConvertClass::Array.Count;
		Check("find by name: null name (fixed)", ColorScheme::FindByName(nullptr, BaseA, P, Q, 1) == -1
			&& ColorScheme::Array.Count == base + 5 && ConvertClass::Array.Count == converts);
		// A full list that may not grow: the executable makes schemes
		// forever; the fix answers -1 and leaves nothing behind.
		int const oldIncrement = ColorScheme::Array.CapacityIncrement;
		int const oldCapacity = ColorScheme::Array.Capacity;
		ColorScheme::Array.CapacityIncrement = 0;
		ColorScheme::Array.Capacity = ColorScheme::Array.Count;
		Check("find by name: the list cannot take it (fixed)", ColorScheme::FindByName("Green", BaseA, P, Q, 1) == -1
			&& ColorScheme::Array.Count == base + 5 && ConvertClass::Array.Count == converts);
		ColorScheme::Array.CapacityIncrement = oldIncrement;
		ColorScheme::Array.Capacity = oldCapacity;
	}

	delete blue2;
	delete blue1;
	delete red53;
	delete red1;
	delete blank;
	Check("find: cleaned up", ColorScheme::Array.Count == base);
	ScreenSurface::Primary = nullptr;
}

void TestSchemeNode()
{
	Set565();
	ScreenSurface::Primary = &Screen;
	int const converts = ConvertClass::Array.Count;
	int const schemes = ColorScheme::Array.Count;
	// Nothing without a vector.
	SchemeNode empty;
	empty.DeleteSchemes();
	Check("node: no vector", empty.Schemes == nullptr);

	SchemeNode node;
	std::strcpy(node.Name, "extra.pal");
	node.Schemes = new DynamicVectorClass<ColorScheme *>;
	// Three schemes and a null entry; one of them is also in the global
	// list, which its destructor leaves.
	node.Schemes->AddItem(new ColorScheme("One", BaseA, P, Q, 1, false));
	node.Schemes->AddItem(nullptr);
	node.Schemes->AddItem(new ColorScheme("Two", BaseB, P, Q, 1, true));
	node.Schemes->AddItem(new ColorScheme("Three", BaseA, P, Q, 2, false));
	Check("node: set up", ConvertClass::Array.Count == converts + 3 && ColorScheme::Array.Count == schemes + 1);
	node.DeleteSchemes();
	Check("node: vector freed and cleared", node.Schemes == nullptr);
	Check("node: every scheme destroyed", ConvertClass::Array.Count == converts
		&& ColorScheme::Array.Count == schemes);
	Check("node: name kept", std::strcmp(node.Name, "extra.pal") == 0);
	ScreenSurface::Primary = nullptr;
}

} // namespace

int main()
{
	TestMakeLightConvert();
	TestMakeConvert();
	TestConstructors();
	TestFind();
	TestSchemeNode();
	if (failures == 0) {
		std::printf("w10x_colorscheme_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
