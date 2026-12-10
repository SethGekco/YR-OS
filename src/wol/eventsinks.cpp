// The online service's event sinks (wol/eventsinks.h), wave 20a (WOL
// pass).

#include "wol/eventsinks.h"
#include "wol/flowinit.h"

#include "game/gametime.h"
#include "game/initialvalues.h"
#include "lobby/lobby.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "session/netsharechat.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "ui/netshare.h"
#include "ui/ui.h"
#include "text/stricmp.h"
#include "wol/channelusers.h"
#include "wol/chatfilter.h"
#include "wol/dictionaries.h"
#include "wol/gamestart.h"
#include "wol/matchrequest.h"
#include "wol/quickmatch.h"

#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <new>
#include <string>

int & WOL::SinkModuleLocks = WOL::Module.LockCount; // 0xB7649C
bool WOL::ChatMuted = false;   // 0xB77DC1
unsigned WOL::AwaitedAnswers = 0; // 0xB77DC8
int WOL::AgeCheckResult = 0;   // 0xB77DF4
int WOL::AgeCheckYears = 0;    // 0xB77E60
int WOL::AgeCheckConsent = 0;  // 0xB77E64
int WOL::LastProgressTime = 0; // 0xB77EA8

namespace {

// The chat output's colour (the constant -1 at 0x7EEF28).
int const ChatColor = -1;

// swprintf (0x7CA564) into `capacity` characters (unbounded there).
void Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

WideChar const * W(char16_t const * text)
{
	return reinterpret_cast<WideChar const *>(text);
}

// ATL's AtlInternalQueryInterface over a map of one entry (`own` at offset
// 0, the entry's function 1: the object itself): E_POINTER without `out`,
// `*out` cleared; IUnknown (compared field by field, answered by the
// map's first entry) or `own`: AddRef through the vtable, `*out` the
// object, S_OK; otherwise the map's terminator ends the walk:
// E_NOINTERFACE. The walk's blind entries (a null id) and function entries
// do not occur in these maps.
template<class T>
long Query(T * self, ClassID const & own, ClassID const & interfaceId, void ** out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	*out = nullptr;
	if (Platform_SameId(interfaceId, WOL::IID_IUnknown) || Platform_SameId(interfaceId, own)) {
		self->AddRef(); // slot 1
		*out = self;
		return 0;
	}
	return static_cast<long>(0x80004002u); // E_NOINTERFACE
}

// A sink's Release: the count one less (InterlockedDecrement); at none
// (and a non-null object) the CComObject destructor, inline: the count set
// to 1, the module lock count one less (InterlockedDecrement of
// 0xB7649C), the lock deleted (DeleteCriticalSection 0x7E11E4, left out),
// then operator delete (0x7C8B3D) without a destructor call.
template<class T>
unsigned long Drop(T * self)
{
	long const count = --self->RefCount;
	if (count == 0 && self != nullptr) {
		self->RefCount = 1;
		--WOL::SinkModuleLocks;
		::operator delete(static_cast<void *>(self));
	}
	return static_cast<unsigned long>(count);
}

// The top dialog's control `id` sent `message` (GetDlgItem 0x7E14A8,
// SendMessageA 0x7E14A4).
void Tell_Control(int id, unsigned message, std::intptr_t lParam)
{
	void * const control = Platform::Get_Dialog_Item(UI::GetTopDialog(), id); // 0x775B10
	Platform::Send_Message(control, message, 0, lParam);
}

// (?) Whether talk from `user` is shown at all (the sinks' own test,
// before Shows_Talk_From): not without a user; a flagged user's (flags bit
// 0) always; else with the dialog of value 0xC2 or 0xC9 up (FindDialog,
// 0x775940); else by DisplayLatin, or for wide text that cannot be
// narrowed (WideWstring::IsNarrowable, 0x7B7D90) DisplayAsian. Named by
// behavior.
bool Talk_Shown(WOL::TUser const * user, WideWstring const * text)
{
	if (user == nullptr) {
		return false;
	}
	if ((user->flags & 1) != 0) {
		return true;
	}
	if (UI::FindDialog(0xC2) != nullptr || UI::FindDialog(0xC9) != nullptr) {
		return true;
	}
	bool const latin = text == nullptr || text->IsNarrowable();
	return (latin ? WOL::DisplayLatin : WOL::DisplayAsian) != 0; // 0xB779C0, 0xB779DC
}

// Whether `user` is the player (the session's Handle, 0xA8B380, against
// the user's name, _stricmp).
bool Is_Player(WOL::TUser const * user)
{
	return Game_stricmp(SessionClass::Instance.Handle, user->name) == 0; // 0x7C8D20; +0x24
}

// A narrow action (slots 13 and 14). A copy of the action is made first
// and dropped unread (in the `res` argument's slot, 0x7B4630 / 0x7B46F0).
void Narrow_Action(int res, WOL::TUser * user, char const * action, int color)
{
	if (WOL::ChatMuted || res < 0) { // 0xB77DC1
		return;
	}
	if (!Talk_Shown(user, nullptr) || !WOL::Shows_Talk_From(user)) { // 0x77D4C0
		return;
	}
	// The wide copy is built in the `action` argument's slot without a
	// constructor (FromNarrow, 0x7B7ED0, leaves the old bits unfreed);
	// constructed empty here.
	WideWstring wide;
	wide.FromNarrow(Wstring(action)); // 0x7B4630
	if (!Is_Player(user)) {
		NetShare::Print_To_Chat_Output(color, W(u"%hs %s"), user->name, wide.PeekBuffer()); // 0x84B224; 0x5E2700
	}
}

// A narrow message outside the quick match (slots 16 and 17): a copy of
// the message is made and dropped around the test (0x7B4630 / 0x7B46F0);
// the wide copy goes out.
void Narrow_Message(int res, WOL::TUser * user, char const * message, int color, WideChar const * format)
{
	if (WOL::ChatMuted || res < 0) { // 0xB77DC1
		return;
	}
	bool shown = false;
	{
		Wstring const copy(message);
		shown = Talk_Shown(user, nullptr);
	}
	if (!shown || !WOL::Shows_Talk_From(user)) { // 0x77D4C0
		return;
	}
	// As Narrow_Action's: built in an argument's slot without a constructor
	// there (FromNarrow, 0x7B7ED0); constructed empty here.
	WideWstring wide;
	wide.FromNarrow(Wstring(message)); // 0x7B4630
	if ((user->flags & 1) != 0) {
		color = 0xFFFF00; // 0x7EEF3C
	}
	if (!Is_Player(user)) {
		NetShare::Print_To_Chat_Output(color, format, user->name, wide.PeekBuffer()); // 0x7B7100; 0x5E2700
	}
}

// Whether the session is in a quick match mode (unknown_0C 3, 1 or 2;
// 0xA8B244).
bool Quick_Match_Mode()
{
	int const mode = SessionClass::Instance.unknown_0C;
	return mode == 3 || mode == 1 || mode == 2;
}

// An awaited answer came (slot 9): its bit of AwaitedAnswers cleared with
// the dialog of value 0xC4 up, that dialog closed when none is left; then
// the keyboard focus to control 0x540 of the top dialog.
void Answered(unsigned bit)
{
	if (void * const wait = UI::FindDialog(0xC4)) { // 0x775940
		WOL::AwaitedAnswers &= ~bit; // 0xB77DC8
		if (WOL::AwaitedAnswers == 0) {
			UI::CloseDialog(wait, 0); // 0x7757E0
		}
	}
	if (void * const field = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x540)) { // 0x775B10; 0x7E14A8
		Platform::Set_Focus(field); // 0x7E13CC
	}
}

