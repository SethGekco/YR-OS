#pragma once

// A small world of Win32 windows for the owner-drawn dialogs' set-up (wave
// 19a, foundation): windows with a parent, a class, a style, an id, a user
// value, a window procedure, a text and rectangles, answered through the
// Platform handlers; the calls that change something are logged in order.
// New windows (CreateWindowExA, CreateDialogParamA) are appended. The
// dictionaries keep their real tables (built by their start-up
// constructors); Clear empties them.
#include "platform/dialogcontrol.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace W19a {

struct Win
{
	void * Parent = nullptr;
	std::string Class;
	std::intptr_t Style = 0;
	std::intptr_t Id = 0;
	std::intptr_t UserData = 0;
	std::intptr_t Procedure = 0;
	LTRBStruct Rect{};
	LTRBStruct Client{};
	std::string Text;
	int Enabled = 1;
	int Shown = 0;
	bool Destroyed = false;
};

int const Capacity = 32;
inline Win Windows[Capacity];
inline char Handles[Capacity];
inline int Count = 0;
inline std::vector<std::string> Log;

inline void * Handle(int index)
{
	return &Handles[index];
}

inline int IndexOf(void const * window)
{
	for (int i = 0; i < Capacity; ++i) {
		if (window == &Handles[i]) {
			return i;
		}
	}
	return -1;
}

inline Win * Find(void const * window)
{
	int const index = IndexOf(window);
	return index >= 0 && index < Count ? &Windows[index] : nullptr;
}

inline std::string Name(void const * window)
{
	if (window == nullptr) {
		return "null";
	}
	int const index = IndexOf(window);
	return index >= 0 ? "w" + std::to_string(index) : "?";
}

inline std::string Hex(std::uintptr_t value)
{
	char text[32];
	std::snprintf(text, sizeof(text), "0x%llX", static_cast<unsigned long long>(value));
	return text;
}

// A new window `index` (Count grows to it): its parent, class, style and
// rectangle (the client area the same size, corner 0, 0).
inline Win & Add(void * parent, char const * className, std::intptr_t style, LTRBStruct rect = LTRBStruct{})
{
	int const index = Count++;
	Win & window = Windows[index];
	window = Win{};
	window.Parent = parent;
	window.Class = className;
	window.Style = style;
	window.Rect = rect;
	window.Client = LTRBStruct{0, 0, rect.Right - rect.Left, rect.Bottom - rect.Top};
	return window;
}

inline LTRBStruct Box(int left, int top, int width, int height)
{
	return LTRBStruct{left, top, left + width, top + height};
}

// Every entry of `dict` freed, Count 0 (its table kept).
template<class V>
void Clear(Dictionary<void *, V> & dict)
{
	if (dict.Table != nullptr) {
		for (unsigned i = 0; i < dict.TableSize; ++i) {
			auto * node = dict.Table[i];
			while (node != nullptr) {
				auto * const next = node->Next;
				delete node;
				node = next;
			}
			dict.Table[i] = nullptr;
		}
	}
	dict.Count = 0;
}

// Children of `parent` among the first `limit` windows, depth first, each
// window's in index order (a window made during the enumeration is not
// enumerated, as in Windows).
inline bool Enumerate(void * parent, Platform::EnumChildProc proc, std::intptr_t param, int limit)
{
	for (int i = 0; i < limit; ++i) {
		if (Windows[i].Parent == parent && !Windows[i].Destroyed) {
			if (proc(Handle(i), param) == 0) {
				return false;
			}
			if (!Enumerate(Handle(i), proc, param, limit)) {
				return false;
			}
		}
	}
	return true;
}

inline std::intptr_t LongOf(Win const & window, int index)
{
	switch (index) {
	case -16:
		return window.Style;
	case -12:
		return window.Id;
	case -21:
		return window.UserData;
	case -4:
		return window.Procedure;
	case -8:
		return reinterpret_cast<std::intptr_t>(window.Parent);
	default:
		return 0;
	}
}

