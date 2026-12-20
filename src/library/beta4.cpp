// Library Beta 4 to Beta 6's NPExt changes (NPatch Extended; NPSE 2.0
// where it restates them); beta4.h.

#include "library/beta4.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/alpha5.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "spawn/spawnmanagerclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cmath>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Beta4 {

namespace {

// [General] and [AudioVisual].
struct GeneralKeys
{
	int DecloakSound = -2; // -2: not given (CloakSound)
	int PrismDelayVeteran = 45;
	int PrismDelayElite = 45;
	double MindRatio = 0.0;
	int Shake[4] = {0, 0, 0, 0}; // NPSE 2.0's [General] ShakeXlo=, ShakeXhi=, ShakeYlo=, ShakeYhi=
};
GeneralKeys General;

// A techno type's.
struct TechnoKeys
{
	int CloakSound = -2; // -2: not given
	int DecloakSound = -2;
	bool CyclicGattling = false;
	int TurretROT = -1;
	bool TrainPassengers = false;
	int PlanningCount = -1; // AIBasePlanningCount= (NPSE 2.0: AIPlanningCount=); -1 not given
};
std::unordered_map<TechnoTypeClass const *, TechnoKeys> Technos;

// A warhead's.
struct WarheadKeys
{
	bool SuppressInfantry = false;
	bool SuppressVehicles = false;
	bool SparesEnemies = false; // DoesntAffectEnemies=
	bool LocalShake = false;    // IsLocalShake=
	int WeaponShake[4] = {0, 0, 0, 0}; // NPExt's WeaponShakeXlo= to WeaponShakeYhi=
	int FireShake[4] = {0, 0, 0, 0};   // NPSE 2.0's FireShakeXlo= to FireShakeYhi=
	bool FireLocal = false;            // NPSE 2.0's FireLocalShake=
};
std::unordered_map<WarheadTypeClass const *, WarheadKeys> Warheads;

WarheadKeys const * Keys_Of(WarheadTypeClass const * warhead)
{
	auto const found = Warheads.find(warhead);
	return found == Warheads.end() ? nullptr : &found->second;
}

WarheadTypeClass const * Killing = nullptr;

TechnoKeys const * Keys_Of(TechnoTypeClass const * type)
{
	auto const found = Technos.find(type);
	return found == Technos.end() ? nullptr : &found->second;
}

TechnoKeys const * Keys_Of(TechnoClass const * techno)
{
	return techno == nullptr ? nullptr : Keys_Of(techno->GetTechnoType());
}

// A sound by name (-1 for an unknown one), `sound` when not given.
int Sound(INIClass * ini, char const * section, char const * key, int sound)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) == 0) {
		return sound;
	}
	return VocClass::FindIndex(value);
}

bool Given(INIClass * ini, char const * section, char const * key)
{
	char value[0x40];
	return ini->ReadString(section, key, "", value, sizeof(value)) > 0;
}

// The type of `earner` when it is Trainable=yes, else null.
TechnoTypeClass * Trainable(TechnoClass const * earner)
{
	if (earner == nullptr) {
		return nullptr;
	}
	TechnoTypeClass * const type = earner->GetTechnoType();
	return type != nullptr && type->Trainable ? type : nullptr;
}

// `share` of a kill's worth to `earner`, measured against its own price
// (the victim owner's, as gamemd's).
void Earn(TechnoClass * earner, TechnoTypeClass * type, TechnoClass * victim, int share)
{
	if (share > 0) {
		earner->Veterancy.Add(type->GetActualCost(victim->Owner), share);
	}
}

} // namespace

bool In_Series()
{
	return Beta_Series() == 4 || Beta_Series() == 5;
}

bool Line()
{
	return Beta_Series() >= 4;
}

bool NPSE2()
{
	return Beta_Series() == 6;
}

void Read_General(CCINIClass * ini)
{
	if (!Line() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		General = GeneralKeys{};
	}
	Read_Emp_General(ini);
	Read_Ai_General(ini);
	Read_Npse_General(ini);
	General.DecloakSound = Sound(ini, "AudioVisual", "DecloakSound", General.DecloakSound);
	General.PrismDelayVeteran = ini->ReadInteger("General", "PrismSupportDelayVeteran", General.PrismDelayVeteran);
	General.PrismDelayElite = ini->ReadInteger("General", "PrismSupportDelayElite", General.PrismDelayElite);
	General.MindRatio = ini->ReadDouble("General", "MindControllerGainExperienceRatio", General.MindRatio);
	if (NPSE2()) {
		static char const * const names[] = {"ShakeXlo", "ShakeXhi", "ShakeYlo", "ShakeYhi"};
		for (int i = 0; i < 4; ++i) {
			General.Shake[i] = ini->ReadInteger("General", names[i], General.Shake[i]);
		}
	}
}