// A wide message (slots 40 and 41): the copy (0x7B66D0) is what goes out.
void Wide_Message(int res, WOL::TUser * user, WideChar const * message, int color, WideChar const * format)
{
	if (WOL::ChatMuted || res < 0) {
		return;
	}
	WideWstring const text(message);
	if (!Talk_Shown(user, &text) || !WOL::Shows_Talk_From(user)) {
		return;
	}
	if ((user->flags & 1) != 0) {
		color = 0xFFFF00; // 0x7EEF3C
	}
	if (!Is_Player(user)) {
		NetShare::Print_To_Chat_Output(color, format, user->name, text.PeekBuffer());
	}
}

// A wide action (slots 42 and 43): the copy only decides the script; the
// argument itself goes out.
void Wide_Action(int res, WOL::TUser * user, WideChar const * action, int color)
{
	if (WOL::ChatMuted || res < 0) {
		return;
	}
	bool shown = false;
	{
		WideWstring const text(action);
		shown = Talk_Shown(user, &text);
	}
	if (shown && WOL::Shows_Talk_From(user) && !Is_Player(user)) {
		NetShare::Print_To_Chat_Output(color, W(u"%hs %s"), user->name, action);
	}
}

} // namespace

// ---- the chat sink -------------------------------------------------------

// gamemd 0x7A41A0 CChatEventSink::CChatEventSink()
WOL::CChatEventSink::CChatEventSink() :
	RefCount(0)
{
	// InitializeCriticalSection (0x7E11F0) of Lock: left out.
}

// gamemd 0x7A5240 CChatEventSink::OnServerError(HRESULT, LPSTR)
long WOL::CChatEventSink::OnServerError(int, char *)
{
	if (!ChatMuted) { // 0xB77DC1
		WideChar text[0x200] = {};
		Format(text, 0x200, W(u"%s"), Wonline_Text("TXT_SERVER_ERROR", 0x1617)); // 0x8240B4
		NetShare::Print_To_Chat_Output(ChatColor, text); // 0x5E2700; the text as the format
	}
	return 0;
}

// gamemd 0x7A55F0 CChatEventSink::OnMessageOfTheDay(HRESULT, LPSTR)
long WOL::CChatEventSink::OnMessageOfTheDay(int res, char * motd)
{
	if (res < 0) {
		return 0;
	}
	// _strdup (0x7D5408) answers null for no text, and strtok given null
	// goes on with the string it was last given (quirk kept: whatever the
	// last tokenizing left, freed or not).
	std::string copy;
	char * start = nullptr;
	if (motd != nullptr) {
		copy = motd; // freed (0x7C93E8) at the end
		start = copy.data();
	}
	if constexpr (Fixes::Enabled) {
		// FIX WOLMotdNoText: the executable's strtok goes on with the last
		// string tokenized (perhaps freed: data C++ cannot reproduce) when
		// there is no text; this gives no lines.
		if (start == nullptr) {
			start = copy.data();
		}
	}
	WideChar line[0x400] = {};
	for (char * token = std::strtok(start, "\n"); token != nullptr; token = std::strtok(nullptr, "\n")) { // 0x7C9CC2; 0x83F328
		// Widened without a limit into the frame's 2,048 bytes (quirk kept).
		int limit = -1;
		if constexpr (Fixes::Enabled) {
			// FIX WOLMotdLineBound: the executable widens a line of any
			// length into its 2,048 stack bytes; this stops at 1,023
			// characters.
			limit = 0x3FF;
		}
		CharToWideString(line, token, limit); // 0x735060
		NetShare::Print_To_Chat_Output(ChatColor, line); // the line as the format
	}
	NetShare::Print_To_Chat_Output(ChatColor, W(u"\n")); // 0x830174
	return 0;
}

