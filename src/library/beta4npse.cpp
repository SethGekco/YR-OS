// Library Beta 6 (NPSE 2.0): its own tags beside NPatch Extended's
// (CloakStop= restored, FireWhileMoving= for aircraft weapons too, a
// negative SuppressionThreshold= keeps a parasite alive past its host;
// warhead TreeTargeting=, infantry FlyingDeath=, vehicle and aircraft
// IsCrewed= with CrewEscape=; [General] OccupyBuildingRange=, weapon
// OccupyWeaponRange=, [CombatDamage] DestroyableBridges=; projectile
// AirShrapnelWeapon=, ShrapnelWeapons=; ActiveAttack=, CanBeDetected=;
// building PrismType= with its prism keys; the neutral garrison rules,
// an open-topped transport's guard range, falling deployers, lifted
// vehicles left by the Chronosphere); beta4.h.
// [General] AIBuildWalls= is read in beta4ai.cpp.

#include "library/beta4.h"

#include "bullet/bulletclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "locomotion/locomotionclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"
#include "unit/unitclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Beta4 {

namespace {

struct NpseTechno
{
	bool ActiveAttack = false; // ActiveAttack=
	bool Undetectable = false; // CanBeDetected=no
	bool FlyingDeath = false; // FlyingDeath=
	bool Crewed = false;      // IsCrewed=
	double CrewEscape = -1.0; // CrewEscape= (below 0: the rules')
};
std::unordered_map<TechnoTypeClass const *, NpseTechno> NpseTechnos;

// Warhead TreeTargeting= (no).
std::unordered_map<WarheadTypeClass const *, bool> TreeWarheads;

// Building PrismType=yes and its own prism keys (the NPSE 2.0 notes'
// defaults).
struct NpsePrism
{
	int Modifier = 100;    // PrismSupportModifier= (percent, as the rules')
	int Max = 8;           // PrismSupportMax=
	int Delay = 45;        // PrismSupportDelay=
	int Duration = 15;     // PrismSupportDuration=
	int Group = 0;         // PrismGroup= (0: every group)
	int DelayVeteran = 45; // PrismSupportDelayVeteran=
	int DelayElite = 45;   // PrismSupportDelayElite=
};
std::unordered_map<TechnoTypeClass const *, NpsePrism> NpsePrisms;

NpsePrism const * Prism_Of(BuildingTypeClass const * type)
{
	if (!NPSE2() || NpsePrisms.empty()) {
		return nullptr;
	}
	auto const found = NpsePrisms.find(type);
	return found == NpsePrisms.end() ? nullptr : &found->second;
}

void Read_Npse_Prism(TechnoTypeClass const * type, INIClass * ini)
{
	if (ini == CCINIClass::INI_Rules) {
		NpsePrisms.erase(type);
	}
	if (type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	char const * const section = type->ID;
	auto found = NpsePrisms.find(type);
	if (!ini->Exists(section, "PrismType")) {
		if (found == NpsePrisms.end()) {
			return;
		}
	} else if (!ini->ReadBool(section, "PrismType", found != NpsePrisms.end())) {
		if (found != NpsePrisms.end()) {
			NpsePrisms.erase(found);
		}
		return;
	}
	NpsePrism & own = NpsePrisms[type];
	own.Modifier = FPU::Ftol(FPU::Chop_Multiply(
		ini->ReadDouble(section, "PrismSupportModifier", static_cast<double>(own.Modifier) / 100.0), 100.0));
	own.Max = ini->ReadInteger(section, "PrismSupportMax", own.Max);
	own.Delay = ini->ReadInteger(section, "PrismSupportDelay", own.Delay);
	own.Duration = ini->ReadInteger(section, "PrismSupportDuration", own.Duration);
	own.Group = ini->ReadInteger(section, "PrismGroup", own.Group);
	own.DelayVeteran = ini->ReadInteger(section, "PrismSupportDelayVeteran", own.DelayVeteran);
	own.DelayElite = ini->ReadInteger(section, "PrismSupportDelayElite", own.DelayElite);
}

// Projectile AirShrapnelWeapon=, ShrapnelWeapons=.
struct NpseProjectile
{
	bool Air = false;
	bool Everywhere = false;
};
std::unordered_map<BulletTypeClass const *, NpseProjectile> NpseProjectiles;

// Weapon OccupyWeaponRange= (cells, at most 255).
std::unordered_map<WeaponTypeClass const *, int> OccupyRanges;

struct NpseGeneral
{
	int OccupyBuildingRange = -1;    // [General] OccupyBuildingRange= (below 0: not given)
	bool DestroyableBridges = false; // [CombatDamage] DestroyableBridges=
};
NpseGeneral Npse;

} // namespace

void Read_Npse_Techno(TechnoTypeClass const * type, INIClass * ini)
{
	if (ini == CCINIClass::INI_Rules) {
		NpseTechnos.erase(type);
	}
	if (!NPSE2() || type == nullptr || ini == nullptr) {
		return;
	}
	Read_Npse_Prism(type, ini);
	char const * const section = type->ID;
	if (!ini->Exists(section, "FlyingDeath") && !ini->Exists(section, "IsCrewed") && !ini->Exists(section, "CrewEscape")
		&& !ini->Exists(section, "ActiveAttack") && !ini->Exists(section, "CanBeDetected")) {
		return;
	}
	NpseTechno & own = NpseTechnos[type];
	own.ActiveAttack = ini->ReadBool(section, "ActiveAttack", own.ActiveAttack);
	own.Undetectable = !ini->ReadBool(section, "CanBeDetected", !own.Undetectable);
	AbstractType const kind = type->WhatAmI();
	if (kind == AbstractType::InfantryType) {
		own.FlyingDeath = ini->ReadBool(section, "FlyingDeath", own.FlyingDeath);
	} else if (kind == AbstractType::UnitType || kind == AbstractType::AircraftType) {
		own.Crewed = ini->ReadBool(section, "IsCrewed", own.Crewed);
		own.CrewEscape = ini->ReadDouble(section, "CrewEscape", own.CrewEscape);
	}
}

void Read_Npse_Projectile(BulletTypeClass const * type, INIClass * ini)
{
	if (ini == CCINIClass::INI_Rules) {
		NpseProjectiles.erase(type);
	}
	if (!NPSE2() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (!ini->Exists(section, "AirShrapnelWeapon") && !ini->Exists(section, "ShrapnelWeapons")) {
		return;
	}
	NpseProjectile & own = NpseProjectiles[type];
	own.Air = ini->ReadBool(section, "AirShrapnelWeapon", own.Air);
	own.Everywhere = ini->ReadBool(section, "ShrapnelWeapons", own.Everywhere);
}

bool Shrapnel_Allowed(BulletClass const * bullet)
{
	if (!NPSE2() || bullet == nullptr || NpseProjectiles.empty()) {
		return false;
	}
	auto const found = NpseProjectiles.find(bullet->Type);
	if (found == NpseProjectiles.end()) {
		return false;
	}
	if (found->second.Everywhere) {
		return true;
	}
	if (!found->second.Air || bullet->Target == nullptr) {
		return false;
	}
	// An aircraft (anything in the air) or something on a bridge.
	AbstractClass const * const target = bullet->Target;
	if (target->IsInAir()) {
		return true;
	}
	return (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0
		&& static_cast<ObjectClass const *>(target)->OnBridge;
}

bool Active_Attack(TechnoClass const * techno)
{
	if (!NPSE2() || techno == nullptr || SessionClass::Instance.GameMode != static_cast<int>(GameMode::Skirmish)) {
		return false;
	}
	auto const found = NpseTechnos.find(techno->GetTechnoType());
	return found != NpseTechnos.end() && found->second.ActiveAttack;
}

bool Undetectable(TechnoClass const * techno)
{
	if (!NPSE2() || techno == nullptr || NpseTechnos.empty()) {
		return false;
	}
	auto const found = NpseTechnos.find(techno->GetTechnoType());
	return found != NpseTechnos.end() && found->second.Undetectable;
}

void Read_Npse_Warhead(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (ini == CCINIClass::INI_Rules) {
		TreeWarheads.erase(warhead);
	}
	if (!NPSE2() || warhead == nullptr || ini == nullptr || !ini->Exists(warhead->ID, "TreeTargeting")) {
		return;
	}
	bool const old = TreeWarheads.count(warhead) != 0 && TreeWarheads[warhead];
	TreeWarheads[warhead] = ini->ReadBool(warhead->ID, "TreeTargeting", old);
}

void Read_Npse_General(CCINIClass * ini)
{
	if (ini == CCINIClass::INI_Rules) {
		Npse = NpseGeneral{};
	}
	if (!NPSE2() || ini == nullptr) {
		return;
	}
	// A map's own [General] and [CombatDamage] override the rules'.
	Npse.OccupyBuildingRange = ini->ReadInteger("General", "OccupyBuildingRange", Npse.OccupyBuildingRange);
	Npse.DestroyableBridges = ini->ReadBool("CombatDamage", "DestroyableBridges", Npse.DestroyableBridges);
}

void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (ini == CCINIClass::INI_Rules) {
		OccupyRanges.erase(weapon);
	}
	if (!NPSE2() || weapon == nullptr || ini == nullptr || !ini->Exists(weapon->ID, "OccupyWeaponRange")) {
		return;
	}
	int const old = OccupyRanges.count(weapon) != 0 ? OccupyRanges[weapon] : 0;
	int range = ini->ReadInteger(weapon->ID, "OccupyWeaponRange", old);
	if (range < 0) {
		range = 0;
	} else if (range > 255) {
		range = 255;
	}
	OccupyRanges[weapon] = range;
}

int Occupy_Range(WeaponTypeClass const * weapon, int global)
{
	if (!NPSE2() || weapon == nullptr) {
		return global;
	}
	auto const found = OccupyRanges.find(weapon);
	return found != OccupyRanges.end() ? found->second : global;
}

int Occupy_Acquire(int global)
{
	return NPSE2() && Npse.OccupyBuildingRange >= 0 ? Npse.OccupyBuildingRange : global;
}

bool Bridges_Destroyable(bool flag)
{
	if (!NPSE2()) {
		return flag;
	}
	// The map's own [Basic] setting is not asked; a skirmish or network
	// game's "no destroyable bridges" still holds.
	SessionClass const & session = SessionClass::Instance;
	return Npse.DestroyableBridges && (session.GameMode == 0 || session.Config.BridgeDestruction);
}

bool Tree_Targeting(WeaponTypeClass const * weapon, bool global)
{
	if (!NPSE2() || weapon == nullptr) {
		return global;
	}
	WarheadTypeClass const * const warhead = weapon->Warhead;
	if (warhead == nullptr || !warhead->Wood) {
		return false;
	}
	auto const found = TreeWarheads.find(warhead);
	return (found != TreeWarheads.end() && found->second) || global;
}

bool Flying_Death(TechnoTypeClass const * type)
{
	if (!NPSE2() || type == nullptr) {
		return false;
	}
	auto const found = NpseTechnos.find(type);
	return found != NpseTechnos.end() && found->second.FlyingDeath;
}

double Crew_Escape(TechnoTypeClass const * type, double global)
{
	if (!NPSE2() || type == nullptr) {
		return global;
	}
	auto const found = NpseTechnos.find(type);
	if (found == NpseTechnos.end() || !found->second.Crewed || found->second.CrewEscape < 0.0) {
		return global;
	}
	return found->second.CrewEscape;
}

void Reset_Npse()
{
	NpseTechnos.clear();
	TreeWarheads.clear();
	OccupyRanges.clear();
	NpseProjectiles.clear();
	NpsePrisms.clear();
	Npse = NpseGeneral{};
}

bool Is_Prism(BuildingTypeClass const * type)
{
	return type == RulesClass::Instance->PrismType || Prism_Of(type) != nullptr;
}

bool Prism_Supports(BuildingClass const * supporter, BuildingClass const * tower)
{
	if (!Is_Prism(supporter->Type)) {
		return false;
	}
	NpsePrism const * const mine = Prism_Of(supporter->Type);
	NpsePrism const * const theirs = Prism_Of(tower->Type);
	int const group = mine == nullptr ? 0 : mine->Group;
	int const other = theirs == nullptr ? 0 : theirs->Group;
	return group == 0 || other == 0 || group == other;
}

int Prism_Max(BuildingClass const * tower)
{
	NpsePrism const * const keys = Prism_Of(tower->Type);
	return keys == nullptr ? RulesClass::Instance->PrismSupportMax : keys->Max;
}

int Prism_Modifier(BuildingClass const * tower)
{
	NpsePrism const * const keys = Prism_Of(tower->Type);
	return keys == nullptr ? RulesClass::Instance->PrismSupportModifier : keys->Modifier;
}

int Prism_Duration(BuildingClass const * tower)
{
	NpsePrism const * const keys = Prism_Of(tower->Type);
	return keys == nullptr ? RulesClass::Instance->PrismSupportDuration : keys->Duration;
}

void Prism_Delays(BuildingClass const * tower, int * delay, int * veteran, int * elite)
{
	NpsePrism const * const keys = Prism_Of(tower->Type);
	if (keys != nullptr) {
		*delay = keys->Delay;
		*veteran = keys->DelayVeteran;
		*elite = keys->DelayElite;
	}
}

bool Cloak_Stopped(TechnoClass const * techno)
{
	if (!NPSE2() || techno == nullptr) {
		return false;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	return type != nullptr && type->CloakStop;
}

bool Must_Stop(FootClass * foot, WeaponTypeClass const * weapon)
{
	if (!NPSE2() || foot == nullptr || weapon == nullptr || weapon->FireWhileMoving) {
		return false;
	}
	// A foot without a locomotor is not moving.
	return foot->Locomotor != nullptr && foot->Locomotor->Is_Moving_Now();
}

bool Parasite_Survives(TechnoClass const * parasite)
{
	if (!NPSE2() || parasite == nullptr) {
		return false;
	}
	TechnoTypeClass const * const type = parasite->GetTechnoType();
	return type != nullptr && type->SuppressionThreshold < 0;
}

bool Neutral_Locked(BuildingClass const * building)
{
	return NPSE2() && building != nullptr && building->Owner != nullptr && building->Owner->Type->MultiplayPassive
		&& building->Type->CanBeOccupied && building->Type->TechLevel != -1;
}

bool Open_Guard_Range(TechnoClass const * transport, int * range)
{
	if (!NPSE2() || transport == nullptr || !transport->GetTechnoType()->OpenTopped
		|| Delta3::Ignore_Rangefinding(transport)) {
		return false;
	}
	TechnoClass * const self = const_cast<TechnoClass *>(transport);
	int longest = 0;
	for (int i = 0; i < 2; ++i) {
		WeaponStruct const * const slot = self->GetWeapon(i);
		if (slot != nullptr && slot->WeaponType != nullptr) {
			int const reach = Delta4::Attached_Range(transport, slot->WeaponType, slot->WeaponType->Range);
			if (reach > longest) {
				longest = reach;
			}
		}
	}
	for (FootClass * passenger = transport->Passengers.GetFirstPassenger(); passenger != nullptr;
			passenger = static_cast<FootClass *>(passenger->NextObject)) {
		WeaponStruct const * const weapon = Delta3::Open_Weapon(passenger);
		if (weapon != nullptr && weapon->WeaponType != nullptr) {
			int const reach = Delta4::Attached_Range(passenger, weapon->WeaponType, weapon->WeaponType->Range);
			if (reach > longest) {
				longest = reach;
			}
		}
		if (passenger->NextObject != nullptr
			&& (passenger->NextObject->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
			break;
		}
	}
	*range = longest;
	return true;
}

bool Falling_No_Deploy(UnitClass const * unit)
{
	return NPSE2() && unit != nullptr && (unit->HasParachute || unit->IsFallingDown);
}

bool Chrono_Lifted(FootClass const * foot)
{
	return NPSE2() && foot != nullptr && foot->IsAttackedByLocomotor;
}

} // namespace Beta4
} // namespace Library
