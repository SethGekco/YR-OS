#include "drawing/drawing.h"

namespace Drawing {

int RedShiftLeft = 0;
int RedShiftRight = 0;
int BlueShiftLeft = 0;
int BlueShiftRight = 0;
int GreenShiftLeft = 0;
int GreenShiftRight = 0;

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