void Read_Techno_Type(TechnoTypeClass * type, INIClass * ini)
{
	if (!Line() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Technos.erase(type);
	}
	Read_Emp_Techno(type, ini);
	Read_Blast_Techno(type, ini);
	Read_Deploy_Techno(type, ini);
	Read_Ai_Techno(type, ini);
	Read_Burst_Techno(type, ini);
	Read_Npse_Techno(type, ini);
	if (NPSE2()) {
		// CloningFacility=, Cloneable= (Ares's cloning, Gamma 2).
		Gamma2::Read_Factory_Keys(type, ini);
	}
	char const * const section = type->ID;
	static char const * const keys[] = {"CloakSound", "DecloakSound", "IsCyclicGattling", "TurretROT", "TrainPassengers",
		"AIBasePlanningCount", "AIPlanningCount"};
	bool any = false;
	for (char const * key : keys) {
		any = any || Given(ini, section, key);
	}
	if (!any) {
		return;
	}
	TechnoKeys & own = Technos[type];
	own.CloakSound = Sound(ini, section, "CloakSound", own.CloakSound);
	own.DecloakSound = Sound(ini, section, "DecloakSound", own.DecloakSound);
	own.CyclicGattling = ini->ReadBool(section, "IsCyclicGattling", own.CyclicGattling);
	own.TrainPassengers = ini->ReadBool(section, "TrainPassengers", own.TrainPassengers);
	if (In_Series()) {
		own.TurretROT = ini->ReadInteger(section, "TurretROT", own.TurretROT);
	}
	if (type->WhatAmI() == AbstractType::BuildingType) {
		own.PlanningCount = ini->ReadInteger(section, NPSE2() ? "AIPlanningCount" : "AIBasePlanningCount", own.PlanningCount);
	}
}

void Read_Warhead_Type(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!Line() || warhead == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Warheads.erase(warhead);
	}
	Read_Emp_Warhead(warhead, ini);
	Read_Blast_Warhead(warhead, ini);
	Read_Npse_Warhead(warhead, ini);
	char const * const section = warhead->ID;
	static char const * const keys[] = {"SuppressesInfantryDeathWeapon", "SuppressesVehiclesDeathWeapon",
		"DoesntAffectEnemies", "IsLocalShake", "WeaponShakeXlo", "WeaponShakeXhi", "WeaponShakeYlo", "WeaponShakeYhi",
		"FireShakeXlo", "FireShakeXhi", "FireShakeYlo", "FireShakeYhi", "FireLocalShake"};
	bool any = false;
	for (char const * key : keys) {
		any = any || Given(ini, section, key);
	}
	if (!any) {
		return;
	}
	WarheadKeys & own = Warheads[warhead];
	own.SuppressInfantry = ini->ReadBool(section, "SuppressesInfantryDeathWeapon", own.SuppressInfantry);
	if (NPSE2()) {
		own.SuppressVehicles = ini->ReadBool(section, "SuppressesVehiclesDeathWeapon", own.SuppressVehicles);
	}
	own.SparesEnemies = ini->ReadBool(section, "DoesntAffectEnemies", own.SparesEnemies);
	own.LocalShake = ini->ReadBool(section, "IsLocalShake", own.LocalShake);
	static char const * const weaponShakes[] = {"WeaponShakeXlo", "WeaponShakeXhi", "WeaponShakeYlo", "WeaponShakeYhi"};
	static char const * const fireShakes[] = {"FireShakeXlo", "FireShakeXhi", "FireShakeYlo", "FireShakeYhi"};
	for (int i = 0; i < 4; ++i) {
		if (In_Series()) {
			own.WeaponShake[i] = ini->ReadInteger(section, weaponShakes[i], own.WeaponShake[i]);
		}
		if (NPSE2()) {
			own.FireShake[i] = ini->ReadInteger(section, fireShakes[i], own.FireShake[i]);
		}
	}
	if (NPSE2()) {
		own.FireLocal = ini->ReadBool(section, "FireLocalShake", own.FireLocal);
	}
}

WarheadTypeClass * Anim_Warhead(AnimTypeClass const * type, WarheadTypeClass * fallback)
{
	return Line() && type != nullptr && type->Warhead != nullptr ? type->Warhead : fallback;
}

void Set_Killing_Warhead(WarheadTypeClass const * warhead)
{
	Killing = warhead;
}

