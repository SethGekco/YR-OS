#pragma once

// Library LiveRules: YR OS's own plugin, no extension's (the YR Dynamic
// Patcher's idea: change a mod while playing it). With it chosen, a
// skirmish or campaign game reads its rules again while it runs:
// - when the rules file (rulesmd.ini, or the RULEMD*.INI chosen at start),
//   artmd.ini or the live file openyr-live.ini in the game folder is
//   saved (checked about once a second, by the file's time and size),
// - at a game's first frame when there is a live file, or
// - when the player presses the "Reload rules" key (Keyboard options,
//   Interface; no key until one is given).
// The reload replays the reads a scenario's start makes, in its order:
// the rules file (with Ares's [#include] when a Gamma series is chosen),
// LANGRULE.INI, the game mode's file, a campaign mission's own INI, the
// map, TMCJ4F.INI where the skirmish read it, then the live file (a
// modder's own changes, over everything; its [LiveRules]
// KeepHealthShare=no turns the health share below off); each type the lists
// name is read again (RulesClass::Read_File), so the units, weapons and
// warheads on the map take the new values at once, and new sections get
// new types. What is not read again: aimd.ini (AI teams and triggers),
// the theater and sound files, and what objects copied from their type
// when made (a house's country multipliers stay). A key taken out of a
// file keeps the value it had (nothing reads it again). An object whose
// type's Strength= changed keeps its share of it (health scaled by new /
// old; with KeepHealthShare=no the points stay, capped at the strength).
// The message, and the debug log in full, name each value that changed
// ("[MTNK] Speed=10"). Network games never reload: the other players
// would part.

class CCINIClass;

namespace Library {
namespace LiveRules {

// Forgets the watched files and a pending request (Library::Clear).
void Reset();

// Read_Rules_INI: the rules file `name` was read into `ini` (the reload
// reads the chosen one's file again).
void Note_Rules_File(CCINIClass const * ini, char const * name);

// The main loop, once a frame before the game's own work: watches the
// files and reloads when one changed or the key asked.
void Frame();

// The reload itself (Frame, tests). False when refused: the plugin not
// chosen, no game running, or a network game. `quiet` leaves out the
// message to the player.
bool Reload(bool quiet);

// Game::Init_Commands: the "Reload rules" command.
void Add_Commands();

// The name of the rules file the reload reads ("RULESMD.INI" when none
// was noted).
char const * Rules_File();

// The last reload's message ("LiveRules: rules reloaded, 1 change:
// [MTNK] Speed=10"), empty before one.
char const * Last_Report();

} // namespace LiveRules
} // namespace Library
