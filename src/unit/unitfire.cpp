#include "unit/unitclass.h"

#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "library/delta4.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "spawn/spawnmanagerclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdlib>

// gamemd 0x740FD0 UnitClass::GetFireError(AbstractClass *, int, bool)
int UnitClass::GetFireError(AbstractClass * target, int weaponIndex, bool checkRange)
{
	if (DeathFrameCounter >= 0) { // +0x6D8
		return 6; // CANT
	}
	if (SpawnManager != nullptr && SpawnManager->CountLaunchingSpawns() != 0) { // +0x2D0; 0x6B7D80
		return 10; // BUSY
	}
	if (DirectRockerLinkedUnit != nullptr) { // +0x2A8
		return 5; // ILLEGAL
	}
	int const error = TechnoClass::GetFireError(target, weaponIndex, checkRange);
	if (error == 0 || error == 2) {
		CoordStruct const at = Location; // +0x9C
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y});
		bool const buildable = cell->IsGroundBuildable(); // 0x487C10
		// LIBRARY Delta4 (Phobos 0.4): the DeploysInto building's rules.
		if (Type->DeployToFire && CanDeployNow() && !(Library::Points ? Library::Delta4::Deploy_Here(this, at) : buildable)) { // +0x6C4; +0xE12; slot 313
			return 11; // MUST_DEPLOY
		}
	}
	if (error != 0) {
		return error;
	}
	if (IsTether) { // +0x418
		// FIX UnitTetherNoLink: the executable asks the first contact its
		// kind unchecked, so a tethered unit without one reads through
		// null (a fault); this takes it as not tethered to a building.
		TechnoClass * const link = GetNthLink(0); // 0x65AD40
		if ((!Fixes::Enabled || link != nullptr) && link->WhatAmI() == AbstractType::Building) { // slot 11
			return 6; // CANT
		}
	}
	// TechnoClass's OK means the weapon exists.
	WeaponTypeClass const * const weapon = GetWeapon(weaponIndex)->WeaponType; // slot 254
	if (CombatDamage(-1) < 0) { // 0x6F3970
		TechnoClass * const techno = AbstractClass::AsTechno(target); // 0x40DD20
		// LIBRARY Gamma9 mechanics and ambulances (Ares 0.D): any techno
		// the warhead's Verses reach.
		if (techno == nullptr
			|| !(Library::Points ? Library::Gamma9::Fire_Kind(this, techno, techno->IsStrange()) : techno->IsStrange()) // slot 32
			|| !(techno->GetHealthPercentage() < RulesClass::Instance->unknown_double_16F8)) { // 0x5F5C60; +0x16F8
			return 5; // ILLEGAL
		}
	}
	if (!Type->MobileFire && Destination != nullptr) { // +0x6AE; +0x5A4
		return 7; // MOVING
	}
	if (!weapon->FireWhileMoving) { // +0x141
		if (!Type->BalloonHover) { // +0xD6A
			if (Destination != nullptr) {
				return 7;
			}
		} else {
			// The original raises a COM error (0x7DC720 with E_POINTER) for
			// a unit without a locomotor; here such a unit is not moving.
			if (Locomotor != nullptr && Locomotor->Is_Moving_Now()) { // +0x674; ILocomotion slot 32
				return 7;
			}
		}
	}
	if ((weapon->UseSparkParticles || weapon->UseFireParticles) && Destination != nullptr) { // +0x12A, +0x129
		return 7;
	}
	if (TemporalImUsing != nullptr && Destination != nullptr) { // +0x274
		return 7;
	}
	if (!IsFiring && unknown_bool_6AF && weapon->Projectile->ROT == 0) { // +0x68D; +0x6AF; +0xA0; +0x2DC
		return 4; // ROTATING
	}
	if (!weapon->OmniFire && !Type->LargeVisceroid && !Type->SmallVisceroid) { // +0x12B; +0xE19; +0xE18
		// The turret for a Turret type, else the body.
		DirStruct const facing = (Type->Turret ? SecondaryFacing : PrimaryFacing).Current(); // +0xCA1; +0x3A0, +0x388; 0x4C93D0
		int const tolerance = static_cast<short>((weapon->Projectile->ROT != 0 ? 16 : 8) << 8);
		DirStruct toward;
		GetTargetDirection(&toward, target); // 0x5F3DB0
		short const off = static_cast<short>(facing.Raw - toward.Raw);
		if (std::abs(static_cast<int>(off)) > tolerance) {
			return 2; // FACING
		}
	}
	// The original raises a COM error (0x7DC720 with E_POINTER) for a unit
	// without a locomotor; here such a unit has nothing to add.
	if (Locomotor != nullptr) {
		int const locomotor = Locomotor->Can_Fire(); // ILocomotion slot 35
		if (locomotor != 0) {
			return locomotor;
		}
	}
	return error;
}
