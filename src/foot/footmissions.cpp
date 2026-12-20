// FootClass's capture, guard and rescue missions (MissionClass slots 133,
// 135 and 150).

#include "foot/footclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "spawn/slavemanagerclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

namespace {

// The mission's rate in frames: the current mission control's Rate (in
// minutes) times 900, chopped (0x5B3A00; +0x10; 0x7E27F8; 0x7C5F00).
int RateFrames(MissionClass const & mission)
{
	return FPU::Ftol(FPU::Chop_Multiply(mission.GetMissionControl()->Rate, 900.0));
}

// The cell under a position, as MapClass::GetTargetCell finds it from X
// and Y (0x565730 on 0x87F7E8).
CellClass * CellUnder(CoordStruct const & coords)
{
	return MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
}

} // namespace

// gamemd 0x4D4B20 FootClass::Mission_Capture()
int FootClass::Mission_Capture()
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma12 team script 67 (Ares 3.0): a soldier sent to take
		// a vehicle keeps on, or goes for the next one, or stops.
		if (Library::Gamma12::Taking_Vehicle(this)) {
			return RateFrames(*this);
		}
		// LIBRARY Delta4 (Phobos 0.4): a building taken off the map is
		// given up.
		Library::Delta4::Drop_Removed(this);
	}
	InfantryClass * const infantry
		= WhatAmI() == AbstractType::Infantry ? static_cast<InfantryClass *>(this) : nullptr; // slot 11
	bool headed = false;
	if (Target != nullptr && Target->WhatAmI() == AbstractType::Building) { // +0x2B4
		if (Destination != nullptr) { // +0x5A4
			headed = true;
		} else if (infantry != nullptr) {
			// A soldier that can do something to a building walks to it.
			InfantryTypeClass const * const type = infantry->Type; // +0x6C0
			if (type->C4 || infantry->HasAbility(14) || infantry->Type->Engineer || infantry->Type->Occupier
				|| infantry->Type->Assaulter || infantry->Type->Infiltrate) { // +0xEC2; 0x70D0D0 (14: C4); +0xEC3, +0xEB4, +0xEB5, +0xEBE
				SetDestination(Target, true); // slot 288
			}
		}
	}
	if (!headed && Destination == nullptr) {
		// Going nowhere: idle, and off a building it stands in.
		EnterIdleMode(false, true); // slot 289
		CoordStruct here;
		GetCoords(&here); // slot 18
		if (CellUnder(here)->GetBuilding() != nullptr) { // 0x47C520
			CoordStruct const zero{InitialValues::g_8b3da8, InitialValues::g_8b3dac, InitialValues::g_8b3db0}; // 0x8B3DA8
			Scatter(zero, true, false); // slot 93
		}
	}
	// A computer player's foot without a target hunts, unless it is a
	// soldier that garrisons buildings.
	if (Target == nullptr && !Owner->IsControlledByHuman() // +0x21C; 0x50B730
		&& (WhatAmI() != AbstractType::Infantry || !static_cast<InfantryClass *>(this)->Type->Occupier)) {
		SetTarget(nullptr); // slot 242
		SetDestination(nullptr, true); // slot 288
		QueueMission(Mission::Hunt, false); // slot 122
	}
	int const delay = RateFrames(*this);
	return ScenarioClass::Instance->Random.RandomRanged(0, 2) + delay; // 0x65C7E0
}