// gamemd 0x7A70E0 CChatEventSink::OnChannelLeave(HRESULT, TChannel *, TUser *)
long WOL::CChatEventSink::OnChannelLeave(int res, TChannel *, TUser * User)
{
	if (res < 0) {
		Debug::Log("OnChannelLeave with error!\n"); // 0x84AD84; 0x4068E0
		return 0;
	}
	User_Left(User); // 0x785740
	return 0;
}

// gamemd 0x7AA6D0 CChatEventSink::OnNetStatus(HRESULT)
long WOL::CChatEventSink::OnNetStatus(int res)
{
	if (AwaitingConnection) { // 0xB77DC0
		Platform::Set_Event(Events[9]); // 0xB736A8; SetEvent 0x7E1234
		ConnectError = res;             // 0xB77DE8
		return 0;
	}
	if (res != 0x4012F) {
		return 0;
	}
	if (!ChatMuted) { // 0xB77DC1
		if (UI::FindDialog(0x113) != nullptr) { // 0x775940
			NetShare::Message_Box(Wonline_Text("TXT_YOURE_DISCON", 0x211E), 0, &Service_Pump, false); // 0x84B15C; 0x5E2CD0; 0x77D710
		}
		AwaitingConnection = true; // 0xB77DC0
		PumpHeld = true;           // 0xB77DC2
		Platform::Set_Event(Events[EventAbort]); // 0xB73684
		Channel = TChannel{};        // 0xB76B10, 0x43 words zeroed
		JoiningChannel = TChannel{}; // 0xB73BE8, 0x43 words zeroed
		ChannelJoinPending = 0;      // 0xB77DD0
		Debug::Log("NetStatus disconnect not in game \n"); // 0x84B138; 0x4068E0
		return 0;
	}
	if (PumpHeld) { // 0xB77DC2: told already
		return 0;
	}
	WideChar text[0x200] = {};
	Format(text, 0x200, Wonline_Text("TXT_WOL_CONNLOST", 0x210C)); // 0x84B190; 0x7CA564: the text as the format
	Chat_List_Message(text);           // 0x4E12D0, 0x5D3BA0 (style 0x16, MessageDelay * 900 frames)
	MapClass::Instance.RedrawSidebar(0); // 0x87F7E8; 0x4F42F0
	Channel = TChannel{};
	JoiningChannel = TChannel{};
	PumpHeld = true;
	ChannelJoinPending = 0;
	Debug::Log("NetStatus disconnect ingame\n"); // 0x84B170
	return 0;
}

// gamemd 0x7A5220 CChatEventSink::OnLogout(HRESULT, TUser *)
long WOL::CChatEventSink::OnLogout(int status, TUser * User)
{
	if (status >= 0) {
		User_Left(User); // 0x785740
	}
	return 0;
}

// gamemd 0x7AB330 CChatEventSink::OnChannelTopic(HRESULT, TChannel *, LPSTR)
long WOL::CChatEventSink::OnChannelTopic(int, TChannel *, char *)
{
	return 0;
}

// gamemd 0x7AA6A0 CChatEventSink::OnSystemMessage(HRESULT, LPSTR)
long WOL::CChatEventSink::OnSystemMessage(int res, char * message)
{
	if (!ChatMuted && res >= 0) {
		NetShare::Print_To_Chat_Output(ChatColor, W(u">>> %hs"), message); // 0x84B128
	}
	return 0;
}

// gamemd 0x7AAFB0 CChatEventSink::OnPrivateAction(HRESULT, TUser *, LPSTR)
long WOL::CChatEventSink::OnPrivateAction(int res, TUser * User, char * action)
{
	Narrow_Action(res, User, action, 0xFF00FF); // 0x7EEF34
	return 0;
}

// gamemd 0x7AB170 CChatEventSink::OnPublicAction(HRESULT, TChannel *, TUser *, LPSTR)
long WOL::CChatEventSink::OnPublicAction(int res, TChannel *, TUser * User, char * action)
{
	Narrow_Action(res, User, action, 0x3050FF); // 0x7EEF38
	return 0;
}

