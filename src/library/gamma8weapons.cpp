// Library Gamma 8 (Ares 0.C): NoAmmoWeapon (new/noammoweapon),
// AttachEffect.InitialDelay (new/attacheffect), SubjectToFirestorm
// removed (restored/firestormwall, migration); gamma8.h.

#include "library/gamma8.h"

#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma8 {

namespace {

struct AmmoKeys
{
	int Weapon = -1; // NoAmmoWeapon=
	int Amount = 0;  // NoAmmoAmount=
};

std::unordered_map<TechnoTypeClass const *, AmmoKeys> Ammo_Keys;
std::unordered_map<TechnoTypeClass const *, int> Initial_Delays; // AttachEffect.InitialDelay=

} // namespace

void Read_Weapon_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (ini->Exists(section, "NoAmmoWeapon") || ini->Exists(section, "NoAmmoAmount")) {
		AmmoKeys & keys = Ammo_Keys[type];
		keys.Weapon = ini->ReadInteger(section, "NoAmmoWeapon", keys.Weapon);
		keys.Amount = ini->ReadInteger(section, "NoAmmoAmount", keys.Amount);
	}
	if (ini->Exists(section, "AttachEffect.InitialDelay")) {
		Initial_Delays[type] = ini->ReadInteger(section, "AttachEffect.InitialDelay", 0);
	}
}

int No_Ammo_Weapon(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr) {
		return -1;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	auto const found = Ammo_Keys.find(type);
	if (found == Ammo_Keys.end() || found->second.Weapon < 0 || type->Ammo <= 0) {
		return -1; // modelled: only a type that carries ammo
	}
	return techno->Ammo <= found->second.Amount ? found->second.Weapon : -1;
}

int Initial_Effect_Delay(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return 0;
	}
	auto const found = Initial_Delays.find(type);
	return found != Initial_Delays.end() ? found->second : 0;
}

bool Projectile_Unshielded(bool listed)
{
	return listed && !In_Series();
}

void Reset_Weapons()
{
	Ammo_Keys.clear();
	Initial_Delays.clear();
}

} // namespace Gamma8
} // namespace Library
