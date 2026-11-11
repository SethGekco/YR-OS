#include "graphics/paletteblitters.h"

namespace PaletteBlit {

bool HasMMX = false;
bool HasFastCMOV = false;

namespace {

// How a layout packs the three 8-bit channels: the bits kept of each and
// where they go (a negative shift moves right).
struct Layout
{
	unsigned RedMask;
	int RedShift;
	unsigned GreenMask;
	int GreenShift;
	unsigned BlueMask;
	int BlueShift;
};

constexpr Layout Layout565{0xF8, 8, 0xFC, 3, 0xF8, -3};
constexpr Layout Layout555{0xF8, 7, 0xF8, 2, 0xF8, -3};
constexpr Layout Layout556{0xF8, 8, 0xF8, 3, 0xFC, -2};
constexpr Layout Layout655{0xFC, 8, 0xF8, 2, 0xF8, -3};

unsigned Place(unsigned channel, unsigned mask, int shift)
{
	channel &= mask;
	return shift >= 0 ? channel << shift : channel >> -shift;
}

// The plain and the CMOV bodies: the 32-bit product, 255 when it does not
// fit in 24 bits (the plain body tests the shifted value against 255, the
// CMOV body the top byte of the product: the same test).
unsigned ScaleInteger(unsigned char value, int factor)
{
	unsigned const product = static_cast<unsigned>(value) * static_cast<unsigned>(factor);
	if ((product & 0xFF000000u) != 0) {
		return 0xFF;
	}
	return product >> 16;
}

// psrad 4 + packssdw: the factor without its low four bits, held to a
// signed word.
int FactorWord(int factor)
{
	int const shifted = factor >> 4;
	if (shifted > 32767) {
		return 32767;
	}
	if (shifted < -32768) {
		return -32768;
	}
	return shifted;
}

// The MMX body: (value << 4) * word, high word (pmulhw: the signed product
// shifted right arithmetically), held to 0..255 (packuswb).
unsigned ScaleMMX(unsigned char value, int word)
{
	int const product = (static_cast<int>(value) << 4) * word;
	int const high = product >> 16;
	if (high < 0) {
		return 0;
	}
	if (high > 255) {
		return 255;
	}
	return static_cast<unsigned>(high);
}

void Tint(Layout const & layout, unsigned char const * palette, unsigned short * pixels, int red, int green,
	int blue, int plain, unsigned char const * tinted)
{
	// Entry 0 is stored as 0 by all three bodies (the MMX body stores the
	// zeroed register it starts with).
	pixels[0] = 0;
	bool const mmx = HasMMX;
	int const redWord = FactorWord(red);
	int const greenWord = FactorWord(green);
	int const blueWord = FactorWord(blue);
	int const plainWord = FactorWord(plain);
	for (int i = 1; i < 256; ++i) {
		unsigned char const * const colour = palette + i * 3;
		bool const useTint = tinted[i] != 0;
		unsigned r, g, b;
		if (mmx) {
			r = ScaleMMX(colour[0], useTint ? redWord : plainWord);
			g = ScaleMMX(colour[1], useTint ? greenWord : plainWord);
			b = ScaleMMX(colour[2], useTint ? blueWord : plainWord);
		} else {
			// HasFastCMOV picks between two bodies with the same result.
			r = ScaleInteger(colour[0], useTint ? red : plain);
			g = ScaleInteger(colour[1], useTint ? green : plain);
			b = ScaleInteger(colour[2], useTint ? blue : plain);
		}
		pixels[i] = static_cast<unsigned short>(Place(r, layout.RedMask, layout.RedShift)
			| Place(g, layout.GreenMask, layout.GreenShift) | Place(b, layout.BlueMask, layout.BlueShift));
	}
}

} // namespace

// gamemd 0x7DE200 PaletteBlit::Tint565(unsigned char const *, unsigned short *, int, int, int, int, unsigned char const *) (?)
void Tint565(unsigned char const * palette, unsigned short * pixels, int red, int green, int blue, int plain,
	unsigned char const * tinted)
{
	Tint(Layout565, palette, pixels, red, green, blue, plain, tinted);
}

// gamemd 0x7DE53A PaletteBlit::Tint555(unsigned char const *, unsigned short *, int, int, int, int, unsigned char const *) (?)
void Tint555(unsigned char const * palette, unsigned short * pixels, int red, int green, int blue, int plain,
	unsigned char const * tinted)
{
	Tint(Layout555, palette, pixels, red, green, blue, plain, tinted);
}

// gamemd 0x7DE87A PaletteBlit::Tint556(unsigned char const *, unsigned short *, int, int, int, int, unsigned char const *) (?)
void Tint556(unsigned char const * palette, unsigned short * pixels, int red, int green, int blue, int plain,
	unsigned char const * tinted)
{
	Tint(Layout556, palette, pixels, red, green, blue, plain, tinted);
}

// gamemd 0x7DEBBA PaletteBlit::Tint655(unsigned char const *, unsigned short *, int, int, int, int, unsigned char const *) (?)
void Tint655(unsigned char const * palette, unsigned short * pixels, int red, int green, int blue, int plain,
	unsigned char const * tinted)
{
	Tint(Layout655, palette, pixels, red, green, blue, plain, tinted);
}

} // namespace PaletteBlit
