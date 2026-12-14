#include "library/gamma1.h"

#include "aircraft/aircraftclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/alpha5.h"
#include "library/gamma2.h"
#include "library/gamma7.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"

#include <string>
#include <unordered_set>

// Not game functions: library Gamma 1's restored Tiberian Sun logic of
// part (f): laser fences, the firestorm wall and WaterVoxel= (gamma1.h).

namespace Library {
namespace Gamma1 {

namespace {

std::unordered_set<std::string> WaterTypes; // IDs with WaterVoxel=, upper case

std::string Upper(char const * text)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return out;
}

} // namespace

void Finish_Post(BuildingClass * post)
{
	if (!In_Series() || post == nullptr || post->Type == nullptr || !post->Type->LaserFencePost) {
		return;
	}
	if (post->QueuedMission == Mission::None) {
		return;
	}
	// The mission queued (Guard) stands for the current one while the
	// fences are lit: GetCurrentMission answers the queued one without a
	// current one.
	Mission const current = post->CurrentMission;
	post->CurrentMission = Mission::None;
	post->CreateEndPost(false);
	post->CurrentMission = current;
}

bool Water_Voxel(ObjectTypeClass const * type)
{
	// Gamma 2 (0.2) reads WaterImage= instead (Gamma2::Water_Image).
	if (!In_Series() || Gamma_Series() >= 2 || type == nullptr || type->WhatAmI() != AbstractType::UnitType
		|| CCINIClass::INI_Rules == nullptr) {
		return false;
	}
	char buffer[64];
	if (CCINIClass::INI_Rules->ReadString(type->ID, "WaterVoxel", "", buffer, sizeof buffer) <= 0) {
		WaterTypes.erase(Upper(type->ID));
		return false;
	}
	WaterTypes.insert(Upper(type->ID));
	return true;
}

bool Water_Body(UnitClass const * unit, TechnoTypeClass const * art)
{
	if (!In_Series() || unit == nullptr || art == nullptr || art->TurretVoxel.VXL == nullptr || art->Turret
		|| WaterTypes.find(Upper(art->ID)) == WaterTypes.end() || unit->OnBridge) {
		return false;
	}
	CellClass const * const cell = unit->GetCell();
	return cell != nullptr && cell->Land == LandType::Water;
}

// Part (f), "Firestorm Wall" and Type=Firestorm.

namespace {

std::unordered_set<std::string> FirestormSupers; // superweapon IDs, upper case
std::unordered_set<std::string> Unshielded;      // projectile IDs with SubjectToFirestorm=no

bool Is_Firestorm(SuperWeaponTypeClass const * type)
{
	return type != nullptr && FirestormSupers.find(Upper(type->ID)) != FirestormSupers.end();
}

AnimTypeClass * Anim_Named(char const * name)
{
	int const index = AnimTypeClass::FindIndex(name);
	return index >= 0 && index < AnimTypeClass::Array.Count ? AnimTypeClass::Array.Items[index] : nullptr;
}

void Play(char const * name, CoordStruct const & where)
{
	if (AnimTypeClass * const type = Anim_Named(Gamma7::Firestorm_Anim(name))) {
		GameNew<AnimClass>(type, where, 0, 1, 0x600u, 0, false);
	}
}

// A live firestorm wall section switched on, standing on `cell`.
BuildingClass * Active_Wall(CellClass * cell)
{
	if (cell == nullptr) {
		return nullptr;
	}
	ObjectClass * const object = cell->GetBuilding();
	if (object == nullptr) {
		return nullptr;
	}
	BuildingClass * const wall = static_cast<BuildingClass *>(object);
	if (!wall->Type->FirestormWall || !wall->IsAlive || wall->InLimbo || wall->Owner == nullptr
		|| !wall->Owner->FirestormActive) {
		return nullptr;
	}
	return wall;
}

CellClass * Cell_At(CoordStruct const & coords)
{
	CellStruct const cell{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	return MapClass::Instance.GetCellAt(cell);
}

// What touches a burning section dies: as a lit laser fence kills
// (the object's own health, [CombatDamage] C4Warhead, the section).
void Burn(ObjectClass * object, BuildingClass * wall, char const * anim)
{
	CoordStruct where;
	object->GetCoords(&where);
	object->ReceiveDamage(&object->Health, 0, Gamma7::Firestorm_Warhead(RulesClass::Instance->C4Warhead), wall, true,
		true, nullptr);
	Play(anim, where);
}

} // namespace

void Read_Super_Weapon_Type(SuperWeaponTypeClass * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr) {
		return;
	}
	Read_Sidebar_Palette(type, ini);
	Gamma2::Read_Sidebar_PCX(type, ini); // Gamma 2's SidebarPCX=
	char value[0x28];
	if (ini->ReadString(type->ID, "Type", "", value, sizeof value) > 0) {
		if (Platform_Stricmp(value, "Firestorm") == 0) {
			FirestormSupers.insert(Upper(type->ID));
		} else {
			FirestormSupers.erase(Upper(type->ID));
		}
	}
	if (Is_Firestorm(type)) {
		// gamemd's kinds have no firestorm: none (-1); the old charge
		// and drain always; one click, no targeting.
		type->Type = -1;
		type->UseChargeDrain = true;
		type->Action = 0;
	}
	Read_Super_Weapon_Keys(type, ini);
	Read_Super_Weapon_General(type, ini);
	Read_Super_Weapon_Kinds(type, ini);
	Gamma2::Read_Super_Keys(type, ini); // Gamma 2's general keys
	Gamma2::Read_Super_AI_Keys(type, ini);
	Gamma2::Read_Super_Cost_Keys(type, ini);
	Gamma2::Read_Super_Light_Keys(type, ini);
	Gamma2::Read_Super_Kind_Keys(type, ini);
	Alpha5::Read_Ares_Storm(type, ini);
	Alpha2::Read_Ares_Nuke(type, ini);
	Alpha2::Read_Ares_Dominator(type, ini);
	Read_Super_Drop_Keys(type, ini);
	Sonar_Action(type);
}

void Read_Bullet_Type(BulletTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr) {
		return;
	}
	char value[0x10];
	if (ini->ReadString(type->ID, "SubjectToFirestorm", "", value, sizeof value) > 0) {
		if (ini->ReadBool(type->ID, "SubjectToFirestorm", true)) {
			Unshielded.erase(Upper(type->ID));
		} else {
			Unshielded.insert(Upper(type->ID));
		}
	}
	Read_Solid_Bullet(type, ini);
	Read_Trench_Bullet(type, ini);
}

