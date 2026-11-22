#include "ui/keymapchecks.h"

#include "command/commandclass.h"

// gamemd 0x48BB40 KeyMapChecks::Can_Map(CommandClass const *, unsigned) (?)
bool KeyMapChecks::Can_Map(CommandClass const * command, unsigned key)
{
	unsigned const pressed = key & ~0x800u;    // and dh, 0xF7
	unsigned const bare = pressed & ~0x1700u;  // and ah, 0xE8
	if (pressed == bare) {
		return true;
	}
	return !command->PreventCombinationOverride(pressed); // slot 5
}

// gamemd 0x48BB60 KeyMapChecks::Can_Remap(unsigned) (?)
bool KeyMapChecks::Can_Remap(unsigned key)
{
	unsigned const pressed = key & ~0x800u;
	unsigned const bare = pressed & ~0x1700u; // the key without 0x1F00
	// IndexClass::operator[] in line (the archive test, the qsort with the
	// comparator 0x48BC20 when unsorted, the binary search; the static zero
	// 0xB7883C when absent).
	CommandClass * const command = CommandClass::Hotkeys[static_cast<int>(bare)]; // 0x87F680
	if (command == nullptr) {
		return true;
	}
	return !command->PreventCombinationOverride(pressed); // slot 5
}
