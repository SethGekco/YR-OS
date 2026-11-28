// The quick match server's messages (wol/quickmatch.h), wave 21w.

#include "wol/quickmatch.h"

#include "pending/seams_wol.h"
#include "platform/window.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "session/netsharechat.h"
#include "session/wol.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "wol/gamestart.h"

#include <cstring>
#include <ctime>

char WOL::MatchStartText[0x100] = {}; // 0xB73714

namespace {

// The colours of the server's texts (0x40FFFF for failures and unknown
// commands, -1 at 0x7EEF28, 0xFF8080 for information).
int const FailColor = 0x40FFFF;
int const ChatColor = -1;
int const InfoColor = 0xFF8080;

bool Starts(char const * message, char const * command, std::size_t length)
{
	return Game_strnicmp(message, command, length) == 0; // 0x7CD680
}

// A failure text printed and EventMatchFail set (SetEvent 0x7E1234).
void Fail(char const * label, int line)
{
	NetShare::Print_To_Chat_Output(FailColor, WOL::Wonline_Text(label, line)); // 0x734E60; 0x5E2700
	Platform::Set_Event(WOL::Events[WOL::EventMatchFail]); // 0xB736C8
}

} // namespace

// gamemd 0x7A16B0 WOL::Match_Server_Message(char const *, bool) (?)
void WOL::Match_Server_Message(char const * message, bool fromPrivate)
{
	if (fromPrivate) {
		if (Starts(message, "Fail", 4)) { // 0x84D4B4
			Fail("WOL:MatchFail", 0x6FFF);
			return;
		}
		if (Starts(message, "PingFail", 8)) { // 0x84D498
			Fail("WOL:MatchFailPing", 0x7005);
			return;
		}
		if (Starts(message, "RankFail", 8)) { // 0x84D478
			Fail("WOL:MatchFailRank", 0x700B);
			return;
		}
		if (Starts(message, "WDTSideFail", 11)) { // 0x84D458
			Fail("WOL:MatchFailWDTSide", 0x7011);
			return;
		}
	}
	if (Starts(message, "Exit", 4)) { // 0x84D438
		NetShare::Print_To_Chat_Output(FailColor, Wonline_Text("WOL:MatchFailExit", 0x7017)); // 0x84D060
		bool haveChat = true;
		if constexpr (Fixes::Enabled) {
			// FIX WOLMatchExitNullChat: the executable calls through a null
			// chat object (0xAC116C); this leaves no channel then.
			haveChat = Chat != nullptr;
		}
		if (haveChat) {
			Chat->RequestChannelLeave(); // 0xAC116C, slot +0x24
		}
		Seam::NetShare_Message_Box(Wonline_Text("WOL:MatchFailExit", 0x701A), 0, &Service_Pump, false); // 0x5E2CD0; 0x77D710
		Platform::Set_Event(Events[EventAbort]); // 0xB73684
		return;
	}
	if (Starts(message, "Working", 7)) { // 0x84D430
		if (MatchState == 4) { // 0xB73A20
			MatchResult = 0;   // 0xB77E14
			MatchState = 5;
			MatchTimeout = 0xB4; // 0xB77D70
			MatchStateTime = static_cast<int>(std::time(nullptr)); // 0x7CA67F; 0xB77A88
		}
		NetShare::Print_To_Chat_Output(ChatColor, Wonline_Text("GUI:MatchingProgress2", 0x7026)); // 0x84D418
		return;
	}
	if (Starts(message, "Info ", 5)) { // 0x84D410
		// The server's text, widened (0x735120), is the format (quirk kept:
		// a '%' in it is formatted).
		NetShare::Print_To_Chat_Output(InfoColor, CharToWideRing(message + 5));
		return;
	}
	if (Starts(message, "Pool ", 5)) { // 0x84D408
		NetShare::Print_To_Chat_Output(InfoColor, Wonline_Text("WOL:MatchingPlayerPool", 0x7030), message + 5); // 0x84D3F0
		return;
	}
	if (fromPrivate && Starts(message, "Start ", 6)) { // 0x84D3E8
		std::strncpy(MatchStartText, message + 6, 0xFF); // 0x7C91D0
		Debug::Log("%s\n", MatchStartText); // 0x81FD08
		Platform::Set_Event(Events[EventMatchStart]); // 0xB736C4
		return;
	}
	if (Game_stricmp(message, "ack") == 0 || Game_stricmp(message, "nack") == 0) { // 0x7C8D20; 0x84D3E4, 0x84D3DC
		return;
	}
	if (Starts(message, "need ", 5)) { // 0x84D3D4
		Debug::Log("%s\n", message);
		return;
	}
	if (fromPrivate) {
		NetShare::Print_To_Chat_Output(FailColor, Wonline_Text("WOL:MatchUnknownServerCommand", 0x7051)); // 0x84D3B4
	}
}
