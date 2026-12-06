#pragma once

// ColorStruct itself (an 8-bit-per-channel color, YRpp BasicStructures.h) is
// the shared definition in runtime/structures.h; this file holds the
// executable's own operations on it, converted from gamemd 0x661020 /
// 0x661190 / 0x6612C0. They are __thiscall members in the original; free
// functions here because the shared aggregate takes its operations as free
// functions.
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

// Not functions of the executable: the three channels compared, which its
// vector code for three-byte colours (the instantiations over RGBClass,
// ParticleTypeClass::ColorList among them) does inline.
inline bool operator==(ColorStruct const & left, ColorStruct const & right)
{
	return left.R == right.R && left.G == right.G && left.B == right.B;
}
inline bool operator!=(ColorStruct const & left, ColorStruct const & right)
{
	return !(left == right);
}

// Moves `color` ratio/256 of the way toward `toward`, each channel rounded
// toward zero; only the low byte of `ratio` counts. (?) Named by behavior.
void AdjustColor(ColorStruct & color, int ratio, ColorStruct const & toward);

// (?) Sets `result` to `from` * (1 - amount) + `to` * amount, each channel
// held to 0..255 and truncated. Returns `result`. Named by behavior.
ColorStruct * BlendColors(ColorStruct * result, ColorStruct const * from, ColorStruct const * to, float amount);

// (?) A colour as hue, saturation and value, one byte each: what
// ColorToHSV (0x6613A0) writes. Named by behavior.
struct HSVColor
{
	unsigned char Hue;        // +0x00
	unsigned char Saturation; // +0x01
	unsigned char Value;      // +0x02
};

// The three bytes compared. Not a function of the executable: == is
// inline wherever it is used (0x5175D0 is a one-instruction endless loop,
// not ==; its caller 0x5175E0 is not converted).
inline bool operator==(HSVColor const & left, HSVColor const & right)
{
	return left.Hue == right.Hue && left.Saturation == right.Saturation && left.Value == right.Value;
}
// (?) Whether any of the three bytes differ; a __thiscall member (the
// executable's class name is HSVClass), free here like ==.
// VectorClass<HSVClass>'s operator== (0x6281F0, not converted) calls it on
// each element.
bool operator!=(HSVColor const & left, HSVColor const & right);

// The colour vectors' searches and resizes are the executable's own, not
// the templates' (src/convert/schemetable.cpp; why in
// convert/colorscheme.h). Declared here beside the type too, so that no
// file using the vectors without that header makes the templates' own
// (two definitions: the Windows linker refuses them, the ELF one quietly
// kept one).
template<>
int VectorClass<HSVColor>::FindItemIndex(HSVColor const & item) const;
template<>
int DynamicVectorClass<HSVColor>::FindItemIndex(HSVColor const & item) const;
template<>
bool VectorClass<HSVColor>::SetCapacity(int capacity, HSVColor * items);
template<>
bool DynamicVectorClass<HSVColor>::SetCapacity(int capacity, HSVColor * items);

// (?) How far apart two colours are: 2 * |red| + 4 * |green| + 3 * |blue|
// of the channel differences. Named by behavior.
int ColorDistance(ColorStruct const & color, ColorStruct const & other);

// (?) The index of the entry of the 256-colour `palette` nearest to
// `color` by ColorDistance; the first one of several equally near.
// Named by behavior; a member of the palette (256 ColorStructs) in the
// executable.
int ClosestPaletteIndex(ColorStruct const * palette, ColorStruct const & color);

// (?) `color` as hue, saturation and value. Value is the largest channel;
// saturation (largest - smallest) * 255 / largest; the hue runs 0..255
// round the circle red, yellow, green, cyan, blue, magenta in six parts of
// 256 / 6 each. Black and greys have hue 0 and saturation 0. Named by
// behavior.
void ColorToHSV(ColorStruct const & color, HSVColor * result);

// (?) Sets `result` to `color` * `factor`, each channel held to 0..255 and
// truncated. Returns `result`. Named by behavior.
ColorStruct * ScaleColor(ColorStruct * result, ColorStruct const * color, float factor);
