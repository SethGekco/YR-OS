#include "session/wol.h"

#include "messagelist/messagelistclass.h"
#include "session/netsharechat.h"
#include "platform/wcsicmp.h"
#include "platform/window.h"
#include "platform/wprintf.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "runtime/fpu.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "ui/gadgetclass.h"
#include "ui/netshare.h"
#include "ui/ui.h"

#include <cstdarg>
#include <cstddef>
#include <cstring>
#include <vector>

static_assert(sizeof(void *) != 4 || sizeof(WOL::TUser) == 0x6C, "TUser is 0x6C bytes");

unsigned WOL::GameFlags = 0; // 0xB76B30
int WOL::GameTournament = 0; // 0xB76B24
int WOL::Tournament = 0;     // 0xB779C4
char WOL::LastPagerName[64] = {}; // 0xB77E30
char WOL::FindName[64] = {};      // 0xB76E28
char WOL::ManglerHosts[64][128] = {}; // 0xB73E44
int WOL::ManglerPorts[64] = {};       // 0xB76338
WOL::IChat * WOL::Chat = nullptr;       // 0xAC116C
WOL::INetUtil * WOL::NetUtil = nullptr; // 0xAC1170
bool WOL::PumpHeld = false;             // 0xB77DC2
int WOL::ChatHeld = 0;                  // 0xB77DCC
int WOL::PingsAsked = 0;                // 0xB77780
int WOL::PingsAnswered = 0;             // 0xB77CE0
unsigned WOL::WOLGameID = 0;            // 0xB779D4
int WOL::PlanetWestwoodStartTime = 0;   // 0xB77788
int WOL::GameStockKeepingUnit = 0;      // 0xB73814
int WOL::ResultsSKU = 0;                // 0xB77D6C
char WOL::PlayerName[16] = {};          // 0xB77830
char WOL::HostName[16] = {};            // 0xB779E0
char WOL::GameresHost[128] = {};        // 0xB77930
int WOL::GameresPort = 0;               // 0xB76184
char WOL::AltGameresHost[128] = {};     // 0xB77CE8
int WOL::AltGameresPort = 0;            // 0xB75F5C
int WOL::LastPumpTime = 0;              // 0x89E9B0
char WOL::Squad1[0x84] = {};            // 0xB77A04
char WOL::Squad2[0x88] = {};            // 0xB76568
// The start-up constructors (wave 20a): 128 buckets and NetShare::HashName
// (0x5E2620) each (their atexit destructors 0x77BE80 and 0x77BAE0 are not
// converted).
// gamemd 0x77BDE0 WOL::Ladders initializer (?)
Dictionary<Wstring, WOL::TLadder> WOL::Ladders(0x80, &NetShare::HashName); // 0xB77D80
// gamemd 0x77BA40 WOL::TournamentLadders initializer (?)
Dictionary<Wstring, WOL::TLadder> WOL::TournamentLadders(0x80, &NetShare::HashName); // 0xB768C0

// gamemd 0x77DA50 WOL::FindLadder(WideChar const *) (?)
WOL::TLadder * WOL::FindLadder(WideChar const * name)
{
	Wstring key(WideToCharRing(name)); // 0x7350C0; 0x7B4630
	key.ToLower(); // 0x7B5B30
	// operator new (0x7C8E17) of 0x6C bytes, zeroed (rep stosd, 0x1B
	// words). The executable answers null (after ~Wstring) when the
	// allocation fails; new throws here instead.
	TLadder * const copy = new TLadder();
	// The bucket walk is inline (count +0x04, hash function +0x18, the
	// mask from +0x0C, next node +0x70); keys compare with Wstring::
	// operator== (0x7B4780).
	Dictionary<Wstring, TLadder> & table = Tournament == 2 ? TournamentLadders : Ladders; // 0xB779C4
	TLadder const * const found = table.Find(key);
	if (found != nullptr) {
		*copy = *found; // rep movsd, 0x1B words
	}
	return copy; // ~Wstring, 0x7B46F0
}

