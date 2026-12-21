// FootClass's guard mission and the slots the aircraft code waits for:
// IsLeavingMap, TryNearestDockBuilding and IsLandZoneClear.

#include "foot/footclass.h"

#include "aircraft/aircraftclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "spawn/slavemanagerclass.h"
#include "team/teamclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

namespace {

// The cell of a position: each coordinate over 256, toward zero (the
// executable's `(x + (x >> 31 & 0xFF)) >> 8`).
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

} // namespace

// gamemd 0x4D6AA0 FootClass::Mission_AreaGuard()
int FootClass::Mission_AreaGuard()
{
	if (BunkerLinkedItem != nullptr) { // +0x2E4
		QueueMission(Mission::Guard, true); // slot 122
		return 1;
	}
	if (ShouldEnterAbsorber || ShouldEnterOccupiable || ShouldGarrisonStructure) { // +0x68F, +0x690, +0x691
		if (ShouldEnterAbsorber) {
			EnterBioReactor(); // slot 208
		} else if (ShouldEnterOccupiable) {
			EnterBattleBunker(); // slot 210
		} else {
			GarrisonStructure(); // slot 211
		}
		return FPU::Ftol(FPU::Chop_Multiply(GetMissionControl()->Rate, 900.0)); // 0x5B3A00; +0x10; 0x7E27F8
	}

	// A computer player's foot going nowhere whose archive target is the
	// first stop of its navigation queue heads there.
	if (!Owner->IsControlledByHuman() && NavQueue.Count > 0 && Destination == nullptr) { // +0x21C; 0x50B730; +0x5BC; +0x5A4
		AbstractClass * stop = NavQueue.Items[0]; // +0x5B0
		if (stop == ArchiveTarget && stop != nullptr) { // +0x218
			SetDestination(stop, true); // slot 288
			NavQueue.RemoveItem(0); // 0x45ADD0
			if (NavQueueLoops) { // +0x6B1
				NavQueue.AddItem(stop); // 0x4A7FE0
			}
		}
	}

	// Guarding a cell that holds an allied building: a computer player's
	// foot (not a harvester) guards the free cell nearest it instead.
	if (ArchiveTarget != nullptr && ArchiveTarget->WhatAmI() == AbstractType::Cell) { // slot 11
		CoordStruct at;
		ArchiveTarget->GetCoords(&at); // slot 18
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y}); // 0x565730
		ObjectClass * const building = cell->GetBuilding(); // 0x47C520
		if (building != nullptr && Owner->IsAlliedWith(static_cast<BuildingClass *>(building)->Owner) // +0x21C; 0x4F9A50
			&& !Owner->IsControlledByHuman()
			&& (WhatAmI() != AbstractType::Unit || !static_cast<UnitClass *>(this)->Type->Harvester)) { // +0x6C4, +0xE0E
			CellStruct const own = CellOf(Location); // +0x9C
			CoordStruct there;
			ArchiveTarget->GetCoords(&there); // slot 18
			CellStruct const guarded = CellOf(there);
			int const zone = MapClass::Instance.GetMovementZoneType(own, MovementZone::Normal, false); // 0x56D230
			CellStruct found;
			CellStruct const anywhere{0, 0};
			MapClass::Instance.NearByLocation(found, guarded, 1, zone, MovementZone::Normal, false, 1, 1, false, false,
				false, true, anywhere, false, false); // 0x56DC20
			if (found.X != Jumpjet_NoCell.X || found.Y != Jumpjet_NoCell.Y) { // 0x8B3D88
				SetArchiveTarget(MapClass::Instance.GetCellAt(found)); // 0x5657A0; 0x70C610
			}
		}
	}

	// LIBRARY Delta6 (Phobos 0.5): not a human player's miner with
	// Harvester.CanGuardArea=yes.
	if (WhatAmI() == AbstractType::Unit && static_cast<UnitClass *>(this)->Type->Harvester // +0x6C4, +0xE0E
		&& !(Library::Points && Library::Delta6::Miner_Guards(this))) {
		QueueMission(Mission::Harvest, false); // slot 122
		NextMission(); // slot 123
		return ScenarioClass::Instance->Random.RandomRanged(1, 10) + 1; // 0x65C7E0
	}
	if (SlaveManager != nullptr) { // +0x2D8
		SlaveManager->StartScanning(); // 0x6B0CC0
	}
	if (ArchiveTarget == nullptr && QueuedMission == Mission::None) { // +0xB4
		SetArchiveTarget(MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y})); // 0x565730; 0x70C610
	}

	// A computer player's saboteur goes for the building it targets.
	InfantryClass * const infantry
		= WhatAmI() == AbstractType::Infantry ? static_cast<InfantryClass *>(this) : nullptr;
	if (!Owner->IsControlledByHuman() && infantry != nullptr
		&& (infantry->Type->C4 || HasAbility(14)) // +0x6C0, +0xEC2; 0x70D0D0 (14: C4)
		&& GetCurrentMission() != Mission::Sabotage && Target != nullptr // slot 97; +0x2B4
		&& Target->WhatAmI() == AbstractType::Building) {
		QueueMission(Mission::Sabotage, false);
		return 1;
	}

	int range = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(GetGuardRange(1)), 1.1)); // slot 199, 0x707E60; 0x7E9258
	if (ArchiveTarget != nullptr) {
		if ((ArchiveTarget->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) { // +0x14
			range = RulesClass::Instance->GuardModeStray; // +0x1724
		}
		if (!IsFiring && Destination == nullptr && DistanceFrom3D(ArchiveTarget) > range) { // +0x68D; 0x5F6360
			SetTarget(nullptr); // slot 242
			SetDestination(ArchiveTarget, true); // slot 288
		}
		if (Target == nullptr) {
			if (CanPassiveAcquireTargets() && TargetingTimerFinished()) { // 0x7091D0, 0x70F7E0
				CoordStruct around;
				TargetAndEstimateDamage(ArchiveTarget->GetCoords(&around), 2); // slot 231
				if constexpr (Library::Points) {
					// LIBRARY Delta6 (Phobos 0.5): RequireTarget=yes and
					// nothing found: back to Harvest.
					if (Library::Delta6::Miner_Lacks_Target(this)) {
						QueueMission(Mission::Harvest, false);
						NextMission();
						return ScenarioClass::Instance->Random.RandomRanged(1, 10) + 1;
					}
				}
			}
			if (Target != nullptr) {
				return 1;
			}
			UpdateIdleAction(); // slot 286
		} else {
			ApproachTarget(false); // slot 335
		}
	}

	// An electric-assault foot with nothing to do charges a tesla coil of
	// its own house beside it.
	if (Target == nullptr && GetWeapon(1)->WeaponType != nullptr // slot 254
		&& GetWeapon(1)->WeaponType->Warhead->ElectricAssault) { // +0xAC, +0x158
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
				break;
			}
		}
	}

	int delay = FPU::Ftol(FPU::Chop_Multiply(GetMissionControl()->Rate, 900.0)); // 0x5B3A00; +0x10; 0x7E27F8
	if (WhatAmI() == AbstractType::Aircraft) {
		delay *= 2;
	}
	delay += ScenarioClass::Instance->Random.RandomRanged(1, 5); // 0x65C7E0
	if (Target != nullptr
		&& ((WhatAmI() == AbstractType::Infantry && infantry->Type->CloseRange) // +0x6C0, +0x695
			|| (GetWeapon(0)->WeaponType != nullptr && GetWeapon(0)->WeaponType->Range <= 0x200))) { // +0xB4
		CoordStruct target;
		Target->GetCoords(&target); // slot 18
		CoordStruct me;
		GetCoords(&me);
		double const dy = static_cast<double>(me.Y - target.Y);
		double const dx = static_cast<double>(me.X - target.X);
		int const distance = FPU::Ftol(Math::sqrt(dy * dy + dx * dx)); // 0x4CAC40; 0x7C5F00
		if (distance <= 0x300 && static_cast<double>(distance) >= 281.6) { // 0x7E9228
			delay /= 6;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.5's fix): back when the weapon is ready
		// again, if that is sooner, as Mission_Guard comes back (0x4D5070:
		// the rearm frames left), so a target killed is followed by the
		// next soon; gamemd sleeps the whole rate.
		int const rearm = RearmTimer.GetTimeLeft(); // +0x2EC
		if (Library::Delta6::In_Series() && rearm != 0 && rearm < delay) {
			delay = rearm;
		}
	}
	return delay;
}

