// The UI window helpers (wave 14a, dialog pass) over the Win32 shims.
// VERIFIES 0x4A3B40 (UI::GetResource)
// VERIFIES 0x622800 (UI::FocusOnWindow)
// VERIFIES 0x777060 (UI::CenterWindow)
// VERIFIES 0x5D4C50 (UI::ModelessDialogs initializer)
// VERIFIES 0x5D4E70 (UI::AddModelessDialog)
// VERIFIES 0x5D4ED0 (UI::RemoveModelessDialog)
// VERIFIES 0x775690 (UI::GetDisplayRect)
// VERIFIES 0x623840 (UI::ClearComboBox)
// VERIFIES 0x623E00 (UI::ClearListBox)
// VERIFIES 0x623310 (UI::SetDialogStatus)
//
// Expected values by hand from the disassembly.
#include "game/globals.h"
#include "w15a_peek.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "ui/inputmanagerclass.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstdio>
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

// What the shims saw.
std::vector<std::uintptr_t> seen;

void Resources()
{
	int module = 0;
	int found = 0;
	int loaded = 0;
	int data = 0;
	UI::ResourceModule = &module;
	char const type[] = "DIALOG";
	static void * findAnswer = nullptr;
	static void * loadAnswer = nullptr;
	findAnswer = &found;
	loadAnswer = &loaded;
	static void * lockAnswer = nullptr;
	lockAnswer = &data;
	seen.clear();
	Platform::FindResourceHandler = [](void * m, char const * n, char const * t) -> void * {
		seen.push_back(reinterpret_cast<std::uintptr_t>(m));
		seen.push_back(reinterpret_cast<std::uintptr_t>(n));
		seen.push_back(reinterpret_cast<std::uintptr_t>(t));
		return findAnswer;
	};
	Platform::LoadResourceHandler = [](void * m, void * r) -> void * {
		seen.push_back(reinterpret_cast<std::uintptr_t>(m));
		seen.push_back(reinterpret_cast<std::uintptr_t>(r));
		return loadAnswer;
	};
	Platform::LockResourceHandler = [](void * l) -> void * {
		seen.push_back(reinterpret_cast<std::uintptr_t>(l));
		return lockAnswer;
	};
	// The name is cut to its low word: 0x12345 is asked for as 0x2345.
	void * const result = UI::GetResource(reinterpret_cast<char const *>(std::uintptr_t{0x12345}), type);
	Check("resource", result == &data && seen.size() == 6 && seen[0] == reinterpret_cast<std::uintptr_t>(&module)
		&& seen[1] == 0x2345 && seen[2] == reinterpret_cast<std::uintptr_t>(type)
		&& seen[3] == reinterpret_cast<std::uintptr_t>(&module) && seen[4] == reinterpret_cast<std::uintptr_t>(&found)
		&& seen[5] == reinterpret_cast<std::uintptr_t>(&loaded));
	seen.clear();
	loadAnswer = nullptr;
	Check("resource not loaded", UI::GetResource(reinterpret_cast<char const *>(std::uintptr_t{7}), type) == nullptr
		&& seen.size() == 5);
	seen.clear();
	findAnswer = nullptr;
	Check("resource not found", UI::GetResource(reinterpret_cast<char const *>(std::uintptr_t{7}), type) == nullptr
		&& seen.size() == 3);
	Platform::FindResourceHandler = nullptr;
	Platform::LoadResourceHandler = nullptr;
	Platform::LockResourceHandler = nullptr;
	UI::ResourceModule = nullptr;
}

