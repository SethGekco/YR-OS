// The lobby dialogs' small helpers and the public game options' send
// (session/netsharelobby.h), wave 19a (network pass).

#include "session/netsharelobby.h"

#include "game/game.h"
#include "game/globals.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "runtime/debuglog.h"
#include "session/framecrc.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/convert.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstring>

// gamemd 0x5E26C0 NetShare::Lobby_Dialog() (?)
void * NetShare::Lobby_Dialog()
{
	void * dialog = UI::FindDialog(0xC2); // 0x775940
	if (dialog == nullptr) {
		dialog = UI::FindDialog(0xC9);
	}
	if (dialog == nullptr) {
		dialog = UI::FindDialog(0xBC);
	}
	if (dialog == nullptr) {
		dialog = UI::FindDialog(0xBD); // a tail jump
	}
	return dialog;
}

// gamemd 0x5E2EF0 NetShare::Show_Mode_Name(HWND, MPGameModeClass *) (?)
void NetShare::Show_Mode_Name(void * dialog, MPGameModeClass * mode)
{
	if (mode == nullptr) {
		return;
	}
	void * const control = Platform::Get_Dialog_Item(dialog, 0x6EC); // GetDlgItem 0x7E14A8
	WideChar * const name = mode->UIName.PeekBuffer();                // +0x20; 0x7B7140
	Platform::Send_Message(control, 0x4B2, 0, reinterpret_cast<std::intptr_t>(name)); // SendMessageA 0x7E14A4
}

// gamemd 0x5E2F60 NetShare::Show_Map_Description(HWND) (?)
void NetShare::Show_Map_Description(void * dialog)
{
	void * const control = Platform::Get_Dialog_Item(dialog, 0x5A8); // 0x7E14A8
	Platform::Send_Message(control, 0x4B2, 0,
		reinterpret_cast<std::intptr_t>(SessionClass::Instance.Config.MapDescription)); // 0xA8B322; 0x7E14A4
}

// gamemd 0x5E2FA0 NetShare::Run_Mode_Slot_37() (?)
void NetShare::Run_Mode_Slot_37()
{
	if (UI::GetTopDialogValue() == 0x6B) { // 0x775B20
		void * const dialog = UI::GetTopDialog(); // 0x775B10
		// SendDlgItemMessageA (0x7E1490): LB_GETCURSEL, then LB_GETITEMDATA.
		std::intptr_t const selected = Platform::Send_Dialog_Item_Message(dialog, 0x6EB, 0x188, 0, 0);
		if (selected == -1) { // LB_ERR, compared as 0xFFFFFFFF
			return;
		}
		auto * const mode = reinterpret_cast<MPGameModeClass *>(
			Platform::Send_Dialog_Item_Message(dialog, 0x6EB, 0x199, static_cast<std::uintptr_t>(selected), 0));
		if (mode != nullptr) {
			mode->vt_entry_94(); // slot 37 (+0x94)
		}
		return;
	}
	MPGameModeClass * const mode = SessionClass::Instance.MPGameMode; // 0xA8B23C
	if (mode != nullptr) {
		mode->vt_entry_94();
	}
}

// gamemd 0x5E3720 NetShare::Send_Public_Game_Options(char const *) (?)
void NetShare::Send_Public_Game_Options(char const * options)
{
	if (WOL::Chat != nullptr) { // 0xAC116C
		// strncpy (0x7C91D0) of at most 0x3FF characters into a 1,024-byte
		// stack buffer the original leaves uninitialized, so options of
		// 1,023 characters or more reach the chat object unterminated (its
		// last byte whatever the stack held); here the buffer is zeroed and
		// such options end after their first 1,023 characters.
		char text[0x400] = {};
		std::strncpy(text, options, 0x3FF);
		WOL::Chat->RequestPublicGameOptions(text); // slot 15 (+0x3C), __stdcall
		return;
	}

	unsigned char packet[0x1C7] = {}; // 0x71 dwords, a word and a byte zeroed
	int const command = 0x17;
	std::memcpy(packet, &command, sizeof command);
	SessionClass const & session = SessionClass::Instance;
	std::memcpy(packet + 0x04, session.Handle, std::strlen(session.Handle) + 1); // strcpy of 0xA8B380 (20 bytes)
	// strcpy (inline) of the options into the packet at +0x2F: the 400
	// bytes before +0x1BF are theirs. Longer options run on into the next
	// fields, which the stores below overwrite, and then into the stack
	// buffer of the online path (unused here); past 1,431 characters they
	// would overrun the stack. Observable result kept: the first 400 bytes
	// of the options with their terminator (none for 400 characters or
	// more).
	std::size_t length = std::strlen(options) + 1;
	if (length > 400) {
		length = 400;
	}
	std::memcpy(packet + 0x2F, options, length);
	std::memcpy(packet + 0x1BF, &session.PlayerColor, sizeof session.PlayerColor); // 0xA8B394, +0x15C
	unsigned const crc = Game::Name_CRC(Game::NetworkText);                        // 0x5DAC00; 0xA8D610
	std::memcpy(packet + 0x1C3, &crc, sizeof crc);

	for (int i = 1; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84, read each round
		NodeNameType * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
		Debug::Log("Sending public game options to %s\n", WideToCharRing(node->Name)); // 0x831778; 0x7350C0; 0x4068E0
		IPXManagerClass::Instance.Send_Global_Message(packet, 0x1C7, 1,
			reinterpret_cast<IPXAddressClass const *>(node->Address), 0, 0); // +0x28; 0xA8E9C0; 0x5410F0
		Game::CallBack(); // 0x48D080
	}
}

// gamemd 0x5E2F20 NetShare::Show_Mission_Description(HWND, int) (?)
void NetShare::Show_Mission_Description(void * dialog, int index)
{
	DynamicVectorClass< ::MultiMission *> const & missions = SessionClass::Instance.MultiMission;
	if (index < 0 || index >= missions.Count) { // 0xA8B8D8
		return;
	}
	::MultiMission const * const mission = missions.Items[index]; // 0xA8B8CC
	if (mission == nullptr) {
		return;
	}
	// The description (+0x00) is the entry itself; the control is not
	// checked for.
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5A8), 0x4B2, 0,
		reinterpret_cast<std::intptr_t>(mission->Description)); // 0x7E14A8, 0x7E14A4
}
