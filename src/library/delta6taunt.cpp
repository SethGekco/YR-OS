// Library Delta 6 (Phobos 0.5): "Taunt warhead"; delta6.h.
//
// [Warhead] Taunt= (no): yes, a techno the warhead damages and that lives
// attacks the techno that did it (Override_Mission Attack, as
// TechnoClass::ReceiveDamage's retaliation does), whatever it was doing
// and whether or not it would have answered; gamemd's retaliation is then
// skipped. No techno behind the damage: nothing. Modelled where the page
// says nothing: healing does not taunt; nor does a dead source, one of the
// techno's allies, or the techno itself; a techno with no weapon for the
// source is left to gamemd's.

#include "library/delta6.h"

#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_set>

namespace Library {
namespace Delta6 {

namespace {

std::unordered_set<WarheadTypeClass const *> taunting;

} // namespace

void Read_Taunt_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr || !ini->Exists(warhead->ID, "Taunt")) {
		return;
	}
	if (ini->ReadBool(warhead->ID, "Taunt", taunting.count(warhead) != 0)) {
		taunting.insert(warhead);
	} else {
		taunting.erase(warhead);
	}
}

bool Taunted(TechnoClass * techno, ObjectClass * attacker, WarheadTypeClass const * warhead)
{
	if (!In_Series() || techno == nullptr || attacker == nullptr || warhead == nullptr || taunting.count(warhead) == 0
		|| (attacker->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0
		|| attacker == techno || !attacker->IsAlive || !techno->IsAlive) {
		return false;
	}
	TechnoClass * const source = static_cast<TechnoClass *>(attacker);
	if (techno->Owner != nullptr && source->Owner != nullptr && techno->Owner->IsAlliedWith(source->Owner)) {
		return false;
	}
	WeaponStruct const * const slot = techno->GetWeapon(techno->SelectWeapon(source));
	if (slot == nullptr || slot->WeaponType == nullptr) {
		return false;
	}
	techno->Override_Mission(Mission::Attack, source, nullptr);
	return true;
}

void Reset_Taunt()
{
	taunting.clear();
}

} // namespace Delta6
} // namespace Library
