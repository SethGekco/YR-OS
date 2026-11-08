#include "color/colorstruct.h"

namespace {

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
