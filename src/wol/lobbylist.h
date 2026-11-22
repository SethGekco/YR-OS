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
// __fastcall: the dialog in ECX): Buddies (0xB73AA8) with their states,
// the controls 0x703, 0x62D and 0x5C2 enabled by the selection. Not
// converted: a pending seam (wave 22w). Refresh_Lobby_Lists calls it when
// that dialog is up. Named by behavior.
void Refresh_Buddy_List(void * dialog);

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
