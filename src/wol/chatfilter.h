#pragma once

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

} // namespace WOL
