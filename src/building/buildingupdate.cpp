// BuildingClass: one logic frame (wave 18, lower range): Update (slot 23)
// and the two parts of it with bodies of their own, the AI's repairs and
// sales and the factory the building runs.

#include "building/buildingclass.h"

#include "airstrike/airstrikeclass.h"
#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "factory/factoryclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/alpha2.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/gamma5.h"
#include "library/gamma7.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "particle/particlesystemclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "temporal/temporalclass.h"
#include "types/technotypeclass.h"

#include <cstring>

namespace {

// `minutes` times `framesPerMinute` under the game's chopping x87, then
// _ftol (0x7C5F00).
int Frames(double minutes, double framesPerMinute)
{
	return FPU::Ftol(FPU::Chop_Multiply(minutes, framesPerMinute));
}

// A timer started now on `frames` (the inline copy: StartTime and
// TimeLeft; the executable also stores an uninitialised stack word into
// the Clock field, which nothing reads, so it is left as it was).
void Restart(CDTimerClass & timer, int frames)
{
	timer.StartTime = Unsorted::CurrentFrame; // 0xA8ED84
	timer.TimeLeft = frames;
}

// The health fraction at or below `limit`: fcomp with C0 | C3 (below,
// equal or unordered).
bool AtOrBelow(ObjectClass const * object, double limit)
{
	return !(object->GetHealthPercentage() > limit); // 0x5F5C60
}

// The animation a slot plays for the damaged or the plain picture.
char const * SlotPicture(BuildingTypeClass const * type, int slot, bool damaged)
{
	BuildingTypeClass::BuildingAnimData const & data = type->BuildingAnim[slot]; // +0xF4C + slot * 0x44
	return damaged ? data.Damaged : data.Anim; // +0x10 / +0x00
}

// The gattling threshold of `stage` (1 or more) for its veterancy: the
// type's WeaponStage (or EliteStage) entry `stage - 1`, read in the
// executable as +0xCD8 (+0xCF0) + 4 * stage, a stage past the six entries
// reading the type's next fields there. (Defined after Update, the
// function its fix is listed under.)
int StageThreshold(TechnoTypeClass const * type, bool elite, int stage);

} // namespace

