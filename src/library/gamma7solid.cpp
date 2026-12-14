// Library Gamma 7 (Ares 0.A): the Solid Buildings rework
// (new/buildings/solidbuildings): [BuildingType] SolidHeight (the art's
// key before) and SolidLevel, [Projectile] SolidLevel, [CombatDamage]
// AlliedSolidTransparency; invisible projectiles stopped, open gates let
// through, firing positions clear of enemy solid buildings; gamma7.h.

#include "library/gamma7.h"

#include "library/gamma1.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "map/mapclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma7 {

namespace {

std::unordered_map<std::string, int> Rule_Heights;      // building type IDs, upper case: cells
std::unordered_map<std::string, int> Building_Levels;   // building type IDs: SolidLevel, 1 when not given
std::unordered_map<std::string, int> Projectile_Levels; // projectile IDs: SolidLevel, 0 when not given
bool Allied_Transparency = false;                       // [CombatDamage] AlliedSolidTransparency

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

bool Present(INIClass * ini, char const * section, char const * key)
{
	char value[0x10];
	return ini->ReadString(section, key, "", value, sizeof value) > 0;
}

int Building_Level(BuildingTypeClass const * type)
{
	auto const found = Building_Levels.find(Upper(type->ID));
	return found != Building_Levels.end() ? found->second : 1;
}

int Projectile_Level(BulletTypeClass const * type)
{
	auto const found = Projectile_Levels.find(Upper(type->ID));
	return found != Projectile_Levels.end() ? found->second : 0;
}

// The solid part's top above the ground, in leptons; 0 when not solid.
int Solid_Top(BuildingTypeClass const * type)
{
	int const height = Solid_Height(type, Gamma1::Art_Solid_Height(type));
	return (height < 0 ? type->Height : height) * 256;
}

bool Open_Gate(BuildingClass const * building)
{
	return building->Type->Gate && building->IsTraversable();
}

CellStruct Cell_Of(CoordStruct const & at)
{
	return CellStruct{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)};
}

// The cells the line from `from` to `to` crosses, in steps of 128 leptons,
// the two ends' own cells left out; the height above the ground runs
// straight from the one end's to the other's (none below the ground).
// `visit(cell, point, above)` answers true to stop there; the answer is
// whether it did.
template <class Visit>
bool Walk(CoordStruct const & from, CoordStruct const & to, Visit visit)
{
	CellStruct const start = Cell_Of(from);
	CellStruct const end = Cell_Of(to);
	long long const dx = to.X - from.X;
	long long const dy = to.Y - from.Y;
	int const steps = static_cast<int>(std::max(std::llabs(dx), std::llabs(dy)) / 128) + 1;
	int const rise = std::max(0, from.Z - MapClass::Instance.GetZPos(from));
	int const fall = std::max(0, to.Z - MapClass::Instance.GetZPos(to));
	CellStruct last = start;
	for (int i = 1; i < steps; ++i) {
		CoordStruct point{static_cast<int>(from.X + dx * i / steps), static_cast<int>(from.Y + dy * i / steps), 0};
		CellStruct const cell = Cell_Of(point);
		if (cell.X == last.X && cell.Y == last.Y) {
			continue;
		}
		last = cell;
		if (cell.X == end.X && cell.Y == end.Y) {
			break;
		}
		int const above = rise + static_cast<int>(static_cast<long long>(fall - rise) * i / steps);
		point.Z = MapClass::Instance.GetZPos(point) + above;
		if (visit(MapClass::Instance.GetCellAt(cell), point, above)) {
			return true;
		}
	}
	return false;
}

} // namespace

void Read_Solid_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	if (Present(ini, type->ID, "SolidHeight")) {
		Rule_Heights[Upper(type->ID)] = ini->ReadInteger(type->ID, "SolidHeight", 0);
	}
	if (Present(ini, type->ID, "SolidLevel")) {
		Building_Levels[Upper(type->ID)] = ini->ReadInteger(type->ID, "SolidLevel", 1);
	}
}

