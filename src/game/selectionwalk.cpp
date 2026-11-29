#include "game/selectionwalk.h"

// gamemd 0x732110 Game::For_Each_Object(DynamicVectorClass<ObjectClass *> const &, void (*)(ObjectClass *, int), int) (?)
void Game::For_Each_Object(DynamicVectorClass<ObjectClass *> const & list, ObjectAction action, std::intptr_t argument)
{
	int const count = list.Count; // +0x10, read once
	for (int i = 0; i < count; ++i) {
		action(list.Items[i], argument); // +0x04
	}
}

// gamemd 0x732190 Game::All_Objects(DynamicVectorClass<ObjectClass *> const &, bool (*)(ObjectClass *, int), int) (?)
bool Game::All_Objects(DynamicVectorClass<ObjectClass *> const & list, ObjectTest test, std::intptr_t argument)
{
	int const count = list.Count;
	for (int i = 0; i < count; ++i) {
		if (!test(list.Items[i], argument)) {
			return false;
		}
	}
	return true;
}

// gamemd 0x7321D0 Game::Any_Object(DynamicVectorClass<ObjectClass *> const &, bool (*)(ObjectClass *, int), int) (?)
bool Game::Any_Object(DynamicVectorClass<ObjectClass *> const & list, ObjectTest test, std::intptr_t argument)
{
	int const count = list.Count;
	for (int i = 0; i < count; ++i) {
		if (test(list.Items[i], argument)) {
			return true;
		}
	}
	return false;
}
