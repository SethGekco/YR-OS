#pragma once

// (?) The serial settings editor (the executable's source file SerialEd.cpp;
// dialog 0xED): the port (or the registry's modem), the baud rate, the
// modem init strings, the call waiting string, tone or pulse dialing,
// compression and error correction of one SerialSettingsType. Its object
// lies on its callers' stacks (not constructed there); its run sets Window
// and Result itself and edits a copy of the settings, written back on OK.
// Its callers are PhoneEntryDialog::Dialog_Proc (0x631760) and 0x5EF4C0's
// code. Converted in wave 24d (dialogs); the dial buttons (0x6966D0) and
// the procedure's four edit callees in wave 25a. Named by behavior.
#include "platform/systemcall.h"
#include "session/sessionclass.h"

#include <cstdint>

class SerialSettingsDialog
{
public:
	// (?) The editor run on `settings`: Result -1, the dialog 0xED made
	// (UI::BeginDialog with Dialog_Proc, 0) into Window; with a dialog, the
	// object as its value (DWL_USER), the controls set from `settings`
	// (Set_Controls), the dialog focused, and the dialog frame refreshed
	// (Refresh_Dialog_Frame(false)) while Result is negative and
	// UI::Updated is not true; the dialog ended, and on OK (Result 1) the
	// copy (Settings, 0x70 bytes) written back to `settings`. Whether
	// Result is 1; without a dialog false (Result -1). Named by behavior.
	bool Run(SerialSettingsType * settings);

	// (?) The dialog's procedure (0x695760, not in the ledger; no marker):
	// UI::StandardWndProc first (its answer when not 0), the object from
	// the dialog's value. 0x497: the edits 0x65D, 0x65F and 0x65A limited
	// (EM_LIMITTEXT 0x28, 0x3E and 0xF; each when there, looked up on the
	// dialog). WM_COMMAND (the controls named are the dialog's; "the
	// control" is lParam):
	//   OK (1, code 0): Result 1 when Read_Controls is true; cancel (2,
	//   code 0): Result 2.
	//   0x3EA, 0x3EB (any code but 0): the control checked (BM_SETCHECK 1).
	//   0x65B, 0x65C (any code but 0): the control checked and the other
	//   one unchecked (the radio pair pulse / tone).
	//   The port combo 0x657 and the call waiting combo 0x659
	//   (CBN_SELCHANGE): when the selected item's data is the custom one (4
	//   and 3), its text (0x4BD) read into Text and its edit (0x65F, 0x65A;
	//   looked up on Window) shown, enabled, given the text after the first
	//   '-' (trimmed; "" without one; 0x4B4) and focused; another item
	//   takes the focus away (SetFocus(null)).
	//   The call waiting edit 0x65A (codes 0x200 and 0x501): hidden,
	//   disabled, read (0x4B5, 0x10) into Text (ended at 0xF, trimmed,
	//   upper-cased) and handed to Set_Custom_Item(0x659, 3, Text).
	//   The custom port edit 0x65F (0x200, 0x501): Custom_Port_Edited.
	//   The init string edit 0x65D (0x501) and the add button 0x661 (code
	//   0): Add_Init_String; the remove button 0x660 (code 0):
	//   Remove_Init_String.
	//   The init string list 0x65E (LBN_DBLCLK): with rows and a selection,
	//   the selected row's text (0x4B7) read into Text, put in the edit
	//   0x65D (looked up on the dialog; 0x4B4) and the edit focused.
	// Everything answers 0. Named by behavior.
	static std::intptr_t OPENYR_CALLBACK Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

	// (?) OK: the controls read into Settings (each when its control is
	// there) and the port tried. The port combo (0x657): Port 1 and no
	// modem name first, then by the selected item's data 0x3F8, 0x2F8,
	// 0x3E8, 0x2E8 for 0 to 3; for 4 (custom) the item's text read into
	// Text (ended at 0x3E) and the modem name the text after its first '-'
	// (none without one); for any other (a modem, or none selected) the
	// item's text, ended at 0x3E, the modem name. The baud combo (0x658):
	// Baud scanned ("%d", swscanf) from the baud texts by the selected
	// item's data (unchecked). The init string list (0x65E): its selection,
	// or -1 for none or no init strings. The call waiting combo (0x659):
	// its selected item's data the CallWaitStringIndex, the string empty,
	// and for 3 (custom) the item's text (ended at 0xF) after its first '-'
	// when it has one. DialMethod 1 when the pulse button (0x65B) is
	// checked (BM_GETCHECK 1), else 0; ErrorCorrection (0x3EA) and
	// Compression (0x3EB) whether their buttons are checked. The debug log
	// lines (0x4068E0) are compiled out. Then the port tried
	// (NullModemClass::Instance's Detect_Port): true when it answers 0;
	// for 1 and 2 a box (WWMessageBox, caption " ", one button TXT_OK)
	// with TXT_UNABLE_TO_OPEN_PORT or TXT_IRQ_ALREADY_IN_USE, and false;
	// false for any other. Named by behavior.
	bool Read_Controls();

