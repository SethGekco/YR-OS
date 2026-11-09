#pragma once

// The header of a shape (SHP) file as the game keeps it in memory (YRpp
// SHPStruct / SHPFileHeader): the frame dimensions, then the frames'
// headers and pixels, which follow in the same allocation. Only the header
// is declared (MERGE: frame access).
struct SHPStruct
{
	short Type;   // +0x00  0 for a shape, other values for shadow/compressed variants
	short Width;  // +0x02  frame width in pixels
	short Height; // +0x04  frame height in pixels
	short Frames; // +0x06  frame count
};
static_assert(sizeof(SHPStruct) == 8);
