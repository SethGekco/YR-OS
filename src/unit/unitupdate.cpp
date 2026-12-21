#include "unit/unitclass.h"

#include "library/beta4.h"
#include "library/delta1.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta6.h"
#include "library/gamma5.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "spawn/spawnmanagerclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

namespace {

// The body frame a visceroid shows while attacking, by the eighth of the
// circle it faces (the table at 0x8458B0).
constexpr int VisceroidAttackFrame[8] = {100, 105, 110, 115, 120, 125, 90, 95};

bool LocomotorIsMoving(ILocomotion * locomotor)
{
	// The original raises a COM error (0x7DC720 with E_POINTER) for a foot
	// without a locomotor; here such a foot is not moving.
	return locomotor != nullptr && locomotor->Is_Moving(); // ILocomotion slot 4
}

} // namespace

// gamemd 0x736990 UnitClass::UpdateRotation()
void UnitClass::UpdateRotation()
{
	if (Target != nullptr && (!unknown_bool_6AF // +0x2B4, +0x6AF
		// LIBRARY Delta6 (Phobos 0.6): a turret turning back turns to a
		// target at once.
		|| (Library::Points && Library::Delta6::Turret_Retargets(this)))) {
		if constexpr (Library::Points) {
			Library::Delta6::Turret_Aimed(this);
		}
		DirStruct toTarget;
		GetTargetDirection(&toTarget, Target); // 0x5F3DB0
		if (Type->Turret) { // +0x6C4; type +0xCA1
			WeaponStruct * const weapon = GetTurretWeapon(); // slot 253
			if (IsWeaponSlotFilled(weapon) && !weapon->WeaponType->OmniFire) { // 0x70E240; +0x12B
				if (weapon->TurretLocked) { // +0x18
					SecondaryFacing.SetDesired(PrimaryFacing.Current()); // +0x3A0, +0x388
				} else {
					SecondaryFacing.SetDesired(toTarget);
				}
			}
		} else if (Type->SpeedType == 1 && Destination == nullptr) { // +0x67C (Track), +0x5A4
			// Quirk kept: the body is told to face the target only when it
			// already does (the comparison is equality).
			if (!LocomotorIsMoving(Locomotor) && PrimaryFacing.Current().Raw == toTarget.Raw) {
				PrimaryFacing.SetDesired(toTarget);
			}
		}
	}
	if (Type->TurretSpins) { // +0xD21
		// One eighth of a turn on from where the turret points (in steps
		// of 256); the padding word of the direction is a stack leftover
		// in the original and is not read by SetDesired.
		unsigned const now = SecondaryFacing.Current().Raw;
		DirStruct next;
		next.Raw = static_cast<unsigned short>(((((now >> 7) + 1) >> 1) & 0xFF) + 8) << 8;
		next.Padding = 0;
		SecondaryFacing.SetDesired(next);
	} else {
		unknown_bool_6AF = false;
		if (Type->Turret) {
			if (SecondaryFacing.IsRotating()) {
				// The original asks TurretSpins again here (always false
				// on this path).
				if (!Type->TurretSpins) {
					unknown_bool_6AF = SecondaryFacing.IsRotating();
				}
			} else if (Target == nullptr) {
				bool idle = Unsorted::CurrentFrame - LastFireBulletFrame
					>= RulesClass::Instance->GuardAreaTargetingDelay + 5; // 0xA8ED84, +0x120; rules +0xE04
				if (BunkerLinkedItem != nullptr) { // +0x2E4
					idle = false;
				}
				// LIBRARY Delta2 stationary vehicles (Phobos 0.2.1): as a
				// deployed simple deployer; LIBRARY Delta6 TurretResponse=
				// (Phobos 0.5): yes turns it back all the same, no (unset: a
				// vehicle that cannot move) keeps any turret where it is.
				bool const deployedSimple = (Type->IsSimpleDeployer && Deployed) // +0xE13, +0x6E0
					|| (Library::Points && Library::Delta2::Stationary(this) && !Library::Delta6::Turret_Responds(this));
				if (!deployedSimple && idle && !(Library::Points && Library::Delta6::Turret_Stays(this))) {
					if constexpr (Library::Points) {
						// LIBRARY Delta6 (Phobos 0.6): a turn back, which a
						// target may interrupt.
						Library::Delta6::Turret_Returning(this);
					}
					WeaponStruct * const weapon = GetTurretWeapon(); // slot 253
					bool const locked = IsWeaponSlotFilled(weapon) && weapon->TurretLocked;
					if (Destination != nullptr && !locked) {
						if (!IsAttackedByLocomotor) { // +0x6AD
							DirStruct toDestination;
							GetTargetDirection(&toDestination, Destination);
							SecondaryFacing.SetDesired(toDestination);
						}
					} else {
						SecondaryFacing.SetDesired(PrimaryFacing.Current());
					}
				}
			}
		}
	}
	if (Type->Turret) {
		TurretIsRotating = SecondaryFacing.IsRotating() ? 1 : 0; // +0x4A0
	}
}