bool Death_Weapon_Suppressed(TechnoClass const * techno)
{
	WarheadKeys const * const keys = Line() && Killing != nullptr ? Keys_Of(Killing) : nullptr;
	if (keys == nullptr || techno == nullptr) {
		return false;
	}
	AbstractType const kind = techno->WhatAmI();
	return (keys->SuppressInfantry && kind == AbstractType::Infantry) || (keys->SuppressVehicles && kind == AbstractType::Unit);
}

bool Explodes_In_Air(TechnoTypeClass const * type)
{
	return Line() && type != nullptr && type->WhatAmI() == AbstractType::AircraftType && type->Explodes;
}

bool Spares_Enemy(WarheadTypeClass const * warhead, HouseClass const * attacker, HouseClass const * victim)
{
	WarheadKeys const * const keys = Line() ? Keys_Of(warhead) : nullptr;
	if (keys == nullptr || !keys->SparesEnemies || attacker == nullptr || victim == nullptr) {
		return false;
	}
	return attacker != victim && !attacker->IsAlliedWith(victim);
}

namespace {

// Whether `weapon` can do nothing to `target` (fix 92's list).
bool Weapon_Cannot_Affect(TechnoClass const * attacker, TechnoClass const * target, WeaponTypeClass const * weapon)
{
	if (weapon == nullptr || weapon->Warhead == nullptr) {
		return false;
	}
	WarheadTypeClass const * const warhead = weapon->Warhead;
	TechnoTypeClass const * const type = target->GetTechnoType();
	if (type == nullptr) {
		return false;
	}
	if (Spares_Enemy(warhead, attacker->Owner, target->Owner)) {
		return true;
	}
	if ((warhead->Poison && type->ImmuneToPoison) || (warhead->PsychicDamage && type->ImmuneToPsionicWeapons)
		|| (weapon->RadLevel > 0 && type->ImmuneToRadiation)) {
		return true;
	}
	if (NPSE2() && warhead->MindControl && type->ImmuneToPsionics) {
		return true;
	}
	return Alpha5::Immune(const_cast<TechnoClass *>(target), warhead);
}

} // namespace

bool Cannot_Affect(TechnoClass const * attacker, TechnoClass const * target, int index)
{
	if (!Line() || attacker == nullptr || target == nullptr) {
		return false;
	}
	TechnoClass * const self = const_cast<TechnoClass *>(attacker);
	WeaponStruct const * const weapon = self->GetWeapon(index);
	if (weapon != nullptr && Weapon_Cannot_Affect(attacker, target, weapon->WeaponType)) {
		return true;
	}
	if (index == 1 && In_Series()) {
		WeaponStruct const * const primary = self->GetWeapon(0);
		return primary != nullptr && Weapon_Cannot_Affect(attacker, target, primary->WeaponType);
	}
	return false;
}

bool Curtain_Untargetable()
{
	return In_Series();
}

int Attack_Voice(TechnoTypeClass const * type, int index, bool elite, int voice)
{
	if (!In_Series() || type == nullptr) {
		return voice;
	}
	if (index == 0) {
		return -1;
	}
	if (elite && type->VoiceSecondaryEliteWeaponAttack != -1) {
		return type->VoiceSecondaryEliteWeaponAttack;
	}
	return type->VoiceSecondaryWeaponAttack;
}

void Add_Planning_Counts(HouseClass const * house, DynamicVectorClass<BuildingTypeClass *> & order)
{
	if (!Line() || house == nullptr || Technos.empty()) {
		return;
	}
	std::vector<BuildingTypeClass *> types;
	for (int i = 0; i < order.Count; ++i) {
		BuildingTypeClass * const type = order.Items[i];
		bool seen = false;
		for (BuildingTypeClass * const known : types) {
			seen = seen || known == type;
		}
		if (type != nullptr && !seen) {
			types.push_back(type);
		}
	}
	for (BuildingTypeClass * const type : types) {
		TechnoKeys const * const keys = Keys_Of(type);
		if (keys == nullptr || keys->PlanningCount < 0) {
			continue;
		}
		int count = keys->PlanningCount;
		// NPExt: no more than BuildLimit=; NPSE 2.0 lifts that.
		if (In_Series() && type->BuildLimit > 0 && count > type->BuildLimit) {
			count = type->BuildLimit;
		}
		int extra = count - 1; // 0 and 1 plan one: none extra
		int at = -1;
		for (int i = 0; i < order.Count && at == -1; ++i) {
			if (order.Items[i] == type) {
				at = i;
			}
		}
		for (; extra > 0 && at >= 0; --extra) {
			int const position = ScenarioClass::Instance->Random.RandomRanged(at, order.Count - 1);
			order.InsertAfter(type, position);
		}
	}
}

