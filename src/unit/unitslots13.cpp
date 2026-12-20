#include "unit/unitclass.h"

#include "library/beta4.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma11.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "game/globals.h"
#include "spawn/slavemanagerclass.h"
#include "scenario/scenarioclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "audio/vocclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "temporal/temporalclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

namespace {

// The threats a weapon slot's weapon allows (WeaponTypeClass::
// AllowedThreats, 0x772A90), none for an empty slot.
unsigned ThreatsOf(WeaponStruct const * weapon)
{
	return weapon->WeaponType != nullptr ? weapon->WeaponType->AllowedThreats() : 0u;
}

// Whether `passenger` would fit into a transport of `type` that carries
// `load` already: its Size added to the load (x87, chopped) no more than
// the type's Passengers, and no more than the type's SizeLimit.
bool Fits(TechnoTypeClass const * type, int load, TechnoClass const * passenger)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma7 Passengers.Allowed=, Passengers.Disallowed= (Ares 0.A).
		if (!Library::Gamma7::Passenger_Allowed(type, passenger)) {
			return false;
		}
	}
	// LIBRARY Gamma11 Passengers.BySize= (Ares 2.0): one seat each.
	if (static_cast<double>(type->Passengers) < FPU::Chop_Add(static_cast<double>(load), Library::Points
			? Library::Gamma11::Passenger_Size(type, passenger->GetTechnoType()->Size)
			: passenger->GetTechnoType()->Size)) { // +0x5E0; slot 33, +0x380
		return false;
	}
	return !(passenger->GetTechnoType()->Size > type->SizeLimit); // +0x388
}

} // namespace

