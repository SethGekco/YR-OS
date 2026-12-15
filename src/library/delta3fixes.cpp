// Library Delta 3 (Phobos 0.3 and 0.3.0.1): 0.3's fixes of the game's own
// behaviour (the Bugfixes page's list); delta3.h. Each holds from
// Delta_Series() 3 on.

#include "library/delta3.h"

#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "techno/technoclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta3 {

namespace {

// The burst index a shot's projectile left with.
struct Burst
{
	TechnoClass const * Techno = nullptr;
	int Before = 0;
	int After = 0;
	bool Swapped = false;
};
Burst burst;

// Projectiles whose firer is gone: the firer's house.
std::unordered_map<BulletClass const *, HouseClass *> firerHouses;

} // namespace

bool In_Series()
{
	return Delta_Series() >= 3;
}

CellStruct * Terrain_Foundation(int foundation, CellStruct * stock)
{
	// "0x0" is CCINIClass::ReadFoundation's 22nd name (21): its list is
	// the end alone.
	static CellStruct none[1] = {{0x7FFF, 0x7FFF}};
	return In_Series() && foundation == 21 ? none : stock;
}

bool Animated_Terrain(TerrainTypeClass const * type)
{
	return In_Series() && type != nullptr && type->IsAnimated;
}

bool Radar_Hidden_Terrain(CellClass const * cell)
{
	if (!In_Series()) {
		return false;
	}
	// Not the type's RadarInvisible: gamemd's TerrainTypeClass constructor
	// sets it and the INI reader keeps it, so every tree would be hidden;
	// only a section's own RadarInvisible= counts (delta3terrain.cpp).
	return Hidden_Terrain(cell->FindObjectOfType(AbstractType::Terrain, false));
}

bool Preview_After_Map(INIClass & head)
{
	return In_Series() && head.GetSection("PreviewPack") == nullptr;
}

void After_Self_Heal(TechnoClass * techno, int before)
{
	if (!In_Series() || techno->WhatAmI() != AbstractType::Building) {
		return;
	}
	// The health before, asked the way the damage asks it (above
	// ConditionYellow is healthy).
	int const now = techno->Health;
	techno->Health = before;
	bool const was = !(techno->GetHealthPercentage() > RulesClass::Instance->ConditionYellow);
	techno->Health = now;
	bool const is = !(techno->GetHealthPercentage() > RulesClass::Instance->ConditionYellow);
	if (was && !is) {
		BuildingClass * const building = static_cast<BuildingClass *>(techno);
		building->ToggleDamagedAnims(false);
		building->NeedsRedraw = true;
	}
}

int Heal_Pip_Lift(TechnoClass const * techno)
{
	return In_Series() ? techno->GetTechnoType()->PixelSelectionBracketDelta : 0;
}

void Note_Burst(TechnoClass const * techno)
{
	burst = Burst{techno, techno->CurrentBurstIndex, 0, false};
}

void Effect_Burst(TechnoClass * techno, bool start)
{
	if (burst.Techno != techno) {
		return;
	}
	if (start) {
		if (!In_Series()) {
			burst = Burst{};
			return;
		}
		burst.After = techno->CurrentBurstIndex;
		techno->CurrentBurstIndex = burst.Before;
		burst.Swapped = true;
		return;
	}
	if (burst.Swapped) {
		techno->CurrentBurstIndex = burst.After;
	}
	burst = Burst{};
}

WeaponTypeClass * Laser_Weapon(TechnoClass * techno, WeaponTypeClass * weapon)
{
	return In_Series() ? weapon : techno->GetTurretWeapon()->WeaponType;
}

void Building_Aim(AbstractClass const * target, CoordStruct * aim)
{
	if (!In_Series() || target == nullptr || target->WhatAmI() != AbstractType::Building) {
		return;
	}
	CoordStruct const & offset = static_cast<BuildingClass const *>(target)->Type->TargetCoordOffset;
	aim->X += offset.X;
	aim->Y += offset.Y;
	aim->Z += offset.Z;
}

CoordStruct * Railgun_End(AbstractClass * target, CoordStruct * result)
{
	if (!In_Series()) {
		return target->GetCoords(result);
	}
	if (target->WhatAmI() == AbstractType::Building) {
		return static_cast<BuildingClass *>(target)->GetTargetCoords(result);
	}
	if ((target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) == 0) {
		// A cell: its centre, raised on a bridge (the projectile's aim).
		return target->GetCenterCoords(result);
	}
	return target->GetCoords(result);
}

bool Nuke_Bright(WeaponTypeClass const * weapon, bool stock)
{
	return In_Series() && weapon != nullptr ? weapon->Bright : stock;
}

void Firer_Gone(BulletClass const * bullet)
{
	if (In_Series() && bullet->Owner != nullptr) {
		firerHouses[bullet] = bullet->Owner->Owner;
	}
}

HouseClass * Bullet_House(BulletClass const * bullet)
{
	if (bullet->Owner != nullptr) {
		return bullet->Owner->Owner;
	}
	if (!In_Series()) {
		return nullptr;
	}
	auto const found = firerHouses.find(bullet);
	return found != firerHouses.end() ? found->second : nullptr;
}

void Note_Bullet_House(BulletClass const * bullet, HouseClass * house)
{
	if (In_Series() && bullet != nullptr && house != nullptr) {
		firerHouses[bullet] = house;
	}
}

void Forget_Bullet(BulletClass const * bullet)
{
	firerHouses.erase(bullet);
	Forget_Flight(bullet);
	Forget_Trails(bullet);
}

void Own_Anim(AnimClass * anim, HouseClass * house)
{
	if (In_Series() && anim != nullptr && house != nullptr && anim->Owner == nullptr) {
		anim->SetOwnerHouse(house);
	}
}

WeaponStruct * Open_Weapon(FootClass * passenger)
{
	if (In_Series()) {
		int const index = passenger->GetTechnoType()->OpenTransportWeapon;
		if (index != -1) {
			if (WeaponStruct * const weapon = passenger->GetWeapon(index)) {
				return weapon;
			}
		}
	}
	return passenger->GetTurretWeapon();
}

TechnoClass * Nested_Killer(TechnoClass * source, TechnoClass * passenger)
{
	return In_Series() ? source : passenger;
}

void Pulse_Weapon(BulletClass * bullet, WeaponTypeClass * weapon)
{
	if (In_Series() && bullet != nullptr && weapon != nullptr) {
		bullet->SetWeaponType(weapon);
	}
}

void Reset()
{
	burst = Burst{};
	firerHouses.clear();
	Reset_Draw();
	Reset_Deploy();
	Reset_AI();
	Reset_Jumpjet();
	Reset_Warheads();
	Reset_Weapons();
	Reset_Technos();
	Reset_Transports();
	Reset_Warp();
	Reset_Infantry();
	Reset_Projectiles();
	Reset_Trails();
	Reset_Anims();
	Reset_Buildings();
	Reset_Grinders();
	Reset_Heal();
	Reset_Limbo();
	Reset_Terrain();
	Reset_Art();
	Reset_Sidebar();
	Reset_Preview();
	Reset_Debug();
	Reset_Scripts();
	Reset_Variables();
	Reset_Light();
}

} // namespace Delta3
} // namespace Library
