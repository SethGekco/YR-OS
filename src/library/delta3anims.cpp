// Library Delta 3 (Phobos 0.3), batch d-6a: the animations' own keys.
// [Animation] (art) Weapon=, Damage.Delay=, Damage.DealtByInvoker=,
// Damage.ApplyOncePerLoop=, UseCenterCoordsIfAttached=,
// Layer.UseObjectLayer=, HideIfNoOre.Threshold=, and Anim-to-Unit:
// CreateUnit=, CreateUnit.Owner=, .RemapAnim=, .Mission=, .Facing=,
// .RandomFacing=, .InheritFacings=, .InheritTurretFacings=,
// .ConsiderPathfinding=; [VehicleType] DestroyAnim.Random= (rules). A
// vehicle's DestroyAnim is owned by the vehicle's house and remembers its
// killer's house and its facings; delta3.h.
//
// Delta 4 (Phobos 0.4), by Delta_Series(): CreateUnit= names any vehicle,
// infantry or aircraft type (looked for in that order); the unit is made at
// the animation's height (CreateUnit.SpawnHeight= above the floor when
// positive) unless CreateUnit.AlwaysSpawnOnGround=yes; one made in the air
// comes down under a parachute with CreateUnit.SpawnParachutedInAir=yes,
// else falls (an aircraft or a jumpjet flies); a jumpjet made without
// AlwaysSpawnOnGround takes off; CreateUnit.AIMission= is the mission for
// a house no human controls; CreateUnit.SpawnAnim= plays where the unit
// appeared, with the animation's house and invoker. Modelled: "in the
// air" is gamemd's IsInAir height, two levels above the floor (lower is
// put on the floor).

#include "library/delta3.h"
#include "library/delta5.h"
#include "library/delta6.h"

#include "abstract/abstractclass.h"
#include "anim/animclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "convert/colorscheme.h"
#include "display/displayclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/gamma4.h"
#include "library/library.h"
#include "locomotion/jumpjetlocomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "object/objectclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "side/sideclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <string>
#include <unordered_map>

