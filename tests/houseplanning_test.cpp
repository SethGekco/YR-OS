// VERIFIES 0x50E340 (HouseClass::AddRef), VERIFIES 0x50E350 (Release),
// VERIFIES 0x504730 (Size), VERIFIES 0x50BDF0 (GetCountryCostMultiplier),
// VERIFIES 0x50BEB0 (GetFactoryPlantCostMultiplier), VERIFIES 0x50C050
// (GetCountrySpeedMultiplier), VERIFIES 0x50C0A0
// (GetCountryBuildTimeMultiplier), VERIFIES 0x50D9C0 (HasInfantrySelfHeal),
// VERIFIES 0x50D9D0 (HasUnitsSelfHeal), VERIFIES 0x50DA80 (GetEdge),
// VERIFIES 0x50DAC0 (GetOppositeEdge), VERIFIES 0x50DAA0 (GetStartingEdge),
// VERIFIES 0x50DEF0 (GetBaseCenter), VERIFIES 0x50DF30 (GetBaseCenterCoords),
// VERIFIES 0x50E000 (SetBaseSpawnCell), VERIFIES 0x50DFE0 (SetBaseCenter),
// VERIFIES 0x50DFF0 (ClearBaseCenter), VERIFIES 0x50DA00
// (SetPreferredTargetCell), VERIFIES 0x50DA10 (ClearPreferredTargetCell),
// VERIFIES 0x50DA20 (SetPreferredDefensiveCell), VERIFIES 0x50DA50
// (ClearPreferredDefensiveCell), VERIFIES 0x4FC980 (MarkGameOver), VERIFIES
// 0x504740 (EnsurePlanningPathExists), VERIFIES 0x5023B0
// (GetPlanningWaypointAt), VERIFIES 0x502460 (GetPlanningWaypointProperties),
// VERIFIES 0x502290 (SelectedPathWaypointExistsAt), VERIFIES 0x5090F0
// (SelectedPathHasRoom), VERIFIES 0x505360 (AllPrerequisitesAvailable),
// VERIFIES 0x5005B0 (FlagFactoryKind), VERIFIES 0x500700
// (IsFactoryKindFlagged), VERIFIES 0x5007A0 (SetFactoryKindFlag), VERIFIES
// 0x500910 (GetFactoryCount), VERIFIES 0x4FBD80 (GetProducingType), VERIFIES
// 0x4FCE00 (SetColorSchemeAndCredits), VERIFIES 0x4FA2E0 (AdjustThreatPosed),
// VERIFIES 0x4F9700 (GiveWeed), VERIFIES 0x50D560 (AddStartingUnit), VERIFIES
// 0x50D5D0 (ClearStartingUnits), VERIFIES 0x504860 (PreferScout). Expected
// values worked out by hand from the pseudocode.
#include "house/houseclass.h"
#include "w12a_typerules.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "map/waypointpathclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Near(double a, double b)
{
	return a - b < 1e-6 && b - a < 1e-6;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	Unsorted::CurrentFrame = 500;
	RulesClass rules;
	RulesClass::Instance = &rules;
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;

	Check("AddRef and Release answer 1", house.AddRef() == 1 && house.Release() == 1);
	Check("Size", house.Size() == 0x160B8);

	// The multipliers.
	country.CostInfantryMult = 0.5f;
	country.CostUnitsMult = 0.75f;
	country.CostAircraftMult = 1.25f;
	country.CostBuildingsMult = 2.0f;
	country.CostDefensesMult = 3.0f;
	country.SpeedInfantryMult = 1.5f;
	country.SpeedUnitsMult = 1.75f;
	country.SpeedAircraftMult = 0.25f;
	country.BuildtimeInfantryMult = 0.125f;
	country.BuildtimeUnitsMult = 0.375f;
	country.BuildtimeAircraftMult = 0.625f;
	country.BuildtimeBuildingsMult = 0.875f;
	country.BuildtimeDefensesMult = 1.125f;
	house.CostInfantryMult = 5.0f;
	house.CostUnitsMult = 6.0f;
	house.CostAircraftMult = 7.0f;
	house.CostBuildingsMult = 8.0f;
	house.CostDefensesMult = 9.0f;
	InfantryTypeClass infantry;
	UnitTypeClass unit;
	AircraftTypeClass aircraft;
	BuildingTypeClass building;
	BuildingTypeClass defense;
	defense.BuildCat = 5;
	Check("country cost: infantry, units, aircraft",
		Near(house.GetCountryCostMultiplier(&infantry), 0.5) && Near(house.GetCountryCostMultiplier(&unit), 0.75)
		&& Near(house.GetCountryCostMultiplier(&aircraft), 1.25));
	Check("country cost: buildings and defenses",
		Near(house.GetCountryCostMultiplier(&building), 2.0) && Near(house.GetCountryCostMultiplier(&defense), 3.0));
	Check("factory plant cost",
		Near(house.GetFactoryPlantCostMultiplier(&infantry), 5.0) && Near(house.GetFactoryPlantCostMultiplier(&unit), 6.0)
		&& Near(house.GetFactoryPlantCostMultiplier(&aircraft), 7.0) && Near(house.GetFactoryPlantCostMultiplier(&building), 8.0)
		&& Near(house.GetFactoryPlantCostMultiplier(&defense), 9.0));
	Check("country speed", Near(house.GetCountrySpeedMultiplier(&infantry), 1.5) && Near(house.GetCountrySpeedMultiplier(&unit), 1.75)
		&& Near(house.GetCountrySpeedMultiplier(&aircraft), 0.25) && Near(house.GetCountrySpeedMultiplier(&building), 1.0));
	Check("country build time", Near(house.GetCountryBuildTimeMultiplier(&infantry), 0.125) && Near(house.GetCountryBuildTimeMultiplier(&unit), 0.375)
		&& Near(house.GetCountryBuildTimeMultiplier(&aircraft), 0.625) && Near(house.GetCountryBuildTimeMultiplier(&building), 0.875)
		&& Near(house.GetCountryBuildTimeMultiplier(&defense), 1.125));

	// Self heal.
	Check("no self heal", !house.HasInfantrySelfHeal() && !house.HasUnitsSelfHeal());
	house.InfantrySelfHeal = 1;
	house.UnitsSelfHeal = 2;
	Check("self heal", house.HasInfantrySelfHeal() && house.HasUnitsSelfHeal());

	// Edges.
	house.Edge = 1;
	house.StartingEdge = 3;
	Check("GetEdge, opposite, starting", house.GetEdge() == 1 && house.GetOppositeEdge() == 3 && house.GetStartingEdge() == 3);
	house.Edge = 0;
	Check("north faces south", house.GetOppositeEdge() == 2);
	house.Edge = 2;
	Check("south faces north", house.GetOppositeEdge() == 0);
	house.Edge = 3;
	Check("west faces east", house.GetOppositeEdge() == 1);
	house.Edge = 7;
	house.StartingEdge = -1;
	Check("out of range reads as north", house.GetEdge() == 0 && house.GetOppositeEdge() == 0 && house.GetStartingEdge() == 0);

	// Base cells.
	std::vector<CellClass *> cells(0x40000, nullptr);
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	house.SetBaseSpawnCell(CellStruct{10, 20});
	CellStruct center;
	Check("GetBaseCenter falls back to the spawn cell", house.GetBaseCenter(&center) == &center && center == CellStruct{10, 20});
	house.SetBaseCenter(CellStruct{30, 40});
	Check("GetBaseCenter prefers the base centre", house.GetBaseCenter(&center) == &center && center == CellStruct{30, 40});
	house.ClearBaseCenter();
	Check("ClearBaseCenter", house.BaseCenter == CellStruct{0, 0} && house.GetBaseCenter(&center) == &center && center == CellStruct{10, 20});
	house.SetBaseSpawnCell(CellStruct{0, 0});
	CoordStruct coords{1, 2, 3};
	Check("GetBaseCenterCoords with nothing set", house.GetBaseCenterCoords(&coords) == &coords && coords == CoordStruct{0, 0, 0});
	house.SetBaseCenter(CellStruct{3, 4});
	coords = CoordStruct{1, 2, 3};
	house.GetBaseCenterCoords(&coords);
	// No cell is allocated there: InvalidCell answers, with the asked
	// coordinates written into it by GetCellAt and level 0. By hand:
	// 3 * 256 + 128 = 896, 4 * 256 + 128 = 1152, ground height 0.
	Check("GetBaseCenterCoords asks the cell (here InvalidCell at 3, 4)", coords == CoordStruct{896, 1152, 0});

	// Preferred cells.
	house.SetPreferredTargetCell(CellStruct{5, 6});
	Check("SetPreferredTargetCell", house.PreferredTargetCell == CellStruct{5, 6});
	house.ClearPreferredTargetCell();
	Check("ClearPreferredTargetCell", house.PreferredTargetCell == CellStruct{0, 0});
	house.PreferredDefensiveCell2 = CellStruct{9, 9};
	house.SetPreferredDefensiveCell(CellStruct{7, 8});
	Check("SetPreferredDefensiveCell stamps the frame", house.PreferredDefensiveCell == CellStruct{7, 8} && house.PreferredDefensiveCellStartTime == 500
		&& house.PreferredDefensiveCell2 == CellStruct{9, 9});
	house.ClearPreferredDefensiveCell();
	Check("ClearPreferredDefensiveCell", house.PreferredDefensiveCell == CellStruct{0, 0} && house.PreferredDefensiveCell2 == CellStruct{0, 0}
		&& house.PreferredDefensiveCellStartTime == -100);

	// MarkGameOver.
	house.BorrowedTime.StartTime = -1;
	house.BorrowedTime.TimeLeft = 99;
	Check("MarkGameOver", house.MarkGameOver() && house.IsGameOver && house.BorrowedTime.StartTime == 500 && house.BorrowedTime.TimeLeft == 0);
	house.BorrowedTime.TimeLeft = 99;
	Check("MarkGameOver again changes nothing", house.MarkGameOver() && house.BorrowedTime.TimeLeft == 99);
	HouseClass winner;
	winner.IsWinner = true;
	Check("a winner is not marked", !winner.MarkGameOver() && !winner.IsGameOver);
	HouseClass loser;
	loser.IsLoser = true;
	Check("a loser is not marked", !loser.MarkGameOver() && !loser.IsGameOver);

	// Planning paths.
	HouseClass planner;
	Check("no paths yet", planner.PlanningPaths[3] == nullptr);
	planner.EnsurePlanningPathExists(3);
	WaypointPathClass * path3 = planner.PlanningPaths[3];
	Check("EnsurePlanningPathExists makes the path", path3 != nullptr && path3->CurrentWaypointIndex == -1);
	planner.EnsurePlanningPathExists(3);
	Check("and keeps it", planner.PlanningPaths[3] == path3);
	path3->Waypoints.AddItem(WaypointClass{5 * 256 + 10, 6 * 256 + 20, 0});
	path3->Waypoints.AddItem(WaypointClass{7 * 256, 8 * 256, 0});
	CellStruct const at78{7, 8};
	WaypointClass * found = planner.GetPlanningWaypointAt(&at78);
	Check("GetPlanningWaypointAt finds the second waypoint", found == &path3->Waypoints.Items[1]);
	Check("GetPlanningWaypointAt made the paths before the hit, not after it",
		planner.PlanningPaths[0] != nullptr && planner.PlanningPaths[2] != nullptr && planner.PlanningPaths[4] == nullptr);
	CellStruct const at79{7, 9};
	Check("GetPlanningWaypointAt: nothing there", planner.GetPlanningWaypointAt(&at79) == nullptr);
	Check("a search that finds nothing made every path", planner.PlanningPaths[4] != nullptr && planner.PlanningPaths[11] != nullptr);
	int pathIndex = 99;
	unsigned char waypointIndex = 99;
	Check("GetPlanningWaypointProperties", planner.GetPlanningWaypointProperties(found, pathIndex, waypointIndex) && pathIndex == 3 && waypointIndex == 1);
	WaypointClass stray{0, 0, 0};
	Check("GetPlanningWaypointProperties of a stray waypoint", !planner.GetPlanningWaypointProperties(&stray, pathIndex, waypointIndex)
		&& pathIndex == -1 && waypointIndex == 0);
	planner.SelectedPathIndex = 3;
	WaypointClass probe{7 * 256 + 100, 8 * 256 + 100, 0};
	Check("SelectedPathWaypointExistsAt", planner.SelectedPathWaypointExistsAt(&probe) && path3->CurrentWaypointIndex == 1);
	path3->CurrentWaypointIndex = -1;
	rules.MaxWaypointPathLength = 3;
	Check("SelectedPathHasRoom", planner.SelectedPathHasRoom());
	rules.MaxWaypointPathLength = 2;
	Check("SelectedPathHasRoom: full", !planner.SelectedPathHasRoom());
	rules.MaxWaypointPathLength = 3;
	path3->CurrentWaypointIndex = 0;
	Check("SelectedPathHasRoom: a current waypoint", !planner.SelectedPathHasRoom());
	planner.SelectedPathIndex = 12;
	Check("SelectedPathHasRoom: bad index", !planner.SelectedPathHasRoom());

	// AllPrerequisitesAvailable.
	BuildingTypeClass power;
	BuildingTypeClass barracks;
	BuildingTypeClass radar;
	int const firstIndex = BuildingTypeClass::Array.Count;
	BuildingTypeClass::Array.AddItem(&power);     // firstIndex
	BuildingTypeClass::Array.AddItem(&barracks);  // firstIndex + 1
	BuildingTypeClass::Array.AddItem(&radar);     // firstIndex + 2
	rules.BuildPower.AddItem(&power);
	rules.BuildBarracks.AddItem(&barracks);
	BuildingTypeClass item;
	item.Prerequisite.AddItem(firstIndex + 2);  // the radar by index
	item.Prerequisite.AddItem(-1);              // any power plant
	DynamicVectorClass<BuildingTypeClass *> owned;
	Check("no buildings, prerequisites wanted", !house.AllPrerequisitesAvailable(&item, owned, owned.Count));
	owned.AddItem(&radar);
	Check("the radar alone is not enough", !house.AllPrerequisitesAvailable(&item, owned, owned.Count));
	owned.AddItem(&power);
	Check("radar and power", house.AllPrerequisitesAvailable(&item, owned, owned.Count));
	Check("the count limits what is looked at", !house.AllPrerequisitesAvailable(&item, owned, 1));
	item.Prerequisite.AddItem(-3);              // any barracks
	Check("a barracks is wanted too", !house.AllPrerequisitesAvailable(&item, owned, owned.Count));
	owned.AddItem(&barracks);
	Check("all three", house.AllPrerequisitesAvailable(&item, owned, owned.Count));
	BuildingTypeClass free;
	Check("no prerequisites", house.AllPrerequisitesAvailable(&free, owned, 0));
	// A code under -6: the executable reads a null list's count (FIX
	// HousePrerequisiteUnknownGeneric), so only the fix is run.
	if constexpr (Fixes::Enabled) {
		BuildingTypeClass odd;
		odd.Prerequisite.AddItem(-7);
		Check("an unknown generic prerequisite (fix)", !house.AllPrerequisitesAvailable(&odd, owned, owned.Count));
	}

	// Factory kind flags and counts.
	house.FlagFactoryKind(AbstractType::Unit, true, 0);
	house.FlagFactoryKind(AbstractType::BuildingType, false, 5);
	Check("FlagFactoryKind", house.ShipType_53D3 == 1 && house.DefenseType_53D8 == 1 && house.VehicleType_53D2 == 0 && house.BuildingType_53D4 == 0);
	Check("IsFactoryKindFlagged", house.IsFactoryKindFlagged(AbstractType::UnitType, true, 0) && !house.IsFactoryKindFlagged(AbstractType::UnitType, false, 0)
		&& house.IsFactoryKindFlagged(AbstractType::Building, false, 5) && !house.IsFactoryKindFlagged(AbstractType::Building, false, 0)
		&& !house.IsFactoryKindFlagged(AbstractType::House, false, 0));
	house.SetFactoryKindFlag(AbstractType::Infantry, false, 0, true);
	house.SetFactoryKindFlag(AbstractType::Unit, true, 0, false);
	Check("SetFactoryKindFlag", house.InfantryType_53D1 == 1 && house.ShipType_53D3 == 0);
	house.NumAirpads = 1;
	house.NumBarracks = 2;
	house.NumWarFactories = 3;
	house.NumConYards = 4;
	house.NumShipyards = 5;
	Check("GetFactoryCount", house.GetFactoryCount(AbstractType::Aircraft, false) == 1 && house.GetFactoryCount(AbstractType::InfantryType, false) == 2
		&& house.GetFactoryCount(AbstractType::Unit, false) == 3 && house.GetFactoryCount(AbstractType::Building, false) == 4
		&& house.GetFactoryCount(AbstractType::UnitType, true) == 5 && house.GetFactoryCount(AbstractType::Anim, false) == 0);

	// GetProducingType.
	Check("GetProducingType: nothing", house.GetProducingType(AbstractType::Unit) == nullptr && house.GetProducingType(AbstractType::Building) == nullptr
		&& house.GetProducingType(AbstractType::Infantry) == nullptr && house.GetProducingType(AbstractType::Aircraft) == nullptr);
	UnitTypeClass::Array.AddItem(&unit);
	InfantryTypeClass::Array.AddItem(&infantry);
	AircraftTypeClass::Array.AddItem(&aircraft);
	house.ProducingUnitTypeIndex = UnitTypeClass::Array.Count - 1;
	house.ProducingInfantryTypeIndex = InfantryTypeClass::Array.Count - 1;
	house.ProducingAircraftTypeIndex = AircraftTypeClass::Array.Count - 1;
	house.ProducingBuildingTypeIndex = firstIndex + 1;
	Check("GetProducingType", house.GetProducingType(AbstractType::UnitType) == &unit && house.GetProducingType(AbstractType::Infantry) == &infantry
		&& house.GetProducingType(AbstractType::AircraftType) == &aircraft && house.GetProducingType(AbstractType::Building) == &barracks
		&& house.GetProducingType(AbstractType::Cell) == nullptr);

	// SetColorSchemeAndCredits.
	house.SetColorSchemeAndCredits(4, 77, 10000);
	Check("SetColorSchemeAndCredits", house.StartingCredits == 10000 && house.Balance == 10000 && house.ColorSchemeIndex == 4 && country.ColorSchemeIndex == 4);

	// AdjustThreatPosed: the block around flat index 1000 (row 7, column 90).
	unsigned * const flat = &house.ThreatPosedEstimates[0][0];
	house.AdjustThreatPosed(1000, 8);
	Check("AdjustThreatPosed: centre, sides, corners", flat[1000] == 8 && flat[999] == 4 && flat[1001] == 4 && flat[870] == 4 && flat[1130] == 4
		&& flat[869] == 2 && flat[871] == 2 && flat[1129] == 2 && flat[1131] == 2 && flat[998] == 0 && flat[1002] == 0);
	house.AdjustThreatPosed(1000, -5);
	Check("AdjustThreatPosed: taking away, clamped at zero", flat[1000] == 3 && flat[999] == 2 && flat[869] == 1 && flat[868] == 0);
	house.AdjustThreatPosed(1000, -100);
	Check("AdjustThreatPosed: nothing below zero", flat[1000] == 0 && flat[999] == 0 && flat[869] == 0);
	if constexpr (Fixes::Enabled) {
		// (The executable adjusts the fields before the array too.)
		house.AdjustThreatPosed(0, 4);
		Check("AdjustThreatPosed at the corner of the array: outside skipped (fix)", flat[0] == 4 && flat[1] == 2 && flat[130] == 2 && flat[131] == 1);
	}

	// GiveWeed.
	rules.WeedCapacity = 3;
	house.OwnedWeed.AddAmount(1.5f, 0);
	house.GiveWeed(5, 2);
	// GetTotalAmount truncates per type (1.5 counts as 1): 1 + 0 -> add,
	// 1 + 1 -> add, 1 + 2 = 3 is not under 3 -> stop.
	Check("GiveWeed stops at the capacity", house.OwnedWeed.GetAmount(2) == 2.0f && house.OwnedWeed.GetTotalAmount() == 3.0f);
	house.GiveWeed(5, 2);
	Check("GiveWeed over the capacity adds nothing", house.OwnedWeed.GetAmount(2) == 2.0f);

	// Starting units.
	house.AddStartingUnit(&unit, CellStruct{1, 2});
	house.AddStartingUnit(&infantry, CellStruct{3, 4});
	Check("AddStartingUnit", house.StartingUnits.Count == 2 && house.StartingUnits.Items[0]->Unit == &unit && house.StartingUnits.Items[0]->Cell == CellStruct{1, 2}
		&& house.StartingUnits.Items[1]->Unit == &infantry && house.StartingUnits.Items[1]->Cell == CellStruct{3, 4});
	house.ClearStartingUnits();
	Check("ClearStartingUnits", house.StartingUnits.Count == 0 && house.StartingUnits.Items == nullptr);

	// PreferScout.
	HouseClass other;
	house.ScoutNodes.AddItem(ScoutStruct{&other, false});
	house.ScoutNodes.AddItem(ScoutStruct{&winner, false});
	house.ScoutNodes.AddItem(ScoutStruct{&other, false});
	house.PreferScout(&other);
	Check("PreferScout marks that house's nodes", house.ScoutNodes.Items[0].IsPreferred && !house.ScoutNodes.Items[1].IsPreferred && house.ScoutNodes.Items[2].IsPreferred);

	// Undo the shared arrays for whoever runs next in this process.
	BuildingTypeClass::Array.Clear();
	UnitTypeClass::Array.Clear();
	InfantryTypeClass::Array.Clear();
	AircraftTypeClass::Array.Clear();

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
