#pragma once

// The voxel palette (.vpl) as the executable handles it: a palette of 256
// colors and its shade table (one row of 256 palette indices per light
// level), a range of indices (First to Last) the shades keep to. Layout
// from the methods at 0x758950 - 0x758F63 (32 bytes); the class has no
// name in YRpp, VoxelPalette is this project's.

class FileClass;

class VoxelPalette
{
public:
	// The bytes of the blocks the class makes for itself.
	static constexpr int PaletteBytes = 0x300;
	static constexpr int RemapBytes = 0x8000;

	// Uses `palette` (768 bytes) and `remap` (0x8000 bytes) or, for a null
	// one, a block of its own, freed by the destructor. The range and the
	// counts are left as they were (stack bytes in the original; zero here).
	VoxelPalette(unsigned char * palette, unsigned char * remap);
	~VoxelPalette();

	VoxelPalette(VoxelPalette const &) = delete;
	VoxelPalette & operator=(VoxelPalette const &) = delete;

	// Reads a .vpl file: the 16-byte header (First, Last, Count, Unknown),
	// the palette, then Count rows of the shade table. Answers true when
	// any of that fails (the file is closed either way).
	bool Read(FileClass * file);
	// (?) 0x7589F0, no caller: only the palette's 0x300 bytes read from
	// `file`, whether it opened or not (the Open answer is not looked
	// at), then the file closed. Answers true when fewer were read.
	// Named by behavior.
	bool ReadPalette(FileClass * file);
	// (?) 0x758AD0, no caller: `file` opened for writing and the .vpl
	// written (the 16-byte header, the palette, Count rows of the shade
	// table), each stopping at the first short write, then the file
	// closed (also when it would not open). Answers true when any of that
	// failed. Named by behavior.
	bool Write(FileClass * file) const;

	// Fills the 32 shade rows of every color but 0: per row the palette
	// color scaled by `scales[row]` (rows 16 to 31 capped at 255 a
	// component), matched by ClosestColor within the range for the
	// colors in it and outside it for the others. Null `scales` or a zero
	// `count`: the default scales (DefaultScales, filled anew), Count 32;
	// otherwise Count becomes `count` and 32 scales are read regardless.
	void BuildRemap(float const * scales, int count);

	// The palette index nearest (r, g, b) by the squared distance, among
	// 1 to 255 within First..Last when `inRange`, outside it otherwise;
	// the first of equal ones. None nearer than 100000: First when
	// `inRange`, 1 otherwise.
	unsigned char ClosestColor(float r, float g, float b, bool inRange) const;
	// (?) 0x758E10, no caller: the same over all 256 colors (0 included,
	// the range not looked at); none nearer than 100000: 0. Named by
	// behavior.
	unsigned char ClosestColorOfAll(float r, float g, float b) const;

	// The scales of the default shade rows (0xB45A90): rows 0 to 15 from
	// 0.6 by 0.05, rows 16 to 31 from 1.4 by 0.125.
	static float DefaultScales[32];

	int First = 0;                    // +0x00
	int Last = 0;                     // +0x04
	int Count = 0;                    // +0x08  rows of the shade table
	int Unknown = 0;                  // +0x0C  the header's fourth word
	unsigned char * Palette;          // +0x10  256 x (r, g, b)
	unsigned char * Remap;            // +0x14  Count x 256
	int OwnsPalette;                  // +0x18
	int OwnsRemap;                    // +0x1C
};

namespace VoxelDraw {

// The range and counts of the last .vpl loaded (LoadPalette); the
// executable writes them and never reads them back.
extern int RemapFirst;    // 0xB2FB74
extern int RemapLast;     // 0xB4317C
extern int RemapCount;    // 0xB2FB58
extern int RemapUnknown;  // 0xB43178

// (?) Reads `file` as a .vpl into the voxel Palette and Remap and keeps
// its header in the four globals above; answers true when the read
// failed. A __fastcall (the file in ECX); called by the game's start-up
// (0x52BA60).
bool LoadPalette(FileClass * file);

} // namespace VoxelDraw
