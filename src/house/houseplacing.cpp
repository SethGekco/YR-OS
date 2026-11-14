// HouseClass: the start of a building's placement (wave 15b, middle range).

#include "house/houseclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"

// gamemd 0x4FB840 HouseClass::BeginPlacement(BuildingClass *, TechnoClass *) (?)
bool HouseClass::BeginPlacement(BuildingClass * factory, TechnoClass * building)
{
	DisplayClass & map = DisplayClass::Instance; // 0x87F7E8
	if (this != CurrentPlayer || map.CurrentBuildingType != nullptr || factory == nullptr // 0xA83D4C, +0x11A8
		|| building == nullptr) {
		return false;
	}
	MapClass::UnselectAll(); // 0x48DC90
	map.SetRepairMode(0); // 0x4AC8C0
	map.SetSellMode(0);   // 0x4AC660
	map.PowerToggleMode = false;  // +0x11B2
	map.PlanningMode = false;     // +0x11B3
	map.PlaceBeaconMode = false;  // +0x11B4
	map.CurrentSWTypeIndex = -1;  // +0x11B8
	// The product is a building: its +0x520 (BuildingClass::Type) is read
	// without asking what it is, as the executable does.
	map.CurrentBuildingType = static_cast<BuildingClass *>(building)->Type; // +0x520
	map.CurrentBuilding = building;                                         // +0x11A4
	map.CurrentBuildingOwnerArrayIndex = ArrayIndex;                        // +0x30 into +0x11AC
	map.SetActiveFoundation(building->GetFoundationData(true)); // slot 66; 0x4A8BF0
	CellStruct factoryCell;
	CellStruct cursor;
	map.SetCursorPos(&cursor, factory->GetMapCoords(&factoryCell)); // slot 110; 0x4A91B0
	factory->Mark(MarkType::Change); // slot 73 with 2
	return true;
}

// gamemd 0x50B760 HouseClass::IsNearBaseSpacer(BuildingTypeClass *, CellStruct const &) (?)
bool HouseClass::IsNearBaseSpacer(BuildingTypeClass * type, CellStruct const & cell) const
{
	if (SessionClass::Instance.GameMode == 0) { // 0xA8B238
		return true;
	}
	int const spacing = RulesClass::Instance->AIBaseSpacing; // +0x1460
	int const width = type->GetFoundationWidth() + 2 * spacing; // 0x45EC90
	int const height = type->GetFoundationHeight(false) + 2 * spacing; // 0x45ECA0
	unsigned const bit = 1u << (static_cast<unsigned>(ArrayIndex) & 31);
	// Quirk kept: the widened size is added to the cell, not to the
	// cell less the spacing, so the area runs from spacing + 1 before the
	// foundation to 2 * spacing + 1 past it. The cell's coordinates are
	// read again for every row and column test.
	for (int x = cell.X - spacing - 1; x < cell.X + width + 1; ++x) {
		for (int y = cell.Y - spacing - 1; y < cell.Y + height + 1; ++y) {
			CellStruct const at{static_cast<short>(x), static_cast<short>(y)};
			if ((MapClass::Instance.GetCellAt(at)->BaseSpacerOfHouses & bit) != 0) { // 0x5657A0; +0xDC
				return true;
			}
		}
	}
	return false;
}

// gamemd 0x506B90 HouseClass::FindUpgradeCell(CellStruct *, BuildingTypeClass const *) (?)
CellStruct * HouseClass::FindUpgradeCell(CellStruct * result, BuildingTypeClass const * upgrade) const
{
	int const index = BuildingTypeClass::FindIndex(upgrade->PowersUpBuilding); // +0xE88; 0x45E7B0
	*result = CellStruct{0, 0};
	if (index == -1) {
		return result;
	}
	BuildingTypeClass const * const target = BuildingTypeClass::Array.Items[index]; // 0xA83C6C
	bool const nextLevel = upgrade->PowersUpToLevel == -1; // +0x16FC
	int fewest = target->Upgrades + 10; // +0x14E0
	BuildingClass const * chosen = nullptr;
	for (int i = 0; i < BuildingClass::Array.Count; ++i) { // 0xA8EB50
		BuildingClass const * const building = BuildingClass::Array.Items[i]; // 0xA8EB44
		if (building->Owner != this || building->Type != target // +0x21C, +0x520
			|| !building->CanTakeUpgrade(upgrade, this)) { // 0x452670
			continue;
		}
		// The level is read as a signed byte (movsx).
		int const level = static_cast<signed char>(building->UpgradeLevel); // +0x702
		if (nextLevel) {
			if (level < fewest) {
				fewest = level;
				chosen = building;
			}
		} else if (level == 0) {
			fewest = level;
			chosen = building;
		}
	}
	if (chosen != nullptr) {
		// cdq / and 0xFF / sar 8: a division by 256 toward zero.
		*result = CellStruct{static_cast<short>(chosen->Location.X / 256), static_cast<short>(chosen->Location.Y / 256)}; // +0x9C, +0xA0
	}
	return result;
}

// gamemd 0x50CAD0 HouseClass::IsBaseNodeReady(BaseNodeClass const &) (?)
bool HouseClass::IsBaseNodeReady(BaseNodeClass const & node) const
{
	int const index = node.BuildingTypeIndex;
	if (index < 0) {
		return true;
	}
	if (index >= BuildingTypeClass::Array.Count) { // 0xA83C78
		return false;
	}
	BuildingTypeClass * const type = BuildingTypeClass::Array.Items[index]; // 0xA83C6C
	RulesClass const & rules = *RulesClass::Instance;
	if (type->ResourceDestination && type->ResourceGatherer) { // +0x5ED, +0x5EC
		// The difficulty's entry, unchecked.
		return CountResourceGatherers < rules.AISlaveMinerNumber.Items[AIDifficulty]; // +0x158; +0x1340; +0x184
	}
	if (SessionClass::Instance.GameMode == 0) { // 0xA8B238
		return true;
	}
	if (type == nullptr) {
		return false; // after the reads above: never taken
	}
	if (type->GetWeapon(0)->WeaponType != nullptr) { // 0x7177C0
		return true;
	}
	if (!type->Wall) { // +0x1571
		if (type->Power > 0) { // +0xEE0
			return true;
		}
		return LATime + rules.AIRestrictReplaceTime <= Unsorted::CurrentFrame; // +0x54D8; +0xDF0; 0xA8ED84
	}
	for (int facing = 0; facing < 8; ++facing) {
		CellClass const * const cell = MapClass::Instance.GetCellAt(node.MapCoords)->GetNeighbourCell(static_cast<FacingType>(facing)); // 0x5657A0; 0x481810
		ObjectClass const * const building = cell->GetBuilding(); // 0x47C520
		if (building != nullptr && static_cast<TechnoClass const *>(building)->Owner == this) { // +0x21C
			return true;
		}
	}
	return false;
}
