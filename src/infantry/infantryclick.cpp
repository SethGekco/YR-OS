// InfantryClass::ObjectClickedAction and CellClickedAction (slots 81 and
// 80, wave 16b, lower range), read in the disassembly of 0x51F190 (its
// tables at 0x51F1FC and 0x51F20C) and 0x51F250.
#include "infantry/infantryclass.h"

namespace {

// YRpp's Action names (GeneralDefinitions.h).
int const ActionAttack = 5;
int const ActionCapture = 9;
int const ActionHeal = 27;
int const ActionDamage = 28;
int const ActionGRepair = 29;
int const ActionDisarmBomb = 57;

} // namespace

// gamemd 0x51F190 InfantryClass::ObjectClickedAction(Action, ObjectClass *, bool)
// (Ghidra's FUN_0051F190; the name is the slot's in YRpp's ObjectClass.h)
bool InfantryClass::ObjectClickedAction(int, ObjectClass * target, bool unknown)
{
	int action = MouseOverObject(target, unknown); // slot 29
	switch (action) {
	case ActionCapture:
	case ActionDamage:
	case ActionGRepair:
		action = ActionCapture;
		break;
	case ActionHeal:
	case ActionDisarmBomb:
		action = ActionAttack;
		break;
	default:
		break;
	}
	if (target == this && action == ActionAttack) {
		return false;
	}
	if (Berzerk) { // +0x298
		return false;
	}
	return FootClass::ObjectClickedAction(action, target, unknown); // 0x4D74E0
}

// gamemd 0x51F250 InfantryClass::CellClickedAction(Action, CellStruct *, CellStruct *, bool)
// (Ghidra's FUN_0051F250; the name is the slot's in YRpp's ObjectClass.h)
bool InfantryClass::CellClickedAction(int action, CellStruct * cell, CellStruct * cell2, bool unknown)
{
	// A deployed soldier (Deploy to DeployedIdle, +0x6C4) takes no click
	// its own MouseOverCell (slot 28) answers NoMove for.
	if (SequenceAnim == Sequence::Deploy || SequenceAnim == Sequence::Deployed
		|| SequenceAnim == Sequence::DeployedFire || SequenceAnim == Sequence::DeployedIdle) {
		if (MouseOverCell(cell, false, unknown) == 2) {
			return false;
		}
	}
	if (Berzerk) { // +0x298
		return false;
	}
	return FootClass::CellClickedAction(action, cell, cell2, unknown); // 0x4D7D50
}
