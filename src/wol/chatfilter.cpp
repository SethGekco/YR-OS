// The chat's speaker filter (wol/chatfilter.h), wave 20b (upper range).

#include "wol/chatfilter.h"

#include "game/initialvalues.h"
#include "platform/wprintf.h"
#include "text/stricmp.h"
#include "theme/themeclass.h"
#include "ui/ui.h"
#include "wol/lists.h"

#include <cstdarg>
#include <cstdint>
#include <cstring>

bool WOL::DisplayBuddies = false; // 0xB76AF0
bool WOL::DisplayClan = false;    // 0xB73AD0
int WOL::DisplayLatin = 0;        // 0xB779C0 (1 once the options are read)
int WOL::DisplayAsian = 0;        // 0xB779DC (1 once the options are read)

namespace {

// The buddy list's names compared with `name` case kept (the strcmp in
// line, on a Wstring copy of each entry: 0x7B4940, 0x7B5400).
bool Is_Buddy(char const * name)
{
	int const count = WOL::Buddies.Count; // 0xB73AA8, read once
	for (int i = 0; i < count; ++i) {
		if (i < WOL::Buddies.Count && std::strcmp(WOL::Buddies.Items[i].PeekBuffer(), name) == 0) { // 0xB73AB0
			return true;
		}
	}
	return false;
}

} // namespace

// gamemd 0x77D4C0 WOL::Shows_Talk_From(TUser const *) (?)
bool WOL::Shows_Talk_From(TUser const * user)
{
	if (!DisplayBuddies && !DisplayClan) {
		return true;
	}
	if (UI::FindDialog(0x113) == nullptr) { // 0x775940
		return true;
	}
	TUser const * own = nullptr;
	for (int i = 0; i < Users.Count; ++i) { // 0xB77900, read each turn
		if (Game_stricmp(InitialValues::g_b73e40.PeekBuffer(), Users.Items[i].name) == 0) { // 0x7B5440; 0x7C8D20; +0x24
			own = &Users.Items[i]; // 0xB77908, 0x6C bytes each
			break;
		}
	}
	if (own == nullptr) {
		return true;
	}
	if (!DisplayBuddies) {
		return user != nullptr && Game_stricmp(own->squadname, user->squadname) == 0; // +0x2E
	}
	if (DisplayClan) {
		if (user == nullptr) {
			return false;
		}
		if (Game_stricmp(own->squadname, user->squadname) == 0) {
			return true;
		}
	}
	return user != nullptr && Is_Buddy(user->name);
}

// ---- The neighbours (wave 26, w26b13).

namespace {

// swprintf (0x7CA564) into `capacity` units (the shim bounds it).
void Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

// _wcsnicmp (0x7DDE80) of `count` units equal to 0: ASCII letters folded.
bool Same_Prefix_No_Case(WideChar const * text, WideChar const * prefix, std::size_t count)
{
	for (std::size_t i = 0; i < count; ++i) {
		WideChar a = text[i];
		WideChar b = prefix[i];
		if (a >= u'A' && a <= u'Z') {
			a = static_cast<WideChar>(a + 0x20);
		}
		if (b >= u'A' && b <= u'Z') {
			b = static_cast<WideChar>(b + 0x20);
		}
		if (a != b) {
			return false;
		}
		if (a == 0) {
			return true;
		}
	}
	return true;
}

// The filter command test both copies make: the text alone formatted
// (the stack's 0x200 bytes) and its wcslen (0x7CA405) compared.
bool Is_Filter(WideChar const * line, char const * label, int textLine)
{
	WideChar filter[0x100];
	Format(filter, 0x100, WOL::Wonline_Text(label, textLine)); // 0x734E60
	std::size_t length = 0;
	while (filter[length] != 0) {
		++length;
	}
	return Same_Prefix_No_Case(line, filter, length);
}

} // namespace

// gamemd 0x77D210 WOL::Spaces_To_Underscores(char *) (?)
void WOL::Spaces_To_Underscores(char * text)
{
	for (char * space = std::strchr(text, ' '); space != nullptr; space = std::strchr(space, ' ')) { // 0x7CAF30
		*space = '_';
	}
}

// gamemd 0x77D240 WOL::Find_User(Wstring const &) (?)
// gamemd 0x77D290 WOL::Find_User(Wstring const &) (?) (no function starts there: part of 0x77D240)
int WOL::Find_User(Wstring const & name)
{
	TUser const * user = nullptr;
	for (int index = 0; index < Users.Count; ++index) { // 0xB77900, read each turn
		if (index >= 0 && index < Users.Count) {
			user = &Users.Items[index]; // 0xB77908, 0x6C bytes each
		}
		if (Game_stricmp(name.PeekBuffer(), user->name) == 0) { // 0x7B5440, 0x7C8D20; +0x24
			return index;
		}
	}
	return -1;
}

