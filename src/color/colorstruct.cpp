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
