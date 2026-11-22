#pragma once

// The "insert the disc" dialog (UI::InsertCDDialog, 0x623CD0, real since
// wave 22a) driven through the platform handlers: its template found, the
// dialog made (one window, Dialog), the text sent to control 0x5B0 kept
// (Text), the dialog's value (index 8) kept, and the button pressed through
// its procedure on the first pump round of each dialog: the answer of
// OnShow (0x5C1 OK, 0x5C0 cancel), which may look at the world the dialog
// sees. Game::hWnd must be set for the pump to look for messages
// (Message_Pump returns at once without a game window); Install sets it to
// GameWindow and Remove puts it back. Without OnShow the dialog is
// cancelled.
#include "game/globals.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "ui/ui.h"

#include <cstdint>
#include <functional>

namespace W22aCD {

inline char Template = 0;
inline char Dialog = 0;
inline char GameWindow = 0;
inline std::intptr_t Value = 0;
inline WideChar const * Text = nullptr;
inline int Made = 0;
inline int Destroyed = 0;
inline int Presses = 0;
inline bool Waiting = false;
inline std::function<int()> OnShow;
inline void * SavedWindow = nullptr;

inline void * Item(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x20000 + id));
}

inline void Install(std::function<int()> onShow)
{
	OnShow = std::move(onShow);
	Made = 0;
	Destroyed = 0;
	Presses = 0;
	Waiting = false;
	Text = nullptr;
	Value = 0;
	SavedWindow = Game::hWnd;
	Game::hWnd = &GameWindow;
	Platform::FindResourceHandler = [](void *, char const *, char const *) -> void * { return &Template; };
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc,
												std::intptr_t) -> void * {
		++Made;
		Waiting = true;
		return &Dialog;
	};
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		if (window == &Dialog && index == 8) {
			Value = value;
		}
		return 0;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		return window == &Dialog && index == 8 ? Value : 0;
	};
	Platform::DialogItemHandler = [](void *, int id) { return Item(id); };
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
		-> std::intptr_t {
		if (window == Item(0x5B0) && message == 0x4B2) {
			Text = reinterpret_cast<WideChar const *>(lParam);
		}
		return 0;
	};
	Platform::ShowWindowHandler = [](void *, int) { return 0; };
	Platform::ForegroundWindowHandler = [](void *) { return 1; };
	Platform::DestroyWindowHandler = [](void * gone) {
		if (gone == &Dialog) {
			++Destroyed;
			Value = 0;
		}
		return 1;
	};
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };
	Platform::PeekWindowMessageHandler = [](Platform::Message *, void *, unsigned, unsigned, unsigned) -> int {
		if (Waiting) {
			Waiting = false;
			++Presses;
			int const id = OnShow ? OnShow() : 0x5C0;
			UI::InsertCDDialogProc(&Dialog, 0x111, static_cast<std::uintptr_t>(id), 0); // WM_COMMAND
		}
		return 0;
	};
}

inline void Remove()
{
	Game::hWnd = SavedWindow;
	OnShow = nullptr;
	Platform::FindResourceHandler = nullptr;
	Platform::LoadResourceHandler = nullptr;
	Platform::LockResourceHandler = nullptr;
	Platform::CreateDialogIndirectHandler = nullptr;
	Platform::SetWindowLongHandler = nullptr;
	Platform::WindowLongHandler = nullptr;
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::ForegroundWindowHandler = nullptr;
	Platform::DestroyWindowHandler = nullptr;
	Platform::FocusHandler = nullptr;
	Platform::PeekWindowMessageHandler = nullptr;
}

} // namespace W22aCD