namespace Library {
namespace Delta3 {

namespace {

// CreateUnit.Owner=: whose the made vehicle is.
enum { Owner_Invoker = 0, Owner_Killer = 1, Owner_Victim = 2, Owner_Civilian = 3, Owner_Special = 4,
	Owner_Neutral = 5, Owner_Random = 6 };

struct AnimKeys
{
	std::string Weapon;                 // Weapon= (as Ares 2.0's; this one first)
	WeaponTypeClass * Resolved = nullptr;
	bool Looked = false;
	int DamageDelay = 0;                // Damage.Delay= (animation frames; 0 none)
	bool DealtByInvoker = false;        // Damage.DealtByInvoker=
	bool OncePerLoop = false;           // Damage.ApplyOncePerLoop=
	int AttachedAt = 0;                 // UseCenterCoordsIfAttached= (1); Delta 6 AttachedAnimPosition=: 0 default, 1 center, 2 ground
	int ObjectLayer = -1;               // Layer.UseObjectLayer=: -1 not given, 0 no, 1 yes
	int OreThreshold = 0;               // HideIfNoOre.Threshold=
	std::string Unit;                   // CreateUnit=
	TechnoTypeClass * UnitType = nullptr;
	bool UnitLooked = false;
	int Owner = Owner_Victim;           // CreateUnit.Owner=
	bool RemapAnim = false;             // CreateUnit.RemapAnim=
	Mission Order = Mission::Guard;     // CreateUnit.Mission=
	int Facing = 0;                     // CreateUnit.Facing= (0-255)
	bool RandomFacing = true;           // CreateUnit.RandomFacing=
	bool InheritFacings = false;        // CreateUnit.InheritFacings=
	bool InheritTurret = false;         // CreateUnit.InheritTurretFacings=
	bool Pathfinding = false;           // CreateUnit.ConsiderPathfinding=
	// Delta 4's.
	bool HasAIOrder = false;            // CreateUnit.AIMission=
	Mission AIOrder = Mission::Guard;
	bool OnGround = false;              // CreateUnit.AlwaysSpawnOnGround=
	bool Parachuted = false;            // CreateUnit.SpawnParachutedInAir=
	std::string SpawnAnim;              // CreateUnit.SpawnAnim=
	int SpawnHeight = -1;               // CreateUnit.SpawnHeight= (leptons)
};

// What an animation keeps: who invoked it (a projectile's firer, a dead
// vehicle) and that one's house (kept when the invoker dies), the killer's
// house and the facings of a vehicle's DestroyAnim, and the damage clock.
struct AnimState
{
	TechnoClass * Invoker = nullptr;
	HouseClass * InvokerHouse = nullptr;
	bool Invoked = false;
	HouseClass * Killer = nullptr;
	bool HasFacing = false;
	unsigned short Body = 0;
	bool HasTurret = false;
	unsigned short Turret = 0;
	int Wait = 0;       // frames left before the next delayed damage
	int LoopFrames = 0; // frames into this loop (Damage.ApplyOncePerLoop)
};

std::unordered_map<AnimTypeClass const *, AnimKeys> anims;
std::unordered_map<TechnoTypeClass const *, bool> destroyRandom; // DestroyAnim.Random= when given
std::unordered_map<AnimClass const *, AnimState> states;

// The vehicle that is exploding and its killer's house, noted by
// UnitClass::ReceiveDamage just before Explode.
UnitClass const * dying = nullptr;
HouseClass * dyingKiller = nullptr;

AnimKeys * Keys_Of(AnimTypeClass const * type)
{
	if (anims.empty() || type == nullptr || !In_Series()) {
		return nullptr;
	}
	auto const found = anims.find(type);
	return found != anims.end() ? &found->second : nullptr;
}

TechnoClass * Techno_Of(ObjectClass * object)
{
	if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return nullptr;
	}
	return static_cast<TechnoClass *>(object);
}

bool Is_None(std::string const & value)
{
	return value.empty() || Platform_Stricmp(value.c_str(), "none") == 0 || Platform_Stricmp(value.c_str(), "<none>") == 0;
}

std::string Read_Name(INIClass * ini, char const * section, char const * key)
{
	char value[0x40];
	ini->ReadString(section, key, "", value, sizeof(value));
	std::string const name(value);
	return Is_None(name) ? std::string() : name;
}

WeaponTypeClass * Weapon_Of(AnimKeys * keys)
{
	if (keys->Weapon.empty()) {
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

// CreateUnit='s type: a vehicle; from Delta 4 also infantry or an
// aircraft (in that order).
TechnoTypeClass * Unit_Of(AnimKeys * keys)
{
	if (keys->Unit.empty()) {
		return nullptr;
	}
	if (!keys->UnitLooked) {
		char const * const name = keys->Unit.c_str();
		int index = UnitTypeClass::FindIndex(name);
		keys->UnitType = index >= 0 ? UnitTypeClass::Array.Items[index] : nullptr;
		if (keys->UnitType == nullptr && Delta_Series() >= 4) {
			index = InfantryTypeClass::FindIndex(name);
			keys->UnitType = index >= 0 ? InfantryTypeClass::Array.Items[index] : nullptr;
			if (keys->UnitType == nullptr) {
				index = AircraftTypeClass::FindIndex(name);
				keys->UnitType = index >= 0 ? AircraftTypeClass::Array.Items[index] : nullptr;
			}
		}
		keys->UnitLooked = true;
	}
	return keys->UnitType;
}

// A mission by the executable's name ("Area Guard"; an underscore for the
// space is taken too); -1 when none.
int Mission_Named(std::string value)
{
	int index = MissionControlClass::FindIndex(value.c_str());
	if (index < 0) {
		for (char & c : value) {
			c = c == '_' ? ' ' : c;
		}
		index = MissionControlClass::FindIndex(value.c_str());
	}
	return index;
}

// The invoker and its house: the one noted when the animation was made
// (its house kept if it has died since), else the techno it is attached
// to, else none and the animation's own house.
void Invoker(AnimClass const * anim, TechnoClass ** source, HouseClass ** house)
{
	*source = nullptr;
	*house = nullptr;
	auto const found = states.find(anim);
	if (found != states.end() && found->second.Invoked) {
		*source = found->second.Invoker;
		*house = found->second.InvokerHouse;
	} else if (TechnoClass * const attached = Techno_Of(anim->OwnerObject)) {
		*source = attached;
		*house = attached->Owner;
	}
	if (*house == nullptr) {
		*house = anim->Owner;
	}
}

HouseClass * Civilian_House()
{
	int const civilian = SideClass::FindIndex("Civilian");
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		if (HouseClass::ArrayItems[i]->Type->SideIndex == civilian) {
			return HouseClass::ArrayItems[i];
		}
	}
	return nullptr;
}

HouseClass * Country_House(char const * name)
{
	int const index = HouseTypeClass::FindIndexOfName(name);
	return index >= 0 ? HouseClass::FindByCountryIndex(index) : nullptr;
}

// CreateUnit.Owner='s house. Modelled: a kind with no house (an animation
// with no owner, no killer noted) gives the first Civilian house, as an
// animation's MakeInfantry does when it has no owner; from Delta 4 so
// does a defeated house.
HouseClass * Unit_House(AnimClass const * anim, AnimKeys const & keys)
{
	TechnoClass * source = nullptr;
	HouseClass * invoker = nullptr;
	Invoker(anim, &source, &invoker);
	auto const found = states.find(anim);
	HouseClass * house = nullptr;
	switch (keys.Owner) {
	case Owner_Invoker:
		house = invoker;
		break;
	case Owner_Killer:
		house = found != states.end() && found->second.Killer != nullptr ? found->second.Killer : invoker;
		break;
	case Owner_Victim:
		house = anim->Owner;
		break;
	case Owner_Civilian:
		break;
	case Owner_Special:
		house = Country_House("Special");
		break;
	case Owner_Neutral:
		house = Country_House("Neutral");
		break;
	case Owner_Random:
		if (HouseClass::ArrayCount > 0) {
			house = HouseClass::ArrayItems[ScenarioClass::Instance->Random.RandomRanged(0, HouseClass::ArrayCount - 1)];
		}
		break;
	default:
		break;
	}
	// From Delta 4 (Phobos 0.4's fix) a defeated house's goes to the
	// civilians, as MakeInfantry's does.
	if (house != nullptr && house->Defeated && Delta_Series() >= 4) {
		house = nullptr;
	}
	return house != nullptr ? house : Civilian_House();
}

} // namespace

bool Makes_Unit(AnimTypeClass const * type)
{
	AnimKeys const * const keys = Keys_Of(type);
	return keys != nullptr && !keys->Unit.empty();
}

void Read_Anim_Keys(AnimTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"Weapon", "Damage.Delay", "Damage.DealtByInvoker", "Damage.ApplyOncePerLoop",
		"UseCenterCoordsIfAttached", "Layer.UseObjectLayer", "HideIfNoOre.Threshold", "CreateUnit", "CreateUnit.Owner",
		"CreateUnit.RemapAnim", "CreateUnit.Mission", "CreateUnit.Facing", "CreateUnit.RandomFacing",
		"CreateUnit.InheritFacings", "CreateUnit.InheritTurretFacings", "CreateUnit.ConsiderPathfinding",
		"CreateUnit.AIMission", "CreateUnit.AlwaysSpawnOnGround", "CreateUnit.SpawnParachutedInAir",
		"CreateUnit.SpawnAnim", "CreateUnit.SpawnHeight"};
	// LIBRARY Delta6 (Phobos 0.5): AttachedAnimPosition= in place of
	// UseCenterCoordsIfAttached=.
	bool any = Delta6::Given(ini, section, "AttachedAnimPosition");
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	AnimKeys & keys = anims[type];
	if (ini->Exists(section, "Weapon")) {
		keys.Weapon = Read_Name(ini, section, "Weapon");
		keys.Resolved = nullptr;
		keys.Looked = false;
	}
	keys.DamageDelay = ini->ReadInteger(section, "Damage.Delay", keys.DamageDelay);
	keys.DealtByInvoker = ini->ReadBool(section, "Damage.DealtByInvoker", keys.DealtByInvoker);
	keys.OncePerLoop = ini->ReadBool(section, "Damage.ApplyOncePerLoop", keys.OncePerLoop);
	if (!Delta6::In_Series()) {
		keys.AttachedAt = ini->ReadBool(section, "UseCenterCoordsIfAttached", keys.AttachedAt == 1) ? 1 : 0;
	} else {
		if (ini->Exists(section, "AttachedAnimPosition")) {
			std::string const word = Read_Name(ini, section, "AttachedAnimPosition");
			keys.AttachedAt = Platform_Stricmp(word.c_str(), "center") == 0 ? 1
				: Platform_Stricmp(word.c_str(), "ground") == 0 ? 2
				: Platform_Stricmp(word.c_str(), "default") == 0 ? 0 : keys.AttachedAt;
		}
	}
	if (ini->Exists(section, "Layer.UseObjectLayer")) {
		keys.ObjectLayer = ini->ReadBool(section, "Layer.UseObjectLayer", keys.ObjectLayer == 1) ? 1 : 0;
	}
	keys.OreThreshold = ini->ReadInteger(section, "HideIfNoOre.Threshold", keys.OreThreshold);
	if (ini->Exists(section, "CreateUnit")) {
		keys.Unit = Read_Name(ini, section, "CreateUnit");
		keys.UnitType = nullptr;
		keys.UnitLooked = false;
	}
	if (ini->Exists(section, "CreateUnit.Owner")) {
		static char const * const owners[] = {"Invoker", "Killer", "Victim", "Civilian", "Special", "Neutral", "Random"};
		std::string const value = Read_Name(ini, section, "CreateUnit.Owner");
		for (int i = 0; i < 7; ++i) {
			if (Platform_Stricmp(value.c_str(), owners[i]) == 0) {
				keys.Owner = i;
			}
		}
	}
	keys.RemapAnim = ini->ReadBool(section, "CreateUnit.RemapAnim", keys.RemapAnim);
	if (ini->Exists(section, "CreateUnit.Mission")) {
		int const index = Mission_Named(Read_Name(ini, section, "CreateUnit.Mission"));
		if (index >= 0) {
			keys.Order = static_cast<Mission>(index);
		}
	}
	keys.Facing = ini->ReadInteger(section, "CreateUnit.Facing", keys.Facing) & 0xFF;
	keys.RandomFacing = ini->ReadBool(section, "CreateUnit.RandomFacing", keys.RandomFacing);
	keys.InheritFacings = ini->ReadBool(section, "CreateUnit.InheritFacings", keys.InheritFacings);
	keys.InheritTurret = ini->ReadBool(section, "CreateUnit.InheritTurretFacings", keys.InheritTurret);
	keys.Pathfinding = ini->ReadBool(section, "CreateUnit.ConsiderPathfinding", keys.Pathfinding);
	if (Delta_Series() >= 4) {
		if (ini->Exists(section, "CreateUnit.AIMission")) {
			int const index = Mission_Named(Read_Name(ini, section, "CreateUnit.AIMission"));
			keys.HasAIOrder = index >= 0;
			keys.AIOrder = index >= 0 ? static_cast<Mission>(index) : Mission::Guard;
		}
		keys.OnGround = ini->ReadBool(section, "CreateUnit.AlwaysSpawnOnGround", keys.OnGround);
		keys.Parachuted = ini->ReadBool(section, "CreateUnit.SpawnParachutedInAir", keys.Parachuted);
		if (ini->Exists(section, "CreateUnit.SpawnAnim")) {
			keys.SpawnAnim = Read_Name(ini, section, "CreateUnit.SpawnAnim");
		}
		keys.SpawnHeight = ini->ReadInteger(section, "CreateUnit.SpawnHeight", keys.SpawnHeight);
	}
}

void Read_Destroy_Anim(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		destroyRandom.erase(type);
	}
	if (ini->Exists(type->ID, "DestroyAnim.Random")) {
		auto const found = destroyRandom.find(type);
		destroyRandom[type] = ini->ReadBool(type->ID, "DestroyAnim.Random", found != destroyRandom.end() ? found->second : true);
	}
}

