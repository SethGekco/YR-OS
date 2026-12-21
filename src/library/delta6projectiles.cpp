// Library Delta 6 (Phobos 0.5): the projectiles' new keys; delta6.h.
//
// [Projectile] VerticalInitialFacing= (yes for a Voxel= or a Vertical=
// one, no for any other): whether TechnoClass::Fire gives the shot
// gamemd's voxel pitch, straight down at a target lower than the firer and
// level otherwise, in place of the pitch worked out from the height
// (gamemd gives it to a Voxel= image only; Phobos 0.5 made it a key and
// gave it to Vertical= ones too, its migration notes' vanilla change).
// An Arcing= one's throw still comes first, as in gamemd.
//
// [Projectile] Vertical.AircraftFix= (yes): a Vertical= shot an aircraft
// fires drops straight down, as long as TechnoClass::Fire launched it,
// where gamemd's AircraftClass::Fire turns a straight shot (ROT 0) level
// along the aircraft's body at its speed and a ROT 1 one at the target
// (the shot then flew on level or sideways: "behaving erratically", the
// 0.5 changelog). Modelled: the direction is set straight down whatever
// the pitch, the length kept (1 lepton a frame from TechnoClass::Fire,
// speeding up by its Acceleration as any Vertical= one does).
//
// [CombatDamage] Shrapnel.IgnoreHitBuildings= and [Projectile]
// Shrapnel.IgnoreHitBuildings= (the projectile's over it; no): a building
// the ShrapnelWeapon's ring scan (BulletClass::Shrapnel) has already shot
// at is passed over in its other cells (a building is the first object of
// each cell of its foundation), so it draws one fragment; the random cells
// after are gamemd's. Shrapnel_Begin starts each scan's list.
//
// [CombatDamage] Shrapnel.ObeyWarheadTriggerConditions= (yes) and the
// projectile's (over it): no fragments when the parent warhead would not
// affect the techno hit (the bullet's target when it is one, else the first
// object of its cell): its AffectsBelowPercent= and AffectsAbovePercent=
// (Warhead_Affects) and its AffectsInvokerOnly= (Invoker_Spares, the
// bullet's firer as the invoker). Shrapnel_Withheld, before the scan.
//
// Before Delta 6 none of the keys is read and gamemd's rules hold.

#include "library/delta6.h"

#include "abstract/abstractclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "core/basicstructures.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "object/objectclass.h"
#include "library/library.h"
#include "techno/technoclass.h"

#include <cmath>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta6 {

namespace {

std::unordered_map<BulletTypeClass const *, bool> initialFacing; // VerticalInitialFacing= when given
std::unordered_map<BulletTypeClass const *, bool> aircraftFix;   // Vertical.AircraftFix= when given
std::unordered_map<BulletTypeClass const *, bool> ignoreHit;     // Shrapnel.IgnoreHitBuildings= when given
bool ignoreHitGeneral = false; // [CombatDamage] Shrapnel.IgnoreHitBuildings=
std::unordered_map<BulletTypeClass const *, bool> obey;          // Shrapnel.ObeyWarheadTriggerConditions= when given
bool obeyGeneral = true;       // [CombatDamage] Shrapnel.ObeyWarheadTriggerConditions=
std::vector<ObjectClass const *> hitBuildings; // this scan's buildings shot at

} // namespace

void Read_Projectile(BulletTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (ini->Exists(section, "VerticalInitialFacing")) {
		initialFacing[type] = ini->ReadBool(section, "VerticalInitialFacing", Initial_Facing(type));
	}
	if (ini->Exists(section, "Vertical.AircraftFix")) {
		aircraftFix[type] = ini->ReadBool(section, "Vertical.AircraftFix", true);
	}
	if (ini->Exists(section, "Shrapnel.IgnoreHitBuildings")) {
		auto const found = ignoreHit.find(type);
		ignoreHit[type] = ini->ReadBool(section, "Shrapnel.IgnoreHitBuildings",
			found != ignoreHit.end() ? found->second : ignoreHitGeneral);
	}
	if (ini->Exists(section, "Shrapnel.ObeyWarheadTriggerConditions")) {
		auto const found = obey.find(type);
		obey[type] = ini->ReadBool(section, "Shrapnel.ObeyWarheadTriggerConditions",
			found != obey.end() ? found->second : obeyGeneral);
	}
}

void Read_Projectile_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	ignoreHitGeneral = ini->ReadBool("CombatDamage", "Shrapnel.IgnoreHitBuildings", ignoreHitGeneral);
	obeyGeneral = ini->ReadBool("CombatDamage", "Shrapnel.ObeyWarheadTriggerConditions", obeyGeneral);
}

bool Shrapnel_Withheld(BulletClass * bullet)
{
	if (!In_Series() || bullet == nullptr || bullet->Type == nullptr || bullet->WH == nullptr) {
		return false;
	}
	auto const found = obey.find(bullet->Type);
	if (!(found != obey.end() ? found->second : obeyGeneral)) {
		return false;
	}
	TechnoClass const * hit = AbstractClass::AsTechno(bullet->Target);
	if (hit == nullptr) {
		hit = AbstractClass::AsTechno(bullet->GetCell()->FirstObject);
	}
	if (hit == nullptr) {
		return false;
	}
	return !Warhead_Affects(bullet->WH, hit) || Invoker_Spares(bullet->WH, bullet->Owner, hit);
}

void Shrapnel_Begin()
{
	hitBuildings.clear();
}

bool Shrapnel_Hit_Again(BulletClass const * bullet, ObjectClass const * object)
{
	if (!In_Series() || bullet == nullptr || bullet->Type == nullptr || object == nullptr
		|| object->WhatAmI() != AbstractType::Building) {
		return false;
	}
	auto const found = ignoreHit.find(bullet->Type);
	if (!(found != ignoreHit.end() ? found->second : ignoreHitGeneral)) {
		return false;
	}
	for (ObjectClass const * const hit : hitBuildings) {
		if (hit == object) {
			return true;
		}
	}
	hitBuildings.push_back(object);
	return false;
}

bool Initial_Facing(BulletTypeClass const * type)
{
	if (!In_Series()) {
		return type->Voxel;
	}
	auto const found = initialFacing.find(type);
	if (found != initialFacing.end()) {
		return found->second;
	}
	return type->Voxel || type->Vertical;
}

bool Aircraft_Drop(BulletTypeClass const * type)
{
	if (!In_Series() || type == nullptr || !type->Vertical) {
		return false;
	}
	auto const found = aircraftFix.find(type);
	return found == aircraftFix.end() || found->second;
}

void Drop_Straight(Vector3D<double> & velocity)
{
	double const length = std::sqrt(velocity.X * velocity.X + velocity.Y * velocity.Y + velocity.Z * velocity.Z);
	velocity.X = 0.0;
	velocity.Y = 0.0;
	velocity.Z = -length;
}

void Reset_Projectiles()
{
	initialFacing.clear();
	aircraftFix.clear();
	ignoreHit.clear();
	ignoreHitGeneral = false;
	obey.clear();
	obeyGeneral = true;
	hitBuildings.clear();
}

} // namespace Delta6
} // namespace Library