// gamemd 0x4DC790 FootClass::IsLeavingMap() const
bool FootClass::IsLeavingMap() const
{
	if (!IsInPlayfield) { // +0x3D5
		return false;
	}
	if (Team != nullptr && !Team->IsMovingOffMap()) { // +0x5D4; 0x6EC300
		return false;
	}
	if (GetTechnoType()->IsTrain && Destination != nullptr) { // slot 33, +0xC94; +0x5A4
		CoordStruct at;
		if (MapClass::Instance.IsWithinUsableArea(*Destination->GetCoords(&at))) { // slot 18; 0x5785F0
			return false;
		}
	}
	return true;
}

// gamemd 0x4DF040 FootClass::TryNearestDockBuilding(TypeList<BuildingTypeClass *> *, int, int)
BuildingClass * FootClass::TryNearestDockBuilding(DynamicVectorClass<BuildingTypeClass *> const * types,
	int unknown2, int unknown3)
{
	BuildingClass * best = nullptr;
	int bestDistance = -1;
	for (int i = 0; i < types->Count; ++i) { // +0x10
		int distance = -1;
		BuildingClass * const building
			= FindCloserDockBuilding(types->Items[i], unknown2, unknown3, &distance); // +0x04; slot 331
		if (building != nullptr
			&& (best == nullptr || distance < bestDistance || bestDistance == -1 || building->IsPrimaryFactory)) { // +0x3D3
			bestDistance = distance;
			best = building;
		}
	}
	return best;
}

