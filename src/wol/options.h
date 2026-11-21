#pragma once

// The game options as the online host sends them (wave 21w, WOL pass).

namespace Unsorted {
// The random seed of the game (YRpp's Unsorted::Seed); the options text
// carries it to the guests. MERGE: no other header declares it yet; it is
// defined in wol/options.cpp until game/globals.h's owner takes it.
extern int Seed; // 0xA8ED94
} // namespace Unsorted

namespace WOL {

// (?) The players' part of the options text as Options_Text last built
// it (0x200 bytes, zeroed first): each node's entry, the last ',' made
// ':', then "@:" and the computer players' slots. Named by behavior.
extern char OptionsPlayerText[0x200]; // 0xB76C24

// (?) The game options of an internet game written as text into `buffer`
// (ECX; the caller's 0x208 bytes; NetShare::Send_Game_Options sends it
// while there is a chat object): the random seed (Unsorted::Seed), the
// game speed (GameOptionsClass's) and the session's speed, money, unit
// count, short game, superweapons, build off ally, MCV redeploy, crates,
// game mode and the campaign difficulty as integers, the map's
// description (packed by 0x7B82E0), the scenario's most players, the
// session's +0x8D0 and +0x8CC, the scenario's file name and the session's
// +0x8AA text, then ':'; then OptionsPlayerText: for each node its name
// (narrowed), country, colour, start and team, and in hexadecimal the
// first four bytes of its row's node address, the row's firewall word
// and the row's +0x2FF8 word (0 for a node in no row, matched by name
// without case), each followed by ','; the last ',' made ':', "@:", and
// for each of the eight computer slots its difficulty, country, colour,
// start and allies followed by ','. Named by behavior.
void Options_Text(char * buffer);

} // namespace WOL
