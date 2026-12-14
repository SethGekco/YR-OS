#include "library/gamma6.h"

#include "ini/cciniclass.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

// Not game functions: library Gamma 6, Ares 0.8's berserk reload
// (new/warheads/berserk: [CombatDamage] BerserkROFMultiplier=,
// [TechnoType] Berserk.ROFMultiplier=) and ordinary damage for special
// weapons (new/weapons/damage: [Weapon] ApplyDamage=); gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

double BerserkROF = 0.5; // [CombatDamage] BerserkROFMultiplier=
std::unordered_map<ObjectTypeClass const *, double> BerserkTypes; // [TechnoType] Berserk.ROFMultiplier=
std::unordered_map<WeaponTypeClass const *, bool> Applies; // [Weapon] ApplyDamage=

} // namespace

void Read_Combat_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	ObjectTypeClass const * const object = type;
	if (ini == CCINIClass::INI_Rules) {
		BerserkTypes.erase(object);
	}
	if (!ini->Exists(type->ID, "Berserk.ROFMultiplier")) {
		return;
	}
	auto const found = BerserkTypes.find(object);
	double const before = found != BerserkTypes.end() ? found->second : BerserkROF;
	BerserkTypes[object] = ini->ReadDouble(type->ID, "Berserk.ROFMultiplier", before);
}

void Read_Damage_Keys(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Applies.erase(weapon);
	}
	if (!ini->Exists(weapon->ID, "ApplyDamage")) {
		return;
	}
	auto const found = Applies.find(weapon);
	bool const before = found != Applies.end() ? found->second : !(weapon->IsSonic || weapon->UseFireParticles);
	Applies[weapon] = ini->ReadBool(weapon->ID, "ApplyDamage", before);
}

void Read_Combat_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		BerserkROF = 0.5;
	}
	BerserkROF = ini->ReadDouble("CombatDamage", "BerserkROFMultiplier", BerserkROF);
}

int Berserk_ROF(TechnoClass const * techno, int rof)
{
	if (!In_Series() || techno == nullptr) {
		return rof / 2;
	}
	double multiplier = BerserkROF;
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type != nullptr && !BerserkTypes.empty()) {
		auto const found = BerserkTypes.find(type);
		if (found != BerserkTypes.end()) {
			multiplier = found->second;
		}
	}
	return static_cast<int>(rof * multiplier);
}

bool No_Damage(WeaponTypeClass const * weapon)
{
	bool const special = weapon->IsSonic || weapon->UseFireParticles; // +0x130, +0x129
	if (!In_Series() || Applies.empty()) {
		return special;
	}
	auto const found = Applies.find(weapon);
	return found != Applies.end() ? !found->second : special;
}

void Reset_Combat()
{
	BerserkROF = 0.5;
	BerserkTypes.clear();
	Applies.clear();
}

} // namespace Gamma6
} // namespace Library
