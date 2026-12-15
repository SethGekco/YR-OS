// BuildingClass's repair mission (wave 19a, foundation): the construction
// yard's busy animation, the hospital, the armory, the service depot and the
// airfield's rearming.

#include "building/buildingclass.h"

#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "saveload/classids.h"
#include "types/technotypeclass.h"

namespace {

// Frames from minutes of 900 frames (0x7E27F8), truncated (_ftol).
int Frames(double minutes)
{
	return FPU::Ftol(FPU::Chop_Multiply(minutes, 900.0));
}

// The zero cell (0x89C818, storage nothing initializes): "none" for
// FindExitCell and KickOutUnit.
CellStruct const NoCell{0, 0};

// The building's animation of `slot` for its health: the Damaged name at
// or below ConditionYellow (and for an unordered health), else the plain
// one; nothing for an empty name. The health is asked each time.
void PlayForHealth(BuildingClass * building, BuildingAnimSlot slot)
{
	double const health = building->GetHealthPercentage(); // 0x5F5C60
	bool const damaged = !(health > RulesClass::Instance->ConditionYellow); // +0x1700
	BuildingTypeClass::BuildingAnimData const & data = building->Type->BuildingAnim[static_cast<int>(slot)]; // +0x520
	char const * const name = damaged ? data.Damaged : data.Anim;
	if (name[0] != '\0') {
		building->PlayAnim(name, slot, damaged, false, 0); // 0x451890
	}
}

// The depot back at rest: the production and second special animations
// gone, the third special and the active one played for the health.
void CloseDepot(BuildingClass * building)
{
	building->DestroyNthAnim(BuildingAnimSlot::Production); // 0x451E40
	building->DestroyNthAnim(BuildingAnimSlot::SpecialTwo);
	PlayForHealth(building, BuildingAnimSlot::SpecialThree); // 0x127C / 0x128C
	PlayForHealth(building, BuildingAnimSlot::Active);       // 0x1018 / 0x1028
}

// RepairProgress started again (inlined): at 0, a rate of 1 and one frame
// on the timer from now.
void RestartProgress(BuildingClass * building)
{
	StageClass & progress = building->RepairProgress; // +0x620
	progress.Value = 0;
	progress.Timer.StartTime = Unsorted::CurrentFrame; // 0xA8ED84
	// Timer.Clock gets an uninitialized stack word in the original; it
	// carries no data and is left as it is.
	progress.Rate = 1;
	progress.Timer.TimeLeft = 1;
}

// RepairProgress's StageClass update, inlined: a step when the timer has
// run out and there is a rate, the timer restarted with it.
void StepProgress(BuildingClass * building)
{
	StageClass & progress = building->RepairProgress;
	if (progress.Timer.GetTimeLeft() == 0 && progress.Rate != 0) { // 0x426630; +0x634
		progress.HasChanged = true; // +0x624
		progress.Value += progress.Step; // +0x638
		progress.Timer.StartTime = Unsorted::CurrentFrame;
		// Timer.Clock: an uninitialized stack word in the original.
		progress.Timer.TimeLeft = progress.Rate;
	} else {
		progress.HasChanged = false;
	}
}

// Whether RepairProgress has reached `rate` minutes: not (rate x 900 >
// Value), the product chopped as the x87 makes it.
bool ProgressDone(BuildingClass const * building, double rate)
{
	return !(FPU::Chop_Multiply(rate, 900.0) > static_cast<double>(building->RepairProgress.Value));
}

// One less of the building's ammunition, never below 0.
void UseAmmo(BuildingClass * building)
{
	int const left = building->Ammo - 1; // +0x2FC
	building->Ammo = left <= 0 ? 0 : left;
}

// A link as a foot: null for none and for a link that is no foot (the
// executable's cast through AbstractFlags bit 4).
FootClass * AsFoot(TechnoClass * techno)
{
	if (techno == nullptr || (techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
		return nullptr;
	}
	return static_cast<FootClass *>(techno);
}

// The locomotor of a link (+0x674), read through the COM support's check:
// E_POINTER (0x7DC720) when it is null. Whether its motor is on, and
// switching it on. (Defined after Mission_Repair, the function their fix
// is listed under.)
ILocomotion * LocomotorOf(TechnoClass * techno);
bool IsPowered(ILocomotion * locomotor);
void PowerOn(ILocomotion * locomotor);

// The cell a repaired unit leaves the depot for: the building's exit cell
// for it (slot 309, none preferred) or, when the building keeps an archive
// target, that target's cell (its position, slot 18, divided by 256
// toward zero).
CellStruct ExitCell(BuildingClass * building)
{
	CellStruct cell{};
	cell = *building->FindExitCell(&cell, building->GetNthLink(0), NoCell); // slot 309
	if (building->ArchiveTarget != nullptr) { // +0x218
		CoordStruct coords{};
		building->ArchiveTarget->GetCoords(&coords); // slot 18
		cell = CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	}
	return cell;
}

// A computer-owned unit with an archive target goes back to it: Move
// queued, the target its destination (slot 288), the archive target
// dropped. True when it went.
bool SendBackToArchive(FootClass * unit)
{
	if (unit->ArchiveTarget == nullptr || unit->Owner->IsControlledByHuman()) { // +0x218; +0x21C, 0x50B730
		return false;
	}
	unit->QueueMission(Mission::Move, false); // slot 122
	unit->SetDestination(unit->ArchiveTarget, true); // slot 288
	unit->SetArchiveTarget(nullptr); // 0x70C610
	return true;
}

} // namespace

// gamemd 0x44B780 BuildingClass::Mission_Repair()
int BuildingClass::Mission_Repair()
{
	if (Type->Bunker) { // +0x16AB
		UpdateBunker(); // 0x458E50
	}

	// A construction yard: the pre-production animation while a link
	// lasts.
	if (Type->ConstructionYard) { // +0x16B9
		if (MissionStatus == 0) { // +0xBC
			BeginMode(2); // 0x447780
			PlayForHealth(this, BuildingAnimSlot::PreProduction); // 0x1128 / 0x1138
			MissionStatus = 2;
		} else if (MissionStatus == 2 && !HasAnyLink()) { // 0x65AE30
			QueueMission(Mission::Guard, false); // slot 122
			DestroyNthAnim(BuildingAnimSlot::PreProduction);
		}
		return 1;
	}

	// A hospital: the passenger healed once IRepairRate minutes have run.
	if (Type->Hospital) { // +0x16C1
		if (MissionStatus == 0) {
			MissionStatus = 2;
			IsReadyToCommence = false; // +0x6DD
			RestartProgress(this);
			if (Type->Ammo != -1) { // +0x684
				UseAmmo(this);
				if constexpr (Library::Points) {
					// LIBRARY Gamma1 (Ares 0.1): a Hospital reloads.
					Library::Gamma1::Fired(this);
				}
			}
		} else if (MissionStatus == 2) {
			StepProgress(this);
			// LIBRARY Delta4 Units.RepairRate= (Phobos 0.4).
			if (!ProgressDone(this, Library::Points ? Library::Delta4::Repair_Rate(this, RulesClass::Instance->IRepairRate)
													: RulesClass::Instance->IRepairRate)) { // +0x16F0
				return 1;
			}
			IsReadyToCommence = false;
			RepairProgress.Value = 0;
			RadioCommand const answer = SendToFirstLink(RadioCommand::RequestRepair); // slot 157
			if (answer == RadioCommand::AnswerBlocked) {
				KickOutUnit(Passengers.RemoveFirstPassenger(), NoCell); // 0x473430; slot 64
				return 1;
			}
			if (answer != RadioCommand::AnswerNegative) {
				if (answer != RadioCommand::AnswerDone) {
					return 1;
				}
				if (Owner->IsControlledByCurrentPlayer()) { // 0x50B6F0
					CellStruct cell{};
					if (RadarEventClass::Create(8, *GetMapCoords(&cell))) { // slot 110; 0x65FA70
						VoxClass::Play("EVA_UnitRepaired"); // 0x81905C
					}
					CoordStruct const at = Location; // +0x9C
					VocClass::PlayAt(RulesClass::Instance->HealCrateSound, at, nullptr); // +0x718; 0x7509E0
				}
			}
			KickOutUnit(Passengers.RemoveFirstPassenger(), NoCell);
			QueueMission(Mission::Guard, false);
			return 1;
		}
		return Frames(GetMissionControl()->Rate); // 0x5B3A00
	}

	// An armory: the passenger promoted once IRepairRate minutes have run.
	if (Type->Armory) { // +0x16C2
		if (MissionStatus == 0) {
			MissionStatus = 2;
			IsReadyToCommence = false;
			RestartProgress(this);
			UseAmmo(this); // the type's Ammo is not asked here
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 (Ares 0.1): an Armory reloads.
				Library::Gamma1::Fired(this);
			}
		} else if (MissionStatus == 2) {
			StepProgress(this);
			if (ProgressDone(this, RulesClass::Instance->IRepairRate)) {
				// Quirk kept: the progress is not started again here.
				TechnoClass * const trainee = GetNthLink(0);
				bool promote = true;
				if constexpr (Fixes::Enabled) {
					// FIX ArmoryTraineeNullLink: the executable reads the
					// veterancy (+0x150) of a null first link (a read near
					// address 0, a fault); this promotes no one.
					promote = trainee != nullptr;
				}
				if (promote) {
					VeterancyStruct & veterancy = trainee->Veterancy; // +0x150
					if (veterancy.IsNegative()) { // 0x74FFF0
						veterancy.SetVeteran(true); // 0x750090
					} else {
						veterancy.SetElite(true); // 0x7500B0
					}
				}
				KickOutUnit(Passengers.RemoveFirstPassenger(), NoCell);
				QueueMission(Mission::Guard, false);
			}
		}
		return Frames(GetMissionControl()->Rate);
	}

