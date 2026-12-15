// Library Delta 4 (Phobos 0.4): superweapons launching other
// superweapons (SW.Next=) and a warhead or weapon going off at the target
// (Detonate.*=) (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [SuperWeaponType] SW.Next= (SuperWeaponTypes) go off at the same cell
// when it is launched (SuperClass::Launch), picked by SW.Next.RollChances=
// and SW.Next.RandomWeightsN= as LimboDelivery's (Delta 3's rolls; every
// one when neither is given). SW.Next.RealLaunch= (yes): only weapons the
// house has, their Money.Amount= paid; .IgnoreInhibitors= (no),
// .IgnoreDesignators= (yes): Delta 3's LaunchSW= rules (Launch_Listed).
// A weapon already firing in the chain is not fired again by it
// (modelled: a chain that comes back to itself stops there).
//
// Detonate.Weapon= (it wins) or Detonate.Warhead= go off at the target
// cell, or at the firing building with Detonate.AtFirer= (none: nothing),
// as fired by the house's building granting the weapon (SuperWeapon=,
// SuperWeapon2=, Ares' SuperWeapons= or an upgrade's), the one nearest
// the cell (modelled), else with no firer and the weapon's house.
// Detonate.Damage= (not given: the weapon's Damage=, a warhead's 0).
// Detonate.Warhead.Full= (yes): the warhead through a projectile of its
// own (Detonate_Full); no: area damage and the library's warhead keys
// (Delta 3's Detonate_At).
//
// [General] AIChronoSphereSW= and AIChronoWarpSW=: the weapons the AI's
// script actions 56, 57 and 10104 chronoshift with (AI_Chrono_Super;
// not given: the last of [SuperWeaponTypes] of Type=ChronoSphere, of
// Type=ChronoWarp; with only the sphere given the warp is its
// SW.PostDependent= when it has one, Ares' key read here too). In the
// series the chosen weapons fire by their own index (AI_Fire_Index;
// gamemd hands the kind as the index).
//
// [General] ChronoSphereDelay= (60) and ChronoSpherePreDelay= (0), and the
// same keys on a TechnoType (not given: [General]'s): a unit a Type=
// ChronoSphere/ChronoWarp weapon moves (TeleportLocomotionClass, held
// with IsImmobilized) shows as warped out for ChronoSphereDelay= frames
// before it jumps (gamemd: 60, fixed), after waiting ChronoSpherePreDelay=
// frames held where it is (gamemd: none). Modelled: the page says both
// delays are the warp-in's, before and after the jump, without naming
// which gamemd wait each replaces; the defaults keep gamemd's timing (the
// wait after landing stays ChronoDelay='s, Delta 2's per type). The wait
// is kept by the unit's UniqueID, not saved.
//
// [SuperWeaponType] TabIndex= (1): the sidebar tab of the weapon's cameo,
// 0 buildings, 1 the arsenal, 2 infantry, 3 vehicles (Super_Tab, in
// SidebarClass's tab choices; another value keeps the arsenal, modelled).

#include "library/delta4.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta3.h"
#include "library/delta3rolls.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <algorithm>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

struct Super_Keys
{
	std::vector<std::string> Next; // SW.Next=
	Delta3::Rolls NextRolls;       // SW.Next.RollChances=, .RandomWeightsN=
	bool RealLaunch = true;        // SW.Next.RealLaunch=
	bool IgnoreInhibitors = false; // SW.Next.IgnoreInhibitors=
	bool IgnoreDesignators = true; // SW.Next.IgnoreDesignators=
	WarheadTypeClass * Warhead = nullptr; // Detonate.Warhead=
	bool WarheadFull = true;              // Detonate.Warhead.Full=
	WeaponTypeClass * Weapon = nullptr;   // Detonate.Weapon=
	int Damage = -1;                      // Detonate.Damage= (-1: not given)
	bool DamageGiven = false;
	bool AtFirer = false;                 // Detonate.AtFirer=
};

