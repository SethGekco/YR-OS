// Library Delta 6 (Phobos 0.6, the development line): the computer's
// base plan rebuilding; delta6.h.
//
// [AI] AI.BasePlan.Rebuild= (yes) and a BuildingType's own (the [AI] one
// when not given): no, a base plan node whose building was put down once
// (BaseNodeClass::Placed: set when a computer's building of the node's type
// unlimbos at its cell, a preplaced one too, BaseClass::MarkNodePlaced) is
// not built again once that building is gone. BaseClass::NextBuildableIndex
// passes it over, both for the next node to build and for the node a
// finished building goes to; in a campaign and in other games alike.
// The first building of a node, repairs and the nodes the computer adds
// for power and its economy (not placed yet) are as before. The house's
// check for its lost yard (the first node next to build, its units then
// sent to hunt, HouseClass::AI_RaiseMoney's look, houseaithink.cpp) sees
// the plan as gamemd does: Plain_Next_Buildable_Index.
//
// Before Delta 6 the keys are not read and gamemd's rules hold.

#include "library/delta6.h"

#include "base/baseclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

bool rebuildGeneral = true; // [AI] AI.BasePlan.Rebuild=
bool plain = false; // Plain_Next_Buildable_Index's look
std::unordered_map<TechnoTypeClass const *, bool> types; // a BuildingType's own

} // namespace

void Read_Rebuild_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	rebuildGeneral = ini->ReadBool("AI", "AI.BasePlan.Rebuild", rebuildGeneral);
}

void Read_Rebuild_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "AI.BasePlan.Rebuild")) {
		return;
	}
	auto const known = types.find(type);
	bool const before = known != types.end() ? known->second : rebuildGeneral;
	types[type] = ini->ReadBool(type->ID, "AI.BasePlan.Rebuild", before);
}

bool Node_Rebuilds(BaseNodeClass const & node)
{
	if (plain || !In_Series() || !node.Placed) {
		return true;
	}
	int const index = node.BuildingTypeIndex;
	if (index < 0 || index >= BuildingTypeClass::Array.Count) {
		return true;
	}
	auto const own = types.find(BuildingTypeClass::Array.Items[index]);
	return own != types.end() ? own->second : rebuildGeneral;
}

int Plain_Next_Buildable_Index(BaseClass & base)
{
	bool const before = plain;
	plain = true;
	int const index = base.NextBuildableIndex(-1);
	plain = before;
	return index;
}

void Reset_Rebuild()
{
	rebuildGeneral = true;
	types.clear();
}

} // namespace Delta6
} // namespace Library