	if (!Type->UnitRepair) { // +0x16A9
		if (!Type->UnitReload) { // +0x16AA
			return 15;
		}
		// An airfield: each docked aircraft rearmed and repaired, sent on
		// when there is nothing left to do.
		bool waiting = false;
		for (int i = 0; i < RadioLinks.Capacity; ++i) { // +0xE8
			TechnoClass * const craft = GetNthLink(i); // 0x65AD30
			if (craft == nullptr) {
				continue;
			}
			bool done = SendCommand(RadioCommand::QueryReadiness, craft) == RadioCommand::AnswerPositive // slot 158
				&& craft->Health == craft->GetTechnoType()->Strength; // +0x6C; slot 33, +0xA0
			if (!done) {
				if (craft->GetCurrentMission() == Mission::Enter) { // slot 97
					continue;
				}
				if (SendCommand(RadioCommand::QueryMoving, craft) != RadioCommand::AnswerPositive) {
					continue;
				}
				waiting = true;
				if (craft->GetCurrentMission() != Mission::Sleep) {
					craft->QueueMission(Mission::Sleep, false);
					continue;
				}
				if constexpr (Library::Points) {
					// LIBRARY Gamma7 ReloadRate= (Ares 0.B): each aircraft on
					// its own timer.
					if (!Library::Gamma7::Craft_Due(this, craft)) {
						continue;
					}
				}
				// LIBRARY Delta4 Units.RepairRate= (Phobos 0.4): each craft's
				// repair on its own timer, none when negative.
				if (SendCommand(RadioCommand::RequestReload, craft) == RadioCommand::AnswerPositive
					|| (Library::Points ? static_cast<RadioCommand>(Library::Delta4::Airfield_Repair(this, craft))
										: SendCommand(RadioCommand::RequestRepair, craft)) == RadioCommand::AnswerPositive) {
					continue;
				}
				done = true;
			}
			if constexpr (Library::Points) {
				Library::Gamma7::Craft_Left(craft);
			}
			craft->EnterIdleMode(false, true); // slot 289
			craft->ForceMission(Mission::Guard); // slot 124
			craft->ProceedToNextPlanningWaypoint(); // slot 205
		}
		if (waiting) {
			// LIBRARY Gamma7 (Ares 0.B): the nearest aircraft's round.
			return Library::Points ? Library::Gamma7::Airfield_Delay(this, Frames(RulesClass::Instance->ReloadRate))
				: Frames(RulesClass::Instance->ReloadRate); // +0x1508
		}
		QueueMission(Mission::Guard, false);
		return 3;
	}

