#pragma once

#include "platform/systemcall.h"
#include "platform/windowops.h"
#include "runtime/structures.h"

#include <cstdint>
#include "runtime/vectorclass.h"

// The game's window helpers YRpp gathers as UI (YRpp UI.h, all static;
// wave 14a, dialog pass: the ones converted so far). Window handles are
// void * (HWND); the Win32 calls go through the shims of platform/window.h
// and platform/windowops.h.
namespace OwnerDraw {
class DialogControl;
}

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
	// (InputManagerClass::DoSomething), through null without one (see FIX
	// UIFocusNoInputManager). A __fastcall.
	static void FocusOnWindow(void * window);

	// Centres `window` in its owner (GetWindowLongA GWL_HWNDPARENT; nothing
	// without one) through Game::CenterWindowIn. A __fastcall.
	static void CenterWindow(void * window);

	// (?) A dialog's WM_HELP: Windows Help (WinHelpA, HELP_WM_HELP) from
	// SUN.HLP for the window the HELPINFO at `info` names (its +0x0C,
	// hItemHandle), with that window's context help id. A __fastcall
	// (`info` in ECX). Named by behavior.
	static void Help_Popup(void const * info);

	// (?) A dialog's WM_CONTEXTMENU: Windows Help (WinHelpA,
	// HELP_CONTEXTMENU) from SUN.HLP for `window` with the pair {its control
	// id (GetWindowLongA GWL_ID), its context help id} and the two closing
	// zeros. A __fastcall (`window` in ECX). Named by behavior.
	static void Help_Context_Menu(void * window);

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
	// When GetClientRect fails the origin is what the stack held (see FIX
	// UIDisplayRectOrigin). A __fastcall (`window` in ECX, `rect` in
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

	// (?) The dialog on top of the dialog stack (TopDialog), null when none
	// is open. Named by behavior.
	static void * GetTopDialog();

	// (?) The value TopDialog was pushed with (TopDialogValue). Named by
	// behavior.
	static int GetTopDialogValue();

	// (?) The window of the dialog pushed with `value`, the stack searched
	// from the top down; null when none was. A __fastcall (`value` in
	// ECX). Named by behavior.
	static void * FindDialog(int value);

	// (?) Closes `window` (null: the dialog on top; nothing, false, with an
	// empty stack or a null top) and every dialog pushed after it: false
	// when it is not on the stack. Otherwise the owner-draw code fades it
	// out (0x608070, a seam), and from the top down to it each dialog
	// leaves ModelessDialogs, is destroyed and counts off
	// Unsorted::WSDialogCount; the stack keeps the entries below (theirs are
	// not cleared). The dialog now on top is brought to the front,
	// repainted (InvalidateRect without erasing, UpdateWindow), becomes
	// TopDialog with its value, takes the focus and is sent message 0x4B0
	// (WM_USER + 0xB0); with none left TopDialog is null, its value 0 and
	// the game window takes the focus. `result` is kept in DialogResult;
	// true. A __fastcall (`window` in ECX, `result` in EDX). Named by
	// behavior.
	static bool CloseDialog(void * window, int result);

	// (?) The `result` the last CloseDialog was given. Named by behavior.
	static int DialogResult; // 0xB72F4C

	// Opens the modeless dialog whose template is the resource `name` (an
	// integer id: only its low word counts) of type 5 (RT_DIALOG), owned by
	// the game window, its messages to `proc`; the dialog's lParam on
	// WM_INITDIALOG points at the id (a word; the word after it is left as
	// the stack had it in the original, 0 here) followed by `param` at +4
	// (a DWORD in the executable, pointer-sized here: RunDialog hands a
	// DialogControl * through it; the block is packed so it stays at +4). The
	// dialog is pushed on the dialog stack with the id as its value, added
	// to ModelessDialogs and becomes TopDialog. Null, the stack as it was,
	// when the template is not found or the dialog is not made. A
	// __fastcall (`name` in ECX, `proc` in EDX).
	static void * BeginDialog(char const * name, Platform::DialogProc proc, std::intptr_t param);

	// (?) Runs a dialog to its end: BeginDialog with `control` as the
	// parameter (none made: the control is ended with a null dialog and 0,
	// and 0 answered); the dialog is shown (SW_SHOWNORMAL) and brought to
	// the front, the input manager runs the message pump (unchecked, see
	// FIX UIFocusNoInputManager); then until the control is done (asked first)
	// or should stop: the message pump (Message_Pump), the game's callback
	// in a campaign, a skirmish (GameMode 0 or 5), the lobby
	// (SessionClass::InLobby) or a suspended session, else one round of the
	// main loop when it is not running already (the run ends when
	// Game::MainLoop answers true), and the dialog frame refreshed
	// (Refresh_Dialog_Frame(false)). The dialog is ended (EndDialog) and the
	// control's result answered. A __fastcall (`name` in ECX, `proc` in
	// EDX). Named by behavior.
	static int RunDialog(char const * name, Platform::DialogProc proc, OwnerDraw::DialogControl * control);

	// YRpp's name. One round of the dialogs' wait (wave 18a): the message
	// pump (Message_Pump), then in a campaign, a skirmish (GameMode 0 or
	// 5), the lobby (SessionClass::InLobby) or a suspended session the
	// game's callback (Game::CallBack); otherwise one round of the main
	// loop when it is not running already (Game::IsInMainLoop), true when
	// Game::MainLoop answered true (the game is over). False otherwise. A
	// __fastcall without arguments.
	static bool Updated();

	// Closes `window`: the input manager runs the message pump (unchecked,
	// see FIX UIFocusNoInputManager), the owner-draw code fades the
	// dialog out (0x608070, a seam) and the window is destroyed. When it is
	// on the dialog stack it is taken off (the entries above it move down,
	// the freed top entry is cleared), and the dialog now on top, or the
	// game window when none is left, is brought to the front and given the
	// focus (TopDialog and TopDialogValue follow; null and 0 for the game
	// window). A __fastcall.
	static void EndDialog(void * window);

	// (?) Opens the modeless dialog whose template is the resource `id` of
	// type 5 (RT_DIALOG; GetResource, only the id's low word counts) from
	// module `instance`, owned by `parent`, its messages to `proc`
	// (CreateDialogIndirectParamA, lParam 0). The dialog stack's next entry
	// is cleared first; the dialog is pushed with `id` as its value,
	// Unsorted::WSDialogCount counts it, it joins ModelessDialogs, its
	// controls and itself are scaled (OwnerDraw::ScaleControl, 1 for the
	// controls, 0 for it), it is shown (SW_SHOWNORMAL) only with `show`,
	// brought to the front, given the focus and becomes TopDialog. Null
	// (the stack as it was) when the template is not found or the dialog is
	// not made. A __fastcall (`instance` in ECX, `id` in EDX; the callee
	// pops the rest). Named by behavior.
	static void * OpenDialog(void * instance, int id, void * parent, Platform::DialogProc proc, bool show);

	// The dialog `window` (ECX) made owner-drawn and laid out, its
	// DialogID `id` (EDX): the classes registered
	// (RegisterComboDropAndNewEditClasses), the window noted in
	// OwnerDraw::PositionedDialog; NeedsControlImage set on its controls and
	// itself, its edits replaced (ReplaceEditWithListboxProc), its controls
	// and itself registered (RegisterChildControlProc, 0), NeedsControlImage
	// cleared again; scaled (ScaleControls). Its element in OwnerDraw::
	// Dialogs gets the id; out of game the out-of-game art is loaded
	// (LoadNotInGameResources); its HasTopPanelAnimation (+0xD5),
	// HasButtonAnimation (+0xD6), HasMainScreenAnimation (+0xD7) and FlagD8
	// (+0xD8) set by its DialogID (lists in ui.cpp). Its controls set up
	// compact (InitCompactDialogControlsProc); then, when it takes the
	// first layout band (TrySetDialogLayoutBand1), laid out for the screen
	// from 640 x 480 (OwnerDraw::UpdateControlPosition, inlined); else 19
	// dialogs get LayoutBand 2. Last its controls' bands classified
	// (ClassifyLayoutBand), their draw mode and timer reset
	// (ResetControlDrawModeAndTimerProc) and it is centred (CenterWindow).
	// Each element lookup is the dictionary's (FindValue), nothing for a
	// window that has none.
	static void RegisterWindow(void * window, int id);

	// (?) Opens the status dialog (template 0xF0) the long operations show
	// (TXT_LOADING, TXT_SAVING_GAME): `text` goes to its control 0x5B0 as
	// the lParam of message 0x4B2; with `button`, the control 0x5C0 gets
	// that text the same way and is enabled and shown (SW_SHOW). The
	// dialog's own value (DWL_USER) is `cancelled`, which the button sets
	// (StatusDialogProc). The dialog, null when none was made (nothing
	// else done then). A __fastcall (`text` in ECX, `button` in EDX).
	// Named by behavior.
	static void * BeginStatusDialog(WideChar const * text, WideChar const * button, bool * cancelled);

	// (?) `window` moved to (`x`, `y`) in the game window's client
	// coordinates, keeping its size (MoveWindow, not repainted): -1 for
	// either keeps that coordinate where the window is now (its screen
	// rectangle less the client area's corner on the screen). The client
	// area's far corner (RenderWidth, RenderHeight) is turned to screen
	// coordinates too and not used. A __fastcall (`window` in ECX, `x` in
	// EDX). Named by behavior.
	static void MoveDialog(void * window, int x, int y);

	// (?) The status dialog's procedure (0x6232B0, a __stdcall DLGPROC):
	// StandardWndProc's answer when it is not 0; else on
	// WM_COMMAND (0x111) from the button (0x5C0) the input manager gets
	// Escape (0x1B) and the flag the dialog's value points at is set, both
	// only when there is a flag; 0. The input manager is called unchecked
	// (see FIX UIFocusNoInputManager). Named by behavior.
	static std::intptr_t OPENYR_CALLBACK StatusDialogProc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

	// (?) The "insert the disc" dialog (0x623CD0, a __fastcall with `text`
	// in ECX; wave 22a): the answer starts at -1; the dialog 0x10D opened
	// (BeginDialog with InsertCDDialogProc, 0); without one false. Otherwise
	// `text` is sent to its control 0x5B0 (message 0x4B2), the dialog's
	// value (SetWindowLongA index 8) points at the answer, the dialog is
	// shown (SW_SHOWNORMAL) and brought to the front, the input manager
	// pumps (InputManagerClass::DoSomething, unchecked: see FIX
	// UIFocusNoInputManager). Then while the answer is negative: the message pump
	// (Message_Pump), and outside a campaign, a skirmish (GameMode 0 or 5),
	// the lobby (SessionClass::InLobby) and a suspended session one round of
	// the main loop when it is not running already; the wait ends when
	// Game::MainLoop answers true. The dialog is ended (EndDialog). True
	// when the answer is the OK button, 0x5C1. Named by behavior; the CD
	// check's InsertCDDialog (0x479110) calls it.
	static bool InsertCDDialog(WideChar const * text);

	// (?) That dialog's procedure (0x623DA0, a __stdcall DLGPROC):
	// StandardWndProc first, its answer
	// when nonzero; otherwise a WM_COMMAND whose low word is 0x5C0 (cancel)
	// or 0x5C1 (OK) stores that word through the dialog's value (index 8;
	// unchecked: see FIX InsertCDAnswerNull). 0. Named by behavior.
	static std::intptr_t OPENYR_CALLBACK InsertCDDialogProc(void * dialog, unsigned message, std::uintptr_t wParam,
		std::intptr_t lParam);

	// YRpp's name: the ComboDropWin class (style 3, OwnerDraw::
	// ComboDropWindowHandler, its menu name its class name) and the NewEdit
	// class (style 0x83, OwnerDraw::NewEditDefaultHandler, no menu)
	// registered with the game's module (Game::hInstance), once
	// (OwnerDraw::ExtraClassesRegistered; RegisterClassA's answers are not
	// looked at).
	static void RegisterComboDropAndNewEditClasses();

	// The dialogs' common message handling (YRpp UI::StandardWndProc; a
	// __fastcall): nonzero when it handled the message. WM_DESTROY: the
	// dialog off the modeless list, Unsorted::WSDialogCount one less, the
	// focus to the game's window. WM_PAINT (a window in OwnerDraw::Dialogs):
	// SkipDraw only validates (1); otherwise OwnerDraw::Paint, and while
	// HasFadeAnimation is set control 0x71A is sent 0x4E2, the menu slides
	// out (DrawCampaignMenuTransition, closing) and the flag is cleared;
	// validated, 0. WM_ERASEBKGND 1; WM_DRAWITEM OwnerDraw::DrawItem, 1.
	// WM_NCHITTEST with a tooltip control (0x695): the text of the child
	// under the point (ChildWindowFromPointEx, skipping hidden ones; the
	// point unsigned and taken from the window's corner) asked of the
	// dialog with the child's answer to 0x4E8, then with -1, then its
	// string table label (GetTooltipStringLabel) read, and sent to the
	// tooltip (0x4B2), "" without a child. WM_INITDIALOG: WSDialogCount one
	// more; with an id (lParam points at a word) the controls are prepared
	// for drawing (the extra classes registered, PositionedDialog, the
	// NeedsControlImage, listbox and registration passes, ScaleControls,
	// SetDialogID), without one PrepareDialogChildControls, ScaleControls
	// and the element's DialogID 0; then the not-in-game resources (out of
	// the in-game frame), the four flags, the compact controls, layout band
	// 1 (its controls placed from 640 x 480) or band 2, the layout band and
	// draw-mode passes over the children, CenterWindow and the focus. 0x497:
	// 0x4A9 to itself (wParam the window, lParam 1). 0x4EC: the children's
	// transition-complete pass. WM_CTLCOLOR* (0x132-0x138): the black stock
	// brush. Everything else 0.
	static std::intptr_t StandardWndProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

	// (?) The dialog under `window` on the dialog stack: the stack is
	// searched from the top down, and the first entry holding `window`
	// above the bottom answers the window of the entry below it; null when
	// `window` is not there or only at the bottom. A __fastcall. Named by
	// behavior.
	static void * GetDialogBelow(void * window);

	// (?) Whether `window` is on the dialog stack (0x775910, a __fastcall;
	// no caller): the entries searched from the bottom up. Wave 26
	// (w26b11); named by behavior.
	static bool IsDialog(void * window);

	// (?) The dialog above `window` on the dialog stack (0x775970, a
	// __fastcall; no caller): the stack searched from the bottom up, the
	// first entry holding `window` below the top answers the window of the
	// entry above it; null when `window` is not there or only at the top.
	// Wave 26 (w26b11); named by behavior.
	static void * GetDialogAbove(void * window);

	// (?) DialogResult (0x775B30; no caller). Wave 26 (w26b11); named by
	// behavior.
	static int GetDialogResult();

	// The name of key word `key` written into `buffer`, as the keyboard
	// layout names it: `buffer` is made empty first, and with bit 0x800 of
	// `key` set nothing more. Otherwise "Alt" (bit 0x400), "Ctrl" (0x200)
	// and "Shift" (0x100), in that order, each followed by "+", then the
	// key (the low byte, a virtual key), and the whole widened byte by byte
	// into `buffer` (swprintf L"%hs"). Each name is GetKeyNameTextA of the
	// scan code (MapVirtualKeyA, type 0, of VK_MENU, VK_CONTROL, VK_SHIFT or
	// the key) moved to bits 16-23, with bits 0 and 25 set, into a buffer
	// of 32 bytes. Quirk kept: that buffer is shared by the asks and never
	// cleared, so an ask that writes nothing repeats the name before it
	// (the first such ask: empty here, the original's uninitialized stack).
	// A __fastcall (`key` in CX, `buffer` in EDX).
	static void GetKeyboardKeyString(unsigned short key, WideChar * buffer);

	// (?) Dialog `name` run to its end with procedure `proc` (a __fastcall:
	// `name` in ECX, `proc` in EDX, `startMovie` on the stack): BeginDialog
	// with parameter 0 (0 answered, nothing else, when no dialog is made);
	// the address of the answer word (0 to start) in the dialog's DWL_USER
	// (SetWindowLongA index 8), the dialog shown (SW_SHOWNORMAL) and
	// brought to the front, the input manager's DoSomething; with
	// `startMovie` StartDialogMovie on it. Then, until the word is not 0:
	// the message pump (Message_Pump), and in a campaign or skirmish
	// (SessionClass GameMode 0 or 5), in the lobby (InLobby) or while
	// Suspended the game's callback (Game::CallBack); otherwise, unless
	// the main loop is running already (Game::IsInMainLoop), one round of
	// it (Game::MainLoop), whose true answer also ends the wait. Last
	// EndDialog and the word answered. The input manager is called
	// unchecked (see FIX UIFocusNoInputManager). Named by behavior.
	static int RunModalDialog(char const * name, Platform::DialogProc proc, bool startMovie);

	// (?) `dialog`'s movie control (item 0x71A; nothing without one)
	// placed at the centre of a screen larger than 800 x 600 (x: half of
	// what RenderWidth is above 800, signed, else 0; y the same with
	// RenderHeight and 600; SetWindowPos with no size, z-order or redraw,
	// flags 0xD), sent 0x4E3 (wParam 1) and then 0x4E4 with the movie's
	// name in lParam: "Ra2ts_s" at a render width of exactly 640, else
	// "Ra2ts_l". A __fastcall (`dialog` in ECX). Named by behavior.
	static void StartDialogMovie(void * dialog);

	// (?) One open dialog of the dialog stack the dialog code keeps (the
	// window pushed by 0x775700, popped by 0x7757E0): its window and the
	// value given with it.
	struct DialogStackEntry
	{
		void * Window = nullptr; // +0x00
		int Value = 0;           // +0x04
	};

	// (?) The dialog stack, bottom first, DialogCount entries in use; 66
	// fit before the next of the executable's globals (0xB72F3C). The
	// window last pushed or uncovered is TopDialog. Named by behavior.
	static DialogStackEntry DialogStack[66]; // 0xB72D28
	static int DialogCount;                  // 0xB72F50
	static void * TopDialog;                 // 0xB72F44
	static int TopDialogValue;               // 0xB72F48  (?) the value pushed with TopDialog

	// (?) The modeless dialogs the message pump (0x5D4D50) offers each
	// message to (IsDialogMessageA). Named by behavior.
	static DynamicVectorClass<void *> ModelessDialogs; // 0xABFC90
	// (?) The module the game's dialog resources are loaded from (an
	// HMODULE the start-up code loads, FreeLibrary at shutdown); null until
	// then. Named by behavior; declared here until the start-up code
	// declares it (MERGE).
	static void * ResourceModule; // 0x89F974
};
