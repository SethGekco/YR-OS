// VERIFIES 0x754CB0
//
// Wave 23a (foundation, fork P2): the voxel renderer's start-up tables
// (Init_Voxel_Tables). Which slope angle and tilt, and which axis, goes
// into which entry is written out here by hand from the disassembly; the
// entries are then compared with the converted (verified) primitives
// Matrix3D(float, float), Quaternion::FromAxis and the axis rotation, so a
// wrong slot, angle, tilt or axis shows. The fixed entries (identities,
// (0, 0, 0, 1), the cliff matrices' single entries, facing 0's axis) and
// the facings' light tilt (Rodrigues by hand, with a tolerance) are
// checked by value. Expected values by hand.
#include "game/initialvalues.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "graphics/quaternion.h"
#include "graphics/voxeldraw.h"
#include "graphics/voxeltables.h"
#include "locomotion/locomotionclass.h"
#include "runtime/fpu.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Same(Matrix3D const & a, Matrix3D const & b)
{
	return std::memcmp(&a, &b, sizeof a) == 0;
}

bool Same(Quaternion const & a, Quaternion const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z && a.W == b.W;
}

bool Identity(Matrix3D const & m)
{
	Matrix3D identity;
	std::memset(&identity, 0x5A, sizeof identity);
	Matrix3D_MakeIdentity(&identity);
	return Same(m, identity);
}

bool Unit(Quaternion const & q)
{
	return q.X == 0.0f && q.Y == 0.0f && q.Z == 0.0f && q.W == 1.0f;
}

float Bits(std::uint32_t bits)
{
	return std::bit_cast<float>(bits);
}

Matrix3D Slope(float z, float tilt)
{
	Matrix3D m;
	Matrix3D_MakeZXZ(&m, z, tilt);
	return m;
}

Quaternion Rotation(Vector3D<float> const & axis, float tilt)
{
	Quaternion q;
	Quaternion::FromAxis(&q, axis, tilt);
	return q;
}

Vector3D<float> Turned(float angle)
{
	Vector3D<float> const x{1.0f, 0.0f, 0.0f};
	Vector3D<float> const z{0.0f, 0.0f, 1.0f};
	Matrix3D m;
	Matrix3D_MakeAxisRotation(&m, &z, angle);
	Vector3D<float> out;
	Matrix3D_MatrixApply(&out, &m, &x);
	return out;
}

bool Near(float a, double b)
{
	return std::fabs(a - b) < 1e-4;
}

} // namespace

