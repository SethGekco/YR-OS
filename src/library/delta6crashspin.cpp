// Library Delta 6 (Phobos 0.5): two looks of Locomotor=Fly; delta6.h.
//
// [TechnoType] CrashSpin.Multiplier= (1.0), for a type with
// Locomotor=Fly: the tumble a crashing foot draws (FootClass's crash: its
// sideways and forwards rocking per frame) times the multiplier, after
// Ares' CrashSpin=no. Other locomotors keep gamemd's.
//
// [AudioVisual] FlyNoWobbles= and [TechnoType] FlyNoWobbles= (the type's
// over [AudioVisual]'s): whether a flier bobs (FlyLocomotionClass::
// Draw_Point's 20-frame wobble). Neither given: gamemd's rule, no wobble
// for IsDropship=yes only.

#include "library/delta6.h"

#include "foot/footclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "platform/com.h"
#include "runtime/fpu.h"
#include "saveload/classids.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

std::unordered_map<TechnoTypeClass const *, double> multipliers; // CrashSpin.Multiplier=
int noWobbles = -1; // [AudioVisual] FlyNoWobbles= (-1 not given)
std::unordered_map<TechnoTypeClass const *, bool> typeNoWobbles; // [TechnoType] FlyNoWobbles=

} // namespace

void Read_Fly_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr || !ini->Exists("AudioVisual", "FlyNoWobbles")) {
		return;
	}
	noWobbles = ini->ReadBool("AudioVisual", "FlyNoWobbles", noWobbles > 0) ? 1 : 0;
}

void Read_Crash_Spin_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini->Exists(type->ID, "FlyNoWobbles")) {
		auto const found = typeNoWobbles.find(type);
		typeNoWobbles[type] = ini->ReadBool(type->ID, "FlyNoWobbles",
			found != typeNoWobbles.end() ? found->second : noWobbles > 0);
	}
	if (!ini->Exists(type->ID, "CrashSpin.Multiplier")) {
		return;
	}
	auto const found = multipliers.find(type);
	multipliers[type] = ini->ReadDouble(type->ID, "CrashSpin.Multiplier", found != multipliers.end() ? found->second : 1.0);
}

int Fly_Wobbles(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return -1;
	}
	auto const found = typeNoWobbles.find(type);
	if (found != typeNoWobbles.end()) {
		return found->second ? 0 : 1;
	}
	return noWobbles < 0 ? -1 : noWobbles > 0 ? 0 : 1;
}

void Crash_Spin(FootClass * foot)
{
	if (!In_Series() || foot == nullptr || multipliers.empty()) {
		return;
	}
	TechnoTypeClass const * const type = foot->GetTechnoType();
	auto const found = type != nullptr ? multipliers.find(type) : multipliers.end();
	if (found == multipliers.end() || !Platform_SameId(type->Locomotor, ClassIds::FlyLocomotion)) {
		return;
	}
	foot->RockingSidewaysPerFrame = FPU::Chop_To_Float(FPU::Chop_Multiply(foot->RockingSidewaysPerFrame, found->second));
	foot->RockingForwardsPerFrame = FPU::Chop_To_Float(FPU::Chop_Multiply(foot->RockingForwardsPerFrame, found->second));
}

void Reset_Crash_Spin()
{
	multipliers.clear();
	noWobbles = -1;
	typeNoWobbles.clear();
}

} // namespace Delta6
} // namespace Library