void Read_Solid_Projectile(BulletTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr) {
		return;
	}
	if (Present(ini, type->ID, "SolidLevel")) {
		Projectile_Levels[Upper(type->ID)] = ini->ReadInteger(type->ID, "SolidLevel", 0);
	}
}

void Read_Solid_General(CCINIClass * ini)
{
	if (ini != nullptr && Present(ini, "CombatDamage", "AlliedSolidTransparency")) {
		Allied_Transparency = ini->ReadBool("CombatDamage", "AlliedSolidTransparency", false);
	}
}

int Solid_Height(BuildingTypeClass const * type, int art)
{
	if (!In_Series() || type == nullptr) {
		return art;
	}
	auto const found = Rule_Heights.find(Upper(type->ID));
	return found != Rule_Heights.end() ? found->second : art;
}

bool Any_Solid()
{
	return Gamma1::Any_Art_Solid() || (In_Series() && !Rule_Heights.empty());
}

bool Passes_Solid(BulletClass const * bullet, BuildingClass const * building)
{
	if (!In_Series() || bullet == nullptr || building == nullptr) {
		return false;
	}
	if (Open_Gate(building)) {
		return true;
	}
	HouseClass const * const house = bullet->Owner != nullptr ? bullet->Owner->Owner : nullptr;
	return Allied_Transparency && house != nullptr && building->Owner != nullptr && house->IsAlliedWith(building->Owner);
}

bool Line_Blocked(TechnoClass const * firer, CoordStruct const & from, AbstractClass * target, WeaponTypeClass const * weapon)
{
	if (!In_Series() || firer == nullptr || target == nullptr || weapon == nullptr || weapon->Projectile == nullptr) {
		return false;
	}
	BulletTypeClass const * const projectile = weapon->Projectile;
	if (projectile->Arcing || !Gamma1::Subject_To_Buildings(projectile) || !Any_Solid()) {
		return false;
	}
	HouseClass const * const house = firer->Owner;
	int const level = Projectile_Level(projectile);
	CoordStruct buffer;
	CoordStruct const to = *target->GetCoords(&buffer);
	return Walk(from, to, [&](CellClass const * cell, CoordStruct const &, int above) {
		ObjectClass * const object = cell->GetBuilding();
		if (object == nullptr || object == firer || object == target) {
			return false;
		}
		BuildingClass const * const building = static_cast<BuildingClass const *>(object);
		if (house != nullptr && building->Owner != nullptr && house->IsAlliedWith(building->Owner)) {
			return false; // only an enemy's
		}
		if (Open_Gate(building) || Building_Level(building->Type) <= level) {
			return false; // open, or shot down on the way
		}
		return above < Solid_Top(building->Type);
	});
}

bool Inviso_Stop(BulletClass const * bullet, CoordStruct const & from, CoordStruct const & to, CoordStruct * stop)
{
	if (!In_Series() || bullet == nullptr || bullet->Type == nullptr || stop == nullptr
		|| !Gamma1::Subject_To_Buildings(bullet->Type) || !Any_Solid()) {
		return false;
	}
	return Walk(from, to, [&](CellClass const * cell, CoordStruct const & point, int above) {
		ObjectClass * const object = cell->GetBuilding();
		if (object == nullptr || object == bullet->Owner || object == bullet->Target) {
			return false;
		}
		BuildingClass const * const building = static_cast<BuildingClass const *>(object);
		if (Passes_Solid(bullet, building) || above >= Solid_Top(building->Type)) {
			return false;
		}
		*stop = point;
		return true;
	});
}

void Reset_Solid()
{
	Rule_Heights.clear();
	Building_Levels.clear();
	Projectile_Levels.clear();
	Allied_Transparency = false;
}

} // namespace Gamma7
} // namespace Library
