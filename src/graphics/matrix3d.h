#pragma once

struct Quaternion;

// A 3x4 transform (rotation plus translation) as the voxel renderer uses it,
// 48 bytes. Name and layout from YRpp's Matrix3D.h. Converted from gamemd
// 0x646980 / 0x646730 (the quaternion conversions; the rest of the matrix
// arithmetic is in graphics/matrix3dmath.h).
struct Matrix3D
{
	float row[3][4];

	// The rotation matrix of a unit quaternion, with a zero translation,
	// written into `out` (__fastcall: out in ECX, the quaternion in EDX).
	// The x87 arithmetic is followed (fpu.h): which products are stored as
	// floats and which stay on the x87 is the original's (see the
	// definition).
	static void FromQuaternion(Matrix3D * out, Quaternion const * quaternion);

	// The unit quaternion of the rotation part of `matrix`, written into
	// `out` and returned (__fastcall: out in ECX, the matrix in EDX). The
	// trace stays a double. Quirk kept: a zero trace, or an unordered one
	// (a NaN element), gives the identity quaternion outright; a negative
	// one goes through the largest diagonal element (an unordered compare
	// moves on to the next).
	static Quaternion * ToQuaternion(Quaternion * out, Matrix3D const * matrix);
};
static_assert(sizeof(Matrix3D) == 0x30);

// The voxel camera's transform (YRpp Matrix3D::VoxelDefaultMatrix): a
// zero-initialized global at 0xB44318 that start-up code fills.
extern Matrix3D VoxelDefaultMatrix;

// (?) Copies VoxelDefaultMatrix to `result` and returns it (the result in
// ECX, no other argument). Named by behavior.
Matrix3D * GetVoxelDefaultMatrix(Matrix3D * result);

// The 21 slope matrices voxel bodies are tilted by on ramped cells; a
// zero-initialized table at 0xB45188 filled at start-up. Name from YRpp.
extern Matrix3D VoxelRampMatrix[21];

// Copies VoxelRampMatrix[ramp] to `out`. The index is not checked. (?) Named
// by behavior; a __fastcall free function in the original (out in ECX, ramp
// in EDX).
void CopyVoxelRampMatrix(Matrix3D * out, int ramp);

// (?) Copies VoxelSlopeMatrix[slope] (graphics/voxeltables.h) to `out`;
// the index is not checked. A __fastcall free function with no caller
// (0x755990; slope in ECX, out in EDX). Named by behavior.
void CopyVoxelSlopeMatrix(int slope, Matrix3D * out);

// (?) Four matrices a voxel body is turned by when it bounces off a cliff,
// one per direction: a zero-initialized table at 0xB450B8 (beside
// VoxelRampMatrix) that Init_Voxel_Tables (0x754CB0,
// graphics/voxeltables.h) fills. Named by behavior.
extern Matrix3D VoxelCliffMatrix[4];

// (?) Copies VoxelCliffMatrix[direction] to `out` and returns it; a
// direction of 4 or more takes the entry four before (below 0 is not
// checked, as in the original). A __fastcall free function in the
// original (out in ECX, direction in EDX). Named by behavior.
Matrix3D * GetCliffMatrix(Matrix3D * out, int direction);
