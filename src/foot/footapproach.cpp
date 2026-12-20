// FootClass::ApproachTarget (wave 21a, foundation), read in the disassembly
// of 0x4D5690 (the pseudocode loses its stack variables) with the
// pseudocode for the outline. AircraftClass's slot 335 is this body;
// InfantryClass's (0x522340) and UnitClass's (0x7414E0) call it.
#include "foot/footclass.h"

#include "astar/astarclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma12.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "saveload/classids.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

namespace {

// The turns tried around the target, in 1/256 of a circle, added to the
// direction from the target to the foot (0x8224DC, 25 ints).
int const ApproachTurns[25] = {0, 1, -1, 2, -2, 3, -3, 4, -4, 5, -5, 6, -6, 8, -8, 16, -16, 24, -24, 32, -32, 48, -48, 64, -64};

// The 16-bit direction of an angle in radians: less a quarter turn
// (0x7E2820), times -32768 / pi (0x7E2818), truncated (0x7C5F00), the
// low word kept.
unsigned short DirectionOf(double radians)
{
	double const quarterTurn = 0x1.921fb54442d18p+0;     // 0x7E2820
	double const unitsPerRadian = -0x1.45f07af68ecefp+13; // 0x7E2818
	return static_cast<unsigned short>(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(radians, quarterTurn),
		unitsPerRadian)));
}

// A 16-bit direction in radians: sign-extended, less 0x3FFF, times the
// double at 0x7E2810 (-2 pi / 65536, a hair short).
double RadiansOf(int raw)
{
	int const units = static_cast<int>(static_cast<short>(raw)) - 0x3FFF;
	return FPU::Chop_Multiply(static_cast<double>(units), -0x1.9222d989f5e57p-14); // 0x7E2810
}

// The distance in the plane, as the body computes it inline: the squares
// of the two differences summed in doubles (exact for map coordinates),
// the game's square root (0x4CAC40), truncated (0x7C5F00).
int PlaneDistance(int dx, int dy)
{
	double const x = static_cast<double>(dx);
	double const y = static_cast<double>(dy);
	return FPU::Ftol(Math::sqrt(x * x + y * y));
}

// The cell of a position: each coordinate divided by 256 toward zero and
// kept as a short ((v + ((v >> 31) & 0xFF)) >> 8).
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

// The middle of a cell in leptons.
int MiddleOf(short cell)
{
	return static_cast<int>(cell) * 256 + 0x80;
}

// The larger of the two distances along the axes between two cells.
int CellSpan(CellStruct const & a, CellStruct const & b)
{
	int const dy = static_cast<int>(a.Y) - static_cast<int>(b.Y);
	int const dx = static_cast<int>(a.X) - static_cast<int>(b.X);
	int const y = dy < 0 ? -dy : dy;
	int const x = dx < 0 ? -dx : dx;
	return x > y ? x : y;
}

bool BridgeHeadAt(CellClass const * cell)
{
	return (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0; // +0x140, bit 8
}

// Whether the foot's locomotor is the jumpjet's (defined below
// ApproachTarget, its caller).
bool HasJumpjetLocomotor(FootClass const & foot);

} // namespace

// Whether something moving as the foot could stand in `cell`: the zone of
// the foot's destination cell (GetDestination, slot 19) for its
// MovementZone and its OnBridge flag, then the cell's IsClearToMove for its
// SpeedType (nobody ignored, any level, bridges taken). A CloseRange type
// lifts itself off the map for the question (Mark Up, then Down). Part of
// 0x4D5690, written four times there.
static bool ClearToStand(FootClass & foot, CellStruct const & cell, int movementZone)
{
	bool const lift = foot.GetTechnoType()->CloseRange; // slot 33; +0x695
	if (lift) {
		foot.Mark(MarkType::Up); // slot 73
	}
	CoordStruct buffer;
	CellStruct const destination = CellOf(*foot.GetDestination(&buffer, nullptr)); // slot 19
	int const zone = MapClass::Instance.GetMovementZoneType(destination, static_cast<MovementZone>(movementZone),
		foot.OnBridge); // 0x56D230; +0x8C
	int const speedType = foot.GetTechnoType()->SpeedType; // +0x67C
	bool const clear = MapClass::Instance.GetCellAt(cell)->IsClearToMove(speedType, false, false, zone,
		static_cast<MovementZone>(movementZone), -1, true); // 0x5657A0; 0x4834A0
	if (lift) {
		foot.Mark(MarkType::Down);
	}
	return clear;
}

