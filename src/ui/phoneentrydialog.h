#pragma once

// The phone book entry editor (wave 24d, dialogs; PhoneEd.cpp in the
// executable's paths): the dialog 0xEF that edits one PhoneEntryType, its
// name, number and serial settings. PhoneBookDialogClass's add and edit
// buttons (0x631380, 0x631500) run it on an entry of their own. Named by
// behavior: no source names the class.
#include "session/sessionclass.h"

#include <cstdint>

class PhoneEntryDialog
{
public:
	// (?) The editor run on `entry`: false at once without one. Otherwise
	// the dialog 0xEF made (UI::BeginDialog with Dialog_Proc, 0) into
	// Window; with a dialog, Entry `entry`, Result -1, the editor the
	// dialog's DWL_USER, its controls set (Set_Controls), it focused, and
	// while Result is negative and UI::Updated is not true the dialog frame
	// refreshed (Refresh_Dialog_Frame(false)); the dialog ended. Whether
	// Result is 1 (OK) is answered; without a dialog Result is not set
	// (quirk kept: what the object held). Named by behavior.
	bool Run(PhoneEntryType * entry);

	// (?) The controls read into Entry (OK): the name (control 0x5E5,
	// message 0x4B3, at most 21 units) upper-cased (_wcsupr) or, when
	// empty, TXT_NONAME (PhoneEd.cpp line 0x2F5, wcscpy); the number
	// (0x5DF, 0x4B5, at most 21 bytes); with the custom radio button
	// (0x664) checked Settings copied into the entry's settings, else the
	// entry's Port 0, IRQ -1, Baud -1, DialMethod 0, InitStringIndex -1,
	// CallWaitStringIndex 3 and CallWaitString emptied (the rest kept).
	// Each step logged (Debug::Log, compiled out). Named by behavior.
	void Read_Controls();

	// (?) The controls set from Entry: the name (0x5E5, 0x4B2) and the
	// number (0x5DF, 0x4B4); Settings the entry's when its Port is not 0
	// and its IRQ and Baud are not -1 (the custom button 0x664 checked),
	// else the session's SerialDefaults (the default button 0x663 checked).
	// Named by behavior.
	void Set_Controls();

	// (?) The editor's dialog procedure (0x631760, a __stdcall DLGPROC the
	// ledger does not list; converted without a marker): StandardWndProc
	// first, its answer when not 0; the editor is the dialog's DWL_USER.
	// 0x497: both edits limited to 20 (EM_LIMITTEXT). WM_COMMAND: the name
	// (0x5E5) and number (0x5DF) edits trimmed (wcstrim, strtrim of at most
	// 0x40 units) on notification 0x501 or 0x200; OK (0x5E4, code 0)
	// Read_Controls and Result 1; cancel (0x5E3, code 0) Result 2; the
	// default (0x663) and custom (0x664) radio buttons, on a code other than
	// 0, checked against each other, and the custom one also hides the
	// dialog and runs the serial settings editor on Settings. Everything
	// answers 0. Named by behavior.
	static std::intptr_t Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

	void * Window = nullptr;          // +0x00  the dialog
	int Result = 0;                   // +0x04  -1 while the dialog runs, 1 OK, 2 cancel
	PhoneEntryType * Entry = nullptr; // +0x08
	SerialSettingsType Settings;      // +0x0C  the settings being edited (0x70 bytes)
};
