#pragma once

// Stand-in owner-drawn list boxes for the network dialogs' chat output
// (wave 20a, WOL pass): NetShare::List_Add_Line and List_Add_Text talk to
// their box only through SendMessage, GetWindowRect, GetDC and ReleaseDC.
// A Box answers the messages they send (the redraw switch 0x49D, the top
// item LB_GETTOPINDEX, the count LB_GETCOUNT, the item height
// LB_GETITEMHEIGHT, LB_DELETESTRING, the coloured add 0x4CD, the colour
// 0x498, LB_SETTOPINDEX, the margin question 0x4A0, the device context
// 0x49E) and keeps its items; every item added to any box is also in
// `Added`, in order. Windows that are no Box go to the handlers that were
// installed before the Scope. GetWindowRect gives a Box its Rect.
#include "core/basicstructures.h"
#include "platform/gdi.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "session/netsharechat.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace W20wChat {

struct Box
{
	struct Item
	{
		std::u16string Text;
		int Color = -1; // -1: never given one (0x498)
		std::size_t Logged = 0; // its place in Log()
	};

	std::vector<Item> Items;
	LTRBStruct Rect{0, 0, 200, 100};
	int Top = 0;
	int ItemHeight = 10;
	std::intptr_t Redraw = 0;      // the 0x49D setting
	std::intptr_t Answer4A0 = 0;   // the margin question's answer
	std::intptr_t Context = 0;     // the last 0x49E context
	std::vector<unsigned> Messages; // every message, in order
};

struct Added
{
	Box * Where;
	std::u16string Text;
	int Color = -1; // as the item's
};

inline std::vector<Box *> & Boxes()
{
	static std::vector<Box *> boxes;
	return boxes;
}

inline std::vector<Added> & Log()
{
	static std::vector<Added> log;
	return log;
}

inline Box * Find(void * window)
{
	for (Box * box : Boxes()) {
		if (box == window) {
			return box;
		}
	}
	return nullptr;
}

struct Saved
{
	std::intptr_t (*Send)(void *, unsigned, std::uintptr_t, std::intptr_t);
	int (*Rect)(void *, LTRBStruct *);
};

inline Saved & Before()
{
	static Saved saved{nullptr, nullptr};
	return saved;
}

inline std::intptr_t Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	Box * const box = Find(window);
	if (box == nullptr) {
		return Before().Send != nullptr ? Before().Send(window, message, wParam, lParam) : 0;
	}
	box->Messages.push_back(message);
	switch (message) {
	case 0x49D: {
		std::intptr_t const old = box->Redraw;
		box->Redraw = lParam;
		return old;
	}
	case 0x18E:
		return box->Top;
	case 0x18B:
		return static_cast<std::intptr_t>(box->Items.size());
	case 0x1A1:
		return box->ItemHeight;
	case 0x182:
		if (wParam < box->Items.size()) {
			box->Items.erase(box->Items.begin() + static_cast<std::ptrdiff_t>(wParam));
			if (static_cast<int>(wParam) < box->Top) {
				--box->Top;
			}
		}
		return static_cast<std::intptr_t>(box->Items.size());
	case 0x4CD: {
		std::u16string text;
		for (auto const * c = reinterpret_cast<WideChar const *>(lParam); c != nullptr && *c != 0; ++c) {
			text.push_back(static_cast<char16_t>(*c));
		}
		box->Items.push_back(Box::Item{text, -1, Log().size()});
		Log().push_back(Added{box, text, -1});
		return static_cast<std::intptr_t>(box->Items.size()) - 1;
	}
	case 0x498:
		if (wParam < box->Items.size()) {
			box->Items[wParam].Color = static_cast<int>(lParam);
			Log()[box->Items[wParam].Logged].Color = static_cast<int>(lParam);
		}
		return 0;
	case 0x197:
		box->Top = static_cast<int>(wParam);
		return 0;
	case 0x4A0:
		return box->Answer4A0;
	case 0x49E:
		box->Context = lParam;
		return 0;
	default:
		return 0;
	}
}

inline int Rect(void * window, LTRBStruct * rect)
{
	Box * const box = Find(window);
	if (box == nullptr) {
		return Before().Rect != nullptr ? Before().Rect(window, rect) : 0;
	}
	*rect = box->Rect;
	return 1;
}

// The boxes' handlers installed for the scope's life (the earlier ones
// answer every other window); the boxes and the log emptied at both ends.
struct Scope
{
	Scope()
	{
		Before() = Saved{Platform::SendMessageHandler, Platform::WindowRectHandler};
		Platform::SendMessageHandler = &Send;
		Platform::WindowRectHandler = &Rect;
		Platform::GetDCHandler = [](void *) -> void * { return reinterpret_cast<void *>(0xDC); };
		Platform::ReleaseDCHandler = [](void *, void *) { return 1; };
		Boxes().clear();
		Log().clear();
	}
	~Scope()
	{
		Platform::SendMessageHandler = Before().Send;
		Platform::WindowRectHandler = Before().Rect;
		Platform::GetDCHandler = nullptr;
		Platform::ReleaseDCHandler = nullptr;
		Boxes().clear();
		Log().clear();
	}
	Scope(Scope const &) = delete;
	Scope & operator=(Scope const &) = delete;
};

} // namespace W20wChat