std::unordered_map<SuperWeaponTypeClass const *, Super_Keys> superKeys;
std::vector<SuperWeaponTypeClass const *> chain; // the weapons firing, SW.Next='s
std::string chronoSphere; // [General] AIChronoSphereSW=
std::string chronoWarp;   // [General] AIChronoWarpSW=
std::unordered_map<SuperWeaponTypeClass const *, std::string> postDependents; // SW.PostDependent=
int sphereDelay = 60;   // [General] ChronoSphereDelay=
int spherePreDelay = 0; // [General] ChronoSpherePreDelay=
std::unordered_map<TechnoTypeClass const *, int> typeDelays;    // ChronoSphereDelay=
std::unordered_map<TechnoTypeClass const *, int> typePreDelays; // ChronoSpherePreDelay=
std::unordered_map<int, int> preWaits; // a unit's UniqueID: the frame its pre-delay ends
std::unordered_map<SuperWeaponTypeClass const *, int> superTabs; // TabIndex=

Super_Keys const * Keys_Of(SuperWeaponTypeClass const * type)
{
	if (superKeys.empty() || type == nullptr) {
		return nullptr;
	}
	auto const found = superKeys.find(type);
	return found != superKeys.end() ? &found->second : nullptr;
}

bool Words(INIClass * ini, char const * section, char const * key, std::vector<std::string> * words)
{
	if (!ini->Exists(section, key)) {
		return false;
	}
	char value[0x800];
	ini->ReadString(section, key, "", value, sizeof(value));
	words->clear();
	std::string word;
	for (char const * c = value;; ++c) {
		if (*c == ',' || *c == '\0') {
			std::size_t const first = word.find_first_not_of(" \t");
			std::size_t const last = word.find_last_not_of(" \t");
			if (first != std::string::npos) {
				words->push_back(word.substr(first, last - first + 1));
			}
			word.clear();
			if (*c == '\0') {
				break;
			}
		} else {
			word += *c;
		}
	}
	return true;
}

bool Grants(BuildingClass const * building, int index)
{
	BuildingTypeClass const * const type = building->Type;
	if (type == nullptr) {
		return false;
	}
	if (type->SuperWeapon == index || type->SuperWeapon2 == index || Gamma7::Listed_Super(type, index)) {
		return true;
	}
	for (BuildingTypeClass const * upgrade : building->Upgrades) {
		if (upgrade != nullptr && (upgrade->SuperWeapon == index || upgrade->SuperWeapon2 == index)) {
			return true;
		}
	}
	return false;
}

// The house's living building granting the weapon nearest the cell.
BuildingClass * Firer_Of(SuperClass const * super, CellStruct const & cell)
{
	HouseClass const * const house = super->Owner;
	if (house == nullptr || super->Type == nullptr) {
		return nullptr;
	}
	int const index = super->Type->ArrayIndex;
	BuildingClass * best = nullptr;
	long long bestDistance = 0;
	for (int i = 0; i < house->Buildings.Count; ++i) {
		BuildingClass * const building = house->Buildings.Items[i];
		if (building == nullptr || !building->IsAlive || building->InLimbo || !Grants(building, index)) {
			continue;
		}
		CoordStruct at;
		building->GetCoords(&at);
		long long const dx = at.X / 256 - cell.X;
		long long const dy = at.Y / 256 - cell.Y;
		long long const distance = dx * dx + dy * dy;
		if (best == nullptr || distance < bestDistance) {
			best = building;
			bestDistance = distance;
		}
	}
	return best;
}

