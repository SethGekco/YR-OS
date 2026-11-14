// The modeless dialog stack (wave 15a): opening and closing a dialog and
// the status dialog of the long operations, over the Win32 shims.
// VERIFIES 0x622650 (UI::BeginDialog)
// VERIFIES 0x622720 (UI::EndDialog)
// VERIFIES 0x623230 (UI::BeginStatusDialog)
//
// Expected values by hand from the disassembly. The template is found
// through UI::GetResource (FindResourceA, LoadResource, LockResource);
// CreateDialogIndirectParamA, DestroyWindow, SetForegroundWindow, SetFocus,
// SetWindowLongA, GetDlgItem, SendMessageA, EnableWindow and ShowWindow are
// the handlers below; the owner-draw fade (0x608070) and the dialogs'
// common procedure (0x622B50) are pending seams answered here. No input
// manager exists, so its message pump is skipped (the deliberate guard).
// The status dialog's procedure (0x6232B0) is not a ledger function; its
// checks ride along.
#include "game/globals.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/pending.h"
#include "ui/inputmanagerclass.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

void * Handle(std::uintptr_t value)
{
	return reinterpret_cast<void *>(value);
}

std::uintptr_t Value(void const * pointer)
{
	return reinterpret_cast<std::uintptr_t>(pointer);
}

// The template of each id: the address of `templates[id & 0xFF]`.
char templates[256];
std::uintptr_t askedId = 0;
std::uintptr_t askedType = 0;
bool templateMissing = false;

// What CreateDialogIndirectParamA saw, and the window it answers (null
// fails).
struct Created
{
	void * Instance = nullptr;
	void const * Template = nullptr;
	void * Parent = nullptr;
	Platform::DialogProc Proc = nullptr;
	unsigned short Id = 0;
	int Param = 0;
};
std::vector<Created> created;
void * nextWindow = nullptr;

// Every other call, in order: "destroy 0x..", "front 0x..", "focus 0x..",
// "fade 0x..", "long ..", "item ..", "send ..", "enable ..", "show ..".
std::vector<std::string> calls;

std::string Text(char const * what, std::uintptr_t value)
{
	char buffer[64];
	std::snprintf(buffer, sizeof(buffer), "%s %lx", what, static_cast<unsigned long>(value));
	return buffer;
}

void Install()
{
	Platform::FindResourceHandler = [](void *, char const * name, char const * type) -> void * {
		askedId = Value(name);
		askedType = Value(type);
		return templateMissing ? nullptr : &templates[askedId & 0xFF];
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void * instance, void const * dialogTemplate, void * parent,
												Platform::DialogProc proc, std::intptr_t param) -> void * {
		// The lParam points at the id (a word) and, at +4, the param.
		auto const * const init = reinterpret_cast<unsigned char const *>(param);
		Created record;
		record.Instance = instance;
		record.Template = dialogTemplate;
		record.Parent = parent;
		record.Proc = proc;
		record.Id = *reinterpret_cast<unsigned short const *>(init);
		record.Param = *reinterpret_cast<int const *>(init + 4);
		created.push_back(record);
		return nextWindow;
	};
	Platform::DestroyWindowHandler = [](void * window) {
		calls.push_back(Text("destroy", Value(window)));
		return 1;
	};
	Platform::ForegroundWindowHandler = [](void * window) {
		calls.push_back(Text("front", Value(window)));
		return 1;
	};
	Platform::FocusHandler = [](void * window) -> void * {
		calls.push_back(Text("focus", Value(window)));
		return nullptr;
	};
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		calls.push_back(Text("long", Value(window)) + Text("", static_cast<std::uintptr_t>(index))
			+ Text("", static_cast<std::uintptr_t>(value)));
		return 0;
	};
	// Control `id` of a dialog is the dialog's handle plus the id.
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		return Handle(Value(dialog) + static_cast<std::uintptr_t>(id));
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam,
									   std::intptr_t lParam) -> std::intptr_t {
		calls.push_back(Text("send", Value(window)) + Text("", message) + Text("", wParam)
			+ Text("", static_cast<std::uintptr_t>(lParam)));
		return 0;
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		calls.push_back(Text("enable", Value(window)) + Text("", static_cast<std::uintptr_t>(enable)));
		return 0;
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		calls.push_back(Text("show", Value(window)) + Text("", static_cast<std::uintptr_t>(command)));
		return 0;
	};
	Pending::Install(0x608070, [](void * window) {
		calls.push_back(Text("fade", Value(window)));
		return true;
	});
}

std::intptr_t DummyProc(void *, unsigned, std::uintptr_t, std::intptr_t)
{
	return 0;
}

void Reset()
{
	for (UI::DialogStackEntry & entry : UI::DialogStack) {
		entry = UI::DialogStackEntry{};
	}
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	UI::TopDialogValue = 0;
	UI::ModelessDialogs.Clear();
	created.clear();
	calls.clear();
	templateMissing = false;
}

