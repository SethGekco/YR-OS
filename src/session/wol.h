#pragma once

#include "core/basicstructures.h"
#include "runtime/dictionary.h"
#include "runtime/wstring.h"

// Westwood Online (internet game) state the dialog code asks about (wave
// 14a, dialog pass). Names by behavior unless said: YRpp declares little
// of it.
namespace WOL {

// A player's ladder record (YRpp WOLAPIInterfaces.h: WOL::TLadder, 0x6C
// bytes), as the online service reports it.
struct TLadder
{
	unsigned SKU = 0;            // +0x00
	unsigned team_no = 0;        // +0x04
	unsigned wins = 0;           // +0x08
	unsigned losses = 0;         // +0x0C
	unsigned points = 0;         // +0x10
	unsigned kills = 0;          // +0x14
	unsigned rank = 0;           // +0x18
	unsigned rung = 0;           // +0x1C
	unsigned disconnects = 0;    // +0x20
	unsigned team_rung = 0;      // +0x24
	unsigned provisional = 0;    // +0x28
	unsigned last_game_date = 0; // +0x2C
	unsigned win_streak = 0;     // +0x30
	unsigned reserved1 = 0;      // +0x34
	unsigned reserved2 = 0;      // +0x38
	TLadder * next = nullptr;    // +0x3C
	char login_name[40] = {};    // +0x40
	int Locale = 0;              // +0x68  an ELocale
};

// (YRpp: Game::Network::Tournament, 0xB779C4) The kind of tournament the
// internet game is (MERGE: YRpp's Game::Network, game/globals.h); 2
// makes FindLadder read TournamentLadders. Zero until the internet code
// (not converted) sets it.
extern int Tournament; // 0xB779C4

// (?) The ladder records the internet code keeps, keyed by the lower-case
// login name: Ladders (0xB77D80) normally, TournamentLadders (0xB768C0)
// while Tournament is 2. Empty until the internet code (not converted)
// fills them; their start-up constructors are not converted. Named by
// behavior.
extern Dictionary<Wstring, TLadder> Ladders;           // 0xB77D80
extern Dictionary<Wstring, TLadder> TournamentLadders; // 0xB768C0

// (?) A copy of the ladder record of the player called `name`, in a new
// block the caller deletes: the name narrowed (WideToCharRing) and
// lower-cased (Wstring::ToLower) is looked up in Ladders (TournamentLadders
// while Tournament is 2); a zeroed record when there is none. A
// __fastcall in the executable (`name` in ECX). Named by behavior; the
// sidebar's Init_IO calls it for each human player of an internet game.
TLadder * FindLadder(WideChar const * name);

// (?) A word of flags of the internet game being set up (0xB76B30): bit
// 0x100 locks the teams (the team combos and control 0x794 are hidden).
// Zero until the internet code (not converted) sets it.
extern unsigned GameFlags; // 0xB76B30

// (?) Whether the game is an internet one (SessionClass GameMode 4) with
// GameFlags bit 0x100 set. Named by behavior.
bool IsTeamLockedGame();

// (?) The tournament kind of the internet game being set up (0xB76B24);
// the game's start copies it into Tournament (2 when the teams are
// locked). Zero until the internet code (not converted) sets it. Named by
// behavior.
extern int GameTournament; // 0xB76B24

// (?) Whether the game is an internet one (SessionClass GameMode 4) that
// is a tournament (GameTournament not 0) or has its teams locked
// (GameFlags bit 0x100). Named by behavior.
bool IsTournamentGame();

// (?) The login name of the last player who paged this one (narrow; the
// internet code, not converted, copies it from the page at 0x7A9200); the
// chat line's reply command answers to it. The size is not known: 64
// bytes assumed, the room of an online name. Named by behavior.
extern char LastPagerName[64]; // 0xB77E30

} // namespace WOL
