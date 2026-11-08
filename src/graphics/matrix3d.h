#pragma once

// A 3x4 transform (rotation plus translation) as the voxel renderer uses it,
// 48 bytes. Name and layout from YRpp's Matrix3D.h.
struct Matrix3D
{
	float row[3][4];
};
static_assert(sizeof(Matrix3D) == 0x30);

// The 21 slope matrices voxel bodies are tilted by on ramped cells; a
// zero-initialized table at 0xB45188 filled at start-up. Name from YRpp.
extern Matrix3D VoxelRampMatrix[21];

// Copies VoxelRampMatrix[ramp] to `out`. The index is not checked. (?) Named
// by behavior; a __fastcall free function in the original (out in ECX, ramp
// in EDX).
void CopyVoxelRampMatrix(Matrix3D * out, int ramp);
