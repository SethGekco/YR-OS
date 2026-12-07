#include "session/wol.h"

#include "game/buildinfo.h"
#include "game/game.h"
#include "game/initialvalues.h"
#include "messagelist/messagelistclass.h"
#include "platform/com.h"
#include "platform/registry.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "session/netsharequery.h"
#include "ui/inputmanagerclass.h"
#include "ui/titlepicture.h"
#include "wol/gamestart.h"
#include "wol/lists.h"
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
#include <cstdio>
#include <cstring>
#include <ctime>
#include <memory>
#include <new>

static_assert(sizeof(void *) != 4 || sizeof(WOL::TUser) == 0x6C, "TUser is 0x6C bytes");
static_assert(sizeof(void *) != 4 || sizeof(WOL::TChannel) == 0x10C, "TChannel is 0x10C bytes");
static_assert(sizeof(WOL::GameSeat) == 0x94, "GameSeat is 0x94 bytes");

WOL::TChannel WOL::Channel;                         // 0xB76B10
unsigned & WOL::GameFlags = WOL::Channel.reserved;    // 0xB76B30
int & WOL::GameTournament = WOL::Channel.tournament;  // 0xB76B24
WOL::GameSeat WOL::GameSeats[16];                     // 0xB76E40
WOL::IDownload * WOL::Download = nullptr;             // 0xAC1174
int WOL::MatchState = 0;                              // 0xB73A20
int WOL::MatchStateTime = 0;                          // 0xB77A88
int WOL::MatchTimeout = 0;                            // 0xB77D70
int WOL::MatchResult = 0;                             // 0xB77E14
void * WOL::Events[18] = {};                          // 0xB73684
int WOL::NextWDTStateTime = 0;                        // 0xB7646C
int WOL::HostingGame = 0;                             // 0xB77E4C
int WOL::LastExInfoTime = 0;                          // 0xB77E6C
int WOL::LastPingTime = 0;                            // 0xB77E70
int WOL::GamePhase = 0;                               // 0xB77E28
bool WOL::StartRequested = false;                     // 0xB77E27
bool WOL::StartingGame = false;                       // 0xB77E26
bool WOL::GameStartSent = false;                      // 0xB77DEC
unsigned WOL::RulesCRC = 0;                           // 0xB77E00
unsigned WOL::ArtCRC = 0;                             // 0xB77E04
unsigned WOL::AICRC = 0;                              // 0xB77E08
int WOL::PlayerSquadID = 0;                           // 0xB77DE4
char WOL::WDTHost[0x80] = {};                         // 0xB73B34
int WOL::WDTPort = 0;                                 // 0xB76B0C
unsigned WOL::SKUByte = 0;                            // 0xB77E50
int WOL::PingTimes[8] = {};                           // 0xB7790C
bool WOL::PreviewDownloading = false;                 // 0xB77E2C
int WOL::ConnectResults[8] = {};                      // 0xB73BB4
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
// (0x5E2620) each; their atexit destructors (0x77BE80, 0x77BAE0) are
// ~Dictionary, marked on the definitions (wave 26).
// gamemd 0x77BDE0 WOL::Ladders initializer (?)
// gamemd 0x77BE80 WOL::Ladders exit routine (?)
Dictionary<Wstring, WOL::TLadder> WOL::Ladders(0x80, &NetShare::HashName); // 0xB77D80
// gamemd 0x77BA40 WOL::TournamentLadders initializer (?)
// gamemd 0x77BAE0 WOL::TournamentLadders exit routine (?)
Dictionary<Wstring, WOL::TLadder> WOL::TournamentLadders(0x80, &NetShare::HashName); // 0xB768C0

