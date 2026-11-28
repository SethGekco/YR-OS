// FootClass::Mission_Patrol (wave 18, lower range).

#include "foot/footclass.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "types/technotypeclass.h"

namespace {

// What the threat search answered, taken as an object (AbstractFlags bit
// 2) or null (neg, sbb, and).
ObjectClass * AsObject(AbstractClass * thing)
{
	if (thing == nullptr || (thing->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) == 0) { // +0x14
		return nullptr;
	}
	return static_cast<ObjectClass *>(thing);
}

// The cell of slot 19's coordinates (no docker), each divided by 256
// toward zero (cdq, and 0xFF, add, sar 8).
CellStruct DestinationCell(AbstractClass const * thing)
{
	CoordStruct where;
	thing->GetDestination(&where, nullptr); // slot 19
	return CellStruct{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
}

bool BridgeHead(CellClass const * cell)
{
	return (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0; // +0x140, bit 8
}

// The path finder (0x42D170 on 0x87E8B8), any zone.
int PathLength(CellStruct * from, CellStruct * to, FootClass * foot, bool fromBridge, bool toBridge)
{
	return AStarClass::Instance.AttemptPath(from, to, foot, fromBridge, toBridge, static_cast<MovementZone>(-1));
}

} // namespace

// gamemd 0x4D4280 FootClass::Mission_Patrol()
int FootClass::Mission_Patrol()
{
	int const range = GetGuardRange(2); // slot 199
	unknown_bool_430 = true; // +0x430
	int const reach = range / 256 + 6; // cdq, and 0xFF, add, sar 8
	// The patrol point (+0x5DC). Steps 1 and 2 read it unchecked, as the
	// original does: step 0 sets it before either begins.
	auto patrol = [this] { return static_cast<CellClass *>(unknown_5DC); };

	// Whether a threat (an object) is close enough to fire at (slot 185,
	// slot 234) or a path from `from` to its cell is shorter than the
	// reach.
	auto inReach = [this, reach](ObjectClass * threat, CellStruct * from, bool fromBridge) {
		if (IsCloseEnough(threat, SelectWeapon(threat))) {
			return true;
		}
		CellStruct there = DestinationCell(threat);
		bool const thereBridge = threat->IsOnBridge(nullptr); // slot 47
		return PathLength(from, &there, this, fromBridge, thereBridge) < reach;
	};

	switch (MissionStatus) { // +0xBC, the table at 0x4D4B04
	case 0: {
		CoordStruct here = Location; // +0x9C
		AbstractClass * const found = GreatestThreat(2, &here, false); // slot 241
		ObjectClass * const threat = AsObject(found);
		int const weapon = SelectWeapon(threat); // slot 185, asked for no threat too
		bool near = false;
		if (threat != nullptr) {
			// From the cell of the foot's own slot 19 coordinates.
			if (IsCloseEnough(threat, weapon)) { // slot 234
				near = true;
			} else {
				CellStruct there = DestinationCell(threat);
				CellStruct mine = DestinationCell(this);
				bool const thereBridge = threat->IsOnBridge(nullptr);
				bool const mineBridge = IsOnBridge(nullptr);
				near = PathLength(&mine, &there, this, mineBridge, thereBridge) < reach;
			}
		}
		if (!near) {
			if (Destination != nullptr) { // +0x5A4
				bool moving = false;
				if constexpr (Fixes::Enabled) {
					// FIX FootPatrolNoLocomotor: the executable raises a COM
					// error (0x7DC720 with E_POINTER) for a missing
					// locomotor (+0x674); this counts it as not moving.
					moving = Locomotor != nullptr && Locomotor->Is_Moving();
				} else {
					if (Locomotor == nullptr) {
						ComSupport::Issue_Error(ComSupport::PointerError);
					}
					moving = Locomotor->Is_Moving(); // ILocomotion slot 4
				}
				if (moving) {
					break;
				}
			}
			EnterIdleMode(false, true); // slot 289
			MissionStatus = 3;
			return 1;
		}
		unknown_5DC = GetCellAgain(); // slot 113
		if (BridgeHead(patrol()) && !IsOnBridge(nullptr)) {
			// A foot below a bridge: the nearest cell around in its own
			// zone (on the ground, any size 1).
			TechnoTypeClass * const type = GetTechnoType(); // slot 33
			MovementZone const kind = static_cast<MovementZone>(type->MovementZone); // +0x5B4
			int const zone = MapClass::Instance.GetMovementZoneType(patrol()->MapCoords, kind, false); // 0x56D230; +0x24
			CellStruct const none{0, 0};
			CellStruct cell;
			MapClass::Instance.NearByLocation(cell, patrol()->MapCoords, type->SpeedType, zone, kind, // 0x56DC20; +0x67C
				false, 1, 1, false, true, false, false, none, false, false);
			if (cell.X == Jumpjet_NoCell.X && cell.Y == Jumpjet_NoCell.Y) { // 0x8B3D88
				unknown_5DC = nullptr;
				return 60;
			}
			unknown_5DC = MapClass::Instance.GetCellAt(cell); // 0x5657A0
		}
		if (ArchiveTarget == nullptr) { // +0x218
			DynamicVectorClass<AbstractClass *> const & queued = unknown_abstract_array_588; // +0x588
			if (queued.Count > 0) { // +0x598
				SetArchiveTarget(queued.Items[queued.Count - 1]); // +0x58C; 0x70C610
			} else if (Destination != nullptr) {
				SetArchiveTarget(Destination);
			} else {
				SetArchiveTarget(patrol());
			}
		}
		SetDestination(nullptr, true); // slot 288
		SetTarget(found); // slot 242: as the search answered it
		MissionStatus = 1;
		break;
	}
	case 1: {
		ObjectClass * const target = AsObject(Target); // +0x2B4
		int const weapon = SelectWeapon(target); // slot 185
		bool approach = false;
		if (IsEngineer() && target != nullptr && target->WhatAmI() == AbstractType::Building // slot 204; slot 11
			&& Owner->IsAlliedWith(static_cast<TechnoClass *>(target)->Owner) // +0x21C (a building's); 0x4F9A50
			&& target->GetHealthPercentage() > RulesClass::Instance->ConditionRed) { // 0x5F5C60; +0x1708
			// An engineer leaves a friendly building that is not red.
			SetTarget(nullptr);
		} else if (target != nullptr) {
			if (IsCloseEnough(target, weapon)) { // slot 234
				approach = true;
			} else {
				CellStruct there = DestinationCell(target);
				bool const thereBridge = target->IsOnBridge(nullptr);
				approach = PathLength(&patrol()->MapCoords, &there, this, BridgeHead(patrol()), thereBridge) < reach;
			}
		}
		if (approach) {
			ApproachTarget(false); // slot 335
			if (Target != nullptr) {
				break;
			}
			// Nothing left: back to where the patrol was ordered.
			SetDestination(ArchiveTarget, true); // slot 288
			SetArchiveTarget(nullptr);
			unknown_5DC = nullptr;
			MissionStatus = 0;
			return 45;
		}
		if (Target == nullptr) {
			// A new threat around the patrol point.
			CoordStruct around;
			AbstractClass * const found = GreatestThreat(2, patrol()->GetCoords(&around), false); // slot 18; slot 241
			ObjectClass * const threat = AsObject(found);
			if (threat == nullptr) {
				SelectWeapon(nullptr);
			} else if (inReach(threat, &patrol()->MapCoords, BridgeHead(patrol()))) {
				SetTarget(found);
				SetDestination(nullptr, true);
				return 1;
			}
		}
		// Step 2: no target; off to the nearer of the patrol point and the
		// archive target.
		MissionStatus = 2;
		SetTarget(nullptr);
		if (ArchiveTarget == nullptr) {
			MissionStatus = 0;
			EnterIdleMode(false, true); // slot 289
			MissionStatus = 3;
			return 1;
		}
		CellClass * const mine = GetCellAgain(); // slot 113
		bool const mineBridge = IsOnBridge(nullptr);
		CoordStruct archived;
		CoordStruct const * const where = ArchiveTarget->GetCoords(&archived); // slot 18
		CellClass * const archive = MapClass::Instance.GetTargetCell(Point2D{where->X, where->Y}); // 0x565730
		int const toPatrol = PathLength(&mine->MapCoords, &patrol()->MapCoords, this, mineBridge, BridgeHead(patrol()));
		int const toArchive = PathLength(&mine->MapCoords, &archive->MapCoords, this, mineBridge, BridgeHead(archive));
		if (toPatrol < toArchive) {
			SetDestination(patrol(), true);
		} else {
			SetDestination(ArchiveTarget, true);
		}
		return 1;
	}
	case 2: {
		CoordStruct around;
		AbstractClass * const found = GreatestThreat(2, patrol()->GetCoords(&around), false); // slot 18; slot 241
		ObjectClass * const threat = AsObject(found);
		if (threat == nullptr) {
			SelectWeapon(nullptr);
		} else if (inReach(threat, &patrol()->MapCoords, BridgeHead(patrol()))) {
			SetTarget(found);
			SetDestination(nullptr, true);
			MissionStatus = 1;
			break;
		}
		if (Destination != nullptr) {
			break;
		}
		// Arrived with nothing to fight.
		SetTarget(nullptr);
		if (ArchiveTarget != nullptr) {
			SetDestination(ArchiveTarget, true);
			SetArchiveTarget(nullptr);
			MissionStatus = 0;
			unknown_5DC = nullptr;
			break;
		}
		MissionStatus = 0;
		EnterIdleMode(false, true);
		MissionStatus = 3;
		return 1;
	}
	case 3:
		if (Destination != nullptr) {
			MissionStatus = 0;
			return 1;
		}
		break;
	default:
		break;
	}
	int const delay = FPU::Ftol(FPU::Chop_Multiply(GetMissionControl()->Rate, 900.0)); // 0x5B3A00; +0x10; 0x7E27F8
	return delay + ScenarioClass::Instance->Random.RandomRanged(0, 2); // +0x218; 0x65C7E0
}
