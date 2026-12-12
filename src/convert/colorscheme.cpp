#include "convert/colorscheme.h"

#include "convert/convertclass.h"
#include "lighting/lightconvertclass.h"
#include "runtime/color.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "text/stricmp.h"

#include <cstdlib>
#include <cstring>
#include <new>

// Defined by value until the generator emits its initializer (0x68C330: the
// empty vector growing by 10).
// gamemd 0x68C330 ColorScheme::Array initializer (?)
// gamemd 0x68C370 ColorScheme::Array exit routine (?)
DynamicVectorClass<ColorScheme *> ColorScheme::Array; // 0xB054D0
// gamemd 0x40D8E0 FileSystem::UnitPalette initializer (?)
BytePalette FileSystem::UnitPalette; // 0x886380

// The executable's bytes at 0x83E1AC: 240 ones, fifteen zeros, a one.
unsigned char const ColorScheme::RemapTinted[256] = { // 0x83E1AC
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
};

namespace {

// _strdup (0x7D5408): a malloc'ed copy, or null for a null name (its own
// check).
char * Duplicate(char const * text)
{
	if (text == nullptr) {
		return nullptr;
	}
	std::size_t const size = std::strlen(text) + 1;
	char * const copy = static_cast<char *>(std::malloc(size));
	if (copy != nullptr) {
		std::memcpy(copy, text, size);
	}
	return copy;
}

// The sixteen shades of a base colour, written to entries 16 to 31 of
// `colors`: the code MakeLightConvert and MakeConvert both carry inline.
// `hue`, `saturation` and `value` are the base colour's three bytes, read
// by the caller before it copies the palette. Shade i keeps the hue; its
// saturation is the base's times sin(0.8726646259971648 + i *
// 0.046542113386515455) (50 degrees, rising by 2 2/3 a shade) and its value
// the base's times cos(0.3490658503988659 + i * 0.08144869842640204) (20
// degrees, rising by 4 2/3 a shade), except that shade 0 uses
// 0.19634954084936207 (pi / 16) for the value. Both products are truncated
// and kept in a byte; the sine and cosine are the game's table ones, the
// arithmetic the x87's.
void Write_Shades(unsigned char hue, unsigned char saturation, unsigned char value, BytePalette * colors)
{
	double const saturationBase = saturation;
	double const valueBase = value;
	for (int i = 0; i < 0x10; ++i) {
		double valueAngle = FPU::Chop_Add(FPU::Chop_Multiply(i, 0.08144869842640204), 0.3490658503988659);
		double const saturationAngle = FPU::Chop_Add(FPU::Chop_Multiply(i, 0.046542113386515455), 0.8726646259971648);
		if (i == 0) {
			valueAngle = 0.19634954084936207;
		}
		HsvColor shade;
		shade.Saturation = static_cast<unsigned char>(FPU::Ftol(FPU::Chop_Multiply(Math::sin(saturationAngle), saturationBase)));
		shade.Hue = hue;
		shade.Value = static_cast<unsigned char>(FPU::Ftol(FPU::Chop_Multiply(Math::cos(valueAngle), valueBase)));
		ColorStruct rgb;
		shade.ToRgb(&rgb);
		colors->Entries[(i + 0x10) & 0xFF] = rgb;
	}
}

// Whether a listed scheme is the one asked for: the names compared without
// case (_stricmp, 0x7C8D20), then the shade counts. The executable hands a
// null name (a null `id`, or a scheme without one) to _stricmp.
bool Is_Scheme(ColorScheme const * scheme, char const * id, int shadeCount)
{
	if constexpr (Fixes::Enabled) {
		// FIX ColorSchemeNullName: the executable compares a null name (a
		// null `id`, or a listed scheme without one) with _stricmp (a
		// fault); this matches nothing then.
		if (id == nullptr || scheme->ID == nullptr) {
			return false;
		}
	}
	return Game_stricmp(id, scheme->ID) == 0 && scheme->ShadeCount == shadeCount;
}

} // namespace

// gamemd 0x68C650 ColorScheme::ColorScheme() (?)
ColorScheme::ColorScheme()
{
	// Colors is zeroed entry by entry (the member's constructor), ID,
	// BaseColor and LightConvert are cleared (the member initializers).
	ShadeCount = 1;
	// DynamicVectorClass::AddItem, inline in the executable.
	Array.AddItem(this);
	ArrayIndex = Array.Count;
}