// gamemd 0x4D4DC0 FootClass::Mission_Attack()
int FootClass::Mission_Attack()
{
	if (GetTechnoType()->HoverAttack && GetHeight() == 0) { // slot 33, +0x390; slot 114
		CellStruct near;
		SetDestination(MapClass::Instance.GetCellAt(*NearbyLocation(&near, this)), true); // 0x703590; 0x5657A0; slot 288
	}
	if (unknown_bool_68E) { // +0x68E
		CoordStruct here = Location; // +0x9C
		AbstractClass * const threat = GreatestThreat(1, &here, false); // slot 241
		if (threat != nullptr) {
			SetTarget(threat); // slot 242
			unknown_bool_68E = false;
		}
	}
	if (Target != nullptr) { // +0x2B4
		ApproachTarget(false); // slot 335
	} else {
		EnterIdleMode(false, true); // slot 289
	}
	int const rate = RateFrames(*this);
	int const delay = ScenarioClass::Instance->Random.RandomRanged(0, 2) + rate; // 0x65C7E0
	if (Target == nullptr) {
		return delay;
	}
	if ((WhatAmI() == AbstractType::Infantry && static_cast<InfantryClass *>(this)->Type->CloseRange) // slot 11; +0x6C0, +0x695
		|| (GetWeapon(0)->WeaponType != nullptr && GetWeapon(0)->WeaponType->Range <= 0x200)) { // slot 254; +0xB4
		CoordStruct target;
		Target->GetCoords(&target); // slot 18
		CoordStruct me;
		GetCoords(&me);
		double const dy = static_cast<double>(me.Y - target.Y);
		double const dx = static_cast<double>(me.X - target.X);
		int const distance = FPU::Ftol(Math::sqrt(dx * dx + dy * dy)); // 0x4CAC40; 0x7C5F00
		if (distance <= 0x300 && static_cast<double>(distance) >= 281.6) { // 0x7E9228
			return delay / 2;
		}
	}
	return delay;
}

// gamemd 0x4D9290 FootClass::Mission_Enter()
int FootClass::Mission_Enter()
{
	TechnoClass * partner = GetNthLink(0); // 0x65AD30
	if (partner == nullptr) {
		partner = AbstractClass::AsTechno(ArchiveTarget); // +0x218; 0x40DD70
	}
	if (partner == nullptr) {
		if (!ApproachQueued() // 0x70D8F0
			&& (Destination == nullptr // +0x5A4
				|| (Destination->WhatAmI() != AbstractType::Unit && Destination->WhatAmI() != AbstractType::Aircraft))) { // slot 11, asked twice
			EnterIdleMode(false, true); // slot 289
		}
		NextMission(); // slot 123
	} else if (RadioCommand const answer = SendCommand(RadioCommand::RequestLoading, partner); // slot 158
		answer == RadioCommand::AnswerPositive || IsTether) { // +0x418
		if (Destination == nullptr && unknown_abstract_array_588.Count > 0) { // +0x598
			IPiggyback * piggy = nullptr;
			if (Locomotor != nullptr) { // +0x674
				long const result = LocomotionClass::TryPiggyback(&piggy, &Locomotor); // 0x45AF20
				if (static_cast<int>(result) < 0 && result != static_cast<long>(0x80004002u)) {
					if constexpr (Fixes::Enabled) {
						// FIX FootEnterPiggyQuery: the executable raises the
						// COM error (0x7DC720 with the HRESULT); this does
						// not use the piggy-back.
						if (piggy != nullptr) {
							piggy->Release();
							piggy = nullptr;
						}
					} else {
						ComSupport::Issue_Error(result);
					}
				}
				if (piggy != nullptr && piggy->Is_Ok_To_End()) { // IPiggyback slot 5
					if (Locomotor != nullptr) {
						Locomotor->Release();
					}
					Locomotor = nullptr;
					piggy->End_Piggyback(&Locomotor); // IPiggyback slot 4
				}
			}
			DynamicVectorClass<AbstractClass *> & queue = unknown_abstract_array_588; // +0x588
			if (queue.Count > 0) {
				SetDestination(queue.Items[0], false); // slot 288; +0x58C
				// The first entry leaves the list (in line: the count lowered,
				// the others moved down one).
				if (queue.Count > 0) {
					--queue.Count;
					for (int i = 1; i <= queue.Count; ++i) {
						queue.Items[i - 1] = queue.Items[i];
					}
				}
			}
			if (piggy != nullptr) {
				piggy->Release();
			}
		} else if (GetTechnoType()->Teleporter) { // slot 33; +0xCD4
			AbstractClass * const destination = Destination;
			unknown_5A0 = nullptr;  // +0x5A0
			Destination = nullptr;
			SetDestination(destination, true); // slot 288
		}
	} else if (Library::Points && Library::Delta4::Transport_Coming(answer)) {
		// LIBRARY Delta4 (Phobos 0.4): the transport is on its way (it
		// answered loading): wait, still linked.
	} else {
		SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
		EnterIdleMode(false, true);                  // slot 289
	}
	int const delay = RateFrames(*this);
	return ScenarioClass::Instance->Random.RandomRanged(0, 2) + delay; // 0x65C7E0
}

