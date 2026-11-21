#include "techno/technoclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"

namespace {

bool IsTechno(AbstractClass const * object)
{
	return (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0; // +0x14
}

} // namespace

// gamemd 0x70D7E0 TechnoClass::EnterQueued() (?)
bool TechnoClass::EnterQueued()
{
	TechnoClass * const target = QueueUpToEnter; // +0x500
	if (target == nullptr) {
		return false;
	}
	if (!target->IsAlive) { // +0x90
		QueueUpToEnter = nullptr;
		return false;
	}
	if (!IsTechno(target)) {
		return false;
	}
	if (SendCommand(RadioCommand::RequestLink, target) == RadioCommand::AnswerPositive) { // slot 158
		if (SendCommand(RadioCommand::QueryCanEnter, target) == RadioCommand::AnswerPositive) {
			QueueMission(Mission::Enter, true); // slot 122
			SetDestination(target, true);       // slot 288
			QueueUpToEnter = nullptr;
			return true;
		}
		QueueMission(Mission::None, false);
		SetDestination(nullptr, true);
		QueueUpToEnter = nullptr;
		SendCommand(RadioCommand::NotifyUnlink, target);
		return true;
	}
	if (target->WhatAmI() == AbstractType::Building && WhatAmI() == AbstractType::Aircraft) { // slot 11
		BuildingTypeClass const * const type = static_cast<BuildingClass *>(target)->Type; // +0x520
		if (type->UnitReload && !type->UnitRepair) { // +0x16AA, +0x16A9
			SendCommand(RadioCommand::RequestLoading, target);
		}
	}
	return false;
}

// gamemd 0x70D8F0 TechnoClass::ApproachQueued() (?)
bool TechnoClass::ApproachQueued()
{
	TechnoClass * const target = QueueUpToEnter; // +0x500
	if (target == nullptr) {
		return false;
	}
	if (!IsTechno(target) || !target->IsAlive) { // +0x14, +0x90
		QueueUpToEnter = nullptr;
		return false;
	}
	CellStruct buffer;
	CellStruct const cell = *NearbyLocation(&buffer, target); // 0x703590
	if (cell.X == InitialValues::g_b0ea50 && cell.Y == InitialValues::g_b0ea52) { // 0xB0EA50
		return false;
	}
	SetDestination(MapClass::Instance.GetCellAt(cell), true); // 0x87F7E8, 0x5657A0; slot 288
	QueueMission(Mission::Move, false);                      // slot 122
	return true;
}