// gamemd 0x68C710 ColorScheme::ColorScheme(char const *, ColorStruct const &, BytePalette const &, BytePalette const &, int, bool)
ColorScheme::ColorScheme(char const * id, ColorStruct const & baseColor, BytePalette const & pal1,
	BytePalette const & pal2, int shadeCount, bool addToArray)
{
	ID = Duplicate(id);
	BaseColor = baseColor;
	LightConvert = nullptr;
	ShadeCount = shadeCount;
	unknown_314 = 0x10;
	unknown_318 = 0xF;
	unknown_31C = 0x19;
	unknown_320 = 0x18;
	unknown_324 = 0x16;
	unknown_328 = 0x10;
	unknown_32C = 0x13;
	MainShadeIndex = 0x10;
	unknown_334 = 0x10;
	unknown_338 = 0x15;
	LightConvert = MakeLightConvert(&BaseColor, &pal1, &pal2, &Colors, ScreenSurface::Primary, shadeCount, 1000,
		1000, 1000, RemapTinted);
	if (addToArray) {
		// DynamicVectorClass::AddItem, inline in the executable; the
		// count is stored whether or not the vector took the scheme.
		Array.AddItem(this);
		ArrayIndex = Array.Count;
	}
}

// gamemd 0x68C8D0 ColorScheme::~ColorScheme()
ColorScheme::~ColorScheme()
{
	if (ID != nullptr) {
		std::free(ID);
	}
	ID = nullptr;
	if (LightConvert != nullptr) {
		delete LightConvert; // slot 0 with flag 1
	}
	LightConvert = nullptr;
	// FindItemIndex through the vector's vtable, then RemoveItem inline.
	ColorScheme * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1) {
		Array.RemoveItem(index);
	}
}

// gamemd 0x68C860 ColorScheme::RemakeLightConvert(BytePalette const *, BytePalette const *, int, int, int) (?)
void ColorScheme::RemakeLightConvert(BytePalette const * pal1, BytePalette const * pal2, int red, int green, int blue)
{
	if (LightConvert != nullptr) {
		delete LightConvert; // slot 0 with flag 1
		LightConvert = nullptr;
	}
	LightConvert = MakeLightConvert(&BaseColor, pal1, pal2, &Colors, ScreenSurface::Primary, ShadeCount, red, green,
		blue, RemapTinted);
}

// gamemd 0x68C3B0 ColorScheme::MakeLightConvert(ColorStruct const *, BytePalette const *, BytePalette const *, BytePalette *, Surface *, int, int, int, int, unsigned char const *) (?)
LightConvertClass * ColorScheme::MakeLightConvert(ColorStruct const * baseColor, BytePalette const * source,
	BytePalette const * pal2, BytePalette * colors, Surface * surface, int shadeCount, int red, int green, int blue,
	unsigned char const * indexesToIgnore)
{
	// The base colour's bytes are read before the palette is copied.
	unsigned char const hue = baseColor->R;
	unsigned char const saturation = baseColor->G;
	unsigned char const value = baseColor->B;
	*colors = *source; // BytePalette::operator= (0x6260D0)
	Write_Shades(hue, saturation, value, colors);
	return new (std::nothrow) LightConvertClass(colors, pal2, surface, red, green, blue, false, indexesToIgnore,
		shadeCount);
}

// gamemd 0x68C500 ColorScheme::MakeConvert(ColorStruct const *, BytePalette const *, BytePalette const *, Surface *, BytePalette *) (?)
ConvertClass * ColorScheme::MakeConvert(ColorStruct const * baseColor, BytePalette const * source,
	BytePalette const * eightBitPalette, Surface * surface, BytePalette * colorsOut)
{
	unsigned char const hue = baseColor->R;
	unsigned char const saturation = baseColor->G;
	unsigned char const value = baseColor->B;
	BytePalette colors(*source); // the 0x300 bytes, copied inline
	Write_Shades(hue, saturation, value, &colors);
	if (colorsOut != nullptr) {
		*colorsOut = colors; // BytePalette::operator= (0x6260D0)
	}
	return new (std::nothrow) ConvertClass(colors, *eightBitPalette, surface, 1, false);
}

// gamemd 0x68C9C0 ColorScheme::FindByName(char const *, ColorStruct const &, BytePalette const &, BytePalette const &, int)
int ColorScheme::FindByName(char const * id, ColorStruct const & baseColor, BytePalette const & pal1,
	BytePalette const & pal2, int shadeCount)
{
	for (;;) {
		for (int i = 0; i < Array.Count; ++i) {
			if (Is_Scheme(Array.Items[i], id, shadeCount)) {
				return i;
			}
		}
		// Not listed: one is made and the search starts over, which then
		// finds it.
		ColorScheme * const made = new (std::nothrow) ColorScheme(id, baseColor, pal1, pal2, shadeCount, true);
		// The executable searches and makes schemes forever when the block
		// cannot be had or when Array did not take the new scheme (a null
		// name faults in Is_Scheme first).
		if constexpr (Fixes::Enabled) {
			// FIX ColorSchemeFindByNameHang: the executable searches and
			// makes schemes forever (a hang, a scheme leaked each time)
			// when the scheme cannot be had, the list does not take it, or
			// the name is null; this frees a scheme that cannot be found
			// again and answers -1.
			if (made == nullptr) {
				return -1;
			}
			if (id == nullptr || Array.FindItemIndex(made) == -1) {
				delete made;
				return -1;
			}
		}
	}
}

