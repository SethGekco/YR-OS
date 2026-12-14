// Delta 3 (Phobos 0.3 and 0.3.0.1): fixes of how units behave. Naval
// buildings without WaterBound= on land, grinders taking only what their
// UnitAbsorb=/InfantryAbsorb= say (and the cursors saying so), aircraft and
// jumpjets at their modified speed, a simple deployer's sound once at the
// end, a vehicle killed by a house alone raising its own death events.
// Clean room: modelled on the 0.3 documentation and release notes only.
#include "library/delta3.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "library/gamma4.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "techno/radioclass.h"
#include "techno/technoclass.h"
#include "trigger/tagclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"

namespace Library {
namespace Delta3 {

// Buildings with Naval=yes no longer forced onto water by WaterBound=no
// (0.3): such a building is placed as a land one (WaterBound= makes the
// speed type 5, whose costs decide before this).
bool Naval_On_Land(BuildingTypeClass const * type)
{
	return In_Series() && type != nullptr && type->Naval && type->SpeedType != 5;
}

// IsSimpleDeployer units play DeploySound=/UndeploySound= once, when the
// (un)deploy finishes (0.3), not on every frame of it.
bool Deploy_Sound(bool finished)
{
	return !In_Series() || finished;
}

// UnitAbsorb= and InfantryAbsorb= make a Grinding building take only those
// kinds (0.3); one with neither takes all, as before.
bool Grinder_Takes(BuildingTypeClass const * type, TechnoClass const * techno)
{
	if (!In_Series() || type == nullptr || techno == nullptr || !type->Grinding
		|| !(type->UnitAbsorb || type->InfantryAbsorb)) {
		return true;
	}
	switch (techno->WhatAmI()) {
	case AbstractType::Infantry:
		return type->InfantryAbsorb;
	case AbstractType::Unit:
		return type->UnitAbsorb;
	default:
		return true;
	}
}

// Engineers no longer enter Grinding buildings they should not, as an
// allied one at full health (0.3): only their own house's, and only one
// that takes soldiers. The executable answers the building's Grinding=.
bool Engineer_Grinds(InfantryClass const * engineer, BuildingClass const * building)
{
	if (building == nullptr || building->Type == nullptr) {
		return false;
	}
	if (!In_Series() || engineer == nullptr) {
		return building->Type->Grinding;
	}
	return building->Type->Grinding && building->Owner == engineer->Owner
		&& Grinder_Takes(building->Type, engineer);
}

// The missing "no enter" cursor for a vehicle over a Grinding building it
// cannot enter (0.3): an allied grinder, not leaving by warp, that does not
// answer it QueryCanEnter positively.
bool Grinder_Refuses(UnitClass const * unit, ObjectClass const * object)
{
	if (!In_Series() || unit == nullptr || object == nullptr || object->WhatAmI() != AbstractType::Building) {
		return false;
	}
	BuildingClass * const building = const_cast<BuildingClass *>(static_cast<BuildingClass const *>(object));
	if (building->Type == nullptr || !building->Type->Grinding || building->Owner == nullptr
		|| !building->Owner->IsAlliedWith(static_cast<ObjectClass const *>(unit)) || building->IsBeingWarpedOut()) {
		return false;
	}
	UnitClass * const self = const_cast<UnitClass *>(unit);
	return self->SendCommand(RadioCommand::QueryCanEnter, building) != RadioCommand::AnswerPositive;
}

// Aircraft and jumpjet units affected by speed modifiers (0.3): the
// country's SpeedAircraftMult=/SpeedInfantryMult=/SpeedUnitsMult=, the
// speed crate (SpeedMultiplier), Ares' attached effects when they run, and
// VeteranSpeed= for a veteran. Modelled: FootClass::GetCurrentSpeed's
// chain on the locomotor's own speed, without the share it is going at.
int Modified_Speed(FootClass const * foot, int speed)
{
	if (!In_Series() || foot == nullptr) {
		return speed;
	}
	TechnoTypeClass const * const type = foot->GetTechnoType();
	double const country = foot->Owner != nullptr ? foot->Owner->GetCountrySpeedMultiplier(type) : 1.0;
	double value = FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(speed), country), foot->SpeedMultiplier);
	double const effect = Gamma4::Effect_Speed(foot);
	if (effect != 1.0) {
		value = FPU::Chop_Multiply(value, effect);
	}
	int result = FPU::Ftol(value);
	if (foot->HasAbility(0)) { // FASTER
		result = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(result), RulesClass::Instance->VeteranSpeed));
	}
	return result;
}

// Vehicles killed by a known house without a known source techno (an
// animation's warhead, say) recorded as killed (0.3), map trigger events
// and all: the events UnitClass::RegisterDestruction raises (7 with a
// culprit, 0x30, 0x1D), which TechnoClass::RegisterKill leaves out for a
// vehicle.
void Unit_Kill_Events(TechnoClass * techno, bool culprit)
{
	if (!In_Series() || techno == nullptr || techno->WhatAmI() != AbstractType::Unit
		|| techno->AttachedTag == nullptr) {
		return;
	}
	if (techno->HijackerInfantryType != -1 && techno->AttachedTag->ShouldReplace()) {
		return;
	}
	CellStruct const none{0, 0};
	if (culprit) {
		techno->AttachedTag->RaiseEvent(7, techno, none, false, nullptr);
	}
	if (techno->AttachedTag != nullptr) {
		techno->AttachedTag->RaiseEvent(0x30, techno, none, false, nullptr);
	}
	if (techno->AttachedTag != nullptr) {
		techno->AttachedTag->RaiseEvent(0x1D, techno, none, false, nullptr);
	}
}

} // namespace Delta3
} // namespace Library