// gamemd 0x736CA0 UnitClass::Reload()
void UnitClass::Reload()
{
	if (!Type->MobileFire && LocomotorIsMoving(Locomotor)) { // +0x6AE
		// While moving the reload waits: the time left (inlined
		// GetTimeLeft) is restarted now with one frame more.
		int left = ReloadTimer.TimeLeft; // +0x204
		bool expired = false;
		if (ReloadTimer.StartTime != -1) { // +0x1FC
			int const passed = Unsorted::CurrentFrame - ReloadTimer.StartTime;
			if (left <= passed) {
				expired = true;
			} else {
				left -= passed;
			}
		}
		if (!expired && left > 0) {
			ReloadTimer.StartTime = Unsorted::CurrentFrame;
			// (+0x200, the clock word, takes an uninitialized stack word in
			// the original; left alone here.)
			ReloadTimer.TimeLeft = left + 1;
		}
	}
	TechnoClass::Reload(); // 0x6FB010
}

// gamemd 0x736D50 UnitClass::CanDeployNow() const
bool UnitClass::CanDeployNow() const
{
	if (Type->DeployToFire) { // +0xE12
		return true;
	}
	BuildingTypeClass * const deploysInto = Type->DeploysInto; // +0x404
	if (deploysInto == nullptr || !deploysInto->TickTank) { // +0x16C4
		return false;
	}
	if (Owner->IsControlledByHuman()) { // +0x21C (read unchecked); 0x50B730
		return false;
	}
	if (Target == nullptr || Target->WhatAmI() != AbstractType::Unit) { // IRTTITypeInfo slot 3
		return false;
	}
	CoordStruct const coords = Location; // +0x9C
	return MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y})->IsGroundBuildable(); // 0x565730, 0x487C10
}

