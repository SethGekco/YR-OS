// Library Delta 4 (Phobos 0.4): projectiles blocked by land or water
// (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [Projectile] SubjectToLand= and SubjectToWater= (unset): yes makes the
// cells of that surface between the firer and the target obstacles, as
// a cliff is to SubjectToCliffs= (TrajectoryHelper::GetObstacle), so a
// weapon is out of range across them (TechnoClass::InRange) and its
// firer closes in; SubjectToLand.Detonate= and SubjectToWater.Detonate=
// (yes): the projectile goes off when it flies over such a cell (not the
// cell it started from nor its target's). On a Level=yes projectile a
// given SubjectToLand= replaces gamemd's "goes off over anything but
// water". Land is every cell not LandType Water (modelled: the page
// names tilesets).

#include "library/delta4.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "ini/iniclass.h"
#include "map/mapclass.h"

#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

struct Surface {
	int Land = -1;  // SubjectToLand=; -1 unset
	int Water = -1; // SubjectToWater=
	bool LandDetonates = true;  // SubjectToLand.Detonate=
	bool WaterDetonates = true; // SubjectToWater.Detonate=
};

std::unordered_map<BulletTypeClass const *, Surface> surfaces;

Surface const * Surface_Of(BulletTypeClass const * type)
{
	if (surfaces.empty() || !In_Series()) {
		return nullptr;
	}
	auto const found = surfaces.find(type);
	return found != surfaces.end() ? &found->second : nullptr;
}

bool Is_Water(CellClass const * cell)
{
	return cell->Land == LandType::Water;
}

} // namespace

bool Surface_Keys(BulletTypeClass const * type)
{
	Surface const * const surface = Surface_Of(type);
	return surface != nullptr && (surface->Land == 1 || surface->Water == 1);
}

bool Surface_Blocks(BulletTypeClass const * type, CellClass const * cell, CellClass const * source, CellClass const * target)
{
	Surface const * const surface = Surface_Of(type);
	if (surface == nullptr || cell == nullptr || cell == source || cell == target) {
		return false;
	}
	return Is_Water(cell) ? surface->Water == 1 : surface->Land == 1;
}

bool Surface_Detonates(BulletClass const * bullet, CellClass const * cell)
{
	Surface const * const surface = bullet != nullptr ? Surface_Of(bullet->Type) : nullptr;
	if (surface == nullptr || cell == nullptr) {
		return false;
	}
	bool const water = Is_Water(cell);
	if (!(water ? surface->Water == 1 && surface->WaterDetonates : surface->Land == 1 && surface->LandDetonates)) {
		return false;
	}
	MapClass & map = MapClass::Instance;
	CellClass const * const from = map.GetTargetCell(Point2D{bullet->SourceCoords.X, bullet->SourceCoords.Y});
	CellClass const * const to = map.GetTargetCell(Point2D{bullet->TargetCoords.X, bullet->TargetCoords.Y});
	return cell != from && cell != to;
}

bool Level_Land_Set(BulletTypeClass const * type)
{
	Surface const * const surface = Surface_Of(type);
	return surface != nullptr && surface->Land != -1;
}

void Read_Surface_Keys(BulletTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"SubjectToLand", "SubjectToWater", "SubjectToLand.Detonate", "SubjectToWater.Detonate"};
	bool any = surfaces.count(type) != 0;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	Surface & surface = surfaces[type];
	if (ini->Exists(section, "SubjectToLand")) {
		surface.Land = ini->ReadBool(section, "SubjectToLand", false) ? 1 : 0;
	}
	if (ini->Exists(section, "SubjectToWater")) {
		surface.Water = ini->ReadBool(section, "SubjectToWater", false) ? 1 : 0;
	}
	surface.LandDetonates = ini->ReadBool(section, "SubjectToLand.Detonate", surface.LandDetonates);
	surface.WaterDetonates = ini->ReadBool(section, "SubjectToWater.Detonate", surface.WaterDetonates);
}

void Reset_Surface()
{
	surfaces.clear();
}

} // namespace Delta4
} // namespace Library