// gamemd 0x7A5690 CChatEventSink::OnChannelCreate(HRESULT, TChannel *)
long WOL::CChatEventSink::OnChannelCreate(int res, TChannel * channel)
{
	if (res < 0) {
		NetShare::Print_To_Chat_Output(ChatColor, Wonline_Text("TXT_CHANCREATE_FAILED", 0x16C1)); // 0x84ACC8; 0x5E2700
		HostingGame = 0;          // 0xB77E4C
		Channel.name[0] = 0;      // 0xB76B44
		Answered(0x4);
		return 0;
	}
	if (channel->type == 0) {
		NetShare::Print_To_Chat_Output(ChatColor, Wonline_Text("TXT_CREATED_CHAN", 0x16CB),
			CharToWideRing(channel->name)); // 0x84ACB4; 0x735120; +0x34
	} else {
		SessionClass const & session = SessionClass::Instance;
		std::memset(static_cast<void *>(GameSeats), 0, sizeof(GameSeats)); // 0x250 words at 0xB76E40
		// strcpy of the nick (0xB73E40, 0x7B5400), unbounded (quirk kept).
		if constexpr (Fixes::Enabled) {
			// FIX WOLChannelCreateSeatName: the executable's strcpy writes a
			// nick longer than 19 characters past the seat's name; this cuts
			// it.
			std::strncpy(GameSeats[0].Name, InitialValues::g_b73e40.PeekBuffer(), sizeof(GameSeats[0].Name) - 1);
		} else {
			std::strcpy(GameSeats[0].Name, InitialValues::g_b73e40.PeekBuffer());
		}
		GameSeats[0].Side = session.idxSide;        // 0xB76E58; 0xA8B3AC
		GameSeats[0].unknown_1C = 0;                // 0xB76E5C
		GameSeats[0].Color = session.PlayerColor;   // 0xB76E54; 0xA8B394
		GameSeats[0].Accepted = 1;                  // 0xB76E60
	}
	std::memcpy(static_cast<void *>(&Channel), channel, sizeof(Channel)); // 0x43 words to 0xB76B10
	HostingGame = 1;
	++ChannelJoinPending; // 0xB77DD0
	Debug::Log("Created channel\n"); // 0x84ACA0
	if (Chat != nullptr && channel->type != 0) { // 0xAC116C
		char info[0x50] = {}; // 0x14 words
		Build_ExInfo(info);   // 0x77E7A0
		info[0x28] = 0;
		Chat->SetChannelExInfo(info); // slot +0xA8
	}
	Answered(0x4);
	return 0;
}

// gamemd 0x7A8DA0 CChatEventSink::OnPublicMessage(HRESULT, TChannel *, TUser *, LPSTR)
long WOL::CChatEventSink::OnPublicMessage(int res, TChannel *, TUser * User, char * message)
{
	if (ChatMuted || res < 0) { // 0xB77DC1
		return 0;
	}
	if (Quick_Match_Mode()) {
		// The user is read unchecked here in the executable.
		if ((User->flags & 1) != 0) {
			Match_Server_Message(message, false); // 0x7A16B0
		}
		return 0;
	}
	Narrow_Message(res, User, message, 0xF0F0, W(u"[%hs] : %s")); // 0x7EEF2C; 0x84AFB0
	return 0;
}

// gamemd 0x7A8FC0 CChatEventSink::OnPrivateMessage(HRESULT, TUser *, LPSTR)
long WOL::CChatEventSink::OnPrivateMessage(int res, TUser * User, char * message)
{
	if (ChatMuted || res < 0) {
		return 0;
	}
	if (Quick_Match_Mode()) {
		if ((User->flags & 1) != 0) {
			Match_Server_Message(message, true); // 0x7A16B0
		} else {
			Debug::Log("Received message from non-channel owner %s: %s\n", User->name, message); // 0x84AFDC
		}
		return 0;
	}
	Narrow_Message(res, User, message, 0xFF8080, W(u"%hs : %s")); // 0x7EEF30; 0x84AFC8
	return 0;
}

// gamemd 0x7AB350 CChatEventSink::OnServerBannedYou(HRESULT, time_t)
long WOL::CChatEventSink::OnServerBannedYou(int res, int bannedTill)
{
	if (!ChatMuted && res == 0) { // 0xB77DC1
		std::time_t const until = bannedTill; // the executable's 32-bit time_t
		WideChar text[200] = {};             // 400 bytes
		Format(text, 200, Wonline_Text("TXT_BANNEDTILL", 0x2269), std::ctime(&until)); // 0x7CD662; 0x84B234; 0x7CA564
		NetShare::Message_Box(text, 0, &Service_Pump, false); // 0x5E2CD0; 0x77D710
	}
	return 0;
}

