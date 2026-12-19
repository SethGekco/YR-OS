#pragma once

// The tour match's wait dialog (wave 24w): the procedure of dialog 0x11F,
// which the quick match screen (0x79FC40) opens modeless while the match
// is set up (UI::BeginDialog with no parameter).

#include "platform/systemcall.h"
#include <cstdint>

namespace WOL {

// (?) The match wait dialog's procedure (0x7A2600, a __stdcall DLGPROC):
// UI::StandardWndProc first, its answer when not 0. WM_DESTROY: the
// lobby's map preview (ModemLobby::Preview) deleted when there is one
// (0). WM_PAINT: the owner-draw paint and the pending fade-out; the start
// points drawn by the lobby's preview, or with none, while the session's
// scenario index is -1 (a random map), by the random map's preview
// (MapSeedClass::Instance.Preview) when there is one; the progress
// window drawn when it has one; the window validated; 1. WM_ERASEBKGND
// and WM_DRAWITEM (OwnerDraw::DrawItem) 1. WM_COMMAND from the cancel
// button 0x5C0: EventAbort set and the dialog closed with 0x5C0 (0).
// Everything else 0. Named by behavior.
std::intptr_t OPENYR_CALLBACK Match_Wait_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

} // namespace WOL
