// BuildingClass: every laser fence post puts its fences up (wave 17b,
// lower range).
#include "building/buildingclass.h"

#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"

// gamemd 0x452D40 BuildingClass::BuildAllLaserFences() (?)
void BuildingClass::BuildAllLaserFences()
{
	for (int i = 0; i < Array.Count; ++i) { // 0xA8EB50, read each pass
		BuildingClass * const building = Array.Items[i]; // 0xA8EB44
		if (building == nullptr || !building->Type->LaserFencePost) { // +0x520; +0x16BE
			continue;
		}
		if (Unsorted::ScenarioInit != 0 || !building->IsAlive || building->InLimbo) { // 0xA8E7AC; +0x90; +0x81
			continue;
		}
		building->BuildLaserFence(0); // 0x452DC0
		building->BuildLaserFence(2);
		building->BuildLaserFence(4);
		building->BuildLaserFence(6);
		building->CreateEndPost(true); // 0x4533A0
	}
}