namespace {

// What the narrow sprintf's "%s" (0x7C8EF4) makes of a wide text: its
// bytes up to the first zero byte (for a text in ASCII its first
// character alone), "(null)" for none as the C library writes it.
std::string Wide_Bytes(WideChar const * text)
{
	if (text == nullptr) {
		return "(null)";
	}
	std::string bytes;
	for (WideChar const * c = text;; ++c) {
		char const low = static_cast<char>(*c & 0xFF);
		if (low == 0) {
			break;
		}
		bytes += low;
		char const high = static_cast<char>((*c >> 8) & 0xFF);
		if (high == 0) {
			break;
		}
		bytes += high;
	}
	return bytes;
}

// KickedChannelName for `name` (OnUserKick's start, inline there).
void Name_Kicked_Channel(char const * name)
{
	char * const out = WOL::KickedChannelName; // 0xB785C0
	std::memset(out, 0, sizeof(WOL::KickedChannelName)); // 0x10 words
	// The sprintf calls (0x7C8EF4) are unbounded (quirk kept).
	// FIX WOLKickedNameBound: the executable's sprintf writes a longer
	// name past KickedChannelName's 64 bytes; this cuts it at 63.
	std::size_t const size = sizeof(WOL::KickedChannelName);
	if (Game_strnicmp(name, "Lob_41_", 7) != 0) { // 0x7CD680; 0x84A214
		if constexpr (Fixes::Enabled) {
			std::snprintf(out, size, "%s", name); // 0x832904
		} else {
			std::sprintf(out, "%s", name);
		}
		return;
	}
	int const number = std::atoi(name + 7); // 0x7C9B72
	int const lobby = number / 8; // C division, toward zero
	int const index = number % 8; // C remainder, negative for a negative number
	// A negative number reads a word before LobbyNames (quirk kept: the
	// remainder is negative there).
	if constexpr (Fixes::Enabled) {
		// FIX WOLKickedLobbyNegative: the executable formats the word before
		// LobbyNames (0xB73E1C) for a negative lobby number, data C++
		// cannot reproduce; this leaves the name empty.
		if (index < 0) {
			return;
		}
	}
	// Quirk kept: the lobby's wide name goes through the narrow "%s".
	std::string const shown = Wide_Bytes(WOL::LobbyNames[index]); // 0xB73E1C
	if (lobby == 0) {
		if constexpr (Fixes::Enabled) {
			std::snprintf(out, size, "%s", shown.c_str());
		} else {
			std::sprintf(out, "%s", shown.c_str());
		}
	} else {
		if constexpr (Fixes::Enabled) {
			std::snprintf(out, size, "%s %d", shown.c_str(), lobby + 1); // 0x84B120
		} else {
			std::sprintf(out, "%s %d", shown.c_str(), lobby + 1);
		}
	}
}

} // namespace

// gamemd 0x7AB670 CChatEventSink::OnUserKick(HRESULT, TChannel *, TUser *, TUser *)
long WOL::CChatEventSink::OnUserKick(int res, TChannel * channel, TUser * kicked, TUser * kicker)
{
	if (ChatMuted || res < 0) { // 0xB77DC1
		return 0;
	}
	Name_Kicked_Channel(channel->name); // +0x34
	if ((kicked->flags & 0x8000) != 0) {
		WideWstring text; // 0x7B66C0
		if (Channel.type != 0 && NetShare::IsChannelFull()) { // 0xB76B10; 0x5E95E0
			text = Wonline_Text("TXT_CHANNEL_FULL", 0x22D0); // 0x84AD60; 0x7B6880
		} else {
			WideChar kickedText[0x400] = {}; // 0x200 words
			Format(kickedText, 0x400, Wonline_Text("TXT_YOURE_KICKED", 0x22D4), // 0x84B274
				CharToWideRing(channel->name), CharToWideRing(kicker->name)); // 0x735120 (the kicker's first)
			text = kickedText;
		}
		if (Channel.type == 0) {
			NetShare::Message_Box(text.PeekBuffer(), 0, &Service_Pump, false); // 0x7B7100; 0x5E2CD0; 0x77D710
			++LobbyNumber; // 0xB77DD4
		} else if (void * const lobby = UI::FindDialog(0x113)) { // 0x775940
			NetShare::List_Add_Text(ChatColor, text.PeekBuffer(), Platform::Get_Dialog_Item(lobby, 0x53F)); // 0x7E14A8; 0x5E2820
		}
	} else if (!NetShare::AreRowsFull()) { // 0x5E9510
		NetShare::Print_To_Chat_Output(ChatColor, Wonline_Text("TXT_USER_KICKED", 0x22EC), // 0x84B264; 0x5E2700
			CharToWideRing(kicked->name), CharToWideRing(channel->name), CharToWideRing(kicker->name));
	}
	User_Left(kicked);            // 0x785740
	Refresh_Lobby_Lists(0, false); // 0x783C80
	Refresh_Channel_List();       // 0x781480
	return 0;
}

// gamemd 0x7A8ED0 CChatEventSink::OnPublicUnicodeMessage(HRESULT, TChannel *, TUser *, wchar_t *)
long WOL::CChatEventSink::OnPublicUnicodeMessage(int res, TChannel *, TUser * User, WideChar * message)
{
	Wide_Message(res, User, message, 0xF0F0, W(u"[%hs] : %s")); // 0x7EEF2C; 0x84AFB0
	return 0;
}

// gamemd 0x7A9110 CChatEventSink::OnPrivateUnicodeMessage(HRESULT, TUser *, wchar_t *)
long WOL::CChatEventSink::OnPrivateUnicodeMessage(int res, TUser * User, WideChar * message)
{
	Wide_Message(res, User, message, 0xFF8080, W(u"%hs : %s")); // 0x7EEF30; 0x84AFC8
	return 0;
}

// gamemd 0x7AB0A0 CChatEventSink::OnPrivateUnicodeAction(HRESULT, TUser *, wchar_t *)
long WOL::CChatEventSink::OnPrivateUnicodeAction(int res, TUser * User, WideChar * action)
{
	Wide_Action(res, User, action, 0xFF00FF); // 0x7EEF34
	return 0;
}

