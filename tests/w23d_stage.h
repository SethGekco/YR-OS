#pragma once

// Not a test: the stage the wave 23a dialog pass's tests run dialogs on,
// through the platform handlers (as tests/w22a_cddialog.h does for one
// dialog). Every template exists unless Missing names it (FindResource
// answers the id itself, LoadResource and LockResource pass it on); each
// dialog made is one of eight windows, noted with its template id and
// procedure (Opened). The dialog's value (SetWindowLongA index 8) is kept
// per window; GetDlgItem answers 0x10000 + id (GetDlgCtrlID gives the id
// back), so a control is Item(id). SendMessageA, ShowWindow, EnableWindow,
// InvalidateRect and UpdateWindow calls are logged (Log); SendMessageA
// answers through Answer when set, else 0. Each message pump round
// (PeekMessage in UI::Updated's pump) runs OnPump with the round's number,
// which may press a button of the top dialog (Press) or set an answer
// (Answer_Of). Game::hWnd is GameWindow while installed. The dialog stack
// is cleared by Install.
#include "game/globals.h"
#include "platform/dialogcontrol.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "ui/ui.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace W23dStage {

struct Made
{
	unsigned Template;
	Platform::DialogProc Proc;
};

struct Call
{
	char Kind; // 'S' SendMessage, 'W' ShowWindow, 'E' EnableWindow, 'I' InvalidateRect, 'U' UpdateWindow
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;
};

int const Count = 8;
inline char Windows[Count];
inline char GameWindow = 0;
inline std::intptr_t Values[Count];
inline std::vector<Made> Opened;
inline std::vector<void *> Destroyed;
inline std::vector<Call> Log;
inline std::vector<unsigned> Missing;
inline int Rounds = 0;
inline std::function<void(int)> OnPump;
inline std::function<std::intptr_t(void *, unsigned, std::uintptr_t, std::intptr_t)> Answer;
inline void * SavedWindow = nullptr;

inline void * Item(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

inline int Index_Of(void * window)
{
	for (int i = 0; i < Count; ++i) {
		if (window == &Windows[i]) {
			return i;
		}
	}
	return -1;
}

// The newest dialog made (null before the first).
inline void * Top()
{
	return Opened.empty() ? nullptr : &Windows[(Opened.size() - 1) % Count];
}

// The answer the newest dialog's value points at.
inline int * Answer_Of()
{
	void * const top = Top();
	return top != nullptr ? reinterpret_cast<int *>(Values[Index_Of(top)]) : nullptr;
}

// The button `id` of the newest dialog clicked (WM_COMMAND, notification
// `code`, lParam the control); the procedure's answer.
inline std::intptr_t Press(int id, int code = 0)
{
	void * const top = Top();
	Platform::DialogProc const proc = Opened.back().Proc;
	return proc(top, 0x111, static_cast<std::uintptr_t>(id) | (static_cast<std::uintptr_t>(code) << 16),
		reinterpret_cast<std::intptr_t>(Item(id)));
}

// The calls of `kind` logged, in order.
inline std::vector<Call> Calls(char kind)
{
	std::vector<Call> found;
	for (Call const & call : Log) {
		if (call.Kind == kind) {
			found.push_back(call);
		}
	}
	return found;
}

inline void Clear_Stack()
{
	for (UI::DialogStackEntry & entry : UI::DialogStack) {
		entry = UI::DialogStackEntry{};
	}
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	UI::TopDialogValue = 0;
	UI::ModelessDialogs.Clear();
}

inline void Install(std::function<void(int)> onPump = nullptr)
{
	Clear_Stack();
	OnPump = std::move(onPump);
	Answer = nullptr;
	Opened.clear();
	Destroyed.clear();
	Log.clear();
	Missing.clear();
	Rounds = 0;
	for (std::intptr_t & value : Values) {
		value = 0;
	}
	SavedWindow = Game::hWnd;
	Game::hWnd = &GameWindow;
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		unsigned const id = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(name));
		for (unsigned const missing : Missing) {
			if (missing == id) {
				return nullptr;
			}
		}
		return const_cast<char *>(name);
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const * dialogTemplate, void *, Platform::DialogProc proc,
												std::intptr_t) -> void * {
		void * const window = &Windows[Opened.size() % Count];
		Values[Index_Of(window)] = 0;
		Opened.push_back(Made{static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(dialogTemplate)), proc});
		return window;
	};
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		int const at = Index_Of(window);
		if (at >= 0 && index == 8) {
			Values[at] = value;
		}
		return 0;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		int const at = Index_Of(window);
		return at >= 0 && index == 8 ? Values[at] : 0;
	};
	Platform::DialogItemHandler = [](void *, int id) { return Item(id); };
	Platform::DialogControlIdHandler = [](void * window) {
		std::uintptr_t const value = reinterpret_cast<std::uintptr_t>(window);
		return value >= 0x10000 && value < 0x20000 ? static_cast<int>(value - 0x10000) : 0;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		Log.push_back(Call{'S', window, message, wParam, lParam});
		return Answer ? Answer(window, message, wParam, lParam) : 0;
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		Log.push_back(Call{'W', window, 0, static_cast<std::uintptr_t>(command), 0});
		return 0;
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		Log.push_back(Call{'E', window, 0, static_cast<std::uintptr_t>(enable), 0});
		return 0;
	};
	Platform::InvalidateRectHandler = [](void * window, void const *, int erase) {
		Log.push_back(Call{'I', window, 0, static_cast<std::uintptr_t>(erase), 0});
		return 1;
	};
	Platform::UpdateWindowHandler = [](void * window) {
		Log.push_back(Call{'U', window, 0, 0, 0});
		return 1;
	};
	Platform::ForegroundWindowHandler = [](void *) { return 1; };
	Platform::DestroyWindowHandler = [](void * gone) {
		Destroyed.push_back(gone);
		int const at = Index_Of(gone);
		if (at >= 0) {
			Values[at] = 0;
		}
		return 1;
	};
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };
	Platform::PeekWindowMessageHandler = [](Platform::Message *, void *, unsigned, unsigned, unsigned) -> int {
		int const round = Rounds++;
		if (OnPump) {
			OnPump(round);
		}
		return 0;
	};
}

inline void Remove()
{
	Game::hWnd = SavedWindow;
	OnPump = nullptr;
	Answer = nullptr;
	Platform::FindResourceHandler = nullptr;
	Platform::LoadResourceHandler = nullptr;
	Platform::LockResourceHandler = nullptr;
	Platform::CreateDialogIndirectHandler = nullptr;
	Platform::SetWindowLongHandler = nullptr;
	Platform::WindowLongHandler = nullptr;
	Platform::DialogItemHandler = nullptr;
	Platform::DialogControlIdHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::EnableWindowHandler = nullptr;
	Platform::InvalidateRectHandler = nullptr;
	Platform::UpdateWindowHandler = nullptr;
	Platform::ForegroundWindowHandler = nullptr;
	Platform::DestroyWindowHandler = nullptr;
	Platform::FocusHandler = nullptr;
	Platform::PeekWindowMessageHandler = nullptr;
	Clear_Stack();
}

} // namespace W23dStage