// gamemd 0x4D5350 FootClass::Mission_Hunt()
int FootClass::Mission_Hunt()
{
	bool found = false;
	if (!GetTechnoType()->StupidHunt) { // slot 33, +0x6D4
		CoordStruct here = Location; // +0x9C
		found = TargetAndEstimateDamage(&here, 0); // slot 231
	}
	if (found) {
		InfantryClass * const infantry
			= WhatAmI() == AbstractType::Infantry ? static_cast<InfantryClass *>(this) : nullptr; // slot 11
		Mission next = Mission::None;
		if (infantry == nullptr) {
			ApproachTarget(false); // slot 335
		} else if (infantry->Type->Engineer && !infantry->Type->C4 && !infantry->HasAbility(14)) { // +0x6C0, +0xEC3, +0xEC2; 0x70D0D0
			SetDestination(Target, true); // slot 288
			next = Mission::Capture;
		} else if ((infantry->Type->C4 || infantry->HasAbility(14)) && Target != nullptr
			&& Target->WhatAmI() == AbstractType::Building) { // +0x2B4
			SetDestination(Target, true);
			next = Mission::Sabotage;
		} else if (infantry->Type->VehicleThief) { // +0xEC6
			SetDestination(Target, true);
			next = Mission::Capture;
		} else {
			SetDestination(nullptr, true);
			ApproachTarget(false);
		}
		if (next != Mission::None) {
			QueueMission(next, false); // slot 122
			if (ReadyToNextMission()) { // slot 128
				NextMission(); // slot 123
			}
		}
	} else if (!Owner->IsControlledByHuman() && SessionClass::Instance.GameMode == 0) { // +0x21C; 0x50B730; 0xA8B238
		CellStruct base = Jumpjet_NoCell; // 0x8B3D88
		HouseClass::CurrentPlayer->GetBaseCenter(&base); // 0xA83D4C; 0x50DEF0
		if (base.X != Jumpjet_NoCell.X || base.Y != Jumpjet_NoCell.Y) {
			if (SlaveManager != nullptr) { // +0x2D8
				SlaveManager->AllGuard(); // 0x6B0C80
			}
			SetDestination(MapClass::Instance.GetCellAt(base), true); // 0x5657A0; slot 288
			QueueMission(Mission::Move, true); // slot 122
		}
	} else {
		UpdateIdleAction(); // slot 286
	}
	int const delay = RateFrames(*this);
	return ScenarioClass::Instance->Random.RandomRanged(0, 2) + delay; // 0x65C7E0
}

// gamemd 0x4D4CB0 FootClass::Mission_Eaten()
int FootClass::Mission_Eaten()
{
	InfantryClass * const infantry
		= WhatAmI() == AbstractType::Infantry ? static_cast<InfantryClass *>(this) : nullptr; // slot 11
	bool headed = false;
	if (Target != nullptr && Target->WhatAmI() == AbstractType::Building) { // +0x2B4
		if (Destination != nullptr) { // +0x5A4
			headed = true;
		} else if (infantry != nullptr
			&& (infantry->Type->C4 || infantry->HasAbility(14) || infantry->Type->Engineer)) { // +0x6C0, +0xEC2; 0x70D0D0; +0xEC3
			SetDestination(Target, true); // slot 288
		}
	}
	if (!headed && Destination == nullptr) {
		EnterIdleMode(false, true); // slot 289
		CoordStruct here;
		GetCoords(&here); // slot 18
		if (CellUnder(here)->GetBuilding() != nullptr) { // 0x47C520
			CoordStruct const zero{InitialValues::g_8b3da8, InitialValues::g_8b3dac, InitialValues::g_8b3db0}; // 0x8B3DA8
			Scatter(zero, true, false); // slot 93
		}
	}
	int const delay = RateFrames(*this);
	return ScenarioClass::Instance->Random.RandomRanged(0, 2) + delay; // 0x65C7E0
}

// gamemd 0x4D4200 FootClass::Mission_Move()
int FootClass::Mission_Move()
{
	if (Destination == nullptr) { // +0x5A4
		bool moving = false;
		if constexpr (Fixes::Enabled) {
			// FIX FootMissionMoveNoLocomotor: the executable raises a COM
			// error (0x7DC720 with E_POINTER) for a foot without a
			// locomotor; this takes it as stopped.
			moving = Locomotor != nullptr && Locomotor->Is_Moving();
		} else {
			if (Locomotor == nullptr) { // +0x674
				ComSupport::Issue_Error(ComSupport::PointerError);
			}
			moving = Locomotor->Is_Moving(); // ILocomotion slot 4
		}
		if (!moving && QueuedMission == Mission::None) { // +0xB4
			EnterIdleMode(false, true); // slot 289
			return 1;
		}
	}
	int const delay = RateFrames(*this);
	return ScenarioClass::Instance->Random.RandomRanged(0, 2) + delay; // 0x65C7E0
}

