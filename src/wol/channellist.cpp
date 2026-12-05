// The wait for the chat server's channel list (wave 22w, WOL pass).

#include "wol/channellist.h"

#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/debuglog.h"
#include "runtime/wstring.h"
#include "session/wol.h"
#include "text/stringtable.h"
#include "ui/ui.h"
#include "wol/channelusers.h"
#include "wol/eventsinks.h"
#include "wol/lists.h"

#include <cstdarg>
#include <cstddef>

WideChar WOL::ErrorText[256] = {}; // 0xB77AD0

unsigned (*WOL::WaitEventsHandler)(void * const * events, unsigned count, unsigned milliseconds) = nullptr;
bool (*WOL::ResetEventHandler)(void * event) = nullptr;

unsigned WOL::Wait_Events(void * const * events, unsigned count, unsigned milliseconds)
{
	return WaitEventsHandler != nullptr ? WaitEventsHandler(events, count, milliseconds) : 0xFFFFFFFFu;
}

bool WOL::Reset_Event(void * event)
{
	return ResetEventHandler != nullptr && ResetEventHandler(event);
}

namespace {

char const WonlineFile[] = "D:\\ra2mdpost\\wonline.cpp"; // 0x84A430

// swprintf (0x7CA564) into `out` (`capacity` characters; unbounded in the
// executable).
void Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

// Bit 1 of the awaited answers dropped, the waiting dialog closed when no
// other is left, the top dialog's input field given the focus (three
// copies in line).
void Stop_Waiting()
{
	if (void * const dialog = UI::FindDialog(0xC4)) { // 0x775940
		WOL::AwaitedAnswers &= ~1u; // 0xB77DC8
		if (WOL::AwaitedAnswers == 0) {
			UI::CloseDialog(dialog, 0); // 0x7757E0
		}
	}
	void * const field = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x540); // 0x775B10; 0x7E14A8
	if (field != nullptr) {
		Platform::Set_Focus(field); // 0x7E13CC
	}
}

} // namespace

// gamemd 0x77F120 WOL::Get_Channel_List() (?)
bool WOL::Get_Channel_List()
{
	{
		WideWstring const text(StringTable::LoadString("TXT_REQ_CHANLIST", nullptr, WonlineFile, 0x8FA)); // 0x84A5D0; 0x734E60; 0x7B66D0
		Show_Wait_Message(1, text, false); // 0x792BE0
	} // 0x7B6760
	int waited = 0;
	for (;;) {
		unsigned result = Wait_Events(Events, 18, 100); // 0x7E113C; 0xB73684
		while (result == 0x102) { // WAIT_TIMEOUT
			waited += 100;
			if (waited > 30000) {
				Format(ErrorText, sizeof(ErrorText) / sizeof(ErrorText[0]),
					StringTable::LoadString("TXT_CANT_CONNECT", nullptr, WonlineFile, 0x903)); // 0x84A5BC; 0xB77AD0
				Platform::Set_Event(Events[EventAbort]); // 0x7E1234
				return false;
			}
			Pump(); // 0x77F900
			result = Wait_Events(Events, 18, 100);
		}
		if (result == 0xFFFFFFFFu) { // WAIT_FAILED
			Stop_Waiting();
			Debug::Log("WaitForMultipleObjects() failed in Get_Channel_List\n"); // 0x84A584; 0x4068E0
			return false;
		}
		if ((result & 0x80) != 0) { // `test bl, 0x80`: WAIT_ABANDONED_0 + i
			result -= 0x80;
		}
		if (result >= 18) {
			return false;
		}
		Reset_Event(Events[result]); // 0x7E1178
		if (result == EventError || result == EventAbort) {
			Stop_Waiting();
			return false;
		}
		if (result == EventChannelList) {
			Stop_Waiting();
			return true;
		}
	}
}

// gamemd 0x77F320 WOL::Request_Channel_List(int, bool, bool) (?)
bool WOL::Request_Channel_List(int type, bool autoping, bool wait)
{
	if (ChannelListRequests.Count != 0 && !Get_Channel_List()) { // 0xB76520; 0x77F120
		return false;
	}
	for (void * const event : Events) { // 0xB73684 .. 0xB736CC
		Reset_Event(event); // 0x7E1178
	}
	int const ping = autoping ? 1 : 0; // the byte in DL, zero-extended
	Debug::Log("Requesting channel list type = %d, ping = %d\n", type, ping); // 0x84A554; 0x4068E0
	if (Chat->RequestChannelList(type, ping) != 0) { // 0xAC116C, +0x18
		Platform::Set_Event(Events[EventAbort]); // 0xB73684; SetEvent 0x7E1234
		return false;
	}
	// Inline in the executable: the list's insertion at its end (grown as
	// List::Insert grows it, the slot written, Count one more).
	ChannelListRequests.Insert(type, ChannelListRequests.Count);
	if (wait) {
		return Get_Channel_List(); // 0x77F120
	}
	return true;
}

// gamemd 0x77F520 WOL::Request_Lobby_List(bool) (?)
bool WOL::Request_Lobby_List(bool wait)
{
	// The body of 0x77F320 with the type 0 and the ping 0 as constants
	// (the log's "type = 0, ping = 0", RequestChannelList(0, 0), 0 kept).
	return Request_Channel_List(0, false, wait);
}

// gamemd 0x77F710 WOL::Request_Game_List(bool, bool) (?)
bool WOL::Request_Game_List(bool autoping, bool wait)
{
	// The body of 0x77F320 with the type 0x29 as a constant; the ping is
	// `autoping` zero-extended (and ebx, 0xFF).
	return Request_Channel_List(0x29, autoping, wait);
}
