#pragma once

// Not a game function: a voxel body of one section with motion data, for
// the tests of BulletClass::DrawVoxel (0x46B0C0) and its caller
// BulletClass::DrawIt. The section is tests/w14u_voxeldraw_test.cpp's
// tailer 0: 2 x 1 x 3 voxels, normals mode 1, column 0 two voxels (colors
// 5 and 6) after a skip of 1, column 1 one voxel (color 9); bounds x -1..1,
// y -0.5..0.5, z -1.5..1.5. The motion data has `frames` frames of one
// transform each, all the identity until a test changes them. Both blocks
// belong to the fixture: their pointers are cleared before the VoxLib and
// MotLib destructors run.

#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "graphics/motlib.h"
#include "graphics/voxlib.h"

#include <cstring>

namespace W14l {

struct VoxelBody
{
	static constexpr unsigned MaxFrames = 4;

	explicit VoxelBody(unsigned frames = 1)
	{
		header.limb_number = 0;
		tailer.size_X = 2;
		tailer.size_Y = 1;
		tailer.size_Z = 3;
		tailer.NormalsMode = 1;
		float const x[2] = {-1.0f, 1.0f};
		float const y[2] = {-0.5f, 0.5f};
		float const z[2] = {-1.5f, 1.5f};
		int const xs[4] = {1, 1, 0, 0};
		int const ys[4] = {1, 0, 0, 1};
		for (int c = 0; c < 8; ++c) {
			tailer.Bounds[c] = Vector3D<float>{x[xs[c % 4]], y[ys[c % 4]], z[c / 4]};
		}
		tailer.span_start_off = 0;
		tailer.span_end_off = 8;
		tailer.span_data_off = 16;
		Put(0, 0);
		Put(4, 7);
		Put(8, 6);
		Put(12, 14);
		unsigned char const data[15] = {1, 2, 5, 0, 6, 1, 2, 0, 1, 9, 2, 1, 2, 0, 0};
		std::memcpy(body + 16, data, sizeof data);
		lib.Initialized = true;
		lib.CountHeaders = 1;
		lib.CountTailers = 1;
		lib.TotalSize = sizeof body;
		lib.HeaderData = &header;
		lib.TailerData = &tailer;
		lib.BodyData = body;
		for (Matrix3D & frame : transforms) {
			Matrix3D_MakeIdentity(&frame);
		}
		motion.LayerCount = 1;
		motion.FrameCount = frames;
		motion.Matrixes = transforms;
	}

	~VoxelBody()
	{
		lib.HeaderData = nullptr;
		lib.TailerData = nullptr;
		lib.BodyData = nullptr;
		motion.Matrixes = nullptr;
	}

	VoxelBody(VoxelBody const &) = delete;
	VoxelBody & operator=(VoxelBody const &) = delete;

	// The body with its motion data, or without (`withMotion` false).
	VoxelStruct Get(bool withMotion = true)
	{
		VoxelStruct voxel;
		voxel.VXL = &lib;
		voxel.HVA = withMotion ? &motion : nullptr;
		return voxel;
	}

	void Put(int at, int value) { std::memcpy(body + at, &value, sizeof value); }

	VoxelSectionHeader header{};
	VoxelSectionTailer tailer{};
	unsigned char body[32]{};
	VoxLib lib{};
	Matrix3D transforms[MaxFrames];
	MotLib motion{};
};

} // namespace W14l