// gamemd 0x737430 UnitClass::ReceiveCommand(TechnoClass *, RadioCommand, AbstractClass *&)
RadioCommand UnitClass::ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data)
{
	switch (command) {
	case RadioCommand::NotifyUnlink:
		if (GetCurrentMission() == Mission::Return) { // slot 97
			QueueMission(Mission::Guard, false);      // slot 122
		}
		FootClass::ReceiveCommand(from, command, data); // 0x4D8FB0, the answer dropped
		return RadioCommand::AnswerPositive;

	case RadioCommand::NotifyBeginLoad:
		// The passenger is about to load: the vehicle stops where it is,
		// sleeps, and (unless it is already tethered to a link) asks the
		// passenger for a link and its first link for a tether.
		FootClass::ReceiveCommand(from, command, data);
		SetDestination(nullptr, true);          // slot 288
		SetTarget(nullptr);                     // slot 242
		QueueMission(Mission::Sleep, false);
		ClearNavigationList();                  // 0x4DA1C0
		if (!IsTether || static_cast<RadioClass const *>(this)->GetNthLink(0) == nullptr) { // +0x418; 0x65AD30
			SendCommand(RadioCommand::RequestLink, from); // slot 158
			SendToFirstLink(RadioCommand::RequestTether); // slot 157
		}
		return RadioCommand::AnswerPositive;

	case RadioCommand::RequestLoading: {
		// A vehicle on the move (or with somewhere to go) under Move takes
		// no one. The executable raises a COM error (E_POINTER) for a
		// missing locomotor; here such a vehicle is not moving.
		bool const moving = Locomotor != nullptr && Locomotor->Is_Moving(); // +0x674; ILocomotion slot 4
		if ((moving || Destination != nullptr) && CurrentMission == Mission::Move) { // +0x5A4; +0xAC
			return RadioCommand::AnswerNegative;
		}
		if (static_cast<RadioClass const *>(this)->GetNthLink(0) != from) { // 0x65AD30
			if (!Fits(Type, Library::Points ? Library::Gamma11::Passenger_Load(Type, Passengers.NumPassengers, Passengers.GetTotalSize())
											: Passengers.GetTotalSize(), from)) { // +0x6C4; +0x114, 0x473460
				return RadioCommand::AnswerNegative;
			}
			if (!HasAnyLink()) { // 0x65AE30
				SendCommand(RadioCommand::RequestLink, from);
			}
		}
		if (Destination == nullptr) {
			// Without a destination: a passenger in another movement zone
			// (or none that is a foot), or a vehicle standing on water, is
			// sent for (SetDestination) and told the vehicle is loading.
			CellStruct mapCoords;
			CellClass * const cell = MapClass::Instance.GetCellAt(*GetMapCoords(&mapCoords)); // slot 110; 0x5657A0
			int const movementZone = from->GetTechnoType()->MovementZone; // slot 33, +0x5B4
			int const mine = MapClass::Instance.GetMovementZoneType(LastMapCoords, static_cast<MovementZone>(movementZone), false); // +0x55C; 0x56D230
			int theirs = -1;
			if (from != nullptr && (from->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) { // +0x14
				theirs = MapClass::Instance.GetMovementZoneType(static_cast<FootClass *>(from)->LastMapCoords,
					static_cast<MovementZone>(from->GetTechnoType()->MovementZone), false);
			}
			if (mine != theirs) {
				SetDestination(from, true); // slot 288
				return RadioCommand::AnswerLoading;
			}
			if (Destination == nullptr && cell->Land == LandType::Water) { // +0xEC
				SetDestination(from, true);
				return RadioCommand::AnswerLoading;
			}
		}
		// Room for it: the vehicle's own answer is dropped; standing still,
		// not busy (+0x6AF) and not tethered, it asks the passenger whether
		// it moves and, on yes, tells it to come to the vehicle (unlinking
		// when that is refused). Otherwise FootClass's answer.
		if (Type->Passengers > 0 && Fits(Type, Library::Points
				? Library::Gamma11::Passenger_Load(Type, Passengers.NumPassengers, Passengers.GetTotalSize())
				: Passengers.GetTotalSize(), from)) {
			FootClass::ReceiveCommand(from, command, data);
			bool const still = Locomotor == nullptr || !Locomotor->Is_Moving(); // COM error in the original
			if (still && !unknown_bool_6AF && !IsTether // +0x6AF; +0x418
				&& SendCommand(RadioCommand::QueryMoving, from) == RadioCommand::AnswerPositive) {
				data = this;
				if (SendCommandWithData(RadioCommand::RequestMoveTo, data, from) != RadioCommand::AnswerPositive) { // slot 159
					SendCommand(RadioCommand::NotifyUnlink, from);
				}
			}
			return RadioCommand::AnswerPositive;
		}
		break;
	}

	case RadioCommand::QueryCanEnter: {
		// No transport, no one, or a stranger: no answer.
		if (Type->Passengers == 0 || from == nullptr || !Owner->IsAlliedWith(static_cast<ObjectClass const *>(from))) { // +0x5E0; 0x4F9A90
			return RadioCommand::AnswerInvalid;
		}
		if (IsInAir()) { // slot 117
			return RadioCommand::AnswerInvalid;
		}
		if (GetCell()->GetBuilding() != nullptr) { // slot 111; 0x47C520
			return RadioCommand::AnswerInvalid;
		}
		if (from->IsMindControlled()) { // 0x7105E0
			return RadioCommand::AnswerInvalid;
		}
		if ((from->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
			&& static_cast<FootClass *>(from)->ParasiteEatingMe != nullptr) { // +0x694
			return RadioCommand::AnswerInvalid;
		}
		if constexpr (Library::Points) {
			// LIBRARY Beta4 fix 21 (NPatch Extended): not into one a Squid
			// holds.
			if (Library::Beta4::Transport_Held(this)) {
				return RadioCommand::AnswerInvalid;
			}
		}
		// LIBRARY Beta4 fix 61 (NPatch Extended): a controller may.
		if (from->CaptureManager != nullptr && from->CaptureManager->IsControllingSomething() // +0x2BC; 0x4722C0
			&& !(Library::Points && Library::Beta4::Controller_Enters())) {
			return RadioCommand::AnswerInvalid;
		}
		return Fits(Type, Library::Points ? Library::Gamma11::Passenger_Load(Type, Passengers.NumPassengers, Passengers.GetTotalSize())
										 : Passengers.GetTotalSize(), from) ? RadioCommand::AnswerPositive : RadioCommand::AnswerNegative;
	}

	case RadioCommand::RequestCompleteEnter:
		// The passenger is in: a full transport closes its door. Answers
		// YRpp's unknown_5 ("attach to transport"); FootClass is not asked.
		if ((Library::Points ? Library::Gamma11::Passenger_Load(Type, Passengers.NumPassengers, Passengers.GetTotalSize())
							 : Passengers.GetTotalSize()) == Type->Passengers) { // +0x114, 0x473460; +0x5E0
			UnloadTimer.StartTimer10(Type->DeployTime); // +0x350; +0x3C8; 0x4A5240
		}
		return RadioCommand::unknown_5;

	case RadioCommand::RequestDockRefinery:
		FootClass::ReceiveCommand(from, command, data);
		if (!unknown_bool_6AF && PrimaryFacing.Current().Raw != 0x4000) { // +0x6AF; +0x388, 0x4C93D0
			// Turns to face the dock (0x4000). The DirStruct's padding word
			// is the high half of `from` in the original; it carries
			// nothing. The executable raises a COM error for a missing
			// locomotor; nothing turns here.
			if (Locomotor != nullptr) {
				DirStruct facing;
				facing.Raw = 0x4000;
				facing.Padding = 0;
				Locomotor->Do_Turn(facing); // ILocomotion slot 19
			}
			return RadioCommand::AnswerPositive;
		}
		if (Locomotor == nullptr || !Locomotor->Is_Moving()) { // COM error in the original
			TechnoClass * const link = static_cast<RadioClass const *>(this)->GetNthLink(0); // 0x65AD30
			if (IsTether && link != nullptr && link->WhatAmI() == AbstractType::Building // +0x418; slot 11
				&& GetCurrentMission() == Mission::Enter) {
				SendCommand(RadioCommand::RequestCompleteEnter, link);
			}
		}
		return RadioCommand::AnswerPositive;

	case RadioCommand::NotifyLeave:
		// A harvester (or weeder) leaving the refinery after unloading
		// moves off and goes back to harvesting.
		if ((Type->Harvester || Type->Weeder) && Unloading) { // +0xE0E, +0xE0F; +0x6D1
			Unloading = false;
			CoordStruct const nowhere{InitialValues::g_b1cfe8, InitialValues::g_b1cfec, InitialValues::g_b1cff0}; // 0xB1CFE8
			Scatter(nowhere, true, false); // slot 93
			QueueMission(Mission::Harvest, false);
			if (ReadyToNextMission()) { // slot 128
				NextMission();          // slot 123
			}
		}
		break;

	case RadioCommand::QueryCanTote: {
		// May a carryall pick it up?
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 Carryall.SizeLimit, Carryall.Allowed (Ares
			// 0.2): not one this carryall may lift.
			if (!Library::Gamma2::May_Tote(from, this)) {
				return RadioCommand::AnswerNegative;
			}
		}
		if (IsInAir()) { // slot 117
			return RadioCommand::AnswerInvalid;
		}
		CoordStruct where;
		CoordStruct const * const destination = GetDestination(&where, nullptr); // slot 19
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{destination->X, destination->Y}); // 0x565730
		if ((cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0 && !IsOnBridge(nullptr)) { // +0x140; slot 47
			return RadioCommand::AnswerNegative;
		}
		if (GetCurrentMission() == Mission::Unload) {
			return RadioCommand::AnswerNegative;
		}
		if (IsTether) { // +0x418
			return RadioCommand::AnswerNegative;
		}
		return TubeIndex != -1 ? RadioCommand::AnswerNegative : RadioCommand::AnswerPositive; // +0x684
	}

	default:
		break;
	}
	return FootClass::ReceiveCommand(from, command, data); // 0x4D8FB0
}

// gamemd 0x746750 UnitClass::IsDisguisedAs(HouseClass *) const
bool UnitClass::IsDisguisedAs(HouseClass * house) const
{
	if (!IsDisguised()) { // slot 49
		return false;
	}
	CoordStruct where;
	GetCoords(&where); // slot 18
	// Each lepton coordinate divided by 256 toward zero (cdq, and 0xFF,
	// add, sar 8).
	CellStruct const cellAt{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
	CellClass * const cell = MapClass::Instance.GetCellAt(cellAt); // 0x87F7E8; 0x5657A0
	if (Owner->IsAlliedWith(house)) { // +0x21C; 0x4F9A50
		return false;
	}
	if (cell->DisguiseSensors_InclHouse(static_cast<unsigned>(house->ArrayIndex))) { // +0x30; 0x4870F0
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): not to the observer.
		if (Library::Delta4::Observer_House(house)) {
			return false;
		}
	}
	HouseClass * const shown = DisguisedAsHouse; // +0x51C
	return shown == house || shown == nullptr || house->IsAlliedWith(shown); // 0x4F9A50
}

// gamemd 0x7447A0 UnitClass::Mission_Attack() (?)
int UnitClass::Mission_Attack()
{
	return FootClass::Mission_Attack(); // jmp 0x4D4DC0
}

// gamemd 0x740810 UnitClass::Mission_Guard()
int UnitClass::Mission_Guard()
{
	// Rate (minutes) times 900, chopped (0x5B3A00; +0x10; 0x7E27F8;
	// 0x7C5F00), plus 0 to 2 from the scenario's generator (0x65C7E0).
	auto const rateAndChance = [this]() {
		int const delay = FPU::Ftol(FPU::Chop_Multiply(GetMissionControl()->Rate, 900.0));
		return ScenarioClass::Instance->Random.RandomRanged(0, 2) + delay;
	};

	// A slave miner sends its slaves out again once the kick delay has
	// passed since the mission began.
	// LIBRARY Gamma12 Harvester.KickDelay= (Ares 3.0).
	if (SlaveManager != nullptr // +0x2D8
		&& (Library::Points ? Library::Gamma12::Kick_Due(this, CurrentMissionStartTime)
							: RulesClass::Instance->SlaveMinerKickFrameDelay + CurrentMissionStartTime < Unsorted::CurrentFrame) // +0x1790; +0xC0
		&& SlaveManager->ShouldWakeUpNow()) { // 0x6B1020
		SlaveManager->StartScanning(); // 0x6B0CC0
		return rateAndChance();
	}

	if (Type->Harvester || Type->Weeder) { // +0x6C4; +0xE0E, +0xE0F
		if (!Owner->IsControlledByHuman()) { // +0x21C; 0x50B730
			// A computer house's harvester goes harvesting when its house
			// owns a building it docks at, but an ore harvester not while
			// its house is short of ore (then the next checks).
			for (int i = 0; i < Type->Dock.Count; ++i) { // +0x3E8 (Items +0x3EC, Count +0x3F8), re-read each step
				if (Owner->OwnedBuildingTypes.GetItemCount(Type->Dock.Items[i]->ArrayIndex) > 0) { // +0x5500; +0xDF8; 0x49FAE0
					if (!Type->Harvester || !Owner->IsTiberiumShort) { // +0x242
						QueueMission(Mission::Harvest, false); // slot 122
						return 1;
					}
					break;
				}
			}
		} else if (Type->Teleporter // +0xCD4
			// LIBRARY Delta6 (Phobos 0.5's fix): any miner beside its own
			// refinery goes back, as a chrono miner does; in gamemd one
			// that ran out of ore idles there for good (it docks, finds
			// none, moves off the refinery and guards).
			|| (Library::Points && Library::Delta6::In_Series())) {
			// A human player's chrono miner beside a refinery of its own
			// house (north first, clockwise) goes harvesting.
			CellClass * const cell = GetCell(); // slot 111
			for (int i = 0; i < 8; ++i) {
				ObjectClass * const object = cell->GetNeighbourCell(static_cast<FacingType>(i))->GetBuilding(); // 0x481810; 0x47C520
				BuildingClass * const building = static_cast<BuildingClass *>(object);
				if (building != nullptr && building->Type->Refinery && building->Owner == Owner) { // +0x520, +0x16BB; +0x21C
					QueueMission(Mission::Harvest, false); // slot 122
					return 1;
				}
			}
			// So does a full one whose locomotor is moving (a null locomotor
			// raises E_POINTER); in Delta 6 still only a chrono miner.
			bool full = Type->Teleporter && GetStoragePercentage() == 1.0; // slot 173; fcompl 0x7E1718
			if (full) {
				if constexpr (Fixes::Enabled) {
					// FIX UnitGuardNoLocomotor: the executable raises a COM
					// error (0x7DC720, E_POINTER) for a missing locomotor;
					// this counts it as not moving.
					full = Locomotor != nullptr;
				} else if (Locomotor == nullptr) { // +0x674
					ComSupport::Issue_Error(ComSupport::PointerError);
				}
			}
			if (full && Locomotor->Is_Moving()) { // ILocomotion slot 4
				QueueMission(Mission::Harvest, false);
				return 1;
			}
		}
	}

	// A vehicle that deploys into a construction yard ([General]
	// BuildConst), of a computer house that builds its base by itself,
	// unloads (deploys).
	BuildingTypeClass * const deploysInto = Type->DeploysInto; // +0x404
	if (deploysInto != nullptr) {
		DynamicVectorClass<BuildingTypeClass *> const & yards = RulesClass::Instance->BuildConst; // +0x8AC
		for (int i = 0; i < yards.Count; ++i) {
			if (yards.Items[i] == deploysInto) {
				if (Owner->AutoBaseBuilding && !Owner->IsControlledByHuman()) { // +0x1F3; 0x50B730
					QueueMission(Mission::Unload, false); // slot 122
					return rateAndChance();
				}
				break;
			}
		}
	}

	// A weeder told to harvest (TeamClass::LiberateMember sets the flag).
	if (Type->Weeder && unknown_bool_6B8) { // +0x6B8
		unknown_bool_6B8 = false;
		QueueMission(Mission::Harvest, false);
	}
	return FootClass::Mission_Guard(); // 0x4D5070
}

// gamemd 0x740A90 UnitClass::Mission_Move()
int UnitClass::Mission_Move()
{
	IsHarvesting = false; // +0x6D2
	if (!Deployed && !Deploying && !Undeploying) { // +0x6E0, +0x6E1, +0x6E2
		if (!UnloadTimer.AreStates00()) { // +0x350; 0x4A51D0
			UnloadTimer.StartTimer10(Type->DeployTime); // +0x6C4, +0x3C8; 0x4A5240
		}
		return FootClass::Mission_Move(); // 0x4D4200
	}
	QueueMission(Mission::Guard, false); // slot 122
	return 1;
}

// gamemd 0x740EF0 UnitClass::Mission_Repair()
int UnitClass::Mission_Repair()
{
	DynamicVectorClass<BuildingTypeClass *> const * const bays = &RulesClass::Instance->RepairBay; // 0x8871E0; +0x850
	BuildingClass * const bay = TryNearestDockBuilding(bays, 0, 0); // slot 330
	IsHarvesting = false; // +0x6D2
	if (bay == nullptr) {
		if (TryNearestDockBuilding(bays, 0, 1) != nullptr) { // slot 330
			EnterIdleMode(false, true); // slot 289
		}
	} else if (SendCommand(RadioCommand::RequestLink, bay) == RadioCommand::AnswerPositive) { // slot 158
		QueueMission(Mission::Enter, false); // slot 122
		return 1;
	}
	// Rate (minutes) times 900, chopped (0x5B3A00; +0x10; 0x7E27F8; 0x7C5F00).
	return FPU::Ftol(FPU::Chop_Multiply(GetMissionControl()->Rate, 900.0));
}

// gamemd 0x740E50 UnitClass::GetPipFillLevel() const (?)
int UnitClass::GetPipFillLevel() const
{
	return TechnoClass::GetPipFillLevel(); // jmp 0x708C30
}

// gamemd 0x743190 UnitClass::GreatestThreat(unsigned, CoordStruct *, bool)
AbstractClass * UnitClass::GreatestThreat(unsigned threat, CoordStruct * coords, bool onlyTargetHouseEnemy)
{
	if (Owner->IsControlledByHuman() && Type->DeployToFire) { // +0x21C, 0x50B730; +0x6C4, +0xE12
		return nullptr;
	}
	// Unless `threat` already names one of the kinds 0x1B978 covers, the
	// weapons' allowed threats are added: the current turret's for a
	// multi-turret type that is not Gattling, else those of weapon slots
	// 0 and 1 that hold a weapon (each slot asked twice, as in the
	// original).
	if ((threat & 0x1B978u) == 0) {
		if (HasMultipleTurrets() && !Type->IsGattling) { // 0x70DC60; +0xCD5
			// The turret's weapon read without a null check (a crash for an
			// empty slot).
			WeaponStruct const * const turret = GetWeapon(GetMultiTurretWeaponNumber()); // 0x70DD20; slot 254
			if constexpr (Fixes::Enabled) {
				// FIX UnitThreatEmptyTurret: the executable asks the turret
				// weapon's type for its threats unchecked (through null for
				// an empty slot); this adds nothing for it.
				threat |= ThreatsOf(turret);
			} else {
				threat |= turret->WeaponType->AllowedThreats(); // 0x772A90
			}
		} else {
			if (GetWeapon(0)->WeaponType != nullptr) { // slot 254
				threat |= GetWeapon(0)->WeaponType->AllowedThreats(); // 0x772A90
			}
			if (GetWeapon(1)->WeaponType != nullptr) {
				threat |= GetWeapon(1)->WeaponType->AllowedThreats();
			}
		}
	}
	return FootClass::GreatestThreat(threat, coords, onlyTargetHouseEnemy); // 0x4D9920
}

// gamemd 0x746100 UnitClass::Receive_Notice(int, int) (?)
bool UnitClass::Receive_Notice(int code, int value)
{
	// The executable never reads `value`.
	(void)value;
	if ((Type->BalloonHover || Type->JumpJet) && code == 0x117B) { // +0x6C4; +0xD6A, +0xD94
		if (HasAnyLink()) { // 0x65AE30
			SendToFirstLink(RadioCommand::NotifyUnloaded); // slot 157, 8
			if constexpr (Library::Points) {
				// LIBRARY Delta4 (Phobos 0.4): a jumpjet harvester out of its
				// war factory goes mining, as a driving one does.
				if (Library::Delta4::Mines_On_Leaving(this)) {
					QueueMission(Mission::Harvest, true); // slot 122
					return true;
				}
			}
			if (ArchiveTarget != nullptr && ArchiveTarget != Destination) { // +0x218, +0x5A4
				SetDestination(ArchiveTarget, true); // slot 288
				return true;
			}
			AbortMotion(); // 0x4DF0D0
			CoordStruct const nowhere{InitialValues::g_b1cfe8, InitialValues::g_b1cfec, InitialValues::g_b1cff0}; // 0xB1CFE8
			Scatter(nowhere, true, false); // slot 93
			return true;
		}
	}
	if (Type->Crashable && code == 0x117C) { // +0xD95
		SetHeight(0); // slot 115
		if (!Type->BalloonHover) { // +0xD6A
			Explode(); // 0x738680
			if constexpr (Library::Points) {
				// LIBRARY Beta4 fix 13 (NPatch Extended): a helicopter's
				// DeathWeapon too.
				if (Library::Beta4::Crash_Death_Weapon(Type)) {
					FireDeathWeapon(0);
				}
			}
		} else {
			FireDeathWeapon(0); // 0x70D690
		}
		UnInit(); // slot 62
		return true;
	}
	// Whatever the code (also 0x117B or 0x117C when the cases above did
	// not take it).
	if (!IsAttackedByLocomotor) { // +0x6AD
		return false;
	}
	RulesClass * const rules = RulesClass::Instance; // 0x8871E0
	int const strength = rules->CurrentStrengthDamage ? Health : Type->Strength; // +0xF68; +0x6C; +0xA0
	// fild, fmul DWORD (the float multiplier), _ftol.
	int damage = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(strength), rules->FallingDamageMultiplier)); // +0xF64; 0x7C5F00
	if (damage < 0) {
		damage = 0;
	}
	TechnoClass * const firer = BeingManipulatedBy != nullptr ? BeingManipulatedBy : this; // +0x428
	// The first bullet carries CrushWarhead (AircraftClass's both carry
	// C4Warhead); CreateBullet takes the target in EDX: the vehicle; the
	// projectile of DeathWeapon (+0xFDC, +0xA0) is read unchecked.
	BulletClass * bullet = rules->DeathWeapon->Projectile->CreateBullet(this, firer, damage, rules->CrushWarhead, 0,
		true); // +0xFAC; 0x46B050
	CoordStruct center;
	CoordStruct ground = *GetCoords(&center); // slot 18
	ground.Z -= GetHeight();                  // slot 114
	if (bullet != nullptr) {
		bullet->Limbo();          // slot 53
		bullet->Detonate(ground); // 0x4690B0
		bullet->Release();        // IUnknown slot 2
	}
	if (BeingManipulatedBy != nullptr) {
		RegisterDestruction(BeingManipulatedBy); // slot 56
	} else if (ChronoWarpedByHouse != nullptr) { // +0x42C
		RegisterKill(ChronoWarpedByHouse); // slot 57
	}
	CoordStruct const at = *GetCoords(&center);
	// The rules read again for the second, which carries C4Warhead.
	bullet = RulesClass::Instance->DeathWeapon->Projectile->CreateBullet(this, firer, damage,
		RulesClass::Instance->C4Warhead, 0, true); // +0xFA8
	if (bullet != nullptr) {
		bullet->Limbo();
		bullet->Detonate(at);
		bullet->Release();
	}
	UnInit(); // slot 62
	return true;
}

