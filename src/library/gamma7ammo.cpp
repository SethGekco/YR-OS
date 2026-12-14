// Library Gamma 7 (Ares 0.B): ammunition; gamma7.h. [Weapon] Ammo=
// (new/weapons/ammo), [TechnoType] ReloadAmount=, EmptyReloadAmount=
// (new/reload). Neither for aircraft.

#include "library/gamma7.h"

#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma7 {

namespace {

std::unordered_map<WeaponTypeClass const *, int> Rounds; // [Weapon] Ammo=

struct ReloadKeys
{
	int Amount = 1;       // ReloadAmount=
	int Empty = 0;        // EmptyReloadAmount=
	bool HasEmpty = false; // EmptyReloadAmount= given
};

std::unordered_map<TechnoTypeClass const *, ReloadKeys> Reloads;

bool Aircraft(TechnoClass const * techno)
{
	return techno->WhatAmI() == AbstractType::Aircraft;
}

} // namespace

void Read_Ammo_Weapon(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr || !ini->Exists(weapon->ID, "Ammo")) {
		return;
	}
	int const rounds = ini->ReadInteger(weapon->ID, "Ammo", 1);
	Rounds[weapon] = rounds < 0 ? 0 : rounds;
}

void Read_Reload_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() == AbstractType::AircraftType) {
		return;
	}
	char const * const section = type->ID;
	bool const amount = ini->Exists(section, "ReloadAmount");
	bool const empty = ini->Exists(section, "EmptyReloadAmount");
	if (!amount && !empty) {
		return;
	}
	ReloadKeys & keys = Reloads[type];
	if (amount) {
		keys.Amount = ini->ReadInteger(section, "ReloadAmount", keys.Amount);
	}
	if (empty) {
		keys.Empty = ini->ReadInteger(section, "EmptyReloadAmount", keys.Empty);
		keys.HasEmpty = true;
	}
}

int Weapon_Rounds(WeaponTypeClass const * weapon)
{
	if (!In_Series() || weapon == nullptr || Rounds.empty()) {
		return 1;
	}
	auto const found = Rounds.find(weapon);
	return found != Rounds.end() ? found->second : 1;
}

bool Out_Of_Ammo(TechnoClass const * techno, WeaponTypeClass const * weapon)
{
	int const rounds = Aircraft(techno) ? 1 : Weapon_Rounds(weapon);
	if (rounds == 1) {
		return techno->Ammo == 0; // gamemd's test
	}
	if (techno->Ammo < 0 || rounds == 0) {
		return false; // no ammunition kept, or none needed
	}
	return techno->Ammo < rounds;
}

void Use_Ammo(TechnoClass * techno, WeaponTypeClass const * weapon)
{
	int const rounds = Weapon_Rounds(weapon);
	if (rounds == 1 || Aircraft(techno)) {
		techno->DecreaseAmmo();
		return;
	}
	if (techno->Ammo > 0) {
		techno->Ammo = techno->Ammo > rounds ? techno->Ammo - rounds : 0;
	}
}

bool No_Ammo_Used(WeaponTypeClass const * weapon)
{
	return Weapon_Rounds(weapon) == 0;
}

int Reloaded(TechnoClass const * techno, int fallback)
{
	if (!In_Series() || techno == nullptr || Reloads.empty() || Aircraft(techno)) {
		return fallback;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	auto const found = Reloads.find(type);
	if (found == Reloads.end()) {
		return fallback;
	}
	ReloadKeys const & keys = found->second;
	int const ammo = techno->Ammo;
	int const amount = ammo == 0 ? (keys.HasEmpty ? keys.Empty : keys.Amount) : keys.Amount;
	if (ammo == 0 && amount <= 0) {
		return ammo;
	}
	int const result = ammo + amount;
	return result < 0 ? 0 : result > type->Ammo ? type->Ammo : result;
}

void Reset_Ammo()
{
	Rounds.clear();
	Reloads.clear();
}

} // namespace Gamma7
} // namespace Library