// gamemd 0x7AB260 CChatEventSink::OnPublicUnicodeAction(HRESULT, TChannel *, TUser *, wchar_t *)
long WOL::CChatEventSink::OnPublicUnicodeAction(int res, TChannel *, TUser * User, WideChar * action)
{
	Wide_Action(res, User, action, 0x3050FF); // 0x7EEF38
	return 0;
}

// gamemd 0x7AB340 CChatEventSink::OnUserIP(HRESULT, TUser *)
long WOL::CChatEventSink::OnUserIP(int, TUser *)
{
	return 0;
}

// gamemd 0x7A9800 CChatEventSink::OnPageSend(HRESULT)
long WOL::CChatEventSink::OnPageSend(int res)
{
	if (res == 0) {
		NetShare::Print_To_Chat_Output_5B5(ChatColor, Wonline_Text("TXT_PAGESENT", 0x1FFD)); // 0x5E2790
		return 0;
	}
	WideChar const * reason = nullptr;
	if (res == 0x40134) {
		reason = Wonline_Text("TXT_PAGEDISABLED", 0x2001);
	} else if (res == 0x40133) {
		reason = Wonline_Text("TXT_PAGEUSERGONE", 0x2003);
	} else {
		reason = Wonline_Text("TXT_PAGEFAILED", 0x2005);
	}
	WideChar text[0x80] = {};
	Format(text, 0x80, reason); // the text as the format, no arguments
	void * const top = UI::GetTopDialog(); // 0x775B10
	if (top != nullptr) {
		if (Platform::Get_Dialog_Item(top, 0x53F) != nullptr) { // GetDlgItem 0x7E14A8
			NetShare::Print_To_Chat_Output(ChatColor, text);
			return 0;
		}
		if (Platform::Get_Dialog_Item(top, 0x5B5) != nullptr) {
			NetShare::Print_To_Chat_Output_5B5(ChatColor, text);
			return 0;
		}
	}
	if (SessionClass::Instance.IsInGameFrameActive()) { // 0x69BBE0
		Chat_List_Message(text); // AddMessage 0x5D3BA0
	}
	return 0;
}

// gamemd 0x7AB3C0 CChatEventSink::OnChannelBan(HRESULT, LPSTR, int)
long WOL::CChatEventSink::OnChannelBan(int, char * name, int banned)
{
	if (ChatMuted) {
		return 0;
	}
	WideChar const * const who = CharToWideRing(name); // 0x735120
	if (banned != 0) {
		NetShare::Print_To_Chat_Output(ChatColor, Wonline_Text("TXT_CHAN_BAN", 0x2276), who);
	} else {
		NetShare::Print_To_Chat_Output(ChatColor, Wonline_Text("TXT_CHAN_UNBAN", 0x2279), who);
	}
	return 0;
}

// gamemd 0x7AC4A0 CChatEventSink::OnBuddyAdd(HRESULT, TUser *)
long WOL::CChatEventSink::OnBuddyAdd(int, TUser *)
{
	return 0;
}

// gamemd 0x7AC4B0 CChatEventSink::OnBuddyDelete(HRESULT, TUser *)
long WOL::CChatEventSink::OnBuddyDelete(int, TUser *)
{
	return 0;
}

// gamemd 0x7AC4C0 CChatEventSink::OnServerTime(HRESULT, long)
long WOL::CChatEventSink::OnServerTime(int, int)
{
	return 0;
}

// gamemd 0x7AC4D0 CChatEventSink::OnInsiderStatus(HRESULT, TUser *)
long WOL::CChatEventSink::OnInsiderStatus(int, TUser *)
{
	return 0;
}

// gamemd 0x7AC4E0 CChatEventSink::OnSetLocalIP(HRESULT, LPSTR)
long WOL::CChatEventSink::OnSetLocalIP(int, char *)
{
	return 0;
}

WOL::ChatEventSinkObject::ChatEventSinkObject()
{
	++SinkModuleLocks; // InterlockedIncrement of 0xB7649C, in 0x785370
}

// gamemd 0x7AC700 ATL::CComObject<CChatEventSink>::QueryInterface(IID const &, void * *)
long OPENYR_SYSTEM_CALL WOL::ChatEventSinkObject::QueryInterface(ClassID const & interfaceId, void ** out)
{
	return Query(this, IID_IChatEvent, interfaceId, out); // the map at 0x7F7698
}

// gamemd 0x7AC690 ATL::CComObject<CChatEventSink>::AddRef()
unsigned long OPENYR_SYSTEM_CALL WOL::ChatEventSinkObject::AddRef()
{
	return static_cast<unsigned long>(++RefCount); // InterlockedIncrement 0x7E11C8
}

// gamemd 0x7AC6B0 ATL::CComObject<CChatEventSink>::Release()
unsigned long OPENYR_SYSTEM_CALL WOL::ChatEventSinkObject::Release()
{
	return Drop(this); // InterlockedDecrement 0x7E11CC
}

// ---- the net-util sink ---------------------------------------------------

// gamemd 0x7A2FC0 CNetUtilEventSink::CNetUtilEventSink()
WOL::CNetUtilEventSink::CNetUtilEventSink() :
	RefCount(0)
{
	// InitializeCriticalSection of Lock: left out.
}

