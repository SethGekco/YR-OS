// The saved games dialog's procedures and openers (wave 22a foundation):
// LoadOptionsClass::LoadDialogProc (0x558A30), SaveDialogProc (0x558B90)
// with its WM_COMMAND (SaveDialogCommand, 0x5588E0), DeleteDialogProc
// (0x558CB0), SaveDialog (0x558810) and DeleteDialog (0x558840). The
// openers run the dialog itself (Process, 0x558DD0, converted in this
// wave; tests/w22a_loadprocess_test.cpp) without a template here, so it
// makes no dialog. The controls are stand-ins: GetDlgItem
// answers 0x30000 + the id, the messages are recorded, the lists answer
// LB_GETCOUNT, LB_GETCURSEL and LB_GETITEMDATA from the test's values.
// Expected values by hand from the disassembly.
// VERIFIES 0x558A30
// VERIFIES 0x558B90
// VERIFIES 0x5588E0
// VERIFIES 0x558CB0
// VERIFIES 0x558810
// VERIFIES 0x558840
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "ui/loadoptionsclass.h"

#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct Sent
{
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;
};

char Dialog = 0;
LoadOptionsClass * Options = nullptr;
std::vector<Sent> Log;
std::intptr_t Count = 0;
std::intptr_t Selected = -1;
FileEntryClass * Entry = nullptr;
void * Focused = nullptr;

void * Item(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x30000 + id));
}

void Install()
{
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		return window == &Dialog && index == 8 ? reinterpret_cast<std::intptr_t>(Options) : 0;
	};
	Platform::DialogItemHandler = [](void *, int id) { return Item(id); };
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		Log.push_back(Sent{window, message, wParam, lParam});
		if (message == 0x18B) { // LB_GETCOUNT
			return Count;
		}
		if (message == 0x188) { // LB_GETCURSEL
			return Selected;
		}
		if (message == 0x199) { // LB_GETITEMDATA
			return reinterpret_cast<std::intptr_t>(Entry);
		}
		return 0;
	};
	Platform::FocusHandler = [](void * window) -> void * {
		Focused = window;
		return nullptr;
	};
}

void Remove()
{
	Platform::WindowLongHandler = nullptr;
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::FocusHandler = nullptr;
}

bool HasMessage(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	for (Sent const & sent : Log) {
		if (sent.Window == window && sent.Message == message && sent.WParam == wParam && sent.LParam == lParam) {
			return true;
		}
	}
	return false;
}

bool Columns(int list)
{
	return HasMessage(Item(list), 0x4A6, 0xF9, 2) && HasMessage(Item(list), 0x4A6, 0x38, 0xFF)
		&& HasMessage(Item(list), 0x4A6, 0, 0x13B);
}

std::uintptr_t Command(unsigned id, unsigned notification)
{
	return static_cast<std::uintptr_t>(notification) << 16 | id;
}

std::intptr_t const List = 0x30525;

void TestLoad(LoadOptionsClass & options)
{
	using Proc = std::intptr_t (*)(void *, unsigned, std::uintptr_t, std::intptr_t);
	Proc const proc = &LoadOptionsClass::LoadDialogProc;
	options.Result = -1;
	Check("load: 0x40F with a notification, nothing", proc(&Dialog, 0x111, Command(0x40F, 1), 0) == 0
		&& options.Result == -1);
	proc(&Dialog, 0x111, Command(0x40F, 0), 0);
	Check("load: 0x40F clicked", options.Result == 0x40F);
	// A double click on the list: only with items.
	options.Result = -1;
	Count = 0;
	proc(&Dialog, 0x111, Command(0x525, 2), List);
	Check("load: double click on an empty list", options.Result == -1
		&& HasMessage(reinterpret_cast<void *>(List), 0x18B, 0, 0));
	Count = 3;
	proc(&Dialog, 0x111, Command(0x525, 1), List);
	Check("load: a selection change, nothing", options.Result == -1);
	proc(&Dialog, 0x111, Command(0x525, 2), List);
	Check("load: double click", options.Result == 0x40F);
	// Cancel with any notification.
	proc(&Dialog, 0x111, Command(0x686, 5), 0);
	Check("load: cancel", options.Result == 2);
	// The columns; WM_PAINT answers 1; WM_MOVING Game::OnWindowMoving's
	// answer (a rectangle inside the game window: 0).
	Log.clear();
	Check("load: 0x497 answers 0", proc(&Dialog, 0x497, 0, 0) == 0 && Columns(0x525));
	Check("load: WM_PAINT 1", proc(&Dialog, 0xF, 0, 0) == 1);
	Check("load: WM_ERASEBKGND, the standard answer", proc(&Dialog, 0x14, 0, 0) == 1);
	Check("load: another message 0", proc(&Dialog, 0x100, 0, 0) == 0);
}

