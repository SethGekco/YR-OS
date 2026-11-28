#include "spotlight/spotlightblend.h"

#include "runtime/fixes.h"

namespace SpotlightBlend {

namespace {

// c + (c * a >> 8) as a byte add whose carry turns the sum into 255 (add,
// setae, dec, or in the scalar bodies; paddusb in the MMX ones).
unsigned Brighten(unsigned channel, unsigned strength)
{
	unsigned const sum = channel + ((channel * strength) >> 8);
	return sum > 0xFF ? 0xFF : sum;
}

// The two loops all eight share: `blend` turns a pixel and its non-zero
// strength into the new pixel.
template<typename Blend>
void Walk(unsigned char const * strengths, unsigned short * pixels, int strengthPitch, int pixelPitch, int width,
	int height, Blend blend)
{
	if constexpr (Fixes::Enabled) {
		if (width <= 0 || height <= 0) {
			return; // FIX SpotlightBlendEmpty (see Brighten555)
		}
	}
	// Counted down after each one (do-while): a count of 0 or less wraps
	// and walks 2^32 rows or columns.
	unsigned row = static_cast<unsigned>(height);
	do {
		unsigned char const * strength = strengths;
		unsigned short * pixel = pixels;
		unsigned column = static_cast<unsigned>(width);
		do {
			if (*strength != 0) {
				*pixel = static_cast<unsigned short>(blend(*pixel, *strength));
			}
			++strength;
			++pixel;
		} while (--column != 0);
		strengths += strengthPitch;
		pixels = reinterpret_cast<unsigned short *>(reinterpret_cast<unsigned char *>(pixels) + pixelPitch);
	} while (--row != 0);
}

// The table bodies: the entry's first three bytes, brightened, shifted
// right by `drop`.
struct Words
{
	unsigned W0;
	unsigned W1;
	unsigned W2;
};

Words TableWords(unsigned char const * table, unsigned pixel, unsigned strength, int drop)
{
	unsigned char const * const entry = table + pixel * 4;
	return Words{Brighten(entry[0], strength) >> drop, Brighten(entry[1], strength) >> drop,
		Brighten(entry[2], strength) >> drop};
}

} // namespace

// gamemd 0x7DF191 SpotlightBlend::Brighten555(unsigned char const *, unsigned short *, int, int, int, int) (?)
void Brighten555(unsigned char const * strengths, unsigned short * pixels, int strengthPitch, int pixelPitch,
	int width, int height)
{
	// FIX SpotlightBlendEmpty: the executable's blitters count the rows
	// and columns down after each one (a do-while), so a width or height of
	// 0 or less wraps and walks 2^32 past the blocks; this draws nothing
	// then (all eight blitters).
	Walk(strengths, pixels, strengthPitch, pixelPitch, width, height, [](unsigned pixel, unsigned strength) {
		unsigned const red = Brighten((pixel >> 7) & 0xF8, strength);
		unsigned const green = Brighten((pixel >> 2) & 0xF8, strength);
		unsigned const blue = Brighten((pixel << 3) & 0xFF, strength);
		return (red >> 3) << 10 | (green >> 3) << 5 | blue >> 3;
	});
}

// gamemd 0x7DF0B4 SpotlightBlend::Brighten556(unsigned char const *, unsigned short *, int, int, int, int) (?)
void Brighten556(unsigned char const * strengths, unsigned short * pixels, int strengthPitch, int pixelPitch,
	int width, int height)
{
	Walk(strengths, pixels, strengthPitch, pixelPitch, width, height, [](unsigned pixel, unsigned strength) {
		unsigned const red = Brighten((pixel >> 8) & 0xF8, strength);
		unsigned const green = Brighten((pixel >> 3) & 0xF8, strength);
		unsigned const blue = Brighten((pixel << 2) & 0xFF, strength);
		return (red >> 3) << 11 | (green >> 3) << 6 | blue >> 2;
	});
}

// gamemd 0x7DEEFA SpotlightBlend::Brighten565(unsigned char const *, unsigned short *, int, int, int, int) (?)
void Brighten565(unsigned char const * strengths, unsigned short * pixels, int strengthPitch, int pixelPitch,
	int width, int height)
{
	Walk(strengths, pixels, strengthPitch, pixelPitch, width, height, [](unsigned pixel, unsigned strength) {
		unsigned const red = Brighten((pixel >> 8) & 0xF8, strength);
		unsigned const green = Brighten((pixel >> 3) & 0xFC, strength);
		unsigned const blue = Brighten((pixel << 3) & 0xFF, strength);
		return (red >> 3) << 11 | (green >> 2) << 5 | blue >> 3;
	});
}

// gamemd 0x7DEFD7 SpotlightBlend::Brighten655(unsigned char const *, unsigned short *, int, int, int, int) (?)
void Brighten655(unsigned char const * strengths, unsigned short * pixels, int strengthPitch, int pixelPitch,
	int width, int height)
{
	Walk(strengths, pixels, strengthPitch, pixelPitch, width, height, [](unsigned pixel, unsigned strength) {
		unsigned const red = Brighten((pixel >> 8) & 0xFC, strength);
		unsigned const green = Brighten((pixel >> 2) & 0xF8, strength);
		unsigned const blue = Brighten((pixel << 3) & 0xFF, strength);
		return (red >> 2) << 10 | (green >> 3) << 5 | blue >> 3;
	});
}

// gamemd 0x7DF3C2 SpotlightBlend::BrightenTable555(unsigned char const *, unsigned short *, int, int, int, int, unsigned char const *) (?)
void BrightenTable555(unsigned char const * strengths, unsigned short * pixels, int strengthPitch, int pixelPitch,
	int width, int height, unsigned char const * table)
{
	Walk(strengths, pixels, strengthPitch, pixelPitch, width, height, [table](unsigned pixel, unsigned strength) {
		Words const words = TableWords(table, pixel, strength, 3); // psrlw 3
		return words.W0 | words.W1 << 5 | ((words.W2 << 10) & 0x7C00);
	});
}

// gamemd 0x7DF500 SpotlightBlend::BrightenTable556(unsigned char const *, unsigned short *, int, int, int, int, unsigned char const *) (?)
void BrightenTable556(unsigned char const * strengths, unsigned short * pixels, int strengthPitch, int pixelPitch,
	int width, int height, unsigned char const * table)
{
	Walk(strengths, pixels, strengthPitch, pixelPitch, width, height, [table](unsigned pixel, unsigned strength) {
		Words const words = TableWords(table, pixel, strength, 2); // psrlw 2
		return words.W0 | words.W1 << 6 | ((words.W2 << 10) & 0xF800); // quirk: six bits of byte 1
	});
}

// gamemd 0x7DF280 SpotlightBlend::BrightenTable565(unsigned char const *, unsigned short *, int, int, int, int, unsigned char const *) (?)
void BrightenTable565(unsigned char const * strengths, unsigned short * pixels, int strengthPitch, int pixelPitch,
	int width, int height, unsigned char const * table)
{
	Walk(strengths, pixels, strengthPitch, pixelPitch, width, height, [table](unsigned pixel, unsigned strength) {
		Words const words = TableWords(table, pixel, strength, 2);
		return words.W0 >> 1 | words.W1 << 5 | ((words.W2 << 10) & 0xF800);
	});
}

// gamemd 0x7DF640 SpotlightBlend::BrightenTable655(unsigned char const *, unsigned short *, int, int, int, int, unsigned char const *) (?)
void BrightenTable655(unsigned char const * strengths, unsigned short * pixels, int strengthPitch, int pixelPitch,
	int width, int height, unsigned char const * table)
{
	Walk(strengths, pixels, strengthPitch, pixelPitch, width, height, [table](unsigned pixel, unsigned strength) {
		Words const words = TableWords(table, pixel, strength, 2);
		// Quirk kept: `and eax, 0x423A0A60` on byte 1 (the other layouts
		// keep a plain run of bits there).
		return words.W0 >> 1 | ((words.W1 << 4) & 0x423A0A60u) | words.W2 << 10;
	});
}

} // namespace SpotlightBlend
