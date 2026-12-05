#pragma once

// The voxel renderer's start-up tables (wave 23a foundation): the slope
// matrices and quaternions, the camera matrix, the cliff matrices and the
// 256 lit facing directions, all filled once by Init_Voxel_Tables.

#include "core/basicstructures.h"
#include "graphics/matrix3d.h"
#include "graphics/quaternion.h"

// (?) A second set of 21 slope matrices beside VoxelRampMatrix (the same
// tilts, each slope turned a quarter further; read by two functions
// outside the ledger, 0x755990 and 0x7559D0). Zero until
// Init_Voxel_Tables. Named by behavior.
extern Matrix3D VoxelSlopeMatrix[21]; // 0xB43F10

// (?) VoxelSlopeMatrix's rotations as quaternions. The executable's static
// initializer (0x754B40, not converted) sets all 21 to (0, 0, 0, 1);
// Init_Voxel_Tables sets 1 to 20 (entry 0 keeps the initializer's value).
// Named by behavior.
extern Quaternion VoxelSlopeQuaternion[21]; // 0xB44348

// (?) For each of the 256 facings, the direction (1, 0, 0) turned by the
// facing about Z, then tilted by VoxelDraw::LightAngle about
// VoxelFacingAxis (read by functions outside the ledger, 0x755AC0 on).
// Named by behavior.
extern Vector3D<float> VoxelFacingLight[256]; // 0xB432D8

// (?) For each facing, the axis its light direction is tilted about: the
// untilted direction (x, y, 0) turned a quarter, (y - 0, 0 - x, 0).
// Named by behavior.
extern Vector3D<float> VoxelFacingAxis[256]; // 0xB444A0

// (?) The voxel tables (called once by the start-up code 0x52BA60; no
// arguments, nothing answered). The two slope tilts are the doubles
// InitialValues::g_b44310 (the steep one, `steep` below) and g_b43f08
// (the shallow one), each stored as a float. Four directions D1 to D4 are
// (1, 0, 0) turned about Z by 45, 135, 225 and 315 degrees (an axis
// rotation, then MatrixApply). VoxelSlopeMatrix: 0 the identity; 1 to 4
// Matrix3D(z, steep) for z = 225, 135, 45, 315 degrees; 5 to 8 and 9 to
// 12 Matrix3D(z, shallow) and 13 to 16 Matrix3D(z, steep) for z = 180,
// 90, 0, 270; 17 to 20 the identity. VoxelSlopeQuaternion 1 to 4: the
// rotations by `steep` about D3, D2, D1, D4; 5 to 8 and 9 to 12 by
// `shallow`, 13 to 16 by `steep`, about -X, Y, X, -Y; 17 to 20 (0, 0, 0,
// 1). The 256 facings: facing i turns (1, 0, 0) by i * 0.024542969 (2 pi
// / 256, the product stored as a float) about Z; its axis is that
// direction turned a quarter; the direction is then rotated by LightAngle
// about the axis. VoxelRampMatrix: 0 the identity; 1 to 4 Matrix3D(z,
// steep) for z = 270, 180, 90, 0 degrees; 5 to 8 and 9 to 12
// Matrix3D(z, shallow) and 13 to 16 Matrix3D(z, steep) for z = 225, 135,
// 45, 315; 17 to 20 the identity. VoxelRampQuaternion: 0 (0, 0, 0, 1); 1
// to 4 by `steep` about -Y, -X, Y, X; 5 to 8 and 9 to 12 by `shallow`, 13
// to 16 by `steep`, about D3, D2, D1, D4; 17 to 20 (0, 0, 0, 1).
// VoxelDefaultMatrix: the identity turned by -g_b43f00 about X, then by
// -g_b44498 (45 degrees) about Z. VoxelCliffMatrix: four identities, then
// 1 a quarter turn ((0, 1), (1, 0) in its upper rows), 2 with -1 in its
// first diagonal entry, 3 the other quarter turn ((0, -1), (-1, 0)), and 0
// with -1 in its second diagonal entry. Named by behavior.
void Init_Voxel_Tables();

// (?) BlendVoxelRampMatrix on the slope tables: VoxelSlopeMatrix[to] for
// equal indices, else the rotation of the slerp (ratio stored as a float)
// from VoxelSlopeQuaternion[from] to [to]; answers `out`. No index is
// checked. No caller. Named by behavior.
Matrix3D * BlendVoxelSlopeMatrix(Matrix3D * out, int from, int to, double ratio);

// (?) The voxel slope index of ramp number `ramp` (0 .. 16; the table at
// 0x8467FC: 0 to 8, then 5 to 12; not checked). No caller. Named by
// behavior.
int VoxelSlopeIndex(int ramp);

// (?) The direction from `from` to `to` in 32 steps the other way round:
// atan2(from.Y - to.Y, to.X - from.X) less a quarter turn, in units of
// 65536 per turn (negated, truncated, its low word), then 0x20 less that
// word's (w >> 7) + 1 halved, in eight bits. No caller. Named by
// behavior.
unsigned char VoxelFacing32(Point2D const & from, Point2D const & to);

// (?) Turns `matrix` by the tilt angle `tilt` (0 .. 5: 0, 5, 10, 15, 10
// and 5 degrees) about the facing's axis (VoxelFacingAxis), then moves it
// by the facing's light direction times -3 and by (0, 0, 3). No caller.
// Named by behavior.
void VoxelLightMatrix(Matrix3D * matrix, int facing, int tilt);

// (?) The facing's light direction (VoxelFacingLight) times 1.5 into
// `out`; answers `out`. The third argument is popped, not read. No
// caller. Named by behavior.
Vector3D<float> * VoxelFacingLightScaled(Vector3D<float> * out, int facing, int unused);
