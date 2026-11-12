#include "building/buildingclass.h"

#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"

namespace {

// The lid animation of `slot` (SpecialThree or SpecialFour) for the
// building's health: the Damaged name at or below ConditionYellow (and
// for an unordered health), else the plain one; nothing for an empty
// name. The health is asked each time.
void PlayLid(BuildingClass * building, BuildingAnimSlot slot)
{
	double const health = building->GetHealthPercentage(); // 0x5F5C60
	bool const damaged = !(health > RulesClass::Instance->ConditionYellow); // +0x1700
	BuildingTypeClass::BuildingAnimData const & data = building->Type->BuildingAnim[static_cast<int>(slot)]; // +0x520
	char const * const name = damaged ? data.Damaged : data.Anim;
	if (name[0] != '\0') {
		building->PlayAnim(name, slot, damaged, false, 0); // 0x451890
	}
}

} // namespace

// gamemd 0x459470 BuildingClass::ClearBunker()
void BuildingClass::ClearBunker()
{
	DestroyNthAnim(BuildingAnimSlot::Special); // 0x451E40
	DestroyNthAnim(BuildingAnimSlot::SpecialTwo);
	if (BunkerLinkedItem == nullptr) { // +0x2E4
		return;
	}
	if (RulesClass::Instance->BunkerWallsDownSound != -1) { // +0x244
		CoordStruct const where = Location; // +0x9C
		VocClass::PlayAt(RulesClass::Instance->BunkerWallsDownSound, where, nullptr); // 0x7509E0
	}
	PlayLid(this, BuildingAnimSlot::SpecialThree); // +0x127C / +0x128C
	PlayLid(this, BuildingAnimSlot::SpecialFour); // +0x12C0 / +0x12D0
	SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
	BunkerLinkedItem->BunkerLinkedItem = nullptr;
	BunkerLinkedItem = nullptr;
	TankBunkerState = 0; // +0x718
	QueueMission(Mission::Guard, false); // slot 122
}
