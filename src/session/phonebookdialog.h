#pragma once

// (?) The modem game's phone book dialog (the executable's source file
// PhoneEd.cpp): a small object on its caller's stack whose window is the
// dialog. Only its list's fill is converted (wave 22u, upper range); the
// dialog's run (0x630B90), its message handler (0x630EA0), the entry
// editor (0x6316E0) and the buttons (0x631380, 0x631500) are not. Named
// by behavior.
class PhoneBookDialogClass
{
public:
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

	void * Window = nullptr; // +0x00  the dialog
	int Result = 0;          // +0x04  -1 while the dialog runs
	bool Changed = false;    // +0x08  the phone book is saved (Write_Settings) when set
};
