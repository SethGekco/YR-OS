// TechnoClass::Update (wave 18b): one logic frame of a techno.
#include "techno/technoclass.h"

#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma10.h"
#include "library/gamma11.h"
#include "library/gamma2.h"
#include "library/gamma4.h"
#include "library/gamma5.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/gamma8.h"
#include "runtime/fixes.h"
#include "anim/animclass.h"
#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "bomb/bombclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/alpha6.h"
#include "library/beta4.h"
#include "library/library.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missionclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/randomizer.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "spawn/slavemanagerclass.h"
#include "spawn/spawnmanagerclass.h"
#include "tactical/tacticalclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

namespace {

// The animation stage's step (inlined): once its timer has run out and
// with a rate set, Value goes up by Step and the timer starts again with
// the rate; HasChanged says whether it stepped. The original's inlined
// timer start also writes a stack word it never set into the timer's
// clock word; Start leaves that word as it is.
void StepStage(StageClass & stage)
{
	if (stage.Timer.GetTimeLeft() == 0 && stage.Rate != 0) { // +0x100; +0x10C
		stage.HasChanged = true;       // +0xFC
		stage.Value += stage.Step;     // +0xF8, +0x110
		stage.Timer.Start(stage.Rate); // 0xA8ED84
	} else {
		stage.HasChanged = false;
	}
}

// The cell of `coords` (each lepton coordinate over 256, toward zero).
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

// The damage smoke goes once the object is healthy again (above
// ConditionYellow, as the x87 compare tests it: C0 and C3 clear) or deep
// under the ground; the pointer is not cleared here.
void EndDamageSmoke(TechnoClass & techno)
{
	if ((techno.GetHealthPercentage() > RulesClass::Instance->ConditionYellow || techno.GetHeight() < -10) // 0x5F5C60; +0x1700; slot 114
		&& techno.DamageParticleSystem != nullptr) { // +0x310
		techno.DamageParticleSystem->UnInit(); // slot 62
	}
}

bool IsFoot(TechnoClass const & techno)
{
	return (techno.AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0; // +0x14, bit 2
}

} // namespace

// gamemd 0x6F9E50 TechnoClass::Update()
void TechnoClass::Update()
{
	if (IsMouseHovering) { // +0x431
		IsMouseHovering = false;
	}
	if (GetTechnoType()->IsGattling) { // slot 33; +0xCD5
		CoordStruct const where = Location; // +0x9C
		VocClass::UpdateAt(where, &GattlingSoundController); // 0x750D40; +0x4A4
	}
	UpdateIronCurtainTint(); // 0x70E5A0
	UpdateAirstrikeTint();   // 0x70E920
	if constexpr (Library::Points) {
		// LIBRARY Delta6 NoRearm.*=, NoReload.*= (Phobos 0.5).
		Library::Delta6::Hold_Timers(this);
		// LIBRARY Delta6 RecountBurst= (Phobos 0.5).
		Library::Delta6::Burst_Idle(this);
		// LIBRARY Delta6 ExtraThreatCoefficient.DistanceToLastTarget=.
		Library::Delta6::Note_Last_Target(this);
		// LIBRARY Gamma4 AttachEffect (Ares 0.4): the effects' frame.
		Library::Gamma4::Update_Effects(this);
		// LIBRARY Delta4 attached effects (Phobos 0.4).
		Library::Delta4::Update_Attached(this);
		// LIBRARY Gamma5 TiberiumHealEnabled= (Ares 0.5): healing on ore.
		Library::Gamma5::Tiberium_Heal(this);
		// LIBRARY Delta2 shields (Phobos 0.2): healing, respawn, the idle animation.
		Library::Delta2::Update_Shield(this);
		// LIBRARY Delta2 RadApplicationDelay.Building= (Phobos 0.2).
		if (Library::Delta2::Irradiate_Building(this) && !IsAlive) {
			return;
		}
		// LIBRARY Delta2 MindControlRangeLimit=, Spawner.LimitRange=,
		// Promote.IncludeSpawns=, Powered.KillSpawns= (Phobos 0.2).
		Library::Delta2::Update_Controls(this);
		// LIBRARY Delta2 Interceptor= (Phobos 0.2).
		Library::Delta2::Update_Interceptor(this);
		// LIBRARY Delta3 PassengerDeletion=, Passengers.SyncOwner.RevertOnExit=,
		// AutoFire=, AutoDeath= (Phobos 0.3).
		if (Library::Delta3::Update_Techno(this) && !IsAlive) {
			return;
		}
		// LIBRARY Delta4 Ammo.AutoDeployMinimumAmount=,
		// .AutoDeployMaximumAmount= (Phobos 0.4).
		Library::Delta4::Auto_Deploy(this);
		// LIBRARY Delta4 ReloadInTransport= (Phobos 0.4).
		Library::Delta4::Reload_Passengers(this);
	}

	// The queued voice: played once nothing plays on its controller; a
	// voice that is still the one playing is dropped.
	if (static_cast<int>(QueuedVoiceIndex) != -1) { // +0x4F0
		if (QueuedVoiceSoundController.GetEvent() == nullptr) { // +0x4DC; 0x406130
			unknown_4F4 = QueuedVoiceIndex; // +0x4F4
			VocClass::PlayGlobal(static_cast<int>(QueuedVoiceIndex), 0x2000, 1.0f, &QueuedVoiceSoundController); // 0x750920
			QueuedVoiceIndex = static_cast<unsigned>(-1);
		} else if (unknown_4F4 == QueuedVoiceIndex) {
			QueuedVoiceIndex = static_cast<unsigned>(-1);
		}
	}

	if (Berzerk) { // +0x298
		if (--BerzerkDurationLeft <= 0) { // +0x29C
			Berzerk = false;
			BerzerkDurationLeft = 0;
			SetTarget(nullptr); // slot 242
			QueueMission(Owner->IsHumanPlayer ? Mission::Guard : Mission::Hunt, false); // slot 122; +0x21C, +0x1EC
		}
	}

	// The estimated health never stays above the real one and creeps up
	// to it every fourth frame (one point a frame while bit 2 of the frame
	// is set). Quirk kept: a value below -30 is first raised to -30.
	if (EstimatedHealth > Health) { // +0x70; +0x6C
		EstimatedHealth = Health;
	}
	if ((Unsorted::CurrentFrame & 4) != 0 && EstimatedHealth < Health) { // 0xA8ED84
		if (EstimatedHealth + 30 < 0) {
			EstimatedHealth = -30;
		}
		++EstimatedHealth;
	}

	// The turret's rotation sound. YRpp's names read backwards here:
	// IsTurretRotateSoundPlaying (+0x49C) is set while the turret is still
	// and the loop ended, and cleared when the sound starts again.
	if (GetTechnoType()->Turret) { // +0xCA1
		if (TurretIsRotating != 0) { // +0x4A0
			if (IsTurretRotateSoundPlaying != 0) {
				TurretRotateSoundController.Stop(); // +0x488; 0x405D40
				CoordStruct const where = Location;
				VocClass::PlayAt(GetTechnoType()->TurretRotateSound, where, &TurretRotateSoundController); // +0x560; 0x7509E0
				IsTurretRotateSoundPlaying = 0;
			}
		} else {
			TurretRotateSoundController.EndLooping(); // 0x406060
			IsTurretRotateSoundPlaying = 1;
		}
		CoordStruct const where = Location;
		VocClass::UpdateAt(where, &TurretRotateSoundController);
	}

	// A promotion: elite flashes (and both ranks are announced to the
	// player whose unit it is); the rank is remembered.
	{
		int const ranking = CurrentRanking; // +0x13C
		if (ranking != Veterancy.GetRemainingLevel()) { // +0x150; 0x750030
			if (ranking != -1) {
				// LIBRARY Gamma8 Promote.*=, EVA.*Promoted= (Ares 0.C).
				if (Veterancy.GetRemainingLevel() == 0) { // elite
					if (Owner->IsControlledByCurrentPlayer()) { // 0x50B6F0
						CoordStruct const where = Location;
						VocClass::PlayAt(Library::Points
							? Library::Gamma8::Promote_Sound(this, true, RulesClass::Instance->UpgradeEliteSound)
							: RulesClass::Instance->UpgradeEliteSound, where, nullptr); // +0x22C
						VoxClass::Play(Library::Points ? Library::Gamma8::Promote_Eva(this, true, "EVA_UnitPromoted")
							: "EVA_UnitPromoted", -1, -1); // 0x843138; 0x752700
					}
					Flashing.DurationRemaining = Library::Points // +0xF0
						? Library::Gamma8::Promote_Flash(this, true, RulesClass::Instance->EliteFlashTimer)
						: RulesClass::Instance->EliteFlashTimer; // +0xBE8
				} else if (Veterancy.GetRemainingLevel() == 1 && Owner->IsControlledByCurrentPlayer()) { // veteran
					CoordStruct const where = Location;
					VocClass::PlayAt(Library::Points
						? Library::Gamma8::Promote_Sound(this, false, RulesClass::Instance->UpgradeVeteranSound)
						: RulesClass::Instance->UpgradeVeteranSound, where, nullptr); // +0x228
					VoxClass::Play(Library::Points ? Library::Gamma8::Promote_Eva(this, false, "EVA_UnitPromoted")
						: "EVA_UnitPromoted", -1, -1);
				}
				if constexpr (Library::Points) {
					// LIBRARY Gamma8 VeteranFlashTimer=, Promote.VeteranFlash=
					// (Ares 0.C): a new veteran flashes too, any owner's.
					if (Veterancy.GetRemainingLevel() == 1) {
						int const flash = Library::Gamma8::Promote_Flash(this, false, 0);
						if (flash > 0) {
							Flashing.DurationRemaining = flash;
						}
					}
				}
			}
			if constexpr (Library::Points) {
				// LIBRARY Delta4 Promote.VeteranAnimation=, .EliteAnimation=
				// (Phobos 0.4).
				Library::Delta4::Promote_Anim(this, ranking, Veterancy.GetRemainingLevel());
				// LIBRARY Alpha6 UseNewUpgradeSystem, NextStage (1.08 SE):
				// the promoted object takes its next stage's type.
				Library::Alpha6::Promoted(this, ranking, Veterancy.GetRemainingLevel());
				// LIBRARY Gamma11 Promote.VeteranType=, .EliteType= (Ares 2.0).
				Library::Gamma11::Promoted(this, ranking, Veterancy.GetRemainingLevel());
				// LIBRARY Gamma10 Promote.IncludePassengers= (Ares 0.E).
				Library::Gamma10::Promote_Passengers(this);
			}
			CurrentRanking = Veterancy.GetRemainingLevel();
		}
	}

	// Money drained from this (a refinery: ResourceDestination) every
	// DrainMoneyFrameDelay frames: DrainMoneyAmount or what the owner has,
	// whichever is less, from the owner to the drainer's owner.
	// LIBRARY Delta6 DrainMoneyFrameDelay=, DrainMoneyAmount= per drainer
	// type and DrainMoneyDisplay= (Phobos 0.5).
	if (DrainingMe != nullptr && GetTechnoType()->ResourceDestination // +0x1D0; +0x5ED
		&& Unsorted::CurrentFrame
				% (Library::Points ? Library::Delta6::Drain_Delay(DrainingMe, RulesClass::Instance->DrainMoneyFrameDelay)
								   : RulesClass::Instance->DrainMoneyFrameDelay)
			== 0) { // +0x314
		int amount = Library::Points ? Library::Delta6::Drain_Amount(DrainingMe, RulesClass::Instance->DrainMoneyAmount)
									 : RulesClass::Instance->DrainMoneyAmount; // +0x318
		if (Owner->Available_Money() < amount) { // IHouse slot 6 (+0x24 interface)
			amount = Owner->Available_Money();
		}
		Owner->TakeMoney(amount); // 0x4F9790
		DrainingMe->Owner->GiveMoney(amount); // 0x4F9950
		if (Library::Points) {
			Library::Delta6::Drained(DrainingMe, this, amount);
		}
	}
	// A drain on an ally's object stops: its animation goes, the drained
	// object forgets this and its owner rechecks power.
	if (DrainTarget != nullptr && DrainTarget->Owner->IsAlliedWith(this)) { // +0x1CC; 0x4F9A90
		if (DrainAnim != nullptr) { // +0x1D4
			DrainAnim->UnInit(); // slot 62
			DrainAnim = nullptr;
		}
		if (DrainTarget != nullptr) {
			DrainTarget->DrainingMe = nullptr;
			if (HouseClass * const house = DrainTarget->Owner; house != nullptr) {
				house->RecheckPower = true; // +0x5778
			}
			DrainTarget = nullptr;
		}
	}

	if (IsVoxel()) { // slot 166
		vt_entry_41C(); // slot 263, the tilt (it can sink the object)
		if (!IsAlive) { // +0x90
			return;
		}
	}

	// Under a building the object shows the behind mark; otherwise its
	// behind animation goes.
	{
		CoordStruct coords;
		CellClass * const cell = MapClass::Instance.GetCellAt(CellOf(*GetCoords(&coords))); // slot 18; 0x87F7E8, 0x5657A0
		if (GetTechnoType()->CanBeHidden && cell->IsCoveredByBuilding() // +0x724; 0x487E00
			&& WhatAmI() != AbstractType::Aircraft
			// LIBRARY Gamma7 (Ares 0.A): none for an open-topped passenger.
			&& (Library::Points ? !Library::Gamma7::No_Behind_Mark(this) : true)) {
			// The executable passes two stack places it never set (stale
			// coordinates, read only when [General] Behind names no
			// animation): left uninitialized here.
			Point2D at;
			RectangleStruct bounds;
			if constexpr (Fixes::Enabled) {
				// FIX BehindMarkStaleCoords: the executable hands
				// DrawBehindMark a point and a rectangle it never set,
				// stack garbage C++ cannot reproduce (the default leaves
				// them uninitialized); this passes a zero point and
				// rectangle.
				at = Point2D{0, 0};
				bounds = RectangleStruct{0, 0, 0, 0};
			}
			DrawBehindMark(&at, &bounds); // 0x70F1D0
		} else if (BehindAnim != nullptr) { // +0x12C
			if (WhatAmI() != AbstractType::Building) {
				GetTechnoType(); // called, the answer dropped
			}
			BehindAnim->UnInit();
			BehindAnim = nullptr;
		}
	}

	// A computer's (or a mind-controlled passenger's controller's) target
	// it can overpower is given up unless an engineer or an occupier goes
	// for a building, an electric warhead for an overpowerable one, or the
	// object is berzerk (or, from Delta 4, AttackFriendlies=).
	{
		bool viaController = false;
		HouseClass * controller = nullptr;
		bool human;
		if (Transporter != nullptr && Transporter->GetTechnoType()->OpenTopped // +0x11C; +0x5E4
			&& Transporter->MindControlledBy != nullptr) { // +0x2C0
			controller = Transporter->MindControlledBy->Owner;
			viaController = true;
			human = controller->IsControlledByHuman(); // 0x50B730
		} else {
			human = Owner->IsControlledByHuman();
		}
		if (!human && Target != nullptr) { // +0x2B4
			// The target is handed on as it is (CanOverpower reads it as
			// an object).
			ObjectClass const * const target = static_cast<ObjectClass const *>(Target);
			bool const overpower = viaController ? controller->CanOverpower(target) : Owner->CanOverpower(target); // 0x4F9AF0
			if (overpower) {
				bool const infantry = WhatAmI() == AbstractType::Infantry;
				bool const building = Target->WhatAmI() == AbstractType::Building;
				bool const occupier = infantry && building
					&& static_cast<BuildingClass *>(Target)->CanBeOccupiedBy(static_cast<InfantryClass *>(this)); // 0x457CE0
				bool const engineer = infantry && static_cast<InfantryClass *>(this)->Type->Engineer; // +0x6C0; +0xEC3
				WeaponStruct * const weapon = GetWeapon(1); // slot 254
				bool const electric = weapon->WeaponType != nullptr
					&& GetWeapon(1)->WeaponType->Warhead->ElectricAssault // +0xAC; +0x158
					&& building && static_cast<BuildingClass *>(Target)->Type->Overpowerable; // +0x520; +0x1575
				// LIBRARY Delta4 (Phobos 0.4): AttackFriendlies= keeps it.
				if (!engineer && !electric && !occupier && !Berzerk
					&& !(Library::Points && Library::Delta4::Friendly_Kept(this))) {
					SetTarget(nullptr);
				}
			}
		}
	}

	// Every sixteenth frame a target the weapon can never fire at (fire
	// error 5, illegal, or 6, cannot) is dropped, unless capturing or
	// sabotaging.
	if (Target != nullptr && Unsorted::CurrentFrame % 16 == 0 && CurrentMission != Mission::Capture
		&& CurrentMission != Mission::Sabotage) { // +0xAC
		int const weaponIndex = SelectWeapon(Target); // slot 185
		int const error = GetFireErrorWithoutRange(Target, weaponIndex); // slot 239
		if (error == 5 || error == 6) {
			SetTarget(nullptr);
		}
	}

	if (GetTechnoType()->TurretRecoil) { // +0xCA2
		TurretRecoil.Update(); // +0x3D8; 0x70ED10
		BarrelRecoil.Update(); // +0x3F8
	}

	// A charge turret shows how far the rearm has come: TurretCount times
	// the rearm time left over ChargeTurretDelay, held to the turrets.
	if (GetTechnoType()->IsChargeTurret && GetTechnoType()->HasMultipleTurrets() // +0x810; 0x717880
		&& !GetTechnoType()->IsGattling) {
		int turret = 0;
		if (ChargeTurretDelay > 0) { // +0x2F8
			int const left = RearmTimer.GetTimeLeft(); // +0x2EC, inlined
			turret = GetTechnoType()->TurretCount * left / ChargeTurretDelay; // +0x808
			if (turret >= GetTechnoType()->TurretCount) {
				turret = GetTechnoType()->TurretCount - 1;
			} else if (turret < 0) {
				turret = 0;
			}
		}
		CurrentTurretNumber = turret; // +0x124
		if constexpr (Library::Points) {
			// LIBRARY Delta4 ChargeTurret.Delays= (Phobos 0.4): over the
			// shot's own delay.
			CurrentTurretNumber = Library::Delta4::Charge_Turret(this, CurrentTurretNumber);
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 PassengerTurret= (Ares 0.2).
		Library::Gamma2::Passenger_Turret(this);
	}

	if (UnloadTimer.IsTimerFinished()) { // +0x350; 0x4A5150
		UnloadTimer.SetToDone(); // 0x4A5360
	}
	if (unknown_bool_41E != 0) { // +0x41E
		--unknown_bool_41E;
	}

	// A target found anew is dropped at once in the missions that do not
	// fight.
	if (Target != nullptr && (ShouldLoseTargetNow & 0xFFu) != 0) { // +0x50C, a byte
		switch (CurrentMission) {
		case Mission::Sleep:
		case Mission::Enter:
		case Mission::Stop:
		case Mission::Ambush:
		case Mission::Unload:
		case Mission::Construction:
		case Mission::Selling:
		case Mission::Repair:
		case Mission::Missile:
		case Mission::Harmless:
		case Mission::Wait:
		case Mission::Open:
			SetTarget(nullptr);
			break;
		default:
			break;
		}
	}

	++MissionAccumulateTime; // +0xC4
	MissionClass::Update(); // 0x5B3060

	// When the targeting timer has run out: an attack-move goes on; a
	// moving, harvesting or guarding object that should look for a target
	// scans, and a new target found sets ShouldLoseTargetNow.
	if (TargetingTimer.GetTimeLeft() == 0) { // +0x180, inlined
		if (MegaMissionIsAttackMove()) { // slot 305
			UpdateAttackMove(); // slot 307
		} else if ((CurrentMission == Mission::Move || CurrentMission == Mission::Harvest
					   || CurrentMission == Mission::Guard)
			&& ShouldLookForTarget()) { // 0x709290
			unknown_4FC = static_cast<unsigned>(Unsorted::CurrentFrame); // +0x4FC
			AbstractClass * const before = Target;
			CoordStruct coords;
			if (TargetAndEstimateDamage(GetCoords(&coords), 1) && Target != before) { // slot 231
				ShouldLoseTargetNow = (ShouldLoseTargetNow & ~0xFFu) | 1u; // +0x50C, a byte
			}
		}
	}

	if (AttachedBomb != nullptr && !InLimbo && AttachedBomb->TimeToExplode()) { // +0x38; +0x81; 0x438A70
		AttachedBomb->Detonate(); // 0x438720
	}
	if (SlaveManager != nullptr) { // +0x2D8
		SlaveManager->Update(); // slot 23
	}
	if (CaptureManager != nullptr) { // +0x2BC
		CaptureManager->HandleOverload(); // 0x471A50
	}
	if (!IsAlive) {
		return;
	}

	if (ShouldSelfHealOneStep()) { // slot 165
		if constexpr (Library::Points) {
			// LIBRARY Gamma7 SelfHealing.Max=, .Amount= (Ares 0.B).
			int const before = Health;
			Health = Library::Gamma7::Self_Healed(this, Health + 1);
			// LIBRARY Delta3 (Phobos 0.3): a building healthy again leaves
			// its damaged animations.
			Library::Delta3::After_Self_Heal(this, before);
		} else {
			++Health;
		}
		EndDamageSmoke(*this);
	}

	// The house's self-healing: vehicles every SelfHealUnitFrames with a
	// unit-healing building, infantry (and organic vehicles) every
	// SelfHealInfantryFrames with an infantry-healing one, each by the
	// house's step held to what is missing. Nothing for a full or a dead
	// object. LIBRARY Delta3 (Phobos 0.3): SelfHealGainType= and the caps
	// in its place.
	if (!(Library::Points && Library::Delta3::Self_Heal(this))) {
		int const health = Health;
		bool const full = health >= GetTechnoType()->Strength || health == 0; // +0xA0
		AbstractType const kind = WhatAmI();
		// LIBRARY Beta4 fix 32 (NPatch Extended): aircraft as vehicles.
		if ((kind == AbstractType::Unit || (Library::Points && Library::Beta4::Aircraft_Self_Heals(this)))
			&& !GetTechnoType()->Organic && !full) { // +0xD97
			if (Unsorted::CurrentFrame % RulesClass::Instance->SelfHealUnitFrames == 0 // +0x38
				&& Owner->HasUnitsSelfHeal()) { // 0x50D9D0
				int const missing = GetTechnoType()->Strength - Health;
				int const step = Owner->GetUnitSelfHealStep() < missing ? Owner->GetUnitSelfHealStep() // 0x50D9F0
																		: GetTechnoType()->Strength - Health;
				Health += step;
				EndDamageSmoke(*this);
			}
		} else if ((WhatAmI() == AbstractType::Infantry
					   || (WhatAmI() == AbstractType::Unit && GetTechnoType()->Organic))
			&& !full) {
			if (Unsorted::CurrentFrame % RulesClass::Instance->SelfHealInfantryFrames == 0 // +0x30
				&& Owner->HasInfantrySelfHeal()) { // 0x50D9C0
				int const missing = GetTechnoType()->Strength - Health;
				int const step = Owner->GetInfSelfHealStep() < missing ? Owner->GetInfSelfHealStep() // 0x50D9E0
																	   : GetTechnoType()->Strength - Health;
				Health += step;
			}
		}
	}

	UpdateCloak(false); // slot 260
	if (SpawnManager != nullptr) { // +0x2D0
		SpawnManager->Update(); // slot 23
	}
	// Sensing: an uncloaked object in its owner's cloaking field, or a
	// cloaked one out of it, is sensed (slot 264).
	if (CloakState == 0) { // +0x220
		CoordStruct coords;
		CoordStruct const * const at = GetCoords(&coords);
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{at->X, at->Y}); // 0x565730
		if (cell->CloakGen_InclHouse(static_cast<unsigned>(Owner->ArrayIndex))) { // +0x30; 0x4870B0
			Sensed();
		}
	}
	if (CloakState == 2) {
		CoordStruct coords;
		CoordStruct const * const at = GetCoords(&coords);
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{at->X, at->Y});
		if (!cell->CloakGen_InclHouse(static_cast<unsigned>(Owner->ArrayIndex))) {
			Sensed();
		}
	}