void Focus()
{
	seen.clear();
	Platform::ShowWindowHandler = [](void * window, int command) {
		seen.push_back(reinterpret_cast<std::uintptr_t>(window));
		seen.push_back(static_cast<std::uintptr_t>(command));
		return 1;
	};
	Platform::ForegroundWindowHandler = [](void * window) {
		seen.push_back(reinterpret_cast<std::uintptr_t>(window) + 1000);
		return 1;
	};
	// The message pump (0x5D4D50, converted in wave 14b) runs only with a
	// window; each run peeks once (0x53E770, converted in wave 15a: its
	// PeekMessageA through tests/w15a_peek.h, answered: no message), which
	// `pumps` counts (a removing read would count 100).
	int pumps = 0;
	void * const pumpWindow = Game::hWnd;
	Game::hWnd = Handle(0x77);
	int const pumpRuns = MessagePumpCount;
	W15aPeek::Queue pump([&pumps](Platform::Message *, void *, unsigned, unsigned, unsigned remove) {
		pumps += remove == 0 ? 1 : 100;
		return 0;
	});
	InputManagerClass input;
	input.field_314 = 3;
	input.field_318 = 7;
	InputManagerClass::Instance = &input;
	// The ring is not full: the pump runs twice, the read position caught up.
	UI::FocusOnWindow(Handle(0x55));
	Check("focus", seen.size() == 3 && seen[0] == 0x55 && seen[1] == 1 && seen[2] == 0x55 + 1000 && pumps == 2
		&& input.field_314 == 7);
	// FIX UIFocusNoInputManager: no input manager, no pump (the default
	// build calls through the null manager).
	InputManagerClass::Instance = nullptr;
	if constexpr (Fixes::Enabled) {
		seen.clear();
		UI::FocusOnWindow(Handle(0x66));
		Check("focus without input", seen.size() == 3 && pumps == 2 && MessagePumpCount == pumpRuns + 2);
	}
	Game::hWnd = pumpWindow;
	Platform::ShowWindowHandler = nullptr;
	Platform::ForegroundWindowHandler = nullptr;
}

void Center()
{
	// The owner's client area 200 x 100, the window's 50 x 20: placed at
	// ((200 - 50 + 1) / 2, (100 - 20 + 1) / 2) = (75, 40).
	seen.clear();
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		seen.push_back(static_cast<std::uintptr_t>(index));
		return window == Handle(0x10) ? 0x20 : 0;
	};
	Platform::ClientRectHandler = [](void * window, LTRBStruct * rect) {
		*rect = window == Handle(0x20) ? LTRBStruct{0, 0, 200, 100} : LTRBStruct{0, 0, 50, 20};
		return 1;
	};
	Platform::WindowPosHandler = [](void * window, void *, int x, int y, int, int, unsigned flags) {
		seen.push_back(reinterpret_cast<std::uintptr_t>(window));
		seen.push_back(static_cast<std::uintptr_t>(x));
		seen.push_back(static_cast<std::uintptr_t>(y));
		seen.push_back(flags);
		return 1;
	};
	UI::CenterWindow(Handle(0x10));
	Check("center", seen.size() == 5 && seen[0] == static_cast<std::uintptr_t>(-8) && seen[1] == 0x10 && seen[2] == 75
		&& seen[3] == 40 && seen[4] == 5);
	seen.clear();
	UI::CenterWindow(Handle(0x11));
	Check("center without owner", seen.size() == 1);
	Platform::WindowLongHandler = nullptr;
	Platform::ClientRectHandler = nullptr;
	Platform::WindowPosHandler = nullptr;
}

void Modeless()
{
	// The initializer: empty, growth 10.
	Check("dialogs start empty", UI::ModelessDialogs.Count == 0 && UI::ModelessDialogs.CapacityIncrement == 10);
	UI::AddModelessDialog(Handle(1));
	UI::AddModelessDialog(Handle(2));
	UI::AddModelessDialog(Handle(3));
	Check("dialogs added", UI::ModelessDialogs.Count == 3 && UI::ModelessDialogs.Items[1] == Handle(2));
	UI::RemoveModelessDialog(Handle(2));
	Check("dialog removed", UI::ModelessDialogs.Count == 2 && UI::ModelessDialogs.Items[0] == Handle(1)
		&& UI::ModelessDialogs.Items[1] == Handle(3));
	UI::RemoveModelessDialog(Handle(9));
	Check("unknown dialog", UI::ModelessDialogs.Count == 2);
	UI::RemoveModelessDialog(Handle(1));
	UI::RemoveModelessDialog(Handle(3));
	Check("all removed", UI::ModelessDialogs.Count == 0);
}

