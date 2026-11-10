// VERIFIES 0x7564B0
// VERIFIES 0x7BD130
// VERIFIES 0x7559B0
// VERIFIES 0x7564B0 (VoxLib::leaSectionTailer), 0x7BD130
// (ZBuffer::GetBuffer) and 0x7559B0 (CopyVoxelRampMatrix). Expected values
// worked out by hand from the pseudocode.
#include "graphics/matrix3d.h"
#include "graphics/surface.h"
#include "graphics/voxlib.h"
#include "graphics/zbuffer.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A surface whose pixel (x, y) lives at Pixels[y * 16 + x].
class FakeSurface : public Surface
{
public:
	void * Lock(int x, int y) override { ++Locks; return Pixels + y * 16 + x; }
	bool Unlock() override { ++Unlocks; return true; }
	unsigned short Pixels[16 * 16] = {};
	int Locks = 0;
	int Unlocks = 0;
};

} // namespace

int main()
{
	// VoxLib
	{
		VoxelSectionHeader headers[3] = {};
		headers[0].limb_number = 0;
		headers[1].limb_number = 2;
		headers[2].limb_number = 5;
		VoxelSectionTailer tailers[8] = {};
		VoxLib lib{};
		lib.HeaderData = headers;
		lib.TailerData = tailers;
		Check("tailer of first section", lib.leaSectionTailer(0, 0) == &tailers[0]);
		Check("tailer with offset", lib.leaSectionTailer(1, 1) == &tailers[3]);
		Check("tailer of third section", lib.leaSectionTailer(2, 2) == &tailers[7]);
		Check("tailer stride is 0xA4", reinterpret_cast<char *>(lib.leaSectionTailer(0, 1)) - reinterpret_cast<char *>(tailers) == 0xA4);
		// The destructor (0x755D10) frees what the library points at.
		lib.HeaderData = nullptr;
		lib.TailerData = nullptr;
	}
	// ZBuffer
	{
		FakeSurface surface;
		ZBuffer z{};
		z.Surface = &surface;
		z.BufferOffset = 4;                                            // two pixels further on
		z.BufferHead = surface.Pixels;
		z.BufferTail = surface.Pixels + 16 * 16;
		z.BufferSize = 16 * 16 * static_cast<int>(sizeof(unsigned short));
		Check("plain offset", z.GetBuffer(3, 2) == surface.Pixels + 2 * 16 + 3 + 2);
		Check("lock and unlock once", surface.Locks == 1 && surface.Unlocks == 1);
		// The last pixel plus the offset runs past the tail and wraps to the head.
		Check("wraps at the tail", z.GetBuffer(15, 15) == surface.Pixels + 1);
		// Exactly the tail also wraps (>=).
		z.BufferOffset = 2;
		Check("wraps exactly at the tail", z.GetBuffer(15, 15) == surface.Pixels + 0);
	}
	// Matrix3D ramp table
	{
		VoxelRampMatrix[3].row[1][2] = 7.5f;
		VoxelRampMatrix[3].row[2][3] = -1.0f;
		VoxelRampMatrix[4].row[0][0] = 42.0f;
		Matrix3D out = {};
		CopyVoxelRampMatrix(&out, 3);
		Check("ramp copy", out.row[1][2] == 7.5f && out.row[2][3] == -1.0f && out.row[0][0] == 0.0f);
		CopyVoxelRampMatrix(&out, 4);
		Check("ramp copy overwrites", out.row[0][0] == 42.0f && out.row[1][2] == 0.0f);
		CopyVoxelRampMatrix(&out, 0);
		Check("ramp 0 is zero (table unfilled)", out.row[0][0] == 0.0f);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