// gamemd 0x7463A0 UnitClass::SetOwningHouse(HouseClass *, bool)
bool UnitClass::SetOwningHouse(HouseClass * house, bool announce)
{
	(void)announce; // not passed on: FootClass's body always announces
	if (house == Owner) { // +0x21C
		return false;
	}
	// Quirk: this vehicle's own IsFollowerCar is cleared; the car behind
	// it changes sides too and is linked up again.
	UnitClass * const follower = FollowerCar; // +0x6C8
	IsFollowerCar = false;                    // +0x6D0
	if (follower != nullptr) {
		follower->SetOwningHouse(house, true); // slot 245
		FollowerCar = follower;
		follower->IsFollowerCar = true;
	}
	return FootClass::SetOwningHouse(house, true); // 0x4DBED0
}

// gamemd 0x746420 UnitClass::ReceiveGunner(FootClass *)
void UnitClass::ReceiveGunner(FootClass * gunner)
{
	// An IFV takes the gunner's temporal weapon at work over (its owner
	// becomes the vehicle; weapon slot 7), rearming as the gunner was.
	TemporalClass * const temporal = gunner->TemporalImUsing; // +0x274
	if (temporal != nullptr) {
		bool const rearming = gunner->RearmTimer.GetTimeLeft() != 0; // +0x2EC, inline
		TemporalImUsing = temporal;
		temporal->Owner = this; // +0x24
		gunner->TemporalImUsing = nullptr;
		SetCurrentWeaponNumber(7); // 0x70DC70
		if (rearming) {
			++CurrentBurstIndex; // +0x3B8
			// The original also copies an uninitialized local into the
			// timer's Clock word (+0x2F0); not reproduced.
			RearmTimer.Start(GetROF(7)); // slot 198; 0xA8ED84
		}
	}
	SetCurrentWeaponNumber(gunner->GetTechnoType()->IFVMode); // slot 33; +0x688; 0x70DC70
}

