#pragma once

#include "runtime/structures.h"

// The game window's placement helpers (wave 14a, dialog pass), over the
// Win32 shims of platform/windowops.h.
namespace Game {

// The window procedure's WM_MOVING answer (YRpp name; a __stdcall):
// keeps the window rectangle `rect` on the screen. A negative left or top
// edge is moved to 0 with its far edge (right or bottom) moved alike; then
// a right edge past SM_CXFULLSCREEN (0x10) moves the rectangle left so it
// ends there, and a bottom edge past SM_CYFULLSCREEN (0x11) moves it up
// (GetSystemMetrics is asked again for each use: three times for an edge
// that is moved). True when anything moved.
bool OnWindowMoving(LTRBStruct * rect);

// Places `window` at half the difference of `parent`'s client size and
// its own (each (outer - inner + 1) / 2 toward zero, at least 0), its
// size and Z order kept (SetWindowPos flags 5). The sizes come from
// GetClientRect with both corners through ClientToScreen; for the game's
// own window (Game::hWnd) the parent's size is the display mode's
// (Drawing::RenderWidth, RenderHeight) instead. Quirk kept: the position
// is not offset by the parent's place on the screen. A __fastcall
// (`window` in ECX, `parent` in EDX).
void CenterWindowIn(void * window, void * parent);

} // namespace Game
