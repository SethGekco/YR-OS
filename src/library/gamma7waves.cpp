// Library Gamma 7 (Ares 0.B): the wave fixes (bugfixes/type2/waves):
// magnetron and sonic waves end when the target leaves the weapon's
// range; laser waves draw at every detail level; gamma7.h.

#include "library/gamma7.h"

#include "library/gamma1.h"

#include "runtime/fpu.h"
#include "runtime/math.h"
#include "techno/technoclass.h"
#include "wave/waveclass.h"

namespace Library {
namespace Gamma7 {

bool Wave_Lost(WaveClass const * wave, bool lost)
{
	if (!In_Series() || wave == nullptr || (wave->Type != WaveType::Magnetron && wave->Type != WaveType::Sonic)) {
		return lost;
	}
	TechnoClass * const owner = wave->Owner;
	if (wave->Target == nullptr || owner == nullptr || owner->Target != wave->Target
		|| wave->WaveEC == FPU::Ftol(FPU::Chop_Divide(1.0, static_cast<double>(0.05f)))) { // gamemd's 19 frames
		return true;
	}
	// The owner's Location to the target's centre, as gamemd measures it,
	// against the range of the weapon that made the wave.
	CoordStruct const & from = owner->Location;
	CoordStruct buffer;
	CoordStruct const * const centre = wave->Target->GetCoords(&buffer);
	double const dx = static_cast<double>(from.X - centre->X);
	double const dy = static_cast<double>(from.Y - centre->Y);
	double const dz = static_cast<double>(from.Z - centre->Z);
	int const distance = FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy));
	return distance > owner->GetWeaponRange(Gamma1::Wave_Weapon(wave));
}

bool Laser_Every_Detail()
{
	return In_Series();
}

} // namespace Gamma7
} // namespace Library
