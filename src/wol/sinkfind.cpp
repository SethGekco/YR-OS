// The chat sink's find answer (CChatEventSink::OnFind, slot 26, declared in
// wol/eventsinks.h; wave 23w, WOL pass, fork A).

#include "game/initialvalues.h"
#include "messagelist/messagelistclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/wstring.h"
#include "session/netsharechat.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "ui/gadgetclass.h"
#include "ui/ui.h"
#include "wol/channelusers.h"
#include "wol/dictionaries.h"
#include "wol/eventsinks.h"
#include "wol/flowcommon.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/sinkcommon.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>

namespace {

using namespace WOL;

// The buddy being looked for (0xB73ACC: BuddyFindName of
// wol/flowcommon.h, with LastFindTime 0xB779D0).
Wstring & Asked = BuddyFindName;

// The text control 0x5C8 of the find page shows and the found line names
// for a quick lobby ("Lob_41_<n>"): the name of lobby n % 8 (LobbyNames,
// WideWstring::Set 0x7B7600 or the constructor 0x7B66D0), then past the
// first eight " " (0x82083C, operator+= 0x7B6AE0) and n / 8 + 1
// (FromInteger 0x7B7DD0 into a temporary, operator+= 0x7B6B60). False
// (nothing set) for another name. A negative number reads the words
// before LobbyNames in the executable (see FIX WOLFindLobbyNegative).
bool Lobby_Shown(WideWstring & text, TChannel const * channel)
{
	if (channel->type != 0 || std::strncmp(channel->name, "Lob_41_", 7) != 0) { // 0x84A214; 0x7CA610 inline
		return false;
	}
	long const number = std::atol(channel->name + 7); // 0x7C9B72
	long const lobby = number / 8; // C division, toward zero
	long const index = number % 8; // C remainder
	if constexpr (Fixes::Enabled) {
		if (index < 0) { // (see FIX WOLFindLobbyNegative)
			return false;
		}
	}
	text.Set(LobbyNames[index]); // 0xB73E1C
	if (lobby != 0) {
		text += Sink::W(u" ");
		WideWstring number_text;
		number_text.FromInteger(static_cast<int>(lobby + 1));
		text += number_text;
	}
	return true;
}

// The buddy search's answer: the state stored, the next buddy asked for.
void Buddy_Found(int res, TChannel * chan)
{
	int state = 0;
	if (int const * const known = BuddyStates.Find(Asked)) { // 0xB76990, inline; 0x7B4780
		state = *known;
	}
	if (chan == nullptr) {
		if (Asked.Length() != 0) { // 0x7B54B0
			// Remove inline (the bucket's head freed and the table halved
			// inline, a later node freed through 0x7AD350 and the table
			// halved by 0x7AEC00): the template's.
			TChannel dropped;
			BuddyChannels.Remove(Asked, &dropped); // 0xB76608
		}
		if (res == 0x40131) {
			state = 3; // online, in no channel
		} else if (res == 0x40130) {
			state = 2; // offline
		} else if (res == 0x40132) {
			state = 1; // find disabled
		}
	} else {
		if (chan->type == 0) {
			if (std::strncmp(chan->name, "Lob_40_", 7) == 0) { // 0x84A21C; 0x7CD680
				state = 7;
			} else if (std::strncmp(chan->name, "Lob_35_", 7) == 0) { // 0x84A224
				state = 8;
			} else {
				state = 4;
			}
		} else {
			state = 5;
			Wstring const name(chan->name); // 0x7B4630
			for (int i = 0; i < Channels.Count; ++i) { // 0xB76AE0
				TChannel const copy = Channels.Items[i]; // the 0x43 words (the bounds test inline)
				if (Game_stricmp(copy.name, name.PeekBuffer()) == 0) { // 0x7C8D20; 0x7B5440
					if (SessionClass::Instance.GameMode == 4) { // 0xA8B238
						if ((copy.reserved & 0x1000) != 0) { // +0x20
							state = 8;
						} else if ((copy.reserved & 0x800) != 0) {
							state = 7;
						}
					}
					break;
				}
			}
		}
		if (Asked.Length() != 0) {
			// Insert inline (node 0x114 bytes, its next at +0x110; the table
			// doubled inline unless KeepSize): the template's. A record
			// already there is not dropped first: the newer one shadows it.
			BuddyChannels.Insert(Asked, *chan);
		}
		// The executable then copies the channel's name into a 64-byte
		// local and, for a quick lobby, formats the lobby's shown name into
		// it (narrow sprintf of the wide LobbyNames entry, 0x7C8EF4); the
		// local is never read again: left out.
	}
	if (Asked.Length() != 0) {
		// Insert inline (node 0xC bytes, its next at +0x08): the template's.
		BuddyStates.Insert(Asked, state);
		Asked.ReleaseBuffer(); // 0x7B5340
		if (void * const buddies = UI::FindDialog(0x116)) { // 0x775940
			Refresh_Buddy_List(buddies); // 0x79AF10
		}
	}
	// Quirk kept: Asked was emptied just above, so this never runs here.
	if (Asked.Length() != 0) {
		if (static_cast<unsigned>(static_cast<int>(std::time(nullptr)) - LastFindTime) < 5) { // 0x7CA67F; 0xB779D0
			return;
		}
		Asked.ReleaseBuffer();
	}
	if (BuddyFinds.Count == 0) { // 0xB76980
		return;
	}
	if (BuddyFinds.Count > 0) {
		Asked = BuddyFinds.Items[0]; // 0x7B4940
		BuddyFinds.Remove(0);        // inline: destructor 0x7B46F0, memmove, the block halved
	}
	LastFindTime = static_cast<int>(std::time(nullptr)); // 0x7CA67F
	TUser user; // zeroed (0x1B words)
	if constexpr (Fixes::Enabled) {
		std::strncpy(user.name, Asked.PeekBuffer(), sizeof(user.name) - 1); // (see FIX WOLFindNextBuddyBound)
	} else {
		std::strcpy(user.name, Asked.PeekBuffer()); // 0x7B5400
	}
	bool haveChat = true;
	if constexpr (Fixes::Enabled) {
		haveChat = Chat != nullptr; // (see FIX WOLFindNextBuddyNullChat)
	}
	if (haveChat) {
		Chat->RequestFind(&user); // 0xAC116C, slot +0x60
	}
}

// The find page (dialog 0xCF) told: nothing unless it is the top dialog;
// its control 0x5C8 sent the text (message 0x4B2).
void Tell_Find_Page(void * page, int res, TChannel const * chan)
{
	if (UI::GetTopDialog() != page) { // 0x775B10
		return;
	}
	WideWstring text; // 0x7B66C0
	void * const field = Platform::Get_Dialog_Item(page, 0x5C8); // GetDlgItem 0x7E14A8
	if (chan == nullptr || field == nullptr) {
		char const * label = "TXT_FINDPAGE_NOT_ONLINE"; // 0x84B0D0
		int line = 0x204B;
		if (res == 0x40130) {
			line = 0x2045;
		} else if (res == 0x40131) {
			label = "TXT_FINDPAGE_NOT_IN_CHANNEL"; // 0x84B104
			line = 0x2047;
		} else if (res == 0x40132) {
			label = "TXT_FINDPAGE_FIND_DISABLED"; // 0x84B0E8
			line = 0x2049;
		}
		text.Set(Wonline_Text(label, line)); // 0x734E60
	} else if (!Lobby_Shown(text, chan)) {
		text.Set(CharToWideRing(chan->name)); // 0x735120
	}
	// Sent even with no field (SendMessageA to null).
	Platform::Send_Message(field, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text.PeekBuffer())); // 0x7B7140
}