void Read_Firestorm_Wall(TechnoTypeClass * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	BuildingTypeClass * const building = static_cast<BuildingTypeClass *>(type);
	building->FirestormWall = ini->ReadBool(type->ID, "Firestorm.Wall", building->FirestormWall);
}

bool Launch_Firestorm(SuperClass * super)
{
	if (!In_Series() || super == nullptr || !Is_Firestorm(super->Type)) {
		return false;
	}
	if (super->ChargeDrainState != 2) {
		// The computer's launch: switched on as ClickFire switches the
		// player's (the drain from the charge, ChargeToDrainRatio).
		super->ChargeDrainState = 2;
		int const time = super->CustomChargeTime != -1 ? super->CustomChargeTime : super->Type->RechargeTime;
		int const left = super->RechargeTimer.GetTimeLeft();
		super->RechargeTimer.StartTime = Unsorted::CurrentFrame;
		super->RechargeTimer.TimeLeft = FPU::Ftol(
			FPU::Chop_Multiply(static_cast<double>(time - left), RulesClass::Instance->ChargeToDrainRatio));
	}
	Firestorm_Update(super->Owner);
	return true;
}

void Firestorm_Update(HouseClass * house)
{
	if (!In_Series() || house == nullptr) {
		return;
	}
	bool active = false;
	for (int i = 0; i < house->Supers.Count; ++i) {
		SuperClass const * const super = house->Supers.Items[i];
		if (super != nullptr && super->IsPresent && super->ChargeDrainState == 2 && Is_Firestorm(super->Type)) {
			active = true;
		}
	}
	// Gamma 7 (Ares 0.A): on by map action 92.
	if (Gamma7::Firestorm_Forced(house)) {
		active = true;
	}
	bool const changed = house->FirestormActive != active;
	house->FirestormActive = active;
	if (!changed && !active) {
		return;
	}
	AnimTypeClass * const idle = active ? Anim_Named(Gamma7::Firestorm_Anim("FSIDLE")) : nullptr;
	for (int i = 0; i < BuildingClass::Array.Count; ++i) {
		BuildingClass * const wall = BuildingClass::Array.Items[i];
		if (wall == nullptr || wall->Owner != house || !wall->Type->FirestormWall || !wall->IsAlive || wall->InLimbo) {
			continue;
		}
		if (changed) {
			wall->NeedsRedraw = true;
		}
		if (!active) {
			if (wall->FirestormAnim != nullptr) {
				wall->FirestormAnim->UnInit(); // its PointerExpired forgets it
				wall->FirestormAnim = nullptr;
			}
			continue;
		}
		CoordStruct centre;
		wall->GetCoords(&centre);
		if (wall->FirestormAnim == nullptr) {
			// Gamma 7 (Ares 0.A): the active or the idle animation, in the
			// building's palette.
			if (AnimTypeClass * const type = Gamma7::Firestorm_Section_Anim(idle)) {
				wall->FirestormAnim = GameNew<AnimClass>(type, centre, 0, 1, 0x600u, 0, false);
				Gamma7::Firestorm_Palette(wall, wall->FirestormAnim);
			}
		}
		// What stands on the section burns (the next object read first).
		CellClass * const cell = Cell_At(centre);
		ObjectClass * object = cell != nullptr ? cell->FirstObject : nullptr;
		while (object != nullptr) {
			ObjectClass * const next = object->NextObject;
			AbstractType const kind = object->WhatAmI();
			if ((kind == AbstractType::Unit || kind == AbstractType::Infantry || kind == AbstractType::Aircraft)
				&& object->IsAlive && object->Health > 0 && !Gamma7::Firestorm_Ignores(object)) {
				Burn(object, wall, "FSGRND");
			}
			object = next;
		}
	}
	if (!active) {
		return;
	}
	// Aircraft over a burning section.
	for (int i = AircraftClass::Array.Count - 1; i >= 0; --i) {
		AircraftClass * const plane = AircraftClass::Array.Items[i];
		if (plane == nullptr || !plane->IsAlive || plane->InLimbo || plane->Health <= 0 || !plane->IsInAir()) {
			continue;
		}
		BuildingClass * const wall = Active_Wall(Cell_At(plane->Location));
		if (wall != nullptr && wall->Owner == house && !Gamma7::Firestorm_Ignores(plane)) {
			Burn(plane, wall, "FSAIR");
		}
	}
}