// gamemd 0x77D970 WOL::IsTeamLockedGame() (?)
bool WOL::IsTeamLockedGame()
{
	if (SessionClass::Instance.GameMode != 4) { // 0xA8B238
		return false; // xor al, al (the rest of EAX is left as it was)
	}
	return ((GameFlags >> 8) & 1) != 0;
}

// gamemd 0x77D940 WOL::IsTournamentGame() (?)
bool WOL::IsTournamentGame()
{
	if (SessionClass::Instance.GameMode != 4) { // 0xA8B238
		return false; // xor al, al (the rest of EAX is left as it was)
	}
	return GameTournament != 0 || ((GameFlags >> 8) & 1) != 0; // 0xB76B24; 0xB76B30
}

namespace {

// The file name the commands' string table lookups pass (0x84A430).
char const WonlineSource[] = "D:\\ra2mdpost\\wonline.cpp";

WideChar const * WolText(char const * label, int line)
{
	return StringTable::LoadString(label, nullptr, WonlineSource, line); // 0x734E60
}

// wcslen (0x7CA405).
std::size_t WideLength(WideChar const * text)
{
	std::size_t length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

// wcscpy (0x7CA489) into a stack buffer of `capacity` characters (the
// room the executable's frame gives it); unbounded there.
void WideCopy(WideChar * out, std::size_t capacity, WideChar const * text)
{
	std::size_t i = 0;
	while (i + 1 < capacity && text[i] != 0) {
		out[i] = text[i];
		++i;
	}
	out[i] = 0;
}

// wcsncmp (0x7CB4CC): the first `count` units compared.
int WideCompareN(WideChar const * left, WideChar const * right, std::size_t count)
{
	for (std::size_t i = 0; i < count; ++i) {
		if (left[i] != right[i]) {
			return left[i] < right[i] ? -1 : 1;
		}
		if (left[i] == 0) {
			return 0;
		}
	}
	return 0;
}

// _wcsnicmp (0x7DDE80): as WideCompareN, ASCII letters folded (the
// runtime's fast path).
int WideCompareNoCaseN(WideChar const * left, WideChar const * right, std::size_t count)
{
	for (std::size_t i = 0; i < count; ++i) {
		int a = left[i];
		int b = right[i];
		if (a >= 'A' && a <= 'Z') {
			a += 'a' - 'A';
		}
		if (b >= 'A' && b <= 'Z') {
			b += 'a' - 'A';
		}
		if (a != b) {
			return a - b;
		}
		if (a == 0) {
			return 0;
		}
	}
	return 0;
}

// wcsncmp(text, L" ", 1) == 0 (0x7CB4CC with 0x82083C).
bool AtSpace(WideChar const * text)
{
	return *text == u' ';
}

// The spaces at `p` stepped over.
template<typename Char>
Char * SkipSpaces(Char * p)
{
	while (*p != 0 && AtSpace(p)) {
		++p;
	}
	return p;
}

// strcpy into the player's name (+0x24, 10 bytes): a longer name runs on
// into squadname as in the executable; bounded here by the record's end.
void SetUserName(WOL::TUser & user, char const * name)
{
	unsigned char * const out = reinterpret_cast<unsigned char *>(&user) + offsetof(WOL::TUser, name);
	std::size_t const room = sizeof(WOL::TUser) - offsetof(WOL::TUser, name);
	std::size_t i = 0;
	while (i + 1 < room && name[i] != 0) {
		out[i] = static_cast<unsigned char>(name[i]);
		++i;
	}
	out[i] = 0;
}

// strcpy into a narrow global of 64 bytes (unbounded there).
void SetNarrow(char (&out)[64], char const * text)
{
	std::size_t i = 0;
	while (i + 1 < sizeof(out) && text[i] != 0) {
		out[i] = text[i];
		++i;
	}
	out[i] = 0;
}

// A chat line's time on the list: the rules' MessageDelay minutes in
// frames (x 900, 0x7E27F8), chopped (_ftol 0x7C5F00).
int ChatTimeout()
{
	return FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0)); // +0x14C0
}

