// Library Gamma 9 (Ares 0.D): the bug fixes of 0.D (bugfixes/type1,
// type2, type3; gamma9.h): subterranean units leaving the map, occupiers
// promoted inside, the dock search's distance overflow, enemy units on
// refineries' and war factories' passable cells, AmbientDamage=0
// railguns, carryall cargo, layer sorting.

#include "library/gamma9.h"

#include "aircraft/aircraftclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "object/objectclass.h"
#include "runtime/structures.h"
#include "techno/technoclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <algorithm>
#include <climits>
#include <utility>
#include <vector>

namespace Library {
namespace Gamma9 {

bool Tunnel_Nowhere(CoordStruct const & to)
{
	return In_Series() && to.X == 0 && to.Y == 0 && to.Z == 0;
}

void Promote_Occupant(TechnoClass * occupant)
{
	if (In_Series() && occupant != nullptr) {
		occupant->CurrentRanking = occupant->Veterancy.GetRemainingLevel();
	}
}

int Dock_Distance(AbstractClass const * self, AbstractClass * building, int stock)
{
	if (!In_Series() || self == nullptr || building == nullptr) {
		return stock;
	}
	CoordStruct ours;
	self->GetCoords(&ours);
	CoordStruct theirs;
	building->GetCoords(&theirs);
	long long const dx = static_cast<long long>(ours.X) - theirs.X;
	long long const dy = static_cast<long long>(ours.Y) - theirs.Y;
	long long const squared = dx * dx + dy * dy;
	return squared > INT_MAX ? INT_MAX : static_cast<int>(squared);
}

bool Bars_Enemy(BuildingClass const * building, CellClass const * cell, HouseClass const * owner)
{
	if (!In_Series() || building == nullptr || cell == nullptr || owner == nullptr || building->Type == nullptr
		|| building->Owner == nullptr) {
		return false;
	}
	if (!building->Type->Refinery && !building->Type->WeaponsFactory) {
		return false;
	}
	if (cell->GetBuilding() != building || building->BlocksCell(cell)) {
		return false;
	}
	return !building->Owner->IsAlliedWith(owner);
}

bool Skips_Ambient(int damage)
{
	return In_Series() && damage == 0;
}

int Drop_Facing(AircraftClass const * carryall, int stock)
{
	if (!In_Series() || carryall == nullptr) {
		return stock;
	}
	return (((carryall->PrimaryFacing.Current().Raw >> 7) + 1) >> 1) & 0xFF;
}

void Restore_Cargo(FootClass * cargo)
{
	if (!In_Series() || cargo == nullptr) {
		return;
	}
	TechnoTypeClass const * const type = cargo->GetTechnoType();
	if (type == nullptr) {
		return;
	}
	cargo->PrimaryFacing.SetROT(type->ROT);
	cargo->SecondaryFacing.SetROT(Turret_ROT(type, type->ROT));
}

bool Sort_Layer(ObjectClass ** items, int count)
{
	if (!In_Series()) {
		return false;
	}
	if (items == nullptr || count < 2) {
		return true;
	}
	// Each key asked once; equal keys keep their order.
	static std::vector<std::pair<int, ObjectClass *>> keyed; // kept between frames
	keyed.clear();
	for (int i = 0; i < count; ++i) {
		keyed.emplace_back(items[i]->GetYSort(), items[i]);
	}
	std::stable_sort(keyed.begin(), keyed.end(),
		[](std::pair<int, ObjectClass *> const & a, std::pair<int, ObjectClass *> const & b) { return a.first < b.first; });
	for (int i = 0; i < count; ++i) {
		items[i] = keyed[static_cast<std::size_t>(i)].second;
	}
	return true;
}

} // namespace Gamma9
} // namespace Library