void Anim_Invoker(AnimClass * anim, TechnoClass * invoker, HouseClass * house)
{
	if (!In_Series() || anim == nullptr || (invoker == nullptr && house == nullptr)) {
		return;
	}
	AnimState & state = states[anim];
	state.Invoked = true;
	state.Invoker = invoker;
	state.InvokerHouse = house != nullptr ? house : invoker != nullptr ? invoker->Owner : nullptr;
}

void Note_Killer(UnitClass const * unit, ObjectClass * attacker, HouseClass * house)
{
	if (!In_Series()) {
		return;
	}
	dying = unit;
	TechnoClass * const killer = Techno_Of(attacker);
	dyingKiller = house != nullptr ? house : killer != nullptr ? killer->Owner : nullptr;
}

// DestroyAnim.Random=no: the one for the vehicle's facing, the list going
// round from north (modelled: the nearest of Count even steps).
int Destroy_Anim_Pick(UnitClass const * unit, int pick)
{
	if (!In_Series() || unit == nullptr || destroyRandom.empty()) {
		return pick;
	}
	auto const found = destroyRandom.find(unit->GetTechnoType());
	if (found == destroyRandom.end() || found->second) {
		return pick;
	}
	unsigned const count = static_cast<unsigned>(unit->GetTechnoType()->DestroyAnim.Count);
	unsigned const raw = unit->PrimaryFacing.Current().Raw;
	return static_cast<int>(((raw * count + 0x8000u) >> 16) % count);
}

