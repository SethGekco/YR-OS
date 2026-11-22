#pragma once

// A stand-in for the internet lobby's user list (wave 22w, WOL pass):
// WOL::Refresh_Lobby_Lists (0x783C80) talks to its dialog's list 0x53E
// and count 0x60B only through GetDlgItem, SendMessage, GetWindowLong and
// InvalidateRect. A Scope answers those for its List: the items (the
// owner-drawn add 0x4CC appends, LB_RESETCONTENT empties), the single
// selection (LB_GETCURSEL, LB_SETCURSEL), the wide texts (0x4CF says
// every item has one, 0x4B6 copies it), the exact search 0x4CA, the top
// index, the selection count it is told to answer (LB_GETSELCOUNT), the
// redraw switch 0x49D, the item data (LB_SETITEMDATA) and the owner-draw
// cells 0x4A8 (copied: column, row, kind, label, text, colour, picture,
// extra); the count control keeps its text (0x4B4). The dialog is the
// stand-in W22wUsers::Dialog, which the test puts on UI::DialogStack
// with the value it wants; every other window goes to the handlers
// installed before the Scope, which it puts back at its end.
#include "core/basicstructures.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/wstring.h"
#include "ui/netshare.h"

#include <cstdint>
#include <string>
#include <vector>

namespace W22wUsers {

inline char Dialog = 0;   // the list's dialog
inline char ListBox = 0;  // its control 0x53E
inline char CountBox = 0; // its control 0x60B

struct Cell
{
	int Column = 0;
	int Row = 0;
	int Kind = 0;
	std::u16string Label;
	std::u16string Text;
	int Color = 0;
	void * Image = nullptr;
	int Extra = 0;
};

inline std::u16string Wide(WideChar const * text)
{
	std::u16string out;
	for (; text != nullptr && *text != 0; ++text) {
		out.push_back(static_cast<char16_t>(*text));
	}
	return out;
}

struct Scope;
inline Scope * Active = nullptr;

struct Scope
{
	std::vector<std::u16string> Items;
	std::vector<std::intptr_t> Data; // LB_SETITEMDATA, by item
	int CurSel = -1;
	int Top = 0;
	std::intptr_t SelCount = 0; // LB_GETSELCOUNT's answer
	std::intptr_t Style = 0;    // GetWindowLong(GWL_STYLE)'s answer
	int Resets = 0;
	std::vector<std::intptr_t> Redraws; // the 0x49D settings in order
	std::vector<int> SetCurSels;
	std::vector<Cell> Cells;
	std::string Counts;
	int Invalidated = 0;

	Scope()
		: Item(Platform::DialogItemHandler)
		, Send(Platform::SendMessageHandler)
		, Long(Platform::WindowLongHandler)
		, Invalidate(Platform::InvalidateRectHandler)
	{
		Active = this;
		Platform::DialogItemHandler = &On_Item;
		Platform::SendMessageHandler = &On_Send;
		Platform::WindowLongHandler = &On_Long;
		Platform::InvalidateRectHandler = &On_Invalidate;
	}

	~Scope()
	{
		Platform::DialogItemHandler = Item;
		Platform::SendMessageHandler = Send;
		Platform::WindowLongHandler = Long;
		Platform::InvalidateRectHandler = Invalidate;
		Active = nullptr;
	}

	Scope(Scope const &) = delete;
	Scope & operator=(Scope const &) = delete;

	// The cells of one column, by row.
	std::vector<Cell> Column(int column) const
	{
		std::vector<Cell> cells;
		for (Cell const & cell : Cells) {
			if (cell.Column == column) {
				cells.push_back(cell);
			}
		}
		return cells;
	}

private:
	void * (*Item)(void *, int);
	std::intptr_t (*Send)(void *, unsigned, std::uintptr_t, std::intptr_t);
	std::intptr_t (*Long)(void *, int);
	int (*Invalidate)(void *, void const *, int);

