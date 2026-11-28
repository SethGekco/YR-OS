// The chat sink's public game options (wave 24w): slot 22
// (OnPublicGameOptions) of CChatEventSink and the host poke it sends.
#include "wol/sinkpublic.h"

#include "file/rawfileclass.h"
#include "game/game.h"
#include "game/initialvalues.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/modemlobby.h"
#include "lobby/lobbydecode.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/debuglog.h"
#include "runtime/systemtimer.h"
#include "runtime/wstring.h"
#include "session/globalpackettype.h"
#include "session/netsharelobby.h"
#include "session/nodenametype.h"
#include "session/sendfile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "ui/dialogshims.h"
#include "ui/netshare.h"
#include "ui/ui.h"
#include "wol/eventsinks.h"
#include "wol/gamestart.h"
#include "wol/lists.h"
#include "wol/sinkcommon.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

unsigned char WOL::PreviewTimerGuard = 0; // 0xB78600
CDTimerClass WOL::PreviewTimer;           // 0xB78608 (zero in the image)

// gamemd 0x7A7EA0 CChatEventSink::OnPublicGameOptions(HRESULT, Channel *, User *, LPCSTR)
long WOL::CChatEventSink::OnPublicGameOptions(int res, TChannel * /*Channel*/, TUser * User, char * options)
{
	if ((PreviewTimerGuard & 1) == 0) {
		PreviewTimerGuard |= 1;
		PreviewTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40, the clock word as its object
		// Modelling: its exit routine (0x7AC4F0, atexit 0x7C978A) only
		// returns; not registered.
	}
	if (res < 0) {
		return 0;
	}
	char * const copy = ::strdup(options); // _strdup 0x7D5408
	bool const newScenario = NetShare::Decode_Game_Options(copy, User->name); // 0x5E3D10, ECX and EDX; +0x24
	std::free(copy); // 0x7C93E8
	if (ChatMuted || GamePhase != 0) { // 0xB77DC1, 0xB77E28
		return 0;
	}
	if (options[0] == 'Z' || options[0] == 'W') {
		return 0;
	}
	bool request = false;
	if (TUser const * const host = First_Flagged_User()) { // 0x7931A0
		if (Game_stricmp(host->name, InitialValues::g_b73e40.PeekBuffer()) == 0) { // 0x7C8D20; 0xB73E40
			return 0; // this player hosts
		}
	}
	if (Sink::Quick_Match_Mode()) {
		WideWstring nick;
		nick.FromNarrow(InitialValues::g_b73e40); // 0x7B7ED0
		NodeNameType * const node = NetShare::FindNode(nick.PeekBuffer()); // 0x7B7100; 0x5E8BF0
		if (node == nullptr) {
			return 0;
		}
		if (node->GetCountry() >= 0 && node->GetColor() >= 0 && options[0] >= '0' && options[0] <= '9'
			&& Users.Count == 2) { // 0x696F10, 0x696F20; 0xB77900
			Chat->RequestPublicGameOptions(const_cast<char *>("A1")); // 0xAC116C, slot +0x3C; 0x831688
		}
		return 0; // ~WideWstring 0x7B6760
	}

	void * const top = UI::GetTopDialog(); // 0x775B10
	if (ModemLobby::Preview != nullptr) { // 0xAC1154
		if (void * const field = Platform::Get_Dialog_Item(top, 0x71F)) { // 0x7E14A8
			Platform::Show_Window(field, 0); // 0x7E1498
		}
		Platform::Show_Window(Platform::Get_Dialog_Item(top, 0x468), 1);
		return 0;
	}
	// Modelling (both restarts below): the executable copies a stack
	// temporary's unset word into the timer's clock word; left alone here.
	if (newScenario) {
		request = true;
		PreviewTimer.StartTime = static_cast<int>(SystemTimer::GetTime());
		Debug::Log("New scenario - requesting a map preview\n"); // 0x84AE74
	}
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	// The executable also lets a preview whose first word is 0 through; a
	// preview returned above, so none is here.
	if (static_cast<int>(SystemTimer::GetTime()) - PreviewTimer.StartTime > 900 && ModemLobby::Preview == nullptr
		&& !PreviewDownloading) { // 0xB77E2C
		if (session.ScenarioFilename[0] == '\0'
			|| Find_Scenario_File(session.ScenarioFilename, session.unknown_8CC, session.unknown_8AA, session.unknown_8D0,
				false)) { // 0x6951F0; 0xA8B8E0, 0xA8BB04, 0xA8BAE2, 0xA8BB08
			PreviewTimer.StartTime = static_cast<int>(SystemTimer::GetTime());
		} else {
			request = true;
			Debug::Log("Never recieved preview; re-requesting\n"); // 0x84AE4C
		}
	}
	if (!session.IsRandomMap()) { // 0x69AE70
		bool clan = true;
		if (Find_Scenario_File(session.ScenarioFilename, session.unknown_8CC, session.unknown_8AA, session.unknown_8D0,
				false)) {
			bool here = false;
			{
				RawFileClass file(session.ScenarioFilename); // 0x65CA80
				here = file.Exists(false);                   // 0x65CBF0
			} // ~RawFileClass 0x65CA00
			if (!here) {
				request = false;
				clan = false;
			}
		}
		if (clan && session.GameMode == 4 && (Channel.tournament != 0 || (Channel.reserved >> 8 & 1) != 0)) { // 0xB76B24, 0xB76B30
			NodeNameType * const first = NodeNameType::Array.Items[0]; // 0xA8DA78
			if (first->unknown_int_77 != 0) { // +0x77
				first->unknown_int_77 = 0;
				NetShare::Send_Public_Game_Options("A0"); // 0x5E3720; 0x8317F4
				Platform::Enable_Window(Platform::Get_Dialog_Item(top, 0x59F), 0); // EnableWindow 0x7E14A0
			}
		}
		if (UI::GetTopDialogValue() == 0xC9) { // 0x775B20
			Platform::Invalidate_Rect(UI::GetTopDialog(), nullptr, 0); // InvalidateRect 0x7E149C
		}
	}
	if (request) {
		// Modelling: the executable's buffer is 64 bytes; a longer name runs
		// on past it (onto the stack) and is sent whole. Room for any here.
		char text[sizeof session.ScenarioFilename + 1];
		std::snprintf(text, sizeof text, "P%s", session.ScenarioFilename); // sprintf 0x7C8EF4; 0x84AE48
		// Modelling: with Users empty the executable sends its copy unset;
		// here it is zeroed.
		TUser first;
		if (Users.Count > 0) {
			first = Users.Items[0];
		}
		Chat->RequestPrivateGameOptions(&first, text); // slot +0x38
		Debug::Log("Sent private game option packet requesting a preview download\n"); // 0x84AE08
		Poke_The_Host(); // 0x796960
	}
	return 0;
}