// gamemd 0x4D5070 FootClass::Mission_Guard()
int FootClass::Mission_Guard()
{
	if (ShouldEnterAbsorber) { // +0x68F
		EnterBioReactor(); // slot 208
		return RateFrames(*this);
	}
	if (ShouldEnterOccupiable) { // +0x690
		EnterBattleBunker(); // slot 210
		return RateFrames(*this);
	}
	if (ShouldGarrisonStructure) { // +0x691
		GarrisonStructure(); // slot 211
		return RateFrames(*this);
	}

	if (Target == nullptr) {
		// An electric-assault foot charges a tesla coil of its own house
		// beside it (north first, then clockwise); otherwise, and when there
		// is none, the idle action.
		bool charged = false;
		if (GetWeapon(1)->WeaponType != nullptr && GetWeapon(1)->WeaponType->Warhead->ElectricAssault) { // slot 254; +0xAC, +0x158
			for (int i = 0; i < 8; ++i) {
				CellStruct here;
				GetMapCoords(&here); // slot 110
				CellStruct const next{static_cast<short>(here.X + Unsorted::AdjacentCell[i & 7].X),
					static_cast<short>(here.Y + Unsorted::AdjacentCell[i & 7].Y)}; // 0x89F688
				ObjectClass * const object = MapClass::Instance.GetCellAt(next)->GetBuilding(); // 0x5657A0; 0x47C520
				if (object == nullptr) {
					continue;
				}
				BuildingClass * const building = static_cast<BuildingClass *>(object);
				// LIBRARY Delta6 (Phobos 0.5's fix): an ally's too.
				if (building->Type->Overpowerable // +0x520, +0x1575
					&& (building->GetOwningHouse() == GetOwningHouse() // slot 15
						|| (Library::Points && Library::Delta6::Charges_Ally(this, building)))) {
					SetTarget(building); // slot 242
					unknown_bool_68E = true; // +0x68E
					QueueMission(Mission::Attack, false); // slot 122
					charged = true;
					break;
				}
			}
		}
		if (!charged) {
			UpdateIdleAction(); // slot 286
		}
	} else if (GetTechnoType()->HoverAttack && GetHeight() == 0) { // slot 33, +0x390; slot 114
		// A hover attacker on the ground with a target lifts off to a
		// place near itself.
		CellStruct near;
		SetDestination(MapClass::Instance.GetCellAt(*NearbyLocation(&near, this)), true); // 0x703590; 0x5657A0; slot 288
	}

	int const delay = RateFrames(*this);
	// A computer player's saboteur goes for the building it targets.
	if (WhatAmI() == AbstractType::Infantry && !Owner->IsControlledByHuman() // slot 11; +0x21C, 0x50B730
		&& (static_cast<InfantryClass *>(this)->Type->C4 || HasAbility(14)) // +0x6C0, +0xEC2; 0x70D0D0
		&& GetCurrentMission() != Mission::Sabotage && Target != nullptr // slot 97
		&& Target->WhatAmI() == AbstractType::Building) {
		QueueMission(Mission::Sabotage, false); // slot 122
	}
	// Rearming: the frames left; a distributed-fire foot with targets
	// comes back at once; otherwise the rate and up to two frames.
	int const rearm = RearmTimer.GetTimeLeft(); // +0x2EC
	if (rearm != 0) {
		return rearm;
	}
	if (GetTechnoType()->DistributedFire && CurrentTargets.Count > 0) { // slot 33, +0x6B0; +0x468
		return 0;
	}
	return ScenarioClass::Instance->Random.RandomRanged(0, 2) + delay; // 0x65C7E0
}

