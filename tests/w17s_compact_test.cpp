// The controls of the compact dialogs set up (wave 17a, shell pass).
// VERIFIES 0x60AAB0
//
// Expected values by hand from the disassembly. The windows are those of
// tests/w17s_dialogworld.h (OwnerDraw::Dialogs as one bucket); the class
// names come from a handler. Window 0 is the parent dialog, the others its
// controls.
#include "ui/ownerdraw.h"

#include "ui/dialogshims.h"
#include "w17s_dialogworld.h"

#include <cstdio>
#include <cstring>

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

int ClassName(void * window, char * buffer, int size)
{
	for (int i = 0; i < W17s::WindowCount; ++i) {
		if (window == W17s::Handle(i)) {
			std::strncpy(buffer, classNames[i] != nullptr ? classNames[i] : "", static_cast<std::size_t>(size));
			return static_cast<int>(std::strlen(buffer));
		}
	}
	return 0;
}

// The world: window 0 the dialog (in Dialogs as `dialogID` unless it is
// -1), window 1 a control with id `id` and class `name` (in Dialogs unless
// `listed` is false), its fields set to 0x77 first.
struct World
{
	OwnerDrawDialogElement * Dialog = nullptr;
	OwnerDrawDialogElement * Control = nullptr;
};

World Make(int dialogID, int id, char const * name, bool listed = true)
{
	W17s::Reset();
	Platform::ClassNameHandler = &ClassName;
	World world;
	if (dialogID != -1) {
		world.Dialog = &W17s::Enter(0);
		world.Dialog->DialogID = dialogID;
		world.Dialog->SetLayoutBand(1);
	}
	W17s::Windows[1].Parent = W17s::Handle(0);
	W17s::Windows[1].ID = id;
	classNames[1] = name;
	if (listed) {
		world.Control = &W17s::Enter(1);
		world.Control->ControlType = 0;
		world.Control->SetExtraWidth(0x77);
		world.Control->SetAlpha(0x77);
	}
	return world;
}

int Run()
{
	return OwnerDraw::InitCompactDialogControlsProc(W17s::Handle(1), 0);
}

// The extra width a control of `dialogID` with id `id` gets.
int ExtraWidthOf(int dialogID, int id)
{
	World const world = Make(dialogID, id, "Static");
	Run();
	return world.Control->ExtraWidth();
}

void TestExtraWidth()
{
	// 0x71C of the 0x71C dialogs: 0x25 (first, middle and last of them).
	Check("width: 0x94", ExtraWidthOf(0x94, 0x71C) == 0x25);
	Check("width: 0x2BC", ExtraWidthOf(0x2BC, 0x71C) == 0x25);
	Check("width: 0xBC7", ExtraWidthOf(0xBC7, 0x71C) == 0x25);
	Check("width: 0x94, another control", ExtraWidthOf(0x94, 0x6EC) == 0);
	// 0x6EC and 0x5A8 of the six: 0xE.
	Check("width: 0xBC 0x6EC", ExtraWidthOf(0xBC, 0x6EC) == 0xE);
	Check("width: 0x102 0x5A8", ExtraWidthOf(0x102, 0x5A8) == 0xE);
	Check("width: 0xC9 0x71C", ExtraWidthOf(0xC9, 0x71C) == 0);
	// 0xBC6 is on both lists.
	Check("width: 0xBC6 0x71C", ExtraWidthOf(0xBC6, 0x71C) == 0x25);
	Check("width: 0xBC6 0x6EC", ExtraWidthOf(0xBC6, 0x6EC) == 0xE);
	Check("width: 0xBC6 0x5A8", ExtraWidthOf(0xBC6, 0x5A8) == 0xE);
	Check("width: 0xBC6 0x694", ExtraWidthOf(0xBC6, 0x694) == 0);
	// A parent not in Dialogs: DialogID 0.
	Check("width: no parent entry", ExtraWidthOf(-1, 0x71C) == 0);
}

void TestCompact()
{
	// A dialog that is not compact: band and alpha as they were, alpha 0.
	World world = Make(0x94, 0x71C, "Edit");
	Check("plain: goes on", Run() == 1);
	Check("plain: width and no alpha", world.Control->ExtraWidth() == 0x25 && world.Control->Alpha() == 0);
	Check("plain: band kept", world.Dialog->LayoutBand() == 1);

	// The compact dialogs: band 2, a text input 0xC0.
	int const compact[] = {
		0x10D, 0xD9, 0xF0, 0xCE, 0x120, 0x121, 0x115, 0xD3, 0xCF, 0x11F, 0xC3, 0x11B, 0xE1, 0x11E, 0xC4, 0x130,
		0xD0, 0xFC, 0x126,
	};
	for (int dialogID : compact) {
		world = Make(dialogID, 0x400, "Edit");
		Run();
		if (world.Dialog->LayoutBand() != 2 || world.Control->Alpha() != 0xC0 || world.Control->ExtraWidth() != 0) {
			std::printf("compact 0x%X: band %d alpha %d width %d\n", dialogID, world.Dialog->LayoutBand(),
				world.Control->Alpha(), world.Control->ExtraWidth());
			Check("compact: an edit", false);
		}
	}
	Check("compact: next to the list", [] {
		World const near = Make(0x10E, 0x400, "Edit");
		Run();
		return near.Dialog->LayoutBand() == 1 && near.Control->Alpha() == 0;
	}());

	world = Make(0x10D, 0x400, "NewEdit");
	Run();
	Check("compact: a new edit", world.Control->Alpha() == 0xC0);
	world = Make(0x10D, 0x400, "Button");
	Run();
	Check("compact: a button", world.Control->Alpha() == 0 && world.Dialog->LayoutBand() == 2);
	world = Make(0x10D, 0x400, "ListBox");
	world.Control->ControlType = 1;
	Run();
	Check("compact: a list box of type 1", world.Control->Alpha() == 0xC0);
	world = Make(0x10D, 0x400, "ListBox");
	world.Control->ControlType = 2;
	Run();
	Check("compact: a list box of type 2", world.Control->Alpha() == 0);
	world = Make(0x10D, 0x400, "ComboBox");
	W17s::Windows[1].Style = 0x50010003;
	Run();
	Check("compact: a drop-down list", world.Control->Alpha() == 0);
	world = Make(0x10D, 0x400, "ComboBox");
	W17s::Windows[1].Style = 0x50010002;
	Run();
	Check("compact: a drop-down combo box", world.Control->Alpha() == 0xC0);

	// A control not in Dialogs: nothing, not even the parent's band (its
	// parent is asked first all the same).
	world = Make(0x10D, 0x400, "Edit", false);
	Check("unlisted: goes on", Run() == 1);
	Check("unlisted: the band kept", world.Dialog->LayoutBand() == 1);
	Check("unlisted: the parent asked", W17s::ParentAsked.size() == 1 && W17s::ParentAsked[0] == W17s::Handle(1));

	// A parent not in Dialogs: alpha 0.
	world = Make(-1, 0x400, "Edit");
	Run();
	Check("no parent entry: no alpha", world.Control->Alpha() == 0 && world.Control->ExtraWidth() == 0);
}

} // namespace

int main()
{
	TestExtraWidth();
	TestCompact();
	Platform::ClassNameHandler = nullptr;
	W17s::Uninstall();
	if (failures == 0) {
		std::printf("w17s_compact_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