int main()
{
	VoxelDraw::LightAngle = 0.5f;
	std::memset(VoxelSlopeQuaternion, 0, sizeof VoxelSlopeQuaternion);
	Init_Voxel_Tables();

	float const shallow = FPU::Chop_To_Float(InitialValues::g_b43f08);
	float const steep = FPU::Chop_To_Float(InitialValues::g_b44310);
	Check("the tilts differ, steep the larger", steep > shallow && shallow > 0.0f);
	float const d45 = Bits(0x3F490E56), d90 = Bits(0x3FC90E56), d135 = Bits(0x4016CAC1), d180 = Bits(0x40490E56);
	float const d225 = Bits(0x407B51EC), d270 = Bits(0x4096CAC1), d315 = Bits(0x40AFEC8B);
	Vector3D<float> const dd1 = Turned(d45), dd2 = Turned(d135), dd3 = Turned(d225), dd4 = Turned(d315);
	Check("D1 is the 45-degree diagonal", Near(dd1.X, std::sqrt(0.5)) && Near(dd1.Y, std::sqrt(0.5)));
	Check("D3 is the 225-degree diagonal", Near(dd3.X, -std::sqrt(0.5)) && Near(dd3.Y, -std::sqrt(0.5)));
	Vector3D<float> const x{1, 0, 0}, y{0, 1, 0}, mx{-1, 0, 0}, my{0, -1, 0};

	// VoxelSlopeMatrix / VoxelSlopeQuaternion (0xB43F10, 0xB44348).
	float const slopeZ[21] = {0, d225, d135, d45, d315, d180, d90, 0, d270, d180, d90, 0, d270, d180, d90, 0, d270};
	float const slopeTilt[17] = {0, steep, steep, steep, steep, shallow, shallow, shallow, shallow, shallow, shallow,
		shallow, shallow, steep, steep, steep, steep};
	Vector3D<float> const slopeAxis[17] = {{}, dd3, dd2, dd1, dd4, mx, y, x, my, mx, y, x, my, mx, y, x, my};
	bool matrices = Identity(VoxelSlopeMatrix[0]);
	bool quaternions = true;
	for (int i = 1; i <= 16; ++i) {
		matrices = matrices && Same(VoxelSlopeMatrix[i], Slope(slopeZ[i], slopeTilt[i]));
		quaternions = quaternions && Same(VoxelSlopeQuaternion[i], Rotation(slopeAxis[i], slopeTilt[i]));
	}
	for (int i = 17; i < 21; ++i) {
		matrices = matrices && Identity(VoxelSlopeMatrix[i]);
		quaternions = quaternions && Unit(VoxelSlopeQuaternion[i]);
	}
	Check("slope matrices", matrices);
	Check("slope quaternions", quaternions);
	Check("slope quaternion 0 left alone", VoxelSlopeQuaternion[0].W == 0.0f);

	// VoxelRampMatrix / VoxelRampQuaternion (0xB45188, 0xB43188).
	float const rampZ[17] = {0, d270, d180, d90, 0, d225, d135, d45, d315, d225, d135, d45, d315, d225, d135, d45, d315};
	Vector3D<float> const rampAxis[17] = {{}, my, mx, y, x, dd3, dd2, dd1, dd4, dd3, dd2, dd1, dd4, dd3, dd2, dd1, dd4};
	matrices = Identity(VoxelRampMatrix[0]);
	quaternions = Unit(VoxelRampQuaternion[0]);
	for (int i = 1; i <= 16; ++i) {
		matrices = matrices && Same(VoxelRampMatrix[i], Slope(rampZ[i], slopeTilt[i]));
		quaternions = quaternions && Same(VoxelRampQuaternion[i], Rotation(rampAxis[i], slopeTilt[i]));
	}
	for (int i = 17; i < 21; ++i) {
		matrices = matrices && Identity(VoxelRampMatrix[i]);
		quaternions = quaternions && Unit(VoxelRampQuaternion[i]);
	}
	Check("ramp matrices", matrices);
	Check("ramp quaternions", quaternions);
	// Ramp 1 (Z 270 degrees, steep): a real tilt, not the identity.
	Check("ramp 1 tilts", !Identity(VoxelRampMatrix[1]) && VoxelRampQuaternion[1].W < 1.0f);

	// The camera.
	Matrix3D camera;
	Matrix3D_MakeIdentity(&camera);
	Matrix3D_RotateX(&camera, FPU::Chop_To_Float(-InitialValues::g_b43f00));
	Matrix3D_RotateZ(&camera, FPU::Chop_To_Float(-InitialValues::g_b44498));
	Check("camera", Same(VoxelDefaultMatrix, camera));

	// The cliffs.
	Matrix3D const & c0 = VoxelCliffMatrix[0];
	Matrix3D const & c1 = VoxelCliffMatrix[1];
	Matrix3D const & c2 = VoxelCliffMatrix[2];
	Matrix3D const & c3 = VoxelCliffMatrix[3];
	Check("cliff 0", c0.row[0][0] == 1 && c0.row[1][1] == -1 && c0.row[2][2] == 1 && c0.row[0][1] == 0);
	Check("cliff 1", c1.row[0][0] == 0 && c1.row[0][1] == 1 && c1.row[1][0] == 1 && c1.row[1][1] == 0
		&& c1.row[2][2] == 1);
	Check("cliff 2", c2.row[0][0] == -1 && c2.row[1][1] == 1 && c2.row[2][2] == 1);
	Check("cliff 3", c3.row[0][0] == 0 && c3.row[0][1] == -1 && c3.row[1][0] == -1 && c3.row[1][1] == 0
		&& c3.row[2][2] == 1 && c3.row[0][3] == 0);

	// The facings: facing 0's direction (1, 0, 0) has the axis (0, -1, 0)
	// (0 - 1 is -1, 0 - 0 is +0); tilted by 0.5 about it: (cos 0.5, 0,
	// sin 0.5). Facing 64 (about 90 degrees): (0, 1, 0), axis (1, 0, 0),
	// tilted to (0, cos 0.5, sin 0.5).
	Vector3D<float> const & a0 = VoxelFacingAxis[0];
	Check("facing 0: the axis", a0.X == 0.0f && !std::signbit(a0.X) && a0.Y == -1.0f && a0.Z == 0.0f);
	Vector3D<float> const & l0 = VoxelFacingLight[0];
	Check("facing 0: tilted up", Near(l0.X, std::cos(0.5)) && Near(l0.Y, 0.0) && Near(l0.Z, std::sin(0.5)));
	Vector3D<float> const & a64 = VoxelFacingAxis[64];
	Vector3D<float> const & l64 = VoxelFacingLight[64];
	Check("facing 64: the axis", Near(a64.X, 1.0) && Near(a64.Y, 0.0) && a64.Z == 0.0f);
	Check("facing 64: tilted up", Near(l64.X, 0.0) && Near(l64.Y, std::cos(0.5)) && Near(l64.Z, std::sin(0.5)));
	Vector3D<float> const & l128 = VoxelFacingLight[128];
	Check("facing 128: tilted up", Near(l128.X, -std::cos(0.5)) && Near(l128.Y, 0.0) && Near(l128.Z, std::sin(0.5)));

	if (failures == 0) {
		std::printf("w23a_p_voxeltables: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