// gamemd 0x77D2A0 WOL::Shows_Latin_Talk_From(TUser const *) (?)
bool WOL::Shows_Latin_Talk_From(TUser const * user)
{
	if (user == nullptr) {
		return false;
	}
	if ((user->flags & 1) != 0) {
		return true;
	}
	if (UI::FindDialog(0xC2) != nullptr) { // 0x775940
		return true;
	}
	if (UI::FindDialog(0xC9) != nullptr) {
		return true;
	}
	return DisplayLatin != 0; // 0xB779C0
}

// gamemd 0x77D2E0 WOL::Shows_Talk_Text(TUser const *, WideWstring const &) (?)
bool WOL::Shows_Talk_Text(TUser const * user, WideWstring const & text)
{
	if (user == nullptr) {
		return false;
	}
	if ((user->flags & 1) != 0) {
		return true;
	}
	if (UI::FindDialog(0xC2) != nullptr) {
		return true;
	}
	if (UI::FindDialog(0xC9) != nullptr) {
		return true;
	}
	if (text.IsNarrowable()) { // 0x7B7D90
		return DisplayLatin != 0;
	}
	return DisplayAsian != 0; // 0xB779DC
}

// gamemd 0x77D350 WOL::Is_Buddy_Filter(WideChar const *) (?)
bool WOL::Is_Buddy_Filter(WideChar const * line)
{
	return Is_Filter(line, "TXT_BUDDY_FILTER", 0x369); // 0x84A41C
}

// gamemd 0x77D3A0 WOL::Is_Clan_Filter(WideChar const *) (?)
bool WOL::Is_Clan_Filter(WideChar const * line)
{
	return Is_Filter(line, "TXT_CLAN_FILTER", 0x36F); // 0x84A44C
}

// gamemd 0x77D3F0 WOL::Is_Buddy_User(TUser const *) (?)
bool WOL::Is_Buddy_User(TUser const * user)
{
	int const count = Buddies.Count; // 0xB73AA8, read once
	if (user == nullptr) {
		return false;
	}
	Wstring name; // 0x7B4620
	for (int index = 0; index < count; ++index) {
		if (index >= 0 && index < Buddies.Count) {
			name = Buddies.Items[index]; // 0xB73AB0; 0x7B4940
		}
		if (std::strcmp(name.PeekBuffer(), user->name) == 0) { // 0x7B5400; +0x24
			return true;
		}
	}
	return false;
}

// gamemd 0x77D490 WOL::Same_Squad(TUser const *, TUser const *) (?)
bool WOL::Same_Squad(TUser const * left, TUser const * right)
{
	if (left == nullptr || right == nullptr) {
		return false;
	}
	return Game_stricmp(left->squadname, right->squadname) == 0; // 0x7C8D20; +0x2E
}

// gamemd 0x77D720 WOL::User_Address(TUser const *) (?)
IPXAddressClass WOL::User_Address(TUser const * user)
{
	unsigned char const network[4] = {};
	unsigned char node[6] = {};
	std::uint32_t const sent = user->ipaddr; // +0x18
	// ntohl (WSOCK32 ordinal 14, 0x7C896E): the bytes swapped.
	std::uint32_t const host = (sent >> 24) | ((sent >> 8) & 0xFF00u) | ((sent << 8) & 0xFF0000u) | (sent << 24);
	node[0] = static_cast<unsigned char>(host >> 24);
	node[1] = static_cast<unsigned char>(host >> 16);
	node[2] = static_cast<unsigned char>(host >> 8);
	node[3] = static_cast<unsigned char>(host);
	return IPXAddressClass(network, node, 0); // 0x53ECE0
}

// gamemd 0x77D7A0 WOL::Update_Online_Theme(bool) (?)
void WOL::Update_Online_Theme(bool play)
{
	ThemeClass & theme = ThemeClass::Instance; // 0xA83D10
	if (!play) {
		theme.Queue(-3); // 0x720B20
		return;
	}
	if (!theme.IsPlaying()) { // 0x720FD0
		theme.Stop(false); // 0x720EA0
		theme.Queue(-2);
		return;
	}
	int current = theme.LastTheme; // 0xA83D14
	if (current == -1) {
		current = theme.QueuedTheme; // 0xA83D18
	}
	if (current == theme.FindIndex("INTRO")) { // 0x721210; 0x8263A8
		theme.Stop(false);
		theme.Queue(-2);
	}
}
