// The voxel renderer's start-up tables (wave 23a foundation; see
// graphics/voxeltables.h).

#include "graphics/voxeltables.h"

#include "game/initialvalues.h"
#include "graphics/matrix3dmath.h"
#include "graphics/voxeldraw.h"
#include "locomotion/locomotionclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

#include <bit>
#include <cstdint>

Matrix3D VoxelSlopeMatrix[21] = {};           // 0xB43F10
// gamemd 0x754B40 VoxelSlopeQuaternion initializer (?)
// The 21 entries (0, 0, 0, 1) through the constructor 0x645C30; no exit
// routine. Init_Voxel_Tables fills them.
Quaternion VoxelSlopeQuaternion[21] = {
	{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f},
	{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f},
	{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f},
	{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f},
	{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f},
	{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f},
	{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}; // 0xB44348
Vector3D<float> VoxelFacingLight[256] = {};   // 0xB432D8
Vector3D<float> VoxelFacingAxis[256] = {};    // 0xB444A0

namespace {

// The executable's float constants, by their bits.
constexpr float Angle(std::uint32_t bits)
{
	return std::bit_cast<float>(bits);
}

float const Deg0 = 0.0f;
float const Deg45 = Angle(0x3F490E56);   // pi / 4
float const Deg90 = Angle(0x3FC90E56);   // pi / 2
float const Deg135 = Angle(0x4016CAC1);  // 3 pi / 4
float const Deg180 = Angle(0x40490E56);  // pi
float const Deg225 = Angle(0x407B51EC);  // 5 pi / 4
float const Deg270 = Angle(0x4096CAC1);  // 3 pi / 2
float const Deg315 = Angle(0x40AFEC8B);  // 7 pi / 4

// (1, 0, 0) turned by `angle` about Z: an axis rotation (0x5AE750) of a
// matrix on the stack, then MatrixApply (0x5AFB80).
Vector3D<float> Turned(float angle)
{
	Vector3D<float> const x{1.0f, 0.0f, 0.0f};
	Vector3D<float> const z{0.0f, 0.0f, 1.0f};
	Matrix3D rotation;
	Matrix3D_MakeAxisRotation(&rotation, &z, angle);
	Vector3D<float> result;
	Matrix3D_MatrixApply(&result, &rotation, &x);
	return result;
}

// One quaternion of a table: FromAxis (0x646480) into a temporary, then
// the table's entry assigned from it (0x645D20; its copy answered is
// dropped).
void Set_Rotation(Quaternion & entry, Vector3D<float> const & axis, float angle)
{
	Quaternion rotation;
	Quaternion::FromAxis(&rotation, axis, angle);
	Quaternion copy;
	entry.Assign(&copy, rotation);
}

// Four matrices Matrix3D(z, tilt) (0x5AE6F0, each made on the stack and
// copied in: rep movsd) from `first` on.
void Set_Slopes(Matrix3D * first, float const (&z)[4], float tilt)
{
	for (int i = 0; i < 4; ++i) {
		Matrix3D_MakeZXZ(&first[i], z[i], tilt);
	}
}

void Set_Rotations(Quaternion * first, Vector3D<float> const * const (&axes)[4], float tilt)
{
	for (int i = 0; i < 4; ++i) {
		Set_Rotation(first[i], *axes[i], tilt);
	}
}

} // namespace

// gamemd 0x754CB0 Init_Voxel_Tables() (?)
void Init_Voxel_Tables()
{
	// The two tilts, each loaded as a double and stored as a float.
	float const shallow = FPU::Chop_To_Float(InitialValues::g_b43f08);
	float const steep = FPU::Chop_To_Float(InitialValues::g_b44310);

	Vector3D<float> const d1 = Turned(Deg45);
	Vector3D<float> const d2 = Turned(Deg135);
	Vector3D<float> const d3 = Turned(Deg225);
	Vector3D<float> const d4 = Turned(Deg315);
	Vector3D<float> const x{1.0f, 0.0f, 0.0f};
	Vector3D<float> const y{0.0f, 1.0f, 0.0f};
	Vector3D<float> const minusX{-1.0f, 0.0f, 0.0f};
	Vector3D<float> const minusY{0.0f, -1.0f, 0.0f};

	float const diagonals[4] = {Deg225, Deg135, Deg45, Deg315};
	float const straights[4] = {Deg180, Deg90, Deg0, Deg270};
	Vector3D<float> const * const diagonalAxes[4] = {&d3, &d2, &d1, &d4};
	Vector3D<float> const * const straightAxes[4] = {&minusX, &y, &x, &minusY};

	// The second slope set.
	Matrix3D_MakeIdentity(&VoxelSlopeMatrix[0]); // 0x5AE860
	Set_Slopes(&VoxelSlopeMatrix[1], diagonals, steep);
	Set_Rotations(&VoxelSlopeQuaternion[1], diagonalAxes, steep);
	Set_Slopes(&VoxelSlopeMatrix[5], straights, shallow);
	Set_Rotations(&VoxelSlopeQuaternion[5], straightAxes, shallow);
	Set_Slopes(&VoxelSlopeMatrix[9], straights, shallow);
	Set_Rotations(&VoxelSlopeQuaternion[9], straightAxes, shallow);
	Set_Slopes(&VoxelSlopeMatrix[13], straights, steep);
	Set_Rotations(&VoxelSlopeQuaternion[13], straightAxes, steep);
	for (int i = 17; i < 21; ++i) {
		Matrix3D_MakeIdentity(&VoxelSlopeMatrix[i]);
	}
	for (int i = 17; i < 21; ++i) {
		VoxelSlopeQuaternion[i].Set(0.0f, 0.0f, 0.0f, 1.0f); // 0x645C50
	}

	// The 256 facings.
	for (int facing = 0; facing < 256; ++facing) {
		Matrix3D turn;
		Matrix3D_MakeIdentity(&turn);
		// fild, then fmul by the float 0.024542969 (0x7F6954), stored as
		// a float (exact in a double: at most 32 significant bits).
		float const angle = FPU::Chop_To_Float(static_cast<double>(facing) * static_cast<double>(Angle(0x3CC90E56)));
		Matrix3D_RotateZ(&turn, angle); // 0x5AF1A0
		Vector3D<float> const unit{1.0f, 0.0f, 0.0f};
		Vector3D<float> & light = VoxelFacingLight[facing];
		Matrix3D_MatrixApply(&light, &turn, &unit);
		// The axis: the float 0 (0x7E1748) subtracted as written (exact).
		float const zero = 0.0f;
		Vector3D<float> & axis = VoxelFacingAxis[facing];
		axis.X = light.Y - zero;
		axis.Y = zero - light.X;
		axis.Z = 0.0f;
		Matrix3D tilt;
		Matrix3D_MakeAxisRotation(&tilt, &axis, VoxelDraw::LightAngle); // 0x88746C
		Vector3D<float> tilted;
		Matrix3D_MatrixApply(&tilted, &tilt, &light);
		light = tilted;
	}

	// The slope set the units use (YRpp VoxelRampMatrix).
	Matrix3D_MakeIdentity(&VoxelRampMatrix[0]); // 0xB45188
	Set_Slopes(&VoxelRampMatrix[1], {Deg270, Deg180, Deg90, Deg0}, steep);
	Set_Slopes(&VoxelRampMatrix[5], diagonals, shallow);
	Set_Slopes(&VoxelRampMatrix[9], diagonals, shallow);
	Set_Slopes(&VoxelRampMatrix[13], diagonals, steep);
	VoxelRampQuaternion[0].Set(0.0f, 0.0f, 0.0f, 1.0f); // 0xB43188
	Vector3D<float> const * const rampAxes[4] = {&minusY, &minusX, &y, &x};
	Set_Rotations(&VoxelRampQuaternion[1], rampAxes, steep);
	Set_Rotations(&VoxelRampQuaternion[5], diagonalAxes, shallow);
	Set_Rotations(&VoxelRampQuaternion[9], diagonalAxes, shallow);
	Set_Rotations(&VoxelRampQuaternion[13], diagonalAxes, steep);
	for (int i = 17; i < 21; ++i) {
		Matrix3D_MakeIdentity(&VoxelRampMatrix[i]);
	}
	for (int i = 17; i < 21; ++i) {
		VoxelRampQuaternion[i].Set(0.0f, 0.0f, 0.0f, 1.0f);
	}

	// The camera: each angle negated and stored as a float (fchs, fstp).
	Matrix3D_MakeIdentity(&VoxelDefaultMatrix); // 0xB44318
	Matrix3D_RotateX(&VoxelDefaultMatrix, FPU::Chop_To_Float(-InitialValues::g_b43f00)); // 0x5AEF60
	Matrix3D_RotateZ(&VoxelDefaultMatrix, FPU::Chop_To_Float(-InitialValues::g_b44498));

	// The cliff bounces (0xB450B8): identities, then single entries.
	for (Matrix3D & cliff : VoxelCliffMatrix) {
		Matrix3D_MakeIdentity(&cliff);
	}
	VoxelCliffMatrix[0].row[1][1] = -1.0f; // 0xB450CC
	VoxelCliffMatrix[1].row[0][0] = 0.0f;  // 0xB450E8
	VoxelCliffMatrix[1].row[0][1] = 1.0f;
	VoxelCliffMatrix[1].row[1][0] = 1.0f;
	VoxelCliffMatrix[1].row[1][1] = 0.0f;
	VoxelCliffMatrix[2].row[0][0] = -1.0f; // 0xB45118
	VoxelCliffMatrix[3].row[0][0] = 0.0f;  // 0xB45148
	VoxelCliffMatrix[3].row[0][1] = -1.0f;
	VoxelCliffMatrix[3].row[1][0] = -1.0f;
	VoxelCliffMatrix[3].row[1][1] = 0.0f;
}

// gamemd 0x7559D0 BlendVoxelSlopeMatrix(Matrix3D *, int, int, double) (?)
Matrix3D * BlendVoxelSlopeMatrix(Matrix3D * out, int from, int to, double ratio)
{
	// A __fastcall (`from` in ECX, `to` in EDX; `out` and `ratio` on the
	// stack), BlendVoxelRampMatrix's body on the slope tables.
	if (from == to) {
		*out = VoxelSlopeMatrix[to]; // 0xB43F10, the index not checked
		return out;
	}
	// The indices are not checked either.
	Quaternion blend;
	Quaternion::Slerp(&blend, VoxelSlopeQuaternion[from], VoxelSlopeQuaternion[to], FPU::Chop_To_Float(ratio)); // 0xB44348; 0x646590
	Matrix3D rotation;
	Matrix3D::FromQuaternion(&rotation, &blend); // 0x646980
	*out = rotation;
	return out;
}

namespace {

// 0x8467FC: the voxel slope index of each of the 17 ramp numbers.
int const VoxelSlopeIndexTable[17] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 5, 6, 7, 8, 9, 10, 11, 12};

// 0x8467E4: six tilt angles in radians (0, 5, 10, 15, 10 and 5 degrees,
// as floats).
float const VoxelTiltAngle[6] = {
	std::bit_cast<float>(0x00000000u), std::bit_cast<float>(0x3DB2B769u), std::bit_cast<float>(0x3E32B769u),
	std::bit_cast<float>(0x3E86098Fu), std::bit_cast<float>(0x3E32B769u), std::bit_cast<float>(0x3DB2B769u)};

} // namespace