// gamemd 0x7A40F0 CNetUtilEventSink::OnPing(HRESULT, int, unsigned long, int)
long WOL::CNetUtilEventSink::OnPing(int res, int time, unsigned, int)
{
	if (ChatMuted && PingsAsked != 0) { // 0xB77DC1, 0xB77780
		if (res == 0 && time >= 0 && time < 1000) {
			++PingsAnswered; // 0xB77CE0
		}
		return 0;
	}
	int const mode = SessionClass::Instance.unknown_0C; // 0xA8B244
	if (mode == 3 || mode == 1 || mode == 2) {
		Debug::Log("Received Ping\n"); // 0x84AAD8
		++PendingPingsAnswered; // 0xB736F4
		if (PendingPingsAnswered >= PendingPings.Count) { // 0xB76970
			if (MatchState == 4 || MatchState == 5) { // 0xB73A20
				Send_Ping_List(); // 0x7A1330
			}
			Request_Match_Pings(); // 0x7A1060
		}
		return 0;
	}
	if (Channel.type != 0) { // 0xB76B10
		Refresh_Lobby_Lists(0, false); // 0x783C80
	}
	return 0;
}

// gamemd 0x7A30D0 CNetUtilEventSink::OnGameresSent(HRESULT)
long WOL::CNetUtilEventSink::OnGameresSent(int res)
{
	Debug::Log("OnGameresSent  %d\n", res); // 0x4068E0; 0x84A9E0
	if (res == 0) {
		Game::Drop_First_Results(); // 0x6C6D00
	}
	Game::Send_First_Results(); // 0x6C6DE0
	return 0;
}

// gamemd 0x7A4070 CNetUtilEventSink::OnAgeCheck(HRESULT, int, int)
long WOL::CNetUtilEventSink::OnAgeCheck(int res, int years, int consent)
{
	Debug::Log("OnAgeCheck\n"); // 0x84AACC
	AgeCheckResult = res; // 0xB77DF4
	if (res == 0) {
		AgeCheckYears = years;     // 0xB77E60
		AgeCheckConsent = consent; // 0xB77E64
	}
	void * const wait = UI::FindDialog(0xC4); // 0x775940
	if (wait != nullptr) {
		AwaitedAnswers &= ~0x100u; // 0xB77DC8
		if (AwaitedAnswers == 0) {
			UI::CloseDialog(wait, 0); // 0x7757E0
		}
	}
	void * const field = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x540); // 0x775B10; GetDlgItem 0x7E14A8
	if (field != nullptr) {
		Platform::Set_Focus(field); // 0x7E13CC
	}
	return 0;
}

WOL::NetUtilEventSinkObject::NetUtilEventSinkObject()
{
	++SinkModuleLocks; // in 0x785370
}

// gamemd 0x7AC870 ATL::CComObject<CNetUtilEventSink>::QueryInterface(IID const &, void * *)
long OPENYR_SYSTEM_CALL WOL::NetUtilEventSinkObject::QueryInterface(ClassID const & interfaceId, void ** out)
{
	return Query(this, IID_INetUtilEvent, interfaceId, out); // the map at 0x7F7650
}

// gamemd 0x7AC800 ATL::CComObject<CNetUtilEventSink>::AddRef()
unsigned long OPENYR_SYSTEM_CALL WOL::NetUtilEventSinkObject::AddRef()
{
	return static_cast<unsigned long>(++RefCount);
}

// gamemd 0x7AC820 ATL::CComObject<CNetUtilEventSink>::Release()
unsigned long OPENYR_SYSTEM_CALL WOL::NetUtilEventSinkObject::Release()
{
	return Drop(this);
}

// ---- the download sink ---------------------------------------------------

// gamemd 0x7AD410 ATL::CComObject<CDownloadEventSink>::CComObject<CDownloadEventSink>()
WOL::DownloadEventSinkObject::DownloadEventSinkObject() :
	RefCount(0)
{
	// InitializeCriticalSection of Lock: left out.
	++SinkModuleLocks; // InterlockedIncrement 0xB7649C
}

// gamemd 0x7AD690 ATL::CComObject<CDownloadEventSink>::QueryInterface(IID const &, void * *)
long OPENYR_SYSTEM_CALL WOL::DownloadEventSinkObject::QueryInterface(ClassID const & interfaceId, void ** out)
{
	return Query(this, IID_IDownloadEvent, interfaceId, out); // the map at 0x7F7638
}

// gamemd 0x7AD620 ATL::CComObject<CDownloadEventSink>::AddRef()
unsigned long OPENYR_SYSTEM_CALL WOL::DownloadEventSinkObject::AddRef()
{
	return static_cast<unsigned long>(++RefCount);
}

// gamemd 0x7AD640 ATL::CComObject<CDownloadEventSink>::Release()
unsigned long OPENYR_SYSTEM_CALL WOL::DownloadEventSinkObject::Release()
{
	return Drop(this);
}

// gamemd 0x7AD440 CDownloadEventSink::OnEnd()
long WOL::DownloadEventSinkObject::OnEnd()
{
	Platform::Send_Message(UI::GetTopDialog(), 0x5F4, 0, 0); // SendMessageA 0x7E14A4
	return 0;
}

// gamemd 0x7AD460 CDownloadEventSink::OnError(int)
long WOL::DownloadEventSinkObject::OnError(int error)
{
	Platform::Send_Message(UI::GetTopDialog(), 0x5F5, 0, error);
	return 0;
}

