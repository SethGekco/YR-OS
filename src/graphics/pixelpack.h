#pragma once

// (?) Five pixel-format helpers the executable keeps together after
// HashString's functions (0x4F4DA0 .. 0x4F4EB0): each a __fastcall with the
// pixels in ECX and the first count factor in EDX, working in place. Nothing
// in the executable calls them; YRpp names none. Wave 26, lower range.
// Named by behavior.
namespace Pixels {

// (?) The low three bits of each of `count` three-byte pixels cleared
// (count * 3 bytes, counted down to 0: a negative count runs on, quirk).
void Mask_Rgb24(unsigned char * pixels, int count);

// (?) The low three bits of the first three bytes of each of `count`
// four-byte pixels cleared (nothing for a count not above 0).
void Mask_Rgb32(unsigned char * pixels, int count);

// (?) `width * height * depth` three-byte pixels packed in place into
// 15-bit words: (byte 0 & 0xF8) << 7 | (byte 1 & 0xF8) << 2 | byte 2 >> 3.
// The executable reads byte 2 as a word (the next pixel's first byte, or
// one past the last pixel, unused).
void Pack_Rgb24_To_555(unsigned char * pixels, int width, int height, int depth);

// (?) `width * height * depth` four-byte pixels packed in place into
// 16-bit words: bit 15 set for a pixel whose byte 0 is 0 unless `opaque`,
// then (byte 1 & 0xF8) << 7 | (byte 2 & 0xF8) << 2 | byte 3 >> 3.
void Pack_Rgb32_To_1555(unsigned char * pixels, int width, int height, int depth, int opaque);

// (?) `width * height * depth` four-byte pixels made three-byte in place:
// bytes 1, 2 and 3 of each kept, byte 0 dropped.
void Pack_Rgb32_To_Rgb24(unsigned char * pixels, int width, int height, int depth);

} // namespace Pixels