// gamemd 0x755AC0 VoxelSlopeIndex(int) (?)
int VoxelSlopeIndex(int ramp)
{
	// A __fastcall (`ramp` in ECX), the index not checked.
	return VoxelSlopeIndexTable[ramp];
}

// gamemd 0x755AD0 VoxelFacing32(Point2D const &, Point2D const &) (?)
unsigned char VoxelFacing32(Point2D const & from, Point2D const & to)
{
	// A __fastcall (`from` in ECX, `to` in EDX). The differences are exact
	// (fild / fisub); the angle is chopped as the x87 does it.
	double const y = static_cast<double>(from.Y) - static_cast<double>(to.Y);
	double const x = static_cast<double>(to.X) - static_cast<double>(from.X);
	double const quarterTurn = 0x1.921fb54442d18p+0;     // 0x7E2820
	double const unitsPerRadian = -0x1.45f07af68ecefp+13; // 0x7E2818
	double const angle = Math::atan2(y, x); // 0x4CAE30
	int const raw = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian)); // 0x7C5F00
	// The low word kept (a word store, the dword read back; only its low
	// bits reach the byte), then ((w >> 7) + 1) >> 1 taken from 0x20 in
	// eight bits.
	unsigned const word = static_cast<unsigned short>(raw);
	unsigned const step = ((word >> 7) + 1) >> 1;
	return static_cast<unsigned char>(0x20 - step);
}