// gamemd 0x68CA50 ColorScheme::Find(char const *, int)
ColorScheme * ColorScheme::Find(char const * id, int shadeCount)
{
	for (int i = 0; i < Array.Count; ++i) {
		if (Is_Scheme(Array.Items[i], id, shadeCount)) {
			return Array.Items[i];
		}
	}
	return nullptr;
}

// gamemd 0x68CAB0 ColorScheme::FindIndex(char const *, int)
int ColorScheme::FindIndex(char const * id, int shadeCount)
{
	for (int i = 0; i < Array.Count; ++i) {
		if (Is_Scheme(Array.Items[i], id, shadeCount)) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x626250 SchemeNode::SchemeNode(char const *, DynamicVectorClass<ColorScheme *> *) (?)
// (?) no caller in the executable.
SchemeNode::SchemeNode(char const * name, DynamicVectorClass<ColorScheme *> * schemes)
{
	if constexpr (Fixes::Enabled) {
		// FIX SchemeNodeNameBound: the executable copies the name with
		// strcpy (repne scasb, rep movs), unbounded, over Schemes and past
		// the 0x104-byte node for a name of 256 characters or more; this
		// cuts it to fit.
		std::strncpy(Name, name, sizeof Name - 1);
		Name[sizeof Name - 1] = '\0';
	} else {
		std::strcpy(Name, name);
	}
	Schemes = schemes; // +0x100
}

// gamemd 0x626370 SchemeNode::DeleteSchemes() (?)
// gamemd 0x626290 SchemeNode::DeleteSchemes() (?)
void SchemeNode::DeleteSchemes()
{
	if (Schemes == nullptr) {
		return;
	}
	// The count is read once; a scheme's destructor takes it out of
	// ColorScheme::Array, not out of this vector.
	int const count = Schemes->Count;
	for (int i = 0; i < count; ++i) {
		ColorScheme * const scheme = Schemes->Items[i];
		if (scheme != nullptr) {
			delete scheme; // the destructor (0x68C8D0), then the free
		}
	}
	delete Schemes; // slot 0 with flag 1
	Schemes = nullptr;
}

// gamemd 0x6262F0 SchemeNode::SetSchemes(DynamicVectorClass<ColorScheme *> *) (?)
// (?) no caller in the executable.
void SchemeNode::SetSchemes(DynamicVectorClass<ColorScheme *> * schemes)
{
	DeleteSchemes(); // in line: the old list cleared to null first
	Schemes = schemes; // +0x100
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for ColorScheme *: each is a template
// body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x6285F0 VectorClass<ColorScheme *>::~VectorClass() (deleting)
// gamemd 0x628640 DynamicVectorClass<ColorScheme *>::~DynamicVectorClass() (deleting)
template VectorClass<ColorScheme *>::~VectorClass();
// gamemd 0x627E10 VectorClass<ColorScheme *>::operator==(VectorClass<ColorScheme *> const &) const
template bool VectorClass<ColorScheme *>::operator==(VectorClass<ColorScheme *> const &) const;
// gamemd 0x627E50 VectorClass<ColorScheme *>::SetCapacity(int, ColorScheme * *)
template bool VectorClass<ColorScheme *>::SetCapacity(int, ColorScheme * *);
// gamemd 0x627F90 DynamicVectorClass<ColorScheme *>::SetCapacity(int, ColorScheme * *)
template bool DynamicVectorClass<ColorScheme *>::SetCapacity(int, ColorScheme * *);
// gamemd 0x627F00 VectorClass<ColorScheme *>::Clear()
template void VectorClass<ColorScheme *>::Clear();
// gamemd 0x627D20 DynamicVectorClass<ColorScheme *>::Clear()
template void DynamicVectorClass<ColorScheme *>::Clear();
// gamemd 0x627F30 VectorClass<ColorScheme *>::FindItemIndex(ColorScheme * const &) const
template int VectorClass<ColorScheme *>::FindItemIndex(ColorScheme * const &) const;
// gamemd 0x628040 DynamicVectorClass<ColorScheme *>::FindItemIndex(ColorScheme * const &) const
template int DynamicVectorClass<ColorScheme *>::FindItemIndex(ColorScheme * const &) const;
// gamemd 0x627F70 VectorClass<ColorScheme *>::GetItemIndex(ColorScheme * const *) const
// gamemd 0x627D50 VectorClass<ColorScheme *>::GetItemIndex(ColorScheme * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ColorScheme *>::GetItemIndex(ColorScheme * const *) const;
// gamemd 0x627D70 VectorClass<ColorScheme *>::GetItem(int) const
template ColorScheme * VectorClass<ColorScheme *>::GetItem(int) const;

// gamemd 0x68C960 ColorScheme::operator==(ColorScheme const &) const (?)
bool ColorScheme::operator==(ColorScheme const & other) const
{
	return Game_stricmp(ID, other.ID) == 0; // +0x304
}

// gamemd 0x68C990 ColorScheme::operator!=(ColorScheme const &) const (?)
bool ColorScheme::operator!=(ColorScheme const & other) const
{
	return Game_stricmp(ID, other.ID) != 0; // +0x304
}
