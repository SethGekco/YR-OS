// Library Beta 6 (NPSE 2.0): its own tags beside NPatch Extended's
// (CloakStop= restored, FireWhileMoving= for aircraft weapons too, a
// negative SuppressionThreshold= keeps a parasite alive past its host);
// beta4.h. [General] AIBuildWalls= is read in beta4ai.cpp.

#include "library/beta4.h"

#include "foot/footclass.h"
#include "locomotion/locomotionclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

namespace Library {
namespace Beta4 {

bool Cloak_Stopped(TechnoClass const * techno)
{
	if (!NPSE2() || techno == nullptr) {
		return false;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	return type != nullptr && type->CloakStop;
}

bool Must_Stop(FootClass * foot, WeaponTypeClass const * weapon)
{
	if (!NPSE2() || foot == nullptr || weapon == nullptr || weapon->FireWhileMoving) {
		return false;
	}
	// A foot without a locomotor is not moving.
	return foot->Locomotor != nullptr && foot->Locomotor->Is_Moving_Now();
}

bool Parasite_Survives(TechnoClass const * parasite)
{
	if (!NPSE2() || parasite == nullptr) {
		return false;
	}
	TechnoTypeClass const * const type = parasite->GetTechnoType();
	return type != nullptr && type->SuppressionThreshold < 0;
}

} // namespace Beta4
} // namespace Library