// gamemd 0x4D5690 FootClass::ApproachTarget(bool)
AbstractClass * FootClass::ApproachTarget(bool unknown)
{
	// `unknown` asks without acting: no target or destination is set and
	// nothing moves; the answer is the same.
	if (LocomotorTarget != nullptr && LocomotorTarget == Target) { // +0x2AC; +0x2B4
		return nullptr;
	}
	if (Target == nullptr) {
		return nullptr;
	}
	int const weaponIndex = SelectWeapon(Target); // slot 185
	int range = GetWeaponRange(weaponIndex);      // slot 90
	if (range >= 0x200) {
		range -= 0x80;
	}
	bool const closeEnough = IsCloseEnough(Target, weaponIndex); // slot 234

	// Out of reach on a Sticky mission, or out of reach for a type that
	// may not approach (CanApproachTarget off, draining, in a bunker or in
	// an open-topped transport) unless attacking, area-guarding for a
	// human or hunting for the computer: the target is dropped.
	bool giveUp = !closeEnough && CurrentMission == Mission::Sticky; // +0xAC
	if constexpr (Library::Points) {
		// LIBRARY Gamma12 "Units in Guard Mission Will not Chase Aircraft"
		// (Ares 3.0): out of reach, an aircraft in the air is let go.
		giveUp = giveUp || (!closeEnough && Library::Gamma12::Guard_Drops(this, Target));
	}
	if (!giveUp) {
		bool canApproach = GetTechnoType()->CanApproachTarget; // slot 33; +0xD33
		if (IsDraining()) { // 0x70FEB0
			canApproach = false;
		}
		if (BunkerLinkedItem != nullptr) { // +0x2E4
			canApproach = false;
		}
		if (InOpenToppedTransport) { // +0x82
			canApproach = false;
		}
		// LIBRARY Delta6 (Phobos 0.5): a vehicle that cannot move (Speed=0,
		// or no ground of its MovementRestrictedTo= around it) neither
		// approaches nor keeps a target out of reach on any mission.
		bool const stuck = Library::Points && !closeEnough && Library::Delta6::Cannot_Move(this);
		if (stuck) {
			canApproach = false;
		}
		if (!closeEnough && !canApproach) {
			bool keep = CurrentMission == Mission::Attack;
			if (CurrentMission == Mission::Area_Guard && Owner->IsControlledByHuman()) { // +0x21C; 0x50B730
				keep = true;
			}
			if (CurrentMission == Mission::Hunt && !Owner->IsControlledByHuman()) {
				keep = true;
			}
			giveUp = !keep || stuck;
		}
	}
	if (giveUp) {
		if (!unknown) {
			SetTarget(nullptr);              // slot 242
			SetDestination(nullptr, true);   // slot 288
		}
		return nullptr;
	}

	// A DeployToFire vehicle standing where no building could stand keeps
	// within 2 cells beyond the target's distance, and its spots must be
	// such ground.
	bool offGround = false;
	if (WhatAmI() == AbstractType::Unit && static_cast<UnitClass *>(this)->Type->DeployToFire) { // slot 11; +0x6C4; +0xE12
		CoordStruct const at = Location; // +0x9C
		// LIBRARY Delta4 (Phobos 0.4): the DeploysInto building's rules.
		if (!(Library::Points ? Library::Delta4::Deploy_Here(static_cast<UnitClass *>(this), at)
				: MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y})->IsGroundBuildable())) { // 0x565730; 0x487C10
			offGround = true;
			int const reach = DistanceFrom3D(Target) + 0x200; // 0x5F6360
			if (range >= reach) {
				range = reach;
			}
		}
	}
	// An aircraft, or a foot on the jumpjet locomotor, takes its first
	// clear spot without a path check.
	bool airborne = WhatAmI() == AbstractType::Aircraft;
	if (HasJumpjetLocomotor(*this)) {
		airborne = true;
	}

	// A destination taken earlier is dropped when CanRecalcApproachTarget
	// and the target has moved more than ApproachTargetResetMultiplier
	// ranges from it (not when only asking). One that stands keeps a foot
	// on the ground where it is going.
	if (Destination != nullptr) { // +0x5A4
		if (Target != nullptr && GetTechnoType()->CanRecalcApproachTarget && !closeEnough) { // +0xD34
			CoordStruct first;
			CoordStruct second;
			CoordStruct const * const at = Target->GetCoords(&first);     // slot 18
			CoordStruct const * const to = Destination->GetCoords(&second);
			// Vector3D (0x41C230) and its length inline, as 0x41C380 computes it.
			int const moved = Math::Length(Vector3D<int>(to->X - at->X, to->Y - at->Y, to->Z - at->Z));
			if (moved > RulesClass::Instance->ApproachTargetResetMultiplier * range && !unknown) { // 0x8871E0; +0xDF8
				unknown_5A0 = nullptr;  // +0x5A0
				Destination = nullptr;
			}
		}
		if (Destination != nullptr && !IsInAir()) { // slot 21
			return nullptr;
		}
	}
	// LIBRARY Delta4 (Phobos 0.4): a carrier whose spawns may not leave
	// from under a bridge moves out, to a spot away from bridge heads.
	bool const offBridge = Library::Points && Library::Delta4::Spawner_Under_Bridge(this, weaponIndex);
	if (closeEnough && IsInPlayfield && !offGround && !offBridge) { // +0x3D5
		return nullptr;
	}

	// Queued destinations go first: the first one is the answer, set as
	// the destination (not forced) and taken off the queue.
	if (unknown_abstract_array_588.Count > 0) { // +0x588 (+0x598, +0x58C)
		AbstractClass * const next = unknown_abstract_array_588.Items[0];
		if (!unknown) {
			SetDestination(next, false);
			// The first entry removed inline; the count is read again every
			// step.
			if (unknown_abstract_array_588.Count > 0) {
				--unknown_abstract_array_588.Count;
				for (int i = 0; i < unknown_abstract_array_588.Count;) {
					++i;
					unknown_abstract_array_588.Items[i - 1] = unknown_abstract_array_588.Items[i];
				}
			}
		}
		return next;
	}

	// A destroyable cliff is approached through the nearest cell of its
	// tile, seen from where the foot is going.
	if (Target->WhatAmI() == AbstractType::Cell) {
		CellClass * const cliff = static_cast<CellClass *>(Target);
		if (cliff->Tile_Is_DestroyableCliff()) { // 0x486900
			CoordStruct buffer;
			CellStruct const from = CellOf(*GetDestination(&buffer, nullptr)); // slot 19
			CellStruct nearest;
			CellStruct const tile = *MapClass::Instance.NearestTileCell(&nearest, cliff->MapCoords, from); // 0x586FC0; +0x24
			if (!unknown) {
				SetTarget(MapClass::Instance.GetCellAt(tile));
			}
		}
	}
	// A building's foundation widens the range by 64 leptons a cell of its
	// width and height.
	if (Target->WhatAmI() == AbstractType::Building && Target != nullptr) {
		BuildingTypeClass const * const type = static_cast<BuildingClass *>(Target)->Type; // +0x520
		int const height = type->GetFoundationHeight(false); // 0x45ECA0
		range += (height + type->GetFoundationWidth()) * 64;  // 0x45EC90; shl 6
	}
	// The spots are sought a margin inside the range: 281.6 leptons for a
	// soldier (0x7E9228), 179.2 for the rest (0x7E9250), chopped; at least
	// a cell when anything is left.
	double const margin = WhatAmI() == AbstractType::Infantry ? 281.6 : 179.2;
	int const inside = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(range), margin));
	range = inside <= 0 ? 0 : inside;
	if (range > 0 && range <= 0x100) {
		range = 0x100;
	}

	CoordStruct buffer;
	CoordStruct target = *Target->GetCoords(&buffer); // slot 18
	CellStruct targetCell = CellOf(target);
	// The candidate cell; the target's until a spot is tried, then the last
	// one tried (the fallback below searches around it).
	CellStruct cell = targetCell;
	CoordStruct const * const me = GetCoords(&buffer);
	// The direction from the target to the foot, rounded to 1/256 turns.
	// (The executable keeps the high word of the foot's X in the register
	// beside it; the shifts drop it.)
	unsigned const turn = DirectionOf(Math::atan2(static_cast<double>(target.Y) - static_cast<double>(me->Y),
		static_cast<double>(me->X) - static_cast<double>(target.X))); // 0x4CAE30
	int const facing = static_cast<int>(((turn >> 7) + 1) >> 1) & 0xFF;

	bool found = false;
	bool targetOnBridge = false;
	if (Target->WhatAmI() == AbstractType::Cell) {
		targetOnBridge = BridgeHeadAt(static_cast<CellClass *>(Target));
	} else if (Target != nullptr && (Target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0) { // +0x14
		targetOnBridge = static_cast<ObjectClass *>(Target)->OnBridge; // +0x8C
	}
	if (WhatAmI() == AbstractType::Infantry && GetTechnoType()->CloseRange // +0x695
		&& static_cast<double>(range) < 332.8) { // 0x7E9248
		range = 0x14C;
	}

	// A CloseRange type next to its target (cell middles 384 leptons or
	// less apart) moves straight to the soldier spot of its own cell
	// nearest the target when that is nearer than the cell's middle
	// (Force_Immediate_Destination), and takes the target's cell.
	if (GetTechnoType()->CloseRange) {
		CoordStruct scratch;
		CoordStruct const mine = *GetCell()->GetCoords(&scratch); // slot 111; slot 18
		CoordStruct theirs;
		if (Target != nullptr && (Target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
			theirs = *AbstractClass::AsTechno(Target)->GetCell()->GetCoords(&scratch);
		} else {
			theirs = *Target->GetCoords(&scratch);
		}
		CoordStruct const near = *MapClass::Instance.GetTargetCell(Point2D{mine.X, mine.Y})->GetCoords(&scratch);
		CoordStruct const far = *MapClass::Instance.GetTargetCell(Point2D{theirs.X, theirs.Y})->GetCoords(&scratch);
		int const apart = PlaneDistance(near.X - far.X, near.Y - far.Y);
		if (static_cast<double>(apart) <= 384.0) { // 0x7E9240
			CellClass * const here = GetCell();
			CoordStruct spot;
			CoordStruct const at = *Target->GetCoords(&scratch);
			spot = *here->FindInfantrySubposition(&spot, at, false, false, true); // 0x481180
			if (PlaneDistance(spot.X - theirs.X, spot.Y - theirs.Y) < apart) {
				if (!unknown) {
					bool move = true;
					if constexpr (Fixes::Enabled) {
						// FIX FootApproachNoLocomotor: the executable raises
						// a COM error (0x7DC720) for a foot without a
						// locomotor (E_POINTER, here and at the jumpjet test)
						// and for a locomotor without IPersist; this moves
						// nothing here and takes the locomotor as not the
						// jumpjet's.
						move = Locomotor != nullptr;
					}
					if (move) {
						if (Locomotor == nullptr) {
							ComSupport::Issue_Error(ComSupport::PointerError);
						}
						Locomotor->Force_Immediate_Destination(spot); // ILocomotion slot 30
					}
				}
				found = true;
			}
		}
	}
	// The target's height on the ground is the map's there, a bridge's
	// above a bridge head.
	if (Target->IsOnFloor()) { // slot 20
		target.Z = MapClass::Instance.GetZPos(target); // 0x578080
		if (BridgeHeadAt(MapClass::Instance.GetTargetCell(Point2D{target.X, target.Y}))) {
			target.Z += Unsorted::BridgeHeight; // the foot code's copy, 0x8B3DF4
		}
	}

	int const movementZone = GetTechnoType()->MovementZone; // +0x5B4
	// Rings around the target from the range inward by a cell while they
	// are wider than 204.8 leptons (0x7E9238); on each ring the 25 turns,
	// nearest the foot's side first. A spot (the middle of its cell, a
	// soldier spot for a CloseRange soldier) is taken when it is in range
	// (or, for a CloseRange type, nearer than 307.2), inside the usable
	// area and clear to stand in; a vehicle or aircraft whose spot is not
	// clear walks the 8 neighbours from it (each step from the last, not
	// from the spot: kept). A clear spot is the answer for an aircraft or
	// jumpjet; anything else needs a path from it to the target, or from
	// its destination to it, at most 8 cells longer than the cells
	// between them.
	bool accept = found;
	if (!found && !(static_cast<double>(range) <= 204.8)) {
		int ring = range;
		do {
			double const reach = static_cast<double>(ring);
			for (int step = 0; step < 25 && !accept; ++step) {
				double const angle = RadiansOf(((ApproachTurns[step] + facing) & 0xFF) << 8);
				CoordStruct spot;
				spot.Y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(target.Y),
					FPU::Chop_Multiply(Math::sin(angle), reach))); // 0x4CACB0
				spot.X = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), reach),
					static_cast<double>(target.X))); // 0x4CAD00
				spot.Z = target.Z;
				if (WhatAmI() == AbstractType::Infantry && GetTechnoType()->CloseRange) {
					CellClass * const there = MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y});
					CoordStruct scratch;
					CoordStruct const at = *Target->GetCoords(&scratch);
					CoordStruct sub;
					spot = *there->FindInfantrySubposition(&sub, at, false, false, true);
				} else {
					CellStruct const middle = CellOf(spot);
					spot = CoordStruct{MiddleOf(middle.X), MiddleOf(middle.Y), 0};
				}
				if (offGround && !(Library::Points ? Library::Delta4::Deploy_Here(static_cast<UnitClass *>(this), spot)
						: MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y})->IsGroundBuildable())) {
					continue;
				}
				if (offBridge && Library::Delta4::Bridge_Spot(spot)) {
					continue;
				}
				spot.Z = MapClass::Instance.GetZPos(spot);
				if (BridgeHeadAt(MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y}))) {
					spot.Z += Unsorted::BridgeHeight;
				}
				CoordStruct scratch;
				CoordStruct const * at = Target->GetCoords(&scratch);
				int gap = PlaneDistance(spot.X - at->X, spot.Y - at->Y);
				// The slot's weapon type is read unchecked (a slot always
				// exists for the index SelectWeapon gave).
				// LIBRARY Gamma7 Solid Buildings (Ares 0.A): a spot whose line
				// an enemy's solid building blocks is out of range, here and
				// below.
				if ((!InRange(&spot, Target, GetWeapon(weaponIndex)->WeaponType) // slot 254; 0x6F7220
						|| (Library::Points ? Library::Gamma7::Line_Blocked(this, spot, Target,
												  GetWeapon(weaponIndex)->WeaponType)
											: false))
					&& !(GetTechnoType()->CloseRange && static_cast<double>(gap) < 307.2)) { // 0x7E9230
					continue;
				}
				cell = CellOf(spot);
				if (!MapClass::Instance.IsWithinUsableArea(cell, true)) { // 0x578460
					continue;
				}
				bool clear = ClearToStand(*this, cell, movementZone);
				if (!clear) {
					if (WhatAmI() == AbstractType::Infantry) {
						continue;
					}
					CoordStruct const keptSpot = spot;
					CellStruct const keptCell = cell;
					for (int i = 0; i < 8 && !clear; ++i) {
						CellStruct const & offset = Unsorted::AdjacentCell[i & 7]; // 0x89F688
						cell.X = static_cast<short>(cell.X + offset.X);
						cell.Y = static_cast<short>(cell.Y + offset.Y);
						spot = CoordStruct{MiddleOf(cell.X), MiddleOf(cell.Y), 0};
						if (offBridge && Library::Delta4::Bridge_Spot(spot)) {
							continue;
						}
						at = Target->GetCoords(&scratch);
						gap = PlaneDistance(spot.X - at->X, spot.Y - at->Y);
						if ((!InRange(&spot, Target, GetWeapon(weaponIndex)->WeaponType)
								|| (Library::Points ? Library::Gamma7::Line_Blocked(this, spot, Target,
														  GetWeapon(weaponIndex)->WeaponType)
													: false))
							&& !(GetTechnoType()->CloseRange && static_cast<double>(gap) < 307.2)) {
							continue;
						}
						clear = ClearToStand(*this, cell, movementZone);
					}
					if (!clear) {
						spot = keptSpot;
						cell = keptCell;
						continue;
					}
				}
				int span = CellSpan(cell, targetCell);
				CellClass * const there = MapClass::Instance.GetCellAt(cell);
				if (airborne) {
					accept = true;
					break;
				}
				bool const thereOnBridge = BridgeHeadAt(there);
				if (AStarClass::Instance.AttemptPath(&cell, &targetCell, this, thereOnBridge, targetOnBridge,
						static_cast<MovementZone>(-1)) <= span + 8) { // 0x87E8B8; 0x42D170
					accept = true;
					break;
				}
				CoordStruct destinationBuffer;
				CellStruct goal = CellOf(*GetDestination(&destinationBuffer, nullptr)); // slot 19
				CellStruct start = goal;
				span = CellSpan(goal, cell);
				bool const goalOnBridge = IsOnBridge(nullptr); // slot 47
				if (AStarClass::Instance.AttemptPath(&start, &cell, this, goalOnBridge, thereOnBridge,
						static_cast<MovementZone>(-1)) <= span + 8) {
					accept = true;
					break;
				}
			}
			if (accept) {
				break;
			}
			ring -= 0x100;
		} while (!(static_cast<double>(ring) <= 204.8));
	}
	if (accept) {
		if (!unknown) {
			SetDestination(MapClass::Instance.GetCellAt(cell), true);
		}
		return MapClass::Instance.GetCellAt(cell);
	}

	// No spot: a HunterSeeker, or a VehicleThief soldier, heads for the
	// target itself and answers it (the target as it is after the order).
	if (GetTechnoType()->HunterSeeker // +0xD27
		|| (WhatAmI() == AbstractType::Infantry && static_cast<InfantryClass *>(this)->Type->VehicleThief)) { // +0x6C0; +0xEC6
		if (!unknown) {
			SetDestination(Target, true);
		}
		return Target;
	}
	// Anything else drops the target and goes to a free cell near the last
	// candidate cell (none: no destination); the answer is null either way.
	CellStruct const anywhere{0, 0};
	CoordStruct destinationBuffer;
	CellStruct const goal = CellOf(*GetDestination(&destinationBuffer, nullptr)); // slot 19
	CellStruct const goalCopy = goal;
	bool const cellOnBridge = BridgeHeadAt(MapClass::Instance.GetCellAt(cell));
	int const zone = MapClass::Instance.GetMovementZoneType(goalCopy, static_cast<MovementZone>(movementZone),
		IsOnBridge(nullptr)); // slot 47
	CellStruct nearby;
	cell = *MapClass::Instance.NearByLocation(nearby, cell, GetTechnoType()->SpeedType, zone,
		static_cast<MovementZone>(movementZone), cellOnBridge, 1, 1, false, true, false, false, anywhere, false,
		false); // 0x56DC20
	if (!unknown) {
		SetTarget(nullptr);
		if (cell.X != Jumpjet_NoCell.X || cell.Y != Jumpjet_NoCell.Y) { // 0x8B3D88
			SetDestination(MapClass::Instance.GetCellAt(cell), true);
		} else {
			SetDestination(nullptr, true);
		}
	}
	return nullptr;
}

