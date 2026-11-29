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

// (?) With a mouse (WWMouseClass::Instance): for `release` 0 the game
// takes it (slot 6, CaptureMouse); otherwise it gives it back (slot 5,
// ReleaseMouse) and `window` is redrawn whole at once with its frame and
// children (RedrawWindow flags 0x587: invalidate, internal paint, erase,
// all children, update now, frame). Nothing without a mouse. A __fastcall
// (`window` in ECX, `release` the 16 bits of DX). No caller in the
// executable. Named by behavior.
void ReleaseOrCaptureMouse(void * window, unsigned short release);

} // namespace Game
