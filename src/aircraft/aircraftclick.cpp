// AircraftClass::ObjectClickedAction and CellClickedAction (slots 81 and
// 80, wave 16b, lower range), read in the disassembly of 0x417BD0 (its
// tables at 0x417C5C and 0x417C70) and 0x417C80.
#include "aircraft/aircraftclass.h"

#include "mission/missioncontrolclass.h"

namespace {

// YRpp's Action names (GeneralDefinitions.h).
int const ActionNoMove = 2;
int const ActionEnter = 3;
int const ActionSelfDeploy = 4;
int const ActionTote = 17;

} // namespace

// gamemd 0x417BD0 AircraftClass::ObjectClickedAction(Action, ObjectClass *, bool)
// (Ghidra's FUN_00417BD0; the name is the slot's in YRpp's ObjectClass.h)
bool AircraftClass::ObjectClickedAction(int, ObjectClass * target, bool unknown)
{
	int const action = MouseOverObject(target, unknown); // slot 29
	switch (action) {
	case ActionTote:
		return ClickedMission(Mission::Move, nullptr, target, nullptr); // slot 222
	case ActionNoMove:
		return false;
	case ActionEnter:
		return ClickedMission(Mission::Enter, nullptr, target, nullptr);
	case ActionSelfDeploy:
		return ClickedMission(Mission::Unload, nullptr, nullptr, nullptr);
	default:
		return FootClass::ObjectClickedAction(action, target, unknown); // 0x4D74E0
	}
}

// gamemd 0x417C80 AircraftClass::CellClickedAction(Action, CellStruct *, CellStruct *, bool)
// (Ghidra's FUN_00417C80: FootClass's body with the same arguments)
bool AircraftClass::CellClickedAction(int action, CellStruct * cell, CellStruct * cell2, bool unknown)
{
	return FootClass::CellClickedAction(action, cell, cell2, unknown); // 0x4D7D50
}
