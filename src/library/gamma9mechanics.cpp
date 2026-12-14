// Library Gamma 9 (Ares 0.D): mechanics and ambulances
// (new/warheads/mechanical; gamma9.h): a healer soldier or vehicle heals
// or repairs any techno its warhead's Verses reach, Force Move passes the
// heal over, and a vehicle healer's Guard Area stays one.

#include "library/gamma9.h"

#include "abstract/abstractclass.h"
#include "game/gameoptionsclass.h"
#include "library/gamma1.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "ui/inputmanagerclass.h"

namespace Library {
namespace Gamma9 {

int May_Heal(TechnoClass const * healer, AbstractClass const * target)
{
	if (!In_Series() || healer == nullptr) {
		return -1;
	}
	TechnoClass * const techno = AbstractClass::AsTechno(const_cast<AbstractClass *>(target));
	TechnoTypeClass const * const type = techno != nullptr ? techno->GetTechnoType() : nullptr;
	if (type == nullptr) {
		return 0;
	}
	TechnoClass * const self = const_cast<TechnoClass *>(healer);
	WeaponStruct const * const weapon = self->GetWeapon(self->SelectWeapon(techno));
	WarheadTypeClass const * const warhead = weapon != nullptr && weapon->WeaponType != nullptr
		? weapon->WeaponType->Warhead
		: nullptr;
	if (warhead == nullptr) {
		return 0;
	}
	return Gamma1::Verse(warhead, type->Armor) != 0.0 ? 1 : 0;
}

bool Heal_Kind(TechnoClass const * healer, ObjectClass const * object, bool stock)
{
	if (!In_Series() || healer == nullptr) {
		return stock;
	}
	if (object == healer) {
		return true;
	}
	return May_Heal(healer, object) == 1;
}

bool Fire_Kind(TechnoClass const * healer, AbstractClass const * target, bool stock)
{
	int const heals = May_Heal(healer, target);
	return heals == -1 ? stock : heals == 1;
}

bool Force_Move(bool ignoreForce)
{
	if (!In_Series() || ignoreForce) {
		return false;
	}
	GameOptionsClass const & options = GameOptionsClass::Instance;
	return InputManagerClass::IsKeyPressed(options.KeyForceMove1) || InputManagerClass::IsKeyPressed(options.KeyForceMove2);
}

bool Guards(int action)
{
	return In_Series() && action == 0x1A;
}

unsigned Healer_Threat(unsigned threat)
{
	// Infantry (8) and vehicles (0x10) for a healer of either kind.
	return In_Series() && (threat & 0x4000u) != 0 ? threat | 0x18u : threat;
}

} // namespace Gamma9
} // namespace Library