void DisplayRect()
{
	// The window at (100, 50) - (300, 250) on the screen, the game's client
	// area at (20, 30): (80, 20) - (280, 220).
	void * const savedWindow = Game::hWnd;
	Game::hWnd = Handle(0x99);
	static int answer = 1;
	answer = 1;
	Platform::WindowRectHandler = [](void *, LTRBStruct * rect) {
		*rect = LTRBStruct{100, 50, 300, 250};
		return answer;
	};
	Platform::ClientRectHandler = [](void * window, LTRBStruct * rect) {
		*rect = LTRBStruct{0, 0, window == Handle(0x99) ? 640 : 1, 480};
		return 1;
	};
	Platform::ClientToScreenHandler = [](void * window, Point2D * point) {
		if (window == Handle(0x99)) {
			point->X += 20;
			point->Y += 30;
		}
		return 1;
	};
	LTRBStruct rect{};
	Check("display rect", UI::GetDisplayRect(Handle(0x44), &rect) == 1 && rect.Left == 80 && rect.Top == 20
		&& rect.Right == 280 && rect.Bottom == 220);
	answer = 0;
	Check("display rect fails", UI::GetDisplayRect(Handle(0x44), &rect) == 0 && rect.Left == 100 && rect.Top == 50);
	Platform::WindowRectHandler = nullptr;
	Platform::ClientRectHandler = nullptr;
	Platform::ClientToScreenHandler = nullptr;
	Game::hWnd = savedWindow;
}

void Combo()
{
	seen.clear();
	Platform::SendMessageHandler = [](void *, unsigned message, std::uintptr_t wParam, std::intptr_t) -> std::intptr_t {
		if (message == 0x146) {
			return 3;
		}
		seen.push_back(message);
		seen.push_back(wParam);
		return 0;
	};
	Check("combo cleared", UI::ClearComboBox(Handle(5)) == 0 && seen.size() == 6 && seen[0] == 0x144 && seen[1] == 2
		&& seen[3] == 1 && seen[5] == 0);
	seen.clear();
	Platform::SendMessageHandler = [](void *, unsigned message, std::uintptr_t wParam, std::intptr_t) -> std::intptr_t {
		if (message == 0x18B) {
			return 2;
		}
		seen.push_back(message);
		seen.push_back(wParam);
		return 0;
	};
	Check("list cleared", UI::ClearListBox(Handle(5)) == 0 && seen.size() == 4 && seen[0] == 0x182 && seen[1] == 1
		&& seen[2] == 0x182 && seen[3] == 0);
	Platform::SendMessageHandler = nullptr;
}

void Status()
{
	// The control 0x5B0 gets message 0x4B2 with the text; the dialog is
	// repainted.
	seen.clear();
	Platform::DialogItemHandler = [](void * dialog, int id) {
		seen.push_back(static_cast<std::uintptr_t>(id));
		return Handle(reinterpret_cast<std::uintptr_t>(dialog) + 1);
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam,
		std::intptr_t lParam) -> std::intptr_t {
		seen.push_back(reinterpret_cast<std::uintptr_t>(window));
		seen.push_back(message);
		seen.push_back(wParam);
		seen.push_back(static_cast<std::uintptr_t>(lParam));
		return 0;
	};
	Platform::UpdateWindowHandler = [](void * window) {
		seen.push_back(reinterpret_cast<std::uintptr_t>(window) + 1000);
		return 1;
	};
	WideChar const text[] = {'R', 'I', 'N', 'G', 0};
	UI::SetDialogStatus(Handle(0x40), text);
	Check("status", seen.size() == 6 && seen[0] == 0x5B0 && seen[1] == 0x41 && seen[2] == 0x4B2 && seen[3] == 0
		&& seen[4] == reinterpret_cast<std::uintptr_t>(text) && seen[5] == 0x40 + 1000);
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::UpdateWindowHandler = nullptr;
}

} // namespace

int main()
{
	Resources();
	Focus();
	Center();
	Modeless();
	DisplayRect();
	Combo();
	Status();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
