#include "library/gamma6.h"

#include "abstract/abstractclass.h"
#include "anim/animclass.h"
#include "house/houseclass.h"
#include "library/gamma1.h"
#include "techno/technoclass.h"

// Not game functions: library Gamma 6, Ares 0.7's MakeInfantryOwner= on
// the generic infantry death animations (new/makeinfantryowner); gamma6.h.

namespace Library {
namespace Gamma6 {

AnimClass * Own_Death_Anim(AnimClass * anim, ObjectClass * attacker, HouseClass * attackingHouse, HouseClass * victim)
{
	if (!In_Series() || anim == nullptr || anim->Type == nullptr
		|| Gamma1::Make_Infantry_Owner(anim->Type) == Gamma1::MakeOwner::Invoker) {
		return anim;
	}
	// The killer as gamemd takes it for InfantryVirus and InfantryMutate:
	// a techno's owner, else the attacking house.
	HouseClass * killer = attackingHouse;
	if (attacker != nullptr && (attacker->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
		killer = static_cast<TechnoClass *>(attacker)->Owner;
	}
	// Invoker is never chosen here: Gamma 1's owner (and its colours) for
	// the others, when the animation or its Next= chain makes infantry.
	Gamma1::Own_Mutation(anim, nullptr, killer, victim);
	return anim;
}

} // namespace Gamma6
} // namespace Library
