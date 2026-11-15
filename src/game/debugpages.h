#pragma once

// (?) The game's debug pages: eight text pages of 80 x 25 characters (the
// blocks at 0xABF168) shown in a dialog window in Courier (template 0xF8,
// made by 0x5BC530), page 4 filled by the network event code while
// Game::Network::DebugView is set. Wave 18a (foundation pass): what the
// converted code reaches so far. Named by behavior.
namespace DebugPages {

// (?) Whether the pages are to be shown (0x5BC3C0 shows the window, 0x5BC400
// clears it). Named by behavior.
extern bool Shown; // 0xABF239

// (?) Whether the window is up (ShowWindow called with SW_SHOWNORMAL or
// SW_HIDE). Named by behavior.
extern bool Visible; // 0xABF23A

// (?) The pages' window (an HWND), null until 0x5BC530 makes it. Named by
// behavior.
extern void * Window; // 0xABF240

// (?) Shown cleared; the window, when there is one, hidden (ShowWindow
// SW_HIDE) with Visible cleared. A __fastcall without arguments. Named by
// behavior.
void Hide();

} // namespace DebugPages
