// Library Gamma 11 (Ares 2.0): build time (new/buildtime) and the
// animations' Weapon= and Damage.Delay= (new/animations) (gamma11.h).

#include "library/gamma11.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/gamma4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <cstring>
#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma11 {

namespace {

struct BuildKeys
{
	double Speed = -1.0;          // BuildTime.Speed= (-1: [General] BuildSpeed)
	int Cost = -1;                // BuildTime.Cost= (-1: Cost)
	double LowPowerPenalty = -1.0; // BuildTime.LowPowerPenalty=
	double MinLowPower = -1.0;     // BuildTime.MinLowPower=
	double MaxLowPower = -1.0;     // BuildTime.MaxLowPower=
	double MultipleFactory = -1.0; // BuildTime.MultipleFactory=
	bool HasLowPowerPenalty = false;
	bool HasMinLowPower = false;
	bool HasMaxLowPower = false;
	bool HasMultipleFactory = false;
};

std::unordered_map<TechnoTypeClass const *, BuildKeys> Builds;

struct AnimKeys
{
	std::string Weapon;           // Weapon= (none)
	WeaponTypeClass * Resolved = nullptr;
	bool Looked = false;
	int DamageDelay = 0;          // Damage.Delay= (0: none)
};

std::unordered_map<AnimTypeClass const *, AnimKeys> Anims;
// Animation frames left before the next delayed damage.
std::unordered_map<AnimClass const *, int> Waits;

BuildKeys const * Build_Keys(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || Builds.empty()) {
		return nullptr;
	}
	auto const found = Builds.find(type);
	return found != Builds.end() ? &found->second : nullptr;
}

AnimKeys * Anim_Keys(AnimTypeClass const * type)
{
	if (!In_Series() || type == nullptr || Anims.empty()) {
		return nullptr;
	}
	auto const found = Anims.find(type);
	return found != Anims.end() ? &found->second : nullptr;
}

WeaponTypeClass * Weapon_Of(AnimKeys * keys)
{
	if (keys == nullptr || keys->Weapon.empty()) {
		return nullptr;
	}
	if (!keys->Looked) {
		// Looked up when first used: the weapon must be known by then.
		int const index = WeaponTypeClass::FindIndex(keys->Weapon.c_str());
		keys->Resolved = index >= 0 ? WeaponTypeClass::Array.Items[index] : nullptr;
		keys->Looked = true;
	}
	return keys->Resolved != nullptr && keys->Resolved->Projectile != nullptr ? keys->Resolved : nullptr;
}

} // namespace

void Read_Build_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"BuildTime.Speed", "BuildTime.Cost", "BuildTime.LowPowerPenalty",
		"BuildTime.MinLowPower", "BuildTime.MaxLowPower", "BuildTime.MultipleFactory"};
	bool any = false;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	BuildKeys & keys = Builds[type];
	keys.Speed = ini->ReadDouble(section, "BuildTime.Speed", keys.Speed);
	keys.Cost = ini->ReadInteger(section, "BuildTime.Cost", keys.Cost);
	if (ini->Exists(section, "BuildTime.LowPowerPenalty")) {
		keys.LowPowerPenalty = ini->ReadDouble(section, "BuildTime.LowPowerPenalty", 0.0);
		keys.HasLowPowerPenalty = true;
	}
	if (ini->Exists(section, "BuildTime.MinLowPower")) {
		keys.MinLowPower = ini->ReadDouble(section, "BuildTime.MinLowPower", 0.0);
		keys.HasMinLowPower = true;
	}
	if (ini->Exists(section, "BuildTime.MaxLowPower")) {
		keys.MaxLowPower = ini->ReadDouble(section, "BuildTime.MaxLowPower", 0.0);
		keys.HasMaxLowPower = true;
	}
	if (ini->Exists(section, "BuildTime.MultipleFactory")) {
		keys.MultipleFactory = ini->ReadDouble(section, "BuildTime.MultipleFactory", 0.0);
		keys.HasMultipleFactory = true;
	}
}

bool Build_Speed(TechnoTypeClass const * type, int * speed)
{
	BuildKeys const * const keys = Build_Keys(type);
	if (keys == nullptr || (keys->Speed < 0.0 && keys->Cost < 0)) {
		return false;
	}
	// gamemd's own: cost times BuildSpeed times 0.9.
	double const minutes = keys->Speed >= 0.0 ? keys->Speed : RulesClass::Instance->BuildSpeed;
	int const cost = keys->Cost >= 0 ? keys->Cost : type->Cost;
	*speed = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(cost), minutes), 0.9));
	return true;
}

bool Build_Time_Final(TechnoTypeClass const * type)
{
	BuildKeys const * const keys = Build_Keys(type);
	return keys != nullptr && keys->Speed >= 0.0;
}

