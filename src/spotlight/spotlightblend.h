#pragma once

// The eight brightening blitters of SpotlightClass::Draw (0x5FF850) at
// 0x7DEEFA..0x7DF780: hand-written assembly that lightens a block of
// 16-bit screen pixels by a block of 8-bit strengths. Draw picks one by
// the screen's layout number (SpotlightClass::PixelLayout: 0, 1, 2, 3 in
// the order 555, 556, 565, 655) and by whether the lookup table
// SpotlightClass::DrawBuffer is there. All names here are chosen by
// behavior.
//
// `strengths` holds `width` bytes a row, `strengthPitch` bytes apart;
// `pixels` `width` words a row, `pixelPitch` bytes apart. A strength of 0
// leaves its pixel alone; any other strength `a` turns each 8-bit channel
// `c` of the pixel into c + (c * a >> 8), held to 255 (an add that keeps
// its carry as 255), and packs the three back. The rows and the columns
// are counted down to zero after each one (a do-while). Deliberate guard:
// a `width` or `height` of 0 or less draws nothing (the original's count
// would wrap and walk 2^32 rows or columns past the blocks).
namespace SpotlightBlend {

// The bit-field blitters: the channels are read out of the pixel itself.
// Red in bits 10..14, green in bits 5..9, blue in bits 0..4.
void Brighten555(unsigned char const * strengths, unsigned short * pixels, int strengthPitch, int pixelPitch,
	int width, int height);
// Red in bits 11..15, green in bits 6..10, blue in bits 0..5.
void Brighten556(unsigned char const * strengths, unsigned short * pixels, int strengthPitch, int pixelPitch,
	int width, int height);
// Red in bits 11..15, green in bits 5..10, blue in bits 0..4.
void Brighten565(unsigned char const * strengths, unsigned short * pixels, int strengthPitch, int pixelPitch,
	int width, int height);
// Red in bits 10..15, green in bits 5..9, blue in bits 0..4.
void Brighten655(unsigned char const * strengths, unsigned short * pixels, int strengthPitch, int pixelPitch,
	int width, int height);

// The table blitters (MMX): the three channels of a pixel are the first
// three bytes of the pixel's four-byte entry in `table` (65,536 entries,
// the pixel's value the index), brightened as above in one go
// (pmullw, psrlw, paddusb), shifted right by two (by three for 555) and
// packed as listed per function. The fourth byte is carried along and
// never stored. `table` is SpotlightClass::DrawBuffer.
// The bytes as 0 | 1 << 5 | (2 << 10 & 0x7C00), each byte shifted right
// by three.
void BrightenTable555(unsigned char const * strengths, unsigned short * pixels, int strengthPitch, int pixelPitch,
	int width, int height, unsigned char const * table);
// The bytes, each shifted right by two, as 0 | 1 << 6 | (2 << 10 & 0xF800).
// Quirk kept: byte 1 keeps six bits there, its top bit landing on bit 11.
void BrightenTable556(unsigned char const * strengths, unsigned short * pixels, int strengthPitch, int pixelPitch,
	int width, int height, unsigned char const * table);
// The bytes, each shifted right by two, as 0 >> 1 | 1 << 5 | (2 << 10 & 0xF800).
void BrightenTable565(unsigned char const * strengths, unsigned short * pixels, int strengthPitch, int pixelPitch,
	int width, int height, unsigned char const * table);
// The bytes, each shifted right by two, as 0 >> 1 | (1 << 4 & 0x423A0A60) |
// 2 << 10. Quirk kept: the mask of byte 1 keeps only bits 5, 6, 9 and 11
// (the executable's constant).
void BrightenTable655(unsigned char const * strengths, unsigned short * pixels, int strengthPitch, int pixelPitch,
	int width, int height, unsigned char const * table);

} // namespace SpotlightBlend
