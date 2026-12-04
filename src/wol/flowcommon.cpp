// Small pieces of the online code's flow (wol/flowcommon.h), wave 23w
// (WOL pass, fork C1).

#include "wol/flowcommon.h"

#include "game/initialvalues.h"
#include "platform/window.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "wol/channellist.h"
#include "wol/channelusers.h"
#include "wol/lists.h"
#include "wol/lobbyproc.h"

#include <cstdint>
#include <cstring>
#include <ctime>

Wstring & WOL::BuddyFindName = InitialValues::g_b73acc; // 0xB73ACC
int WOL::LastFindTime = 0; // 0xB779D0
int WOL::FindStepTime = 0; // 0xB778C8

namespace {

int Clock()
{
	return static_cast<int>(std::time(nullptr)); // 0x7CA67F
}

// Store_Nick's first search: the slot (1 to 32) whose nick is `nick`
// (GetNick answering 0 with a nick, strcmp), 0 for none. The chat object
// is called unchecked here and below, as the executable does (see FIX
// WOLStoreNickNullChat).
int Slot_Holding(char const * nick)
{
	if constexpr (Fixes::Enabled) {
		if (WOL::Chat == nullptr) {
			return 0; // FIX WOLStoreNickNullChat
		}
	}
	for (int slot = 1; slot <= 32; ++slot) {
		char * held = nullptr;
		char * pass = nullptr;
		if (WOL::Chat->GetNick(slot, &held, &pass) == 0 && held != nullptr && std::strcmp(held, nick) == 0) { // 0xAC116C, +0x90
			return slot;
		}
	}
	return 0;
}

// Its second: the first slot whose GetNick fails or gives a null or an
// empty nick, 0 for none.
int Free_Slot()
{
	if constexpr (Fixes::Enabled) {
		if (WOL::Chat == nullptr) {
			return 0; // FIX WOLStoreNickNullChat
		}
	}
	for (int slot = 1; slot <= 32; ++slot) {
		char * held = nullptr;
		char * pass = nullptr;
		if (WOL::Chat->GetNick(slot, &held, &pass) != 0 || held == nullptr || held[0] == '\0') { // +0x90
			return slot;
		}
	}
	return 0;
}

} // namespace

// gamemd 0x798340 WOL::Reset_Events() (?)
void WOL::Reset_Events()
{
	for (void * const event : Events) { // 0xB73684 .. 0xB736CC
		Reset_Event(event); // 0x7E1178
	}
}

// gamemd 0x79CE70 WOL::Find_Next_Buddy() (?)
void WOL::Find_Next_Buddy()
{
	FindStepTime = Clock(); // 0xB778C8
	if (ChannelListRequests.Count == 0 || Get_Channel_List()) { // 0xB76520; 0x77F120
		Reset_Events(); // inline in the executable
		if (!Request_Channel_List(0x29, true)) { // 0x77EF90
			Platform::Set_Event(Events[EventAbort]); // 0x7E1234
			Platform::Set_Event(Events[EventError]);
			return;
		}
		BuddyFinds.Clear(); // inline: each name destroyed, Count 0
		for (int i = 0; i < Buddies.Count; ++i) { // 0xB73AA8, read each pass
			Wstring name; // 0x7B4620
			Buddies.Get(&name, i); // inline (0x7B4940)
			BuddyFinds.Insert(name, BuddyFinds.Count); // inline; the grow is 0x7AF000's copy
		} // 0x7B46F0
		if (BuddyFindName.Length() != 0) { // 0x7B54B0
			if (static_cast<unsigned>(Clock() - LastFindTime) < 5) { // `jb`
				return;
			}
			BuddyFindName.ReleaseBuffer(); // 0x7B5340
		}
		if (BuddyFinds.Count != 0) {
			if (BuddyFinds.Count > 0) {
				BuddyFindName = BuddyFinds.Items[0]; // 0x7B4940
				BuddyFinds.Remove(0); // inline: Destroy_Name 0x7AD330, memmove, the shrink 0x7AE730
			}
			LastFindTime = Clock(); // 0xB779D0
			TUser user; // the 0x1B words zeroed
			// strcpy (in line), unbounded: a longer name runs on into
			// squadname (quirk kept; WOL nicks have at most 9 characters).
			if constexpr (Fixes::Enabled) {
				// FIX WOLFindBuddyNameBound: the executable's strcpy writes a
				// name longer than 9 characters past the user's 10 bytes
				// (into squadname); this cuts it.
				std::strncpy(user.name, BuddyFindName.PeekBuffer(), sizeof(user.name) - 1); // 0x7B5400
			} else {
				std::strcpy(user.name, BuddyFindName.PeekBuffer()); // 0x7B5400
			}
			bool ask = true;
			if constexpr (Fixes::Enabled) {
				// FIX WOLFindBuddyNullChat: the executable asks for the find
				// through the chat object unchecked (a fault with none); this
				// asks nothing.
				ask = Chat != nullptr;
			}
			if (ask) {
				Chat->RequestFind(&user); // 0xAC116C, slot +0x60
			}
		}
		return;
	}
	Platform::Set_Event(Events[EventError]); // 0xB73698
}

