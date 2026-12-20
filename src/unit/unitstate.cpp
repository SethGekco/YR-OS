#include "unit/unitclass.h"

#include "anim/animclass.h"
#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/alpha2.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/randomizer.h"
#include "runtime/storageclass.h"
#include "scenario/scenarioclass.h"
#include "terraintype/terraintypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdlib>

// gamemd 0x746000 UnitClass::AStarAttempt(CellStruct const &, CellStruct const &)
bool UnitClass::AStarAttempt(CellStruct const & from, CellStruct const & to)
{
	if (GetHeight() < 0) { // slot 114
		return true;
	}
	MapClass & map = MapClass::Instance; // 0x87F7E8
	if (!map.AreCellsInSameZone(&from, &to, 0, false, false, false)) { // 0x56D100
		return true;
	}
	if (from.X == to.X && from.Y == to.Y) {
		return false;
	}
	int const dy = std::abs(to.Y - from.Y);
	int const dx = std::abs(to.X - from.X);
	int const distance = dx > dy ? dx : dy;
	if (distance == 1) {
		return false;
	}
	if (distance >= 12) {
		return true;
	}
	if (!map.IsWithinUsableArea(from, true) || !map.IsWithinUsableArea(to, true)) { // 0x578460
		return true;
	}
	// The trial search toward the destination on its bridge when it has
	// one (the cell's BridgeHead flag), the zone kind Normal: a word the
	// executable pushes before GetCellAt, which takes one argument and
	// leaves it to AttemptPath. AttemptPath reads the two cells only.
	bool const toBridge = (map.GetCellAt(to)->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0; // 0x5657A0; +0x140
	CellStruct start = from;
	CellStruct end = to;
	int const steps = AStarClass::Instance.AttemptPath(&start, &end, this, false, toBridge, MovementZone::Normal); // 0x87E8B8; 0x42D170
	return steps > 15;
}

#include "game/initialvalues.h"

namespace {

// NearByLocation's "nothing found": the file-static zero cell at 0xB1CFB8.
bool IsNoCell(CellStruct const & cell)
{
	return cell.X == InitialValues::g_b1cfb8 && cell.Y == InitialValues::g_b1cfba;
}

bool SameCell(CellStruct const & left, CellStruct const & right)
{
	return left.X == right.X && left.Y == right.Y;
}

// A position's cell: each coordinate divided by 256, rounded toward zero
// (cdq / and 0xFF / add / sar).
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

CellClass * CellAt(CellStruct const & cell)
{
	return MapClass::Instance.GetCellAt(cell); // 0x5657A0 on 0x87F7E8
}

// The zone of `cell` for the zone kind Normal.
int ZoneOf(CellStruct const & cell, bool bridge)
{
	return MapClass::Instance.GetMovementZoneType(cell, MovementZone::Normal, bridge); // 0x56D230
}

// A cell near `position` as AssignDestination_7447B0 asks every time:
// tracked speed (1), zone kind Normal, a 1 x 1 space, overlay allowed,
// bridges allowed, no cell to be near (0, 0), any side, not for building.
CellStruct NearbyCell(CellStruct const & position, int zone, bool alt, bool sameLevel, bool burrowable)
{
	CellStruct const anywhere{0, 0}; // the stack cell zeroed before each call
	CellStruct result;
	MapClass::Instance.NearByLocation(result, position, 1, zone, MovementZone::Normal, alt, 1, 1, false, sameLevel,
		burrowable, true, anywhere, false, false); // 0x56DC20
	return result;
}

} // namespace

// gamemd 0x7447B0 UnitClass::AssignDestination_7447B0(AbstractClass *)
// From the disassembly: the pseudocode loses the stack cells. The eight
// cases below are the executable's eight blocks; its repeated tails (the
// in-line DynamicVectorClass::AddItem, the last-resort search) are the
// lambdas.
AbstractClass * UnitClass::AssignDestination_7447B0(AbstractClass * target)
{
	DynamicVectorClass<AbstractClass *> & plan = unknown_abstract_array_588; // +0x588
	plan.Clear(); // slot 3 of the vector
	bool const onBridge = IsOnBridge(nullptr); // slot 47
	CoordStruct coords;
	CellStruct const here = CellOf(*GetDestination(&coords, nullptr)); // slot 19
	bool const underground = CellAt(here)->CanBurrowHere() || GetHeight() < 0; // 0x486FF0; slot 114
	CellStruct const there = CellOf(*target->GetCoords(&coords)); // slot 18
	CellClass * const thereCell = CellAt(there);
	bool const toBridgeHead = (thereCell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0; // +0x140, 0x100
	bool const thereBurrowable = thereCell->CanBurrowHere(); // 0x486FF0
	MapClass & map = MapClass::Instance; // 0x87F7E8

	// The last stop: the target, or a cell standing in for it.
	AbstractClass * last = target;
	// A cell near the target in the zone given, not where it must burrow,
	// as the last stop; false (the caller answers null) when there is none
	// or the unit is below the ground.
	auto lastResort = [&](int zone, bool alt, bool sameLevel) {
		CellStruct const cell = NearbyCell(there, zone, alt, sameLevel, false);
		if (IsNoCell(cell) || GetHeight() < 0) { // slot 114
			return false;
		}
		last = CellAt(cell);
		return true;
	};
	// With a stop near the unit: a cell near the target in any zone where
	// it can burrow, unless there is none or it is that same stop; then
	// both are the plan.
	auto viaNearHere = [&](CellStruct const & nearHere, bool alt, bool sameLevel) {
		if (IsNoCell(nearHere)) {
			return false;
		}
		CellStruct const other = NearbyCell(there, -1, alt, sameLevel, true);
		if (IsNoCell(other) || SameCell(other, nearHere)) {
			return false;
		}
		plan.AddItem(CellAt(nearHere));
		last = CellAt(other);
		return true;
	};
	// A bridge end, unless it is the unit's own cell.
	auto addEndUnlessHere = [&](CellStruct const & end) {
		if (!SameCell(end, here)) {
			plan.AddItem(CellAt(end));
		}
	};

	if (onBridge) {
		CellStruct hereEnd;
		if (toBridgeHead) {
			// On a bridge, toward a bridge.
			map.BridgeEndToward(&hereEnd, &here, &there); // 0x5833F0
			CellStruct thereEnd;
			map.BridgeEndToward(&thereEnd, &there, &there);
			if (!AStarAttempt(hereEnd, thereEnd)) { // 0x746000
				addEndUnlessHere(hereEnd);
				plan.AddItem(CellAt(thereEnd));
			} else {
				int const zone = ZoneOf(hereEnd, false);
				CellStruct const nearHere = NearbyCell(hereEnd, zone, false, true, true);
				// Quirk kept: the stop near the target's end is looked for
				// in the zone of the unit's end as well.
				CellStruct const nearThere = NearbyCell(thereEnd, ZoneOf(hereEnd, false), false, true, true);
				if (!IsNoCell(nearHere) && !IsNoCell(nearThere)) {
					plan.AddItem(CellAt(nearHere));
					plan.AddItem(CellAt(nearThere));
				} else if (map.AreCellsInSameZone(&here, &there, 0, true, true, false)) { // 0x56D100
					addEndUnlessHere(hereEnd);
					plan.AddItem(CellAt(thereEnd));
				} else if (!viaNearHere(nearHere, true, false) && !lastResort(ZoneOf(here, true), true, true)) {
					return nullptr;
				}
			}
		} else if (thereBurrowable) {
			// On a bridge, toward ground it can dig into.
			map.BridgeEndToward(&hereEnd, &here, &there);
			if (!AStarAttempt(hereEnd, there)) {
				addEndUnlessHere(hereEnd);
			} else {
				CellStruct const nearHere = NearbyCell(hereEnd, ZoneOf(hereEnd, false), false, true, true);
				if (!IsNoCell(nearHere)) {
					plan.AddItem(CellAt(nearHere));
				} else if (map.AreCellsInSameZone(&here, &there, 0, true, false, false)) {
					addEndUnlessHere(hereEnd);
				} else if (!lastResort(ZoneOf(here, true), true, true)) {
					return nullptr;
				}
			}
		} else {
			// On a bridge, toward ground it cannot dig into.
			map.BridgeEndToward(&hereEnd, &here, &there);
			if (!AStarAttempt(hereEnd, there)) {
				addEndUnlessHere(hereEnd);
			} else {
				CellStruct const nearHere = NearbyCell(hereEnd, ZoneOf(hereEnd, false), false, true, true);
				CellStruct const nearThere = NearbyCell(there, ZoneOf(there, false), false, true, true);
				if (!IsNoCell(nearHere) && !IsNoCell(nearThere)) {
					plan.AddItem(CellAt(nearHere));
					plan.AddItem(CellAt(nearThere));
				} else if (map.AreCellsInSameZone(&here, &there, 0, true, false, false)) {
					addEndUnlessHere(hereEnd);
				} else if (!viaNearHere(nearHere, true, true) && !lastResort(ZoneOf(here, true), true, true)) {
					return nullptr;
				}
			}
		}
	} else if (underground) {
		if (toBridgeHead) {
			// Below the ground, toward a bridge.
			CellStruct thereEnd;
			map.BridgeEndToward(&thereEnd, &there, &there);
			if (!AStarAttempt(here, thereEnd)) {
				addEndUnlessHere(thereEnd);
			} else {
				CellStruct const nearThere = NearbyCell(thereEnd, ZoneOf(thereEnd, false), false, true, true);
				if (!IsNoCell(nearThere)) {
					plan.AddItem(CellAt(nearThere));
				} else if (map.AreCellsInSameZone(&here, &there, 0, false, true, false)) {
					addEndUnlessHere(thereEnd);
				} else {
					CellStruct const other = NearbyCell(there, -1, false, false, true);
					if (!IsNoCell(other)) {
						last = CellAt(other);
					} else if (!lastResort(ZoneOf(here, false), false, true)) {
						return nullptr;
					}
				}
			}
		} else if (!thereBurrowable && AStarAttempt(here, there)) {
			// Below the ground, toward ground it cannot dig into (where it
			// can, straight to the target).
			CellStruct const nearThere = NearbyCell(there, ZoneOf(there, false), false, true, true);
			if (!IsNoCell(nearThere)) {
				plan.AddItem(CellAt(nearThere));
			} else if (!map.AreCellsInSameZone(&here, &there, 0, true, true, false)) {
				CellStruct const other = NearbyCell(there, -1, false, false, true);
				if (!IsNoCell(other)) {
					last = CellAt(other);
				} else if (!lastResort(ZoneOf(here, false), false, false)) {
					return nullptr;
				}
			}
		}
	} else if (toBridgeHead) {
		// On the ground, toward a bridge.
		CellStruct thereEnd;
		map.BridgeEndToward(&thereEnd, &there, &there);
		if (!AStarAttempt(here, thereEnd)) {
			addEndUnlessHere(thereEnd);
		} else {
			CellStruct const nearHere = NearbyCell(here, ZoneOf(here, false), false, true, true);
			CellStruct const nearThere = NearbyCell(thereEnd, ZoneOf(thereEnd, false), false, true, true);
			if (!IsNoCell(nearHere) && !IsNoCell(nearThere)) {
				plan.AddItem(CellAt(nearHere));
				plan.AddItem(CellAt(nearThere));
			} else if (map.AreCellsInSameZone(&here, &there, 0, false, true, false)) {
				addEndUnlessHere(thereEnd);
			} else if (!viaNearHere(nearHere, false, false) && !lastResort(ZoneOf(here, false), false, false)) {
				return nullptr;
			}
		}
	} else if (thereBurrowable) {
		// On the ground, toward ground it can dig into.
		if (AStarAttempt(here, there)) {
			CellStruct const nearHere = NearbyCell(here, ZoneOf(here, false), false, true, true);
			if (!IsNoCell(nearHere)) {
				plan.AddItem(CellAt(nearHere));
			} else if (!map.AreCellsInSameZone(&here, &there, 0, false, false, false)
				&& !lastResort(ZoneOf(here, false), false, false)) {
				return nullptr;
			}
		}
	} else if (AStarAttempt(here, there)) {
		// On the ground, toward ground it cannot dig into.
		CellStruct const nearHere = NearbyCell(here, ZoneOf(here, false), false, true, true);
		CellStruct const nearThere = NearbyCell(there, ZoneOf(there, false), false, true, true);
		if (!IsNoCell(nearHere) && !IsNoCell(nearThere)) {
			plan.AddItem(CellAt(nearHere));
			plan.AddItem(CellAt(nearThere));
		} else if (!map.AreCellsInSameZone(&here, &there, 0, true, true, false)
			&& !viaNearHere(nearHere, false, false) && !lastResort(ZoneOf(here, false), false, false)) {
			return nullptr;
		}
	}

	plan.AddItem(last); // DynamicVectorClass::AddItem in line
	// The first stop is read without a check (a vector that could not grow
	// from nothing has no storage: null here), then taken off the plan
	// (RemoveItem(0) in line).
	AbstractClass * const first = plan.Items != nullptr ? plan.Items[0] : nullptr; // +0x58C
	if (plan.Count > 0) {
		plan.RemoveItem(0);
	}
	return first;
}

// gamemd 0x73D450 UnitClass::Harvesting()
bool UnitClass::Harvesting()
{
	CoordStruct const where = Location; // +0x9C
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y}); // 0x565730
	if (Destination != nullptr) { // +0x5A4
		return true;
	}
	// The load animation (Animation, +0xF8) restarted for `rate` frames.
	// The clock word of its timer gets the stack copy of the location's
	// Y the executable leaves there.
	auto restart = [&](int rate) {
		Animation.Value = 0;                              // +0xF8
		Animation.Timer.StartTime = Unsorted::CurrentFrame; // +0x100
		Animation.Timer.Clock = where.Y;                  // +0x104
		Animation.Timer.TimeLeft = rate;                  // +0x108
		Animation.Rate = rate;                            // +0x10C
	};
	// Not full: below 1.0 (0x7E1718); a NaN counts as below.
	// LIBRARY Delta4 (Phobos 0.4): a Weeder on weeds.
	if (Library::Points ? !Library::Delta4::Harvest_Cell(this, cell)
			: (!Type->Harvester || GetStoragePercentage() >= 1.0 || cell->Land != LandType::Tiberium)) { // +0x6C4, +0xE0E; slot 173; +0xEC
		restart(0);
		return false;
	}
	if (Type->Weeder) { // +0xE0F
		cell->ReduceVeins(); // 0x486E30
		Tiberium.AddAmount(1.0f, 0); // +0x33C; 0x6C9690
		// LIBRARY Delta6 a VehicleType's HarvesterLoadRate= (Phobos 0.5).
		restart((Library::Points ? Library::Delta6::Harvester_Load_Rate(Type, RulesClass::Instance->HarvesterLoadRate)
				: RulesClass::Instance->HarvesterLoadRate) * 3); // +0x1520;
		return true;
	}
	int const tiberium = cell->GetContainedTiberiumIndex(); // 0x485010
	// The room left (Storage as a float less what is held), at most 1.0
	// (the float at 0x7E2AC8; a NaN room is taken as it is), truncated.
	double const room = FPU::Chop_Subtract(static_cast<double>(FPU::Chop_To_Float(static_cast<double>(Type->Storage))),
		static_cast<double>(Tiberium.GetTotalAmount())); // +0x800; 0x6C9650
	int const amount = FPU::Ftol(room > 1.0 ? 1.0 : room);
	int const taken = cell->ReduceTiberium(amount); // 0x480A80
	if (taken <= 0) {
		return false;
	}
	Tiberium.AddAmount(FPU::Chop_To_Float(static_cast<double>(taken)), tiberium);
	// LIBRARY Delta6 a VehicleType's HarvesterLoadRate= (Phobos 0.5).
	restart(Library::Points ? Library::Delta6::Harvester_Load_Rate(Type, RulesClass::Instance->HarvesterLoadRate)
		: RulesClass::Instance->HarvesterLoadRate); // +0x1520
	return true;
}

