#pragma once

// OwnerDraw::DialogControl (RTTI name; vtable 0x7EF720, 4 bytes): what a
// dialog run to its end (UI::RunDialog, 0x6241F0) asks whether the dialog
// is done and what it answered. Its four slots after the destructor hold
// the shared return-zero stub 0x4C9150 in its vtable (pure in the
// executable): pure here. Wave 17a, shell pass. The run loop hands the
// control to the dialog procedure through UI::BeginDialog's parameter
// (a DWORD in the executable, pointer-sized here since wave 17b).
namespace OwnerDraw {

class DialogControl
{
public:
	// gamemd 0x624080 OwnerDraw::DialogControl::DialogControl()
	// (the vtable stored, `this` answered; inline in its subclasses)
	DialogControl() = default;

	// Slot 0 (+0x00). Nothing of its own.
	virtual ~DialogControl();

	// Slot 1 (+0x04), (?): the dialog `dialog` ends with `result`.
	virtual void End(void * dialog, int result) = 0;

	// Slot 2 (+0x08), (?): whether the dialog has ended.
	virtual bool IsDone() const = 0;

	// Slot 3 (+0x0C), (?): what the dialog answered.
	virtual int GetResult() const = 0;

	// Slot 4 (+0x10), (?): whether the run should stop before the dialog
	// has ended (asked before each round of messages).
	virtual bool ShouldStop() = 0;

	DialogControl(DialogControl const &) = delete;
	DialogControl & operator=(DialogControl const &) = delete;
};

// (?) Whether `window` takes typed text: a window of class "Edit" or
// "NewEdit"; a "ListBox" listed in OwnerDraw::Dialogs of control type 1;
// a "ComboBox" whose style is not CBS_DROPDOWNLIST (GetWindowLongA,
// GWL_STYLE, low two bits not 3). The class name is read into 0x80 bytes
// (GetClassNameA). A __fastcall (the window in ECX). Named by behavior.
bool IsTextInputControl(void * window);

// (?) `dialog`'s entry in Dialogs gets its byte at +0xD4 (YRpp
// Unknown_0D4) set, as SimpleDialogControl::End marks it; nothing for a
// dialog not in Dialogs. The dictionary's lookup is inline (0xAC1B00, hash
// 0xAC1B18). Two stack arguments (ret 8), `result` unused and ECX not
// read: an End without a control to keep the result. No caller and no
// vtable names it. Named by behavior.
void End_Dialog(void * dialog, int result);

} // namespace OwnerDraw
