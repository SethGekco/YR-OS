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

class VoxLib
{
public:
	// Frees the headers, the tailers and the body data. A VoxLib whose
	// blocks are not heap blocks of its own must clear the pointers first.
	~VoxLib();

	// &TailerData[HeaderData[headerIndex].limb_number + offset]; neither index
	// is checked.
	VoxelSectionTailer * leaSectionTailer(int headerIndex, int offset) const;

	// &HeaderData[index]; the index is not checked.
	VoxelSectionHeader * leaSectionHeader(int index) const;

	bool Initialized;                 // +0x00
	unsigned CountHeaders;            // +0x04
	unsigned CountTailers;            // +0x08
	unsigned TotalSize;               // +0x0C
	VoxelSectionHeader * HeaderData;  // +0x10
	VoxelSectionTailer * TailerData;  // +0x14
	unsigned char * BodyData;         // +0x18  the spans of every section
};
