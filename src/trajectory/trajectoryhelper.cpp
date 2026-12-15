#include "trajectory/trajectoryhelper.h"

#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

namespace {

// The cell a lepton position lies in: both coordinates divided by 256
// toward zero and cut to 16 bits, as the inlined code does.
CellStruct CellOf(int x, int y)
{
	CellStruct cell;
	cell.X = static_cast<short>(x / 256);
	cell.Y = static_cast<short>(y / 256);
	return cell;
}

bool HoldsWall(CellClass const * cell)
{
	return cell->OverlayTypeIndex != -1 && OverlayTypeClass::Array.Items[cell->OverlayTypeIndex]->Wall;
}

// The house the cell's wall belongs to. The original indexes the house
// array with WallOwnerIndex unchecked; a negative index counts as no owner
// here (as in IsWallHit).
HouseClass const * WallOwner(CellClass const * cell)
{
	return cell->WallOwnerIndex >= 0 ? HouseClass::ArrayItems[cell->WallOwnerIndex] : nullptr;
}

int Absolute(int value)
{
	// cdq / xor / sub: INT_MIN stays INT_MIN.
	unsigned const sign = value < 0 ? 0xFFFFFFFFu : 0u;
	return static_cast<int>((static_cast<unsigned>(value) ^ sign) - sign);
}

} // namespace

// gamemd 0x4CC680 TrajectoryHelper::IsCliffHit(CellClass const*, CellClass const*, CellClass const*)
bool TrajectoryHelper::IsCliffHit(CellClass const * source, CellClass const * before, CellClass const * after)
{
	// `source` in ECX, `before` in EDX, `after` on the stack.
	if (after->GetLevel() - before->GetLevel() >= 4) {
		if (after->GetLevel() - source->GetLevel() > 0) {
			return true;
		}
	}
	return false;
}

// gamemd 0x4CC360 TrajectoryHelper::GetObstacle(CellClass const*, CellClass const*, CellClass const*, CoordStruct, BulletTypeClass const*, HouseClass const*)
CellClass * TrajectoryHelper::GetObstacle(CellClass const * source, CellClass const * target, CellClass const * bulletCell,
                                          CoordStruct position, BulletTypeClass const * type, HouseClass const * owner)
{
	// `source` in ECX, `target` in EDX. Converted from the disassembly
	// (the pseudocode loses the registers); IsCliffHit and IsWallHit are
	// inlined in the original, twice each.
	CellStruct const where = CellOf(position.X, position.Y);
	CellClass * const cell = MapClass::Instance.GetCellAt(where);
	if constexpr (Library::Points) {
		// LIBRARY Delta4 SubjectToLand=, SubjectToWater= (Phobos 0.4).
		if (Library::Delta4::Surface_Blocks(type, cell, source, target)) {
			return cell;
		}
	}

	bool cliff = false;
	if (type->SubjectToCliffs) {
		cliff = cell->GetLevel() - bulletCell->GetLevel() >= 4 && cell->GetLevel() - source->GetLevel() > 0;
	}
	if (!cliff) {
		if (!type->SubjectToWalls) {
			return nullptr;
		}
		bool const wall = HoldsWall(cell);
		if (cell == target || !wall) {
			return nullptr;
		}
		if (static_cast<signed char>(source->Level) > static_cast<signed char>(target->Level)) {
			return nullptr;
		}
		if (RulesClass::Instance->AlliedWallTransparency) {
			HouseClass const * const wallOwner = WallOwner(cell);
			if (wallOwner != nullptr && wallOwner->IsAlliedWith(owner)) {
				return nullptr;
			}
		}
	}

	// Something stands in the cell. Within 85 leptons of its centre it
	// stops the shot.
	CoordStruct centre;
	cell->GetCoords(&centre); // slot 18
	int const dx = position.X - centre.X;
	int const dy = position.Y - centre.Y;
	int const dz = position.Z - centre.Z;
	double const fx = static_cast<double>(dx);
	double const fy = static_cast<double>(dy);
	double const fz = static_cast<double>(dz);
	double const sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(fx, fx), FPU::Chop_Multiply(fz, fz)), FPU::Chop_Multiply(fy, fy));
	if (FPU::Ftol(Math::sqrt(sum)) <= 85) {
		return cell;
	}

	// Farther out it depends on which way the shot runs: along X (the
	// cells' X distance the larger) a position that is mostly off in Y is
	// tested again, and the other way round; a diagonal shot (equal
	// distances) is stopped at once.
	CoordStruct from;
	source->GetCoords(&from);
	CoordStruct to;
	target->GetCoords(&to);
	int const shotX = Absolute(from.X - to.X);
	int const shotY = Absolute(from.Y - to.Y);
	int const offX = Absolute(dx);
	int const offY = Absolute(dy);
	if (shotY < shotX) {
		if (!(offY > offX)) {
			return cell;
		}
	} else if (shotY == shotX) {
		return cell;
	} else if (offX <= offY) {
		return cell;
	}

	// Quirk kept: the second test looks the same cell up again (the same
	// CellStruct) and repeats the two tests on it, which give the answers
	// they gave above. So whatever the distance and the direction, a cell
	// that passed the first tests is returned; the order of the reads is
	// kept as the executable has it.
	CellClass * const again = MapClass::Instance.GetCellAt(where);
	if (type->SubjectToCliffs) {
		if (again->GetLevel() - bulletCell->GetLevel() >= 4 && again->GetLevel() - source->GetLevel() > 0) {
			return cell;
		}
	}
	if (!type->SubjectToWalls) {
		return nullptr;
	}
	bool const wall = HoldsWall(again);
	if (again == target || !wall) {
		return nullptr;
	}
	if (static_cast<signed char>(source->Level) > static_cast<signed char>(target->Level)) {
		return nullptr;
	}
	if (RulesClass::Instance->AlliedWallTransparency) {
		HouseClass const * const wallOwner = WallOwner(again);
		if (wallOwner != nullptr && wallOwner->IsAlliedWith(owner)) {
			return nullptr;
		}
	}
	return cell;
}

