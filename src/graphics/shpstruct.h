#pragma once

#include "color/colorstruct.h"
#include "core/basicstructures.h"

// The header of a shape (SHP) file as the game keeps it in memory (YRpp
// SHPStruct / SHPFileHeader): the frame dimensions, then the frames'
// headers (SHPFrame) and pixels, which follow in the same allocation.
//
// A Type of -1 marks the other form the game hands around under the same
// pointer type: a reference to a shape file that is loaded when first
// needed (SHPReference below). Every member looks at which form it has.
struct SHPFrame;
struct SHPReference;

struct SHPStruct
{
	// Shared with the deleting form (0x69E930), which the executable also
	// calls on the loaded shape of a reference and on the scratch block of
	// GetData.
	~SHPStruct();

	// YRpp's name (wave 18a): a reference's loaded shape destroyed (as the
	// destructor destroys a shape: a loaded reference inside it unloaded
	// first, unlinked, its name freed) and freed; the reference then not
	// loaded. Nothing for a plain shape or an unloaded reference.
	void Unload();

	// For a reference whose file has not been read: reads the whole file
	// (CCFileClass on the reference's name, FileClass::ReadWholeFile) and
	// keeps it as the loaded shape. A file that cannot be read leaves the
	// reference unloaded. Does nothing for a plain shape.
	void Load();

	// The shape's data: the shape itself; for a reference its loaded shape,
	// else the file read into the one scratch block all unloaded
	// references share (at least 0x300000 bytes, replaced by a larger one
	// when a file needs it; ScratchIndex remembers whose file it holds).
	// Null when the file does not exist, and then the scratch block is
	// nobody's (index 0; the first reference's index is 1).
	SHPStruct * GetData();

	// The frame's rectangle within the frame area (Left, Top, Width,
	// Height of its header) into `result`; an empty rectangle when the
	// data cannot be had or the frame number is out of range (compared
	// unsigned against Frames). Answers `result`.
	RectangleStruct * GetFrameBounds(RectangleStruct * result, int frame);

	// Loads a reference first (the same steps as Load), then the frame's
	// pixels within the data, or null when the frame has none (an Offset
	// of 0), the frame number is out of range or there is no data.
	unsigned char * GetPixels(int frame);

	// The frame header's colour, black when it cannot be had.
	ColorStruct * GetColor(ColorStruct * result, int frame);

	// Whether the frame is stored run-length encoded (bit 1 of its flags).
	bool HasCompression(int frame);

	// (?) Whether frame `frame` (compared unsigned against Frames) has bit
	// 0 of its flags set; false without data or out of range. No caller
	// in the executable. Named by behavior.
	bool HasTransparency(int frame);

	short Type;   // +0x00  0 for a shape, -1 for a reference
	short Width;  // +0x02  frame width in pixels
	short Height; // +0x04  frame height in pixels
	short Frames; // +0x06  frame count

	// The header of frame `frame` of a loaded shape's data (inlined in the
	// executable: data + 8 + frame * 0x18), null when out of range.
	static SHPFrame * FrameHeader(SHPStruct * data, int frame);

	// The scratch block of GetData: the block (0xB077B4), its size in
	// bytes (0xB077B8) and the Index of the reference whose file it holds
	// (0xB077BC).
	static SHPStruct * ScratchData;
	static int ScratchSize;
	static int ScratchIndex;
};
static_assert(sizeof(SHPStruct) == 8);

// One frame's header, 0x18 bytes; they follow the file header (YRpp
// FileFormats/SHP.h SHPFrame).
struct SHPFrame
{
	short Left;          // +0x00  where the stored rectangle sits in the frame area
	short Top;           // +0x02
	short Width;         // +0x04
	short Height;        // +0x06
	unsigned Flags;      // +0x08  bit 1: run-length encoded
	ColorStruct Color;   // +0x0C  the frame's average colour (radar)
	unsigned unknown_10; // +0x10
	int Offset;          // +0x14  of the pixels from the start of the file, 0 for an empty frame
};
static_assert(sizeof(SHPFrame) == 0x18);

// A shape that is loaded on demand (YRpp SHPReference): the file's name,
// the loaded shape once there is one, and the links of the list of all
// references.
struct SHPReference : SHPStruct
{
	// A reference to the named file: the next Index (NextIndex, counted
	// up), a copy of the name (strdup), not loaded. When the file exists
	// its first 8 bytes are read over the header, so Width, Height and
	// Frames are the file's; Type is then set to -1 whatever the file
	// said. The reference goes to the front of the list. The comparison of
	// the name with "NULL.SHP" the executable makes has no effect.
	explicit SHPReference(char const * fileName);
	SHPReference() = default;

	char * Filename = nullptr;     // +0x08  allocated with malloc (strdup)
	SHPStruct * Data = nullptr;    // +0x0C  the loaded shape
	bool Loaded = false;           // +0x10
	int Index = 0;                 // +0x14
	SHPReference * Next = nullptr; // +0x18
	SHPReference * Prev = nullptr; // +0x1C
	unsigned unknown_20 = 0;       // +0x20

	// The reference without a Prev: where the list starts (0xB077B0).
	static SHPReference * First;

	// The Index the next reference gets (0x83F870), 1 at the start.
	static int NextIndex;

	// (?) Every reference's loaded shape unloaded (Unload, inline), the
	// list kept; then the scratch block of GetData destroyed as a shape
	// and freed, ScratchData, ScratchSize and ScratchIndex 0. A __fastcall
	// without arguments; Game::Clear_All_Objects calls it. Named by
	// behavior (wave 18a).
	static void Clear_All();

	// (?) Every reference destroyed (the destructor's steps, inline: the
	// loaded shape deleted, the reference unlinked, its name freed) and
	// freed, from First along Next (read before each is freed); First
	// cleared. The scratch block is left alone. A __fastcall without
	// arguments; System::WinMain and Game::FreeGameData call it. Named by
	// behavior (wave 18a).
	static void Delete_All();
};