float Low_Power_Penalty(TechnoTypeClass const * type, float stock)
{
	BuildKeys const * const keys = Build_Keys(type);
	return keys != nullptr && keys->HasLowPowerPenalty ? static_cast<float>(keys->LowPowerPenalty) : stock;
}

float Min_Low_Power(TechnoTypeClass const * type, float stock)
{
	BuildKeys const * const keys = Build_Keys(type);
	return keys != nullptr && keys->HasMinLowPower ? static_cast<float>(keys->MinLowPower) : stock;
}

float Max_Low_Power(TechnoTypeClass const * type, float stock)
{
	BuildKeys const * const keys = Build_Keys(type);
	return keys != nullptr && keys->HasMaxLowPower ? static_cast<float>(keys->MaxLowPower) : stock;
}

float Multiple_Factory(TechnoTypeClass const * type, float stock)
{
	BuildKeys const * const keys = Build_Keys(type);
	return keys != nullptr && keys->HasMultipleFactory ? static_cast<float>(keys->MultipleFactory) : stock;
}

void Read_Anim_Type(AnimTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (!ini->Exists(section, "Weapon") && !ini->Exists(section, "Damage.Delay")) {
		return;
	}
	AnimKeys & keys = Anims[type];
	if (ini->Exists(section, "Weapon")) {
		char value[0x40];
		ini->ReadString(section, "Weapon", "", value, sizeof(value));
		std::string name(value);
		std::string upper = name;
		for (char & c : upper) {
			if (c >= 'a' && c <= 'z') {
				c = static_cast<char>(c - 'a' + 'A');
			}
		}
		keys.Weapon = upper == "NONE" || upper == "<NONE>" ? std::string() : name;
		keys.Resolved = nullptr;
		keys.Looked = false;
	}
	keys.DamageDelay = ini->ReadInteger(section, "Damage.Delay", keys.DamageDelay);
}

bool Anim_Weapon(AnimClass * anim, int damage, CoordStruct const & where)
{
	WeaponTypeClass * const weapon = anim != nullptr ? Weapon_Of(Anim_Keys(anim->Type)) : nullptr;
	if (weapon == nullptr) {
		return false;
	}
	CellClass * const cell = MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(where.X / 256),
		static_cast<short>(where.Y / 256)});
	// The animation's damage, the weapon's projectile, warhead and Bright,
	// detonated where the animation is; owned by no one (no house passed).
	BulletClass * const bullet = weapon->Projectile->CreateBullet(cell, nullptr, damage, weapon->Warhead, 0,
		weapon->Bright);
	if (bullet != nullptr) {
		Gamma4::Anim_Damage(nullptr);
		bullet->SetWeaponType(weapon);
		bullet->Limbo();
		bullet->Detonate(where);
		bullet->Release();
		Gamma4::Anim_Damage(anim);
	}
	return true;
}

bool Delayed_Damage(AnimClass * anim)
{
	if (anim == nullptr || anim->HasExtras) {
		return false;
	}
	AnimKeys * const keys = Anim_Keys(anim->Type);
	if (keys == nullptr || keys->DamageDelay <= 0 || anim->Type->Damage < 1.0) {
		return false;
	}
	// The first frame deals at once, then one in every Damage.Delay
	// animation frames.
	auto const found = Waits.find(anim);
	int const left = found != Waits.end() ? found->second : 0;
	if (left > 0) {
		Waits[anim] = left - 1;
		return true;
	}
	Waits[anim] = keys->DamageDelay - 1;
	if (anim->IsInert) {
		return true;
	}
	double step = anim->Type->Damage;
	if (anim->OwnerObject != nullptr && anim->OwnerObject->WhatAmI() == AbstractType::Terrain) {
		step = FPU::Chop_Multiply(step, 5.0);
	}
	int const damage = FPU::Ftol(step);
	CoordStruct buffer;
	CoordStruct const where = *anim->GetCoords(&buffer);
	Gamma4::Anim_Damage(anim);
	if (!Anim_Weapon(anim, damage, where)) {
		WarheadTypeClass * warhead = std::strcmp(anim->Type->ID, "INVISO") == 0 ? RulesClass::Instance->C4Warhead
			: RulesClass::Instance->FlameDamage2;
		warhead = Gamma1::Anim_Warhead(anim->Type, warhead);
		MapClass::DamageArea(where, damage, nullptr, warhead, true, nullptr);
	}
	Gamma4::Anim_Damage(nullptr);
	return true;
}

void Forget_Anim(AnimClass const * anim)
{
	if (!Waits.empty()) {
		Waits.erase(anim);
	}
}

void Reset_Builds()
{
	Builds.clear();
	Anims.clear();
	Waits.clear();
}

} // namespace Gamma11
} // namespace Library
