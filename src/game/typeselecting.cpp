#include "game/typeselecting.h"

namespace Game {

bool TypeSelecting = false;

DynamicVectorClass<ObjectClass *> * CommandSelection = nullptr;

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

} // namespace Game
