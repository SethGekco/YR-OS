#pragma once

// Two 16-bit tile span drawers (wave 25a): hand-written assembly at
// 0x7C60C0 and 0x7C61CF (cdecl, no source), read from the disassembly.
// Each draws a block of 8-bit pixels through an alpha-shaded palette with
// a depth test, from a parameter block. IsometricTileTypeClass::DrawCell
// (0x547CF0) calls 0x7C61CF with the block at 0xAA10B8 on a branch chosen
// by the byte at 0xABC55C, which nothing writes (the branch is never
// taken, and DrawCell's own globals there no longer match this layout);
// nothing calls 0x7C60C0. Names chosen by behavior (?): YRpp names none
// of this.
//
// Per drawn pixel: the depth z = DepthBase + the depth source's byte; when
// z (16 bits) is below the depth buffer's word, the word becomes z and the
// destination word Palette[(Shades[alpha] & 0xFF00) | pixel]. The depth,
// alpha and destination pointers move on a word a pixel whether it is
// drawn or not, and by their skips after each row. The row and column
// counts are the low bytes of Width and Height compared as signed, after
// the pixel or row (a do-while: a count of 0 or less still draws one).

// (?) The parameter block both drawers read (0x94 bytes as far as they
// reach). The pointers move on as the drawers draw.
struct TileSpanTag
{
	int Width;                           // +0x00  pixels a row (low byte compared signed; whole for the mask row)
	int Height;                          // +0x04  rows (low byte compared signed)
	int SkipColumn;                      // +0x08  added to the skip tables' index
	int SkipRow;                         // +0x0C  added to the row for the skip tables' index
	int DepthBase;                       // +0x10
	int DepthSkip;                       // +0x14  words after each row
	int AlphaSkip;                       // +0x18  words after each row
	int DestSkip;                        // +0x1C  bytes after each row
	int SourceSkip;                      // +0x20  bytes after each row (Draw_Keyed)
	int unknown_24[7];                   // +0x24
	unsigned short * Depth;              // +0x40
	unsigned short const * Alpha;        // +0x44
	unsigned char * Dest;                // +0x48  16-bit pixels
	unsigned char const * Pixels;        // +0x4C
	unsigned char const * DepthSource;   // +0x50
	unsigned char const * Mask;          // +0x54  (Draw_Masked) nonzero: the pixel is drawn
	unsigned short const * Palette;      // +0x58
	int const * RightSkips;              // +0x5C  (?) a row's skip when RightClip is set
	int const * LeftSkips;               // +0x60  (?) a row's skip when LeftClip is set
	int unknown_64[2];                   // +0x64
	unsigned char const * MaskRow;       // +0x6C  the mask row's start
	int unknown_70;                      // +0x70
	int Clipped;                         // +0x74  RightClip | LeftClip
	int unknown_78[4];                   // +0x78
	int RightClip;                       // +0x88  (?)
	int LeftClip;                        // +0x8C  (?)
	unsigned short const * Shades;       // +0x90  the shade word a pixel's alpha word picks
};

namespace TileSpans {

// (?) A block drawn through a mask (0x7C60C0): a zero mask byte draws
// nothing and does not move the pixel and depth-source pointers on; the
// mask moves on by Width each row (MaskRow). Clipped = RightClip |
// LeftClip; when set, after each row the pixel and depth-source pointers
// also move on by LeftSkips and RightSkips (as LeftClip and RightClip are
// set) at (row + SkipRow) * 48 + SkipColumn + Width.
void Draw_Masked(TileSpanTag * block);

// (?) A block drawn by its pixels (0x7C61CF): a pixel of 0 draws nothing;
// the depth source moves on every pixel; after each row the pixels (read
// from a copy of the pointer, Pixels left as it was) and the depth source
// move on by SourceSkip. The executable keeps none of EBX, ESI, EDI, ECX
// or EDX for its caller.
void Draw_Keyed(TileSpanTag * block);

} // namespace TileSpans
