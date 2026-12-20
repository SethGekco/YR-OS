// Library Beta 4 to Beta 6: NPatch Extended's fire-and-score fixes (42 the
// computer's objects keep a target in reach under fire, 55 the promotion
// cost from the earner's own house, 66 a garrison's experience to the
// soldier who fired, 80 a Psychic Dominator's kills its owner's);
// beta4.h.

#include "library/beta4.h"

#include "building/buildingclass.h"
#include "house/houseclass.h"
#include "techno/technoclass.h"

namespace Library {
namespace Beta4 {

bool Keeps_Target(TechnoClass * techno, ObjectClass const * attacker)
{
	if (!Fix(42) || techno == nullptr || techno->Owner == nullptr || techno->Owner->IsControlledByHuman()) {
		return false;
	}
	AbstractClass * const target = techno->Target;
	if (target == nullptr || target == attacker) {
		return false;
	}
	if ((target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0) {
		ObjectClass const * const object = static_cast<ObjectClass const *>(target);
		if (!object->IsAlive || object->Health == 0) {
			return false;
		}
	}
	return techno->IsCloseEnough(target, techno->SelectWeapon(target));
}

HouseClass * Earner_House(TechnoClass const * earner, HouseClass * victimHouse)
{
	return Fix(55) && earner != nullptr && earner->Owner != nullptr ? earner->Owner : victimHouse;
}

int Firing_Occupant(BuildingClass const * garrison, int index)
{
	// The index moved on to the next occupant when the shot was fired.
	if (!Fix(66) || garrison == nullptr) {
		return index;
	}
	int const count = garrison->Occupants.Count;
	return count > 0 ? (index + count - 1) % count : index;
}

HouseClass * Dominator_House(HouseClass * dominator, HouseClass * stock)
{
	return Fix(80) ? dominator : stock;
}

} // namespace Beta4
} // namespace Library