// No windows, nothing logged, the dictionaries empty; the handlers installed.
inline void Reset()
{
	for (Win & window : Windows) {
		window = Win{};
	}
	Count = 0;
	Log.clear();
	Clear(OwnerDraw::Dialogs);
	Clear(OwnerDraw::DialogProcs);
	Clear(OwnerDraw::SubclassProcs);
	Platform::ClassNameHandler = [](void * window, char * buffer, int size) {
		Win const * const found = Find(window);
		std::string const name = found != nullptr ? found->Class : std::string();
		std::snprintf(buffer, static_cast<std::size_t>(size), "%s", name.c_str());
		return static_cast<int>(name.size());
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		Win const * const found = Find(window);
		return found != nullptr ? LongOf(*found, index) : 0;
	};
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		Log.push_back("setlong " + Name(window) + " " + std::to_string(index) + " "
			+ (index == -21 && value != 0 ? std::string("info") : Hex(static_cast<std::uintptr_t>(value))));
		Win * const found = Find(window);
		if (found == nullptr) {
			return 0;
		}
		std::intptr_t const old = LongOf(*found, index);
		switch (index) {
		case -16:
			found->Style = value;
			break;
		case -12:
			found->Id = value;
			break;
		case -21:
			found->UserData = value;
			break;
		case -4:
			found->Procedure = value;
			break;
		default:
			break;
		}
		return old;
	};
	Platform::ParentHandler = [](void * window) -> void * {
		Win const * const found = Find(window);
		return found != nullptr ? found->Parent : nullptr;
	};
	Platform::WindowRectHandler = [](void * window, LTRBStruct * rect) {
		Win const * const found = Find(window);
		if (found == nullptr) {
			return 0;
		}
		*rect = found->Rect;
		return 1;
	};
	// An unknown window (the absent game window too) fails with a zero
	// rectangle written: the executable reads the rectangle whatever the
	// answer (the stack's words otherwise; see FIX UIDisplayRectOrigin and
	// PaintRectsUnset).
	Platform::ClientRectHandler = [](void * window, LTRBStruct * rect) {
		Win const * const found = Find(window);
		if (found == nullptr) {
			*rect = LTRBStruct{};
			return 0;
		}
		*rect = found->Client;
		return 1;
	};
	Platform::EnumChildWindowsHandler = [](void * parent, Platform::EnumChildProc proc, std::intptr_t param) {
		Log.push_back("enum " + Name(parent) + " " + std::to_string(param));
		Enumerate(parent, proc, param, Count);
		return 1;
	};
	Platform::CreateWindowExHandler = [](unsigned exStyle, char const * className, char const * windowName,
		unsigned style, int x, int y, int width, int height, void * parent, void * menu, void * instance,
		void * param) -> void * {
		Log.push_back("create " + std::string(className) + " " + Hex(style) + " " + std::to_string(x) + ","
			+ std::to_string(y) + " " + std::to_string(width) + "x" + std::to_string(height) + " in " + Name(parent)
			+ (exStyle != 0 || windowName != nullptr || menu != nullptr || instance != nullptr || param != nullptr
				? " extra" : ""));
		Win & made = Add(parent, className, static_cast<std::intptr_t>(style), Box(x, y, width, height));
		made.Id = 0x7777;
		return Handle(Count - 1);
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		Log.push_back("enable " + Name(window) + " " + std::to_string(enable));
		Win * const found = Find(window);
		int const old = found != nullptr && found->Enabled == 0 ? 1 : 0;
		if (found != nullptr) {
			found->Enabled = enable;
			found->Style = enable != 0 ? found->Style & ~std::intptr_t{0x08000000} : found->Style | 0x08000000; // WS_DISABLED
		}
		return old;
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		Log.push_back("show " + Name(window) + " " + std::to_string(command));
		Win * const found = Find(window);
		if (found != nullptr) {
			found->Shown = command;
			found->Style = command != 0 ? found->Style | 0x10000000 : found->Style & ~std::intptr_t{0x10000000}; // WS_VISIBLE
		}
		return 0;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		Log.push_back("send " + Name(window) + " " + Hex(message) + " " + Hex(wParam)
			+ (lParam != 0 && message != 0x497 ? " ptr" : " 0"));
		return 0;
	};
	Platform::CallWindowProcHandler = [](std::uintptr_t procedure, void * window, unsigned message,
		std::uintptr_t wParam, std::intptr_t lParam) -> std::intptr_t {
		Log.push_back("call " + Hex(procedure) + " " + Name(window) + " " + Hex(message) + " " + Hex(wParam));
		Win const * const found = Find(window);
		if (message == 0xD && found != nullptr && !found->Text.empty()) {
			std::snprintf(reinterpret_cast<char *>(lParam), wParam, "%s", found->Text.c_str());
			return static_cast<std::intptr_t>(found->Text.size());
		}
		return 0;
	};
	Platform::RegisterClassHandler = [](Platform::WindowClass const * windowClass) -> unsigned short {
		Log.push_back("register " + std::string(windowClass->ClassName) + " " + Hex(windowClass->Style) + " "
			+ Hex(windowClass->Procedure) + " "
			+ (windowClass->MenuName != nullptr ? std::string(windowClass->MenuName) : std::string("nomenu")));
		return 1;
	};
	Platform::MoveWindowHandler = [](void * window, int x, int y, int width, int height, int repaint) {
		Log.push_back("move " + Name(window) + " " + std::to_string(x) + "," + std::to_string(y) + " "
			+ std::to_string(width) + "x" + std::to_string(height) + " " + std::to_string(repaint));
		return 1;
	};
	Platform::CreateDialogParamHandler = [](void * instance, char const * name, void * parent,
		Platform::DialogProc proc, std::intptr_t param) -> void * {
		Log.push_back("dialog " + Hex(reinterpret_cast<std::uintptr_t>(name)) + " in " + Name(parent)
			+ (instance != nullptr || param != 0 ? " extra" : "")
			+ (proc != nullptr && proc(nullptr, 0x110, 0, 0) == 0 ? " proc0" : " proc?"));
		Win & made = Add(nullptr, "#32770", 0, Box(0, 0, 600, 326));
		made.Client = LTRBStruct{0, 0, 600, 326};
		return Handle(Count - 1);
	};
	Platform::DestroyWindowHandler = [](void * window) {
		Log.push_back("destroy " + Name(window));
		Win * const found = Find(window);
		if (found != nullptr) {
			found->Destroyed = true;
		}
		return 1;
	};
	Platform::InvalidateRectHandler = [](void * window, void const * rect, int erase) {
		auto const * const box = static_cast<LTRBStruct const *>(rect);
		Log.push_back("invalidate " + Name(window) + " "
			+ (box != nullptr ? std::to_string(box->Left) + "," + std::to_string(box->Top) + "," + std::to_string(box->Right)
					+ "," + std::to_string(box->Bottom)
							  : std::string("all"))
			+ " " + std::to_string(erase));
		return 1;
	};
	Platform::UpdateWindowHandler = [](void * window) {
		Log.push_back("update " + Name(window));
		return 1;
	};
	Platform::SystemMetricsHandler = [](int index) {
		Log.push_back("metrics " + std::to_string(index));
		return 1;
	};
}

