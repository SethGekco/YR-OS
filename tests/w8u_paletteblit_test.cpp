// VERIFIES 0x7DE200 (PaletteBlit::Tint565)
// VERIFIES 0x7DE53A (PaletteBlit::Tint555)
// VERIFIES 0x7DE87A (PaletteBlit::Tint556)
// VERIFIES 0x7DEBBA (PaletteBlit::Tint655)
// The four palette tinters, each with its integer body and its MMX body.
// Expected pixels are worked out by hand from the disassembly (the products
// and shifts are written out beside each case).
#include "graphics/paletteblitters.h"

#include <cstdio>
#include <cstring>

namespace
{

int failures = 0;

void CheckIs(char const * what, unsigned got, unsigned expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %#x, expected %#x\n", what, got, expected);
		++failures;
	}
}

using Tinter = void (*)(unsigned char const *, unsigned short *, int, int, int, int, unsigned char const *);

struct Case
{
	char const * Name;
	Tinter Function;
	// Bits kept of red, green, blue and where they go.
	unsigned RedMask, RedShift, GreenMask, GreenShift, BlueMask, BlueDown;
};

unsigned Pack(Case const & c, unsigned r, unsigned g, unsigned b)
{
	return ((r & c.RedMask) << c.RedShift) | ((g & c.GreenMask) << c.GreenShift) | ((b & c.BlueMask) >> c.BlueDown);
}

void Run(Case const & c)
{
	unsigned char palette[768];
	unsigned char tinted[256];
	unsigned short pixels[256];
	std::memset(palette, 0, sizeof(palette));
	std::memset(tinted, 0, sizeof(tinted));
	// Entry 0 holds bytes that must not reach its pixel.
	palette[0] = 0xFF;
	palette[1] = 0xFF;
	palette[2] = 0xFF;
	tinted[0] = 1;
	// Entry 1, tinted: 0x80 * 1.0 = 0x80; 0x40 * 0.5 = 0x20; 0xFF * 2.0 =
	// 0x1FE, held to 0xFF.
	palette[3] = 0x80;
	palette[4] = 0x40;
	palette[5] = 0xFF;
	tinted[1] = 1;
	// Entry 2, the same colour untinted: all three times `plain` (0.25):
	// 0x20, 0x10, 0x3F.
	palette[6] = 0x80;
	palette[7] = 0x40;
	palette[8] = 0xFF;
	// Entry 255, tinted: 0x08, 0x10 * 0.5 = 0x08, 0x04 * 2.0 = 0x08.
	palette[765] = 0x08;
	palette[766] = 0x10;
	palette[767] = 0x04;
	tinted[255] = 0x80;

	for (int mmx = 0; mmx < 2; ++mmx) {
		PaletteBlit::HasMMX = mmx != 0;
		for (int cmov = 0; cmov < 2; ++cmov) {
			PaletteBlit::HasFastCMOV = cmov != 0;
			std::memset(pixels, 0xEE, sizeof(pixels));
			c.Function(palette, pixels, 0x10000, 0x8000, 0x20000, 0x4000, tinted);
			CheckIs(c.Name, pixels[0], 0);
			CheckIs(c.Name, pixels[1], Pack(c, 0x80, 0x20, 0xFF));
			CheckIs(c.Name, pixels[2], Pack(c, 0x20, 0x10, 0x3F));
			CheckIs(c.Name, pixels[3], 0);
			CheckIs(c.Name, pixels[254], 0);
			CheckIs(c.Name, pixels[255], Pack(c, 0x08, 0x08, 0x08));
		}
	}

	// Where the two kinds of body differ. Entry 1 tinted with:
	// red 0x80F on 0xFF: integer 0xFF * 0x80F = 0x80670 -> 8; MMX
	//   0xFF0 * 0x80 = 0x7F800 -> 7;
	// green -0x10000 on 0x01: integer 0xFFFF0000, top byte set -> 0xFF;
	//   MMX 0x10 * -0x1000 = -0x10000 -> -1, held to 0;
	// blue 0x100000 on 0x08: integer 0x800000 -> 0x80; MMX the factor
	//   word is held to 0x7FFF: 0x80 * 0x7FFF = 0x3FFF80 -> 0x3F.
	palette[3] = 0xFF;
	palette[4] = 0x01;
	palette[5] = 0x08;
	PaletteBlit::HasFastCMOV = false;
	PaletteBlit::HasMMX = false;
	c.Function(palette, pixels, 0x80F, -0x10000, 0x100000, 0, tinted);
	CheckIs(c.Name, pixels[1], Pack(c, 8, 0xFF, 0x80));
	// Untinted with plain 0: black.
	CheckIs(c.Name, pixels[2], 0);
	PaletteBlit::HasMMX = true;
	c.Function(palette, pixels, 0x80F, -0x10000, 0x100000, 0, tinted);
	CheckIs(c.Name, pixels[1], Pack(c, 7, 0, 0x3F));
	// A negative green on a zero byte is 0 in both.
	palette[4] = 0x00;
	c.Function(palette, pixels, 0x80F, -0x10000, 0x100000, 0, tinted);
	CheckIs(c.Name, pixels[1], Pack(c, 7, 0, 0x3F));
	PaletteBlit::HasMMX = false;
	c.Function(palette, pixels, 0x80F, -0x10000, 0x100000, 0, tinted);
	CheckIs(c.Name, pixels[1], Pack(c, 8, 0, 0x80));
}

} // namespace

int main()
{
	// The layouts by hand: 565 keeps 5/6/5 bits at 11/5/0, 555 5/5/5 at
	// 10/5/0, 556 5/5/6 at 11/6/0, 655 6/5/5 at 10/5/0.
	Case const cases[] = {
		{"565", PaletteBlit::Tint565, 0xF8, 8, 0xFC, 3, 0xF8, 3},
		{"555", PaletteBlit::Tint555, 0xF8, 7, 0xF8, 2, 0xF8, 3},
		{"556", PaletteBlit::Tint556, 0xF8, 8, 0xF8, 3, 0xFC, 2},
		{"655", PaletteBlit::Tint655, 0xFC, 8, 0xF8, 2, 0xF8, 3},
	};
	for (Case const & c : cases) {
		Run(c);
	}
	// One pixel of each spelled out: entry 1 of the first case.
	{
		unsigned char palette[768] = {};
		unsigned char tinted[256] = {};
		unsigned short pixels[256];
		palette[3] = 0x80;
		palette[4] = 0x40;
		palette[5] = 0xFF;
		tinted[1] = 1;
		PaletteBlit::HasMMX = false;
		PaletteBlit::Tint565(palette, pixels, 0x10000, 0x8000, 0x20000, 0, tinted);
		CheckIs("565 by hand", pixels[1], 0x811F);
		PaletteBlit::Tint555(palette, pixels, 0x10000, 0x8000, 0x20000, 0, tinted);
		CheckIs("555 by hand", pixels[1], 0x409F);
		PaletteBlit::Tint556(palette, pixels, 0x10000, 0x8000, 0x20000, 0, tinted);
		CheckIs("556 by hand", pixels[1], 0x813F);
		PaletteBlit::Tint655(palette, pixels, 0x10000, 0x8000, 0x20000, 0, tinted);
		CheckIs("655 by hand", pixels[1], 0x809F);
	}
	PaletteBlit::HasMMX = false;
	PaletteBlit::HasFastCMOV = false;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