// gamemd 0x7468C0 UnitClass::UpdateDisguise()
void UnitClass::UpdateDisguise()
{
	// The original raises a COM error (0x7DC720 with E_POINTER) for a unit
	// without a locomotor; every unit has one.
	bool mayDisguise = false;
	if (!IsDisguised()) { // slot 49
		if (!Locomotor->Is_Moving() && Type->DisguiseWhenStill // +0x674, ILocomotion slot 4; +0xD32
			&& static_cast<RadioClass const *>(this)->GetNthLink(0) == nullptr) { // 0x65AD30
			mayDisguise = true;
		}
	}
	bool clear = Locomotor->Is_Moving();
	if (!clear && Unsorted::CurrentFrame % 8 != 0) { // 0xA8ED84
		// An infantryman of a house not allied with the owner in one of the
		// eight cells around (on the bridge level when the unit's cell has
		// a bridge) gives the disguise away for InfantryBlinkDisguiseTime.
		CellStruct cell;
		GetMapCoords(&cell); // slot 110
		bool alt = GetCell()->Tile_Is_Bridge(); // slot 111; 0x486750
		if constexpr (Library::Points) {
			// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge tile, as
			// a concrete one (a wood one does not count).
			alt = alt || Library::Alpha2::Tile_Is_Rail_Bridge(GetCell());
		}
		for (int i = 0; i < 8; ++i) {
			CellStruct const next{static_cast<short>(cell.X + Unsorted::AdjacentCell[i].X),
				static_cast<short>(cell.Y + Unsorted::AdjacentCell[i].Y)}; // 0x89F688
			ObjectClass * const infantry = MapClass::Instance.GetCellAt(next)->GetInfantry(alt); // 0x5657A0, 0x47EC40
			if (infantry != nullptr && !Owner->IsAlliedWith(infantry)) { // +0x21C; 0x4F9A90
				// The clock word gets a stack word the executable never
				// set; it is left as it is.
				InfantryBlinkTimer.StartTime = Unsorted::CurrentFrame; // +0x1E0
				InfantryBlinkTimer.TimeLeft = RulesClass::Instance->InfantryBlinkDisguiseTime; // +0x1E8; rules +0x1014
				clear = true;
				break;
			}
		}
	}
	if (clear) {
		ClearDisguise(); // slot 284
	} else if (mayDisguise && InfantryBlinkTimer.GetTimeLeft() == 0) { // 0x1E0 in line
		// One of DefaultMirageDisguises at random (the scenario's numbers),
		// the index capped at the last. The original reads the entry before
		// the list when it is empty; no disguise is taken then.
		RulesClass const * const rules = RulesClass::Instance;
		// LIBRARY Delta6 DefaultMirageDisguises= per VehicleType (Phobos
		// 0.5): the vehicle's own list.
		int const last = (Library::Points ? Library::Delta6::Mirage_Count(Type, rules->DefaultMirageDisguises.Count)
										  : rules->DefaultMirageDisguises.Count) - 1; // +0x1008
		int index = ScenarioClass::Instance->Random.RandomRanged(0, last); // 0xA8B230 +0x218; 0x65C7E0
		if (index >= last) {
			index = last;
		}
		ObjectTypeClass * const disguise = index < 0 ? nullptr
			: Library::Points ? Library::Delta6::Mirage_Disguise(Type, index, rules->DefaultMirageDisguises.Items)
							  : rules->DefaultMirageDisguises.Items[index]; // +0xFFC
		if (disguise != nullptr) {
			Disguise = disguise;                            // +0x518
			DisguisedAsHouse = nullptr;                     // +0x51C
			Disguised = true;                               // +0x1D8
			DisguiseCreationFrame = Unsorted::CurrentFrame; // +0x1DC
			RadarTrackingFlash(); // slot 295
		}
	}
	// The mind control ring above the unit is hidden while it is disguised
	// from other players.
	if (MindControlRingAnim != nullptr) { // +0x2C8
		MindControlRingAnim->Invisible = IsDisguised() && !Owner->IsControlledByCurrentPlayer(); // slot 49; 0x50B6F0; +0x19D
	}
}
