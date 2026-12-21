#include "techno/technoclass.h"

#include "library/beta4.h"
#include "library/alpha8.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma11.h"
#include "library/gamma3.h"
#include "library/gamma7.h"
#include "library/library.h"

#include "bullettype/bullettypeclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "laserdraw/laserdrawclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missionclass.h"
#include "parasite/parasiteclass.h"
#include "spawn/spawnmanagerclass.h"
#include "tactical/tacticalclass.h"
#include "temporal/temporalclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdlib>
#include <new>

// gamemd 0x6FC090 TechnoClass::GetFireErrorWithoutRange(AbstractClass *, int)
int TechnoClass::GetFireErrorWithoutRange(AbstractClass * target, int weaponIndex)
{
	return GetFireError(target, weaponIndex, false); // slot 240
}

// gamemd 0x6FC0B0 TechnoClass::GetFireError(AbstractClass *, int, bool)
int TechnoClass::GetFireError(AbstractClass * target, int weaponIndex, bool checkRange)
{
	// YRpp's FireError values.
	constexpr int OK = 0;
	constexpr int AMMO = 1;
	constexpr int REARM = 3;
	constexpr int ILLEGAL = 5;
	constexpr int CANT = 6;
	constexpr int RANGE = 8;
	constexpr int CLOAKED = 9;

	if (target == nullptr) {
		return ILLEGAL;
	}
	if (SlaveOwner != nullptr) { // +0x2DC
		return ILLEGAL;
	}
	if (IsWarpingIn()) { // slot 118
		return REARM;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma10 DisableWeapons.Duration= (Ares 0.E): held as if
		// rearming.
		if (Library::Gamma10::Weapons_Disabled(this)) {
			return REARM;
		}
		// LIBRARY Delta4 (Phobos 0.4): a crashing jumpjet fires nothing.
		if (Library::Delta4::Crash_Holds_Fire(this)) {
			return ILLEGAL;
		}
	}
	if (LocomotorTarget == target) { // +0x2AC
		return REARM;
	}
	if constexpr (Library::Points) {
		// LIBRARY Beta4 fix 96 (NPatch Extended): not at a crashing soldier.
		if (Library::Beta4::Crashing_Target(target)) {
			return ILLEGAL;
		}
	}
	if (IsBeingWarpedOut() || Deactivated || IsSinking) { // slot 117; +0x1C8; +0x3CD
		return ILLEGAL;
	}
	if (target == DrainTarget || target == Transporter) { // +0x1CC; +0x11C
		return ILLEGAL;
	}
	if (IsWarpingSomethingOut() && TemporalImUsing != nullptr && TemporalImUsing->Target == target) { // slot 119; +0x274; +0x28
		return REARM;
	}
	// The target as a techno (AbstractFlags bit 1), else null.
	TechnoClass * const techno = (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		? static_cast<TechnoClass *>(target) : nullptr; // +0x14
	CoordStruct buffer;
	CoordStruct const * const at = target->GetCoords(&buffer); // slot 18
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{at->X, at->Y}); // 0x565730
	// The executable's `this != null` test is kept out.
	if ((AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
		&& static_cast<FootClass const *>(this)->IsAttackedByLocomotor) { // +0x6AD
		return ILLEGAL;
	}
	if (techno != nullptr) {
		if (techno->InLimbo) { // +0x81
			return ILLEGAL;
		}
		if (Berzerk && techno->GetTechnoType()->BerserkFriendly) { // +0x298; slot 33; +0x690
			return ILLEGAL;
		}
		// LIBRARY Delta6 [General] BerzerkTargeting= (Phobos 0.5).
		if (Library::Points && Library::Delta6::Berzerk_Refuses(this, techno)) {
			return ILLEGAL;
		}
		if (GetTechnoType()->Natural && techno->GetTechnoType()->Unnatural) { // +0x693, +0x694
			return ILLEGAL;
		}
		if (techno->IsImmobilized) { // +0x27C
			return ILLEGAL;
		}
		// LIBRARY Beta4 (NPatch Extended's fix 41): for human players too.
		// LIBRARY Delta6 CanTarget.IronCurtained=, CanTargetAI.IronCurtained=
		// (Phobos 0.5): the weapon's or [CombatDamage]'s say.
		if ((Library::Points ? Library::Delta6::Curtain_Blocks(this, weaponIndex,
								   !Owner->IsHumanPlayer || Library::Beta4::Curtain_Untargetable())
							 : !Owner->IsHumanPlayer)
			&& techno->IsIronCurtained()) { // +0x21C; +0x1EC; slot 88
			return ILLEGAL;
		}
		if constexpr (Library::Points) {
			// LIBRARY Beta4 (NPatch Extended's fix 92, NPSE 2.0's): not at
			// what the weapon cannot affect.
			if (Library::Beta4::Cannot_Affect(this, techno, weaponIndex)) {
				return ILLEGAL;
			}
		}
		if (techno->VisualCharacter(1, Owner) == 5 && !cell->IsSensedByHouse(Owner->ArrayIndex)) { // slot 26; 0x4870D0; +0x30
			if (Library::Points && Library::Delta6::In_Series()) {
				// LIBRARY Delta6 (Phobos 0.5's fix): an ally's may be
				// attacked by any weapon, not only by a repairer's.
				if (!techno->Owner->IsAlliedWith(Owner)) {
					return CANT;
				}
			} else {
				if (CombatDamage(-1) > 0) { // 0x6F3970
					return CANT;
				}
				if (!techno->Owner->IsAlliedWith(Owner)) { // 0x4F9A50
					return CANT;
				}
			}
		}
		if (techno->IsTether && techno->GetTechnoType()->BalloonHover && !techno->IsInAir()) { // +0x418; +0xD6A; slot 21
			return ILLEGAL;
		}
	}
	if (IsFallingDown) { // +0x8D
		return ILLEGAL;
	}
	if (IsUnderEMP()) { // slot 223
		if (WhatAmI() != AbstractType::Unit) {
			return CANT;
		}
		UnitTypeClass const * const type = static_cast<UnitClass const *>(this)->Type; // +0x6C4
		if (!type->LargeVisceroid && !type->SmallVisceroid) { // +0xE19, +0xE18
			return CANT;
		}
	}
	WeaponTypeClass * const weapon = GetWeapon(weaponIndex)->WeaponType; // slot 254
	if (weapon == nullptr) {
		return CANT;
	}
	if (weapon->IonSensitive && Owner->IonSensitivesShouldBeOffline()) { // +0x14F; 0x53A130
		return CANT;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 CanTarget=, CanTargetHouses= (Phobos 0.3).
		if (!Library::Delta3::Can_Target(this, weapon, target)) {
			return ILLEGAL;
		}
		// LIBRARY Delta4 AAOnly= (Phobos 0.4).
		if (!Library::Delta4::Can_Fire_At(weapon, target)) {
			return ILLEGAL;
		}
		// LIBRARY Delta4 DisableWeapons= (Phobos 0.4; past the weapon test,
		// 0.4.0.1), AttachEffect.RequiredTypes= and the rest (0.4).
		if (Library::Delta4::Attached_Disables(this)) {
			return REARM;
		}
		if (!Library::Delta4::Attached_Allows(this, weapon, target)) {
			return ILLEGAL;
		}
		// LIBRARY Delta6 AirstrikeTargets=, AllowAirstrike= (Phobos 0.5):
		// an airstrike weapon in any slot.
		if (!Library::Delta6::Airstrike_Allowed(weapon->Warhead, target)) {
			return ILLEGAL;
		}
	}
	if (weapon->DrainWeapon) { // +0x142
		if (techno != nullptr && techno->DrainingMe != nullptr) { // +0x1D0
			return ILLEGAL;
		}
		if (techno != nullptr && !techno->GetTechnoType()->Drainable) { // +0x5EF
			return ILLEGAL;
		}
	}
	// (A drain weapon without a techno target skips the bunker test, which
	// needs one anyway.)
	if (techno != nullptr && techno->BunkerLinkedItem != nullptr && techno->WhatAmI() == AbstractType::Unit // +0x2E4
		&& static_cast<double>(weapon->Range) < 384.0) { // +0xB4; 0x7E9240
		return ILLEGAL;
	}
	if (WhatAmI() == AbstractType::Unit && static_cast<UnitClass const *>(this)->IsDeployingOrUndeploying()) { // 0x746DB0
		return ILLEGAL;
	}
	WarheadTypeClass const * const warhead = weapon->Warhead; // +0xAC
	// LIBRARY Gamma10 PSIONICSIMMUNE (Ares 0.E), Gamma11 ImmuneToBerserk=
	// (Ares 2.0).
	if (warhead != nullptr && warhead->Psychedelic && techno != nullptr // +0x16D
		&& (Library::Points ? Library::Gamma11::Berserk_Immune(techno,
								  Library::Gamma10::Immune(techno, Library::Gamma10::PsionicsImmune, techno->GetTechnoType()->ImmuneToPsionics))
							: techno->GetTechnoType()->ImmuneToPsionics)) { // +0xD35
		return ILLEGAL;
	}
	if (warhead != nullptr) {
		if (warhead->Psychedelic && techno != nullptr && techno->BunkerLinkedItem != nullptr) {
			return ILLEGAL;
		}
		if (warhead->IsLocomotor && target->WhatAmI() == AbstractType::Unit // +0x15B
			&& static_cast<UnitClass const *>(target)->IsDeployingOrUndeploying()) {
			return ILLEGAL;
		}
	}
	if (warhead != nullptr && warhead->IsLocomotor
		&& (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
		&& static_cast<TechnoClass *>(target)->GetTechnoType()->JumpJet) { // +0xD94
		ILocomotion * const locomotor = static_cast<FootClass *>(target)->Locomotor; // +0x674
		// The original raises a COM error (0x7DC720 with E_POINTER) for a
		// foot without a locomotor; here such a foot is not moving.
		if (locomotor != nullptr && locomotor->Is_Moving_Now()) { // ILocomotion slot 32
			return ILLEGAL;
		}
	}
	if (warhead != nullptr && warhead->IsLocomotor && target->WhatAmI() == AbstractType::Unit) {
		UnitClass const * const unit = static_cast<UnitClass const *>(target);
		if (unit->Type->IsSimpleDeployer && unit->CurrentMission == Mission::Unload) { // +0x6C4; +0xE13; +0xAC
			return ILLEGAL;
		}
	}
	if (warhead != nullptr && warhead->IsLocomotor && techno != nullptr && techno->GetTechnoType()->Organic) { // +0xD97
		return ILLEGAL;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.5's fix): a locomotor weapon not at a
		// vehicle in a tank bunker.
		if (Library::Delta6::In_Series() && warhead != nullptr && warhead->IsLocomotor && techno != nullptr
			&& techno->BunkerLinkedItem != nullptr && techno->WhatAmI() == AbstractType::Unit) {
			return ILLEGAL;
		}
	}
	if (InOpenToppedTransport) { // +0x82
		if (!weapon->FireInTransport) { // +0x143
			return ILLEGAL;
		}
		if (Transporter != nullptr && Transporter->IsBeingWarpedOut()) { // +0x11C; slot 117
			return ILLEGAL;
		}
		if (Transporter != nullptr && Transporter->Transporter != nullptr) {
			return ILLEGAL;
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta3 OpenTopped.AllowFiringIfDeactivated= (Phobos 0.3);
			// Delta6 OpenTopped.AllowFiringIfAttackedByLocomotor=,
			// OpenTopped.FireWhileMoving=, OpenTransport.FireWhileMoving= (Phobos 0.5).
			if (Library::Delta3::Transport_Holds_Fire(this) || Library::Delta6::Locomotor_Holds_Fire(this)
				|| Library::Delta6::Moving_Holds_Fire(this, weapon)) {
				return ILLEGAL;
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma7 (Ares 0.9, Type 2): not with a temporal device
			// lent to the Gunner= vehicle.
			if (Library::Gamma7::Temporal_Lent(this, weapon)) {
				return ILLEGAL;
			}
		}
	}
	if (techno != nullptr && warhead != nullptr && techno->IsBeingWarpedOut() && !warhead->Temporal) { // +0x15A
		return ILLEGAL;
	}
	if (weapon->Spawner) { // +0x131
		// LIBRARY Delta4 (Phobos 0.4): not in the air.
		if (IsAtBridgeHead() && !(Library::Points && Library::Delta4::Launches_In_Air(this))) { // 0x703B10
			return CANT;
		}
		if (IsParalyzed()) { // slot 224
			return CANT;
		}
		if (SpawnManager->CountAliveSpawns() == 0) { // +0x2D0; 0x6B7D30
			return REARM;
		}
	}
	// The warhead is not tested for null here (kept).
	if (weapon->Warhead->Temporal && techno != nullptr && techno->WhatAmI() == AbstractType::Aircraft
		&& techno->GetTechnoType()->Spawned) { // +0xD54
		return ILLEGAL;
	}
	// The other weapon may not be busy with a particle system or a wave.
	WeaponTypeClass const * const other = GetWeapon(weaponIndex == 0 ? 1 : 0)->WeaponType;
	if (other != nullptr) {
		if ((other->UseFireParticles && FireParticleSystem != nullptr) // +0x129; +0x304
			|| (other->IsRailgun && RailgunParticleSystem != nullptr) // +0x12D; +0x314
			|| (other->UseSparkParticles && SparkParticleSystem != nullptr) // +0x12A; +0x308
			|| (other->IsSonic && Wave != nullptr)) { // +0x130; +0x324
			return CANT;
		}
	}
	BulletTypeClass const * const projectile = weapon->Projectile; // +0xA0
	if (target->IsInAir() && !projectile->AA) { // slot 21; +0x2A4
		return LocomotorTarget == target ? REARM : ILLEGAL;
	}
	if ((target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
		&& static_cast<ObjectClass *>(target)->InWhichLayer() != Layer::Ground && !projectile->AA) { // slot 30
		return ILLEGAL;
	}
	bool landTest;
	if (techno == nullptr) {
		if (!target->IsInAir() && !projectile->AG) { // +0x2A5
			return ILLEGAL;
		}
		landTest = false;
		if (target->WhatAmI() == AbstractType::Cell) {
			LandType const land = static_cast<CellClass *>(target)->Land; // +0xEC
			landTest = land != LandType::Water && land != LandType::Beach;
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): LandTargeting=1 against a tree on
			// land, NavalTargeting=6 against water and a tree there.
			// LIBRARY Beta4 fixes 72, 77 (NPatch Extended): the same.
			if (Library::Delta4::Ground_Illegal(this, target) || Library::Beta4::Ground_Illegal(this, target)) {
				return ILLEGAL;
			}
		}
	} else {
		bool onWater = techno->GetCell()->Land == LandType::Water || techno->GetCell()->Land == LandType::Beach; // slot 111
		if (techno->IsInAir()) {
			onWater = false;
		}
		if (techno->OnBridge) { // +0x8C
			onWater = false;
		} else if (onWater && SelectNavalTargeting(target) == -1) { // slot 186
			return ILLEGAL;
		}
		landTest = target->IsOnFloor() && !onWater; // slot 20
	}
	if (landTest && GetTechnoType()->LandTargeting == 1) { // +0x604
		return ILLEGAL;
	}
	if (weapon->IsMagBeam && LocomotorTarget != nullptr) { // +0x15C
		if (LocomotorTarget != target && Wave != nullptr && target->WhatAmI() != AbstractType::Building) {
			return REARM;
		}
		if (LocomotorTarget == target && target->WhatAmI() != AbstractType::Building) {
			return REARM;
		}
	}
	// A vehicle's first weapon fires the first two shots of a burst on its
	// type's FiringSyncFrame (when both it and the vehicle's firing frame
	// are set); otherwise the rearm timer must have run out. (The
	// executable's `this != null` test is kept out; a negative burst index,
	// which would read the fields before the frames, never happens.)
	bool synced = false;
	if (weaponIndex == 0 && WhatAmI() == AbstractType::Unit) {
		int const shot = CurrentBurstIndex % weapon->Burst; // +0x3B8; +0x9C
		if (shot >= 0 && shot < 2) {
			UnitClass const * const unit = static_cast<UnitClass const *>(this);
			int const frame = unit->Type->FiringSyncFrame[shot]; // +0xE40
			if (frame != -1 && unit->CurrentFiringFrame != -1) { // +0x6C0
				if (unit->CurrentFiringFrame != frame) {
					return REARM;
				}
				synced = true;
			}
		}
	}
	if (!synced && RearmTimer.GetTimeLeft() != 0) { // +0x2EC
		return REARM;
	}
	if ((weapon->UseFireParticles && FireParticleSystem != nullptr)
		|| (weapon->IsRailgun && RailgunParticleSystem != nullptr)
		|| (weapon->UseSparkParticles && SparkParticleSystem != nullptr)
		|| (weapon->IsSonic && Wave != nullptr)) {
		return REARM;
	}
	// LIBRARY Gamma7 [Weapon] Ammo= (Ares 0.B): the rounds the weapon needs.
	if (Library::Points ? Library::Gamma7::Out_Of_Ammo(this, weapon) : Ammo == 0) { // +0x2FC
		return AMMO;
	}
	if (weapon->DecloakToFire && CloakState != 0 // +0x133; +0x220
		&& (WhatAmI() != AbstractType::Aircraft || CloakState == 2)) {
		return CLOAKED;
	}
	if (GetTechnoType()->HunterSeeker) { // +0xD27
		return RANGE;
	}
	// The executable's `this != null` test is kept out.
	if (weapon->Warhead->Parasite && (AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) { // +0x159
		FootClass * const victim = (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
			? static_cast<FootClass *>(target) : nullptr;
		if (!static_cast<FootClass const *>(this)->ParasiteImUsing->CanInfect(victim)) { // +0x69C; 0x62A8E0
			return ILLEGAL;
		}
	}
	bool const parasite = weapon->Warhead->Parasite;
	if (parasite && (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
		&& Unsorted::CurrentFrame < static_cast<FootClass const *>(target)->LastBeParasitedStartFrame) { // +0x698
		return ILLEGAL;
	}
	if (techno != nullptr) {
		if (parasite && techno->IsIronCurtained()) {
			return ILLEGAL;
		}
		WarheadTypeClass const * const head = weapon->Warhead;
		if (head->MindControl && !CaptureManager->CanCapture(techno)) { // +0x155; +0x2BC; 0x471C90
			return ILLEGAL;
		}
		if constexpr (Library::Points) {
			// LIBRARY Alpha8 [ArmorTypes] (1.10): EVerses= past the eleven.
			// LIBRARY Gamma1 Versus.<armor>.ForceFire= (Ares 0.1).
			// LIBRARY Delta2 shields (Phobos 0.2): the shield's armor.
			if (Library::Gamma1::In_Series()
					? !Library::Gamma1::Force_Fire(head, Library::Delta2::Armor_Of(techno, techno->GetTechnoType()->Armor, head))
					: Library::Alpha8::Verse(head, Library::Delta2::Armor_Of(techno, techno->GetTechnoType()->Armor, head)) == 0.0) {
				return ILLEGAL;
			}
		} else {
			if (head->Verses[techno->GetTechnoType()->Armor] == 0.0) { // +0xA0; +0x9C; 0x7E2800
				return ILLEGAL;
			}
		}
		if (head->BombDisarm && techno->AttachedBomb == nullptr) { // +0x16E; +0x38
			return ILLEGAL;
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 IvanBomb.Detachable= (Ares 0.1): no defusing a
			// bomb that cannot be taken off.
			if (head->BombDisarm && !Library::Gamma1::Bomb_Detachable(techno->AttachedBomb)) {
				return ILLEGAL;
			}
		}
		if (head->IvanBomb && techno->AttachedBomb != nullptr) { // +0x157
			return ILLEGAL;
		}
		if (techno->IsSinking) {
			return ILLEGAL;
		}
		if (OnBridge != techno->OnBridge) { // +0x8C
			// LIBRARY Delta4 (Phobos 0.4): not AA at a flier over the bridge.
			if (GetCell() != nullptr && (GetCell()->Flags & 0x100) != 0 && !IsInAir() // +0x140
				&& techno->GetCell() != nullptr && (techno->GetCell()->Flags & 0x100) != 0
				&& !(Library::Points && Library::Delta4::AA_Over_Bridge(projectile, techno))) {
				return ILLEGAL;
			}
			// A parasite reaches no more than two cell levels up or down.
			if (head->Parasite && std::abs(Location.Z - techno->Location.Z) > InitialValues::g_b0eb34 * 2) { // +0xA4; 0xB0EB34
				return ILLEGAL;
			}
		}
	}
	if (GetTechnoType()->Organic && IsParalyzed()) { // +0xD97; slot 224
		return ILLEGAL;
	}
	// LIBRARY Delta6 ExtraRange.*= (Phobos 0.5): in range with the bonuses
	// that hold now (chasing, moving, pre-firing).
	if (checkRange && !IsCloseEnough(target, weaponIndex) // slot 234
		&& !(Library::Points && Library::Delta6::Extra_Range_Reach(this, target, weaponIndex))) {
		return RANGE;
	}
	return OK;
}

#include "audio/vocclass.h"
#include "runtime/randomizer.h"

namespace {

// The gattling threshold of `stage`: the int at +0xCDC + 4 stage of the
// type (WeaponStage), +0xCF4 + 4 stage when elite (EliteStage). The
// executable reads it unchecked; within the run of fields from
// WeaponStages (+0xCD8) to RateDown (+0xD10) the same field is read here
// (stage -1 is WeaponStages, or WeaponStage[5] for the elite list), past
// that run 0.
int GattlingThreshold(TechnoTypeClass const * type, bool elite, int stage)
{
	int const run[15] = {type->WeaponStages, type->WeaponStage[0], type->WeaponStage[1], type->WeaponStage[2],
		type->WeaponStage[3], type->WeaponStage[4], type->WeaponStage[5], type->EliteStage[0], type->EliteStage[1],
		type->EliteStage[2], type->EliteStage[3], type->EliteStage[4], type->EliteStage[5], type->RateUp,
		type->RateDown};
	int const index = (elite ? 7 : 1) + stage;
	return index >= 0 && index < 15 ? run[index] : 0;
}

} // namespace

// gamemd 0x70DE70 TechnoClass::GattlingRateUp(int)
void TechnoClass::GattlingRateUp(int count)
{
	if constexpr (Library::Points) {
		// LIBRARY Delta6 RateDown.Delay=, .Reset= (Phobos 0.5).
		Library::Delta6::Rate_Up(this);
	}
	int const stages = GetTechnoType()->WeaponStages; // slot 33; +0xCD8
	auto const threshold = [this](int stage) {
		return GattlingThreshold(GetTechnoType(), Veterancy.IsElite(), stage); // +0x150; +0xCF4 / +0xCDC + 4 stage
	};
	int const before = GattlingValue; // +0x144
	if (before < threshold(stages - 1)) {
		GattlingValue += GetTechnoType()->RateUp * count; // +0xD0C
	}
	int stage = CurrentGattlingStage; // +0x140
	WeaponTypeClass * weapon = GetWeapon(stage * 2)->WeaponType; // slot 254
	UnusedGattlingSoundController.Stop(); // +0x4C0; 0x405D40
	IsUnusedGattlingSoundPlaying = false; // +0x4D4
	// Quirk kept: the value before this step decides the next stage.
	if (stage >= 0 && stage < stages - 1 && before >= threshold(stage)) {
		++stage;
		CurrentGattlingStage = stage; // (only a stage of 0 or more is stored)
		weapon = GetWeapon(stage * 2)->WeaponType;
		GattlingSoundController.Stop(); // +0x4A4
		IsGattlingSoundPlaying = false; // +0x4B8
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma3 Gattling.Cycle (0.3): the last stage completed,
		// the first again, the target kept.
		// LIBRARY Beta4 IsCyclicGattling= (NPExt 6): the same.
		if (stage > 0 && stage == stages - 1 && before >= threshold(stage)
			&& (Library::Gamma3::Gattling_Cycles(GetTechnoType()) || Library::Beta4::Cyclic_Gattling(GetTechnoType()))) {
			stage = 0;
			CurrentGattlingStage = 0;
			GattlingValue = 0;
			weapon = GetWeapon(0)->WeaponType;
			GattlingSoundController.Stop();
			IsGattlingSoundPlaying = false;
		}
	}
	// The original reads the weapon's sound list unchecked; without a
	// weapon type no sound starts here.
	if (!IsGattlingSoundPlaying && weapon != nullptr && weapon->Report.Count > 0) { // +0xCC
		GattlingSoundController.Stop();
		CoordStruct const where = Location; // +0x9C
		unsigned const pick = static_cast<unsigned>(Randomizer::Global.Random()) % static_cast<unsigned>(weapon->Report.Count); // 0x886B88, 0x65C780; div
		VocClass::PlayAt(weapon->Report.Items[pick], where, &GattlingSoundController); // +0xC0; 0x7509E0
		IsGattlingSoundPlaying = true;
	}
}

// gamemd 0x70E000 TechnoClass::GattlingRateDown(int)
void TechnoClass::GattlingRateDown(int count)
{
	GattlingSoundController.EndLooping(); // +0x4A4; 0x406060
	IsGattlingSoundPlaying = false;       // +0x4B8
	int rate = GetTechnoType()->RateDown; // slot 33; +0xD10
	if constexpr (Library::Points) {
		// LIBRARY Delta6 RateDown.Delay=, .Reset=, .Cover.* (Phobos 0.5).
		rate = Library::Delta6::Rate_Down(this, rate);
		if (rate == Library::Delta6::RateHold) {
			return; // the delay runs
		}
	}
	int const taken = rate * count;
	GattlingValue -= taken; // +0x144
	if (GattlingValue < 0 || taken == 0) {
		GattlingValue = 0;
	}
	int const value = GattlingValue;
	int stage = CurrentGattlingStage; // +0x140
	if (value == 0 && stage == 0) {
		if (IsUnusedGattlingSoundPlaying || IsGattlingSoundPlaying) { // +0x4D4
			GattlingSoundController.Stop();       // 0x405D40
			UnusedGattlingSoundController.Stop(); // +0x4C0
			IsUnusedGattlingSoundPlaying = false;
			IsGattlingSoundPlaying = false;
		}
		return;
	}
	GetWeapon(stage * 2); // slot 254; the answer is not used
	if (stage <= 0) {
		return;
	}
	int const below = GattlingThreshold(GetTechnoType(), Veterancy.IsElite(), stage - 1); // +0x150; +0xCF0 / +0xCD8 + 4 stage
	if (value < below) {
		--stage;
		CurrentGattlingStage = stage; // (only a stage of 0 or more is stored)
		GetWeapon(stage * 2);
		UnusedGattlingSoundController.Stop();
		IsUnusedGattlingSoundPlaying = false;
	}
}

// gamemd 0x6FD210 TechnoClass::CreateLaser(AbstractClass *, int, WeaponTypeClass *, CoordStruct const &)
LaserDrawClass * TechnoClass::CreateLaser(AbstractClass * target, int weaponIndex, WeaponTypeClass * weapon,
	CoordStruct const & coords)
{
	int const duration = weapon->LaserDuration; // +0x14E, sign-extended
	ColorStruct inner;
	ColorStruct outer{0, 0, 0};
	if (weapon->IsHouseColor) { // +0x14D
		ColorStruct const & house = Owner->LaserColor; // +0x21C; +0x56FC
		outer = ColorStruct{static_cast<unsigned char>(house.R >> 1), static_cast<unsigned char>(house.G >> 1),
			static_cast<unsigned char>(house.B >> 1)};
		inner = house;
	} else {
		inner = weapon->LaserInnerColor; // +0x120
		outer = weapon->LaserOuterColor; // +0x123
		if constexpr (Library::Points) {
			// LIBRARY Delta3 IsSingleColor= (Phobos 0.3): LaserInnerColor
			// alone, its glow at half as the house colour's.
			if (Library::Delta3::Single_Color(weapon)) {
				outer = ColorStruct{static_cast<unsigned char>(inner.R >> 1), static_cast<unsigned char>(inner.G >> 1),
					static_cast<unsigned char>(inner.B >> 1)};
			}
		}
	}
	int zAdjust = 0;
	CoordStruct source;
	if (coords.X == 0 && coords.Y == 0 && coords.Z == 0) { // 0xB0EA90
		CoordStruct flh;
		source = *GetFLH(&flh, weaponIndex, CoordStruct{0, 0, 0}); // slot 44
		if (WhatAmI() == AbstractType::Building) { // slot 11
			// How far above its drawn position the building's FLH shows.
			Point2D muzzle;
			TacticalClass::Instance->CoordsToScreen(&muzzle, &source); // 0x887324; 0x6D1F10
			CoordStruct drawn;
			Point2D base;
			TacticalClass::Instance->CoordsToScreen(&base, GetRenderCoords(&drawn)); // slot 43
			zAdjust = muzzle.Y - base.Y;
			if (zAdjust > 0) {
				zAdjust = 0;
			}
		}
	} else {
		source = coords;
	}
	CoordStruct buffer;
	CoordStruct const aim = (target != nullptr && (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0)
		? *static_cast<ObjectClass *>(target)->GetTargetCoords(&buffer) // slot 41
		: *target->GetCenterCoords(&buffer); // slot 22
	// operator new(0x5C) (0x7C8E17); the beam lists itself (0x54FE60).
	LaserDrawClass * const laser = new (std::nothrow) LaserDrawClass(source, aim, zAdjust, 1, inner, outer,
		weapon->LaserOuterSpread, duration, false, true, 1.0f, 0.0f); // +0x126
	if (laser != nullptr && (weapon->IsHouseColor || (Library::Points && Library::Delta3::Single_Color(weapon)))) {
		laser->IsHouseColor = true; // +0x20
	}
	return laser;
}