void TestSave(LoadOptionsClass & options)
{
	using Proc = std::intptr_t (*)(void *, unsigned, std::uintptr_t, std::intptr_t);
	Proc const proc = &LoadOptionsClass::SaveDialogProc;
	std::intptr_t const list = 0x30527;
	WideChar description[] = u"Desc";
	static FileEntryClass entry;
	entry.Name[0] = u'N';
	entry.IsValid = true;
	entry.IsWrongVersion = false;
	Entry = &entry;
	Count = 2;
	Selected = 1;

	// A valid entry: its name into the edit, the edit focused and selected.
	options.Description = description;
	Log.clear();
	Focused = nullptr;
	Check("save: WM_COMMAND answers 0", proc(&Dialog, 0x111, Command(0x527, 1), list) == 0);
	Check("save: the entry's name", HasMessage(Item(0x526), 0x4B2, 0, reinterpret_cast<std::intptr_t>(entry.Name))
		&& HasMessage(reinterpret_cast<void *>(list), 0x199, 1, 0));
	Check("save: focused and all selected", Focused == Item(0x526) && HasMessage(Item(0x526), 0xB1, 0, -1));
	// Of the wrong version: the dialog's description.
	entry.IsWrongVersion = true;
	Log.clear();
	proc(&Dialog, 0x111, Command(0x527, 1), list);
	Check("save: wrong version, the description",
		HasMessage(Item(0x526), 0x4B2, 0, reinterpret_cast<std::intptr_t>(description)));
	// Not valid and no description: no text, still focused.
	entry.IsWrongVersion = false;
	entry.IsValid = false;
	options.Description = nullptr;
	Log.clear();
	Focused = nullptr;
	proc(&Dialog, 0x111, Command(0x527, 1), list);
	bool texted = false;
	for (Sent const & sent : Log) {
		texted = texted || sent.Message == 0x4B2;
	}
	Check("save: no text", !texted && Focused == Item(0x526));
	// No selection, an empty list, another notification: nothing.
	Selected = -1;
	Log.clear();
	Focused = nullptr;
	proc(&Dialog, 0x111, Command(0x527, 1), list);
	Check("save: no selection", Focused == nullptr && !HasMessage(reinterpret_cast<void *>(list), 0x199, 0, 0));
	Selected = 1;
	Count = 0;
	proc(&Dialog, 0x111, Command(0x527, 1), list);
	Check("save: empty list", Focused == nullptr);
	Count = 2;
	proc(&Dialog, 0x111, Command(0x527, 2), list);
	Check("save: a double click", Focused == nullptr);
	// The buttons.
	options.Result = -1;
	proc(&Dialog, 0x111, Command(0x686, 1), 0);
	Check("save: cancel with a notification, nothing", options.Result == -1);
	proc(&Dialog, 0x111, Command(0x686, 0), 0);
	Check("save: cancel", options.Result == 2);
	proc(&Dialog, 0x111, Command(0x6C7, 0), 0);
	Check("save: save", options.Result == 1);
	// 0x4DA: 1. 0x497: the edit limited to 0x4F, the columns.
	options.Result = -1;
	Check("save: 0x4DA", proc(&Dialog, 0x4DA, 0, 0) == 0 && options.Result == 1);
	Log.clear();
	proc(&Dialog, 0x497, 0, 0);
	Check("save: 0x497", HasMessage(Item(0x526), 0xC5, 0x4F, 0) && Columns(0x527));
	Check("save: WM_PAINT 1", proc(&Dialog, 0xF, 0, 0) == 1);
	// The command handler on its own (a qualified call).
	options.Result = -1;
	LoadOptionsClass::SaveDialogCommand(&Dialog, 0x6C7, nullptr, 0);
	Check("save command: 0x6C7", options.Result == 1);
	Entry = nullptr;
}

