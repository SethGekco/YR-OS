// VERIFIES 0x517440 (HsvColor::ToRgb). Expected values come from a Python
// model of the pseudocode's integer arithmetic (255-based sextants).
#include "runtime/color.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(unsigned char h, unsigned char s, unsigned char v, unsigned r, unsigned g, unsigned b)
{
	HsvColor const hsv{h, s, v};
	ColorStruct rgb{};
	ColorStruct * const returned = hsv.ToRgb(&rgb);
	if (returned != &rgb || rgb.R != r || rgb.G != g || rgb.B != b) {
		std::printf("FAIL hsv(%u,%u,%u): got (%u,%u,%u) want (%u,%u,%u)\n", h, s, v, rgb.R, rgb.G, rgb.B, r, g, b);
		++failures;
	}
}

} // namespace

int main()
{
	Check(0, 255, 255, 255, 0, 0);     // red
	Check(42, 255, 255, 255, 252, 0);  // almost yellow: the sextant boundary is 42.5
	Check(85, 255, 255, 0, 255, 0);    // green
	Check(128, 255, 255, 0, 252, 255); // cyan, same effect
	Check(170, 255, 255, 0, 0, 255);   // blue
	Check(213, 255, 255, 255, 0, 252); // magenta
	Check(255, 255, 255, 255, 0, 0);   // hue 255 is the seventh sextant, folded onto the first
	Check(0, 0, 255, 255, 255, 255);   // no saturation: grey at the value
	Check(0, 0, 0, 0, 0, 0);
	Check(255, 255, 0, 0, 0, 0);       // no value: black whatever the hue
	Check(100, 128, 200, 99, 200, 135);
	Check(200, 50, 90, 85, 72, 90);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
