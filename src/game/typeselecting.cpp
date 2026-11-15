#include "game/typeselecting.h"

#include "core/basicstructures.h"
#include "game/gameoptionsclass.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "ui/inputmanagerclass.h"

namespace Game {

bool TypeSelecting = false;

DynamicVectorClass<ObjectClass *> * CommandSelection = nullptr;

int LastSelectionCommand = 0;

bool SelectionCommandFlag = false;

bool TypeSelectWholeMap = false;

// gamemd 0x732D00 Game::IsTypeSelecting()
bool IsTypeSelecting()
{
	return TypeSelecting;
}

// gamemd 0x733160 Game::RemoveFromCommandSelection(ObjectClass *) (?)
void RemoveFromCommandSelection(ObjectClass * object)
{
	DynamicVectorClass<ObjectClass *> * const list = CommandSelection;
	if (list == nullptr) {
		return;
	}
	// Searched from the last entry down; the first match found that way
	// (the last one in the list) is removed with RemoveItem's body inline,
	// and only that one.
	for (int index = list->Count - 1; index >= 0; --index) {
		if (list->Items[index] == object) {
			list->RemoveItem(index);
			return;
		}
	}
}

// gamemd 0x731D00 Game::SetLastSelectionCommand(int) (?)
void SetLastSelectionCommand(int command)
{
	// A __fastcall with the value in ECX; the pseudocode shows no
	// parameter.
	LastSelectionCommand = command;
	SelectionCommandFlag = false;
}

// gamemd 0x731BF0 Game::AttackMoveRequested() (?)
bool AttackMoveRequested()
{
	if (SelectionCommandFlag) { // 0xB0FE58
		return true;
	}
	GameOptionsClass const & options = GameOptionsClass::Instance;
	bool const forceFire = InputManagerClass::IsKeyPressed(options.KeyForceFire1) // 0xA8EC00; 0x54F5C0
		|| InputManagerClass::IsKeyPressed(options.KeyForceFire2);          // 0xA8EC04
	bool const forceSelect = InputManagerClass::IsKeyPressed(options.KeyForceSelect1) // 0xA8EC08
		|| InputManagerClass::IsKeyPressed(options.KeyForceSelect2);              // 0xA8EC0C
	if (!forceFire || !forceSelect) {
		return false;
	}
	DynamicVectorClass<ObjectClass *> const & selected = ObjectClass::CurrentObjects; // 0xA8ECB8
	int const count = selected.Count; // read once
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = selected.Items[i];
		if (object != nullptr && (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0 // +0x14 bit 1
			&& !static_cast<TechnoClass *>(object)->CanAttackOnTheMove()) { // slot 304
			return false;
		}
	}
	return true;
}

// gamemd 0x70F0B0 Game::AttackMoveAction(int, CellStruct const *, ObjectClass *) (?)
int AttackMoveAction(int action, CellStruct const * cell, ObjectClass * object)
{
	(void)cell;
	(void)object;
	bool const requested = AttackMoveRequested(); // 0x731BF0, asked for every action
	if (action == 1) {
		if (requested) {
			return 0x3E;
		}
	} else if (action == 5 && requested) {
		return 0x3F;
	}
	return action;
}

// gamemd 0x731CB0 Game::AttackMoveCursor() (?)
int AttackMoveCursor()
{
	return 0x47;
}

// gamemd 0x731CC0 Game::GuardAreaCursor() (?)
int GuardAreaCursor()
{
	return 0x16;
}

// gamemd 0x731CD0 Game::AttackMoveFrame() (?)
int AttackMoveFrame()
{
	return MapClass::MouseCursorFirstFrame(0x4D, false); // 0x5BDB90 (ECX = 0x87F7E8, unread)
}

// gamemd 0x731CE0 Game::GuardAreaFrame() (?)
int GuardAreaFrame()
{
	return MapClass::MouseCursorFirstFrame(0x4C, false); // 0x5BDB90 (ECX = 0x87F7E8, unread)
}

// gamemd 0x731CF0 Game::ClearSelectionCommandFlag() (?)
void ClearSelectionCommandFlag()
{
	SelectionCommandFlag = false; // 0xB0FE58
}

// gamemd 0x732770 Game::IsTypeSelectable(TechnoClass *, char const *) (?)
bool IsTypeSelectable(TechnoClass * techno, char const * id)
{
	if (techno == nullptr || !techno->IsAlive) { // +0x90
		return false;
	}
	bool const players = SessionClass::Instance.GameMode == 0 // 0xA8B238
		? techno->Owner->IsInPlayerControl // +0x21C, +0x1ED
		: techno->Owner->IsControlledByCurrentPlayer(); // 0x50B6F0
	return players && techno->IsTypeNamed(id); // 0x5F3E50
}

namespace {

// The technos the two type selections take, collected into `found`: of the
// objects drawn this frame (technos only; their count read once, each
// added with 0x413A70), or with TypeSelectWholeMap of TechnoClass::Array
// (its count read once, AddItem's body in line).
void CollectTypeSelectable(DynamicVectorClass<TechnoClass *> & found, char const * id)
{
	if (!TypeSelectWholeMap) { // 0xB0FE64
		int const count = TacticalClass::Instance->GetSelectableCount(); // 0x887324; 0x6DC420
		for (int i = 0; i < count; ++i) {
			ObjectClass * const object = TacticalClass::GetSelectable(i); // 0x6DC430
			if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) { // +0x14
				continue;
			}
			TechnoClass * techno = static_cast<TechnoClass *>(object);
			if (IsTypeSelectable(techno, id)) {
				found.AddItem(techno); // 0x413A70
			}
		}
	} else {
		int const count = TechnoClass::Array.Count; // 0xA8EC88
		for (int i = 0; i < count; ++i) {
			TechnoClass * const techno = TechnoClass::Array.Items[i]; // 0xA8EC7C
			if (IsTypeSelectable(techno, id)) {
				found.AddItem(techno);
			}
		}
	}
}

} // namespace

// gamemd 0x7327D0 Game::UICommands_TypeSelect_7327D0(char const *)
void UICommands_TypeSelect_7327D0(char const * id)
{
	bool const feedback = TechnoClass::MoveFeedback; // 0x822CF2
	TechnoClass::MoveFeedback = false;
	// The executable allocates the list (operator new, 0x18 bytes; a failed
	// allocation is not handled) and deletes it through its vtable at the
	// end; a local list here.
	DynamicVectorClass<TechnoClass *> found;
	CollectTypeSelectable(found, id);
	int const count = found.Count; // read once
	for (int i = 0; i < count; ++i) {
		found.Items[i]->Select(); // slot 83
	}
	TechnoClass::MoveFeedback = feedback;
}

// gamemd 0x732600 Game::UICommands_TypeDeselect(char const *) (?)
void UICommands_TypeDeselect(char const * id)
{
	DynamicVectorClass<TechnoClass *> found; // allocated in the executable, as above
	CollectTypeSelectable(found, id);
	int const count = found.Count;
	for (int i = 0; i < count; ++i) {
		found.Items[i]->Deselect(); // slot 84
	}
}

} // namespace Game
