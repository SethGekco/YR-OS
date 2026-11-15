#include "color/colorstruct.h"

#include "runtime/fpu.h"

namespace {

// A channel value held to 0..255 and truncated, in the executable's order
// of tests: above 255 (or not a number) gives 255, below 0 gives 0.
unsigned char ClampChannel(double value)
{
	if (!(value <= 255.0)) {
		return 255;
	}
	if (value < 0.0) {
		return 0;
	}
	return static_cast<unsigned char>(FPU::Ftol(value));
}

// One channel of the blend: delta * ratio / 256 with the division rounded
// toward zero (the original adds 0xFF to a negative product before the
// arithmetic shift), added back to the channel. The sum is truncated to a
// byte, as the original's byte store does.
unsigned char Blend(unsigned char mine, unsigned char toward, int ratio)
{
	int product = (static_cast<int>(toward) - static_cast<int>(mine)) * ratio;
	int step = (product + ((product >> 31) & 0xFF)) >> 8;
	return static_cast<unsigned char>(step + mine);
}

} // namespace

// gamemd 0x6612C0 ColorStruct::Adjust(int ratio, ColorStruct const & toward)
// (?) named by behavior; a member in the original, free function AdjustColor here
void AdjustColor(ColorStruct & color, int ratio, ColorStruct const & toward)
{
	ratio &= 0xFF;
	color.R = Blend(color.R, toward.R, ratio);
	color.G = Blend(color.G, toward.G, ratio);
	color.B = Blend(color.B, toward.B, ratio);
}

// gamemd 0x661020 ColorStruct::Blend(ColorStruct const * from, ColorStruct const * to, float amount)
// (?) named by behavior; a member in the original (`this` is the result), free function BlendColors here
ColorStruct * BlendColors(ColorStruct * result, ColorStruct const * from, ColorStruct const * to, float amount)
{
	// 1.0f - amount is taken once; every product and sum is the x87's
	// (53 bits, chopped). Each channel is stored before the next is read,
	// so `result` may be one of the two colours.
	double const rest = FPU::Chop_Subtract(1.0, amount);
	result->R = ClampChannel(FPU::Chop_Add(FPU::Chop_Multiply(to->R, amount), FPU::Chop_Multiply(from->R, rest)));
	result->G = ClampChannel(FPU::Chop_Add(FPU::Chop_Multiply(from->G, rest), FPU::Chop_Multiply(to->G, amount)));
	result->B = ClampChannel(FPU::Chop_Add(FPU::Chop_Multiply(from->B, rest), FPU::Chop_Multiply(to->B, amount)));
	return result;
}

// gamemd 0x661190 ColorStruct::Scale(ColorStruct const * color, float factor)
// (?) named by behavior; a member in the original (`this` is the result), free function ScaleColor here
ColorStruct * ScaleColor(ColorStruct * result, ColorStruct const * color, float factor)
{
	result->R = ClampChannel(FPU::Chop_Multiply(color->R, factor));
	result->G = ClampChannel(FPU::Chop_Multiply(color->G, factor));
	result->B = ClampChannel(FPU::Chop_Multiply(color->B, factor));
	return result;
}

// gamemd 0x661350 ColorDistance(ColorStruct const &, ColorStruct const &) (?)
int ColorDistance(ColorStruct const & color, ColorStruct const & other)
{
	int red = static_cast<int>(color.R) - static_cast<int>(other.R);
	if (red < 0) {
		red = -red;
	}
	int green = static_cast<int>(color.G) - static_cast<int>(other.G);
	if (green < 0) {
		green = -green;
	}
	int blue = static_cast<int>(color.B) - static_cast<int>(other.B);
	if (blue < 0) {
		blue = -blue;
	}
	return blue * 3 + (red + green * 2) * 2;
}

// gamemd 0x626200 ClosestPaletteIndex(ColorStruct const *, ColorStruct const &) (?)
int ClosestPaletteIndex(ColorStruct const * palette, ColorStruct const & color)
{
	int best = 0;
	int bestDistance = -1;
	for (int i = 0; i < 256; ++i) {
		int const distance = ColorDistance(color, palette[i]);
		if (bestDistance == -1 || distance < bestDistance) {
			bestDistance = distance;
			best = i;
		}
	}
	return best;
}

// gamemd 0x6613A0 ColorToHSV(ColorStruct const &, HSVColor *) (?)
void ColorToHSV(ColorStruct const & color, HSVColor * result)
{
	unsigned const red = color.R;
	unsigned const green = color.G;
	unsigned const blue = color.B;
	unsigned largest = red;
	if (red <= green) {
		largest = green;
	}
	if (largest < blue) {
		largest = blue;
	}
	unsigned smallest = red;
	if (green <= red) {
		smallest = green;
	}
	if (blue < smallest) {
		smallest = blue;
	}
	unsigned char hue = 0;
	int saturation = 0;
	if (largest != 0) {
		unsigned const spread = largest - smallest;
		saturation = static_cast<int>(spread * 0xFF) / static_cast<int>(largest);
		if (saturation != 0) {
			// How far each channel is below the largest, 0..255.
			unsigned const top = largest * 0xFF;
			unsigned const redPart = (top - red * 0xFF) / spread;
			unsigned const greenPart = (top - green * 0xFF) / spread;
			unsigned const bluePart = (top - blue * 0xFF) / spread;
			unsigned angle;
			if (largest == red) {
				angle = smallest != green ? 0x100 - greenPart : bluePart + 0x500;
			} else if (largest == green) {
				angle = smallest == blue ? redPart + 0x100 : 0x300 - bluePart;
			} else {
				angle = smallest != red ? 0x500 - redPart : greenPart + 0x300;
			}
			hue = static_cast<unsigned char>(angle / 6);
		}
	}
	result->Hue = hue;
	result->Saturation = static_cast<unsigned char>(saturation);
	result->Value = static_cast<unsigned char>(largest);
}

// gamemd 0x517590 HSVColor::operator!=(HSVColor const &) const (?)
bool operator!=(HSVColor const & left, HSVColor const & right)
{
	// Each byte compared in turn (+0x00, +0x01, +0x02); the result is
	// computed as !(equal), with equal 1 or 0 (sete).
	bool const equal = left.Hue == right.Hue && left.Saturation == right.Saturation && left.Value == right.Value;
	return !equal;
}
