#include "aircraft/aircraftclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/delta4.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "team/teamclass.h"
#include "types/technotypeclass.h"

// gamemd 0x41AA80 AircraftClass::SetDestination(AbstractClass *, bool)
void AircraftClass::SetDestination(AbstractClass * destination, bool unknown)
{
	if (destination == nullptr) {
		FootClass::SetDestination(nullptr, unknown); // 0x4D94B0; the cell check below is skipped
		return;
	}
	if (destination->IsInAir()) { // slot 21
		FootClass::SetDestination(nullptr, unknown);
		return;
	}
	AbstractClass * target = destination;
	if (destination->WhatAmI() == AbstractType::Building
		&& (GetCurrentMission() == Mission::Enter || QueuedMission == Mission::Enter)) { // slot 97; +0xB4
		auto * const building = static_cast<BuildingClass *>(destination);
		BuildingTypeClass const * const type = building->Type; // +0x520
		if (!HasAnyLink()) { // 0x65AE30
			if (!building->HasFreeLink(this)) { // 0x65ADF0
				SetArchiveTarget(destination); // 0x70C610
				if (type->Helipad) { // +0x16CB
					BuildingClass * const dock = TryNearestDockBuilding(&Type->Dock, 0, 0); // slot 330; +0x6C4 +0x3E8
					target = dock;
					SetDestination(nullptr, true); // slot 288
					Mission mission = Mission::Move;
					if (dock != nullptr && SendCommand(RadioCommand::QueryCanEnter, dock) == RadioCommand::AnswerPositive) { // slot 158
						SendCommand(RadioCommand::RequestLink, dock);
						mission = Mission::Enter;
					} else {
						target = Nearby_Dock_Spot(); // 0x41A160
					}
					QueueMission(mission, false); // slot 122
					if (ReadyToNextMission()) { // slot 128
						NextMission(); // slot 123
					}
				}
				if (type->UnitRepair) { // +0x16A9
					QueueUpToEnter = building; // +0x500
					target = nullptr;
				}
			} else {
				if (SendCommand(RadioCommand::RequestLoading, building) != RadioCommand::AnswerPositive) {
					SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
					if (type->UnitRepair || type->UnitReload) { // +0x16A9, +0x16AA
						SetArchiveTarget(building);
						target = nullptr;
					}
				}
				if (!type->UnitRepair && !type->UnitReload) {
					SetArchiveTarget(target);
				} else if (Destination != nullptr) { // +0x5A4
					SetArchiveTarget(Destination);
				}
			}
		} else {
			// Always the building itself (the conversion of a building).
			TechnoClass * const techno = AbstractClass::AsTechno(destination); // 0x40DD70
			if (techno != nullptr) {
				if (!techno->HasFreeLink(this)) {
					SetArchiveTarget(destination);
				} else if (!techno->ContainsLink(this)) { // 0x65AD50
					if (SendToFirstLink(RadioCommand::RequestLoading) == RadioCommand::AnswerPositive) {
						return; // quirk kept: FootClass's body is not called
					}
					SendToFirstLink(RadioCommand::NotifyUnlink);
					if (type->UnitRepair || type->UnitReload) {
						SetArchiveTarget(destination);
						target = nullptr;
					}
				}
			}
		}
	}
	CellClass * const cell = GetCell(); // slot 111
	if ((cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) == 0 && cell->FirstObject != nullptr) { // +0x140; +0xE4
		BuildingClass * pad = nullptr;
		for (ObjectClass * object = cell->FirstObject; object != nullptr; object = object->NextObject) { // +0x30
			if (object != this && object->WhatAmI() == AbstractType::Building) {
				pad = static_cast<BuildingClass *>(object);
				break;
			}
		}
		if (pad == nullptr) {
			FootClass::SetDestination(target, unknown);
			return;
		}
		if (pad->Type->UnitRepair || pad->Type->UnitReload) {
			// A missing locomotor (+0x674) raises E_POINTER (0x7DC720).
			bool power = true;
			if constexpr (Fixes::Enabled) {
				// FIX AircraftPadNoLocomotor: the executable raises
				// E_POINTER (0x7DC720, the game ends) for a missing
				// locomotor; this powers nothing then.
				power = Locomotor != nullptr;
			}
			if (power) {
				if (Locomotor == nullptr) {
					ComSupport::Issue_Error(ComSupport::PointerError);
				}
				if (!Locomotor->Is_Powered() // ILocomotion slot 24
					&& !Owner->IonSensitivesShouldBeOffline()) { // +0x21C; 0x53A130
					Locomotor->Power_On(); // ILocomotion slot 22
				}
			}
			if (GetNthLink(0) == pad && GetNthLink(0) != target) { // 0x65AD30
				SendToFirstLink(RadioCommand::NotifyUnlink);
			}
		}
	}
	FootClass::SetDestination(target, unknown);
}

