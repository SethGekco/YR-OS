#pragma once

#include "ui/dialogshims.h"

#include <cstdint>

// Platform shim, not a conversion (wave 23b, for the game window's making
// 0x777C30): the Windows calls it imports that no other shim has. There
// are no Windows windows on the host: each call goes to the handler a test
// installs; without one it answers what Windows answers when it fails
// (null or 0) and records nothing. RegisterClassA and CreateWindowExA
// (with WNDCLASSA) are ui/dialogshims.h's. The calls it shares with the dialog
// code are platform/windowops.h's (GetSystemMetrics, GetWindowLongA,
// GetMenu, AdjustWindowRectEx, MoveWindow, UpdateWindow, SetFocus),
// platform/window.h's (ShowWindow) and platform/ime.h's
// (ImmAssociateContext).
// Wave 28b: on Windows (_WIN32), without a handler, each call is the real
// one with the executable's arguments; what is said below of no handler
// is the host's.
namespace Platform {

// InitCommonControls (COMCTL32 ordinal 17, 0x7E102C): the common controls'
// window classes registered. Nothing without a handler.
void Init_Common_Controls();
extern void (*InitCommonControlsHandler)();

// LoadIconA (0x7E1424) and LoadCursorA (0x7E143C): the icon or cursor
// resource `id` of `instance`; null without a handler.
void * Load_Icon(void * instance, unsigned id);
extern void * (*LoadIconHandler)(void * instance, unsigned id);
// Not the executable's (Library Delta 1's -icon): the icon of the .ico
// file at `path` (LoadImageA, LR_LOADFROMFILE, the system's default
// size); null when it cannot be loaded.
void * Load_Icon_File(char const * path);
extern void * (*LoadIconFileHandler)(char const * path);
void * Load_Cursor(void * instance, unsigned id);
extern void * (*LoadCursorHandler)(void * instance, unsigned id);

// ImmGetContext (the import thunk 0x7C8A22): `window`'s input method
// context (an HIMC); null without a handler.
void * Ime_Get_Context(void * window);
extern void * (*ImeGetContextHandler)(void * window);

// RegisterHotKey (0x7E1510): the key `key` with `modifiers` (1 MOD_ALT, 2
// MOD_CONTROL, 4 MOD_SHIFT) made hot key `id` of `window`; nonzero on
// success, 0 without a handler.
int Register_Hot_Key(void * window, int id, unsigned modifiers, unsigned key);
extern int (*RegisterHotKeyHandler)(void * window, int id, unsigned modifiers, unsigned key);

// SetCursor (0x7E1440): the mouse cursor becomes `cursor`; the one before,
// null without a handler.
void * Set_Cursor(void * cursor);
extern void * (*SetCursorHandler)(void * cursor);

} // namespace Platform
