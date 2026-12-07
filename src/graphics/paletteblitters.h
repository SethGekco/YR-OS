#pragma once

// The four palette tinters at 0x7DE200..0x7DEEF9: hand-written assembly that
// turns a 256-colour palette (three bytes a colour) into 256 screen pixels
// of 16 bits, each channel multiplied by a 16.16 fixed-point factor on the
// way. One function per pixel layout; LightConvertClass::UpdateColors
// (0x556090) picks one by the screen's layout number (0x829D20: 0, 1, 2, 3
// in the order 555, 556, 565, 655). All names here are chosen by behavior.
//
// `palette` is 768 bytes, `pixels` 256 words, `tinted` 256 bytes. Entry 0
// is always written as 0 and its palette bytes are never read. For the
// entries 1..255 a non-zero `tinted[i]` multiplies red, green and blue by
// `red`, `green` and `blue`; a zero one multiplies all three by `plain`.
//
// Each function holds three bodies and picks one by what the processor can
// do (PaletteBlit::HasMMX, PaletteBlit::HasFastCMOV below):
// - the plain body and the CMOV body give the same pixels: a channel is
//   (byte * factor) >> 16 in unsigned 32 bits, 255 when that is above 255
//   (so a negative factor gives 255 for any byte but 0);
// - the MMX body multiplies (byte << 4) by (factor >> 4) held to a signed
//   word (pmulhw) and keeps the high word, held to 0..255: the low four
//   bits of the factor are lost, a negative factor gives 0, and a factor of
//   0x80000 or more counts as 0x7FFF0.
// The MMX body also loads eight palette bytes for every colour (five past
// the end of the palette for colour 255). Modelling: only the three bytes
// of the colour are read here; the extra bytes never reach a pixel, so no
// mod sees the difference (the five bytes past a palette are other data of
// its object or heap block, not a page the game could fault on).
namespace PaletteBlit {

// (?) Set by the processor test at 0x7C5F3D: MMX (CPUID feature bit 23 on
// a family 5 or later processor). The executable's data starts it at 0.
extern bool HasMMX; // 0x84E862

// (?) Set by the processor test at 0x7C5FFF: CMOV (CPUID feature bit 15)
// on a family 6 or later processor. The executable's data starts it at 0.
extern bool HasFastCMOV; // 0x84E860

// Red in bits 11..15, green in bits 5..10, blue in bits 0..4.
void Tint565(unsigned char const * palette, unsigned short * pixels, int red, int green, int blue, int plain,
	unsigned char const * tinted);

// Red in bits 10..14, green in bits 5..9, blue in bits 0..4.
void Tint555(unsigned char const * palette, unsigned short * pixels, int red, int green, int blue, int plain,
	unsigned char const * tinted);

// Red in bits 11..15, green in bits 6..10, blue in bits 0..5.
void Tint556(unsigned char const * palette, unsigned short * pixels, int red, int green, int blue, int plain,
	unsigned char const * tinted);

// Red in bits 10..15, green in bits 5..9, blue in bits 0..4.
void Tint655(unsigned char const * palette, unsigned short * pixels, int red, int green, int blue, int plain,
	unsigned char const * tinted);

} // namespace PaletteBlit