// gamemd 0x7464E0 UnitClass::RemoveGunner(FootClass *)
void UnitClass::RemoveGunner(FootClass * gunner)
{
	// The temporal weapon at work goes back to the gunner (one whose
	// target is still held lets go of it), rearming as the vehicle was.
	if (gunner != nullptr && TemporalImUsing != nullptr) { // +0x274
		bool const rearming = RearmTimer.GetTimeLeft() != 0; // +0x2EC, inline
		gunner->TemporalImUsing = TemporalImUsing;
		TemporalImUsing->Owner = gunner; // +0x24
		TemporalImUsing = nullptr;
		if (gunner->TemporalImUsing != nullptr && gunner->TemporalImUsing->Target != nullptr) { // +0x28
			gunner->TemporalImUsing->LetGo(); // 0x71ABC0
		}
		if (rearming) {
			++gunner->CurrentBurstIndex; // +0x3B8
			// The Clock word gets an uninitialized local in the original;
			// not reproduced.
			gunner->RearmTimer.Start(gunner->GetROF(0)); // slot 198
		}
	}
	SetCurrentWeaponNumber(0); // 0x70DC70
}

// gamemd 0x7416A0 UnitClass::TryCrushCell(CellStruct const &, bool)
bool UnitClass::TryCrushCell(CellStruct const & cell, bool warn)
{
	CellClass * const target = MapClass::Instance.GetCellAt(cell); // 0x87F7E8; 0x5657A0
	// On the bridge over the cell: at a bridgehead, when the vehicle is on
	// a bridge or its own cell lies four levels above the target's.
	bool alt = false;
	if ((target->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) { // +0x140
		if (OnBridge) { // +0x8C
			alt = true;
		} else {
			CoordStruct here;
			GetCoords(&here); // slot 18
			CellStruct const under{static_cast<short>(here.X / 256), static_cast<short>(here.Y / 256)};
			if (MapClass::Instance.GetCellAt(under)->Level == target->Level + 4) { // +0x11B
				alt = true;
			}
		}
	}
	if (!Type->Crusher && !HasAbility(0x11)) { // +0x6C4, +0xD28; 0x70D0D0 (ability 17)
		return false;
	}
	CoordStruct const nowhere{InitialValues::g_b1cfe8, InitialValues::g_b1cfec, InitialValues::g_b1cff0}; // 0xB1CFE8
	if (warn) {
		// Warned only: the soldiers on the cell (or on its bridge) scatter.
		unsigned const occupied = alt ? target->AltOccupationFlags : target->OccupationFlags; // +0x128 / +0x124
		if ((occupied & 0x1Fu) != 0) {
			target->ScatterContent(nowhere, true, false, alt); // 0x481670
		}
		return false;
	}
	bool crushed = false;
	bool crushedVehicle = false;
	ObjectClass * object = alt ? target->AltObject : target->FirstObject; // +0xE8 / +0xE4
	while (object != nullptr) {
		ObjectClass * next = object->NextObject; // +0x30
		// Crushable by this vehicle, not an ally's (unless this is a
		// train), less than 0x80 leptons away and not falling.
		if (!object->IsCrushable(this)) { // 0x5F6CD0
			object = next;
			continue;
		}
		if (Owner->IsAlliedWith(static_cast<ObjectClass const *>(object)) && !Type->IsTrain) { // 0x4F9A90; +0xC94
			object = next;
			continue;
		}
		CoordStruct there;
		object->GetCoords(&there); // slot 18
		if (DistanceFromSquared(there) >= 0x4000 || object->IsFallingDown) { // 0x5F6560; +0x8D
			object = next;
			continue;
		}
		bool refused = false; // Gamma 2: a thief that may not take it
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 Hijackers (Ares 0.2): one that may not take
			// it is run over.
			refused = object->WhatAmI() == AbstractType::Infantry
				&& Library::Gamma2::Hijack_Refused(static_cast<InfantryClass *>(object), this);
		}
		if (object->WhatAmI() == AbstractType::Infantry // slot 11
			&& static_cast<InfantryClass *>(object)->Type->VehicleThief // +0x6C0, +0xEC6
			&& static_cast<FootClass *>(object)->Destination == this // +0x5A4
			&& !Type->IsTrain && !refused) {
			// A hijacker on its way into this vehicle takes it over instead.
			TechnoClass * const thief = static_cast<TechnoClass *>(object);
			IsOwnedByCurrentPlayer = thief->IsOwnedByCurrentPlayer; // +0x41A
			if constexpr (Library::Points) {
				// LIBRARY Gamma12 trigger events 70 and 69 (Ares 3.0).
				Library::Gamma12::Raise_Vehicle_Taken(this, thief->Owner);
			}
			Disappear(false);                                       // slot 55
			HouseClass * house = thief->Owner;
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 Hijackers (Ares 0.2): mind control.
				house = Library::Gamma2::Begin_Hijack(static_cast<InfantryClass *>(thief), this);
			}
			SetOwningHouse(house, true);                            // slot 245; +0x21C
			if constexpr (Library::Points) {
				Library::Gamma2::Hijacked(static_cast<InfantryClass *>(thief), this);
			}
			thief->UnInit();                                        // slot 62
		} else {
			crushed = true;
			if (object->WhatAmI() == AbstractType::Unit) {
				crushedVehicle = true;
			}
			CoordStruct const where = Location; // +0x9C
			VocClass::PlayAt(object->GetType()->CrushSound, where, nullptr); // slot 34, +0x1F0; 0x7509E0
			if constexpr (Library::Points) {
				// LIBRARY Gamma7 CrushDamage= (Ares 0.A): noted, dealt below.
				Library::Gamma7::Note_Crush(object);
			}
			object->Destroy();                 // slot 92
			object->RegisterDestruction(this); // slot 56
			object->Mark(MarkType::Up);        // slot 73
			object->Limbo();                   // slot 53
			object->UnInit();                  // slot 62
		}
		object = next;
	}
	if (crushed) {
		Uncloak(false); // slot 279
		// A vehicle that crushed another rocks forward (from rest). LIBRARY
		// Delta4 TiltsWhenCrushes.Vehicles=, CrushForwardTiltPerFrame=
		// (Phobos 0.4).
		if (crushedVehicle && RockingForwardsPerFrame == 0.0f // +0x334; 0x7E1748
			&& !(Library::Points && !Library::Delta4::Tilts_When_Crushing(this, true, true))) {
			RockingForwardsPerFrame = Library::Points ? Library::Delta4::Crush_Tilt(this, -0.05f) : -0.05f; // 0xBD4CCCCD
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma7 CrushDamage= (Ares 0.A): the crushed hurt this.
		Library::Gamma7::Crush_Hurt(this);
	}
	// `ret 8`: the register that carries the answer is left as the last
	// call left it; false here.
	return false;
}