	// (?) The controls set from `settings`: a copy kept in Settings (0x70
	// bytes) with Port 0 made 0x2F8, IRQ -1 made 3 and Baud -1 made 0xE100
	// (57,600); the port and baud combos filled (Fill_Ports, Fill_Bauds);
	// the call waiting combo (0x659) emptied and given the session's four
	// WaitTexts (unchecked; 0x4C2, the item data 0 to 3) and the item of
	// data CallWaitStringIndex selected (ComboData::Find from -1); the tone
	// button (0x65C) checked when DialMethod is 0, the pulse button (0x65B)
	// when it is not; with no init strings in the session, "ATZ" (a new
	// 8-byte string) added to them (lost when the list may not grow) and
	// InitStringIndex 0; the init string list filled (Fill_Init_Strings);
	// the compression (0x3EB) and error correction (0x3EA) buttons checked
	// from `settings` itself. Each control when there. Named by behavior.
	void Set_Controls(SerialSettingsType const * settings);

	// (?) The port combo (0x657; nothing without it): emptied; TXT_COM1 to
	// TXT_COM4 added (0x4C2) with the data 0 to 3; ModemCount 0 and each of
	// the registry's modems 0 to 9 that has a name (ModemRegistry, an
	// entry made and freed for each; nothing when operator new fails) has
	// its name copied into ModemNames (strncpy, 0x3F bytes) and added
	// (0x4BC) with the data ModemCount + 5; then TXT_CUSTOM (copied into a
	// buffer of 0x80 units, unbounded: see FIX serial-text-bound) with the
	// data 4; the first item selected. Then the item of Settings: by
	// ModemName when it has one (the item of that text, 0x4B8 from -1;
	// else the custom item replaced by "TXT_CUSTOM name", the "%s %hs" of
	// both, keeping the data 4), else by Port (0x3F8, 0x2F8, 0x3E8, 0x2E8:
	// the data 0 to 3; another the custom item replaced by "TXT_CUSTOM
	// port", "%s %x") - selected (CB_SETCURSEL; -1 when the custom item is
	// not there, nothing then replaced). Named by behavior.
	void Fill_Ports();

	// (?) The baud combo (0x658; nothing without it): emptied, the six
	// rates 14,400 to 115,200 added (0x4C2) with the data 0 to 5, and the
	// item of Settings' Baud selected (ComboData::Find from -1): 14,400 0,
	// 19,200 1, 28,800 2, 57,600 4, 115,200 5, any other (38,400 among
	// them) 3. Named by behavior.
	void Fill_Bauds();

	// (?) The init string list (0x65E; nothing without it): emptied, each
	// of the session's InitStrings added (0x4C8); InitStringIndex -1 for an
	// empty list or one below -1, 0 for one past the end; selected
	// (LB_SETCURSEL) unless it is -1. Named by behavior.
	void Fill_Init_Strings();

	// (?) The dial buttons from Settings (0x6966D0; nothing in the
	// executable calls it, Set_Controls has the same lines in line): the
	// tone button (0x65C) checked when DialMethod is 0, the pulse button
	// (0x65B) when it is not (BM_SETCHECK; each when there). Named by
	// behavior.
	void Set_Dial_Buttons();

	// (?) The call waiting combo (0x659) filled (0x696590; nothing in the
	// executable calls it, Set_Controls has the same lines in line):
	// emptied (CB_RESETCONTENT), the session's four WaitTexts added (0x4C2,
	// read unchecked, the list's items read again each round) with the
	// data 0 to 3, and the item of the data CallWaitStringIndex selected
	// (ComboData::Find from -1; CB_SETCURSEL). Nothing without the combo.
	// Named by behavior.
	void Fill_Call_Waiting();