// gamemd 0x736DF0 UnitClass::UpdateFiring()
void UnitClass::UpdateFiring()
{
	if (Target != nullptr && GetWeapon(0)->WeaponType != nullptr) { // +0x2B4; slot 254
		int const weaponIndex = SelectWeapon(Target); // slot 185
		int const error = GetFireError(Target, weaponIndex, true); // slot 240
		if ((error == 0 || error == 2) && CanDeployNow()) { // OK, FACING; slot 313
			if constexpr (Library::Points) {
				// LIBRARY Delta1 Deployed.RememberTarget= (Phobos 0.1).
				Library::Delta1::Note_Deploy_Target(this);
			}
			QueueMission(Mission::Unload, false); // slot 122, 0x10
			return;
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta6 NoTurret.TrackTarget= (Phobos 0.5): a vehicle
			// without a turret turns to its target while it rearms (REARM).
			if (error == 3 && Library::Delta6::Tracks_Target(this) && Destination == nullptr
				&& !LocomotorIsMoving(Locomotor)) {
				DirStruct toTarget;
				GetTargetDirection(&toTarget, Target);
				PrimaryFacing.SetDesired(toTarget);
				DirStruct desired;
				PrimaryFacing.GetDesired(&desired);
				SecondaryFacing.SetDesired(desired);
			}
		}
		switch (error) {
		case 0: { // OK
			if (!Type->unknown_E10) { // +0xE10
				IsFiring = false; // +0x68D
			}
			if (Type->LargeVisceroid || Type->SmallVisceroid) { // +0xE19, +0xE18
				DirStruct toTarget;
				GetTargetDirection(&toTarget, Target);
				unsigned const eighth = (((static_cast<unsigned>(toTarget.Raw) >> 12) + 1) >> 1) & 7;
				Animation.Value = VisceroidAttackFrame[eighth]; // +0xF8
				Animation.Timer.StartTime = Unsorted::CurrentFrame; // +0x100
				// (+0x104, the timer's clock word, takes an uninitialized
				// stack word in the original; left alone here.)
				Animation.Rate = 5;            // +0x10C
				Animation.Timer.TimeLeft = 5;  // +0x108
			}
			Fire(Target, weaponIndex); // slot 243; the bullet is not kept
			if constexpr (Library::Points) {
				// LIBRARY Delta6 Burst.NoDelay= (Phobos 0.5): the rest of
				// the burst now.
				Library::Delta6::Fire_Burst(this, weaponIndex);
			}
			break;
		}
		case 2: // FACING
			if (!Type->HasTurret && Type->Turret) { // +0xE11, +0xCA1
				DirStruct toTarget;
				GetTargetDirection(&toTarget, Target);
				SecondaryFacing.SetDesired(toTarget); // +0x3A0
			} else if (Destination == nullptr && !LocomotorIsMoving(Locomotor)) { // +0x5A4
				DirStruct toTarget;
				GetTargetDirection(&toTarget, Target);
				PrimaryFacing.SetDesired(toTarget); // +0x388
				DirStruct desired;
				PrimaryFacing.GetDesired(&desired); // 0x4C9470
				SecondaryFacing.SetDesired(desired);
			}
			break;
		case 5: // ILLEGAL
			if (CombatDamage(weaponIndex) < 0) { // 0x6F3970: a healer
				AbstractClass * const target = Target;
				if (target != nullptr
					&& (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0 // +0x14
					&& target->WhatAmI() == AbstractType::Unit) {
					// A vehicle is let go of once healed up to the rules'
					// value (x87 compare, kept as a double compare).
					if (static_cast<ObjectClass *>(target)->GetHealthPercentage()
						>= RulesClass::Instance->unknown_double_16F8) { // 0x5F5C60; +0x16F8
						SetTarget(nullptr); // slot 242
					}
				} else {
					SetTarget(nullptr);
				}
			}
			break;
		case 6: // CANT
			if (SpawnManager != nullptr) { // +0x2D0
				SpawnManager->ResetTarget(); // 0x6B7BB0
			}
			break;
		case 8:
		case 11: // MUST_DEPLOY
			IsFiring = false;
			break;
		case 9: // RANGE
			IsFiring = false;
			if (TechnoClass::IsCloseEnough(Target, weaponIndex)) { // 0x6F77B0, called directly
				Uncloak(false); // slot 279
			}
			break;
		default:
			break;
		}
		if (Type->IsGattling && (error == 0 || error == 3 || error == 2 || error == 4)) { // +0xCD5
			GattlingRateUp(1); // 0x70DE70
		} else if (GetTechnoType()->IsGattling) { // slot 33
			GattlingRateDown(1); // 0x70E000
		}
		if (GetTechnoType()->IsGattling) {
			if (GetGattlingValue() > 0) { // 0x70DDF0
				++TurretAnimFrame; // +0x148
			}
			return;
		}
		if (error == 0 || error == 3) {
			++TurretAnimFrame;
		}
		return;
	}
	if (GetTechnoType()->IsGattling) {
		GattlingRateDown(1);
	}
	if (GetTechnoType()->IsGattling && GetGattlingValue() > 0) {
		++TurretAnimFrame;
	}
}

// gamemd 0x737180 UnitClass::UpdateVisceroid()
void UnitClass::UpdateVisceroid()
{
	CellStruct cell;
	cell = *GetMapCoords(&cell); // slot 110
	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230 +0x218
	int const frame = Animation.Value; // +0xF8
	if (frame >= 90) {
		// The attack frames: back to a random idle cycle on the fifth.
		if (frame % 5 != 4) {
			return;
		}
		Animation.Value = random.RandomRanged(0, 2) * 30;
		Animation.Timer.StartTime = Unsorted::CurrentFrame; // +0x100
		// (+0x104, the clock word, takes a stack word in the original;
		// left alone here.)
		Animation.Rate = 1;           // +0x10C
		Animation.Timer.TimeLeft = 1; // +0x108
		return;
	}
	if (frame % 30 == 29) {
		Animation.Value = random.RandomRanged(0, 2) * 30;
	}
	Animation.Timer.StartTime = Unsorted::CurrentFrame;
	Animation.Rate = 1;
	Animation.Timer.TimeLeft = 1;
	if (LocomotorIsMoving(Locomotor)) {
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma5 visceroids (Ares 0.5): two small ones in one cell
		// become a large one.
		if (Library::Gamma5::Merge_Visceroids(this)) {
			return;
		}
	}
	if (Type->SmallVisceroid) { // +0xE18
		// The eight neighbours in order 0 .. 7; only the first object of
		// each cell is looked at.
		for (int i = 0; i < 8; ++i) {
			CellStruct const next{static_cast<short>(cell.X + Unsorted::AdjacentCell[i].X),
				static_cast<short>(cell.Y + Unsorted::AdjacentCell[i].Y)}; // 0x89F688
			ObjectClass * const first = MapClass::Instance.GetCellAt(next)->FirstObject; // 0x5657A0; +0xE4
			if (first != nullptr && first->WhatAmI() == AbstractType::Unit
				&& static_cast<UnitClass *>(first)->Type->SmallVisceroid) {
				UnitClass * const other = static_cast<UnitClass *>(first);
				if (other->Destination != nullptr || other->Target != nullptr) {
					return;
				}
				other->SetDestination(this, true); // slot 288
				unknown_int_6D4 = -1; // +0x6D4
				return;
			}
		}
	}
	if (Destination != nullptr || Target != nullptr) {
		return;
	}
	int direction;
	if (unknown_int_6D4 == -1 || random.RandomRanged(0, 2) == 0) {
		direction = random.RandomRanged(0, 7);
		unknown_int_6D4 = direction;
	} else {
		direction = unknown_int_6D4;
	}
	CellStruct const next{static_cast<short>(cell.X + Unsorted::AdjacentCell[direction & 7].X),
		static_cast<short>(cell.Y + Unsorted::AdjacentCell[direction & 7].Y)};
	CellClass * const destination = MapClass::Instance.GetCellAt(next);
	CellClass * const source = MapClass::Instance.GetCellAt(cell);
	if (IsCellOccupied(destination, static_cast<FacingType>(direction), GetCellLevel(), source, true) != 0) { // slot 107; 0x5F5F00
		unknown_int_6D4 = -1;
		return;
	}
	SetDestination(destination, true); // slot 288
}

// gamemd 0x738680 UnitClass::Explode()
void UnitClass::Explode()
{
	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230 +0x218
	if constexpr (Library::Points) {
		// LIBRARY Beta4 [AudioVisual] ShakeScreen= (NPSE 2.0): vehicles too.
		Library::Beta4::Destroyed_Shake(this);
	}
	if (Type->Explosion.Count > 0) { // +0x72C (Items +0x730, Count +0x73C)
		unsigned const pick = static_cast<unsigned>(random.Random()) % static_cast<unsigned>(Type->Explosion.Count);
		AnimTypeClass * anim = Type->Explosion.Items[pick];
		if ((Type->Explodes || HasAbility(10)) && (Type->Ammo == -1 || Ammo > 0)) { // +0xD15; 0x70D0D0; +0x684, +0x2FC
			anim = Type->Explosion.Items[Type->Explosion.Count - 1];
		}
		GameNew<AnimClass>(anim, Location, 0, 1, 0x600u, 0, false); // 0x1C8 bytes, 0x421EA0; +0x9C
		if constexpr (Library::Points) {
			// LIBRARY Gamma5 [CombatDamage] TiberiumExplosive= (Ares 0.5): the
			// note below brought to life with the bails' Power.
			Library::Gamma5::Tiberium_Explodes(this);
		}
		// Dead code kept as a note: for stored tiberium (GetTotalAmount
		// above 0.0) with [General] TiberiumExplosive (+0x17E5) and the
		// scenario word bit 0x800 clear, the cargo's value is summed
		// (GetAmount times each TiberiumClass's Value, truncated) and not
		// used; a type stronger than [General] ShakeScreen (+0x5C8) calls
		// an empty function (0x48DED0). Nothing of either is observable.
	}
	if (Type->DestroyAnim.Count > 0) { // +0x748 (Items +0x74C, Count +0x758)
		unsigned const pick = static_cast<unsigned>(random.Random()) % static_cast<unsigned>(Type->DestroyAnim.Count);
		if constexpr (Library::Points) {
			// LIBRARY Delta3 DestroyAnim.Random= (Phobos 0.3): by facing
			// when no; the vehicle's house owns it, its killer and facings
			// noted (CreateUnit=).
			AnimClass * const made = GameNew<AnimClass>(Type->DestroyAnim.Items[Library::Delta3::Destroy_Anim_Pick(this,
				static_cast<int>(pick))], Location, 0, 1, 0x600u, 0, false);
			Library::Delta3::Destroy_Anim_Made(this, made);
		} else {
			GameNew<AnimClass>(Type->DestroyAnim.Items[pick], Location, 0, 1, 0x600u, 0, false);
		}
	}
}

// gamemd 0x741340 UnitClass::Fire(AbstractClass *, int)
BulletClass * UnitClass::Fire(AbstractClass * target, int weaponIndex)
{
	WeaponTypeClass * const weapon = GetWeapon(weaponIndex)->WeaponType; // slot 254
	if (weapon == nullptr) {
		return nullptr;
	}
	bool syncFrameDue = false;
	if (weaponIndex == 0) {
		int const burst = weapon->Burst; // +0x9C
		int index = 0;
		if constexpr (Fixes::Enabled) {
			// FIX UnitFireZeroBurst: the executable divides by a Burst of 0
			// (an integer divide fault); this takes burst index 0.
			index = burst != 0 ? CurrentBurstIndex % burst : 0;
		} else {
			index = CurrentBurstIndex % burst; // +0x3B8, idiv
		}
		int const sync = index < 2 ? Type->FiringSyncFrame[index] : -1; // +0xE40
		syncFrameDue = CurrentFiringFrame != -1 && sync != -1; // +0x6C0
	}
	if (GetFireError(target, weaponIndex, true) != 0) { // slot 240
		return nullptr;
	}
	BulletClass * const bullet = TechnoClass::Fire(target, weaponIndex); // 0x6FDD50
	if (bullet == nullptr) {
		return nullptr;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma7 [Weapon] Ammo=0 (Ares 0.B): the reload timer left.
		if (Type->Ammo > 0 && Ammo < Type->Ammo && !Type->ManualReload && !Library::Gamma7::No_Ammo_Used(weapon)) {
			StartReloading();
		}
	} else {
		if (Type->Ammo > 0 && Ammo < Type->Ammo && !Type->ManualReload) { // +0x684, +0x2FC, +0xD24
			StartReloading(); // 0x6FB080
		}
	}
	if (!syncFrameDue && Type->FiringFrames > 0) { // +0xE5D, signed
		CurrentFiringFrame = Type->FiringFrames * 2 - 1;
	}
	if (bullet->Type->Scalable) { // +0xAC; +0x2EC
		bullet->InitScalable(); // 0x46B280
	}
	if (Type->DisguiseWhenStill) { // +0xD32
		DisguiseBlinkTimer.StartTime = Unsorted::CurrentFrame; // +0x1EC
		// (+0x1F0, the clock word, takes an uninitialized stack word in the
		// original; left alone here.)
		DisguiseBlinkTimer.TimeLeft = weapon->DisguiseFakeBlinkTime; // +0x13C
	}
	return bullet;
}