// A line of the online code on the message list: no name, colour 0, the
// gadgets' colour scheme (0x4E12D0), style 0x16 (0x5D3BA0).
void ListMessage(WideChar const * text)
{
	int const scheme = GadgetClass::GetColorScheme();
	MessageListClass::Instance.AddMessage(nullptr, 0, text, scheme, 0x16, ChatTimeout(), false);
}

// The chat output lines and the message list told `text` (the online and
// reply commands' "nobody" branch): the top dialog's control 0x53F, then
// its control 0x5B5, colour -1 (0x7EEF28) each, the text as the format;
// the message list only with the in-game frame up.
void TellNobody(WideChar const * text)
{
	void * const top = UI::GetTopDialog(); // 0x775B10
	if (top != nullptr) {
		if (Platform::Get_Dialog_Item(top, 0x53F) != nullptr) { // GetDlgItem 0x7E14A8
			NetShare::Print_To_Chat_Output(-1, text); // 0x5E2700 (the text is the format: a % in it formats)
		}
		if (Platform::Get_Dialog_Item(top, 0x5B5) != nullptr) {
			NetShare::Print_To_Chat_Output_5B5(-1, text); // 0x5E2790
		}
	}
	if (SessionClass::Instance.IsInGameFrameActive()) { // 0x69BBE0
		ListMessage(text);
	}
}

// swprintf (0x7CA564) into `capacity` characters (unbounded there).
void WideFormat(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

// Whether an observer (SessionClass MultiplayerObserver, +0x300) would
// name one of the game's nodes: `name` against each node's name
// (_wcsicmp 0x7DD0F8, the node's name at its start).
bool ObserverNamesNode(WideChar const * name)
{
	if (SessionClass::Instance.MultiplayerObserver == 0) { // 0xA8B538
		return false;
	}
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
		if (Platform_Wcsicmp(NodeNameType::Array.Items[i]->Name, name) == 0) { // 0xA8DA78
			return true;
		}
	}
	return false;
}

} // namespace

// gamemd 0x78A470 WOL::Online_Command(wchar_t const *) (?)
int WOL::Online_Command(WideChar const * text)
{
	WideChar command[64] = {}; // the frame's 0x80 bytes
	WideCopy(command, 64, WolText("TXT_ONLINE_COMMAND", 0x2E58)); // 0x84B8F8
	std::size_t const length = WideLength(command);
	if (WideCompareN(text, command, length) != 0) {
		return 0;
	}
	WideChar const * p = text + length;
	// The spaces (wcsncmp with L" "): the loop does not stop at the
	// terminator itself, which is no space.
	while (AtSpace(p)) {
		++p;
	}
	WideChar name[16] = {};
	int n = 0;
	while (*p != 0 && !AtSpace(p) && n < 10) {
		name[n++] = *p++;
	}
	name[n] = 0;
	if (WideLength(name) == 0) {
		WideChar message[252] = {}; // the frame's 0x1F8 bytes
		WideFormat(message, 252, WolText("TXT_NO_NAME", 0x2E6C)); // 0x84B8EC; the text is the format
		TellNobody(message);
		return 1;
	}
	// The record is the frame's, not cleared there (only the name is
	// written); cleared here.
	TUser user;
	SetUserName(user, WideToCharRing(name)); // 0x7350C0
	SetNarrow(FindName, WideToCharRing(name)); // 0xB76E28
	Chat->RequestFind(&user); // 0xAC116C; slot 24 (+0x60)
	return 1;
}

