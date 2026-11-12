#include "techno/technoclass.h"

#include "graphics/voxlib.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "types/technotypeclass.h"

#include <cmath>

// gamemd 0x70B280 TechnoClass::vt_entry_3D8(CoordStruct const *, float, bool)
// The x87 runs at 53 bits, chopping (runtime/fpu.h); float times float is
// exact in a double, every other step is chopped as the executable's.
void TechnoClass::vt_entry_3D8(CoordStruct const * from, float force, bool unknown)
{
	// IsVoxel (0x6F9E10), inlined: a main voxel whose file loaded (the
	// VoxLib's first byte, set when it did not; the type is asked twice).
	if (GetTechnoType()->MainVoxel.VXL == nullptr // slot 33; +0xB0
		|| GetTechnoType()->MainVoxel.VXL->Initialized) {
		return;
	}
	// X runs from the blast to the object, Y from the object to the blast
	// (as written), Z from the blast up.
	float dx = FPU::Chop_To_Float(static_cast<double>(Location.X - from->X)); // +0x9C
	float dy = FPU::Chop_To_Float(static_cast<double>(from->Y - Location.Y));
	float const dz = FPU::Chop_To_Float(static_cast<double>(Location.Z - from->Z));
	DirStruct const facing = PrimaryFacing.Current(); // +0x388; 0x4C93D0
	// -2 pi / 65536 (0x7E2810), a quarter turn off.
	double const angle = FPU::Chop_Multiply(static_cast<double>(static_cast<short>(facing.Raw) - 0x3FFF), -9.587672516830327e-05);
	float const sine = FPU::Chop_To_Float(Math::sin(angle)); // 0x4CACB0
	float const cosine = FPU::Chop_To_Float(Math::cos(angle)); // 0x4CAD00
	double const squares = FPU::Chop_Add(FPU::Chop_Add(static_cast<double>(dx) * dx, static_cast<double>(dy) * dy),
		static_cast<double>(dz) * dz);
	double const distance = Math::sqrt(squares); // 0x4CAC40
	float const distanceKept = FPU::Chop_To_Float(distance);
	// The float constants 0.000025 (0x7F4E58) and 0.04 (0x7F4E54).
	double strength = FPU::Chop_Multiply(distance, static_cast<double>(2.5e-05f));
	strength = FPU::Chop_Subtract(static_cast<double>(0.04f), strength);
	strength = FPU::Chop_Multiply(strength, static_cast<double>(force));
	float scale = FPU::Chop_To_Float(FPU::Chop_Divide(strength, GetTechnoType()->Weight)); // +0x370
	if (!(std::fabs(distanceKept) >= 2e-05)) { // 0x7EC0B0
		return;
	}
	if (!(scale >= 0.01f)) { // 0x7F4E34
		return;
	}
	if (scale > 0.05f) { // 0x7F4E50
		scale = 0.05f;
	}
	// The flat direction, made a unit vector unless it is zero; its height
	// is 0 either way.
	double const flat = Math::sqrt(FPU::Chop_Add(static_cast<double>(dy) * dy, static_cast<double>(dx) * dx));
	float height = 0.0f;
	if (flat != 0.0) { // 0x7E2800
		dx = FPU::Chop_To_Float(FPU::Chop_Divide(dx, flat));
		dy = FPU::Chop_To_Float(FPU::Chop_Divide(dy, flat));
		height = FPU::Chop_To_Float(FPU::Chop_Divide(0.0, flat));
	}
	// The part along the body and the part across it (a cross product of
	// the direction with the facing, whose length is taken).
	float const along = FPU::Chop_To_Float(FPU::Chop_Add(static_cast<double>(dx) * cosine, static_cast<double>(dy) * sine));
	float const crossA = FPU::Chop_To_Float(-(static_cast<double>(height) * sine));
	float const crossB = FPU::Chop_To_Float(static_cast<double>(height) * cosine);
	double const crossC = FPU::Chop_Subtract(static_cast<double>(dx) * sine, static_cast<double>(dy) * cosine);
	double across = Math::sqrt(FPU::Chop_Add(FPU::Chop_Add(static_cast<double>(crossA) * crossA, static_cast<double>(crossB) * crossB),
		FPU::Chop_Multiply(crossC, crossC)));
	// The sign that rebuilds the direction from the two parts (to 0.0002,
	// 0x7EC0A8).
	double const rebuiltX = FPU::Chop_Subtract(
		FPU::Chop_Subtract(static_cast<double>(cosine) * along, FPU::Chop_Multiply(sine, across)), dx);
	if (std::fabs(rebuiltX) > 0.0002) {
		across = -across;
	} else {
		double const rebuiltY = FPU::Chop_Subtract(
			FPU::Chop_Add(FPU::Chop_Multiply(cosine, across), static_cast<double>(sine) * along), dy);
		if (std::fabs(rebuiltY) > 0.0002) {
			across = -across;
		}
	}
	double forwards = static_cast<double>(along) * scale;
	if (!unknown) {
		forwards = forwards * 0.5; // 0x7E5168; exact
	}
	RockingForwardsPerFrame = FPU::Chop_To_Float(forwards); // +0x334
	RockingSidewaysPerFrame = FPU::Chop_To_Float(-FPU::Chop_Multiply(across, scale)); // +0x330
}