#include "ground/groundtype.h"
#include "runtime/structures.h"

namespace {

// A direction of 65536 as one of 256, rounded, as the signed byte the
// original compares (movsbl): ((raw >> 7) + 1) >> 1, low byte.
int SignedDirection256(unsigned raw)
{
	return static_cast<signed char>(static_cast<unsigned char>((((raw & 0xFFFFu) >> 7) + 1) >> 1));
}

} // namespace

// gamemd 0x740B60 UnitClass::vt_entry_304(ObjectClass *, CellStruct *)
int UnitClass::vt_entry_304(ObjectClass * object, CellStruct * cell)
{
	// The way to prefer: toward `object` (Direction_Between from this
	// one's coordinates to the object's), or without one the reverse of
	// the body's facing (+0x7FFF).
	unsigned raw = 0;
	if (object != nullptr) {
		CoordStruct there;
		CoordStruct const & to = *object->GetCoords(&there); // slot 18
		CoordStruct here;
		CoordStruct const & from = *GetCoords(&here);
		DirStruct direction;
		raw = Direction_Between(&direction, from, to)->Raw; // 0x4265B0
	} else {
		raw = static_cast<unsigned short>(PrimaryFacing.Current().Raw + 0x7FFF); // +0x388; 0x4C93D0
	}
	int const preferred = SignedDirection256(raw);

	// The best score so far; -1 also means none yet (a score of exactly
	// -1 is replaced by the next one, as in the original).
	int best = -1;
	int bestDirection = 0;
	for (int i = 0; i < 8; ++i) {
		CellStruct mine;
		GetMapCoords(&mine); // slot 110
		CellStruct const offset = Unsorted::AdjacentCell[i & 7]; // 0x89F688
		CellStruct const neighbour{static_cast<short>(mine.X + offset.X), static_cast<short>(mine.Y + offset.Y)};
		int score = -128;
		if (object != nullptr) {
			// IsCellOccupied (slot 107) with this unit's level, no source
			// cell and the alternative flag set.
			int const level = GetCellLevel(); // 0x5F5F00
			CellClass * const target = MapClass::Instance.GetCellAt(neighbour); // 0x5657A0
			if (object->IsCellOccupied(target, static_cast<FacingType>(i), level, nullptr, true) == 0) {
				score = 128;
			} else {
				CellStruct at;
				object->GetMapCoords(&at); // slot 110
				if (at.X == neighbour.X && at.Y == neighbour.Y) {
					score = 128;
				}
			}
		} else {
			CellClass * const target = MapClass::Instance.GetCellAt(neighbour);
			unsigned const flags = target->OccupationFlags & 0xFFu; // +0x124, the low byte
			// fcomps with 0.0f (0x7E1748): a NaN counts as equal.
			float const footCost = GroundType::Array[static_cast<int>(target->Land)].Cost[0]; // +0xEC; 0x89EA40
			bool const impassable = footCost == 0.0f || footCost != footCost;
			if (!impassable && (flags & 0xE0u) == 0 && (flags & 0x1Fu) != 0x1Fu) {
				// The nearest techno to the cell's corner (asked twice).
				if (target->FindTechnoNearestTo(Point2D{0, 0}, false, nullptr) == nullptr) { // 0x47C3D0
					score = 128;
				} else if (Owner->IsAlliedWith(target->FindTechnoNearestTo(Point2D{0, 0}, false, nullptr))) { // +0x21C; 0x4F9A90
					score = 128;
				}
			}
		}
		// Less the distance between the directions as signed bytes (not
		// wrapped around), and 100 more for direction 4.
		int const direction = SignedDirection256(static_cast<unsigned>(i) << 13);
		int const away = direction - preferred;
		score -= away < 0 ? -away : away;
		if (i == 4) {
			score -= 100;
		}
		if (best == -1 || score > best) {
			best = score;
			bestDirection = i;
		}
	}

	// The empty cell (0xB1CFB8, never written) and 4 unless a neighbour
	// scored above zero: then that cell and the direction back from it.
	static int const Back[8] = {4, 5, 6, 7, 0, 1, 2, 3}; // 0x8458D0
	*cell = CellStruct{InitialValues::g_b1cfb8, InitialValues::g_b1cfba};
	int answer = 4;
	if (best > 0) {
		CellStruct mine;
		GetMapCoords(&mine);
		CellStruct const offset = Unsorted::AdjacentCell[bestDirection & 7];
		*cell = CellStruct{static_cast<short>(mine.X + offset.X), static_cast<short>(mine.Y + offset.Y)};
		answer = Back[bestDirection];
	}
	if (Type->IsTrain) { // +0x6C4, +0xC94
		// The body's facing as one of 8, rounded.
		answer = static_cast<int>(((static_cast<unsigned>(PrimaryFacing.Current().Raw) >> 12) + 1) >> 1) & 7;
	}
	return answer;
}

// gamemd 0x744100 UnitClass::Mission_AreaGuard()
int UnitClass::Mission_AreaGuard()
{
	// LIBRARY Gamma12 Harvester.KickDelay= (Ares 3.0).
	if (SlaveManager != nullptr // +0x2D8
		&& (Library::Points ? Library::Gamma12::Kick_Due(this, CurrentMissionStartTime)
							: RulesClass::Instance->SlaveMinerKickFrameDelay + CurrentMissionStartTime < Unsorted::CurrentFrame) // +0x1790; +0xC0
		&& SlaveManager->ShouldWakeUpNow()) { // 0x6B1020
		SlaveManager->StartScanning(); // 0x6B0CC0
		// Rate (minutes) times 900, chopped (0x5B3A00; +0x10; 0x7E27F8;
		// 0x7C5F00), then 0 to 2 from the scenario's generator (0x65C7E0).
		int const delay = FPU::Ftol(FPU::Chop_Multiply(GetMissionControl()->Rate, 900.0));
		return ScenarioClass::Instance->Random.RandomRanged(0, 2) + delay;
	}
	return FootClass::Mission_AreaGuard(); // 0x4D6AA0
}
