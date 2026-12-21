// Library Delta 6 (Phobos 0.5): "Attack non-threatening structures
// extensions"; delta6.h.
//
// gamemd's auto-target test (TechnoClass::CanAutoTargetObject) leaves a
// building that is not armed (no turret weapon, or no threat value) alone
// for a techno of a house a human controls (not in a team, not at a
// strange target, not an engineer). [General] AutoTarget.NoThreatBuildings=
// (no) lets a human's technos take such buildings too;
// AutoTargetAI.NoThreatBuildings= (yes, as gamemd's) is the same for every
// other house's (no: they leave them alone as well). [Weapon]
// AttackNoThreatBuildings= (the weapon the techno picks against the
// building) decides over both. Beta 6's ActiveAttack= still lets a
// techno take them.

#include "library/delta6.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

bool playerNoThreat = false; // [General] AutoTarget.NoThreatBuildings=
bool aiNoThreat = true;      // [General] AutoTargetAI.NoThreatBuildings=
std::unordered_map<WeaponTypeClass const *, bool> weapons;

} // namespace

void Read_No_Threat_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	playerNoThreat = ini->ReadBool("General", "AutoTarget.NoThreatBuildings", playerNoThreat);
	aiNoThreat = ini->ReadBool("General", "AutoTargetAI.NoThreatBuildings", aiNoThreat);
}

void Read_No_Threat_Weapon(WeaponTypeClass * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr || !ini->Exists(weapon->ID, "AttackNoThreatBuildings")) {
		return;
	}
	auto const found = weapons.find(weapon);
	weapons[weapon] = ini->ReadBool(weapon->ID, "AttackNoThreatBuildings", found != weapons.end() && found->second);
}

bool Skips_No_Threat(TechnoClass const * techno, AbstractClass * target, bool human)
{
	if (!In_Series() || techno == nullptr) {
		return human;
	}
	if (!weapons.empty()) {
		TechnoClass * const firer = const_cast<TechnoClass *>(techno);
		WeaponStruct const * const slot = firer->GetWeapon(firer->SelectWeapon(target));
		if (slot != nullptr && slot->WeaponType != nullptr) {
			auto const found = weapons.find(slot->WeaponType);
			if (found != weapons.end()) {
				return !found->second;
			}
		}
	}
	return human ? !playerNoThreat : !aiNoThreat;
}

void Reset_No_Threat()
{
	playerNoThreat = false;
	aiNoThreat = true;
	weapons.clear();
}

} // namespace Delta6
} // namespace Library
