// The "insert the disc" dialog (wave 22a foundation): UI::InsertCDDialog
// (0x623CD0) and its procedure (0x623DA0, not in the ledger), through the
// platform handlers of tests/w22a_cddialog.h. The main loop is never run:
// the cases stay in a campaign or a skirmish, or in a multiplayer game
// whose main loop is already running (Game::InMainLoop). Expected values
// by hand from the disassembly.
// VERIFIES 0x623CD0
// VERIFIES 0x623DA0
#include "w24u_b_standins.h"
#include "w22a_cddialog.h"

#include "game/mainloop.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "ui/ui.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

WideChar const Message[] = u"Insert";

void Reset()
{
	for (UI::DialogStackEntry & entry : UI::DialogStack) {
		entry = UI::DialogStackEntry{};
	}
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	UI::TopDialogValue = 0;
	UI::ModelessDialogs.Clear();
}

void TestDialog()
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;

	// OK: true; the text went to 0x5B0, the dialog 0x10D was on the stack
	// while it waited and is gone after.
	Reset();
	int valueDuring = -2;
	int topDuring = 0;
	W22aCD::Install([&] {
		valueDuring = *reinterpret_cast<int *>(W22aCD::Value);
		topDuring = UI::TopDialogValue;
		return 0x5C1;
	});
	Check("OK: true", UI::InsertCDDialog(Message));
	Check("OK: one dialog, pressed once, ended", W22aCD::Made == 1 && W22aCD::Presses == 1 && W22aCD::Destroyed == 1);
	Check("OK: the text", W22aCD::Text == Message);
	Check("OK: the answer started at -1, template 0x10D", valueDuring == -1 && topDuring == 0x10D);
	Check("OK: the stack empty again", UI::DialogCount == 0 && UI::TopDialog == nullptr);

	// Cancel: false.
	Reset();
	W22aCD::Install([] { return 0x5C0; });
	Check("cancel: false", !UI::InsertCDDialog(Message) && W22aCD::Destroyed == 1);

	// A skirmish waits the same way.
	session.GameMode = 5;
	Reset();
	W22aCD::Install([] { return 0x5C1; });
	Check("skirmish: OK", UI::InsertCDDialog(Message));
	session.GameMode = 0;

	// Another game with its main loop running: only the pump.
	session.GameMode = 3;
	bool const savedInLoop = Game::InMainLoop;
	Game::InMainLoop = true;
	Reset();
	W22aCD::Install([] { return 0x5C1; });
	Check("main loop running: OK", UI::InsertCDDialog(Message));
	Game::InMainLoop = savedInLoop;
	session.GameMode = 0;

	// No template: no dialog, false, nothing on the stack.
	Reset();
	W22aCD::Install([] { return 0x5C1; });
	Platform::FindResourceHandler = [](void *, char const *, char const *) -> void * { return nullptr; };
	Check("no template: false", !UI::InsertCDDialog(Message) && W22aCD::Made == 0 && UI::DialogCount == 0);
	W22aCD::Remove();
}

void TestProc()
{
	W22aCD::Install(nullptr);
	int answer = -1;
	W22aCD::Value = reinterpret_cast<std::intptr_t>(&answer);
	// Buttons other than 0x5C0 and 0x5C1 leave the answer alone.
	UI::InsertCDDialogProc(&W22aCD::Dialog, 0x111, 0x5BF, 0);
	UI::InsertCDDialogProc(&W22aCD::Dialog, 0x111, 0x5C2, 0);
	Check("proc: other buttons", answer == -1);
	// Another message: nothing.
	Check("proc: another message", UI::InsertCDDialogProc(&W22aCD::Dialog, 0x100, 0x5C1, 0) == 0 && answer == -1);
	// The low word counts; a notification in the high word does not matter.
	Check("proc: cancel", UI::InsertCDDialogProc(&W22aCD::Dialog, 0x111, 0x10005C0, 0) == 0 && answer == 0x5C0);
	UI::InsertCDDialogProc(&W22aCD::Dialog, 0x111, 0x5C1, 0);
	Check("proc: OK", answer == 0x5C1);
	// StandardWndProc's own answer comes first: WM_ERASEBKGND answers 1.
	Check("proc: the standard procedure first", UI::InsertCDDialogProc(&W22aCD::Dialog, 0x14, 0, 0) == 1);
	if constexpr (Fixes::Enabled) {
		// FIX InsertCDAnswerNull: the executable writes through the null
		// answer.
		W22aCD::Value = 0;
		Check("proc: no value", UI::InsertCDDialogProc(&W22aCD::Dialog, 0x111, 0x5C1, 0) == 0);
	}
	W22aCD::Remove();
}

} // namespace

int main()
{
	TestDialog();
	TestProc();
	if (failures == 0) {
		std::printf("w22a insertcd: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