	// Targets a computer in a campaign, or a human in a multiplayer game,
	// cannot hurt and cannot overpower are given up.
	int const campaign = static_cast<int>(GameMode::Campaign);
	if (SessionClass::Instance.GameMode == campaign && !Owner->IsControlledByCurrentPlayer() && Target != nullptr // 0xA8B238
		&& !Owner->CanOverpower(static_cast<ObjectClass const *>(Target)) && CombatDamage(-1) < 0) { // 0x6F3970
		SetTarget(nullptr);
	}
	if (Target != nullptr && SessionClass::Instance.GameMode != campaign && Owner->IsHumanPlayer && CombatDamage(-1) < 0
		&& !Owner->CanOverpower(static_cast<ObjectClass const *>(Target))) {
		SetTarget(nullptr);
	}
	// A vehicle that cannot hurt an aircraft gives it up once it is in the
	// air or on a building's cell (a helipad).
	if (Target != nullptr && Target->WhatAmI() == AbstractType::Aircraft) {
		ObjectClass * const aircraft = static_cast<ObjectClass *>(Target);
		if (WhatAmI() == AbstractType::Unit && CombatDamage(-1) < 0) {
			bool drop = aircraft->GetHeight() > 0; // slot 114
			if (!drop) {
				CoordStruct const where = aircraft->Location; // +0x9C
				CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y});
				// LIBRARY Beta4 fix 36 (NPatch Extended): kept on a pad.
				drop = cell->GetBuilding() != nullptr && !(Library::Points && Library::Beta4::Repairs_On_Pads()); // 0x47C520
			}
			if (drop) {
				SetTarget(nullptr);
			}
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Beta4 fix 30 (NPatch Extended): C4 and airstrikes leave a
		// building that is now friendly.
		if (Library::Beta4::Friendly_Target_Dropped(this)) {
			SetTarget(nullptr);
		}
	}

	// A target out of reach (another zone, or the object rides in an
	// open-topped transport) is approached by a foot without a
	// destination; one that still has none and is not close enough for
	// its weapon gives the target up. Not for aircraft or team members.
	if (WhatAmI() != AbstractType::Aircraft && Target != nullptr && !BelongsToATeam()) { // slot 164
		FootClass * foot = nullptr;
		bool goOn = true;
		if (IsFoot(*this)) {
			foot = static_cast<FootClass *>(this);
			if (foot->Destination != nullptr) { // +0x5A4
				goOn = false;
			}
		}
		if (goOn && (!IsInSameZoneAs(Target) || InOpenToppedTransport)) { // slot 177; +0x82
			if (IsFoot(*this)) {
				foot->ApproachTarget(false); // slot 335
			}
			if (foot == nullptr || foot->Destination == nullptr) {
				int const weaponIndex = SelectWeapon(Target);
				if (!IsCloseEnough(Target, weaponIndex)) { // slot 234
					SetTarget(nullptr);
				}
			}
		}
	}

	if (WhatAmI() != AbstractType::Building) {
		StepStage(Animation); // +0xF8
	}

	// Flashing: a redraw while it runs; a building whose flash turned
	// changes the light it casts and has its picture redrawn.
	{
		int const before = Flashing.DurationRemaining; // +0xF0
		bool const lit = (before & 2) == 2;
		if (Flashing.Update()) { // 0x4CC770
			Mark(MarkType::Change); // slot 73
		}
		if (before != 0 && before != Flashing.DurationRemaining && WhatAmI() == AbstractType::Building
			&& ((Flashing.DurationRemaining & 2) == 2) != lit) {
			RectangleStruct dimensions;
			TacticalClass::Instance->RegisterDirtyArea(*GetRenderDimensions(&dimensions), false); // slot 75; 0x887324, 0x6D2790
			static_cast<BuildingClass *>(this)->UpdateAnimLighting(); // 0x452000
		}
	}

	// Damage sparks: a damaged object above ground (below ConditionYellow:
	// C0 set) without sparks may start a system of one of its type's
	// damage systems that behaves like sparks (BehavesLike 3), with the
	// red or yellow sparking probability.
	{
		TechnoTypeClass * const type = GetTechnoType();
		// LIBRARY Gamma6 DamageSparks= (Ares 0.7).
		if ((Library::Points ? Library::Gamma6::Damage_Sparks(type) : type->DamageSparks) // +0xC8F
			&& GetHealthPercentage() < RulesClass::Instance->ConditionYellow
			&& GetHeight() > -10) {
			// A local list (vtable 0x7E4444, growing by 10), AddItem
			// inlined.
			DynamicVectorClass<ParticleSystemTypeClass *> sparks;
			for (int i = 0; i < type->DamageParticleSystems.Count; ++i) { // +0x788
				ParticleSystemTypeClass * const system = type->DamageParticleSystems.Items[i]; // +0x77C
				if (system->BehavesLike == 3) { // +0x2B4
					sparks.AddItem(system);
				}
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma6 DamageSparksParticleSystems= (Ares 0.7):
				// the list given, whatever its systems behave like.
				int const own = Library::Gamma6::Damage_System_Count(type, true);
				if (own >= 0) {
					sparks.Clear();
					for (int i = 0; i < own; ++i) {
						sparks.AddItem(Library::Gamma6::Damage_System(type, true, i));
					}
				}
			}
			if (SparkParticleSystem == nullptr && sparks.Count > 0) { // +0x308
				double const probability = GetHealthPercentage() < RulesClass::Instance->ConditionRed // +0x1708
					? RulesClass::Instance->ConditionRedSparkingProbability     // +0x558
					: RulesClass::Instance->ConditionYellowSparkingProbability; // +0x560
				// The draw scaled by 1 / 0x7FFFFFFE (the double at
				// 0x7E3570), chopped, against the probability (C0: below).
				int const drawn = ScenarioClass::Instance->Random.RandomRanged(0, 0x7FFFFFFE); // 0xA8B230, +0x218
				if (FPU::Chop_Multiply(static_cast<double>(drawn), 0x1.0000000400000p-31) < probability) {
					CoordStruct offset;
					CoordStruct const & shift = *(type->GetParticleSysOffset(&offset), &offset); // 0x7178C0
					CoordStruct coords;
					CoordStruct const & center = *GetCoords(&coords);
					CoordStruct const at{shift.X + center.X, shift.Y + center.Y, shift.Z + center.Z};
					int const pick = ScenarioClass::Instance->Random.RandomRanged(0, sparks.Count - 1);
					// operator new(0x100) then the constructor (0x62DC50);
					// a failed allocation leaves null.
					SparkParticleSystem = GameNew<ParticleSystemClass>(sparks.Items[pick], at, nullptr, this,
						CoordStruct{0, 0, 0}, nullptr); // 0xB0EA90
				}
			}
		}
	}

	RadarTrackingUpdate(false); // slot 296
	if constexpr (Library::Points) {
		// LIBRARY Beta4 fix 64 (NPatch Extended): no ring while cloaked.
		Library::Beta4::Ring_Cloak(this);
	}

	// EMP running out: a building switches back on (an invisible one
	// stays as it is) and a radar has its owner recheck radar, which ends
	// the frame; a foot powers its locomotor on and its EMP sparkles stop
	// repeating.
	if (static_cast<int>(EMPLockRemaining) > 0) { // +0x504
		if (--EMPLockRemaining == 0) {
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 EMP (Ares 0.2): a power plant's power
				// comes back.
				Library::Gamma2::Emp_Changed(this);
				// LIBRARY Beta4 DeactivateSound= (NPatch Extended).
				Library::Beta4::Emp_Ended(this);
			}
			if (WhatAmI() == AbstractType::Building) {
				BuildingClass * const building = static_cast<BuildingClass *>(this);
				if (!building->Type->InvisibleInGame) { // +0x520; +0x1701
					building->EnableStuff(); // 0x452410
					if (building->Type->Radar) { // +0x16A4
						Owner->RecheckRadar = true; // +0x5779
						return;
					}
				}
			} else if (IsFoot(*this)) {
				FootClass * const foot = static_cast<FootClass *>(this);
				// LIBRARY Beta4 #172 (NPatch Extended): not a deactivated
				// Robot Tank.
				if (foot->Locomotor != nullptr && !(Library::Points && Library::Beta4::Emp_Keeps_Off(this))) { // +0x674
					// The smart pointer's null check (_com_issue_error
					// E_POINTER) cannot fire after the test above.
					foot->Locomotor->Power_On(); // ILocomotion slot 22
				}
				for (int i = 0; i < AnimClass::Array.Count; ++i) { // 0xA8E9B8
					AnimClass * const anim = AnimClass::Array.Items[i]; // 0xA8E9AC
					if (anim != nullptr && anim->OwnerObject == this // +0xCC
						&& anim->Type == RulesClass::Instance->EMPulseSparkles) { // +0xC8; +0x17F4
						anim->RemainingIterations = 0; // +0x195
					}
				}
				if constexpr (Library::Points) {
					// LIBRARY Gamma11 [CombatDamage] EMPAIRecoverMission=
					// (Ares 2.0).
					Library::Gamma11::Emp_Recovered(foot);
				}
			}
		}
	}
}
