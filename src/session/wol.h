#pragma once

// Westwood Online (internet game) state the dialog code asks about (wave
// 14a, dialog pass). Names by behavior: YRpp declares none of it.
namespace WOL {

// (?) A word of flags of the internet game being set up (0xB76B30): bit
// 0x100 locks the teams (the team combos and control 0x794 are hidden).
// Zero until the internet code (not converted) sets it.
extern unsigned GameFlags; // 0xB76B30

// (?) Whether the game is an internet one (SessionClass GameMode 4) with
// GameFlags bit 0x100 set. Named by behavior.
bool IsTeamLockedGame();

} // namespace WOL
