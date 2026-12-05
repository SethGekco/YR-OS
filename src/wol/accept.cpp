// The internet lobby's accept marks and helpers (wol/accept.h), wave 22w
// (WOL pass).

#include "wol/accept.h"

#include "game/globals.h"
#include "game/initialvalues.h"
#include "lobby/lobby.h"
#include "platform/window.h"
#include "runtime/wstring.h"
#include "session/netsharechat.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "wol/gamestart.h"

// gamemd 0x77EBA0 WOL::Node_Mark(Wstring const &) (?)
int WOL::Node_Mark(Wstring const & name)
{
	// A copy of the name (0x7B4690; the nickname at 0xB73E40 when empty),
	// lower-cased (0x7B5B80).
	Wstring const copy(name.Length() > 0 ? name : InitialValues::g_b73e40); // 0x7B54B0, unsigned
	Wstring const lower = copy.LowerCopy();
	WideWstring wide;
	wide.FromNarrow(lower); // 0x7B7ED0
	WideWstring const game(Game::NetworkText); // 0xA8D610; 0x7B66D0
	if (wide == game.LowerCopy()) { // 0x7B7740; 0x7B67C0
		return 1;
	}
	int found = -1;
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84, read each round
		Wstring narrow;
		narrow.FromWide(WideWstring(NodeNameType::Array.Items[i]->Name)); // 0xA8DA78; 0x7B66D0, 0x7B7F90
		if (narrow.LowerCopy() == lower) { // 0x7B4780
			found = i; // the last one that matches
		}
	}
	if (found == -1) {
		return -1;
	}
	return static_cast<int>(NodeNameType::Array.Items[found]->unknown_int_77); // +0x77
}

// gamemd 0x7A2750 WOL::Ask_Guest_To_Accept() (?)
void WOL::Ask_Guest_To_Accept()
{
	void * const button = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x59F); // 0x775B10; GetDlgItem 0x7E14A8
	if (Node_Mark(Wstring(nullptr)) == 1) { // 0x7B4630 of null
		return;
	}
	Platform::Send_Message(button, 0x4DC, 0, 1); // SendMessageA 0x7E14A4
	WideChar const * const text = StringTable::LoadString("GUI:HostGameStartJoiner", nullptr,
		"D:\\ra2mdpost\\wonline.cpp", 0x7212); // 0x83168C; 0x84A430; 0x734E60
	NetShare::Print_To_Chat_Output(-1, text); // 0x5E2700 (the text is the format)
}

// gamemd 0x7A27D0 WOL::Clear_Accept_Button() (?)
void WOL::Clear_Accept_Button()
{
	void * const button = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x59F); // 0x775B10; GetDlgItem 0x7E14A8
	Platform::Send_Message(button, 0x4DC, 0, 0); // SendMessageA 0x7E14A4
}

// gamemd 0x77CF40 WOL::Is_Quick_Match() (?)
bool WOL::Is_Quick_Match()
{
	int const kind = SessionClass::Instance.unknown_0C; // 0xA8B244
	return kind == 3 || kind == 1 || kind == 2;
}

// gamemd 0x77CF60 WOL::Is_Game_Kind_2() (?)
bool WOL::Is_Game_Kind_2()
{
	return SessionClass::Instance.unknown_0C == 2; // 0xA8B244
}

// gamemd 0x77B280 WOL::Game_Kind_Class() (?)
char WOL::Game_Kind_Class()
{
	int const kind = SessionClass::Instance.unknown_0C; // 0xA8B244
	if (kind == 0 || kind == 6) {
		return 0;
	}
	return static_cast<char>((kind == 3 ? 1 : 0) + 1);
}

// gamemd 0x791AA0 WOL::Leave_Full_Channel(void *) (?)
void WOL::Leave_Full_Channel(void * dialog)
{
	if (dialog == nullptr) {
		return;
	}
	WideChar const * const text = Game::ObserverMode == 0 // 0xAC10C8
		? Wonline_Text("TXT_CHANNEL_FULL", 0x4351)  // 0x734E60; 0x84AD60
		: Wonline_Text("TXT_OBSERVER_FULL", 0x4353); // 0x8315FC
	NetShare::Message_Box(text, 0, &Service_Pump, false); // 0x5E2CD0; 0x77D710
	if (Chat->RequestChannelLeave() < 0) { // 0xAC116C, slot 9 (+0x24)
		UI::CloseDialog(dialog, 2); // 0x7757E0
	}
}
