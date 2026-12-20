// Library Delta 6 (Phobos 0.5): the jumpjet climbing keys; delta6.h.
//
// - [General] JumpjetClimbPredictHeight= (no): a jumpjet raises its height
//   for what stands up to 5 cells ahead (the page: "5 cells in advance"),
//   not only for the next cell (JumpjetLocomotionClass::Ground_Height_Ahead:
//   gamemd's answer for the next cell, raised to the highest of the four
//   beyond it along the same eighth of the compass; a bridge head's deck
//   counts on its own cell there). At rest it is the cell underneath, as
//   gamemd's.
// - [General] JumpjetClimbWithoutCutOut= (no): a jumpjet that is low
//   against the height it holds no longer stops (Movement_AI's stop below
//   half and a quarter of it, away from its destination's cell): it keeps
//   moving while it climbs. On its own or with the prediction (the page).
// - [General] JumpjetClimbIgnoreBuilding= (no) and [TechnoType]
//   JumpjetClimbIgnoreBuilding= (the general one): a building's height is
//   0 to the climb (a cell with a building is its floor, as
//   CellClass::GetContentTopHeight's other cells are: plus 85 for a techno
//   in it, which gamemd does not ask of a building's cell).

#include "library/delta6.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "locomotion/jumpjetlocomotionclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "types/technotypeclass.h"

#include <algorithm>
#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

bool predict = false;        // [General] JumpjetClimbPredictHeight=
bool withoutCutOut = false;  // [General] JumpjetClimbWithoutCutOut=
bool ignoreBuilding = false; // [General] JumpjetClimbIgnoreBuilding=
std::unordered_map<TechnoTypeClass const *, bool> ignoreByType; // the type's, when given

bool Ignores_Building(ObjectClass const * object)
{
	TechnoTypeClass const * const type = object != nullptr ? object->GetTechnoType() : nullptr;
	if (type != nullptr) {
		auto const found = ignoreByType.find(type);
		if (found != ignoreByType.end()) {
			return found->second;
		}
	}
	return ignoreBuilding;
}

// CellClass::GetContentTopHeight with a building's height 0 when `ignore`.
int Content_Height(CellClass const * cell, bool ignore)
{
	if (!ignore) {
		return cell->GetContentTopHeight();
	}
	int height = cell->GetFloorHeight(Point2D{0x80, 0x80});
	if (Game::IsActive) {
		for (ObjectClass * object = cell->FirstObject; object != nullptr; object = object->NextObject) {
			if (object->WhatAmI() == AbstractType::Building) {
				return height;
			}
		}
	}
	if (cell->FindTechnoNearestTo(Point2D{0, 0}, false, nullptr) != nullptr) {
		height += 85;
	}
	return height;
}

} // namespace

void Read_Climb_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	predict = ini->ReadBool("General", "JumpjetClimbPredictHeight", predict);
	withoutCutOut = ini->ReadBool("General", "JumpjetClimbWithoutCutOut", withoutCutOut);
	ignoreBuilding = ini->ReadBool("General", "JumpjetClimbIgnoreBuilding", ignoreBuilding);
}

void Read_Climb_Techno(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "JumpjetClimbIgnoreBuilding")) {
		return;
	}
	auto const found = ignoreByType.find(type);
	bool const current = found != ignoreByType.end() ? found->second : ignoreBuilding;
	ignoreByType[type] = ini->ReadBool(type->ID, "JumpjetClimbIgnoreBuilding", current);
}

bool Climb_Height_Ahead(JumpjetLocomotionClass const * loco, int * height)
{
	if (!In_Series() || loco == nullptr || loco->LinkedTo == nullptr) {
		return false;
	}
	ObjectClass const * const object = loco->LinkedTo;
	bool const ignore = Ignores_Building(object);
	if (!predict && !ignore) {
		return false; // gamemd's
	}
	int const bridge = InitialValues::g_abc5dc; // the jumpjet's copy of the bridge's height
	CoordStruct const at = object->Location;
	CellClass const * const under = MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y});
	int here = Content_Height(under, ignore);
	if ((under->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) {
		here += bridge;
	}
	if (!(loco->CurrentSpeed > 0.0)) {
		*height = here;
		return true;
	}
	// gamemd's next cell, one of eight along the facing (its quirk kept: a
	// bridge head ahead raises the height underneath).
	DirStruct const facing = loco->LocomotionFacing.Current();
	int const eighth = (((facing.Raw >> 12) + 1) >> 1) & 7;
	Point2D const step = Unsorted::AdjacentCoord[eighth]; // 0x89F6D8
	CellClass const * const next = MapClass::Instance.GetTargetCell(Point2D{at.X + step.X, at.Y + step.Y});
	int const there = Content_Height(next, ignore);
	if ((next->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) {
		here += bridge;
	}
	int result = there > here ? there : (there + here) / 2;
	if (predict) {
		for (int cells = 2; cells <= 5; ++cells) {
			CellClass const * const far = MapClass::Instance.GetTargetCell(
				Point2D{at.X + step.X * cells, at.Y + step.Y * cells});
			int top = Content_Height(far, ignore);
			if ((far->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) {
				top += bridge;
			}
			result = std::max(result, top);
		}
	}
	*height = result;
	return true;
}

bool Climb_Without_Cut_Out()
{
	return In_Series() && withoutCutOut;
}

void Reset_Climb()
{
	predict = false;
	withoutCutOut = false;
	ignoreBuilding = false;
	ignoreByType.clear();
}

} // namespace Delta6
} // namespace Library