bool Fix(int number)
{
	if (In_Series()) {
		return number >= 1 && number <= 99;
	}
	if (!NPSE2()) {
		return false;
	}
	static int const restated[] = {2, 3, 4, 5, 11, 15, 18, 24, 28, 34, 42, 48, 49, 51, 52, 73, 89, 92, 93, 94};
	for (int listed : restated) {
		if (listed == number) {
			return true;
		}
	}
	return false;
}

bool Prism_Cannot_Support(BuildingClass const * tower)
{
	if (!Fix(18) || tower == nullptr) {
		return false;
	}
	Mission const mission = const_cast<BuildingClass *>(tower)->GetCurrentMission();
	return mission == Mission::Construction || mission == Mission::Selling;
}

double Verses_Threshold(double exact, double stock)
{
	return Fix(67) ? exact : stock;
}

namespace {

// Whether `coords` show in the tactical view.
bool In_View(CoordStruct const & coords)
{
	if (TacticalClass::Instance == nullptr) {
		return false;
	}
	Point2D client{0, 0};
	TacticalClass::Instance->CoordsToClient(&coords, &client);
	RectangleStruct const & view = DSurface::ViewBounds;
	return client.X >= 0 && client.Y >= 0 && client.X < view.Width && client.Y < view.Height;
}

// Shakes the screen by a range lo..hi on each axis, as BulletClass::
// Detonate does (an axis with both 0 is left alone).
void Shake(int const (&range)[4])
{
	if (range[0] != 0 || range[1] != 0) {
		MapClass::Instance.ScreenShakeX = Randomizer::Global.RandomRanged(range[0], range[1]);
	}
	if (range[2] != 0 || range[3] != 0) {
		MapClass::Instance.ScreenShakeY = Randomizer::Global.RandomRanged(range[2], range[3]);
	}
}

} // namespace

bool Shake_Here(WarheadTypeClass const * warhead, CoordStruct const & coords)
{
	WarheadKeys const * const keys = Line() ? Keys_Of(warhead) : nullptr;
	return keys == nullptr || !keys->LocalShake || In_View(coords);
}

void Warhead_Shake(WarheadTypeClass const * warhead, CoordStruct const & coords)
{
	if (!Line() || warhead == nullptr || !Shake_Here(warhead, coords)) {
		return;
	}
	int const range[4] = {warhead->ShakeXlo, warhead->ShakeXhi, warhead->ShakeYlo, warhead->ShakeYhi};
	Shake(range);
}

void Fire_Shake(TechnoClass const * firer, WeaponTypeClass const * weapon)
{
	if (!Line() || firer == nullptr || weapon == nullptr) {
		return;
	}
	WarheadKeys const * const keys = Keys_Of(weapon->Warhead);
	if (keys == nullptr) {
		return;
	}
	CoordStruct const at = firer->Location;
	if (In_Series()) {
		if (In_View(at)) {
			Shake(keys->WeaponShake);
		}
	} else if (!keys->FireLocal || In_View(at)) {
		Shake(keys->FireShake);
	}
}

void Destroyed_Shake(TechnoClass const * victim)
{
	if (!Line() || victim == nullptr) {
		return;
	}
	TechnoTypeClass const * const type = victim->GetTechnoType();
	int const threshold = RulesClass::Instance->ShakeScreen;
	if (type == nullptr || threshold <= 0 || !In_View(victim->Location)) {
		return;
	}
	AbstractType const kind = victim->WhatAmI();
	if (In_Series()) {
		if (kind != AbstractType::Building || type->Strength <= threshold) {
			return;
		}
		double const size = 3.0 * std::log2(static_cast<double>(type->Strength))
			- 2.0 * std::log2(static_cast<double>(threshold));
		int const pixels = static_cast<int>(size);
		if (pixels > 0) {
			MapClass::Instance.ScreenShakeY = pixels;
		}
		return;
	}
	if ((kind == AbstractType::Building || kind == AbstractType::Unit) && type->Strength >= threshold) {
		Shake(General.Shake);
	}
}

bool Clear_Shake()
{
	return Fix(79);
}

int Prism_Support_Modifier(int read, bool present)
{
	// Ares's own fix (Gamma 1) has divided already when it is chosen.
	return !Line() || present || Gamma1::In_Series() ? read : read / 100;
}

int Cloak_Sound(TechnoClass const * techno, bool cloaking, int sound)
{
	if (!Line()) {
		return sound;
	}
	TechnoKeys const * const keys = Keys_Of(techno);
	int const own = keys == nullptr ? -2 : cloaking ? keys->CloakSound : keys->DecloakSound;
	if (own != -2) {
		return own;
	}
	return !cloaking && General.DecloakSound != -2 ? General.DecloakSound : sound;
}

