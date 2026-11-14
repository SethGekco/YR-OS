#pragma once

// The game's main loop (Game::MainLoop, 0x55D360) and the globals it
// keeps. Wave 16b, middle range.

namespace Game {

// YRpp Game::SpecialDialog (Unsorted.h): the dialog the main loop is to
// open (0 none). The movie player does not pause for focus while it is
// set.
extern int SpecialDialog; // 0xA8EDA0

// (?) Set while the main loop runs: MainLoop sets it as it starts and
// clears it on its ways out; 0x55CFD0 clears it too. The dialogs that
// run the main loop themselves (OwnerDraw::FadeDialog 0x608070 and
// others) call it only when it is clear. Named by behavior.
extern bool InMainLoop; // 0xABCD58

// (?) InMainLoop. Named by behavior.
bool IsInMainLoop();

// Not ledger functions: InMainLoop set (0x55CC00) and cleared (0x55CC10).
void EnterMainLoop();
void LeaveMainLoop();

} // namespace Game