void Destroy_Anim_Made(UnitClass * unit, AnimClass * anim)
{
	if (!In_Series() || unit == nullptr || anim == nullptr) {
		return;
	}
	Own_Anim(anim, unit->Owner);
	AnimState & state = states[anim];
	state.Invoked = true;
	state.Invoker = unit;
	state.InvokerHouse = unit->Owner;
	if (dying == unit) {
		state.Killer = dyingKiller;
	}
	dying = nullptr;
	dyingKiller = nullptr;
	state.HasFacing = true;
	state.Body = unit->PrimaryFacing.Current().Raw;
	// Not a jumpjet's turret (as the 0.3 page has it).
	if (unit->GetTechnoType()->Turret && !unit->GetTechnoType()->JumpJet) {
		state.HasTurret = true;
		state.Turret = unit->SecondaryFacing.Current().Raw;
	}
}

AbstractClass * Weapon_Target(AnimClass const * anim, CoordStruct & at)
{
	// LIBRARY Delta5 (Phobos 0.4.0.2): on the object it is attached to.
	if (Delta5::In_Series() && anim != nullptr && anim->OwnerObject != nullptr && anim->OwnerObject->IsAlive) {
		CoordStruct buffer;
		at = *anim->OwnerObject->GetCoords(&buffer); // slot 18
		return anim->OwnerObject;
	}
	return MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)});
}

