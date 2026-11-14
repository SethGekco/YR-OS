// BuildingClass::DiscoveredBy (wave 16b, lower range), read in the
// disassembly of 0x44D5D0.
#include "building/buildingclass.h"

#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "mission/missioncontrolclass.h"

// gamemd 0x44D5D0 BuildingClass::DiscoveredBy(HouseClass *)
bool BuildingClass::DiscoveredBy(HouseClass * house)
{
	if (!TechnoClass::DiscoveredBy(house)) { // 0x6F4960
		return false;
	}
	if (Unsorted::ScenarioInit == 0) { // 0xA8E7AC
		Owner->LastBuiltBuildingType = Type->ArrayIndex; // +0x21C, +0x26C; +0x520, +0xDF8
		Owner->IsBuiltSomething = true;                  // +0x246
	}
	Owner->RecheckTechTree = true; // +0x1FC
	// The two tests the executable makes in turn; the first lets a human
	// player's building through, the second a computer player's own find.
	if (!HasAnyLink() && Owner->IsControlledByHuman() // 0x65AE30, 0x50B730
		&& GetCurrentMission() != Mission::Construction && QueuedMission != Mission::Construction) { // slot 97, +0xB4
		Place(false); // slot 311
		return true;
	}
	if (HasAnyLink() || Owner->IsControlledByHuman() || house != Owner
		|| GetCurrentMission() == Mission::Construction) {
		return true;
	}
	Place(false);
	return true;
}
