#include "drawing/drawing.h"

namespace Drawing {

int RedShiftLeft = 0;
int RedShiftRight = 0;
int BlueShiftLeft = 0;
int BlueShiftRight = 0;
int GreenShiftLeft = 0;
int GreenShiftRight = 0;
int ColorMode = -1; // 0x8205D0
unsigned short HalfbrightMask = 0;    // 0x8A0DE8
unsigned short QuarterbrightMask = 0; // 0x8A0DEA
unsigned short EighthbrightMask = 0;  // 0x8A0DEC

} // namespace Drawing

// gamemd 0x4355D0 Drawing::RGB_To_Int(int, int, int)
unsigned Drawing::RGB_To_Int(int red, int green, int blue)
{
	// The shifts are arithmetic on the signed components (a negative
	// component keeps its sign bits), and the shift counts are masked to
	// five bits as the x86 does.
	return static_cast<unsigned>((red >> (RedShiftRight & 0x1F)) << (RedShiftLeft & 0x1F))
		| static_cast<unsigned>((green >> (GreenShiftRight & 0x1F)) << (GreenShiftLeft & 0x1F))
		| static_cast<unsigned>((blue >> (BlueShiftRight & 0x1F)) << (BlueShiftLeft & 0x1F));
}

// gamemd 0x4355B0 ColorStruct::ColorStruct(unsigned char, unsigned char, unsigned char) (?)
ColorStruct * Drawing::MakeColor(ColorStruct * color, unsigned char red, unsigned char green, unsigned char blue)
{
	color->R = red;
	color->G = green;
	color->B = blue;
	return color;
}

// gamemd 0x4BBC90 Drawing::GetColorMode() (?)
int Drawing::GetColorMode()
{
	return ColorMode;
}

// gamemd 0x4BBB00 Drawing::BuildShadedPalette(unsigned short *, int, ColorStruct const *) (?)
void Drawing::BuildShadedPalette(unsigned short * table, int levels, ColorStruct const * palette)
{
	// The table arrives in ECX, the level count in EDX, the palette on
	// the stack.
	if (levels < 1) {
		return;
	}
	int step = 0;
	for (int level = 0; level < levels; ++level) {
		// A signed division; one row is the colours as they are.
		int const scale = levels > 1 ? step / (levels - 1) : 0x10000;
		for (int i = 0; i < 0x100; ++i) {
			ColorStruct const & color = palette[i];
			int red = (static_cast<int>(color.R) * scale) >> 16;
			int green = (static_cast<int>(color.G) * scale) >> 16;
			int blue = (static_cast<int>(color.B) * scale) >> 16;
			if (red > 0xFE) {
				red = 0xFF;
			}
			if (green > 0xFE) {
				green = 0xFF;
			}
			if (blue > 0xFE) {
				blue = 0xFF;
			}
			*table++ = static_cast<unsigned short>(
				static_cast<unsigned short>((blue >> (BlueShiftRight & 0x1F)) << (BlueShiftLeft & 0x1F))
				| static_cast<unsigned short>((green >> (GreenShiftRight & 0x1F)) << (GreenShiftLeft & 0x1F))
				| static_cast<unsigned short>((red >> (RedShiftRight & 0x1F)) << (RedShiftLeft & 0x1F)));
		}
		step += 0x20000;
	}
}