void Detonate(SuperClass * super, Super_Keys const & keys, CellStruct const & cell)
{
	if (keys.Weapon == nullptr && keys.Warhead == nullptr) {
		return;
	}
	HouseClass * const house = super->Owner;
	BuildingClass * const firer = Firer_Of(super, cell);
	CoordStruct where;
	AbstractClass * aim = nullptr;
	if (keys.AtFirer) {
		if (firer == nullptr) {
			return;
		}
		firer->GetCoords(&where);
		aim = firer;
	} else {
		where = CoordStruct{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
		where.Z = MapClass::Instance.GetZPos(where);
	}
	if (keys.Weapon != nullptr) {
		WeaponTypeClass * const weapon = keys.Weapon;
		if (weapon->Projectile == nullptr) {
			return;
		}
		int const damage = keys.DamageGiven ? keys.Damage : weapon->Damage;
		if (aim == nullptr) {
			aim = MapClass::Instance.GetCellAt(cell);
		}
		BulletClass * const bullet = weapon->Projectile->CreateBullet(aim, firer, damage, weapon->Warhead, 0,
			weapon->Bright);
		if (bullet == nullptr) {
			return;
		}
		if (firer == nullptr && house != nullptr) {
			Delta3::Note_Bullet_House(bullet, house);
		}
		bullet->SetWeaponType(weapon);
		bullet->Limbo();
		bullet->Detonate(where);
		bullet->Release();
		return;
	}
	int const damage = keys.DamageGiven ? keys.Damage : 0;
	if (keys.WarheadFull) {
		Detonate_Full(keys.Warhead, damage, aim, where, firer, house);
	} else {
		Delta3::Detonate_At(keys.Warhead, damage, where, firer, house, aim);
	}
}

void Launch_Next(SuperClass * super, Super_Keys const & keys, CellStruct const & cell)
{
	HouseClass * const house = super->Owner;
	if (keys.Next.empty() || house == nullptr) {
		return;
	}
	std::vector<std::size_t> const picks = Delta3::Roll_Picks(keys.NextRolls, keys.Next.size());
	chain.push_back(super->Type);
	for (std::size_t const pick : picks) {
		SuperClass * const next = Delta3::Super_Named(house, keys.Next[pick].c_str());
		if (next == nullptr || next->Type == nullptr
			|| std::find(chain.begin(), chain.end(), next->Type) != chain.end()) {
			continue;
		}
		Delta3::Launch_Listed(next, house, cell, keys.RealLaunch, keys.IgnoreInhibitors, keys.IgnoreDesignators);
	}
	chain.pop_back();
}

SuperClass * Last_Of_Kind(HouseClass * house, int kind)
{
	SuperClass * found = nullptr;
	for (int i = 0; i < house->Supers.Count; ++i) {
		SuperClass * const super = house->Supers.Items[i];
		if (super != nullptr && super->Type != nullptr && super->Type->Type == kind) {
			found = super;
		}
	}
	return found;
}

} // namespace

SuperClass * AI_Chrono_Super(HouseClass * house, int kind)
{
	if (house == nullptr) {
		return nullptr;
	}
	if (In_Series()) {
		if (kind == 3 && !chronoSphere.empty()) {
			return Delta3::Super_Named(house, chronoSphere.c_str());
		}
		if (kind == 4 && !chronoWarp.empty()) {
			return Delta3::Super_Named(house, chronoWarp.c_str());
		}
		if (kind == 4 && !chronoSphere.empty()) {
			SuperClass const * const sphere = Delta3::Super_Named(house, chronoSphere.c_str());
			if (sphere != nullptr) {
				auto const found = postDependents.find(sphere->Type);
				if (found != postDependents.end() && !found->second.empty()) {
					return Delta3::Super_Named(house, found->second.c_str());
				}
			}
		}
	}
	return Last_Of_Kind(house, kind);
}

int const & AI_Fire_Index(SuperClass const * super)
{
	return In_Series() ? super->Type->ArrayIndex : super->Type->Type;
}

void Read_AI_Chrono_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	char value[0x80];
	if (ini->ReadString("General", "AIChronoSphereSW", "", value, sizeof(value)) > 0) {
		chronoSphere = value;
	}
	if (ini->ReadString("General", "AIChronoWarpSW", "", value, sizeof(value)) > 0) {
		chronoWarp = value;
	}
	sphereDelay = ini->ReadInteger("General", "ChronoSphereDelay", sphereDelay);
	spherePreDelay = ini->ReadInteger("General", "ChronoSpherePreDelay", spherePreDelay);
}

void Read_Chrono_Sphere_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini->Exists(type->ID, "ChronoSphereDelay")) {
		typeDelays[type] = ini->ReadInteger(type->ID, "ChronoSphereDelay", sphereDelay);
	}
	if (ini->Exists(type->ID, "ChronoSpherePreDelay")) {
		typePreDelays[type] = ini->ReadInteger(type->ID, "ChronoSpherePreDelay", spherePreDelay);
	}
}

int Chrono_Sphere_Delay(FootClass * foot, int stock)
{
	if (!In_Series() || foot == nullptr) {
		return stock;
	}
	auto const found = typeDelays.find(foot->GetTechnoType());
	return found != typeDelays.end() ? found->second : sphereDelay;
}