// gamemd 0x4DDC60 FootClass::IsLandZoneClear(AbstractClass *)
bool FootClass::IsLandZoneClear(AbstractClass * destination)
{
	if (destination == nullptr) {
		return false;
	}
	CoordStruct at;
	CellStruct const cell = CellOf(*destination->GetCoords(&at)); // slot 18
	if (!MapClass::Instance.IsWithinUsableArea(cell, true)) { // 0x578460
		return false;
	}
	// LIBRARY Delta4 (Phobos 0.4): over a bridge head with no one below,
	// the one on the deck.
	ObjectClass * occupant
		= MapClass::Instance.GetCellAt(cell)->FindTechnoNearestTo(Point2D{0, 0}, false, nullptr); // 0x5657A0; 0x47C3D0
	if constexpr (Library::Points) {
		occupant = Library::Delta4::Deck_Occupant(MapClass::Instance.GetCellAt(cell), occupant);
	}
	if (occupant != nullptr) {
		if (occupant == this || GetNthLink(0) == occupant) { // 0x65AD40
			return true;
		}
		if (!GetTechnoType()->Spawned) { // slot 33, +0xD54
			return false;
		}
		TechnoClass * const techno = static_cast<TechnoClass *>(occupant);
		return techno->SpawnManager != nullptr || techno->GetTechnoType()->Spawned; // +0x2D0; slot 33
	}
	// Asked as a tracked unit in the Normal zone. LIBRARY Delta4 (Phobos
	// 0.4): as the type moves, its SpeedType and MovementZone.
	int speedType = 1;
	int zone = static_cast<int>(MovementZone::Normal);
	if constexpr (Library::Points) {
		Library::Delta4::Land_Asks(this, speedType, zone);
	}
	if (!MapClass::Instance.GetCellAt(cell)->IsClearToMove(speedType, false, false, -1, static_cast<MovementZone>(zone), -1, true)) { // 0x4834A0
		return false;
	}
	for (int i = 0; i < AircraftClass::Array.Count; ++i) { // 0xA8E394, 0xA8E3A0
		AircraftClass * const aircraft = AircraftClass::Array.Items[i];
		if (aircraft->IsAlive && !aircraft->InLimbo && aircraft->Destination == destination // +0x90, +0x81, +0x5A4
			&& aircraft != this) {
			return false;
		}
	}
	return true;
}
