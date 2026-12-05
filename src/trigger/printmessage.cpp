#include "trigger/printmessage.h"

#include "house/houseclass.h"
#include "messagelist/messagelistclass.h"

// gamemd 0x730A90 PrintMessage(WideChar const *, int) (?)
void PrintMessage(WideChar const * text, int timeout)
{
	if (timeout == -1) {
		timeout = 0xF0;
	}
	int color = 3;
	if (HouseClass::CurrentPlayer != nullptr) { // 0xA83D4C
		color = HouseClass::CurrentPlayer->ColorSchemeIndex; // +0x16054
	}
	MessageListClass::Instance.AddMessage(nullptr, 0, text, color, 0x4046, timeout, true); // 0x5D3BA0 on 0xA8BC60
}

// gamemd 0x730AD0 PrintMessageStyle() (?)
int PrintMessageStyle()
{
	return 0x4046;
}

// gamemd 0x730AE0 PrintMessageTimeout() (?)
int PrintMessageTimeout()
{
	return 0xF0;
}