bool Anim_Hit(AnimClass * anim, int damage, CoordStruct const & where, WarheadTypeClass * warhead)
{
	if (!In_Series() || anim == nullptr) {
		return false;
	}
	AnimKeys * const keys = Keys_Of(anim->Type);
	if (keys == nullptr) {
		return false;
	}
	WeaponTypeClass * const weapon = Weapon_Of(keys);
	if (weapon == nullptr && !keys->DealtByInvoker) {
		return false;
	}
	TechnoClass * source = nullptr;
	HouseClass * house = nullptr;
	if (keys->DealtByInvoker) {
		Invoker(anim, &source, &house);
	}
	if (weapon == nullptr) {
		MapClass::DamageArea(where, damage, source, warhead, true, house);
		return true;
	}
	CoordStruct at = where;
	AbstractClass * const target = Weapon_Target(anim, at);
	BulletClass * const bullet = weapon->Projectile->CreateBullet(target, source, damage, weapon->Warhead, 0,
		weapon->Bright);
	if (bullet != nullptr) {
		// 0.3.0.1: a dead invoker's house still deals it.
		if (source == nullptr && house != nullptr) {
			Note_Bullet_House(bullet, house);
		}
		Gamma4::Anim_Damage(nullptr);
		bullet->SetWeaponType(weapon);
		bullet->Limbo();
		bullet->Detonate(at);
		bullet->Release();
		Gamma4::Anim_Damage(anim);
	}
	return true;
}

