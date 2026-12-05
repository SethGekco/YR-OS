#include "ui/dialogcontrolclass.h"

#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/simpledialogcontrol.h"

#include <cstring>

namespace OwnerDraw {

// gamemd 0x624090 OwnerDraw::DialogControl::~DialogControl()
// gamemd 0x6244A0 OwnerDraw::DialogControl::~DialogControl() (deleting)
// (0x624090 is the plain body: the vtable put back, no call reaching it.)
DialogControl::~DialogControl() = default;

// gamemd 0x6240A0 OwnerDraw::End_Dialog(HWND, int) (?)
void End_Dialog(void * dialog, int result)
{
	(void)result; // not read
	// The dictionary's lookup inline (0xAC1B00).
	if (OwnerDrawDialogElement * const element = Dialogs.Find(dialog)) {
		element->SetUnknown0D4(true); // +0xD4
	}
}

// gamemd 0x624110 OwnerDraw::SimpleDialogControl::SimpleDialogControl() (?)
SimpleDialogControl::SimpleDialogControl()
	: ResultValue(0), Done(false)
{
}

// gamemd 0x624130 OwnerDraw::SimpleDialogControl::~SimpleDialogControl() (?)
// gamemd 0x6244C0 OwnerDraw::SimpleDialogControl::~SimpleDialogControl() (deleting)
SimpleDialogControl::~SimpleDialogControl() = default;

// gamemd 0x624140 OwnerDraw::SimpleDialogControl::End(HWND, int) (?)
void SimpleDialogControl::End(void * dialog, int result)
{
	ResultValue = result; // +0x04
	// The dictionary's lookup inline (0xAC1B00).
	if (OwnerDrawDialogElement * const element = Dialogs.Find(dialog)) {
		element->SetUnknown0D4(true); // +0xD4
	}
	Done = true; // +0x08
}

// gamemd 0x6241C0 OwnerDraw::SimpleDialogControl::IsDone() const (?)
bool SimpleDialogControl::IsDone() const
{
	return Done;
}

// gamemd 0x6241D0 OwnerDraw::SimpleDialogControl::GetResult() const (?)
int SimpleDialogControl::GetResult() const
{
	return ResultValue;
}

// gamemd 0x6241E0 OwnerDraw::SimpleDialogControl::ShouldStop() (?)
bool SimpleDialogControl::ShouldStop()
{
	return false;
}

// gamemd 0x6242B0 OwnerDraw::IsTextInputControl(HWND) (?)
// (Converted from the disassembly before the ledger listed it, wave 25b
// gave it its marker.)
bool IsTextInputControl(void * window)
{
	// FIX IsTextInputClassUnset: in IsTextInputControl (0x6242B0) the
	// executable compares what its stack held (garbage C++ cannot
	// reproduce) when GetClassNameA writes nothing; this starts the
	// buffer empty.
	char name[0x80];
	if constexpr (Fixes::Enabled) {
		name[0] = '\0';
	}
	Platform::Get_Class_Name(window, name, 0x80); // 0x7E14DC; its answer not read
	if (std::strcmp(name, "Edit") == 0 || std::strcmp(name, "NewEdit") == 0) { // 0x833728, 0x833720
		return true;
	}
	if (std::strcmp(name, "ListBox") == 0) { // 0x833718
		// The dictionary's lookup inline; a list box not listed goes on to
		// the next test (which it fails).
		if (OwnerDrawDialogElement const * const element = Dialogs.Find(window)) {
			return element->ControlType == 1; // +0x68
		}
	}
	if (std::strcmp(name, "ComboBox") == 0) { // 0x83370C
		return (Platform::Get_Window_Long(window, -16) & 3) != 3; // 0x7E1474; GWL_STYLE, CBS_DROPDOWNLIST
	}
	return false;
}

} // namespace OwnerDraw