// gamemd 0x789500 WOL::Store_Nick(char const *, char const *, bool, int) (?)
int WOL::Store_Nick(char const * nick, char const * password, bool mangle, int locale)
{
	int slot = Slot_Holding(nick);
	if (slot == 0) {
		slot = Free_Slot();
	}
	if (slot == 0) {
		int & last = SessionClass::Instance.LastNickSlot; // 0xA8B544, +0x30C
		slot = last == -1 ? 1 : last;
		last = slot + 1;
		if (last > 32) {
			last = 1;
		}
		if (slot == 0) {
			return 0;
		}
	}
	bool store = true;
	if constexpr (Fixes::Enabled) {
		// FIX WOLStoreNickNullChat: the executable asks the chat object for
		// the nicks and stores the new one through it unchecked (a fault
		// with none); this looks at no slot and stores nothing.
		store = Chat != nullptr;
	}
	if (store) {
		Chat->SetNick(slot, const_cast<char *>(nick), const_cast<char *>(password), mangle ? 1 : 0); // +0x94; `and edx, 0xFF`
		Chat->SetNickLocale(slot, locale); // +0xC8
	}
	return slot;
}

// The executable's out-of-line wait on the first `count` events (no
// caller; the online code's loops wait in line): WaitForMultipleObjects
// on Events, 100 ms at a time with a pump between, for `seconds`; the
// event that came reset and its index answered, 0x12 after the time.
// gamemd 0x7982D0 WOL::Wait_First_Events(int, unsigned) (?)
unsigned WOL::Wait_First_Events(int seconds, unsigned count)
{
	int left = seconds * 1000;
	unsigned result = Wait_Events(Events, count, 100); // 0x7E113C, any, 100 ms
	while (result == 0x102) { // WAIT_TIMEOUT
		left -= 100;
		if (left <= 0) {
			return 0x12;
		}
		Pump(); // 0x77F900
		result = Wait_Events(Events, count, 100);
	}
	// ResetEvent (0x7E1178) on the word at Events + 4 * result, unchecked:
	// WAIT_FAILED (0xFFFFFFFF) reads the word before Events
	// (OptionsDisplayBuddies, 0xB73680) and an abandoned wait (0x80 + i)
	// the words past them.
	if (result < 18) {
		Reset_Event(Events[result]);
	} else if constexpr (Fixes::Enabled) {
		// FIX WaitForEventIndexBound: the executable resets the word an
		// out-of-range answer indexes as an event handle; this resets
		// nothing.
	} else {
		// Modelling: the words outside Events are not handles here; the
		// one before them is OptionsDisplayBuddies, whose value the
		// executable hands to ResetEvent; any other is passed as null.
		void * const word = result == 0xFFFFFFFFu
			? reinterpret_cast<void *>(static_cast<std::intptr_t>(OptionsDisplayBuddies)) // 0xB73680
			: nullptr;
		Reset_Event(word);
	}
	return result;
}
