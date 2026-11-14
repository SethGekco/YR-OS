#include "game/typeselecting.h"

#include "game/gameoptionsclass.h"
#include "object/objectclass.h"
#include "techno/technoclass.h"
#include "ui/inputmanagerclass.h"

namespace Game {

bool TypeSelecting = false;

DynamicVectorClass<ObjectClass *> * CommandSelection = nullptr;

int LastSelectionCommand = 0;

bool SelectionCommandFlag = false;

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

} // namespace Game