int Firestorm_Frame(BuildingClass const * wall, int frame)
{
	if (!In_Series() || wall == nullptr || !wall->Type->FirestormWall) {
		return frame;
	}
	int lit = 0;
	if (wall->Owner != nullptr && wall->Owner->FirestormActive) {
		SHPStruct const * const image = wall->Type->GetImage();
		lit = image != nullptr ? image->Frames / 2 : 0;
	}
	return static_cast<int>(wall->GetFWFlags()) + lit;
}

bool Firestorm_Stops(BulletClass * bullet)
{
	if (!In_Series() || bullet == nullptr || bullet->Type == nullptr || bullet->Type->IgnoresFirestorm
		|| Gamma8::Projectile_Unshielded(Unshielded.find(Upper(bullet->Type->ID)) != Unshielded.end())) {
		return false;
	}
	BuildingClass * const wall = Active_Wall(Cell_At(bullet->Location));
	if (wall == nullptr) {
		return false;
	}
	HouseClass * const house = bullet->Owner != nullptr ? bullet->Owner->Owner : nullptr;
	if (house == wall->Owner || (house != nullptr && house->IsAlliedWith(wall->Owner))) {
		return false;
	}
	int const ground = MapClass::Instance.GetZPos(bullet->Location);
	Play(bullet->Location.Z - ground > 104 ? "FSAIR" : "FSGRND", bullet->Location);
	bullet->UnInit();
	return true;
}

bool Firestorm_Super(SuperWeaponTypeClass const * type)
{
	return Is_Firestorm(type);
}

void Reset_Type3f()
{
	WaterTypes.clear();
	FirestormSupers.clear();
	Unshielded.clear();
}

} // namespace Gamma1
} // namespace Library