// gamemd 0x4CC100 TrajectoryHelper::FindFirstObstacle(CoordStruct const&, CoordStruct const&, BulletTypeClass const*, HouseClass const*)
CellClass * TrajectoryHelper::FindFirstObstacle(CoordStruct const & source, CoordStruct const & target,
                                                BulletTypeClass const * type, HouseClass const * owner)
{
	// `source` in ECX, `target` in EDX.
	// LIBRARY Delta4 SubjectToLand=, SubjectToWater= (Phobos 0.4).
	if (!type->SubjectToCliffs && !type->SubjectToWalls && !(Library::Points && Library::Delta4::Surface_Keys(type))) {
		return nullptr;
	}
	CellStruct const sourceCell = CellOf(source.X, source.Y);
	CellStruct const targetCell = CellOf(target.X, target.Y);
	int steps = Absolute(sourceCell.X - targetCell.X);
	int const stepsY = Absolute(sourceCell.Y - targetCell.Y);
	if (!(steps > stepsY)) {
		steps = stepsY;
	}
	// The whole way divided by the number of steps, each part toward zero.
	CoordStruct step;
	if (steps == 0) {
		step.X = 0;
		step.Y = 0;
		step.Z = 0;
	} else {
		step.X = (target.X - source.X) / steps;
		step.Y = (target.Y - source.Y) / steps;
		step.Z = (target.Z - source.Z) / steps;
	}
	CellClass * const from = MapClass::Instance.GetCellAt(sourceCell);
	CellClass * const to = MapClass::Instance.GetCellAt(targetCell);
	CellClass * current = from;
	CoordStruct offset;
	offset.X = 0;
	offset.Y = 0;
	offset.Z = 0;
	for (int i = 0; i < steps; ++i) {
		CoordStruct position;
		position.X = offset.X + source.X;
		position.Y = source.Y + offset.Y;
		position.Z = offset.Z + source.Z;
		CellClass * const hit = GetObstacle(from, to, current, position, type, owner);
		if (hit != nullptr) {
			return hit;
		}
		current = MapClass::Instance.GetCellAt(CellOf(position.X, position.Y));
		offset.X += step.X;
		offset.Y += step.Y;
		offset.Z += step.Z;
	}
	return nullptr;
}

// gamemd 0x4CC6D0 TrajectoryHelper::IsWallHit(CellClass const*, CellClass const*, CellClass const*, HouseClass const*)
bool TrajectoryHelper::IsWallHit(CellClass const * source, CellClass const * cell, CellClass const * target, HouseClass const * house)
{
	bool const wall = cell->OverlayTypeIndex != -1 && OverlayTypeClass::Array.Items[cell->OverlayTypeIndex]->Wall;
	if (cell != target && wall && source->Level <= target->Level) {
		if (RulesClass::Instance->AlliedWallTransparency) {
			HouseClass const * const owner = cell->WallOwnerIndex >= 0 ? HouseClass::ArrayItems[cell->WallOwnerIndex] : nullptr;
			if (owner != nullptr && owner->IsAlliedWith(house)) {
				return false;
			}
		}
		return true;
	}
	return false;
}

// gamemd 0x4CC310 TrajectoryHelper::FindFirstImpenetrableObstacle(CoordStruct const &, CoordStruct const &, WeaponTypeClass const *, HouseClass const *)
CellClass * TrajectoryHelper::FindFirstImpenetrableObstacle(CoordStruct const & source, CoordStruct const & target,
	WeaponTypeClass const * weapon, HouseClass const * owner)
{
	CellClass * const cell = FindFirstObstacle(source, target, weapon->Projectile, owner); // +0xA0
	if (cell != nullptr && cell->ConnectsToOverlay(-1, -1) && weapon->Warhead->Wall) { // +0xAC, +0x144
		return nullptr;
	}
	return cell;
}