// gamemd 0x7AD480 CDownloadEventSink::OnProgressUpdate(int, int, int, int)
long WOL::DownloadEventSinkObject::OnProgressUpdate(int bytesread, int totalsize, int, int timeleft)
{
	WideChar text[200] = {};
	// bytesread * 100 / totalsize, unsigned (div 0x7AD4AA: a total of 0 is
	// a divide fault, quirk kept).
	unsigned const total = static_cast<unsigned>(totalsize);
	unsigned percent = 0;
	if constexpr (Fixes::Enabled) {
		// FIX WOLProgressZeroTotal: the executable divides by a total of 0
		// (an integer divide fault); this sets 0.
		percent = total != 0 ? static_cast<unsigned>(bytesread) * 100u / total : 0u;
	} else {
		percent = static_cast<unsigned>(bytesread) * 100u / total;
	}
	Platform::Send_Dialog_Item_Message(UI::GetTopDialog(), 0x5C6, 0x402, percent, 0); // SendDlgItemMessageA 0x7E1490; PBM_SETPOS
	if (timeleft > 0) {
		Format(text, 200, Wonline_Text("TXT_BYTES_W_TIME", 0x142F), bytesread, totalsize, timeleft);
	} else {
		Format(text, 200, Wonline_Text("TXT_BYTES_WO_TIME", 0x1434), bytesread, totalsize);
	}
	if (static_cast<int>(std::time(nullptr)) != LastProgressTime) { // 0x7CA67F; 0xB77EA8
		Tell_Control(0x5C8, 0x4B2, reinterpret_cast<std::intptr_t>(text));
		LastProgressTime = static_cast<int>(std::time(nullptr));
	}
	return 0;
}

// gamemd 0x7AD610 CDownloadEventSink::OnQueryResume()
long WOL::DownloadEventSinkObject::OnQueryResume()
{
	return 0;
}

// gamemd 0x7AD580 CDownloadEventSink::OnStatusUpdate(int)
long WOL::DownloadEventSinkObject::OnStatusUpdate(int status)
{
	WideChar text[200] = {};
	if (status == 2) {
		Format(text, 200, Wonline_Text("TXT_CONNECTING", 0x1447));
	} else if (status == 4) {
		Format(text, 200, Wonline_Text("TXT_FINDING_PATCH", 0x144B));
	}
	Tell_Control(0x5C8, 0x4B2, reinterpret_cast<std::intptr_t>(text));
	return 0;
}

// ---- the dictionaries' slots ---------------------------------------------

namespace {

// The session's handle as a key: copied (strcpy inline) into 64
// characters, set into a Wstring and lower-cased.
Wstring HandleKey()
{
	char name[64];
	std::strcpy(name, SessionClass::Instance.Handle); // 0xA8B380 (+0x148), 20 characters
	Wstring key; // 0x7B4620
	key.Set(name); // 0x7B5A40
	key.ToLower(); // 0x7B5B30
	return key;
}

// `value` kept under `key`: an earlier entry removed (the bucket walked
// for it first, then the template's Remove inline: the shrink test and
// Shrink_Table), then a new node (operator new 0xC bytes) inserted at the
// head of its bucket and the table grown (the Expand copy) past the
// threshold.
template<class V>
void Keep(Dictionary<Wstring, V> & table, Wstring const & key, V const & value)
{
	if (table.Find(key) != nullptr) {
		V removed{};
		table.Remove(key, &removed);
	}
	table.Insert(key, value);
}

} // namespace

// gamemd 0x7ABAF0 CChatEventSink::OnSetLocale(HRESULT, Locale)
long WOL::CChatEventSink::OnSetLocale(int res, int newlocale)
{
	(void)res; // not read
	Keep(Locales, HandleKey(), newlocale); // 0xB76530
	return 0;
}

// gamemd 0x7ABFA0 CChatEventSink::OnSetTeam(HRESULT, int)
long WOL::CChatEventSink::OnSetTeam(int res, int newteam)
{
	if (res != 0) {
		Debug::Log("OnSetTeam FAILED: %d\n", newteam); // 0x84B2E4; quirk kept: the team
		return 0;
	}
	SessionClass::Instance.idxSide = newteam; // 0xA8B3AC (+0x174)
	Keep(Teams, HandleKey(), newteam); // 0xB76680
	return 0;
}

// gamemd 0x7A3B30 CNetUtilEventSink::OnHighscore(HRESULT, THighscore *, int, int, int)
long WOL::CNetUtilEventSink::OnHighscore(int res, THighscore * list, int totalCount, int timeStamp, int keyRung)
{
	(void)totalCount;
	(void)timeStamp;
	(void)keyRung;
	if (res != 0) {
		Debug::Log("There was a problem with getting a high score.\n"); // 0x84AA08
		return 0;
	}
	Wstring key(""); // 0x7B4630 with 0x889F64
	for (THighscore const * record = list; record != nullptr; record = record->next) { // +0x18
		key.Set(record->login_name); // +0x1C
		key.ToLower();
		Debug::Log("Hey, I just got %s's high score, which happens to be %d. Guess what, his all-time highest rank is %d\n",
			key.PeekBuffer(), record->points, record->rank); // 0x84AA38; +0x0C, +0x10
		Keep(Highscores, key, *record); // 0xB76640; the 0x44 bytes copied (rep movsd, 0x11 words)
	}
	return 0;
}
