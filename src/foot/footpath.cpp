// FootClass: what the path finder asks of a moving object. Converted from
// the disassembly.
#include "foot/footclass.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"

namespace {

// 0x7E8BF0: the movement zone a free cell near an occupied destination is
// looked for with, per MovementZone (the crushing and destroying kinds as
// their plain kind; CrusherAll, 12, as Normal).
constexpr int NearbyZoneFor[13] = {0, 0, 0, 5, 5, 5, 6, 7, 7, 9, 10, 11, 0};

// MERGE: RulesClass::CloseEnough (+0x1718) and PathDelay (+0x1760, in
// minutes), YRpp's names, are not declared in src/rules/rulesclass.h yet;
// until they are, both read 0, the value an unread key leaves.
template<class Rules>
int CloseEnoughOf(Rules const * rules)
{
	if constexpr (requires { rules->CloseEnough; }) {
		return rules->CloseEnough;
	} else {
		(void)rules;
		return 0;
	}
}

template<class Rules>
double PathDelayOf(Rules const * rules)
{
	if constexpr (requires { rules->PathDelay; }) {
		return rules->PathDelay;
	} else {
		(void)rules;
		return 0.0;
	}
}

// The cell of a coordinate: each divided by 256, toward zero.
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

// The larger of the two differences, in cells.
int CellDistance(CellStruct a, CellStruct b)
{
	int const dx = a.X - b.X;
	int const dy = a.Y - b.Y;
	int const x = dx < 0 ? -dx : dx;
	int const y = dy < 0 ? -dy : dy;
	return x > y ? x : y;
}

bool IsBridgeHead(CellClass const * cell)
{
	return (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0; // +0x140
}

} // namespace

// gamemd 0x4DC760 FootClass::GetThreatAvoidance() const (?)
double FootClass::GetThreatAvoidance() const
{
	if (Team != nullptr && Team->Type->AvoidThreats) { // +0x5D4; +0x24; +0xF2
		return 1.0; // 0x7E1718
	}
	return ThreatAvoidanceCoefficient; // +0x530
}

// gamemd 0x4CBBA0 FootClass::FindPath(CellStruct *, CellStruct *, int, int, int, int)
PathFinderData * FootClass::FindPath(CellStruct * destination, int * directions, int unused3, int unused4, int pathIndex, int mode)
{
	(void)unused3;
	(void)unused4;
	CoordStruct coords;
	CoordStruct const & heading = *GetDestination(&coords, nullptr); // slot 19
	CellStruct const cell{static_cast<short>(heading.X / 256), static_cast<short>(heading.Y / 256)};
	if (directions == nullptr) {
		return nullptr;
	}
	CellStruct start;
	AStarClass::FollowFaces(&start, cell, pathIndex, PathDirections); // +0x5E0
	return AStarClass::Instance.FindPath(&start, destination, this, directions, -1, static_cast<MovementZone>(-1), mode);
}

// gamemd 0x4D3920 FootClass::UpdatePathfinding(CellStruct, int, int)
bool FootClass::UpdatePathfinding(CellStruct destination, int restart, int mode)
{
	if (restart == 0) {
		PathDirections[0] = -1; // +0x5E0
	}
	CoordStruct const centre{destination.X * 256 + 128, destination.Y * 256 + 128, 0};
	if (!IsInSameZoneAsCoords(centre)) { // slot 179
		PathDirections[0] = -1;
		return false;
	}

	// How far the object is from the destination's centre at height 0, in
	// leptons (a Vector3D, 0x41C230; the squares are summed Z first, exact
	// in a double for any distance on a map).
	CoordStruct where;
	GetCoords(&where); // slot 18
	int const offsetX = where.X - centre.X;
	int const offsetY = where.Y - centre.Y;
	int const offsetZ = where.Z;
	int const distance = FPU::Ftol(Math::sqrt(static_cast<double>(offsetZ) * offsetZ
		+ static_cast<double>(offsetY) * offsetY + static_cast<double>(offsetX) * offsetX)); // 0x4CAC40
	int const closeEnough = Team != nullptr ? Team->GetStrayDistance() // +0x5D4
		: CloseEnoughOf(RulesClass::Instance);
	TechnoTypeClass * const type = GetTechnoType(); // slot 33
	bool const isTrain = type->IsTrain;              // +0xC94
	MapClass & map = MapClass::Instance;
	int const occupied = IsCellOccupied(map.GetCellAt(destination), static_cast<FacingType>(-1), -1, nullptr, true); // slot 107

	// A free cell near the destination (where something moving by the
	// type's MovementZone in the zone of the object's own cell could stand),
	// nearest the object's cell. A MovementZone outside 0..12 reads past
	// the table into other constants (and from there past the map's zone
	// tables); no cell is looked for then.
	int const zoneKind = type->MovementZone; // +0x5B4
	bool const searchable = zoneKind >= 0 && zoneKind < 13;
	auto freeCellNear = [&](bool burrow) {
		MovementZone const searchZone = static_cast<MovementZone>(NearbyZoneFor[zoneKind]); // 0x7E8BF0
		bool const onBridge = OnBridge; // +0x8C
		CellStruct mine;
		GetMapCoords(&mine); // slot 110
		CellStruct again;
		GetMapCoords(&again); // slot 110
		int const zone = map.GetMovementZoneType(again, searchZone, onBridge);
		CellStruct result;
		return *map.NearByLocation(result, destination, type->SpeedType, zone, searchZone, onBridge, 1, 1, false, true, burrow,
			true, mine, false, false); // +0x67C
	};
	// A subterranean type looks for a cell it can burrow into when it can
	// burrow at the destination.
	auto burrows = [&]() {
		return type->IsSubterranean && map.GetCellAt(destination)->CanBurrowHere(); // +0xD2C
	};

	if (occupied == 6) {
		if (distance > closeEnough && !isTrain && searchable) {
			bool const burrow = burrows();
			CellStruct nearby = freeCellNear(burrow);
			int const cells = CellDistance(nearby, destination);
			if (nearby.X != Jumpjet_NoCell.X || nearby.Y != Jumpjet_NoCell.Y) { // 0x8B3D88
				int const dx = destination.X * 256 + 128 - (nearby.X * 256 + 128);
				int const dy = destination.Y * 256 + 128 - (nearby.Y * 256 + 128);
				int const between = FPU::Ftol(Math::sqrt(static_cast<double>(dx) * dx + static_cast<double>(dy) * dy));
				if (between < distance) {
					bool const toBridge = IsBridgeHead(map.GetCellAt(destination));
					bool const fromBridge = IsBridgeHead(map.GetCellAt(nearby));
					int const steps = AStarClass::Instance.AttemptPath(&nearby, &destination, this, fromBridge, toBridge,
						static_cast<MovementZone>(burrow ? 0 : -1));
					if (steps <= cells + 6) {
						SetDestination(map.GetCellAt(nearby), true); // slot 288
						destination = nearby;
					}
				}
			}
		}
	} else if (occupied == 7 && !isTrain && searchable) {
		// A building there: the free cell near it, however far.
		if (map.GetCellAt(destination)->GetBuilding() != nullptr) {
			bool const burrow = burrows();
			CellStruct const nearby = freeCellNear(burrow);
			SetDestination(map.GetCellAt(nearby), true); // slot 288
			destination = nearby;
		}
	}

	Mark(MarkType::Up); // slot 73
	if (restart == 0) {
		PathDirections[0] = -1;
	}
	// The executable's buffer is 8,000 bytes of its stack. Its first word
	// is read below even when no path was found (for a vehicle with
	// follower cars that kept its first step): what an earlier call left
	// on the stack there; -1 here.
	int directions[2000];
	directions[0] = -1;
	PathFinderData * const path = FindPath(&destination, directions, 2000, 0, restart, mode);
	if (path != nullptr && path->TotalDistance != 0) { // +0x04
		PathFinderData copy = *path;
		vt_entry_540(&copy); // slot 336
		// After the kept first step, as many as fit (a `restart` past 24
		// copies nothing).
		int count = 24 - restart;
		if (path->PathLength < count) { // +0x08
			count = path->PathLength;
		}
		for (int i = 0; i < count; ++i) {
			PathDirections[restart + i] = directions[i];
		}
	}
	Mark(MarkType::Down); // slot 73
	// The executable assigns the whole timer; its clock word gets an
	// uninitialised stack word, which carries no data (CDTimerClass::Clock)
	// and is left as it is.
	PathDelayTimer.Start(0); // +0x640

	// The follower cars, each one cell further back from the destination
	// against the path's last facing (the first facing without a path).
	if (WhatAmI() == AbstractType::Unit && PathDirections[0] != -1) { // slot 11
		int const last = path != nullptr ? path->PathLength - 2 : 0;
		UnitClass * const self = static_cast<UnitClass *>(this);
		CellStruct cell = destination;
		if (self->FollowerCar != nullptr && !self->IsFollowerCar) { // +0x6C8; +0x6D0
			FacingType const back = static_cast<FacingType>((directions[last] + 4) % 8);
			for (UnitClass * car = self->FollowerCar; car != nullptr; car = car->FollowerCar) {
				cell = map.GetCellAt(cell)->GetNeighbourCell(back)->MapCoords; // +0x24
				if (car->Destination != nullptr) { // +0x5A4
					CoordStruct heading;
					CellStruct const there = CellOf(*car->Destination->GetDestination(&heading, nullptr)); // slot 19
					if (there.X == cell.X && there.Y == cell.Y) {
						continue;
					}
				}
				car->QueueMission(Mission::Move, false); // slot 122
				car->SetDestination(map.GetCellAt(cell), true); // slot 288
				car->UpdatePathfinding(cell, 0, 0);
			}
		}
	}

	if (path != nullptr) {
		CellStruct here;
		CurrentMapCoords = *GetMapCoords(&here); // slot 110; +0x558
		return true;
	}

	PathDelayTimer.Start(FPU::Ftol(FPU::Chop_Multiply(PathDelayOf(RulesClass::Instance), 900.0))); // 0x7E27F8
	StopMoving(); // slot 320
	int const away = CellDistance(CellOf(Location), destination); // +0x9C
	if (away > 1 || (!OnBridge && IsBridgeHead(map.GetCellAt(destination)))) {
		if (Team != nullptr) {
			// The executable raises a COM error (E_POINTER) for a missing
			// locomotor; here that call is left out.
			if (Locomotor != nullptr) { // +0x674
				Locomotor->Lock(); // ILocomotion slot 45
			}
			Team->LiberateMember(this, -1, false);
			if (Locomotor != nullptr) {
				Locomotor->Unlock(); // ILocomotion slot 46
			}
		}
		SetDestination(nullptr, true); // slot 288
		SetTarget(nullptr);            // slot 242
		if (!Owner->IsControlledByHuman()) { // +0x21C
			QueueMission(Mission::Area_Guard, false); // slot 122
			if (SessionClass::Instance.GameMode != 0) { // 0xA8B238
				CellStruct result;
				CellStruct const target = *Owner->WhereToGo(&result, this);
				if (target.X != Jumpjet_NoCell.X || target.Y != Jumpjet_NoCell.Y) {
					SetDestination(map.GetCellAt(target), true);
					return false;
				}
			}
		} else {
			QueueMission(Mission::Guard, false);
		}
	}
	return false;
}