// gamemd 0x4176F0 AircraftClass::EnterIdleMode(bool, bool)
bool AircraftClass::EnterIdleMode(bool initial, bool unused)
{
	if (MissionIsOverriden()) { // slot 127
		Mission_Revert(); // slot 126
		if (CurrentMission == Mission::Patrol) { // +0xAC
			MissionStatus = 0; // +0xBC
			IsLocked = false;  // +0x6D2
		}
		return false;
	}
	switch (CurrentMission) {
	case Mission::Retreat:
	case Mission::ParadropApproach:
	case Mission::ParadropOverfly:
	case Mission::SpyplaneApproach:
	case Mission::SpyplaneOverfly:
		if (Airstrike == nullptr) { // +0x294
			return false;
		}
		break;
	default:
		break;
	}
	if (QueuedMission == Mission::ParadropApproach || QueuedMission == Mission::SpyplaneApproach) { // +0xB4
		NextMission(); // slot 123
		return false;
	}
	bool const result = FootClass::EnterIdleMode(initial, unused); // 0x4D82B0

	// The house is asked again each time (0x50B730).
	auto const guardMission = [this] {
		return !Owner->IsControlledByHuman() && Team == nullptr && IsArmed() ? Mission::Area_Guard : Mission::Guard; // +0x21C; +0x5D4; slot 171
	};
	Mission mission = guardMission();
	int const landing = Landing_Altitude(); // IFlyControl slot 3 (+0x6C0)
	if (InWhichLayer() == Layer::Ground || GetHeight() <= landing || Type->MissileSpawn) { // slots 30, 114; +0xD68
		if (Spawned) { // +0x3D4
			if (Passengers.GetFirstPassenger() != nullptr) { // +0x118
				mission = Team != nullptr ? Mission::Guard : Mission::Unload;
			} else if (Team == nullptr) {
				SetTarget(nullptr);           // slot 242
				SetDestination(nullptr, true); // slot 288
				mission = Mission::Retreat;
			}
		} else {
			SetDestination(nullptr, true);
			SetTarget(nullptr);
			mission = guardMission();
		}
	} else if (Passengers.GetFirstPassenger() != nullptr) {
		if (!Spawned) {
			SetDestination(Nearby_Dock_Spot(), true); // 0x41A160
			mission = Mission::Move;
		} else if (Team != nullptr) {
			mission = Mission::Guard;
		} else {
			SetDestination(Nearby_Dock_Spot(), true);
			mission = Mission::Unload;
		}
	} else {
		if (((Spawned && Owner->IsControlledByHuman()) || (!Owner->IsControlledByHuman() && Type->Ammo == 0)) // +0x684
			&& Team != nullptr && Team->AreAllMembersInPlayfield()) { // 0x6EC370
			Team->LiberateMember(this, -1, false); // 0x6EA870
		}
		bool toDockSpot = false;
		if (GetWeapon(0)->WeaponType == nullptr) { // slot 254
			if (Team != nullptr) {
				return false;
			}
			toDockSpot = true;
		} else if (Spawned) {
			if (Ammo == 0) { // +0x2FC
				if (Team != nullptr) {
					Team->LiberateMember(this, -1, false);
				}
				SetTarget(nullptr);
				SetDestination(nullptr, true);
				mission = Mission::Retreat;
			} else if (Team == nullptr) {
				mission = Mission::Hunt;
			}
		} else if ((Ammo != 0 && Target != nullptr && GetCurrentMission() == Mission::Attack) // +0x2B4; slot 97
			|| QueuedMission == Mission::Attack) {
			mission = Mission::Attack;
		} else if (IsInAir() && !(Destination != nullptr && CurrentMission == Mission::Enter) // slot 21; +0x5A4
			&& Type->Dock.Count >= 1 && (IsInPlayfield || Team == nullptr)) { // +0x3F8; +0x3D5
			BuildingClass * const dock = TryNearestDockBuilding(&Type->Dock, 0, 0); // slot 330
			SetDestination(nullptr, true);
			if (dock != nullptr && SendCommand(RadioCommand::RequestLink, dock) == RadioCommand::AnswerPositive) { // slot 158
				SetDestination(dock, true);
				mission = Mission::Enter;
			} else if (Type->AirportBound) { // +0xE0D
				// LIBRARY Delta4 (Phobos 0.4.0.1): not while the map's
				// objects are placed (its docks come after it).
				if (!(Library::Points && Library::Delta4::Docks_Not_Placed())) {
					Crash(nullptr); // slot 247
					return false;
				}
			} else {
				toDockSpot = true;
			}
		}
		if (toDockSpot) {
			SetDestination(Nearby_Dock_Spot(), true);
			mission = Mission::Move;
		}
	}
	if (Ammo == 0 && IsArmed() && !HasAnyLink()) { // 0x65AE30
		BuildingClass * const dock = TryNearestDockBuilding(&Type->Dock, 0, 0);
		if (dock != nullptr) {
			SetDestination(dock, true);
			SetTarget(nullptr);
			mission = Mission::Enter;
		} else if (Type->AirportBound && !(Library::Points && Library::Delta4::Docks_Not_Placed())) {
			Crash(nullptr);
			return false;
		}
	}
	if (HasAnyLink()) {
		mission = Mission::Enter;
	}
	QueueMission(mission, false); // slot 122
	if (ReadyToNextMission()) { // slot 128
		NextMission(); // slot 123
	}
	return result;
}