inline void Uninstall()
{
	Platform::ClassNameHandler = nullptr;
	Platform::WindowLongHandler = nullptr;
	Platform::SetWindowLongHandler = nullptr;
	Platform::ParentHandler = nullptr;
	Platform::WindowRectHandler = nullptr;
	Platform::ClientRectHandler = nullptr;
	Platform::EnumChildWindowsHandler = nullptr;
	Platform::CreateWindowExHandler = nullptr;
	Platform::EnableWindowHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::CallWindowProcHandler = nullptr;
	Platform::RegisterClassHandler = nullptr;
	Platform::MoveWindowHandler = nullptr;
	Platform::CreateDialogParamHandler = nullptr;
	Platform::DestroyWindowHandler = nullptr;
	Platform::InvalidateRectHandler = nullptr;
	Platform::UpdateWindowHandler = nullptr;
	Platform::SystemMetricsHandler = nullptr;
	Clear(OwnerDraw::Dialogs);
	Clear(OwnerDraw::DialogProcs);
	Clear(OwnerDraw::SubclassProcs);
}

// The log from `from` on, one entry per line.
inline std::string Since(std::size_t from)
{
	std::string text;
	for (std::size_t i = from; i < Log.size(); ++i) {
		text += Log[i];
		text += '\n';
	}
	return text;
}

} // namespace W19a
