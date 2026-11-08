// VERIFIES 0x4355D0 (Drawing::RGB_To_Int). Expected values worked out by
// hand for a 5-6-5 pixel format (right shifts 3/2/3, left shifts 11/5/0).
#include "drawing/drawing.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, unsigned got, unsigned want)
{
	if (got != want) {
		std::printf("FAIL %s: got %08x want %08x\n", what, got, want);
		++failures;
	}
}

} // namespace

int main()
{
	Check("no shifts set: components or'd", Drawing::RGB_To_Int(0x12, 0x34, 0x56), 0x12u | 0x34u | 0x56u);

	Drawing::RedShiftRight = 3;
	Drawing::RedShiftLeft = 11;
	Drawing::GreenShiftRight = 2;
	Drawing::GreenShiftLeft = 5;
	Drawing::BlueShiftRight = 3;
	Drawing::BlueShiftLeft = 0;
	Check("565 white", Drawing::RGB_To_Int(255, 255, 255), 0xFFFFu);
	Check("565 red", Drawing::RGB_To_Int(255, 0, 0), 0xF800u);
	Check("565 green", Drawing::RGB_To_Int(0, 255, 0), 0x07E0u);
	Check("565 blue", Drawing::RGB_To_Int(0, 0, 255), 0x001Fu);
	// 0x12 >> 3 = 2 -> 0x1000; 0x34 >> 2 = 13 -> 0x1A0; 0x56 >> 3 = 10
	Check("565 mixed", Drawing::RGB_To_Int(0x12, 0x34, 0x56), 0x11AAu);
	Check("565 black", Drawing::RGB_To_Int(0, 0, 0), 0u);

	// Shift counts are masked to five bits (x86), so 43 acts as 11.
	Drawing::RedShiftLeft = 43;
	Check("shift count masked", Drawing::RGB_To_Int(255, 0, 0), 0xF800u);
	Drawing::RedShiftLeft = 11;

	// Components are signed: a negative one keeps its sign bits.
	Check("negative component", Drawing::RGB_To_Int(-8, 0, 0), static_cast<unsigned>((-8 >> 3) << 11));

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