// gamemd 0x450630 BuildingClass::UpdateRepairs() (?)
void BuildingClass::UpdateRepairs()
{
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	if (Owner->IQLevel2 >= rules->IQRepairSell // +0x21C, +0x24C; +0x1444
		&& GetCurrentMission() != Mission::Construction // slot 97
		&& GetCurrentMission() != Mission::Selling
		&& CanBeRepaired()) { // slot 37
		if (Owner->Available_Money() >= RulesClass::Instance->CreditReserve) { // IHouse slot 6; +0x1758
			if (Owner->Repairing) { // +0x245
				// The house is busy repairing: only the step below.
			} else if (IsBeingRepaired) { // +0x6E8
				// Straight to the step (the original jumps past the test
				// below, which IsBeingRepaired would pass anyway).
			} else if (HasBeenCaptured || ShouldRebuild || Owner->IsControlledByHuman()) { // +0x6E3, +0x6CB; 0x50B730
				Owner->Repairing = true;
				SetRepairState(1); // slot 103
				if (!Owner->IsControlledByHuman()) {
					// RepairDelay x 225 to RepairDelay x 1800 frames
					// (0x7E44B0, 0x7E44B8; the larger is worked out first).
					double const delay = Owner->RepairDelay; // +0x1C0
					int const most = Frames(delay, 1800.0);
					int const least = Frames(delay, 225.0);
					Restart(Owner->RepairTimer, ScenarioClass::Instance->Random.RandomRanged(least, most)); // +0x280; 0xA8B230 +0x218
				}
			}
		} else if ((SessionClass::Instance.GameMode != 0 || AI_Sellable) // 0xA8B238; +0x6DC
			&& HasBeenAttacked                                          // +0x3D1
			&& static_cast<unsigned>(Owner->IQLevel) >= static_cast<unsigned>(RulesClass::Instance->IQSellBack) // +0x1D0; +0x145C
			&& static_cast<unsigned>(ScenarioClass::Instance->Random.RandomRanged(0, 50))
				< static_cast<unsigned>(Owner->TechLevel)                // +0x1D4
			&& AttachedTag == nullptr                                    // +0x34
			&& Type->Factory != AbstractType::BuildingType               // +0xEB8
			&& GetHealthPercentage() < RulesClass::Instance->ConditionRed) { // +0x1708: fcomp, C0
			Sell(1); // slot 104
		}
	}

	if (!IsBeingRepaired) {
		return;
	}
	// One step every RepairRate frames.
	int const every = Frames(RulesClass::Instance->RepairRate, 900.0); // +0x16E0; 0x7E27F8
	if constexpr (Fixes::Enabled) {
		// FIX RepairRateNoFrames: the executable divides by a RepairRate
		// that rounds to no frames (idiv, a division fault); this takes no
		// step then.
		if (every == 0) {
			return;
		}
	}
	if (Unsorted::CurrentFrame % every != 0) {
		return;
	}
	NeedsRepairs = !NeedsRepairs; // +0x6DE
	int const cost = Type->GetRepairStepCost(); // slot 44
	int const step = Type->GetRepairStep();     // slot 45
	int const shape = GetShapeNumber();         // 0x43EF90
	if (Owner->Available_Money() < cost) {
		// LIBRARY Gamma9 RepairStopOnInsufficientFunds=no (Ares 0.D): a
		// human player's repair pauses.
		IsBeingRepaired = Library::Points ? Library::Gamma9::Repair_Pauses(Owner) : false;
		return;
	}
	Owner->TakeMoney(cost); // 0x4F9790
	Health += step;          // +0x6C
	EstimatedHealth += step; // +0x70
	int const strength = Type->Strength; // +0xA0
	if (Health >= strength) {
		Health = strength;
		EstimatedHealth = strength;
		IsBeingRepaired = false;
	}
	bool const damaged = AtOrBelow(this, RulesClass::Instance->ConditionYellow); // +0x1700
	if (IsDamaged != damaged) { // +0x6E6
		IsDamaged = damaged;
		for (int slot = 0; slot < 21; ++slot) {
			if (Anims[slot] != nullptr) { // +0x55C
				char const * const name = SlotPicture(Type, slot, damaged);
				if (name[0] != '\0') {
					PlayAnim(name, static_cast<BuildingAnimSlot>(slot), damaged, false, 0); // 0x451890
				}
			}
		}
	}
	if (!AtOrBelow(this, RulesClass::Instance->ConditionYellow) && DamageParticleSystem != nullptr) { // +0x310
		DamageParticleSystem->UnInit(); // slot 62
	}
	if (GetShapeNumber() != shape) {
		NeedsRedraw = true; // +0x80
	}
}

