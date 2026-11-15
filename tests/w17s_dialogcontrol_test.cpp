// The dialog controls and the text-input test (wave 17a, shell pass).
// VERIFIES 0x6244A0
// VERIFIES 0x624110
// VERIFIES 0x624130
// VERIFIES 0x6244C0
// VERIFIES 0x624140
// VERIFIES 0x6241C0
// VERIFIES 0x6241D0
// VERIFIES 0x6241E0
//
// The text-input test (0x6242B0) is not in the ledger's function list and
// is checked here without a VERIFIES line. Expected values by hand from
// the disassembly. The windows are those of
// tests/w17s_dialogworld.h (OwnerDraw::Dialogs as one bucket); the class
// names come from a handler.
#include "ui/simpledialogcontrol.h"

#include "ui/dialogshims.h"
#include "w17s_dialogworld.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

// Window i's class name.
char const * classNames[W17s::WindowCount] = {};
int classAsks = 0;
int classSize = 0;

// A control that counts its destruction (through the base's virtual
// destructor).
int destroyed = 0;
struct Counted : OwnerDraw::SimpleDialogControl
{
	~Counted() override { ++destroyed; }
};

void TestSimple()
{
	// The constructor: no result, not done (over bytes of 0xEE).
	alignas(OwnerDraw::SimpleDialogControl) unsigned char raw[sizeof(OwnerDraw::SimpleDialogControl)];
	std::memset(raw, 0xEE, sizeof raw);
	auto * const made = new (raw) OwnerDraw::SimpleDialogControl;
	Check("simple: made", made->ResultValue == 0 && !made->Done);
	OwnerDraw::DialogControl * const control = made;
	Check("simple: not done, no result, never stops", !control->IsDone() && control->GetResult() == 0
		&& !control->ShouldStop());

	// End for a listed dialog: its element marked, the result kept, done.
	W17s::Reset();
	OwnerDrawDialogElement & first = W17s::Enter(0);
	OwnerDrawDialogElement & second = W17s::Enter(1);
	control->End(W17s::Handle(1), 7);
	Check("simple: ended", control->IsDone() && control->GetResult() == 7 && made->ResultValue == 7 && made->Done);
	Check("simple: the dialog's element marked", second.Unknown0D4() && !first.Unknown0D4());
	Check("simple: still not stopping", !control->ShouldStop());

	// A dialog not listed, and no dialogs at all: only the control.
	auto * const other = new OwnerDraw::SimpleDialogControl;
	other->End(W17s::Handle(2), -3);
	Check("simple: unlisted", other->Done && other->ResultValue == -3 && !first.Unknown0D4());
	OwnerDraw::Dialogs.Count = 0;
	other->Done = false;
	other->End(W17s::Handle(0), 4);
	Check("simple: no dialogs", other->Done && other->ResultValue == 4 && !first.Unknown0D4());
	delete other;
	made->~SimpleDialogControl();

	// Deleted through the base: the derived destructor runs.
	OwnerDraw::DialogControl * const counted = new Counted;
	delete counted;
	Check("simple: deleted through the base", destroyed == 1);
	W17s::Uninstall();
}

bool Typed(int index, char const * name)
{
	classNames[index] = name;
	return OwnerDraw::IsTextInputControl(W17s::Handle(index));
}

void TestTextInput()
{
	W17s::Reset();
	Platform::ClassNameHandler = [](void * window, char * buffer, int size) {
		++classAsks;
		classSize = size;
		for (int i = 0; i < W17s::WindowCount; ++i) {
			if (window == W17s::Handle(i)) {
				std::strncpy(buffer, classNames[i] != nullptr ? classNames[i] : "", static_cast<std::size_t>(size));
				return static_cast<int>(std::strlen(buffer));
			}
		}
		return 0;
	};
	Check("input: Edit", Typed(0, "Edit") && classSize == 0x80);
	Check("input: NewEdit", Typed(0, "NewEdit"));
	Check("input: the names are exact", !Typed(0, "EDIT") && !Typed(0, "Edit2"));
	Check("input: a button", !Typed(0, "Button"));

	// A list box: by its element's control type; one not listed is not.
	OwnerDrawDialogElement & typed = W17s::Enter(1);
	typed.ControlType = 1;
	OwnerDrawDialogElement & plain = W17s::Enter(2);
	plain.ControlType = 2;
	Check("input: a list box of type 1", Typed(1, "ListBox"));
	Check("input: a list box of type 2", !Typed(2, "ListBox"));
	Check("input: a list box not listed", !Typed(3, "ListBox"));

	// A combo box: unless its style's low bits are 3 (CBS_DROPDOWNLIST).
	W17s::Windows[4].Style = 0x50010002; // CBS_DROPDOWN
	Check("input: a drop-down combo box", Typed(4, "ComboBox"));
	W17s::Windows[4].Style = 0x50010003;
	Check("input: a drop-down list", !Typed(4, "ComboBox"));
	W17s::Windows[4].Style = 0x1;
	Check("input: a simple combo box", Typed(4, "ComboBox"));
	// Listed or not, a combo box goes by its style.
	OwnerDrawDialogElement & combo = W17s::Enter(5);
	combo.ControlType = 1;
	W17s::Windows[5].Style = 3;
	Check("input: a listed drop-down list", !Typed(5, "ComboBox"));

	// No class name (the shim's empty answer): not.
	Platform::ClassNameHandler = nullptr;
	Check("input: no class", !OwnerDraw::IsTextInputControl(W17s::Handle(0)));
	W17s::Uninstall();
}

} // namespace

int main()
{
	TestSimple();
	TestTextInput();
	if (failures == 0) {
		std::printf("w17s_dialogcontrol_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