namespace {

// Whether the foot's locomotor is the jumpjet's: its class id through
// IPersist (the holder assigned by 0x45A050's query and released by
// 0x4B4D50) against {92612C46-F71F-11D1-AC9F-006008055BB5} (0x7E9AC0).
// The executable raises a COM error for a foot without a locomotor (E_POINTER),
// a failed IPersist query other than E_NOINTERFACE (its HRESULT) and a
// locomotor without IPersist (E_POINTER). The original holds the IPersist
// reference until it returns; it is let go at once here (nothing in
// between touches the locomotor's count).
bool HasJumpjetLocomotor(FootClass const & foot)
{
	if constexpr (Fixes::Enabled) {
		// FIX FootApproachNoLocomotor (as above)
		if (foot.Locomotor == nullptr) { // +0x674
			return false;
		}
	} else if (foot.Locomotor == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError);
	}
	COM::IPersist * persist = nullptr;
	ILocomotion * holder = foot.Locomotor;
	long const asked = LocomotionClass::AssignPersist(&persist, &holder);
	if constexpr (!Fixes::Enabled) {
		if (static_cast<int>(asked) < 0 && asked != static_cast<long>(0x80004002u)) { // E_NOINTERFACE
			ComSupport::Issue_Error(asked);
		}
		if (persist == nullptr) {
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
	}
	bool jumpjet = false;
	if (persist != nullptr) {
		ClassID id;
		persist->GetClassID(&id); // IPersist slot 3
		jumpjet = Platform_SameId(id, ClassIds::JumpjetLocomotion);
	}
	LocomotionClass::ReleaseHolder(&persist);
	return jumpjet;
}

} // namespace