	// (?) The custom edit `id` shown for the item read into Text
	// (0x696740; nothing in the executable calls it, the procedure has the
	// same lines in line): shown, enabled, given the text after Text's
	// first '-' (trimmed in place) or "" (0x4B4) and focused. Nothing
	// without the edit. Named by behavior.
	void Show_Custom_Edit(int id);

	// (?) The combo `id`'s item of data `data` (ComboData::Find from -1;
	// nothing without the combo) given `text`: its text read (0x4BD, into
	// a buffer of 0x80 bytes); nothing without a '-' in it or when the
	// text after the first '-' (untrimmed) is `text` (_stricmp). Otherwise
	// TXT_CUSTOM (sprintf "%ls ", narrowed) with `text` after it (strcat,
	// unbounded: see FIX SerialCustomItemBound) replaces the item: the old
	// one deleted (CB_DELETESTRING), the new one added (0x4BC) with the
	// data `data` and selected. Named by behavior.
	void Set_Custom_Item(int id, int data, char const * text);

	// (?) The custom port edit (0x65F) left: nothing without the port
	// combo (0x657) or the edit. The edit hidden and disabled and its text
	// read (0x4B5, 0x40) into Text (ended at 0x3F, trimmed, upper-cased).
	// "3F8", "2F8", "3E8", "2E8" (_stricmp) and "COM1" to "COM4" (the first
	// three characters by strncmp, then the fourth) select the item of the
	// data 0 to 3 (ComboData::Find from -1; CB_SETCURSEL). "COM" with a
	// fourth character from '5' to '9' is cut after it; any other fourth
	// character (a signed byte at or below '0' or above '9', the end among
	// them) shows a box (TXT_INVALID_PORT_ADDRESS, as Read_Controls' boxes)
	// and nothing more. The rest goes to the custom item: Set_Custom_Item
	// (0x657, 4, Text). Named by behavior.
	void Custom_Port_Edited();

	// (?) The call waiting edit (0x65A) left (0x696950, between
	// Custom_Port_Edited and Set_Custom_Item; the ledger has no function
	// there, nothing calls it, the procedure has the same lines in line):
	// nothing without the edit. The edit hidden and disabled, its text
	// read (0x4B5, 0x10) into Text (ended at 0xF, trimmed, upper-cased)
	// and given to the custom item: Set_Custom_Item(0x659, 3, Text). Named
	// by behavior.
	void Custom_Wait_Edited();

	// (?) The init string edit's (0x65D) text added to the list (0x65E):
	// nothing without both. The text read (0x4B5, 0x80) into Text, the
	// edit emptied (0x4B4 ""), the text trimmed; nothing more when it is
	// empty. Upper-cased, it is looked for (0x4C4 from -1); a row that has
	// it is selected. Otherwise a copy (a new block of 0x29 bytes, strcpy
	// unbounded: see FIX SerialInitStringBound; the answer used unchecked)
	// added to the list (0x4C8; nothing more, the copy lost, when that
	// answers -1) and to the session's InitStrings (AddItem in line; a full
	// list that may not grow keeps it out) and its row selected. Selected:
	// LB_SETCURSEL, LB_SETTOPINDEX (0x197) and InitStringIndex. Named by
	// behavior.
	void Add_Init_String();

	// (?) The init string list's (0x65E) selected row removed: nothing
	// without the list, rows or a selection. The row deleted
	// (LB_DELETESTRING) and the session's InitStrings item of that index
	// taken out (RemoveItem in line; the string is not freed); the same
	// index selected again, or the one before it when it was the last row
	// (-1 for none left): LB_SETCURSEL, LB_SETTOPINDEX and
	// InitStringIndex. Named by behavior.
	void Remove_Init_String();

	void * Window = nullptr;        // +0x00  the dialog
	int Result = 0;                 // +0x04  -1 while the dialog runs, 1 OK, 2 cancel
	char Text[0x80] = {};           // +0x08  a control's text as last read
	SerialSettingsType Settings;    // +0x88  the settings being edited (0x70 bytes)
	int ModemCount = 0;             // +0xF8  the registry's modems in the port combo
	char ModemNames[10][0x3F] = {}; // +0xFC  their names (strncpy: not ended when 0x3F long)
};
