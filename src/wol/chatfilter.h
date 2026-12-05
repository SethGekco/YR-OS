#pragma once

#include "ipx/ipxaddressclass.h"
#include "runtime/wstring.h"
#include "session/wol.h"

// Which talk the chat output shows (wave 20b, upper range): the [WOnline]
// options the online code reads (0x77DED0, not converted) and the test
// the chat sinks run on each speaker. Named after the INI keys.
namespace WOL {

// (?) [WOnline] DisplayBuddies and DisplayClan (default off): with either
// set and the chat dialog up, only buddies' and clan members' talk shows
// (Shows_Talk_From).
extern bool DisplayBuddies; // 0xB76AF0
extern bool DisplayClan;    // 0xB73AD0

// (?) [WOnline] DisplayLatin and DisplayAsian (default 1): whether talk in
// narrowable (Latin) text, and in any other, shows from players who are
// not flagged (TUser flags bit 0) while neither the dialog of value 0xC2
// nor that of 0xC9 is up.
extern int DisplayLatin; // 0xB779C0
extern int DisplayAsian; // 0xB779DC

// (?) Whether the chat shows talk from `user` (a __fastcall, the user in
// ECX): true without DisplayBuddies and DisplayClan, without the dialog of
// value 0x113, or when the player's own entry in Users is not there (the
// first whose name equals the player's nickname, InitialValues::g_b73e40,
// _stricmp). With DisplayClan, talk from a user of the player's squad
// (squadname, _stricmp) shows. With DisplayBuddies, talk from a user whose
// name is one of Buddies (strcmp, case kept) shows. A null user: false.
// Named by behavior.
bool Shows_Talk_From(TUser const * user);

// ---- Their neighbours (wave 26, w26b13). No caller in the executable
// reaches any of them; the code that does the same has them in line.

// (?) Every space of `text` made an underscore (0x77D210, a __fastcall;
// strchr). Named by behavior.
void Spaces_To_Underscores(char * text);

// (?) The index of the first of Users whose name equals `name` without
// case (0x77D240, a __fastcall; _stricmp), -1 when none. Named by
// behavior.
int Find_User(Wstring const & name);

// (?) Whether talk from `user` shows (0x77D2A0, a __fastcall): not
// without a user; a flagged user's (flags bit 0) always; else with the
// dialog of value 0xC2 or 0xC9 up (UI::FindDialog); else by
// DisplayLatin. Named by behavior.
bool Shows_Latin_Talk_From(TUser const * user);

// (?) The same for `text` (0x77D2E0, a __fastcall: `user` ECX, `text`
// EDX): the last test by DisplayLatin when the text can be narrowed
// (WideWstring::IsNarrowable), else by DisplayAsian. Named by behavior.
bool Shows_Talk_Text(TUser const * user, WideWstring const & text);

// (?) Whether `line` starts with the buddy filter command (0x77D350) or
// the clan filter command (0x77D3A0), a __fastcall: the string table's
// TXT_BUDDY_FILTER (line 0x369) or TXT_CLAN_FILTER (0x36F) formatted
// alone (swprintf, the text the format; 0x100 units here) and compared
// with the line's start without case (_wcsnicmp of its length). Named by
// behavior.
bool Is_Buddy_Filter(WideChar const * line);
bool Is_Clan_Filter(WideChar const * line);

// (?) Whether `user`'s name is one of Buddies (0x77D3F0, a __fastcall;
// the count read once, each name copied into a Wstring and compared case
// kept, strcmp). False for a null user. Named by behavior.
bool Is_Buddy_User(TUser const * user);

// (?) Whether two users have the same squad (0x77D490, a __fastcall;
// _stricmp of their squad names); false when either is null. Named by
// behavior.
bool Same_Squad(TUser const * left, TUser const * right);

// (?) `user`'s address (0x77D720, a __fastcall: the answer by the hidden
// pointer in ECX, `user` EDX): no network number, the four bytes of its
// ipaddr (+0x18) in memory order (ntohl, then taken apart from the top
// byte down) and two zero bytes as the node, port 0. Named by behavior.
IPXAddressClass User_Address(TUser const * user);

// (?) The music for the online screens (0x77D7A0, a __fastcall, `play`
// in CL): without `play` the theme queue gets -3; with it, when no theme
// plays (ThemeClass::IsPlaying) or the one playing (LastTheme, or
// QueuedTheme when that is -1) is INTRO, the theme is stopped (no fade)
// and the queue gets -2. Named by behavior.
void Update_Online_Theme(bool play);

} // namespace WOL