	// A service depot. Status 0: a unit coming in, let in once it has
	// stopped near enough; 1: the unit on the pad, its repair begun; 2: the
	// repair under way, one step each URepairRate minutes.
	switch (MissionStatus) {
	case 0: {
		if (!HasAnyLink()) {
			DestroyNthAnim(BuildingAnimSlot::Production);
			DestroyNthAnim(BuildingAnimSlot::SpecialTwo);
			PlayForHealth(this, BuildingAnimSlot::SpecialThree);
			PlayForHealth(this, BuildingAnimSlot::Active);
			QueueMission(Mission::Guard, true);
			return 1;
		}
		IsReadyToCommence = false;
		int reach = 100;
		ILocomotion * const locomotor = LocomotorOf(GetNthLink(0));
		if (locomotor != nullptr) {
			// Through an IPersist smart pointer (0x45AEA0, IPersist slot 3,
			// released by 0x4B4D50).
			COM::IPersist * persist = nullptr;
			ILocomotion * const held = locomotor;
			LocomotionClass::AssignPersist(&persist, &held); // 0x45AEA0
			ClassID id{};
			if (persist != nullptr) {
				persist->GetClassID(&id);
			}
			LocomotionClass::ReleaseHolder(&persist); // 0x4B4D50
			if (Platform_SameId(id, ClassIds::HoverLocomotion) || Platform_SameId(id, ClassIds::ShipLocomotion)) {
				reach = 200;
			}
		}
		if (SendToFirstLink(RadioCommand::QueryMoving) == RadioCommand::AnswerPositive
			&& DistanceToDockingCoord(GetNthLink(0)) < reach) { // slot 310
			MissionStatus = 1;
			return 3;
		}
		if (!Owner->IonSensitivesShouldBeOffline()) { // 0x53A130
			PowerOn(locomotor);
		}
		break;
	}

	case 1: {
		if (!HasAnyLink()) {
			if (Anims[static_cast<int>(BuildingAnimSlot::Production)] != nullptr // +0x57C
				|| Anims[static_cast<int>(BuildingAnimSlot::SpecialTwo)] != nullptr) { // +0x588
				PlayForHealth(this, BuildingAnimSlot::SpecialThree);
				PlayForHealth(this, BuildingAnimSlot::Active);
				DestroyNthAnim(BuildingAnimSlot::Production);
				DestroyNthAnim(BuildingAnimSlot::SpecialTwo);
			}
			if (Anims[static_cast<int>(BuildingAnimSlot::SpecialThree)] == nullptr) { // +0x58C
				IsReadyToCommence = true;
				QueueMission(Mission::Guard, true);
			}
			return 1;
		}
		if (Anims[static_cast<int>(BuildingAnimSlot::Production)] != nullptr) {
			return 1;
		}
		TechnoClass * const unit = GetNthLink(0);
		if (DistanceToDockingCoord(GetNthLink(0)) < 200) {
			// On the pad: a powered locomotor at rest is switched off and
			// that is all for now.
			ILocomotion * const locomotor = LocomotorOf(unit);
			if (IsPowered(locomotor)) {
				if (!locomotor->Is_Moving()) { // ILocomotion slot 4
					locomotor->Power_Off(); // slot 23
				}
				return 1;
			}
			if (!IsPowered(locomotor)) { // asked again
				FootClass * const foot = AsFoot(GetNthLink(0));
				if (foot != nullptr && foot->Destination != nullptr) { // +0x5A4
					foot->AbortMotion(); // 0x4DF0D0
				}
			}
		}
		if (SendToFirstLink(RadioCommand::QueryMoving) != RadioCommand::AnswerPositive) {
			if (!Owner->IonSensitivesShouldBeOffline() && !IsPowered(LocomotorOf(GetNthLink(0)))) {
				PowerOn(LocomotorOf(GetNthLink(0)));
			}
			break;
		}
		bool const below = !(unit->GetHealthPercentage() >= RulesClass::Instance->unknown_double_16F8); // +0x16F8
		bool const manual = unit->GetTechnoType()->ManualReload; // +0xD24
		RadioCommand const answer = SendToFirstLink(RadioCommand::RequestRepair);
		if ((below || manual) && (answer == RadioCommand::AnswerPositive || answer == RadioCommand::AnswerDone)) {
			// The repair begins, unless the computer sells off a unit
			// that is no use to it.
			if (unit->IsUseless && !unit->Owner->IsControlledByHuman()) { // +0x3D0
				unit->Sell(1); // slot 104
				MissionStatus = 0;
				IsReadyToCommence = true;
				break;
			}
			if (IsOwnedByCurrentPlayer) { // +0x41A
				VoxClass::Play("EVA_Repairing"); // 0x818F18
			}
			MissionStatus = 2;
			PlayForHealth(this, BuildingAnimSlot::Special); // 0x11F4 / 0x1204
			DestroyNthAnim(BuildingAnimSlot::Active);
			DestroyNthAnim(BuildingAnimSlot::Idle);
			IsReadyToCommence = false;
			RestartProgress(this);
			break;
		}
		// Nothing to repair: a unit at full health (or an unordered one)
		// whose locomotor is off is switched on and sent away.
		double const health = unit->GetHealthPercentage();
		if (!(health == RulesClass::Instance->unknown_double_16F8 || health != health)) { // C3: equal or unordered
			break;
		}
		if (IsPowered(LocomotorOf(unit))) {
			break;
		}
		FootClass * const foot = AsFoot(GetNthLink(0));
		if (foot == nullptr) {
			break; // the original dereferences the null cast
		}
		PowerOn(foot->Locomotor);
		if (SendBackToArchive(foot)) {
			foot->QueueUpToEnter = nullptr; // +0x500
			SendToFirstLink(RadioCommand::NotifyUnlink);
			break;
		}
		CellStruct const cell = ExitCell(this);
		if (cell == NoCell) {
			break;
		}
		foot->QueueMission(Mission::Move, false);
		foot->SetDestination(MapClass::Instance.GetCellAt(cell), true); // 0x5657A0
		foot->SetArchiveTarget(nullptr);
		SendToFirstLink(RadioCommand::NotifyUnlink);
		foot->QueueUpToEnter = nullptr;
		break;
	}

	case 2: {
		if (!HasAnyLink()) {
			CloseDepot(this);
			MissionStatus = 1;
			return 1;
		}
		if (RepairProgress.Rate == 0) {
			RepairProgress.Rate = 1;
		}
		StepProgress(this);
		// LIBRARY Delta4 Units.RepairRate= (Phobos 0.4).
		if (!ProgressDone(this, Library::Points ? Library::Delta4::Repair_Rate(this, RulesClass::Instance->URepairRate)
												: RulesClass::Instance->URepairRate)) { // +0x16E8
			return 1;
		}
		if (SendToFirstLink(RadioCommand::QueryMoving) != RadioCommand::AnswerPositive) {
			return 1;
		}
		IsReadyToCommence = false;
		RepairProgress.Value = 0;
		RadioCommand const answer = SendToFirstLink(RadioCommand::RequestRepair);
		if (answer == RadioCommand::AnswerPositive) {
			return 1;
		}
		if (answer == RadioCommand::AnswerBlocked) {
			// Out of money.
			if (IsOwnedByCurrentPlayer && Owner->Available_Money() == 0) { // IHouse slot 6
				VoxClass::Play("EVA_InsufficientFunds"); // 0x819044
			}
			CloseDepot(this);
			MissionStatus = 1;
			return 1;
		}
		// Repaired: the unit sent away.
		if (IsOwnedByCurrentPlayer) {
			CellStruct cell{};
			if (RadarEventClass::Create(8, *GetMapCoords(&cell))) {
				VoxClass::Play("EVA_UnitRepaired");
			}
		}
		CloseDepot(this);
		MissionStatus = 1;
		FootClass * const foot = AsFoot(GetNthLink(0));
		if (foot == nullptr) {
			return 1; // the original dereferences the null cast
		}
		if (SendBackToArchive(foot)) {
			SendToFirstLink(RadioCommand::NotifyUnlink);
			foot->QueueUpToEnter = nullptr;
			return 1;
		}
		CellStruct const cell = ExitCell(this);
		if (cell == NoCell) {
			return 1;
		}
		// Quirk kept: here the unit's archive target is not dropped.
		foot->QueueMission(Mission::Move, false);
		foot->SetDestination(MapClass::Instance.GetCellAt(cell), true);
		SendToFirstLink(RadioCommand::NotifyUnlink);
		foot->QueueUpToEnter = nullptr;
		return 1;
	}

	default:
		break;
	}
	return Frames(GetMissionControl()->Rate);
}

