// UnitClass::ObjectClickedAction and CellClickedAction (slots 81 and 80,
// wave 16b, upper range), read in the disassembly of 0x738890 and
// 0x738910.
#include "unit/unitclass.h"

namespace {

// YRpp's Action names (GeneralDefinitions.h).
int const ActionMove = 1;
int const ActionNoMove = 2;
int const ActionEnter = 3;
int const ActionAttack = 5;
int const ActionCapture = 9;
int const ActionSabotage = 16;
int const ActionHeal = 27;
int const ActionGRepair = 29;

} // namespace

// gamemd 0x738890 UnitClass::ObjectClickedAction(Action, ObjectClass *, bool)
// (the name is the slot's in YRpp's ObjectClass.h)
bool UnitClass::ObjectClickedAction(int action, ObjectClass * target, bool unknown)
{
	int const answer = MouseOverObject(target, unknown); // slot 29
	int chosen = answer;
	// Quirk kept: the first three turns are skipped when the answer is the
	// action the caller passed.
	if (answer != action) {
		if (answer == ActionEnter) {
			chosen = ActionMove;
		} else if (answer == ActionCapture || answer == ActionSabotage) {
			chosen = ActionAttack;
		}
	}
	if (chosen == ActionHeal || chosen == ActionGRepair) {
		chosen = ActionAttack;
	}
	if (target == this && (chosen == ActionNoMove || chosen == ActionAttack)) {
		return false;
	}
	if (Berzerk) { // +0x298
		return false;
	}
	return FootClass::ObjectClickedAction(chosen, target, unknown); // 0x4D74E0
}

// gamemd 0x738910 UnitClass::CellClickedAction(Action, CellStruct *, CellStruct *, bool)
// (the name is the slot's in YRpp's ObjectClass.h)
bool UnitClass::CellClickedAction(int action, CellStruct * cell, CellStruct * cell2, bool unknown)
{
	if (Deployed) { // +0x6E0
		if (MouseOverCell(cell, false, unknown) == ActionNoMove) { // slot 28
			return false;
		}
	}
	if (Berzerk) { // +0x298
		return false;
	}
	return FootClass::CellClickedAction(action, cell, cell2, unknown); // 0x4D7D50
}
