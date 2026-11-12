#include "unit/unitclass.h"

#include "anim/animclass.h"
#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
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

namespace {

// MERGE: RulesClass::HarvesterLoadRate (+0x1520, [General], 2 from the
// constructor 0x665650) and InfantryBlinkDisguiseTime (+0x1014, 0) are
// not declared yet; until they are, the constructor's values are used.
template<class Rules>
int HarvesterLoadRateOf(Rules const * rules)
{
	if constexpr (requires { rules->HarvesterLoadRate; }) {
		return rules->HarvesterLoadRate;
	} else {
		return 2;
	}
}

template<class Rules>
int InfantryBlinkDisguiseTimeOf(Rules const * rules)
{
	if constexpr (requires { rules->InfantryBlinkDisguiseTime; }) {
		return rules->InfantryBlinkDisguiseTime;
	} else {
		return 0;
	}
}

} // namespace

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
	if (!Type->Harvester || GetStoragePercentage() >= 1.0 || cell->Land != LandType::Tiberium) { // +0x6C4, +0xE0E; slot 173; +0xEC
		restart(0);
		return false;
	}
	if (Type->Weeder) { // +0xE0F
		cell->ReduceVeins(); // 0x486E30
		Tiberium.AddAmount(1.0f, 0); // +0x33C; 0x6C9690
		restart(HarvesterLoadRateOf(RulesClass::Instance) * 3);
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
	restart(HarvesterLoadRateOf(RulesClass::Instance));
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
		bool const alt = GetCell()->Tile_Is_Bridge(); // slot 111; 0x486750
		for (int i = 0; i < 8; ++i) {
			CellStruct const next{static_cast<short>(cell.X + Unsorted::AdjacentCell[i].X),
				static_cast<short>(cell.Y + Unsorted::AdjacentCell[i].Y)}; // 0x89F688
			ObjectClass * const infantry = MapClass::Instance.GetCellAt(next)->GetInfantry(alt); // 0x5657A0, 0x47EC40
			if (infantry != nullptr && !Owner->IsAlliedWith(infantry)) { // +0x21C; 0x4F9A90
				// The clock word gets a stack word the executable never
				// set; it is left as it is.
				InfantryBlinkTimer.StartTime = Unsorted::CurrentFrame; // +0x1E0
				InfantryBlinkTimer.TimeLeft = InfantryBlinkDisguiseTimeOf(RulesClass::Instance); // +0x1E8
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
		int const last = rules->DefaultMirageDisguises.Count - 1; // +0x1008
		int index = ScenarioClass::Instance->Random.RandomRanged(0, last); // 0xA8B230 +0x218; 0x65C7E0
		if (index >= last) {
			index = last;
		}
		ObjectTypeClass * const disguise = index >= 0 ? rules->DefaultMirageDisguises.Items[index] : nullptr; // +0xFFC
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