bool Cyclic_Gattling(TechnoTypeClass const * type)
{
	TechnoKeys const * const keys = Line() ? Keys_Of(type) : nullptr;
	return keys != nullptr && keys->CyclicGattling && type->IsGattling;
}

int Prism_Support_Delay(BuildingClass const * tower, int delay)
{
	if (!Line() || tower == nullptr) {
		return delay;
	}
	int veteran = General.PrismDelayVeteran;
	int elite = General.PrismDelayElite;
	// NPSE 2.0: a PrismType=yes building's own.
	Prism_Delays(tower, &delay, &veteran, &elite);
	if (tower->Veterancy.IsElite()) {
		return elite;
	}
	return tower->Veterancy.IsVeteran() ? veteran : delay;
}

int Turret_ROT(TechnoTypeClass const * type, int rot)
{
	TechnoKeys const * const keys = In_Series() ? Keys_Of(type) : nullptr;
	return keys != nullptr && keys->TurretROT >= 0 ? keys->TurretROT : rot;
}

bool Share_Experience(TechnoClass * victim, TechnoClass * destroyer, int cost)
{
	if (!Line() || victim == nullptr || destroyer == nullptr) {
		return false;
	}
	// 5: a mind-controlled killer.
	TechnoClass * const controller = destroyer->MindControlledBy;
	if (controller != nullptr && General.MindRatio > 0.0) {
		TechnoTypeClass * const own = Trainable(destroyer);
		if (own == nullptr) {
			return true; // "untrainable: nobody gains"
		}
		double const ratio = General.MindRatio < 1.0 ? General.MindRatio : 1.0;
		int const part = static_cast<int>(cost * ratio);
		if (TechnoTypeClass * const type = Trainable(controller)) {
			Earn(controller, type, victim, part);
			Promote_Spawns(controller);
		}
		Earn(destroyer, own, victim, cost - part);
		Promote_Spawns(destroyer);
		return true;
	}
	// 2: a passenger of a TrainPassengers=yes open-topped vehicle.
	TechnoClass * const transport = destroyer->Transporter;
	if (destroyer->InOpenToppedTransport && transport != nullptr) {
		TechnoKeys const * const keys = Keys_Of(transport);
		if (keys != nullptr && keys->TrainPassengers) {
			TechnoTypeClass * const own = Trainable(destroyer);
			if (own != nullptr && !destroyer->Veterancy.IsElite()) {
				Earn(destroyer, own, victim, cost);
			} else if (TechnoTypeClass * const type = Trainable(transport)) {
				Earn(transport, type, victim, cost);
				Promote_Spawns(transport);
			}
			return true;
		}
	}
	// 22: a spawned aircraft and its spawner, both trainable.
	TechnoClass * const spawner = destroyer->SpawnOwner;
	if (In_Series() && spawner != nullptr && spawner != destroyer) {
		TechnoTypeClass * const own = Trainable(destroyer);
		TechnoTypeClass * const type = Trainable(spawner);
		if (own != nullptr && type != nullptr && !own->MissileSpawn) {
			Earn(destroyer, own, victim, cost);
			Earn(spawner, type, victim, cost);
			Promote_Spawns(spawner);
			return true;
		}
	}
	return false;
}

void Promote_Spawns(TechnoClass * carrier)
{
	if (!In_Series() || carrier == nullptr || carrier->SpawnManager == nullptr) {
		return;
	}
	bool const elite = carrier->Veterancy.IsElite();
	bool const veteran = carrier->Veterancy.IsVeteran();
	if (!elite && !veteran) {
		return;
	}
	auto & nodes = carrier->SpawnManager->SpawnedNodes;
	for (int index = 0; index < nodes.Count; ++index) {
		AircraftClass * const unit = nodes.Items[index] == nullptr ? nullptr : nodes.Items[index]->Unit;
		if (unit == nullptr || unit->Veterancy.IsElite()) {
			continue;
		}
		if (elite) {
			unit->Veterancy.SetElite(true);
		} else if (!unit->Veterancy.IsVeteran()) {
			unit->Veterancy.SetVeteran(true);
		}
	}
}

void Reset()
{
	General = GeneralKeys{};
	Technos.clear();
	Warheads.clear();
	Killing = nullptr;
	Reset_Emp();
	Reset_Blast();
	Reset_Deploy();
	Reset_Ai();
	Reset_Burst();
	Reset_Mind();
	Reset_Fire();
	Reset_Npse();
}

} // namespace Beta4
} // namespace Library
