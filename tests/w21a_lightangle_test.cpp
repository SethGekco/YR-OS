// VoxelDraw::SetLightAngle (wave 21a, foundation pass): the voxel light
// turned about Y and the shadow shift taken from it. Expected values by
// hand from the disassembly of 0x754C00: at angle 0 the identity leaves the
// direction (-0.70710599, -0.70710599, 0) (the float 0xBF3504E6) exactly;
// its X times -6 is exactly 4.24263596534729 in double, stored toward zero
// as the float 0x4087C3AC (4.2426357...; the next float up, 4.2426362, is
// past it). At the start-up angle 0.785375 (about pi / 4) the X and Z of
// the light are about -0.5 and +-0.5 (cosine and sine about 0.7071), Y is
// untouched (row 1 of a rotation about Y is (0, 1, 0)), and the shift
// about 3.
// VERIFIES 0x754C00
#include "game/globals.h"
#include "graphics/voxeldraw.h"
#include "runtime/fpu.h"

#include <cmath>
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

unsigned Bits(float value)
{
	unsigned bits = 0;
	std::memcpy(&bits, &value, sizeof(bits));
	return bits;
}

} // namespace

int main()
{
	VoxelDraw::ShadowShift = Vector3D<float>{9.0f, 9.0f, 9.0f};
	VoxelDraw::SetLightAngle(0.0f);
	Vector3D<float> const & light = Unsorted::VoxelLightSource;
	Check("angle 0: the light straight", Bits(light.X) == 0xBF3504E6u && Bits(light.Y) == 0xBF3504E6u
		&& light.Z == 0.0f);
	Check("angle 0: the shift's X toward zero", Bits(VoxelDraw::ShadowShift.X) == 0x4087C3ACu);
	Check("the shift's Y and Z cleared", VoxelDraw::ShadowShift.Y == 0.0f && VoxelDraw::ShadowShift.Z == 0.0f);
	Check("the angle kept", VoxelDraw::LightAngle == 0.0f);

	float const start = 0.785375f; // the float at 0x7E1E68
	VoxelDraw::ShadowShift = Vector3D<float>{9.0f, 9.0f, 9.0f};
	VoxelDraw::SetLightAngle(start);
	Check("start-up angle: kept", VoxelDraw::LightAngle == start);
	Check("start-up angle: Y untouched", Bits(light.Y) == 0xBF3504E6u);
	Check("start-up angle: X about -0.5", light.X < -0.49f && light.X > -0.51f);
	Check("start-up angle: Z about +-0.5", std::fabs(light.Z) > 0.49f && std::fabs(light.Z) < 0.51f);
	Check("start-up angle: the shift is X times -6", VoxelDraw::ShadowShift.X
		== FPU::Chop_To_Float(static_cast<double>(light.X) * -6.0)
		&& VoxelDraw::ShadowShift.X > 2.94f && VoxelDraw::ShadowShift.X < 3.06f);
	Check("start-up angle: Y and Z cleared", VoxelDraw::ShadowShift.Y == 0.0f && VoxelDraw::ShadowShift.Z == 0.0f);

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w21a_lightangle: all passed\n");
	return 0;
}