// gamemd 0x755B30 VoxelLightMatrix(Matrix3D *, int, int) (?)
void VoxelLightMatrix(Matrix3D * matrix, int facing, int tilt)
{
	// A __fastcall (`matrix` in ECX, `facing` in EDX, `tilt` on the
	// stack); neither index is checked.
	Matrix3D rotation;
	Matrix3D_MakeAxisRotation(&rotation, &VoxelFacingAxis[facing], VoxelTiltAngle[tilt]); // 0xB444A0, 0x8467E4; 0x5AE750
	Matrix3D product;
	Matrix3D_MatrixMultiply(&product, matrix, &rotation); // 0x5AF980
	*matrix = product;
	Vector3D<float> const & light = VoxelFacingLight[facing]; // 0xB432D8
	float const scale = -3.0f; // 0x7F6958
	Vector3D<float> const offset{
		FPU::Chop_To_Float(static_cast<double>(light.X) * scale),
		FPU::Chop_To_Float(static_cast<double>(light.Y) * scale),
		FPU::Chop_To_Float(static_cast<double>(light.Z) * scale)};
	Matrix3D_TranslateVector(matrix, &offset); // 0x5AE8F0
	Matrix3D_Translate(matrix, 0.0f, 0.0f, 3.0f); // 0x5AE890
}

// gamemd 0x755BF0 VoxelFacingLightScaled(Vector3D<float> *, int, int) (?)
Vector3D<float> * VoxelFacingLightScaled(Vector3D<float> * out, int facing, int unused)
{
	// A __fastcall (`out` in ECX, `facing` in EDX) that pops a stack word
	// it does not read (ret 4); the index is not checked.
	(void)unused;
	Vector3D<float> const & light = VoxelFacingLight[facing]; // 0xB432D8
	float const scale = 1.5f; // 0x7E4460
	out->X = FPU::Chop_To_Float(static_cast<double>(light.X) * scale);
	out->Y = FPU::Chop_To_Float(static_cast<double>(light.Y) * scale);
	out->Z = FPU::Chop_To_Float(static_cast<double>(light.Z) * scale);
	return out;
}