bool Chrono_Pre_Wait(FootClass * foot)
{
	if (!In_Series() || foot == nullptr) {
		return false;
	}
	auto const own = typePreDelays.find(foot->GetTechnoType());
	int const delay = own != typePreDelays.end() ? own->second : spherePreDelay;
	auto const found = preWaits.find(foot->UniqueID);
	if (delay <= 0) {
		if (found != preWaits.end()) {
			preWaits.erase(found);
		}
		return false;
	}
	int const now = Unsorted::CurrentFrame;
	if (found == preWaits.end()) {
		preWaits[foot->UniqueID] = now + delay;
		return true;
	}
	// Still ahead (not one left from an earlier game's later frames).
	if (found->second > now && found->second - now <= delay) {
		return true;
	}
	preWaits.erase(found);
	return false;
}

void Super_Launched(SuperClass * super, CellStruct const & cell)
{
	if (!In_Series() || super == nullptr) {
		return;
	}
	// ConvertN.*= (delta4convert.cpp).
	Super_Convert(super);
	Super_Keys const * const keys = Keys_Of(super->Type);
	if (keys == nullptr) {
		return;
	}
	Detonate(super, *keys, cell);
	Launch_Next(super, *keys, cell);
}

void Read_Super_Launch_Keys(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	char post[0x80];
	if (ini->ReadString(section, "SW.PostDependent", "", post, sizeof(post)) > 0) {
		postDependents[type] = post;
	}
	static char const * const names[] = {"SW.Next", "SW.Next.RealLaunch", "SW.Next.IgnoreInhibitors",
		"SW.Next.IgnoreDesignators", "SW.Next.RollChances", "SW.Next.RandomWeights", "SW.Next.RandomWeights0",
		"Detonate.Warhead", "Detonate.Warhead.Full", "Detonate.Weapon", "Detonate.Damage", "Detonate.AtFirer"};
	bool any = superKeys.count(type) != 0;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	Super_Keys & keys = superKeys[type];
	Words(ini, section, "SW.Next", &keys.Next);
	Delta3::Read_Rolls(ini, section, "SW.Next", &keys.NextRolls);
	keys.RealLaunch = ini->ReadBool(section, "SW.Next.RealLaunch", keys.RealLaunch);
	keys.IgnoreInhibitors = ini->ReadBool(section, "SW.Next.IgnoreInhibitors", keys.IgnoreInhibitors);
	keys.IgnoreDesignators = ini->ReadBool(section, "SW.Next.IgnoreDesignators", keys.IgnoreDesignators);
	char value[0x80];
	if (ini->ReadString(section, "Detonate.Warhead", "", value, sizeof(value)) > 0) {
		keys.Warhead = Platform_Stricmp(value, "none") == 0 ? nullptr : WarheadTypeClass::FindOrAllocate(value);
	}
	keys.WarheadFull = ini->ReadBool(section, "Detonate.Warhead.Full", keys.WarheadFull);
	if (ini->ReadString(section, "Detonate.Weapon", "", value, sizeof(value)) > 0) {
		keys.Weapon = Platform_Stricmp(value, "none") == 0 ? nullptr : WeaponTypeClass::FindOrAllocate(value);
	}
	if (ini->Exists(section, "Detonate.Damage")) {
		keys.Damage = ini->ReadInteger(section, "Detonate.Damage", keys.Damage);
		keys.DamageGiven = true;
	}
	keys.AtFirer = ini->ReadBool(section, "Detonate.AtFirer", keys.AtFirer);
}

// TabIndex= (0 buildings, 1 the arsenal, 2 infantry, 3 vehicles; another
// value keeps the arsenal, modelled).
void Read_Super_Tab(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "TabIndex")) {
		return;
	}
	int const tab = ini->ReadInteger(type->ID, "TabIndex", 1);
	if (tab >= 0 && tab <= 3) {
		superTabs[type] = tab;
	} else {
		superTabs.erase(type);
	}
}

int Super_Tab(int index)
{
	if (!In_Series() || superTabs.empty() || index < 0 || index >= SuperWeaponTypeClass::Array.Count) {
		return 1;
	}
	auto const found = superTabs.find(SuperWeaponTypeClass::Array.Items[index]);
	return found != superTabs.end() ? found->second : 1;
}

void Reset_Super_Launch()
{
	superKeys.clear();
	superTabs.clear();
	chain.clear();
	chronoSphere.clear();
	chronoWarp.clear();
	postDependents.clear();
	sphereDelay = 60;
	spherePreDelay = 0;
	typeDelays.clear();
	typePreDelays.clear();
	preWaits.clear();
}

} // namespace Delta4
} // namespace Library
