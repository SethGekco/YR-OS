#include "ui/netshare.h"

#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "session/sessionclass.h"

// gamemd 0x5E9B20 NetShare::ComboItemData(HWND, int, int) (?)
std::intptr_t NetShare::ComboItemData(void * dialog, int id, std::intptr_t index)
{
	if (index == -1) {
		index = Platform::Send_Dialog_Item_Message(dialog, id, 0x147, 0, 0); // CB_GETCURSEL
	}
	std::intptr_t const data = Platform::Send_Dialog_Item_Message(dialog, id, 0x150, // CB_GETITEMDATA
		static_cast<std::uintptr_t>(index), 0);
	return data != -1 ? data : 0; // inc, neg, sbb, and: CB_ERR gives 0
}

// gamemd 0x5E2F80 NetShare::ChosenMode() (?)
MPGameModeClass * NetShare::ChosenMode()
{
	MPGameModeClass * const mode = MPGameModeClass::Get(SessionClass::Instance.Config.MPModeIndex); // 0xA8B250
	if (mode != nullptr) {
		return mode;
	}
	return MPGameModeClass::FirstMode(); // a tail jump
}
