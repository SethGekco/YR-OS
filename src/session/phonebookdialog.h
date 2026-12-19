#pragma once

// (?) The modem game's phone book dialog (the executable's source file
// PhoneEd.cpp; dialog 0xEE): a small object on its caller's stack whose
// window is the dialog. Its list's fill (wave 22u, upper range), its run,
// procedure and buttons (wave 24d). Named by behavior.
#include "platform/systemcall.h"
#include <cstdint>

class PhoneBookDialogClass
{
public:
	// (?) The dialog 0xEE made (UI::BeginDialog with Dialog_Proc, 0) into
	// Window; with a dialog, Changed clear, Result -1, the object as the
	// dialog's value (DWL_USER), the list filled (Fill_List), the dialog
	// focused, and the dialog frame refreshed (Refresh_Dialog_Frame(false))
	// while Result is negative and UI::Updated is not true; the dialog
	// ended, and the session's settings written (Write_Settings) when
	// Changed. Whether Result is 1 (OK); without a dialog Result is not set
	// (whatever it held answers: quirk kept). Named by behavior.
	bool Run();

	// (?) OK (control 1): the number edit's text (0x5E5, 0x4B5 with 0x15)
	// read into Number and the list's selection into PhoneIndex
	// (LB_GETCURSEL). True when the selected entry has that number (strcmp).
	// Otherwise false for an empty number; else a new entry (operator new,
	// 0xB0 bytes) named TXT_NONAME (wcscpy, unbounded) with the number
	// (strcpy), the default settings (Port 0, IRQ -1, Baud -1, tone,
	// InitStringIndex -1, CallWaitStringIndex 3, no call waiting string)
	// added to the phone book (AddItem in line), the list filled again,
	// Changed set, PhoneIndex the entry's place in the book (-1 when not
	// there) and true. Named by behavior.
	bool Choose_Number();

	// (?) Add (0x661): a new entry (as Choose_Number's, the name and the
	// number empty); the dialog hidden (ShowWindow 0) and the game's window
	// updated, the entry editor run on it (PhoneEntryDialog::Run, an editor
	// on the stack). On OK the entry added to the book, Changed set, the
	// list filled again, PhoneIndex the entry's place, and when it is there
	// the list's row selected (each control when there: LB_SETCURSEL, the
	// number to 0x5E5 with 0x4B4); else the entry freed. The dialog shown
	// again (ShowWindow 5). Nothing more when operator new fails. Named by
	// behavior.
	void Add_Entry();

	// (?) Edit (0x5E4): PhoneIndex the list's selection when there is a
	// list (else as it was); with one, a copy of that entry (0xB0 bytes)
	// edited as Add_Entry's (the dialog hidden around the editor). On OK
	// Changed set, the copy put back over the entry, the list filled again,
	// PhoneIndex the entry's place and, when it is there, its row selected
	// (LB_SETCURSEL to the list asked first, not checked again) and its
	// number put in 0x5E5 when there. The dialog shown again and the copy
	// freed. Named by behavior.
	void Edit_Entry();

	// (?) The phone book shown in the dialog's list (control 0x5E0, an
	// owner-drawn list): emptied (LB_RESETCONTENT), SessionClass's
	// PhoneBook sorted when it has two or more entries (CRT_qsort; by name,
	// wide, then by number, narrow, both case-sensitive), and a row per
	// entry: its name (at most 20 characters; " " when empty) added with
	// message 0x4CD, then the number (" " when empty) in column 0x96 and
	// the baud rate ("%d", or "[TXT_DEFAULT]" for -1) in column 0x113
	// (message 0x4A8 with a cell of kind 1). Then PhoneIndex is held to
	// the list: -1 for an empty list or one below -1, 0 for one past the
	// end; that row is selected (LB_SETCURSEL) and its number put in
	// control 0x5E5 (message 0x4B4) unless PhoneIndex is -1. Nothing
	// without the list. Named by behavior.
	void Fill_List();

	// (?) The list's selection shown (0x631300, a __thiscall; the
	// procedure has it in line for the list's LBN_SELCHANGE): with the list
	// (0x5E0) there and rows in it (LB_GETCOUNT above 0), PhoneIndex the
	// selection (LB_GETCURSEL); when that is not negative the entry's
	// number put in the number edit (0x5E5, message 0x4B4; the edit not
	// checked for null) and the edit focused. Named by behavior.
	void Show_Selected();

	// (?) The selected entry deleted (0x631640, a __thiscall; the procedure
	// has it in line for the delete button 0x53B): with the list there,
	// PhoneIndex the selection; when that is not negative the entry taken
	// out of the book (the items after it moved down; the entry is not
	// freed: quirk kept), Changed set, the list filled again and, when
	// PhoneIndex is then -1, the number edit emptied. Named by behavior.
	void Delete_Entry();

	// (?) The dialog's procedure (0x630C10):
	// UI::StandardWndProc first (its answer when not 0), the object from
	// the dialog's value. 0x497: the number edit limited to 20 (EM_LIMITTEXT)
	// and the list's three columns set (0x4A6: 0x90 wide at 2, 0x79 at
	// 0x96, 0 at 0x113). WM_COMMAND, each on code 0 unless said: OK (1)
	// Result 1 when Choose_Number is true; cancel (2) Result 2; delete
	// (0x53B) Delete_Entry; the list (0x5E0, LBN_SELCHANGE) Show_Selected;
	// edit (0x5E4)
	// Edit_Entry; add (0x661) Add_Entry. The controls are looked up on
	// Window. Everything answers 0.
	static std::intptr_t OPENYR_CALLBACK Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

	void * Window = nullptr; // +0x00  the dialog
	int Result = 0;          // +0x04  -1 while the dialog runs
	bool Changed = false;    // +0x08  the phone book is saved (Write_Settings) when set
	char Number[0x15] = {};  // +0x09  the number edit's text as OK read it
};
