#pragma once

// The header of a shape (SHP) file as the game keeps it in memory (YRpp
// SHPStruct / SHPFileHeader): the frame dimensions, then the frames'
// headers and pixels, which follow in the same allocation. Only the header
// is declared (MERGE: frame access).
//
// A Type of -1 marks the other form the game hands around under the same
// pointer type: a reference to a shape file that is loaded when first
// needed (SHPReference below). The destructor is the only member with a
// body in the executable that looks at which form it has.
struct SHPStruct
{
	~SHPStruct();

	short Type;   // +0x00  0 for a shape, -1 for a reference
	short Width;  // +0x02  frame width in pixels
	short Height; // +0x04  frame height in pixels
	short Frames; // +0x06  frame count
};
static_assert(sizeof(SHPStruct) == 8);

// A shape that is loaded on demand (YRpp SHPReference): the file's name,
// the loaded shape once there is one, and the links of the list of all
// references (MERGE: the constructor 0x69E430 and the loader).
struct SHPReference : SHPStruct
{
	char * Filename = nullptr;     // +0x08  allocated with malloc (strdup)
	SHPStruct * Data = nullptr;    // +0x0C  the loaded shape
	bool Loaded = false;           // +0x10
	int Index = 0;                 // +0x14
	SHPReference * Next = nullptr; // +0x18
	SHPReference * Prev = nullptr; // +0x1C
	unsigned unknown_20 = 0;       // +0x20

	// The reference without a Prev: where the list starts (0xB077B0).
	static SHPReference * First;
};