// gamemd 0x77DA50 WOL::FindLadder(WideChar const *) (?)
WOL::TLadder * WOL::FindLadder(WideChar const * name)
{
	Wstring key(WideToCharRing(name)); // 0x7350C0; 0x7B4630
	key.ToLower(); // 0x7B5B30
	// operator new (0x7C8E17) of 0x6C bytes, zeroed (rep stosd, 0x1B
	// words); null (after ~Wstring) when the allocation fails.
	TLadder * const copy = new (std::nothrow) TLadder();
	if (copy == nullptr) {
		return nullptr;
	}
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

// gamemd 0x77D910 WOL::IsTournamentChannel(TChannel const *) (?)
bool WOL::IsTournamentChannel(TChannel const * channel)
{
	if (SessionClass::Instance.GameMode != 4) { // 0xA8B238
		return false; // xor al, al (the rest of EAX is left as it was)
	}
	return channel->tournament != 0 || ((channel->reserved >> 8) & 1) != 0; // +0x14; +0x20
}

// gamemd 0x77D990 WOL::IsTeamLockedChannel(TChannel const *) (?)
bool WOL::IsTeamLockedChannel(TChannel const * channel)
{
	if (SessionClass::Instance.GameMode != 4) { // 0xA8B238
		return false; // xor al, al
	}
	return ((channel->reserved >> 8) & 1) != 0; // +0x20
}

// gamemd 0x77D9B0 WOL::IsMatchChannel(TChannel const *) (?)
bool WOL::IsMatchChannel(TChannel const * channel)
{
	if (SessionClass::Instance.GameMode != 4) { // 0xA8B238
		return false; // xor al, al
	}
	return ((channel->reserved >> 11) & 1) != 0; // +0x20, 0x800
}

// gamemd 0x77D9D0 WOL::IsTourChannel(TChannel const *) (?)
bool WOL::IsTourChannel(TChannel const * channel)
{
	if (SessionClass::Instance.GameMode != 4) { // 0xA8B238
		return false; // xor al, al
	}
	return ((channel->reserved >> 12) & 1) != 0; // +0x20, 0x1000
}

// gamemd 0x77E780 WOL::Files_CRC() (?)
unsigned WOL::Files_CRC()
{
	return ArtCRC ^ AICRC ^ RulesCRC; // 0xB77E04, 0xB77E08, 0xB77E00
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
	// terminator, wcsncpy 0x7CA422): 0 when it cannot be made.
	std::size_t const units = WideLength(text) + 1;
	std::unique_ptr<WideChar[]> const copy(new (std::nothrow) WideChar[units]);
	if (copy == nullptr) {
		return 0;
	}
	std::memcpy(copy.get(), text, units * sizeof(WideChar));
	WideChar * p = SkipSpaces(copy.get() + length);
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
	// The copy (operator new, wcsncpy): 0 when it cannot be made.
	std::size_t const units = WideLength(text) + 1;
	std::unique_ptr<WideChar[]> const copy(new (std::nothrow) WideChar[units]);
	if (copy == nullptr) {
		return 0;
	}
	std::memcpy(copy.get(), text, units * sizeof(WideChar));
	// Quirk kept: the long command's length only when the text starts with
	// it case sensitively.
	std::size_t const skip = WideCompareN(text, longCommand, WideLength(longCommand)) == 0
		? WideLength(longCommand) : WideLength(shortCommand);
	WideChar * const p = SkipSpaces(copy.get() + skip);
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

// The INetUtil slots behind PumpMessages (wave 21w): the library with no
// server to ask (wol.h).
long WOL::INetUtil::GetAvgPing(unsigned long, int *)
{
	return static_cast<long>(0x80004005u); // E_FAIL
}

long WOL::INetUtil::RequestNewNick(char *, char *, char *, char *, int, int)
{
	return static_cast<long>(0x80004005u);
}

long WOL::INetUtil::RequestAgeCheck(int, int, int, char *)
{
	return static_cast<long>(0x80004005u);
}

long WOL::INetUtil::RequestWDTState(char *, int, unsigned char)
{
	return static_cast<long>(0x80004005u);
}

long WOL::INetUtil::RequestLocaleLadderList(char *, int, char *, unsigned long, int, int, int, int)
{
	return static_cast<long>(0x80004005u);
}

long WOL::INetUtil::RequestLocaleLadderSearch(char *, int, char *, unsigned long, int, int, int, int, int, int)
{
	return static_cast<long>(0x80004005u);
}

long WOL::INetUtil::RequestHighscore(char *, int, char *, unsigned long)
{
	return static_cast<long>(0x80004005u);
}

// Not a game function: inet_ntoa (WSOCK32 ordinal 11, the import thunk
// 0x7C8986): the four bytes of the address in memory order, dotted, in
// one static buffer.
char const * WOL::Address_Text(unsigned long address)
{
	static char text[16];
	unsigned const value = static_cast<unsigned>(address);
	std::snprintf(text, sizeof(text), "%u.%u.%u.%u", value & 0xFF, (value >> 8) & 0xFF, (value >> 16) & 0xFF,
		(value >> 24) & 0xFF);
	return text;
}

// gamemd 0x77E7A0 WOL::Build_ExInfo(char *) (?)
void WOL::Build_ExInfo(char * buffer)
{
	// A loop over the channel's users (Channel.currentUsers, 0xB76B1C)
	// reads each seat's Side (0xB76E58) into a local never used: dropped.
	unsigned const check = RulesCRC ^ ArtCRC ^ AICRC; // 0xB77E00, 0xB77E04, 0xB77E08
	// The arguments are evaluated right to left as the executable calls
	// them (0x5E9560, 0x5E9580, 0x5E94D0, 0x777B50).
	int const open = NetShare::NoOpenObserverRow() ? 0 : 1;
	int const taken = static_cast<unsigned char>(NetShare::ObserverRowTaken());
	int const ai = NetShare::CountAIRows();
	int const build = BuildInfo::Number_Value();
	// sprintf (0x7C8EF4) into the caller's 0x50 bytes.
	std::snprintf(buffer, 0x50, "%d,%d,%d,%d,%d,%s", build, static_cast<int>(check), ai, taken, open,
		SessionClass::Instance.ScenarioFilename); // 0x84A540; 0xA8B8E0
}

// gamemd 0x786270 WOL::Get_WDT_State_Silent() (?)
bool WOL::Get_WDT_State_Silent()
{
	// The key name is copied onto the stack first (its length tested: a
	// constant, never empty).
	unsigned sku = 0;
	void * key = nullptr;
	if (Platform::Registry_Open_Key(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\Yuri's Revenge", 0x20019,
			&key) == 0) { // 0x7E100C; 0x8313B0
		unsigned type = 0;
		unsigned size = 4;
		Platform::Registry_Query_Value(key, "SKU", &type, &sku, &size); // 0x7E1008; 0x84A940 (type not checked)
		Platform::Registry_Close_Key(key); // 0x7E1004
	}
	SKUByte = sku & 0xFF; // 0xB77E50
	if (Chat != nullptr) { // 0xAC116C
		Chat->SetProductSKU(sku); // slot +0x8C
	}
	if (NetUtil == nullptr) { // 0xAC1170
		return false;
	}
	Debug::Log("Get_WDT_State_Silent: WDTHost is %s, port is %d\n", WDTHost, WDTPort); // 0x84B3EC; 0xB73B34; 0xB76B0C
	NetUtil->RequestWDTState(WDTHost, WDTPort, 3); // slot +0x2C
	return true;
}

namespace {

// The C runtime's time (0x7CA67F), 32 bits as in the executable.
int Now()
{
	return static_cast<int>(std::time(nullptr));
}

// One of the pump's two query lists served (inline twice): with more than
// 200 names they are all dropped. When the list is due (the last ask
// more than 2 seconds ago with more than 65 waiting, more than 3 with
// more than 10, more than 15 with any; unsigned compares), up to ten names
// come off its back, each into a new zeroed TUser (operator new, 0x6C
// bytes; the name cut at 9 characters in the string's own buffer, then
// strcpy'd) linked in order; the chat object is asked about the chain
// (`ask`, also with none), the chain freed and the time stamped.
void ServeQueries(WOL::List<Wstring> & list, int & lastTime, long (OPENYR_SYSTEM_CALL WOL::IChat::*ask)(WOL::TUser *))
{
	if (list.Count > 200) {
		for (int i = 0; i < list.Count; ++i) {
			list.Items[i].~Wstring(); // 0x7B46F0
		}
		list.Count = 0;
	}
	unsigned const last = static_cast<unsigned>(lastTime);
	bool const due = (last < static_cast<unsigned>(Now() - 2) && list.Count > 0x41)
		|| (last < static_cast<unsigned>(Now() - 3) && list.Count > 10)
		|| (last < static_cast<unsigned>(Now() - 15) && list.Count > 0);
	if (!due) {
		return;
	}
	WOL::TUser * head = nullptr;
	WOL::TUser * tail = nullptr;
	for (int n = 0; n < 10 && list.Count > 0; ++n) {
		// operator new (0x7C8E17) null when it fails, cleared unchecked
		// (rep stosd 0x1B words: through null, a fault).
		auto * const user = static_cast<WOL::TUser *>(::operator new(sizeof(WOL::TUser), std::nothrow));
		if constexpr (Fixes::Enabled) {
			// FIX WolQueryUserNoMemory: the executable clears and fills a
			// query record operator new could not make (null: a fault);
			// this asks about the records made so far.
			if (user == nullptr) {
				break;
			}
		}
		*user = WOL::TUser{};
		Wstring name; // 0x7B4620
		int const index = list.Count - 1;
		if (index >= 0 && index < list.Count) {
			name = list.Items[index]; // 0x7B4940
			list.Remove(index); // 0x7ACD60 (inline for the locale list)
		}
		char * const text = name.PeekBuffer(); // 0x7B5400
		if (std::strlen(text) > 9) {
			text[9] = 0;
		}
		std::strcpy(user->name, text); // +0x24 (10 bytes: room for the cut name)
		if (tail == nullptr) {
			head = user;
		} else {
			tail->next = user; // +0x20
		}
		tail = user;
	} // ~Wstring 0x7B46F0
	if (WOL::Chat != nullptr) { // 0xAC116C
		(WOL::Chat->*ask)(head);
	}
	while (head != nullptr) {
		WOL::TUser * const next = head->next;
		delete head; // 0x7C8B3D
		head = next;
	}
	lastTime = Now();
}

} // namespace

// gamemd 0x77F900 WOL::Pump() (?)
bool WOL::Pump()
{
	Refresh_Dialog_Frame(false); // 0x532100
	++MessagePumpCount; // 0xAA0430
	Platform::Message message{};
	for (int i = 0; i < 100 && Peek_Message(&message, nullptr, 0, 0, 1) != 0; ++i) { // 0x53E770; PM_REMOVE
		Platform_TranslateMessage(&message); // 0x7E14BC
		Platform_DispatchMessage(&message);  // 0x7E14C0
	}
	SessionClass const & session = SessionClass::Instance;
	bool const quickMatch = session.unknown_0C == 3 || session.unknown_0C == 1 || session.unknown_0C == 2; // 0xA8B244
	if (quickMatch && MatchTimeout != -1 && MatchState != 1 && MatchState != 0 && MatchState != 0xB) { // 0xB77D70; 0xB73A20
		// Unsigned: a stamp in the future counts as long ago.
		if (static_cast<unsigned>(Now() - MatchStateTime) > static_cast<unsigned>(MatchTimeout)) { // 0xB77A88
			if (MatchState == 5) {
				MatchResult = 0; // 0xB77E14
				MatchState = 5;
				MatchTimeout = 0xB4;
				MatchStateTime = Now();
			} else if (MatchState >= 2 && MatchState <= 4) {
				MatchResult = 2;
				MatchState = 0;
				MatchTimeout = -1;
				MatchStateTime = Now();
				Platform::Set_Event(Events[EventError]); // 0x7E1234; 0xB73698
			} else {
				NetShare::Print_To_Chat_Output(0x20C0FF, Wonline_Text("WOL:MatchTimeout", 0x97A)); // 0x5E2700; 0x84A5E4
				MatchResult = 0;
				MatchState = 2;
				MatchTimeout = 0x1E;
				MatchStateTime = Now();
				Platform::Set_Event(Events[EventError]);
			}
		}
	}
	UI::GetTopDialogValue(); // 0x775B20 (the answer is not used)
	ServeQueries(TeamQueries, LastTeamQueryTime, &IChat::RequestUserTeam); // 0xB777A0; 0xB76180; slot +0xC0
	ServeQueries(LocaleQueries, LastLocaleQueryTime, &IChat::RequestUserLocale); // 0xB765F8; 0xB7617C; slot +0xBC
	if (session.GameMode == 4 && session.unknown_0C == 3 && Now() > NextWDTStateTime) { // 0xA8B238; 0xB7646C
		NextWDTStateTime = Now() + 30;
		Get_WDT_State_Silent(); // 0x786270
	}
	if (Chat != nullptr && ChatHeld == 0) { // 0xAC116C; 0xB77DCC
		Chat->PumpMessages(); // slot +0x0C
	}
	if (NetUtil != nullptr) { // 0xAC1170
		NetUtil->PumpMessages(); // slot +0x1C
	}
	if (Download != nullptr) { // 0xAC1174
		Download->PumpMessages(); // slot +0x14
	}
	Game::CallBack(); // 0x48D080
	if (Channel.name[0] != 0 && Channel.type == 0x29 && HostingGame != 0) { // 0xB76B44; 0xB76B10; 0xB77E4C
		NetShare::Send_Game_Options(false, false); // 0x5E32D0
	}
	if (Chat != nullptr && Channel.type != 0 && HostingGame != 0 && Now() - LastExInfoTime > 10) { // 0xB77E6C
		char info[0x50] = {}; // rep stosd 0x14 words
		Build_ExInfo(info); // 0x77E7A0
		info[0x28] = 0;
		Chat->SetChannelExInfo(info); // slot +0xA8
		LastExInfoTime = Now();
	}
	if (GamePhase != 2) { // 0xB77E28
		if (Chat != nullptr && Channel.type != 0 && Now() - LastPingTime > 10) { // 0xB77E70
			Wstring const me = InitialValues::g_b73e40.LowerCopy(); // 0xB73E40; 0x7B5B80
			if (!quickMatch) {
				for (int i = 0; i < Users.Count; ++i) { // 0xB77900
					TUser user;
					Users.Get(&user, i); // inline: the 0x1B words copied
					Wstring const name(user.name); // 0x7B4630; +0x24
					bool const self = me == name.LowerCopy(); // 0x7B4780
					if (!self && user.ipaddr != 0) { // +0x18
						int handle = 0;
						bool call = true;
						if constexpr (Fixes::Enabled) {
							// FIX WOLPumpNullNetUtil: the executable calls
							// RequestPing through NetUtil (0xAC1170) unchecked,
							// a fault while there is none; this skips the ping.
							call = NetUtil != nullptr;
						}
						if (call) {
							NetUtil->RequestPing(Address_Text(user.ipaddr), 1000, &handle); // slot +0x18; 0x7C8986
						}
					}
				}
			}
			LastPingTime = Now();
		}
	}
	if (GamePhase == 2 && StartRequested && !StartingGame) { // 0xB77E27; 0xB77E26
		Start_Game_Now(); // 0x794BA0
	}
	Check_Preview_Mode(); // 0x796710
	// xor al, al: the low byte cleared, the rest of EAX as the last call
	// left it.
	return false;
}
