// HouseClass: the start of a building's placement (wave 15b, middle range).

#include "house/houseclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "map/mapclass.h"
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