// gamemd 0x796960 WOL::Poke_The_Host() (?)
void WOL::Poke_The_Host()
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode == 4) {
		return;
	}
	IPXAddressClass unused; // 0x53ECB0, never read
	(void)unused;
	if (Users.Count < 2) { // 0xB77900
		return;
	}
	for (int i = 0; i < Users.Count; ++i) {
		Users.Get(&FlaggedUser, i); // 0xB777B0; 0x7ACB90
		if ((FlaggedUser.flags & 1) != 0) {
			if (Game_stricmp(FlaggedUser.name, InitialValues::g_b73e40.PeekBuffer()) == 0) { // 0x7C8D20; 0xB777D4
				return;
			}
			break;
		}
	}
	if (GamePhase != 0 || Channel.type == 0) { // 0xB77E28; 0xB76B10
		return;
	}
	// Modelling: the executable copies the first user (next cleared) for
	// User_List_To_Session_Players' ECX, which it does not read.
	User_List_To_Session_Players(); // 0x792F10
	Game::CallBack();               // 0x48D080
	IPXManagerClass & manager = IPXManagerClass::Instance; // 0xA8E9C0
	manager.SetTiming(0x32, -1, 5000, true); // 0x540C60
	Debug::Log("Poke_The_Host - Host address is %s\n", session.RouterAddress.AsString(nullptr)); // 0x84CBCC; 0xA8BB1C, 0x53F0E0
	GlobalPacketType poke; // 0x1C7 bytes, zeroed
	poke.Command = 0xD;
	WideToCharString(poke.Name, NodeNameType::Array.Items[0]->Name, -1); // 0x735090; 0xA8DA78
	int const count = Users.Count;
	for (int i = 0; i < count; ++i) {
		FlaggedUser = Users.Items[i]; // the 0x1B words
		if ((FlaggedUser.flags & 1) != 0) {
			manager.Send_Named_Message(&poke, 0x1C7, 1, CharToWideRing(FlaggedUser.name)); // 0x735120; 0x541260
			break;
		}
	}
	Game::CallBack();
}