// gamemd 0x4500F0 BuildingClass::UpdateFactory() (?)
void BuildingClass::UpdateFactory()
{
	if (Factory != nullptr && Factory->IsDone() && FactoryRetryTimer.GetTimeLeft() == 0) { // +0x524; 0x4CA130; +0x550
		TechnoClass * const object = Factory->GetObject(); // 0x4CA160
		CellStruct const zero{InitialValues::g_89c818, InitialValues::g_89c81a}; // the zero cell at 0x89C818
		switch (KickOutUnit(object, zero)) { // slot 64
		case 0:
			// Refused: a naval building lets its house drop the naval node
			// it kept (slot 15 is GetOwningHouse).
			if (object->WhatAmI() == AbstractType::Building // slot 11
				&& static_cast<BuildingClass *>(object)->Type->Naval) { // +0x520, +0xCCE
				object->GetOwningHouse()->NodeLogic_1F0 = false; // +0x1F0
			}
			Factory->AbandonProduction(); // 0x4C9FF0
			delete Factory;               // slot 8 with 1
			Factory = nullptr;
			break;
		case 1:
			// Blocked: try again after PlacementDelay.
			Restart(FactoryRetryTimer, Frames(RulesClass::Instance->PlacementDelay, 900.0)); // +0x5F8
			break;
		case 2: {
			CoordStruct const where = Location; // +0x9C
			VocClass::PlayAtPos(Type->CreateUnitSound, where, 0); // 0x750E20; +0xE74
			Owner->RegisterJustBuilt(object); // 0x4FB6B0
			Factory->CompletedProduction();   // 0x4CA1A0
			delete Factory;
			Factory = nullptr;
			break;
		}
		default:
			break;
		}
	}

	if (!Owner->Production // +0x1EE
		|| GetCurrentMission() == Mission::Construction
		|| GetCurrentMission() == Mission::Selling
		|| Type->Factory == AbstractType::None) { // +0xEB8
		return;
	}
	if (Factory != nullptr) {
		if (FactoryRetryTimer.GetTimeLeft() != 0) {
			return;
		}
		if (Factory->Production.Rate != 0 && !Factory->IsSuspended) { // +0x38, +0x70
			return;
		}
		Factory->AbandonProduction();
		delete Factory;
		Factory = nullptr;
		return;
	}
	if (!Owner->Production || Owner->Available_Money() <= 10) {
		return;
	}
	// LIBRARY Delta4 (Phobos 0.4): a shipyard the naval choice.
	TechnoTypeClass * const type = Library::Points
		? Library::Delta4::Naval_Producing(Owner, this, Owner->GetProducingType(Type->Factory))
		: Owner->GetProducingType(Type->Factory); // 0x4FBD80
	if (type == nullptr) {
		return;
	}
	if (type->WhatAmI() == AbstractType::UnitType && type->Naval != Type->Naval) { // +0xCCE
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): one factory of a kind at a time;
		// Delta3 ForbidParallelAIQueues.* (Phobos 0.3): for the kinds named;
		// Delta4 ForbidParallelAIQueues= (Phobos 0.4): for the types named.
		// Beta4 DisableAIParallelProduction= (NPatch Extended).
		if (Library::Gamma1::Parallel_Blocked(this) || Library::Delta3::Parallel_Forbidden(this)
			|| Library::Delta4::Parallel_Type_Forbidden(this, type) || Library::Beta4::Parallel_Blocked(this)) {
			return;
		}
	}
	Factory = new FactoryClass(); // 0x4C98B0
	if (Factory->DemandProduction(type, Owner, false)) { // 0x4C9C70
		// 0x4FF540 (HouseClass, with the object) is an empty function.
		Factory->Unsuspend(false); // 0x4C9EA0
		return;
	}
	delete Factory;
	Factory = nullptr;
}