// gamemd 0x78A6B0 WOL::Page_Command(wchar_t const *) (?)
int WOL::Page_Command(WideChar const * text)
{
	WideChar command[122] = {}; // the frame's 0xF4 bytes
	WideCopy(command, 122, WolText("TXT_PAGE_COMMAND", 0x2E8E)); // 0x82A13C
	std::size_t const length = WideLength(command);
	if (WideCompareNoCaseN(text, command, length) != 0) {
		return 0;
	}
	// A copy to work on (operator new 0x7C8E17 of the text's length and
	// terminator, wcsncpy 0x7CA422): 0 when it cannot be made there;
	// operator new throws here instead.
	std::vector<WideChar> copy(text, text + WideLength(text) + 1);
	WideChar * p = SkipSpaces(copy.data() + length);
	// The name: up to the next space, at most 11 characters (the count is
	// checked after each one).
	WideChar name[16] = {};
	int n = 0;
	while (*p != 0 && !AtSpace(p) && n <= 10) {
		name[n++] = *p++;
	}
	name[n] = 0;
	p = SkipSpaces(p);
	int result = 1;
	if (n > 10 || n == 0) {
		result = 1; // too long, or none: nothing sent
	} else if (ObserverNamesNode(name)) {
		ListMessage(WolText("TXT_OBSERVER_CANT_PAGE", 0x2ECA)); // 0x84B90C
		result = 2;
	} else {
		if (WideLength(p) > 0) {
			TUser user; // not cleared there
			SetUserName(user, WideToCharRing(name)); // 0x7350C0
			Chat->RequestUnicodePage(&user, p); // slot 62 (+0xF8)
		}
		result = 1;
	}
	return result; // the copy freed (0x7C8B3D)
}

// gamemd 0x78A8F0 WOL::Reply_Command(wchar_t const *) (?)
int WOL::Reply_Command(WideChar const * text)
{
	WideChar longCommand[128] = {}; // the frame's 0x100 bytes
	WideCopy(longCommand, 128, WolText("TXT_REPLY_COMMAND", 0x2EDE)); // 0x82A0D4
	WideChar shortCommand[128] = {};
	WideCopy(shortCommand, 128, WolText("TXT_REPLY_COMMAND_SHORT", 0x2EDF)); // 0x82A0BC
	if (WideCompareNoCaseN(text, longCommand, WideLength(longCommand)) != 0
		&& WideCompareN(text, shortCommand, WideLength(shortCommand)) != 0) {
		return 0;
	}
	// The copy (operator new, wcsncpy): 0 when it cannot be made there.
	std::vector<WideChar> copy(text, text + WideLength(text) + 1);
	// Quirk kept: the long command's length only when the text starts with
	// it case sensitively.
	std::size_t const skip = WideCompareN(text, longCommand, WideLength(longCommand)) == 0
		? WideLength(longCommand) : WideLength(shortCommand);
	WideChar * const p = SkipSpaces(copy.data() + skip);
	int result = 1;
	if (ObserverNamesNode(CharToWideRing(LastPagerName))) { // 0x735120; 0xB77E30
		ListMessage(WolText("TXT_OBSERVER_CANT_PAGE", 0x2F2A)); // 0x84B90C
		result = 2;
	} else if (LastPagerName[0] == 0) {
		WideChar message[122] = {}; // the frame's 0xF4 bytes
		WideCopy(message, 122, WolText("TXT_NO_ONE_WHOM_TO_REPLY", 0x2F12)); // 0x84B924
		TellNobody(message);
		result = 2;
	} else {
		if (WideLength(p) > 0) {
			TUser user; // not cleared there
			SetUserName(user, LastPagerName);
			Chat->RequestUnicodePage(&user, p); // slot 62 (+0xF8)
		}
		result = 1;
	}
	return result; // the copy freed (0x7C8B3D)
}

WideChar const * WOL::Wonline_Text(char const * label, int line)
{
	return WolText(label, line);
}

void WOL::Chat_List_Message(WideChar const * text)
{
	ListMessage(text);
}

// pending 0x77F900 WOL::Pump() (?)
bool WOL::Pump()
{
	return Pending::Call<bool>(0x77F900);
}
