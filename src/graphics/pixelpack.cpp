#include "graphics/pixelpack.h"

// gamemd 0x4F4DA0 Pixels::Mask_Rgb24(unsigned char *, int) (?)
void Pixels::Mask_Rgb24(unsigned char * pixels, int count)
{
	for (int left = count * 3; left != 0; --left) {
		*pixels = static_cast<unsigned char>(*pixels & 0xF8);
		++pixels;
	}
}

// gamemd 0x4F4DC0 Pixels::Mask_Rgb32(unsigned char *, int) (?)
void Pixels::Mask_Rgb32(unsigned char * pixels, int count)
{
	if (count > 0) {
		do {
			pixels[0] = static_cast<unsigned char>(pixels[0] & 0xF8);
			pixels[1] = static_cast<unsigned char>(pixels[1] & 0xF8);
			pixels[2] = static_cast<unsigned char>(pixels[2] & 0xF8);
			pixels += 4;
			--count;
		} while (count != 0);
	}
}

// gamemd 0x4F4DF0 Pixels::Pack_Rgb24_To_555(unsigned char *, int, int, int) (?)
void Pixels::Pack_Rgb24_To_555(unsigned char * pixels, int width, int height, int depth)
{
	int left = width * height * depth; // EDX * the two stack words
	if (left == 0) {
		return;
	}
	unsigned char const * from = pixels;
	unsigned char * to = pixels;
	do {
		// Modelling: byte 2 alone is read (the executable reads a word and
		// keeps its low byte).
		unsigned const red = from[0];
		unsigned const green = from[1];
		unsigned const blue = from[2];
		from += 3;
		unsigned short const packed = static_cast<unsigned short>(((red & 0xF8) << 5 | (green & 0xF8)) << 2 | blue >> 3);
		to[0] = static_cast<unsigned char>(packed);
		to[1] = static_cast<unsigned char>(packed >> 8);
		to += 2;
		--left;
	} while (left != 0);
}

// gamemd 0x4F4E40 Pixels::Pack_Rgb32_To_1555(unsigned char *, int, int, int, int) (?)
void Pixels::Pack_Rgb32_To_1555(unsigned char * pixels, int width, int height, int depth, int opaque)
{
	unsigned char const * from = pixels;
	unsigned char * to = pixels;
	for (int left = width * height * depth; left != 0; --left) {
		unsigned short flag = 0;
		if (from[0] == 0 && opaque == 0) {
			flag = 0x8000;
		}
		unsigned short const packed = static_cast<unsigned short>(flag | ((from[1] & 0xF8) << 5 | (from[2] & 0xF8)) << 2 | from[3] >> 3);
		to[0] = static_cast<unsigned char>(packed);
		to[1] = static_cast<unsigned char>(packed >> 8);
		from += 4;
		to += 2;
	}
}

// gamemd 0x4F4EB0 Pixels::Pack_Rgb32_To_Rgb24(unsigned char *, int, int, int) (?)
void Pixels::Pack_Rgb32_To_Rgb24(unsigned char * pixels, int width, int height, int depth)
{
	unsigned char const * from = pixels;
	unsigned char * to = pixels;
	for (int left = width * height * depth; left != 0; --left) {
		to[0] = from[1];
		to[1] = from[2];
		to[2] = from[3];
		from += 4;
		to += 3;
	}
}
