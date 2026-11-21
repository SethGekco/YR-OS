// A combo box search by item data (wave 20b, upper range).
#include "ui/combodata.h"

#include "platform/window.h"

#include <cstdint>

// gamemd 0x776E10 ComboData::Find(HWND, int, int) (?)
int ComboData::Find(void * combo, int start, int data)
{
	int const count = static_cast<int>(Platform::Send_Message(combo, 0x146, 0, 0)); // CB_GETCOUNT; 0x7E14A4
	for (int index = start; index < count; ++index) {
		int const itemData = static_cast<int>(Platform::Send_Message(combo, 0x150, // CB_GETITEMDATA
			static_cast<std::uintptr_t>(static_cast<unsigned>(index)), 0));
		if (itemData == data) {
			return index;
		}
	}
	return -1;
}