// gamemd 0x43FB20 BuildingClass::Update()
void BuildingClass::Update()
{
	BuildingTypeClass const * type = Type; // +0x520
	bool const online = IsPowerOnline() // slot 212
		&& GetCurrentMission() != Mission::Construction
		&& GetCurrentMission() != Mission::Selling;
	if (online != WasOnline) { // +0x6C8
		if (type->WorkingSound != -1 || type->NotWorkingSound != -1) { // +0xE80, +0xE84
			Audio8.End(); // +0x6B4; 0x405FD0
			CoordStruct const where = Location; // +0x9C
			VocClass::PlayAt(online ? Type->WorkingSound : Type->NotWorkingSound, where, &Audio8); // 0x7509E0
		}
		UpdatePowerState(); // 0x4549B0
		WasOnline = online;
	} else if (type->WorkingSound != -1 || type->NotWorkingSound != -1) {
		CoordStruct const where = Location;
		VocClass::UpdateAt(where, &Audio8); // 0x750D40
	}

	// The damage fires: below red for a garrisonable type, below yellow
	// for any other.
	bool const burning = Type->CanBeOccupied // +0x157B
		? AtOrBelow(this, RulesClass::Instance->ConditionRed)     // +0x1708
		: AtOrBelow(this, RulesClass::Instance->ConditionYellow); // +0x1700
	if (burning != RequiresDamageFires) { // +0x5E8
		if (burning) {
			CreateDamageFireAnims(); // 0x43C0D0
		} else {
			for (AnimClass *& fire : DamageFireAnims) { // +0x5C8
				if (fire != nullptr) {
					fire->UnInit(); // slot 62
					fire = nullptr;
				}
			}
		}
		RequiresDamageFires = burning;
	}

	TurretIsRotating = Type->Turret ? (PrimaryFacing.IsRotating() ? 1 : 0) : 0; // +0xCA1; +0x4A0; +0x388, 0x4C9480
	if (TemporalTargetingMe != nullptr) { // +0x278
		TemporalTargetingMe->Update(); // slot 23
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma5 sensor arrays (Ares 0.5): power, owner, warping.
		Library::Gamma5::Update_Sensor(this);
	}

	if (IsBeingWarpedOut() || IsWarpingIn()) { // slots 117, 118
		// Sparkles every 24 frames, at each occupant's muzzle position
		// (on the screen, then shifted by the render position) when the
		// type has occupants, else at the building's Location.
		if constexpr (Library::Points) {
			// LIBRARY Delta4 ChronoSparkleDisplayDelay=,
			// ChronoSparkleBuildingDisplayPositions= (Phobos 0.4): its own
			// sparkles in place of these.
			Library::Delta4::Building_Sparkles(this);
		}
		AnimTypeClass * const sparkle = RulesClass::Instance->ChronoSparkle1; // +0x344
		if (Type->MaxNumberOccupants != 0 && sparkle != nullptr // +0x1580
			&& !(Library::Points && Library::Delta4::Sparkles_Own())) {
			for (int i = 0; i < Type->MaxNumberOccupants; ++i) {
				if ((Unsorted::CurrentFrame + i) % 24 != 0 || RulesClass::Instance->ChronoSparkle1 == nullptr) {
					continue;
				}
				// Past the ten MuzzleFlash entries the type's next fields
				// are read as the entry.
				if constexpr (Fixes::Enabled) {
					// FIX WarpSparkleMuzzlePastTen: the executable reads the
					// type's next fields as MuzzleFlash entries past the ten
					// (MaxNumberOccupants over 10); this shows no sparkle
					// for those.
					if (i >= 10) {
						continue;
					}
				}
				Point2D pixel;
				Point2D const * const entry = Type->MuzzleFlash + i; // past the ten: the next fields
				TacticalClass::Instance->ApplyMatrix_Pixel(&pixel, entry); // 0x887324; +0x1588; 0x6D2070
				CoordStruct render;
				GetRenderCoords(&render); // slot 43
				CoordStruct const at{pixel.X + render.X, pixel.Y + render.Y, render.Z};
				AnimClass * const anim = new AnimClass(RulesClass::Instance->ChronoSparkle1, at, 0, 1, 0x600, 0, false); // 0x421EA0
				anim->ZAdjust = -200; // +0x100
			}
		} else if (Unsorted::CurrentFrame % 24 == 0 && RulesClass::Instance->ChronoSparkle1 != nullptr
			&& !(Library::Points && Library::Delta4::Sparkles_Own())) {
			CoordStruct const at = Location;
			new AnimClass(RulesClass::Instance->ChronoSparkle1, at, 0, 1, 0x600, 0, false);
		}
		if (Target != nullptr) { // +0x2B4
			SetTarget(nullptr); // slot 242
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): the hover dropped.
			Library::Delta4::Hover_Off(this);
		}
		return;
	}

	// Cash production: one frame before the timer runs out it restarts and
	// the cash comes (in line: the timer's time left read as GetTimeLeft
	// does).
	// LIBRARY Gamma7 ProduceCash (Ares 0.9, 0.B): its own timers.
	if (Library::Points ? Library::Gamma7::Cash_Update(this) : CashProductionTimer.GetTimeLeft() == 1) { // +0x6D0
		// Restarted twice in line, the first time on 0 frames.
		Restart(CashProductionTimer, 0);
		Restart(CashProductionTimer, Type->ProduceCashDelay); // +0x1560
		if (!Owner->Type->MultiplayPassive && IsPowerOnline()) { // +0x34, +0x1A6
			int const amount = Type->ProduceCashAmount; // +0x155C
			if (amount > 0) {
				Owner->GiveMoney(amount); // 0x4F9950
			} else {
				Owner->TakeMoney(-amount); // 0x4F9790
			}
		}
	}

	if (Airstrike != nullptr && Airstrike->Target == this) { // +0x294, +0x50
		Mark(MarkType::Change); // slot 73
	}
	if (Type->SAM && Target != nullptr && !Target->IsInAir()) { // +0x16B8; slot 21
		SetTarget(nullptr);
	}
	UpdateAnimations(); // 0x4509D0
	if (ReadyToNextMission() && BState != 0 && NextMission()) { // slot 128; +0x534; slot 123
		IsReadyToCommence = false; // +0x6DD
	}

	TechnoClass::Update(); // 0x6F9E50
	if (!IsAlive) { // +0x90
		return;
	}

	if (GetTechnoType()->IsGattling && GetGattlingValue() > 0) { // slot 33; +0xCD5; 0x70DDF0
		++TurretAnimFrame; // +0x148
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): the reload timer, Hospitals and
		// Armories too.
		if (Library::Gamma1::Reloads()) {
			Reload(); // slot 265
		} else if (Ammo == 0 && !Type->Hospital && !Type->Armory) {
			Ammo = Type->Ammo;
		}
	} else {
		if (Ammo == 0 && !Type->Hospital && !Type->Armory) { // +0x2FC; +0x16C1, +0x16C2
			Ammo = Type->Ammo; // +0x684
		}
	}
	if (GetCurrentMission() != Mission::Attack) {
		// The gattling runs down a while after the last shot. Quirk kept:
		// TurretAnimFrame then counts a second time this frame.
		if (GetTechnoType()->IsGattling
			&& Unsorted::CurrentFrame - LastFireBulletFrame > RulesClass::Instance->GuardAreaTargetingDelay + 5) { // +0x120; +0xE04
			DecreaseGattlingValue(Type->RateDown); // 0x70DE40; +0xD10
			int const value = GetGattlingValue();
			int const stage = GetCurrentGattlingStage(); // 0x70DDC0
			if (stage > 0 && value < StageThreshold(Type, Veterancy.IsElite(), stage)) { // +0x150; 0x750010
				SetCurrentWeaponStage(stage - 1); // 0x70DDD0
			}
		}
		if (GetTechnoType()->IsGattling && GetGattlingValue() > 0) {
			++TurretAnimFrame;
		}
	}
	if (ReadyToNextMission() && NextMission()) {
		IsReadyToCommence = false;
	}

	// The state animation queued (BeginMode) starts: the normal and active
	// states at the game speed's animation rate.
	int const queued = QueueBState; // +0x538
	if (queued != -1) {
		if (BState != queued) { // +0x534
			BState = queued;
			auto const & frame = Type->BuildingAnimFrame[queued]; // +0xF04 + 12 state
			int const rate = queued == 0 || queued == 1
				? GameOptionsClass::Instance.GetAnimSpeed(frame.Duration) // 0xA8EB60; 0x5FB2E0
				: frame.Duration;
			Restart(Animation.Timer, rate); // +0x100
			Animation.Rate = rate;          // +0x10C
			Animation.Value = frame.Start;  // +0xF8
		}
		QueueBState = -1;
	}

	if (static_cast<unsigned>(Health) != unknown_544) { // +0x6C; +0x544
		Owner->RecheckPower = true; // +0x5778
		Owner->RecheckRadar = true; // +0x5779
		unknown_544 = static_cast<unsigned>(Health);
	}
	if (Health == 0) {
		for (AnimClass *& fire : DamageFireAnims) {
			if (fire != nullptr) {
				fire->UnInit();
				fire = nullptr;
			}
		}
		if (C4Timer.GetTimeLeft() != 0) { // +0x528 (in line)
			return;
		}
		Limbo();                        // slot 53
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): a Hospital's or Armory's infantry out.
			Library::Gamma1::Eject_Trainees(this);
		}
		EjectSurvivors(C4AppliedBy);    // 0x442D90; +0x540
		UnInit();                       // slot 62
		AfterDestruction();             // 0x441F60
		return;
	}

	UpdateDelayedFire(); // 0x4503F0
	if (Type->Overpowerable) { // +0x1575
		UpdateOverpowered(); // in line in the original (0x450590's body)
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma12 Battery.Overpower= (Ares 3.0): any type.
		Library::Gamma12::Battery_Overpower(this);
	}
	if (Type->CanBeOccupied) {
		UpdateGarrisonOwner(); // 0x458200
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Bunker.Raidable= (Ares 0.1): an emptied raided
		// building goes back to its owner.
		Library::Gamma1::Return_Raided(this);
	}
	UpdateRepairs(); // 0x450630
	if (Type->Factory != AbstractType::None) {
		UpdateFactory(); // 0x4500F0
	}

	if (C4Applied) { // +0x6DF
		if (C4Timer.GetTimeLeft() == 0) {
			int damage = Health;
			if (!Type->BridgeRepairHut) { // +0x16B6
				ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, C4AppliedBy, true, false, nullptr); // slot 91; +0xFA8
			} else {
				// A bridge repair hut takes the bridge around it: a wooden
				// one when any cell within two has a wooden bridge tile
				// (WoodBridgeSet's 16) or a bridge overlay 0x4A..0x65.
				bool wooden = false;
				for (int dy = -2; dy < 3; ++dy) {
					for (int dx = -2; dx < 3; ++dx) {
						CellStruct mine;
						GetMapCoords(&mine); // slot 110
						CellStruct const cell{static_cast<short>(mine.X + dx), static_cast<short>(mine.Y + dy)};
						int const tile = MapClass::Instance.GetCellAt(cell)->IsoTileTypeIndex; // 0x5657A0; +0x38
						GetMapCoords(&mine);
						CellStruct const again{static_cast<short>(mine.X + dx), static_cast<short>(mine.Y + dy)};
						int const overlay = MapClass::Instance.GetCellAt(again)->OverlayTypeIndex; // +0x44
						int const wood = IsometricTileTypeClass::WoodBridgeSet; // 0xABAD1C
						if ((tile >= wood && tile < wood + 16) || (overlay >= 0x4A && overlay <= 0x65)) {
							wooden = true;
						}
					}
				}
				CellStruct mine;
				if constexpr (Library::Points) {
					// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge near
					// (and no concrete one) goes as a concrete one.
					Library::Alpha2::Push_Rail_Work(!wooden && Library::Alpha2::Rail_Bridge_Near(*GetMapCoords(&mine)));
				}
				if (wooden) {
					MapClass::Instance.DestroyWoodBridgeAt(*GetMapCoords(&mine)); // 0x574C20
				} else {
					MapClass::Instance.DestroyConcreteBridgeAt(*GetMapCoords(&mine)); // 0x574000
				}
				if constexpr (Library::Points) {
					Library::Alpha2::Pop_Rail_Work();
				}
				C4Applied = false;
				C4AppliedBy = nullptr;
			}
			if (!IsAlive) {
				return;
			}
			Mark(MarkType::Change);
		}
	}

	// A target out of reach is dropped; an aircraft only once it is on the
	// ground.
	if (Target == nullptr || IsCloseEnoughToAttack(Target)) { // slot 235
		return;
	}
	if (Target->WhatAmI() == AbstractType::Aircraft) {
		if (Target->IsOnFloor()) { // slot 20
			SetTarget(nullptr);
		}
		return;
	}
	SetTarget(nullptr);
}

namespace {

int StageThreshold(TechnoTypeClass const * type, bool elite, int stage)
{
	if constexpr (Fixes::Enabled) {
		// FIX GattlingStagePastSix: the executable reads the type's next
		// fields as the threshold of a stage past the six entries (or the
		// field before them for stage 0); this answers 0 for those.
		int const index = stage - 1;
		if (index < 0 || index >= 6) {
			return 0;
		}
		return elite ? type->EliteStage[index] : type->WeaponStage[index]; // +0xCF4 / +0xCDC
	}
	// +0xCD8 (+0xCF0) + 4 * stage: WeaponStage (EliteStage) for stages 1 to
	// 6, the fields around them otherwise. The base is taken from the
	// fields at those offsets (WeaponStages, WeaponStage[5]), not from the
	// object's start, whose layout differs here.
	unsigned char const * const base = elite ? reinterpret_cast<unsigned char const *>(&type->WeaponStage[5]) // +0xCF0
		: reinterpret_cast<unsigned char const *>(&type->WeaponStages); // +0xCD8
	int threshold;
	std::memcpy(&threshold, base + 4 * stage, sizeof threshold);
	return threshold;
}

} // namespace
