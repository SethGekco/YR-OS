#pragma once

#include "runtime/structures.h"
#include "runtime/vectorclass.h"

// The game's window helpers YRpp gathers as UI (YRpp UI.h, all static;
// wave 14a, dialog pass: the ones converted so far). Window handles are
// void * (HWND); the Win32 calls go through the shims of platform/window.h
// and platform/windowops.h.
class UI
{
public:
	// The data of resource `name` of `type` in ResourceModule: FindResourceA,
	// LoadResource, LockResource, null when either of the first two fails.
	// Quirk kept: only the low word of `name` is passed (the callers give
	// integer ids). A __fastcall (`name` in ECX, `type` in EDX).
	static void * GetResource(char const * name, char const * type);

	// Shows `window` (ShowWindow SW_SHOWNORMAL), brings it to the front
	// (SetForegroundWindow) and lets the input manager run the message pump
	// (InputManagerClass::DoSomething). Deliberate guard: no input manager
	// (the original calls through null) skips that last step. A
	// __fastcall.
	static void FocusOnWindow(void * window);

	// Centres `window` in its owner (GetWindowLongA GWL_HWNDPARENT; nothing
	// without one) through Game::CenterWindowIn. A __fastcall.
	static void CenterWindow(void * window);

	// (?) Adds `window` to ModelessDialogs (DynamicVectorClass::AddItem in
	// line: nothing when the list is full and may not grow). Named by
	// behavior. A __fastcall.
	static void AddModelessDialog(void * window);

	// Takes `window` out of ModelessDialogs (FindItemIndex through the
	// vtable, then RemoveItem in line); nothing when it is not there. A
	// __fastcall.
	static void RemoveModelessDialog(void * window);

	// `window`'s rectangle (GetWindowRect) moved by the game window's client
	// origin on the screen (Game::hWnd: GetClientRect, ClientToScreen on its
	// corner), into `rect`. Answers what GetWindowRect answered (YRpp
	// declares it void); on 0 `rect` is left as GetWindowRect left it.
	// Deliberate guard: the origin is (0, 0) when GetClientRect fails (the
	// original reads its stack). A __fastcall (`window` in ECX, `rect` in
	// EDX).
	static int GetDisplayRect(void * window, LTRBStruct * rect);

	// (?) Empties the combo box `window`: CB_GETCOUNT (0x146), then
	// CB_DELETESTRING (0x144) of the last item down to the first. Answers
	// 0. Named by behavior. A __fastcall.
	static int ClearComboBox(void * window);

	// (?) The same for the list box `window`: LB_GETCOUNT (0x18B), then
	// LB_DELETESTRING (0x182) from the last item down. Answers 0. Named by
	// behavior. A __fastcall.
	static int ClearListBox(void * window);

	// (?) Hands `text` to the control 0x5B0 of `dialog` (the modem and null
	// modem code's status line) as the lParam of message 0x4B2 (WM_USER +
	// 0xB2), then repaints `dialog` (UpdateWindow). Named by behavior. A
	// __fastcall (`dialog` in ECX, `text` in EDX).
	static void SetDialogStatus(void * dialog, WideChar const * text);

	// (?) The modeless dialogs the message pump (0x5D4D50) offers each
	// message to (IsDialogMessageA). Named by behavior.
	static DynamicVectorClass<void *> ModelessDialogs; // 0xABFC90
	// (?) The module the game's dialog resources are loaded from (an
	// HMODULE the start-up code loads, FreeLibrary at shutdown); null until
	// then. Named by behavior; declared here until the start-up code
	// declares it (MERGE).
	static void * ResourceModule; // 0x89F974
};
