// The lobby's marks of its players (session/netsharemarks.h), wave 19a
// (network pass).

#include "session/netsharemarks.h"

#include "game/globals.h"
#include "session/netsharechat.h"
#include "platform/stricmp.h"
#include "platform/window.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "ui/ui.h"

#include <string_view>

// gamemd 0x5DBEC0 NetShare::Node_Mark(char const *) (?)
int NetShare::Node_Mark(char const * name)
{
	if (name == nullptr) {
		name = SessionClass::Instance.Handle; // 0xA8B380
	}
	// wcscmp (0x7CA5D3) of the name widened (0x735120) and the game's name.
	if (std::u16string_view(CharToWideRing(name)) == std::u16string_view(Game::NetworkText)) { // 0xA8D610
		return 1;
	}
	int found = -1;
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84, read each round
		if (Platform_Stricmp(WideToCharRing(NodeNameType::Array.Items[i]->Name), name) == 0) { // 0x7350C0; 0x7C8D20
			found = i; // the last one that matches
		}
	}
	if (found == -1) {
		return -1;
	}
	return static_cast<int>(NodeNameType::Array.Items[found]->unknown_int_77); // +0x77
}

// gamemd 0x5E2340 NetShare::Ask_Guest_To_Accept() (?)
void NetShare::Ask_Guest_To_Accept()
{
	void * const button = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x59F); // 0x775B10; GetDlgItem 0x7E14A8
	if (Node_Mark(nullptr) == 1) {
		return;
	}
	Platform::Send_Message(button, 0x4DC, 0, 1); // SendMessageA 0x7E14A4
	WideChar const * const text = StringTable::LoadString("GUI:HostGameStartJoiner", nullptr,
		"D:\\ra2mdpost\\netdlg2.cpp", 0x14B4); // 0x83168C; 0x831288; 0x734E60
	Print_To_Chat_Output(-1, text); // 0x5E2700 (the text is the format)
}

// gamemd 0x5E23A0 NetShare::Clear_Accept_Button() (?)
void NetShare::Clear_Accept_Button()
{
	void * const button = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x59F); // 0x775B10; GetDlgItem 0x7E14A8
	Platform::Send_Message(button, 0x4DC, 0, 0); // SendMessageA 0x7E14A4
}