void TestBegin()
{
	Reset();
	// The name's low word is the id; the template of type 5.
	nextWindow = Handle(0x1000);
	void * const first = UI::BeginDialog(reinterpret_cast<char const *>(std::uintptr_t{0x300E5}), &DummyProc, 42);
	Check("begin: the window", first == Handle(0x1000));
	Check("begin: id 0xE5 of type 5 asked", askedId == 0xE5 && askedType == 5);
	Check("begin: made from the template, owned by the game window", created.size() == 1
		&& created[0].Template == &templates[0xE5] && created[0].Instance == Game::hInstance
		&& created[0].Parent == Game::hWnd && created[0].Proc == &DummyProc);
	Check("begin: the init data: the id and the param", created.size() == 1 && created[0].Id == 0xE5
		&& created[0].Param == 42);
	Check("begin: pushed with the id", UI::DialogCount == 1 && UI::DialogStack[0].Window == first
		&& UI::DialogStack[0].Value == 0xE5);
	Check("begin: on top", UI::TopDialog == first && UI::TopDialogValue == 0xE5);
	Check("begin: modeless", UI::ModelessDialogs.Count == 1 && UI::ModelessDialogs.Items[0] == first);

	// A second one on top of it.
	nextWindow = Handle(0x2000);
	void * const second = UI::BeginDialog(reinterpret_cast<char const *>(std::uintptr_t{0x10}), &DummyProc, 0);
	Check("begin: second on top", second == Handle(0x2000) && UI::DialogCount == 2
		&& UI::DialogStack[1].Window == second && UI::DialogStack[1].Value == 0x10 && UI::TopDialog == second
		&& UI::TopDialogValue == 0x10);

	// No template: nothing made, the stack as it was.
	templateMissing = true;
	UI::DialogStack[2] = UI::DialogStackEntry{Handle(0xDEAD), 7};
	Check("begin: no template, null", UI::BeginDialog(reinterpret_cast<char const *>(std::uintptr_t{0x20}),
										  &DummyProc, 0) == nullptr);
	Check("begin: no template, nothing touched", created.size() == 2 && UI::DialogCount == 2
		&& UI::DialogStack[2].Window == Handle(0xDEAD) && UI::TopDialog == second);

	// The dialog not made: null, the count back, but the entry it took is
	// cleared already.
	templateMissing = false;
	nextWindow = nullptr;
	Check("begin: not made, null", UI::BeginDialog(reinterpret_cast<char const *>(std::uintptr_t{0x20}), &DummyProc,
										  0) == nullptr);
	Check("begin: not made, the count back", UI::DialogCount == 2 && UI::TopDialog == second
		&& UI::TopDialogValue == 0x10 && UI::ModelessDialogs.Count == 2);
	Check("begin: not made, its entry cleared", UI::DialogStack[2].Window == nullptr && UI::DialogStack[2].Value == 0);
}

void TestEnd()
{
	// Three dialogs; the middle one closes: the top moves down, the freed
	// entry is cleared, the top dialog is brought forward and focused.
	Reset();
	void * const saved = Game::hWnd;
	int gameWindow = 0;
	Game::hWnd = &gameWindow;
	UI::DialogStack[0] = UI::DialogStackEntry{Handle(0x10), 1};
	UI::DialogStack[1] = UI::DialogStackEntry{Handle(0x20), 2};
	UI::DialogStack[2] = UI::DialogStackEntry{Handle(0x30), 3};
	UI::DialogCount = 3;
	UI::TopDialog = Handle(0x30);
	UI::TopDialogValue = 3;
	UI::EndDialog(Handle(0x20));
	Check("end middle: faded, destroyed, the top forward and focused",
		calls == std::vector<std::string>{"fade 20", "destroy 20", "front 30", "focus 30"});
	Check("end middle: the top moved down", UI::DialogCount == 2 && UI::DialogStack[0].Window == Handle(0x10)
		&& UI::DialogStack[1].Window == Handle(0x30) && UI::DialogStack[1].Value == 3);
	Check("end middle: the freed entry cleared", UI::DialogStack[2].Window == nullptr && UI::DialogStack[2].Value == 0);
	Check("end middle: on top", UI::TopDialog == Handle(0x30) && UI::TopDialogValue == 3);

	// The top one: the one under it comes up.
	calls.clear();
	UI::EndDialog(Handle(0x30));
	Check("end top: the one below forward", calls == std::vector<std::string>{"fade 30", "destroy 30", "front 10",
												 "focus 10"});
	Check("end top: one left, on top", UI::DialogCount == 1 && UI::TopDialog == Handle(0x10) && UI::TopDialogValue == 1
		&& UI::DialogStack[1].Window == nullptr);

	// The last one: the game window forward, no top dialog.
	calls.clear();
	UI::EndDialog(Handle(0x10));
	std::string const game = Text("", Value(&gameWindow));
	Check("end last: the game window forward and focused", calls.size() == 4 && calls[2] == "front" + game
		&& calls[3] == "focus" + game);
	Check("end last: none on top", UI::DialogCount == 0 && UI::TopDialog == nullptr && UI::TopDialogValue == 0
		&& UI::DialogStack[0].Window == nullptr);

	// Not on the stack (or an empty stack): destroyed, nothing more.
	calls.clear();
	UI::EndDialog(Handle(0x40));
	Check("end, empty stack: destroyed only", calls == std::vector<std::string>{"fade 40", "destroy 40"});
	UI::DialogStack[0] = UI::DialogStackEntry{Handle(0x10), 1};
	UI::DialogCount = 1;
	UI::TopDialog = Handle(0x10);
	UI::TopDialogValue = 1;
	calls.clear();
	UI::EndDialog(Handle(0x40));
	Check("end, not on the stack: destroyed only", calls == std::vector<std::string>{"fade 40", "destroy 40"}
		&& UI::DialogCount == 1 && UI::TopDialog == Handle(0x10) && UI::DialogStack[0].Window == Handle(0x10));
	Game::hWnd = saved;
}