bool Delayed_Damage(AnimClass * anim)
{
	if (!In_Series() || anim == nullptr || anim->HasExtras) {
		return false;
	}
	AnimKeys * const keys = Keys_Of(anim->Type);
	if (keys == nullptr || (keys->DamageDelay <= 0 && !keys->OncePerLoop) || anim->Type->Damage < 1.0) {
		return false;
	}
	AnimState & state = states[anim];
	if (keys->OncePerLoop) {
		// Once a loop, after Damage.Delay frames of it (after the first
		// frame with none).
		++state.LoopFrames;
		if (state.LoopFrames != (keys->DamageDelay > 0 ? keys->DamageDelay : 1)) {
			return true;
		}
	} else {
		// The first frame deals at once, then one in every Damage.Delay
		// animation frames (as Ares 2.0's).
		if (state.Wait > 0) {
			--state.Wait;
			return true;
		}
		state.Wait = keys->DamageDelay - 1;
	}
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
	WarheadTypeClass * warhead = std::strcmp(anim->Type->ID, "INVISO") == 0 ? RulesClass::Instance->C4Warhead
		: RulesClass::Instance->FlameDamage2;
	warhead = Gamma1::Anim_Warhead(anim->Type, warhead);
	Gamma4::Anim_Damage(anim);
	if (!Anim_Hit(anim, damage, where, warhead)) {
		MapClass::DamageArea(where, damage, nullptr, warhead, true, nullptr);
	}
	Gamma4::Anim_Damage(nullptr);
	return true;
}

void Anim_Loop_Over(AnimClass const * anim)
{
	if (states.empty() || !In_Series()) {
		return;
	}
	auto const found = states.find(anim);
	if (found != states.end()) {
		found->second.LoopFrames = 0;
	}
}