// The found line of the online command (the name in FindName): to the top
// dialog's chat output (control 0x53F, else 0x5B5; colour -1, 0x7EEF28;
// the line is the format, quirk kept: a % in it formats), else to the
// message list while the in-game frame is up; FindName emptied only then.
void Tell_Found(int res, TChannel const * chan)
{
	// The executable's 0x10C-byte local (swprintf unbounded); here 134
	// units at most.
	WideChar line[0x10C / sizeof(WideChar)] = {};
	constexpr std::size_t capacity = sizeof line / sizeof line[0];
	if (chan != nullptr) {
		WideWstring where;
		if (Lobby_Shown(where, chan)) {
			Sink::Format(line, capacity, Wonline_Text("TXT_USER_FOUND", 0x205E), CharToWideRing(FindName),
				where.PeekBuffer()); // 0x84B0C0; 0xB76E28
		} else {
			WideChar const * const name = CharToWideRing(FindName); // a ring slot each
			Sink::Format(line, capacity, Wonline_Text("TXT_USER_FOUND", 0x2060), name, CharToWideRing(chan->name));
		}
	} else {
		char const * label = "TXT_USER_NOT_ONLINE"; // 0x84B07C
		int number = 0x206D;
		if (res == 0x40130) {
			number = 0x2067;
		} else if (res == 0x40131) {
			label = "TXT_USER_NOT_IN_CHANNEL"; // 0x84B0A8
			number = 0x2069;
		} else if (res == 0x40132) {
			label = "TXT_USER_FIND_DISABLED"; // 0x84B090
			number = 0x206B;
		}
		Sink::Format(line, capacity, Wonline_Text(label, number), CharToWideRing(FindName));
	}
	if (void * const top = UI::GetTopDialog()) { // 0x775B10
		if (Platform::Get_Dialog_Item(top, 0x53F) != nullptr) { // 0x7E14A8
			NetShare::Print_To_Chat_Output(Sink::ChatColor, line); // 0x5E2700
			return;
		}
		if (Platform::Get_Dialog_Item(top, 0x5B5) != nullptr) {
			NetShare::Print_To_Chat_Output_5B5(Sink::ChatColor, line); // 0x5E2790
			return;
		}
	}
	if (SessionClass::Instance.IsInGameFrameActive()) { // 0x69BBE0
		int const frames = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0)); // +0x14C0, 0x7E27F8; 0x7C5F00
		MessageListClass::Instance.AddMessage(nullptr, 0, line, GadgetClass::GetColorScheme(), 0x16, frames,
			false); // 0xA8BC60, 0x5D3BA0; 0x4E12D0
	}
	FindName[0] = 0; // 0xB76E28, a byte store
}

} // namespace

// gamemd 0x7A9970 CChatEventSink::OnFind(HRESULT, TChannel *)
long WOL::CChatEventSink::OnFind(int res, TChannel * chan)
{
	void * const page = UI::FindDialog(0xCF); // 0x775940
	if (Asked.Length() != 0) { // 0x7B54B0
		// FIX WOLFindNextBuddyBound: the executable's strcpy writes the
		// next buddy's name into the 10-byte TUser name, past it for a
		// longer name; this cuts it to 9 characters (in Buddy_Found).
		// FIX WOLFindNextBuddyNullChat: the executable asks for the next
		// buddy through a null chat object (0xAC116C); this asks nothing
		// then (in Buddy_Found).
		Buddy_Found(res, chan);
		return 0;
	}
	if (page != nullptr) {
		Tell_Find_Page(page, res, chan);
		return 0;
	}
	// FIX WOLFindLobbyNegative: the executable shows the name at
	// LobbyNames[n % 8] for a quick lobby of any number, the word before
	// the table for a negative one (garbage C++ cannot reproduce); this
	// shows the channel's own name then (in Lobby_Shown, for the find page
	// and the found line).
	Tell_Found(res, chan);
	return 0;
}
