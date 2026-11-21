#include "unit/unitclass.h"

#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "trigger/tagclass.h"
#include "unittype/unittypeclass.h"

// gamemd 0x7440B0 UnitClass::Limbo()
bool UnitClass::Limbo()
{
	if (!FootClass::Limbo()) { // 0x4DB260
		return false;
	}
	if (FlagHouseIndex != -1) { // +0x6CC
		HouseClass * const house = HouseClass::ArrayItems[FlagHouseIndex]; // 0xA8022C, unchecked
		CellStruct cell;
		house->DroppedFlag(*GetMapCoords(&cell), false); // slot 110; 0x4FBF60
		FlagHouseIndex = -1;
	}
	return true;
}

// gamemd 0x744720 UnitClass::RegisterDestruction(TechnoClass *)
void UnitClass::RegisterDestruction(TechnoClass * destroyer)
{
	if (AttachedTag != nullptr // +0x34
		&& (HijackerInfantryType == -1 || !AttachedTag->ShouldReplace())) { // +0x338; 0x6E57C0
		CellStruct const none{InitialValues::g_b1cfb8, InitialValues::g_b1cfba}; // 0xB1CFB8
		if (destroyer != nullptr) {
			AttachedTag->RaiseEvent(7, this, none, false, nullptr); // 0x6E53A0
		}
		if (AttachedTag != nullptr) {
			AttachedTag->RaiseEvent(0x30, this, none, false, nullptr);
		}
		if (AttachedTag != nullptr) {
			AttachedTag->RaiseEvent(0x1D, this, none, false, nullptr);
		}
	}
	TechnoClass::RegisterDestruction(destroyer); // 0x702D40
}

// gamemd 0x740B10 UnitClass::Mission_Patrol()
int UnitClass::Mission_Patrol()
{
	IsHarvesting = false;               // +0x6D2
	if (!UnloadTimer.AreStates00()) {   // +0x350; 0x4A51D0
		UnloadTimer.StartTimer10(Type->DeployTime); // +0x6C4, +0x3C8; 0x4A5240
	}
	return FootClass::Mission_Patrol(); // 0x4D4280
}
