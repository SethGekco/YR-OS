#pragma once

// The internet lobby's user list (wave 22w): WOL::Refresh_Lobby_Lists
// (declared in wol/channelusers.h) and the pictures and columns it uses.

#include "core/basicstructures.h"
#include "runtime/dictionary.h"
#include "runtime/wstring.h"
#include "session/wol.h"
#include "wol/dictionaries.h"

class BSurface;

namespace WOL {

// (?) The picture of one digit of a ladder rank (a __fastcall: `digit` in
// ECX): "number0.pcx" to "number9.pcx" from the PCX cache (0xAC4848,
// 0x6BA140 with no palette); null for anything above 9 (compared
// unsigned). Named by behavior.
BSurface * Rank_Digit_Picture(unsigned digit);

// (?) The insignia of a high-score record's points (a __fastcall: `score`
// in ECX; null for no record): above 2000 "comchief.pcx", above 1500
// "stargen.pcx", above 1000 "general.pcx", above 500 "briggenr.pcx", above
// 250 "colonel.pcx", above 150 "major.pcx", above 80 "lieutena.pcx", above
// 60 "sergeant.pcx", above 31 "corporal.pcx", else "private.pcx" (points
// at +0x0C, compared unsigned). Named by behavior.
BSurface * Rank_Insignia_Picture(THighscore const * score);

// (?) The buddy dialog's (0x116) list redrawn (0x79AF10, 2,858 bytes, a
// __fastcall: the dialog in ECX; wave 22u): with the redraw off (0x49D),
// each of Buddies (0xB73AA8; the count read each pass) found in the list
// 0x689 by name (0x4C5) or added (0x4C8) and its six cells sent (0x4A8,
// the columns 4, 0xD2, 0xE3, 0xF0, 0x101 and 0x1A0): the name and the
// status (kind 1, both in the status's colour), the game's kind, its
// password, its observers and its ping (kind 0 unless a game sets them).
// The status by BuddyStates (none 0): 1 WOL:BuddyDisabledFind, 2
// WOL:BuddyOffline (grey 0x808080), 3 WOL:BuddyOnline (0xF0F0), 4 the
// chat channel BuddyChannels gives (its name, a quick lobby's shown name
// with its number from the second lobby of a name on; 0xFF4000) or
// WOL:BuddyOnline without one, 5 the game of that name in Channels ("%hs
// %d/%d": its players and slots less the observers' seats as its extra
// information counts them, 0xFFFF00, the kind, password, observer and
// ping cells made) or WOL:BuddyOnline without one, 6
// WOL:BuddyPlayingGame (0x3050FF), 7 and 8 WOL:BuddyQuickMatching
// (0x80FF00), any other WOL:BuddyUnknownStatus (grey). Then the selected
// buddy (InitialValues::g_b76e24) made the current item (LB_SETCURSEL
// only when it differs; -1 for none or not found), the redraw on, the
// list invalidated, the controls 0x703 (a buddy selected), 0x62D
// (Can_Join_Selected_Buddy) and 0x5C2 (the selected buddy's state known
// and outside 0 to 2) enabled or not, and Show_Buddy_Ladder. Refresh_
// Lobby_Lists calls it when that dialog is up. Named by behavior.
void Refresh_Buddy_List(void * dialog);

// (?) Whether the selected buddy (InitialValues::g_b76e24) can be joined
// (0x79BC80): false for no selection or no state; true in a chat channel
// (state 4); in a game (state 5) what Can_Join_Game says, unreported,
// of the game in Channels named (without case) as BuddyChannels' record
// of him (as an observer when Game::ObserverMode is set); false for any
// other state or no such game. Named by behavior.
bool Can_Join_Selected_Buddy();

// (?) Whether the game `channel` (ECX) can be joined (0x79BA60, `report`
// in DL, `observer` on the stack; ret 4): false, silently, when the game
// is a ladder game (the internet mode 4 and its flags +0x20 bit 0x800 or
// 0x1000) and the session is not in a ladder mode (unknown_0C 1 to 3) or
// the other way round. Then, each failure printed to the chat output
// (colour -1) when `report` is set: a clan game (mode 4, flag 0x100)
// while the player has no clan (PlayerSquadID below 1) TXT_NO_CLAN; its
// extra information (+0xE0, read by Read_Comma_Fields) naming another
// build (BuildInfo::Number_Value) or other rules, art and AI checks (the
// exclusive or of RulesCRC, ArtCRC and AICRC) TXT_MISMATCH; as a player,
// no seat left (its users less the fourth field plus the third, against
// its maximum less one when the fourth or fifth field is set)
// WOL:GameFull; as an observer, no observers' seat (the fourth field 0
// and the fifth set) TXT_OBSERVER_FULL. Named by behavior.
bool Can_Join_Game(TChannel const * channel, bool report, bool observer);

// (?) The selected buddy's ladder record shown in the buddy dialog
// (0x79C040, a __fastcall: the dialog in ECX) through message 0x4B2: no
// selection empties the controls 0x6EF, 0x6F4, 0x6F5, 0x6F0, 0x6F1 and
// 0x701; else 0x6EF gets GUI:UserProfileLabel formatted with the name and
// the others the rung, points, wins, losses and disconnects of his record
// in Ladders (by the lowered name), or GUI:UnknownStats each without one.
// Named by behavior.
void Show_Buddy_Ladder(void * dialog);

// (?) `name` taken off the buddies (0x79CBA0, ECX = `name`; the buddy
// dialog's remove button calls it with the selected row's text): nothing
// unless an entry of Buddies equals it (with case); that entry removed,
// then the name's records in BuddyChannels and BuddyStates, and the chat
// object asked to delete the buddy (RequestBuddyDelete, slot +0xE4) with
// a zeroed user record holding the first nine characters of the name.
// Named by behavior.
void Remove_Buddy(Wstring const & name);

// (?) The buddy list's column words (0x84A1C4..0x84A1D8, initialized
// data no code writes): the name, the game's kind, its password, its
// observers, the status and the ping. Named by behavior.
extern int const BuddyColumns[6]; // 0x84A1C4

// (?) The ladder table the lobby list reads (0xB77E0C): Ladders (0xB77D80)
// normally, the quick-match table at 0xB73AF8 in a quick match (set by
// 0x7803E0's code, not converted). Null until then. Named by behavior.
extern Dictionary<Wstring, TLadder> * ActiveLadders; // 0xB77E0C

// (?) The last user's locale as the lobby list shows it, "(x)" (64 wide
// characters, zeroed for each row of a chat channel). Named by behavior.
extern WideChar LocaleText[64]; // 0xB77840

// (?) The columns of the lobby's user list (the owner-draw cell message
// 0x4A8's low word), set where the dialog is made (0x78C800's code, not
// converted; zero until then). In a chat channel: the user's name
// (0x4E), clan (0xAA), ladder rung (0xF0), operator or voice mark, the
// three digits of the high-score rank (0x12, 0x1A, 0x22), the insignia
// (0x3D) and the co-operative campaign mark (0x2C). In a game channel the
// name column shows the colour, then the clan or rung, the side, the
// acceptance mark and the ping. Named by behavior.
extern int UserNameColumn;        // 0xB779F4
extern int UserClanColumn;        // 0xB76604
extern int UserLadderColumn;      // 0xB76438
extern int UserStatusColumn;      // 0xB73704
extern int UserHundredsColumn;    // 0xB7619C
extern int UserTensColumn;        // 0xB76194
extern int UserOnesColumn;        // 0xB76198
extern int UserInsigniaColumn;    // 0xB766BC
extern int UserCoopColumn;        // 0xB76AC8
extern int PlayerClanColumn;      // 0xB77D68
extern int PlayerSideColumn;      // 0xB76470
extern int PlayerMarkColumn;      // 0xB768FC
extern int PlayerPingColumn;      // 0xB73AE4

} // namespace WOL
