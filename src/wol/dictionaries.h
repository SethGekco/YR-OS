#pragma once

// The online code's dictionaries keyed by lower-case login names (wave
// 20a, WOL pass): the locales and teams the chat server reports and the
// high scores the net-util object reports, with the executable's own
// out-of-line copies of the dictionary members they use (the template in
// runtime/dictionary.h; its explicit instantiations here carry the
// markers). The ladder tables (WOL::Ladders, WOL::TournamentLadders) are
// declared in session/wol.h; their start-up constructors are in wol.cpp.
#include "runtime/dictionary.h"
#include "runtime/wstring.h"
#include "session/wol.h"

namespace WOL {

// (YRpp WOLAPIInterfaces.h THighscore; 0x44 bytes in the executable, the
// offsets 32-bit) One record of a high-score list.
struct THighscore
{
	unsigned SKU = 0;             // +0x00
	unsigned wins = 0;            // +0x04
	unsigned losses = 0;          // +0x08
	unsigned points = 0;          // +0x0C
	unsigned rank = 0;            // +0x10
	unsigned accomplishments = 0; // +0x14
	THighscore * next = nullptr;  // +0x18
	char login_name[40] = {};     // +0x1C
};

// (?) Each player's locale (an ELocale) as the chat server last set it:
// OnSetLocale stores the player's own under the session's handle. Named by
// behavior.
extern Dictionary<Wstring, int> Locales; // 0xB76530

// (?) Each player's team as the chat server last set it (OnSetTeam, the
// player's own). Named by behavior.
extern Dictionary<Wstring, int> Teams; // 0xB76680

// (?) The high-score records the net-util object reported (OnHighscore),
// keyed by the lower-case login name. Named by behavior.
extern Dictionary<Wstring, THighscore> Highscores; // 0xB76640

// (?) The executable's out-of-line Shrink of these tables: the template's
// Shrink (the table halved, the nodes moved) only while TableSize is above
// MinTableSize and KeepSize is clear (the guard Remove has inline, here at
// the top of the copy). Named by behavior.
void Shrink_Table(Dictionary<Wstring, TLadder> & table);
void Shrink_Table(Dictionary<Wstring, int> & table);
void Shrink_Table(Dictionary<Wstring, THighscore> & table);
// The channel table's copy (0x7AEC00; the node's next field at +0x110):
// the table at 0xB76608 (not declared here) holds TChannel records.
void Shrink_Table(Dictionary<Wstring, TChannel> & table);

// (?) The executable's out-of-line clear of a table (0x7ACE60 for the
// int tables, the node's next field at +0x08, its callers clear the table
// at 0xB76990; 0x7ACF70 for the channel table at 0xB76608): every
// bucket's nodes freed (the key's destructor, then operator delete) and
// the bucket emptied, Count 0; then the table halved (the template's
// Shrink) while TableSize is above MinTableSize, unless KeepSize is set
// (looked at before each halving). Named by behavior.
void Clear_Table(Dictionary<Wstring, int> & table);
void Clear_Table(Dictionary<Wstring, TChannel> & table);

} // namespace WOL