// gamemd 0x4DDF90 FootClass::Mission_Rescue()
int FootClass::Mission_Rescue()
{
	switch (MissionStatus) { // +0xBC
	case 0:
		if (Target != nullptr) { // +0x2B4
			ApproachTarget(false); // slot 335
			break;
		}
		{
			// The place to rescue: the archive target, or the cell the
			// foot stands on.
			if (ArchiveTarget == nullptr) { // +0x218
				SetArchiveTarget(CellUnder(Location)); // +0x9C; 0x70C610
			}
			IsScanLimited = false; // +0x688
			CoordStruct around;
			AbstractClass * const threat
				= GreatestThreat(0, ArchiveTarget->GetCoords(&around), false); // slot 18; slot 241
			if (threat != nullptr) {
				// Taken on when it is closer to the place than one and a
				// half guard ranges.
				CoordStruct place;
				ArchiveTarget->GetCoords(&place);
				CoordStruct there;
				threat->GetCoords(&there);
				int const dx = there.X - place.X;
				int const dy = there.Y - place.Y;
				int const dz = there.Z - place.Z;
				double const squared = static_cast<double>(dx) * dx + static_cast<double>(dz) * dz
					+ static_cast<double>(dy) * dy;
				double const distance = static_cast<double>(FPU::Ftol(Math::sqrt(squared))); // 0x4CAC40; 0x7C5F00
				int const range = GetGuardRange(1); // slot 199, 0x707E60
				if (static_cast<double>(range) * 1.5 > distance) { // 0x7E48F0
					SetTarget(threat); // slot 242
				}
			}
		}
		if (Target != nullptr) {
			return 1;
		}
		{
			// Nothing to fight: off to where the owner sends it.
			MissionStatus = 1;
			CellStruct cell;
			Owner->WhereToGo(&cell, this); // +0x21C; 0x500200
			if (cell.X == Jumpjet_NoCell.X && cell.Y == Jumpjet_NoCell.Y) { // 0x8B3D88
				SetDestination(nullptr, true); // slot 288
			} else {
				SetDestination(MapClass::Instance.GetCellAt(cell), true); // 0x5657A0; slot 288
			}
			SetArchiveTarget(nullptr); // 0x70C610
		}
		break;
	case 1:
		// Arrived: back to area guard.
		if (Destination == nullptr) { // +0x5A4
			SetArchiveTarget(nullptr); // 0x70C610
			QueueMission(Mission::Area_Guard, false); // slot 122
			NextMission(); // slot 123
		}
		break;
	default:
		break;
	}
	int const delay = RateFrames(*this);
	return ScenarioClass::Instance->Random.RandomRanged(0, 2) + delay; // 0x65C7E0
}

// gamemd 0x4DA2C0 FootClass::Mission_Retreat()
int FootClass::Mission_Retreat()
{
	if (MissionStatus == 0) { // +0xBC
		if (Destination != nullptr) { // +0x5A4
			MissionStatus = 1;
		} else {
			// Quirk kept: without a team the zero cell, not
			// Jumpjet_NoCell, is what the edge search is skipped for.
			CellStruct cell{0, 0};
			CoordStruct where;
			if (Team != nullptr) { // +0x5D4
				CellStruct waypoint;
				Team->Type->GetWaypoint(&waypoint); // +0x24; 0x6F18A0
				if (waypoint.X != Jumpjet_NoCell.X || waypoint.Y != Jumpjet_NoCell.Y) { // 0x8B3D88
					GetCoords(&where); // slot 18
					CellStruct const here{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
					// The executable asks the team type for the waypoint a
					// second time here; the answer is the same.
					MapClass::Instance.PickCellOnEdge(&cell, Owner->GetStartingEdge(), waypoint, here, // 0x4AA440; 0x50DAA0
						GetTechnoType()->SpeedType, true, MovementZone::Normal); // slot 33; +0x67C
				}
			}
			if (cell.X == Jumpjet_NoCell.X && cell.Y == Jumpjet_NoCell.Y) {
				GetCoords(&where);
				CellStruct const here{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
				MapClass::Instance.PickCellOnEdge(&cell, Owner->GetStartingEdge(), Jumpjet_NoCell, here,
					GetTechnoType()->SpeedType, true, MovementZone::Normal);
			}
			SetDestination(MapClass::Instance.GetCellAt(cell), true); // 0x5657A0; slot 288
			MissionStatus = 1;
		}
	} else if (MissionStatus == 1 && Destination == nullptr) {
		MissionStatus = 0;
	}
	int const delay = RateFrames(*this);
	return ScenarioClass::Instance->Random.RandomRanged(0, 2) + delay; // 0x65C7E0
}