void TestStatus()
{
	Reset();
	bool cancelled = false;
	WideChar const text[] = u"Loading";
	WideChar const button[] = u"Cancel";

	// Without a button: template 0xF0, its own procedure, param 0; the
	// flag as the dialog's value; the text to control 0x5B0.
	nextWindow = Handle(0x5000);
	void * const dialog = UI::BeginStatusDialog(text, nullptr, &cancelled);
	Check("status: the dialog", dialog == Handle(0x5000) && askedId == 0xF0 && created.size() == 1
		&& created[0].Id == 0xF0 && created[0].Param == 0 && created[0].Proc == &UI::StatusDialogProc);
	std::vector<std::string> const plain{
		Text("long", 0x5000) + Text("", 8) + Text("", Value(&cancelled)),
		Text("send", 0x5000 + 0x5B0) + Text("", 0x4B2) + Text("", 0) + Text("", Value(text)),
	};
	Check("status: the flag kept, the text sent", calls == plain);
	Check("status: on the stack", UI::DialogCount == 1 && UI::TopDialog == dialog && UI::TopDialogValue == 0xF0);

	// With a button: its text to control 0x5C0, which is enabled and shown.
	calls.clear();
	nextWindow = Handle(0x6000);
	void * const withButton = UI::BeginStatusDialog(text, button, nullptr);
	std::vector<std::string> const buttoned{
		Text("long", 0x6000) + Text("", 8) + Text("", 0),
		Text("send", 0x6000 + 0x5B0) + Text("", 0x4B2) + Text("", 0) + Text("", Value(text)),
		Text("send", 0x6000 + 0x5C0) + Text("", 0x4B2) + Text("", 0) + Text("", Value(button)),
		Text("enable", 0x6000 + 0x5C0) + Text("", 1),
		Text("show", 0x6000 + 0x5C0) + Text("", 5),
	};
	Check("status, button: shown", withButton == Handle(0x6000) && calls == buttoned);

	// Not made: null and nothing else.
	calls.clear();
	nextWindow = nullptr;
	Check("status, not made: null", UI::BeginStatusDialog(text, button, &cancelled) == nullptr && calls.empty());

	// The procedure (0x6232B0): the common procedure's answer first; the
	// button's WM_COMMAND sets the flag the dialog's value points at.
	static bool * flag = nullptr;
	flag = &cancelled;
	Platform::WindowLongHandler = [](void *, int index) -> std::intptr_t {
		return index == 8 ? reinterpret_cast<std::intptr_t>(flag) : 0;
	};
	static std::intptr_t standard = 0;
	Pending::Handler common(0x622B50, [](void *, unsigned, std::uintptr_t, std::intptr_t) { return standard; });
	standard = 3;
	Check("proc: the common answer", UI::StatusDialogProc(dialog, 0x111, 0x5C0, 0) == 3 && !cancelled);
	standard = 0;
	Check("proc: another control: 0, no flag", UI::StatusDialogProc(dialog, 0x111, 0x5B0, 0) == 0 && !cancelled);
	Check("proc: the button with a high word: no flag", UI::StatusDialogProc(dialog, 0x111, 0x105C0, 0) == 0
		&& !cancelled);
	Check("proc: the button: the flag set", UI::StatusDialogProc(dialog, 0x111, 0x5C0, 0) == 0 && cancelled);
	flag = nullptr;
	Check("proc: no flag: nothing", UI::StatusDialogProc(dialog, 0x111, 0x5C0, 0) == 0);
	Platform::WindowLongHandler = nullptr;
}

} // namespace

int main()
{
	InputManagerClass::Instance = nullptr;
	Install();
	TestBegin();
	TestEnd();
	TestStatus();
	Reset();
	Pending::Remove(0x608070);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