namespace {

ILocomotion * LocomotorOf(TechnoClass * techno)
{
	if constexpr (Fixes::Enabled) {
		// FIX RepairLinkNoLocomotor: the executable reads +0x674 of the
		// link as it is (no foot asked; for a link that is no foot a read
		// C++ cannot reproduce, for a null one a fault) and raises a COM
		// error (E_POINTER, 0x7DC720: the game ends) when it is null; this
		// gives a link without one (or no foot) none, its answers false and
		// nothing told to it.
		FootClass * const foot = AsFoot(techno);
		return foot == nullptr ? nullptr : foot->Locomotor;
	}
	ILocomotion * const locomotor = static_cast<FootClass *>(techno)->Locomotor; // +0x674
	if (locomotor == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError);
	}
	return locomotor;
}

bool IsPowered(ILocomotion * locomotor)
{
	if constexpr (Fixes::Enabled) {
		// FIX RepairLinkNoLocomotor (as above)
		if (locomotor == nullptr) {
			return false;
		}
	}
	return locomotor->Is_Powered(); // ILocomotion slot 24
}

void PowerOn(ILocomotion * locomotor)
{
	if constexpr (Fixes::Enabled) {
		// FIX RepairLinkNoLocomotor (as above)
		if (locomotor == nullptr) {
			return;
		}
	}
	if (locomotor == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError);
	}
	locomotor->Power_On(); // ILocomotion slot 22
}

} // namespace