// gamemd 0x4190B0 AircraftClass::ReceiveCommand(TechnoClass *, RadioCommand, AbstractClass *&)
RadioCommand AircraftClass::ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data)
{
	switch (CurrentMission) { // +0xAC
	case Mission::Retreat:
	case Mission::ParadropApproach:
	case Mission::ParadropOverfly:
	case Mission::SpyplaneApproach:
	case Mission::SpyplaneOverfly:
		if (Airstrike == nullptr) { // +0x294
			return RadioCommand::AnswerInvalid;
		}
		break;
	default:
		break;
	}
	// A missing locomotor (+0x674) raises E_POINTER (0x7DC720) at each ask
	// (ILocomotion slot 4, twice below).
	auto const moving = [this] {
		if constexpr (Fixes::Enabled) {
			// FIX AircraftRadioNoLocomotor: the executable raises E_POINTER
			// (0x7DC720, the game ends) for a missing locomotor; this counts
			// it as not moving.
			if (Locomotor == nullptr) {
				return false;
			}
		}
		if (Locomotor == nullptr) {
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
		return Locomotor->Is_Moving();
	};
	switch (command) {
	case RadioCommand::NotifyUnloaded:
		if (Type->Carryall && GetCurrentMission() == Mission::Move && IsTether) { // +0x6C4 +0xDFC; slot 97; +0x418
			if (Passengers.FirstPassenger != nullptr && Passengers.GetFirstPassenger() == from) { // +0x118; 0x473450
				return RadioCommand::AnswerNegative;
			}
			if (Destination == from) { // +0x5A4
				return RadioCommand::AnswerNegative;
			}
		}
		break;
	case RadioCommand::RequestLoading:
		if constexpr (Library::Points) {
			// LIBRARY Gamma7 Passengers.Allowed=, Passengers.Disallowed= (Ares 0.A).
			if (!Library::Gamma7::Passenger_Allowed(Type, from)) {
				return RadioCommand::AnswerNegative;
			}
		}
		if (Type->Passengers > 0 && Passengers.NumPassengers < Type->Passengers) { // +0x5E0; +0x114
			FootClass::ReceiveCommand(from, command, data); // 0x4D8FB0, its answer unused
			if (!moving()) {
				UnloadTimer.StartTimer11(Type->DeployTime); // +0x350; +0x3C8; 0x4A51F0
				if (SendCommand(RadioCommand::QueryMoving, from) == RadioCommand::AnswerPositive) { // slot 158
					data = this;
					if (SendCommandWithData(RadioCommand::RequestMoveTo, data, from) != RadioCommand::AnswerPositive) { // slot 159
						SendCommand(RadioCommand::NotifyUnlink, from);
						return RadioCommand::AnswerPositive;
					}
					// The first link is deselected unchecked.
					TechnoClass * const link = GetNthLink(0); // 0x65AD30
					bool deselect = true;
					if constexpr (Fixes::Enabled) {
						// FIX AircraftRadioNoLink: the executable deselects
						// the first link without checking it is there (a
						// call through null); this skips a missing one.
						deselect = link != nullptr;
					}
					if (deselect) {
						link->Deselect(); // slot 84
					}
				}
			}
			return RadioCommand::AnswerPositive;
		}
		break;
	case RadioCommand::QueryCanEnter:
		if (Type->Passengers == 0 || from == nullptr || !Owner->IsAlliedWith(from)) { // +0x21C; 0x4F9A90
			return RadioCommand::AnswerInvalid;
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma7 Passengers.Allowed=, Passengers.Disallowed= (Ares 0.A).
			if (!Library::Gamma7::Passenger_Allowed(Type, from)) {
				return RadioCommand::AnswerNegative;
			}
		}
		return Passengers.NumPassengers >= Type->Passengers ? RadioCommand::AnswerNegative : RadioCommand::AnswerPositive;
	case RadioCommand::RequestMoveTo: {
		FootClass::ReceiveCommand(from, command, data);
		AbstractClass * const to = data; // read after FootClass's body
		Mission mission = Mission::Move;
		if (to != nullptr && to->WhatAmI() == AbstractType::Building) { // slot 11
			if (SendCommand(RadioCommand::QueryCanEnter, AbstractClass::AsTechno(to)) != RadioCommand::AnswerPositive) { // 0x40DD70
				return RadioCommand::AnswerNegative;
			}
			mission = Mission::Enter;
		}
		QueueMission(mission, false); // slot 122
		SetDestination(to, true);     // slot 288
		NextMission();                // slot 123
		return RadioCommand::AnswerPositive;
	}
	case RadioCommand::QueryMoving:
		FootClass::ReceiveCommand(from, command, data);
		if (!moving() || Destination == nullptr) {
			return RadioCommand::AnswerPositive;
		}
		if (Type->AirportBound && Destination->WhatAmI() == AbstractType::Cell && GetCell() == Destination) { // +0xE0D; slot 111
			return RadioCommand::AnswerPositive;
		}
		return RadioCommand::AnswerNegative;
	case RadioCommand::RequestCompleteEnter:
		if (Passengers.NumPassengers == Type->Passengers) {
			UnloadTimer.StartTimer10(Type->DeployTime); // 0x4A5240
		}
		if (from != nullptr && from->WhatAmI() == AbstractType::Infantry) {
			auto const * const infantry = static_cast<InfantryClass const *>(from);
			if (infantry->Type->Civilian && !infantry->Technician) { // +0x6C0 +0xEC1; +0x6D9
				SetTarget(nullptr);            // slot 242
				SetDestination(nullptr, true); // slot 288
				QueueMission(Mission::Retreat, false);
			}
		}
		return RadioCommand::unknown_5;
	case RadioCommand::NotifyLeave:
		QueueMission(Mission::Move, false);
		SetDestination(Nearby_Dock_Spot(), true); // 0x41A160
		SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
		break;
	case RadioCommand::QueryReadiness:
		if (Target != nullptr) { // +0x2B4
			return RadioCommand::AnswerNegative;
		}
		return Ammo != Type->Ammo ? RadioCommand::AnswerNegative : RadioCommand::AnswerPositive; // +0x2FC; +0x684
	case RadioCommand::RequestReload:
		// Half the type's ammunition, truncated toward zero (cdq; sub; sar).
		if (Ammo >= Type->Ammo / 2 && Target != nullptr) {
			return RadioCommand::AnswerPositive;
		}
		break;
	case RadioCommand::QueryDone:
		return Ammo != Type->Ammo ? RadioCommand::AnswerNegative : RadioCommand::AnswerPositive;
	default:
		break;
	}
	return FootClass::ReceiveCommand(from, command, data);
}
