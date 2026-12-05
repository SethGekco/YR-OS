#pragma once

#include "core/basicstructures.h"
#include "graphics/matrix3d.h"

// Voxel (.vxl) data as the game keeps it in memory. Names from YRpp's
// FileFormats/VXL.h; in-memory layouts from the pseudocode's strides (a
// header is 12 bytes, a tailer 0xA4). Converted methods: gamemd 0x7564A0 /
// 0x7564B0, the destructor 0x755D10 and VoxelStruct's release 0x5F61A0.

class VoxLib;
class MotLib;

// A voxel body and its motion (.hva) data, 8 bytes in the executable (YRpp
// FileSystem.h); the type classes keep one per voxel part.
struct VoxelStruct
{
	// Deletes the body and the motion data and forgets both. In the
	// executable this is the struct's destructor (the type classes run it
	// over their voxel members); it is a method here so the struct stays
	// a plain, copyable pair of pointers.
	void Release();

	VoxLib * VXL = nullptr; // +0x00
	MotLib * HVA = nullptr; // +0x04
};

// An entry of the type classes' voxel caches (YRpp VoxelCacheStruct); only
// pointers to it are kept so far.
struct VoxelCacheStruct;

struct VoxelSectionHeader
{
	int limb_number;  // +0x00 index of the section's first tailer
	int unk1;         // +0x04
	char unk2;        // +0x08
};
static_assert(sizeof(VoxelSectionHeader) == 0xC);

// The span offsets index BodyData: per column a four-byte offset of the
// column's spans from span_data_off (span_start_off's table) or of their
// last byte (span_end_off's), -1 for an empty column. ReadFile (0x755DB0)
// adds BodyData to the three in the executable, making them pointers; here
// they stay offsets (they are 32 bits wide) and the voxel renderer
// (graphics/voxeldraw.cpp) adds BodyData where it reads them.
struct VoxelSectionTailer
{
	int span_start_off;             // +0x00
	int span_end_off;               // +0x04
	int span_data_off;              // +0x08
	float HVAMultiplier;            // +0x0C
	Matrix3D TransformationMatrix;  // +0x10
	Vector3D<float> Bounds[8];      // +0x40
	char size_X;                    // +0xA0
	char size_Y;                    // +0xA1
	char size_Z;                    // +0xA2
	char NormalsMode;               // +0xA3
};
static_assert(sizeof(VoxelSectionTailer) == 0xA4);

class CCFileClass;

class VoxLib
{
public:
	// (?) Every field zero (a block the caller fills): 0x755CB0, which
	// nothing in the executable calls (the reading constructor writes the
	// same zeros itself). Named by behavior.
	VoxLib();

	// Every field zero, then ReadFile(file, readPalette); Initialized set
	// when that fails.
	VoxLib(CCFileClass * file, bool readPalette);

	// Frees the headers, the tailers and the body data. A VoxLib whose
	// blocks are not heap blocks of its own must clear the pointers first.
	~VoxLib();

	// Frees the headers, the tailers and the body data and forgets them
	// (the destructor's body; ReadFile begins with it).
	void Clear();

	// Reads a .vxl file: the 32-byte header (CountHeaders, CountTailers,
	// TotalSize after the palette count), then the palettes (with
	// `readPalette` the first into the voxel Palette, its range given to
	// the remap built from it; skipped otherwise), the section headers,
	// the body and the tailers. Answers false, everything freed, when a
	// block cannot be had or a read comes up short (the header's and the
	// palette colors' reads are not checked). The span offsets stay
	// offsets (see VoxelSectionTailer).
	bool ReadFile(CCFileClass * file, bool readPalette);

	// &TailerData[HeaderData[headerIndex].limb_number + offset]; neither index
	// is checked.
	VoxelSectionTailer * leaSectionTailer(int headerIndex, int offset) const;

	// &HeaderData[index]; the index is not checked.
	VoxelSectionHeader * leaSectionHeader(int index) const;

	// (?) The file was read: Initialized clear. Named by behavior.
	bool IsLoaded() const;

	// (?) The bytes the blocks take: 0x1C, 12 a section header, 0xA4 a
	// tailer and TotalSize of body (0x756570, no caller). Named by
	// behavior.
	unsigned GetDataSize() const;

	// (?) 0x7564E0, no caller: the middle of the section tailer's
	// Bounds[4] and Bounds[2] (their sum halved, a float per axis) into
	// `out` for the tailer leaSectionTailer finds; answers `out`. Named
	// by behavior.
	Vector3D<float> * GetSectionMiddle(Vector3D<float> * out, int headerIndex, int offset) const;

	// (?) 0x756BB0, no caller: each section tailer's Bounds made the box of
	// its size centred on the origin, half sizes x, y, z (the bytes size_X,
	// size_Y, size_Z unsigned, times 0.5): 0 (x, y, -z), 1 (x, -y, -z), 2
	// (-x, -y, -z), 3 (-x, y, -z), then 4 to 7 the same with z. Named by
	// behavior.
	void CenterBounds();

	// YRpp's name; the constructor sets it when the file could not be read.
	bool Initialized;                 // +0x00
	unsigned CountHeaders;            // +0x04
	unsigned CountTailers;            // +0x08
	unsigned TotalSize;               // +0x0C
	VoxelSectionHeader * HeaderData;  // +0x10
	VoxelSectionTailer * TailerData;  // +0x14
	unsigned char * BodyData;         // +0x18  the spans of every section
};