void Anim_Ended(AnimClass * anim)
{
	if (!In_Series() || anim == nullptr) {
		return;
	}
	AnimKeys * const keys = Keys_Of(anim->Type);
	if (keys == nullptr) {
		return;
	}
	TechnoTypeClass * const type = Unit_Of(keys);
	if (type == nullptr) {
		return;
	}
	HouseClass * const house = Unit_House(anim, *keys);
	if (house == nullptr) {
		return;
	}
	bool const series4 = Delta_Series() >= 4;
	CoordStruct buffer;
	CoordStruct at = *anim->GetCoords(&buffer);
	CellStruct position{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)};
	if (keys->Pathfinding) {
		// A free cell the unit can stand in, nearest first.
		CellStruct const anywhere{0, 0};
		CellStruct spot{0, 0};
		MapClass::Instance.NearByLocation(spot, position, type->SpeedType, -1, static_cast<MovementZone>(type->MovementZone), false, 1, 1,
			false, false, false, true, anywhere, false, false);
		if (!(spot.X == 0 && spot.Y == 0) && !(spot == position)) {
			position = spot;
			at.X = spot.X * 256 + 128;
			at.Y = spot.Y * 256 + 128;
		}
	}
	// On the ground, or on a bridge's deck when the animation is above
	// the cell (0.3.0.1), as an animation's MakeInfantry is. From Delta 4
	// at the animation's height (or SpawnHeight= over the floor) unless
	// AlwaysSpawnOnGround=.
	bool bridge = false;
	int floor = at.Z;
	if (CellClass * const cell = MapClass::Instance.GetCellAt(position)) {
		CoordStruct ground;
		cell->GetCoords(&ground);
		bridge = (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0 && ground.Z < at.Z;
		floor = ground.Z + (bridge ? Unsorted::BridgeHeight : 0);
	}
	bool inAir = false;
	if (series4 && !keys->OnGround) {
		int const height = keys->SpawnHeight > 0 ? keys->SpawnHeight : at.Z - floor;
		inAir = height >= Unsorted::LevelHeight * 2;
		at.Z = inAir ? floor + height : floor;
	} else {
		at.Z = floor;
	}
	auto const found = states.find(anim);
	AnimState const * const state = found != states.end() ? &found->second : nullptr;
	int facing = keys->Facing;
	if (keys->InheritFacings && state != nullptr && state->HasFacing) {
		facing = state->Body >> 8;
	} else if (keys->RandomFacing) {
		facing = ScenarioClass::Instance->Random.RandomRanged(0, 255);
	}
	ObjectClass * const object = type->CreateObject(house);
	TechnoClass * const unit = Techno_Of(object);
	if (unit == nullptr) {
		delete object;
		return;
	}
	bool const parachuted = inAir && keys->Parachuted;
	if (!(parachuted ? unit->SpawnParachuted(at) : unit->Unlimbo(at, static_cast<DirType>(facing)))) {
		delete unit;
		return;
	}
	if (parachuted) {
		unit->PrimaryFacing.SetCurrent(DirStruct{static_cast<unsigned short>(facing << 8), 0});
	}
	if (bridge && !inAir) {
		unit->Mark(MarkType::Up);
		unit->OnBridge = true;
		unit->Mark(MarkType::Down);
	}
	bool const vehicle = unit->WhatAmI() == AbstractType::Unit;
	if (vehicle && keys->InheritFacings && state != nullptr && state->HasFacing) {
		unit->PrimaryFacing.SetCurrent(DirStruct{state->Body, 0});
	}
	if (vehicle && keys->InheritTurret && state != nullptr && state->HasTurret && type->Turret) {
		unit->SecondaryFacing.SetCurrent(DirStruct{state->Turret, 0});
	}
	if (series4) {
		// A jumpjet takes off; anything else made in the air without a
		// parachute falls, but an aircraft flies.
		FootClass * const foot = (unit->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
			? static_cast<FootClass *>(unit) : nullptr;
		bool const jumpjet = foot != nullptr && foot->Locomotor != nullptr
			&& dynamic_cast<JumpjetLocomotionClass *>(foot->Locomotor) != nullptr;
		if (jumpjet && !keys->OnGround) {
			foot->Locomotor->Move_To(at);
		} else if (inAir && !parachuted && !jumpjet && unit->WhatAmI() != AbstractType::Aircraft) {
			unit->IsFallingDown = true;
		}
	}
	unit->QueueMission(series4 && keys->HasAIOrder && !house->IsControlledByHuman() ? keys->AIOrder : keys->Order, false);
	if (series4 && !keys->SpawnAnim.empty()) {
		// Where the unit appeared, the animation's house and invoker.
		int const index = AnimTypeClass::FindIndex(keys->SpawnAnim.c_str());
		if (index >= 0) {
			CoordStruct where;
			unit->GetCoords(&where);
			AnimClass * const made = GameNew<AnimClass>(AnimTypeClass::Array.Items[index], where, 0, 1, 0x600u, 0, false);
			Own_Anim(made, anim->Owner);
			TechnoClass * source = nullptr;
			HouseClass * invoker = nullptr;
			Invoker(anim, &source, &invoker);
			Anim_Invoker(made, source, invoker);
		}
	}
}

// Layer.UseObjectLayer=: an attached animation in its object's layer
// (yes), its own Layer= (no), or the ground (not given; gamemd's).
int Attached_Layer(AnimClass const * anim)
{
	AnimKeys const * const keys = anim != nullptr ? Keys_Of(anim->Type) : nullptr;
	if (keys == nullptr || keys->ObjectLayer < 0 || anim->OwnerObject == nullptr) {
		return static_cast<int>(Layer::Ground);
	}
	return static_cast<int>(keys->ObjectLayer == 1 ? anim->OwnerObject->InWhichLayer() : anim->Type->Layer);
}

// An animation following its object's layer moves with it when the
// object changes layer (the display removes by the layer it was put in).
void Anim_Update(AnimClass * anim)
{
	if (anims.empty() || anim == nullptr || anim->OwnerObject == nullptr || anim->LastLayer == Layer::None) {
		return;
	}
	AnimKeys const * const keys = Keys_Of(anim->Type);
	if (keys == nullptr || keys->ObjectLayer != 1) {
		return;
	}
	if (anim->InWhichLayer() != anim->LastLayer) {
		DisplayClass::Instance.Submit(anim);
	}
}

bool Center_Attached(AnimTypeClass const * type)
{
	AnimKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->AttachedAt != 0;
}

bool Ground_Attached(AnimTypeClass const * type)
{
	if (!Delta6::In_Series()) {
		return false;
	}
	AnimKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->AttachedAt == 2;
}

// HideIfNoOre.Threshold=: hidden below that growth stage (the cell's
// OverlayData, the ore's frame; modelled).
bool Below_Ore_Threshold(AnimTypeClass const * type, CellClass const * cell)
{
	AnimKeys const * const keys = Keys_Of(type);
	return keys != nullptr && cell != nullptr && static_cast<int>(cell->OverlayData) < keys->OreThreshold;
}

LightConvertClass * Remap_Convert(AnimClass const * anim)
{
	AnimKeys const * const keys = anim != nullptr ? Keys_Of(anim->Type) : nullptr;
	if (keys == nullptr || !keys->RemapAnim || keys->Unit.empty() || anim->Owner == nullptr) {
		return nullptr;
	}
	int const index = anim->Owner->ColorSchemeIndex;
	if (index < 0 || index >= ColorScheme::Array.Count || ColorScheme::Array.Items[index] == nullptr) {
		return nullptr;
	}
	return ColorScheme::Array.Items[index]->LightConvert;
}

HouseClass * Invoker_House(AnimClass const * anim)
{
	if (anim == nullptr) {
		return nullptr;
	}
	TechnoClass * source = nullptr;
	HouseClass * house = nullptr;
	Invoker(anim, &source, &house);
	return house;
}

void Forget_Anim(AnimClass const * anim)
{
	if (!states.empty()) {
		states.erase(anim);
	}
}

void Forget_Invoker(TechnoClass const * techno)
{
	if (dying == techno) {
		dying = nullptr;
		dyingKiller = nullptr;
	}
	for (auto & entry : states) {
		if (entry.second.Invoker == techno) {
			entry.second.Invoker = nullptr;
		}
	}
}

void Reset_Anims()
{
	anims.clear();
	destroyRandom.clear();
	states.clear();
	dying = nullptr;
	dyingKiller = nullptr;
}

} // namespace Delta3
} // namespace Library
