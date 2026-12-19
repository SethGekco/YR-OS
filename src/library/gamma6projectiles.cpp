#include "library/gamma6.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cmath>
#include <unordered_set>
#include <unordered_map>

// Not game functions: library Gamma 6, Ares 0.7's projectile keys:
// BallisticScatter.Min= / .Max= (new/projectiles/ballisticscatter),
// Ranged= with ProjectileRange= (new/projectiles/ranged,
// new/weapons/projectilerange) and PreventScatter= (new/warheads/general);
// gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

// A projectile's BallisticScatter.Min= and .Max=, in leptons (cells read
// as ReadLeptons does), each only when given.
struct ScatterKeys
{
	bool HasMin = false;
	bool HasMax = false;
	int Min = 0;
	int Max = 0;
};

std::unordered_map<BulletTypeClass const *, ScatterKeys> Bullets;
// A weapon's ProjectileRange=, in leptons.
std::unordered_map<WeaponTypeClass const *, int> Ranges;
// The default ProjectileRange: 390 cells.
int const DefaultRange = 390 * 256;
// Library Delta 6 (Phobos 0.5): the weapons with
// ProjectileRange.ApplyModifiers=no.
std::unordered_set<WeaponTypeClass const *> Unmodified;

bool Ranged(BulletClass const * bullet)
{
	return In_Series() && bullet != nullptr && bullet->Type != nullptr && bullet->Type->Ranged;
}

} // namespace

void Read_Bullet_Keys(BulletTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	Read_Split_Keys(type, ini); // gamma6splits.cpp
	if (ini == CCINIClass::INI_Rules) {
		Bullets.erase(type);
	}
	char const * const section = type->ID;
	bool const low = ini->Exists(section, "BallisticScatter.Min");
	bool const high = ini->Exists(section, "BallisticScatter.Max");
	if (!low && !high) {
		return;
	}
	ScatterKeys & keys = Bullets[type];
	if (low) {
		keys.HasMin = true;
		keys.Min = ini->ReadLeptons(section, "BallisticScatter.Min", keys.Min);
	}
	if (high) {
		keys.HasMax = true;
		keys.Max = ini->ReadLeptons(section, "BallisticScatter.Max", keys.Max);
	}
}

void Read_Weapon_Keys(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Ranges.erase(weapon);
		Unmodified.erase(weapon);
	}
	char const * const section = weapon->ID;
	if (Delta6::Given(ini, section, "ProjectileRange.ApplyModifiers")) {
		if (ini->ReadBool(section, "ProjectileRange.ApplyModifiers", Unmodified.count(weapon) == 0)) {
			Unmodified.erase(weapon);
		} else {
			Unmodified.insert(weapon);
		}
	}
	if (!ini->Exists(section, "ProjectileRange")) {
		return;
	}
	auto const found = Ranges.find(weapon);
	int const before = found != Ranges.end() ? found->second : DefaultRange;
	Ranges[weapon] = ini->ReadLeptons(section, "ProjectileRange", before);
}

// gamemd draws 0 to BallisticScatter for a FlakScatter=yes, Inviso=no
// projectile (scaled by the shot's length over the weapon's range after)
// and BallisticScatter / 2 to BallisticScatter for any other; a key not
// given keeps its end of that range (the global read now).
bool Scatter_Draw(BulletTypeClass const * type, Randomizer & random, int * draw)
{
	if (!In_Series() || type == nullptr || draw == nullptr || Bullets.empty()) {
		return false;
	}
	auto const found = Bullets.find(type);
	if (found == Bullets.end()) {
		return false;
	}
	ScatterKeys const & keys = found->second;
	RulesClass const * const rules = RulesClass::Instance;
	int const global = rules != nullptr ? rules->BallisticScatter : 0;
	bool const flak = type->FlakScatter && !type->Inviso;
	int const low = keys.HasMin ? keys.Min : flak ? 0 : global / 2;
	int const high = keys.HasMax ? keys.Max : global;
	*draw = random.RandomRanged(low, high); // swaps the ends when Min > Max
	return true;
}

int Projectile_Range(WeaponTypeClass const * weapon)
{
	if (weapon != nullptr && !Ranges.empty()) {
		auto const found = Ranges.find(weapon);
		if (found != Ranges.end()) {
			return found->second;
		}
	}
	return DefaultRange;
}

// The fuel is kept in the projectile's Range (+0x15C), which gamemd
// saves and loads but never sets or reads otherwise.
void Fuel_Up(BulletClass * bullet)
{
	if (!Ranged(bullet)) {
		return;
	}
	int range = Projectile_Range(bullet->WeaponType);
	// LIBRARY Delta6 (Phobos 0.5): the weapon range modifiers (Delta 4's
	// attached effects, WeaponRange.Multiplier= and .ExtraRange=) on a
	// range above 0, unless ProjectileRange.ApplyModifiers=no.
	if (Delta6::In_Series() && range > 0 && bullet->Owner != nullptr && Unmodified.count(bullet->WeaponType) == 0) {
		range = Delta4::Attached_Range(bullet->Owner, bullet->WeaponType, range);
	}
	bullet->Range = range;
}

bool Burn_Fuel(BulletClass * bullet, CoordStruct const & to)
{
	if (!Ranged(bullet)) {
		return false;
	}
	double const dx = static_cast<double>(to.X - bullet->Location.X);
	double const dy = static_cast<double>(to.Y - bullet->Location.Y);
	double const dz = static_cast<double>(to.Z - bullet->Location.Z);
	bullet->Range -= static_cast<int>(std::sqrt(dx * dx + dy * dy + dz * dz));
	return bullet->Range <= 0;
}

bool Holds_Scatter(TechnoClass * attacker)
{
	if (!In_Series() || attacker == nullptr || attacker->Target == nullptr) {
		return false;
	}
	WeaponStruct const * const slot = attacker->GetWeapon(attacker->SelectWeapon(attacker->Target));
	return slot != nullptr && slot->WeaponType != nullptr && Prevent_Scatter(slot->WeaponType->Warhead);
}

void Reset_Projectiles()
{
	Bullets.clear();
	Ranges.clear();
	Unmodified.clear();
}

} // namespace Gamma6
} // namespace Library