	static void * On_Item(void * dialog, int id)
	{
		if (dialog == &Dialog) {
			return id == 0x53E ? &ListBox : id == 0x60B ? &CountBox : nullptr;
		}
		return Active->Item != nullptr ? Active->Item(dialog, id) : nullptr;
	}

	static std::intptr_t On_Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
	{
		Scope & self = *Active;
		if (window == &CountBox) {
			if (message == 0x4B4) {
				self.Counts = reinterpret_cast<char const *>(lParam);
			}
			return 0;
		}
		if (window != &ListBox) {
			return self.Send != nullptr ? self.Send(window, message, wParam, lParam) : 0;
		}
		switch (message) {
		case 0x184: // LB_RESETCONTENT
			self.Items.clear();
			self.Data.clear();
			self.CurSel = -1;
			++self.Resets;
			return 0;
		case 0x4CC: // the owner-drawn add
			self.Items.push_back(Wide(reinterpret_cast<WideChar const *>(lParam)));
			self.Data.push_back(0);
			return static_cast<std::intptr_t>(self.Items.size()) - 1;
		case 0x19A: // LB_SETITEMDATA
			if (wParam < self.Data.size()) {
				self.Data[wParam] = lParam;
			}
			return 0;
		case 0x18B: // LB_GETCOUNT
			return static_cast<std::intptr_t>(self.Items.size());
		case 0x188: // LB_GETCURSEL
			return self.CurSel;
		case 0x186: // LB_SETCURSEL
			self.CurSel = static_cast<int>(wParam);
			self.SetCurSels.push_back(static_cast<int>(wParam));
			return 0;
		case 0x4CF: // has a wide text
			return 1;
		case 0x4B6: { // the wide text
			auto * const out = reinterpret_cast<WideChar *>(lParam);
			std::u16string const & text = wParam < self.Items.size() ? self.Items[wParam] : std::u16string();
			std::size_t i = 0;
			for (; i < text.size(); ++i) {
				out[i] = static_cast<WideChar>(text[i]);
			}
			out[i] = 0;
			return static_cast<std::intptr_t>(i);
		}
		case 0x4CA: { // the exact search
			std::u16string const text = Wide(reinterpret_cast<WideChar const *>(lParam));
			for (std::size_t i = 0; i < self.Items.size(); ++i) {
				if (self.Items[i] == text) {
					return static_cast<std::intptr_t>(i);
				}
			}
			return -1;
		}
		case 0x18E: // LB_GETTOPINDEX
			return self.Top;
		case 0x197: // LB_SETTOPINDEX
			self.Top = static_cast<int>(wParam);
			return 0;
		case 0x190: // LB_GETSELCOUNT
			return self.SelCount;
		case 0x49D:
			self.Redraws.push_back(lParam);
			return 0;
		case 0x4A8: { // the cell
			auto const * const cell = reinterpret_cast<NetShare::ListCell const *>(lParam);
			Cell copy;
			copy.Column = static_cast<int>(wParam & 0xFFFF);
			copy.Row = static_cast<int>(wParam >> 16);
			copy.Kind = cell->Kind;
			copy.Label = Wide(cell->Label.PeekBuffer());
			copy.Text = Wide(cell->Text.PeekBuffer());
			copy.Color = cell->Color;
			copy.Image = cell->Image;
			copy.Extra = cell->Extra;
			self.Cells.push_back(copy);
			return 0;
		}
		default:
			return 0;
		}
	}

	static std::intptr_t On_Long(void * window, int index)
	{
		if (window == &ListBox) {
			return index == -16 ? Active->Style : 0;
		}
		return Active->Long != nullptr ? Active->Long(window, index) : 0;
	}

	static int On_Invalidate(void * window, void const * rect, int erase)
	{
		if (window == &ListBox) {
			++Active->Invalidated;
			return 1;
		}
		return Active->Invalidate != nullptr ? Active->Invalidate(window, rect, erase) : 0;
	}
};

} // namespace W22wUsers