void TestDelete(LoadOptionsClass & options)
{
	using Proc = std::intptr_t (*)(void *, unsigned, std::uintptr_t, std::intptr_t);
	Proc const proc = &LoadOptionsClass::DeleteDialogProc;
	options.Result = -1;
	proc(&Dialog, 0x111, Command(0x6C8, 1), 0);
	proc(&Dialog, 0x111, Command(0x686, 1), 0);
	Check("delete: notifications, nothing", options.Result == -1);
	proc(&Dialog, 0x111, Command(0x6C8, 0), 0);
	Check("delete: delete", options.Result == 1);
	proc(&Dialog, 0x111, Command(0x686, 0), 0);
	Check("delete: cancel", options.Result == 2);
	proc(&Dialog, 0x111, Command(0x40F, 0), 0);
	Check("delete: another button", options.Result == 2);
	Log.clear();
	proc(&Dialog, 0x497, 0, 0);
	Check("delete: 0x497", Columns(0x528));
	Check("delete: WM_PAINT 1", proc(&Dialog, 0xF, 0, 0) == 1);
}

std::vector<unsigned> Templates;

// The openers run the dialog itself (Process, 0x558DD0, converted in this
// wave): here no template is found, so Process makes no dialog and
// answers false, after the template its mode picks was asked for.
void TestOpeners(LoadOptionsClass & options)
{
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		Templates.push_back(static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(name) & 0xFFFF));
		return nullptr;
	};
	// The save's disk check passes whatever the host's disk holds.
	unsigned const savedSpace = options.SpaceRequirement;
	options.SpaceRequirement = 0;
	WideChar const given[] = u"Given";
	Check("save dialog: Process's answer (no dialog)", !options.SaveDialog(given));
	Check("save dialog: mode 2, the description, its template", options.Mode == 2
		&& options.Description == given && Templates == std::vector<unsigned>{0x2B4} && options.Result == -1);
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	static ScenarioClass & scenario = *new ScenarioClass;
	ScenarioClass::Instance = &scenario;
	options.SaveDialog(nullptr);
	Check("save dialog: the scenario's name", options.Mode == 2 && options.Description == scenario.Name);
	ScenarioClass::Instance = savedScenario;
	options.Description = given;
	Templates.clear();
	Check("delete dialog", !options.DeleteDialog() && options.Mode == 3 && options.Description == nullptr
		&& Templates == std::vector<unsigned>{0x2B5});
	options.SpaceRequirement = savedSpace;
	Platform::FindResourceHandler = nullptr;
}

} // namespace

int main()
{
	LoadOptionsClass options;
	Options = &options;
	Install();
	TestLoad(options);
	TestSave(options);
	TestDelete(options);
	if constexpr (Fixes::Enabled) {
		// A dialog without its value stores nothing (the executable stores
		// through null).
		Options = nullptr;
		Check("no value (fix)", LoadOptionsClass::LoadDialogProc(&Dialog, 0x111, Command(0x40F, 0), 0) == 0
			&& LoadOptionsClass::DeleteDialogProc(&Dialog, 0x111, Command(0x6C8, 0), 0) == 0
			&& LoadOptionsClass::SaveDialogProc(&Dialog, 0x4DA, 0, 0) == 0);
		LoadOptionsClass::SaveDialogCommand(&Dialog, 0x686, nullptr, 0);
		Options = &options;
	}
	Remove();
	TestOpeners(options);
	if (failures == 0) {
		std::printf("w22a loaddialogs: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
