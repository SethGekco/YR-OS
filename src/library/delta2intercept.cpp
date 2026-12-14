// Library Delta 2 (Phobos 0.2 to 0.2.2.2): projectile interception,
// [TechnoType] Interceptor=, Interceptor.GuardRange=,
// Interceptor.EliteGuardRange=, Interceptor.MinimumGuardRange=,
// Interceptor.EliteMinimumGuardRange= and [Projectile] Interceptable=;
// delta2.h.

#include "library/delta2.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>
#include <unordered_set>

namespace Library {
namespace Delta2 {

namespace {

struct Interceptor
{
	bool Enabled = false;
	double GuardRange = 0.0;
	double EliteGuardRange = 0.0;
	double MinimumGuardRange = 0.0;
	double EliteMinimumGuardRange = 0.0;
};

std::unordered_map<TechnoTypeClass const *, Interceptor> Interceptors;
std::unordered_set<BulletTypeClass const *> Interceptable;
std::unordered_set<BulletClass const *> Hit; // intercepted, to go off at their next update
BulletClass const * LastIntercepted = nullptr; // the one going off now

Interceptor const * Interceptor_Of(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || Interceptors.empty()) {
		return nullptr;
	}
	auto const found = Interceptors.find(techno->GetTechnoType());
	return found != Interceptors.end() && found->second.Enabled ? &found->second : nullptr;
}

bool Can_Be_Intercepted(BulletClass const * bullet)
{
	return bullet != nullptr && bullet->Type != nullptr && Interceptable.count(bullet->Type) != 0;
}

} // namespace

void Read_Interceptor_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"Interceptor", "Interceptor.GuardRange", "Interceptor.EliteGuardRange",
		"Interceptor.MinimumGuardRange", "Interceptor.EliteMinimumGuardRange"};
	bool any = false;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	Interceptor & keys = Interceptors[type];
	keys.Enabled = ini->ReadBool(section, "Interceptor", keys.Enabled);
	keys.GuardRange = ini->ReadDouble(section, "Interceptor.GuardRange", keys.GuardRange);
	keys.EliteGuardRange = ini->ReadDouble(section, "Interceptor.EliteGuardRange", keys.EliteGuardRange);
	keys.MinimumGuardRange = ini->ReadDouble(section, "Interceptor.MinimumGuardRange", keys.MinimumGuardRange);
	keys.EliteMinimumGuardRange = ini->ReadDouble(section, "Interceptor.EliteMinimumGuardRange", keys.EliteMinimumGuardRange);
}

void Read_Interceptable(BulletTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "Interceptable")) {
		return;
	}
	if (ini->ReadBool(type->ID, "Interceptable", Interceptable.count(type) != 0)) {
		Interceptable.insert(type);
	} else {
		Interceptable.erase(type);
	}
}

BulletClass * Intercept_Target(TechnoClass * techno)
{
	Interceptor const * const keys = Interceptor_Of(techno);
	if (keys == nullptr || Interceptable.empty() || !techno->IsAlive || techno->InLimbo || !techno->IsOnMap
		|| techno->IsUnderEMP() || techno->Deactivated || techno->Owner == nullptr) {
		return nullptr;
	}
	WeaponStruct const * const weapon = techno->GetWeapon(0);
	if (weapon == nullptr || weapon->WeaponType == nullptr) {
		return nullptr;
	}
	// Modelled: an elite range of 0 or less is the normal one.
	bool const elite = techno->Veterancy.IsElite();
	double const guard = elite && keys->EliteGuardRange > 0.0 ? keys->EliteGuardRange : keys->GuardRange;
	double const minimum = elite && keys->EliteMinimumGuardRange > 0.0 ? keys->EliteMinimumGuardRange
																		 : keys->MinimumGuardRange;
	int reach = static_cast<int>(guard * 256.0);
	if (weapon->WeaponType->Range < reach) {
		reach = weapon->WeaponType->Range;
	}
	int const least = static_cast<int>(minimum * 256.0);
	BulletClass * best = nullptr;
	int bestDistance = 0;
	for (int index = 0; index < BulletClass::Array.Count; ++index) {
		BulletClass * const bullet = BulletClass::Array.Items[index];
		if (!Can_Be_Intercepted(bullet) || !bullet->IsAlive || bullet->InLimbo || Hit.count(bullet) != 0) {
			continue;
		}
		// Modelled: an enemy's projectile (its firer's house), not one whose
		// firer is gone.
		HouseClass const * const house = bullet->Owner != nullptr ? bullet->Owner->Owner : nullptr;
		if (house == nullptr || house == techno->Owner || techno->Owner->IsAlliedWith(house)) {
			continue;
		}
		int const distance = techno->DistanceFrom3D(bullet);
		if (distance > reach || distance < least) {
			continue;
		}
		if (best == nullptr || distance < bestDistance) {
			best = bullet;
			bestDistance = distance;
		}
	}
	return best;
}

bool Update_Interceptor(TechnoClass * techno)
{
	if (Interceptors.empty() || techno == nullptr || techno->RearmTimer.GetTimeLeft() != 0) {
		return false;
	}
	BulletClass * const target = Intercept_Target(techno);
	if (target == nullptr) {
		return false;
	}
	techno->Fire(target, 0);
	return true;
}

void Interceptor_Hit(TechnoClass const * firer, AbstractClass const * target)
{
	if (target == nullptr || Interceptable.empty() || Interceptor_Of(firer) == nullptr
		|| target->WhatAmI() != AbstractType::Bullet) {
		return;
	}
	BulletClass const * const bullet = static_cast<BulletClass const *>(target);
	if (Can_Be_Intercepted(bullet) && bullet->IsAlive) {
		Hit.insert(bullet);
	}
}

bool Intercepted(BulletClass const * bullet)
{
	if (Hit.empty() || Hit.erase(bullet) == 0) {
		return false;
	}
	LastIntercepted = bullet;
	return true;
}

bool Was_Intercepted(BulletClass const * bullet)
{
	return bullet != nullptr && bullet == LastIntercepted;
}

void Forget_Bullet(BulletClass const * bullet)
{
	if (LastIntercepted == bullet) {
		LastIntercepted = nullptr;
	}
	Forget_Crit(bullet);
	if (!Hit.empty()) {
		Hit.erase(bullet);
	}
}

void Reset_Interception()
{
	Interceptors.clear();
	Interceptable.clear();
	Hit.clear();
	LastIntercepted = nullptr;
}

} // namespace Delta2
} // namespace Library
