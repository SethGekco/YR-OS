// VERIFIES 0x618D40
// VERIFIES 0x61B530
// VERIFIES 0x619E80
//
// OwnerDraw::ListBoxHandlerProc (wave 25b, the second OwnerDraw fork):
// the expected values worked out by hand from the disassembly of
// 0x618D40-0x61C689. The list box is w1 (10,20, 100 by 60) in the dialog
// w0 (300 by 200), ControlInsetPx 1: client 0,0 to 98,58 after the inset,
// display 11,21 to 109,79, the scroll bar 2 + 0x12 = 20 wide. The stock
// list box behind it is a small model here (its procedure Stock in
// DialogProcs); messages sent to w1 go to the owner-drawn procedure, as
// the subclass would route them.
#include "w25w_od_world.h"

#include "bitfont/bitfont.h"
#include "graphics/surface.h"
#include "platform/gdiwindow.h"
#include "platform/postmessage.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "ui/netshare.h"
#include "ui/ownerdrawhandlers2.h"

#include <cstring>
#include <string>
#include <vector>

namespace {

using W25wOd::Check;
using ListNode = OwnerDrawDialogElement::ListNode;
using OwnerDraw::CountedArray;
using OwnerDraw::ListRow;
using OwnerDraw::ListCellArray;

std::uintptr_t const Stock = 0x5100;

struct StockItem
{
	std::string Text;
	std::intptr_t Data = 0;
};

std::vector<StockItem> Items;
int ItemHeight = 15;
int LastSetHeight = -1;
int BarPosition = 0;
int BarMax = -99;
int BarPos = -99;
int BarInfos = 0;
std::vector<std::string> Forwarded; // the messages the stock procedure got (but the queries)

void * Dialog = nullptr;
void * List = nullptr;

std::string Hex(std::uintptr_t value)
{
	return W19a::Hex(value);
}

std::intptr_t StockProcedure(unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	int const size = static_cast<int>(Items.size());
	int const at = static_cast<int>(wParam);
	switch (message) {
	case 0x18B: // LB_GETCOUNT
		return size;
	case 0x1A1: // LB_GETITEMHEIGHT
		return ItemHeight;
	case 0x199: // LB_GETITEMDATA
		return at >= 0 && at < size ? Items[at].Data : -1;
	default:
		break;
	}
	Forwarded.push_back(Hex(message) + " " + Hex(wParam));
	switch (message) {
	case 0x180: // LB_ADDSTRING
		Items.push_back(StockItem{reinterpret_cast<char const *>(lParam)});
		return size;
	case 0x181: { // LB_INSERTSTRING
		int const place = at == -1 ? size : at;
		if (place < 0 || place > size) {
			return -1;
		}
		Items.insert(Items.begin() + place, StockItem{reinterpret_cast<char const *>(lParam)});
		return place;
	}
	case 0x182: // LB_DELETESTRING
		if (at < 0 || at >= size) {
			return -1;
		}
		Items.erase(Items.begin() + at);
		return size - 1;
	case 0x184: // LB_RESETCONTENT
		Items.clear();
		return 0;
	case 0x19A: // LB_SETITEMDATA
		if (at < 0 || at >= size) {
			return -1;
		}
		Items[at].Data = lParam;
		return 0;
	case 0x1A0: // LB_SETITEMHEIGHT
		LastSetHeight = static_cast<int>(lParam);
		return 0;
	case 0x150: // CB_GETITEMDATA: not a list box message
		return -1;
	default:
		return 0;
	}
}

void * Bar()
{
	return OwnerDraw::ListBoxPointersOf(List).ScrollBar;
}

// The world: w0 the dialog, w1 the list box (ID 0x7B, `style`), both in
// Dialogs, the stock procedure behind w1.
OwnerDrawDialogElement * Stage(std::intptr_t style)
{
	W25wOd::Reset();
	Items.clear();
	Forwarded.clear();
	ItemHeight = 15;
	LastSetHeight = -1;
	BarPosition = 0;
	BarMax = -99;
	BarPos = -99;
	BarInfos = 0;
	OwnerDraw::ControlInsetPx = 1;
	Unsorted::PCXInitialized = 1;
	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 300, 200));
	Dialog = W19a::Handle(0);
	W19a::Win & list = W19a::Add(Dialog, "ListBox", style, W19a::Box(10, 20, 100, 60));
	list.Id = 0x7B;
	List = W19a::Handle(1);
	W25wOd::Enter(Dialog, 0);
	OwnerDraw::DialogProcs.Insert(List, Stock);
	OwnerDraw::ForgetListBoxPointers(List);
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		if (window == List) {
			return OwnerDraw::ListBoxHandlerProc(List, message, wParam, lParam);
		}
		if (window != nullptr && window == Bar()) {
			if (message == 0xE1) { // SBM_GETPOS
				return BarPosition;
			}
			if (message == 0xE9) { // SBM_SETSCROLLINFO
				auto const * const info = reinterpret_cast<OwnerDraw::ScrollInfo const *>(lParam);
				BarMax = info->Max;
				BarPos = info->Pos;
				++BarInfos;
				return 0;
			}
		}
		W19a::Log.push_back("send " + W19a::Name(window) + " " + Hex(message) + " " + Hex(wParam) + " "
			+ (lParam == reinterpret_cast<std::intptr_t>(List) ? std::string("w1") : Hex(static_cast<std::uintptr_t>(lParam))));
		return 0;
	};
	Platform::CallWindowProcHandler = [](std::uintptr_t procedure, void * window, unsigned message, std::uintptr_t wParam,
		std::intptr_t lParam) -> std::intptr_t {
		if (procedure == Stock && window == List) {
			return StockProcedure(message, wParam, lParam);
		}
		W19a::Log.push_back("call " + Hex(procedure) + " " + W19a::Name(window) + " " + Hex(message));
		return 0;
	};
	Platform::PostMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) {
		W19a::Log.push_back("post " + W19a::Name(window) + " " + Hex(message) + " " + Hex(wParam) + " "
			+ (lParam == reinterpret_cast<std::intptr_t>(List) ? std::string("w1") : std::string("?")));
		return 1;
	};
	Platform::WindowPosHandler = [](void * window, void *, int x, int y, int width, int height, unsigned flags) {
		W19a::Log.push_back("pos " + W19a::Name(window) + " " + std::to_string(x) + "," + std::to_string(y) + " "
			+ std::to_string(width) + "x" + std::to_string(height) + " " + std::to_string(flags));
		return 1;
	};
	Platform::FocusHandler = [](void * window) -> void * {
		W19a::Log.push_back("focus " + W19a::Name(window));
		return nullptr;
	};
	Platform::BringWindowToTopHandler = [](void * window) {
		W19a::Log.push_back("top " + W19a::Name(window));
		return 1;
	};
	// Windows answers the canonical class name ("ScrollBar") for the
	// "Scrollbar" the list box makes.
	Platform::CreateWindowExHandler = [](unsigned, char const * className, char const *, unsigned style, int x, int y,
		int width, int height, void * parent, void *, void *, void *) -> void * {
		W19a::Log.push_back("create " + std::string(className) + " " + Hex(style) + " " + std::to_string(x) + ","
			+ std::to_string(y) + " " + std::to_string(width) + "x" + std::to_string(height) + " in " + W19a::Name(parent));
		W19a::Add(parent, std::strcmp(className, "Scrollbar") == 0 ? "ScrollBar" : className, static_cast<std::intptr_t>(style),
			W19a::Box(x, y, width, height));
		return W19a::Handle(W19a::Count - 1);
	};
	return W25wOd::Enter(List, 4);
}

void Unstage()
{
	OwnerDraw::ForgetListBoxPointers(List);
	Platform::PostMessageHandler = nullptr;
	Platform::WindowPosHandler = nullptr;
	Platform::FocusHandler = nullptr;
	Platform::TextMetricsHandler = nullptr;
	W25wOd::Uninstall();
}

std::intptr_t Send(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return OwnerDraw::ListBoxHandlerProc(List, message, wParam, lParam);
}

bool Logged(std::string const & line)
{
	for (std::string const & entry : W19a::Log) {
		if (entry == line) {
			return true;
		}
	}
	return false;
}

int CountLogged(std::string const & line)
{
	int count = 0;
	for (std::string const & entry : W19a::Log) {
		if (entry == line) {
			++count;
		}
	}
	return count;
}

std::u16string Wide(char const * text)
{
	std::u16string out;
	for (; *text != 0; ++text) {
		out.push_back(static_cast<char16_t>(*text));
	}
	return out;
}

// Texts, item data and finding (0x4C7/0x4C8/0x4CD, 0x4B6/0x4B7, LB_GETTEXTLEN,
// 0x4CF, LB_GET/SETITEMDATA, 0x150, 0x4C5/0x4C6/0x4C9/0x4CA).
void TestTexts()
{
	OwnerDrawDialogElement * const element = Stage(0);
	std::u16string const alpha = Wide("Alpha");
	Check(Send(0x4CD, 0, reinterpret_cast<std::intptr_t>(alpha.c_str())) == 0, "0x4CD adds at 0");
	Check(Send(0x4C8, 0, reinterpret_cast<std::intptr_t>("beta")) == 1, "0x4C8 adds at 1");
	Check(Send(0x4C7, 0, reinterpret_cast<std::intptr_t>("Gamma")) == 0, "0x4C7 inserts at 0");
	Check(Items.size() == 3 && Items[0].Text == "Gamma" && Items[1].Text == "Alpha" && Items[2].Text == "beta",
		"the stock items got the narrow texts");
	Check(Forwarded.size() == 6 && Forwarded[0] == "0x180 0x0" && Forwarded[1] == "0x19A 0x0" && Forwarded[4] == "0x181 0x0",
		"LB_ADDSTRING/LB_INSERTSTRING then LB_SETITEMDATA");
	// The nodes: newest first in the element's list.
	ListNode const * node = element->List;
	Check(node != nullptr && node->Data == 0 && node->Value == 0 && std::u16string(node->Text) == u"Gamma", "the newest node first");
	Check(node != nullptr && node->Next != nullptr && std::u16string(node->Next->Text) == u"beta"
			&& node->Next->Next != nullptr && node->Next->Next->Data == 1 && node->Next->Next->Next == nullptr,
		"three nodes, the wide one marked 1");
	Check(Items[1].Data == reinterpret_cast<std::intptr_t>(node->Next->Next), "the node is the item's data");

	WideChar wide[16] = {'x', 'x', 0};
	Check(Send(0x4B6, 1, reinterpret_cast<std::intptr_t>(wide)) == 5 && std::u16string(wide) == u"Alpha", "0x4B6 the wide text");
	char narrow[16] = "xx";
	Check(Send(0x4B7, 2, reinterpret_cast<std::intptr_t>(narrow)) == 4 && std::strcmp(narrow, "beta") == 0, "0x4B7 narrow");
	Check(Send(0x18A, 0) == 5, "LB_GETTEXTLEN");
	Check(Send(0x4CF, 0) == 0 && Send(0x4CF, 1) == 1, "0x4CF whether given wide");
	WideChar untouched[4] = {'q', 0};
	Check(Send(0x4B6, 9, reinterpret_cast<std::intptr_t>(untouched)) == 0 && untouched[0] == 0, "no item: 0, the buffer emptied");

	std::intptr_t const set = Send(0x19A, 1, 77);
	Check(set == Items[1].Data, "LB_SETITEMDATA answers the node");
	Check(Send(0x199, 1) == 77 && Send(0x150, 1) == 77, "LB_GETITEMDATA and 0x150 the value");
	Check(Send(0x199, 9) == -1, "no item: -1");

	std::u16string const al = Wide("al");
	std::u16string const betaUpper = Wide("BETA");
	Check(Send(0x4C9, 0, reinterpret_cast<std::intptr_t>(al.c_str())) == 1, "0x4C9 a prefix, case folded");
	Check(Send(0x4CA, 0, reinterpret_cast<std::intptr_t>(betaUpper.c_str())) == 2, "0x4CA a whole text");
	Check(Send(0x4C9, 2, reinterpret_cast<std::intptr_t>(al.c_str())) == -1, "from item 2 on: none");
	Check(Send(0x4C5, 1, reinterpret_cast<std::intptr_t>("gamma")) == -1, "0x4C5 from 1: none");
	Check(Send(0x4C5, 3, reinterpret_cast<std::intptr_t>("gamma")) == -1, "a start past the items: -1");
	// 0x4C6 selects (LB_SETCURSEL; its answer, 0): the old current item 0
	// (the element's word starts at 0) cleared, item 2 selected.
	W19a::Log.clear();
	Check(Send(0x4C6, 0, reinterpret_cast<std::intptr_t>("BETA")) == 0, "0x4C6 answers LB_SETCURSEL's 0");
	Check(element->Word(0xF4) == 2 && Send(0x188) == 2, "the current item 2");
	Check(CountLogged("send w0 0x111 0x1007B w1") == 3, "LBN_SELCHANGE for each LB_SETSEL and LB_SETCURSEL");
	CountedArray<int> const * const flags = OwnerDraw::ListBoxPointersOf(List).Selections;
	Check(flags != nullptr && flags->Count == 3 && flags->Capacity == 10 && flags->Items[0] == 0 && flags->Items[2] == 1,
		"the flags grown to the items");
	Check(Send(0x187, 2) == 1 && Send(0x187, 1) == 0 && Send(0x187, 3) == 0 && Send(0x187, static_cast<std::uintptr_t>(-1)) == 0,
		"LB_GETSEL");
	int out[4] = {-7, -7, -7, -7};
	Check(Send(0x191, 4, reinterpret_cast<std::intptr_t>(out)) == 1 && out[0] == 2 && out[1] == -7, "LB_GETSELITEMS");
	Check(Send(0x185, 1, 0) == 0, "LB_SETSEL answers 0");
	Check(Send(0x190) == 2, "LB_GETSELCOUNT");
	out[0] = -7;
	if constexpr (Fixes::Enabled) {
		Check(Send(0x191, 0, reinterpret_cast<std::intptr_t>(out)) == 0 && out[0] == -7, "FIX ListBoxSelItemsNoRoom");
	} else {
		Check(Send(0x191, 0, reinterpret_cast<std::intptr_t>(out)) == 1 && out[0] == 0, "no room: the first item written");
	}
	Check(Send(0x185, 1, -2) == -1, "LB_SETSEL below -1: -1");
	// LB_SETSEL past the items: the last item.
	Check(Send(0x185, 0, 9) == 0 && flags->Items[2] == 0 && flags->Count == 3, "LB_SETSEL 9 clears the last item");
	Check(Send(0x185, 1, -1) == 0 && flags->Items[0] == 1 && flags->Items[1] == 1 && flags->Items[2] == 1, "LB_SETSEL -1 all");

	// LB_DELETESTRING: item 1's flag removed, then the stock procedure.
	Send(0x185, 0, 1);
	Check(Send(0x182, 1) == 2, "LB_DELETESTRING forwarded (the stock's answer)");
	Check(flags->Count == 2 && flags->Items[0] == 1 && flags->Items[1] == 1 && Items.size() == 2, "the flag of item 1 gone");
	// LB_RESETCONTENT: the arrays freed, the top 0 and no current item.
	element->SetWord(0xF0, 2);
	W19a::Log.clear();
	Send(0x184);
	Check(OwnerDraw::ListBoxPointersOf(List).Selections == nullptr && element->Word(0xF0) == 0 && element->Word(0xF4) == -1,
		"LB_RESETCONTENT drops the flags");
	Check(Logged("send w0 0x111 0x1007B w1") && Items.empty(), "LBN_SELCHANGE, then the stock procedure");
	Check(Send(0x190) == 0 && Send(0x188) == -1, "nothing selected");
	Unstage();
}

// Columns and cells (0x4A6, 0x4A7, 0x4A8, 0x4AD) and their upkeep by the
// insert messages and LB_DELETESTRING.
void TestColumns()
{
	Stage(0);
	Check(Send(0x4A6, 40, 0) == 0 && Send(0x4A6, 50, 40) == 40 && Send(0x4A6, 70, 40) == 40, "0x4A6 answers the x");
	CountedArray<ListRow> * const columns = OwnerDraw::ListBoxPointersOf(List).Columns;
	Check(columns != nullptr && columns->Count == 2 && columns->Items[1].Item == 40 && columns->Items[1].Data == 50,
		"two columns (the second add of x 40 does nothing)");
	std::u16string const one = Wide("One");
	std::u16string const two = Wide("Two");
	Send(0x4CD, 0, reinterpret_cast<std::intptr_t>(one.c_str()));
	Send(0x4CD, 0, reinterpret_cast<std::intptr_t>(two.c_str()));
	Send(0x4C8, 0, reinterpret_cast<std::intptr_t>("Three"));
	ListCellArray & first = columns->Items[0].Cells;
	ListCellArray & second = columns->Items[1].Cells;
	Check(first.Count == 3 && second.Count == 3, "a cell in each column for each item");
	Check(first.Items[0].Kind == 4 && first.Items[2].Kind == 4 && second.Items[1].Kind == 0 && second.Items[1].Color == -1
			&& second.Items[1].Extra == -1,
		"the first column's cells show the item's text");

	NetShare::ListCell cell{1, WideWstring(u"lbl"), WideWstring(u"txt"), 0x123, nullptr, 7};
	Check(Send(0x4A8, (1u << 16) | 40u, reinterpret_cast<std::intptr_t>(&cell)) == 40, "0x4A8 answers the x");
	Check(second.Items[1].Kind == 1 && second.Items[1].Color == 0x123 && second.Items[1].Extra == 7
			&& std::u16string(second.Items[1].Text.PeekBuffer()) == u"txt",
		"the cell copied in");
	Check(Send(0x4A8, (5u << 16) | 40u, reinterpret_cast<std::intptr_t>(&cell)) == -1, "an item past the count: -1");
	Check(Send(0x4A8, (1u << 16) | 99u, reinterpret_cast<std::intptr_t>(&cell)) == -1, "no column at x 99: -1");

	// 0x4AD: y 20 is item 1 (20 / 15); x 45 the column at 40.
	WideChar text[16] = {'z', 0};
	Check(Send(0x4AD, (20u << 16) | 45u, reinterpret_cast<std::intptr_t>(text)) == 0 && std::u16string(text) == u"txt",
		"0x4AD copies the text, 0 for a text");
	Check(Send(0x4AD, (0u << 16) | 45u, reinterpret_cast<std::intptr_t>(text)) == 1 && text[0] == 0, "1 for an empty text");
	text[0] = 'z';
	Check(Send(0x4AD, (20u << 16) | 10u, reinterpret_cast<std::intptr_t>(text)) == 0 && text[0] == 'z',
		"the column at x 0 is never chosen");
	Check(Send(0x4AD, (50u << 16) | 45u, reinterpret_cast<std::intptr_t>(text)) == 0 && text[0] == 'z', "item 3: none");

	// LB_DELETESTRING: item 0's cells removed; past the cells, the last.
	Send(0x182, 0);
	Check(first.Count == 2 && second.Count == 2 && second.Items[0].Kind == 1, "item 0's cells removed");
	Send(0x182, 7);
	Check(first.Count == 1 && second.Count == 1 && second.Items[0].Kind == 1, "an item past the cells removes the last cell");
	Check(Items.size() == 2, "the stock removed One only");

	Check(Send(0x4A7, 0, 99) == -1 && Send(0x4A7, 0, 0) == 0, "0x4A7 removes the column at x 0");
	Check(columns->Count == 1 && columns->Items[0].Item == 40, "the column at 40 left");
	Send(0x82);
	Check(OwnerDraw::ListBoxPointersOf(List).Columns == nullptr, "WM_NCDESTROY frees the columns");
	Unstage();
}

// Colours, heights, the top item, item rectangles, the mouse and the rest.
void TestMessages()
{
	OwnerDrawDialogElement * const element = Stage(0);
	for (char const * text : {"a", "b", "c"}) {
		Send(0x4C8, 0, reinterpret_cast<std::intptr_t>(text));
	}
	Check(Send(0x498, 2, 0xFF00) == 0, "0x498 forwarded");
	CountedArray<int> const * const colors = OwnerDraw::ListBoxPointersOf(List).Colors;
	Check(colors != nullptr && colors->Count == 3 && colors->Items[0] == -1 && colors->Items[2] == 0xFF00, "the colours grown with -1");
	Send(0x498, static_cast<std::uintptr_t>(-5), 0x11);
	Check(colors->Count == 3 && colors->Items[0] == 0x11, "a negative item sets item 0");
	// The narrow add does not give the new item a colour (quirk); the wide
	// insert does, when it is inside.
	std::u16string const d = Wide("d");
	Send(0x4CC, 1, reinterpret_cast<std::intptr_t>(d.c_str()));
	Check(colors->Count == 4 && colors->Items[1] == -1 && colors->Items[3] == 0xFF00, "0x4CC inserts a colour");
	Send(0x182, 1);
	Check(colors->Count == 3 && colors->Items[1] == -1 && colors->Items[2] == 0xFF00, "LB_DELETESTRING removes it");

	static BitFont font;
	font.LineHeight = 11;
	element->Font = &font;
	element->SetWord(0xF4, 1);
	Send(0x497);
	Check(element->Word(0xF4) == -1 && LastSetHeight == 13, "0x497: no current item, LB_SETITEMHEIGHT 11 + 2");
	Platform::TextMetricsHandler = [](void *, Platform::TextMetric * metrics) {
		metrics->Height = 16;
		return 1;
	};
	LastSetHeight = -1;
	Check(Send(0x30, 0x4242) == 0 && LastSetHeight == 18 && OwnerDraw::ListBoxPointersOf(List).FontHandle == 0x4242,
		"WM_SETFONT: the height from the metrics, not forwarded");
	// wParam -1 as the host's pointer-sized word (0xFFFFFFFF in a 32-bit build).
	Check(Forwarded.back() == "0x1A0 " + Hex(static_cast<std::uintptr_t>(-1)), "LB_SETITEMHEIGHT for every item");

	// The item rectangles: 15 high from the top item.
	LTRBStruct rect{};
	Check(Send(0x198, 1, reinterpret_cast<std::intptr_t>(&rect)) == 0 && rect.Left == 0 && rect.Top == 15 && rect.Right == 98
			&& rect.Bottom == 30,
		"LB_GETITEMRECT");
	Check(Send(0x198, 3, reinterpret_cast<std::intptr_t>(&rect)) == -1, "past the count: -1");
	element->SetWord(0xF0, 1);
	Check(Send(0x198, 0, reinterpret_cast<std::intptr_t>(&rect)) == -1, "above the top: -1");
	Check(Send(0x198, 2, reinterpret_cast<std::intptr_t>(&rect)) == 0 && rect.Top == 15, "from the top item");
	Check(Send(0x18E) == 1, "LB_GETTOPINDEX");
	// 0x4E8: the item at a point.
	Check(Send(0x4E8, 0, (20 << 16) | 5) == 2, "0x4E8 y 20: item 1 + the top 1");
	Check(Send(0x4E8, 0, (40 << 16) | 5) == -1, "past the last item: -1");
	Check(Send(0x4E8, 0, (10 << 16) | 98) == -1, "at the client's right: -1");
	element->SetWord(0xF0, 0);

	// The mouse (single selection).
	W19a::Log.clear();
	Check(Send(0x201, 0, (17 << 16) | 4) == 0, "WM_LBUTTONDOWN answers 0");
	Check(element->Word(0xF4) == 1 && Logged("focus w1"), "item 1 made current");
	Check(Send(0x201, 0, (50 << 16) | 4) == 0 && element->Word(0xF4) == 1, "below the items: nothing");
	W19a::Log.clear();
	Check(Send(0x203) == 0 && Logged("post w0 0x111 0x2007B w1"), "WM_LBUTTONDBLCLK posts LBN_DBLCLK");
	Forwarded.clear();
	Send(0x204);
	Check(!Forwarded.empty() && Forwarded.back() == "0x204 0x0", "WM_RBUTTONDOWN of a single selection is forwarded");

	// WM_DELETEITEM frees the item's node.
	ListNode * const node = reinterpret_cast<ListNode *>(Items[0].Data);
	OwnerDraw::DeleteItemStruct deleted;
	deleted.ItemData = reinterpret_cast<std::uintptr_t>(node);
	Send(0x2D, 0, reinterpret_cast<std::intptr_t>(&deleted));
	bool listed = false;
	for (ListNode const * at = element->List; at != nullptr; at = at->Next) {
		listed = listed || at == node;
	}
	Check(!listed, "WM_DELETEITEM unlinks the node");
	Items[0].Data = 0;
	Unstage();

	// Multiple selection: the clicks toggle, the right button clears.
	OwnerDrawDialogElement * const multiple = Stage(0x8);
	for (char const * text : {"a", "b", "c"}) {
		Send(0x4C8, 0, reinterpret_cast<std::intptr_t>(text));
	}
	Send(0x201, 0, (31 << 16) | 4);
	CountedArray<int> const * flags = OwnerDraw::ListBoxPointersOf(List).Selections;
	Check(flags != nullptr && flags->Count == 3 && flags->Items[2] == 1, "a click selects item 2");
	Send(0x201, 0, (2 << 16) | 4);
	Send(0x201, 0, (31 << 16) | 4);
	Check(flags->Items[0] == 1 && flags->Items[2] == 0, "a second click clears it");
	multiple->SetWord(0xF4, 0);
	Check(Send(0x204) == 0 && flags->Items[0] == 0 && multiple->Word(0xF4) == -1, "WM_RBUTTONDOWN clears the selection");
	Unstage();

	// LBS_NOSEL: nothing selected.
	OwnerDrawDialogElement * const none = Stage(0x4000);
	Send(0x4C8, 0, reinterpret_cast<std::intptr_t>("a"));
	Send(0x201, 0, 2 << 16);
	Check(none->Word(0xF4) == 0 && OwnerDraw::ListBoxPointersOf(List).Selections == nullptr, "LBS_NOSEL selects nothing");
	Unstage();
}

// The scroll bar: made when the items overflow (4 * 15 > 58), told the
// range and top, moved by WM_SIZE, followed by WM_VSCROLL, destroyed when
// they fit again.
void TestScrollBar()
{
	OwnerDrawDialogElement * const element = Stage(0);
	for (char const * text : {"a", "b", "c", "d", "e"}) {
		Items.push_back(StockItem{text});
	}
	Items.resize(4);
	Check(Send(0x400, 3) == 0 && Forwarded.back() == "0x400 0x3", "an unknown message forwarded");
	void * const bar = Bar();
	Check(bar == W19a::Handle(2), "the scroll bar made: w2");
	Check(Logged("create Scrollbar 0x50010001 89,20 20x60 in w0"), "right of the list, 20 wide, the list's height");
	int width = 0;
	std::memcpy(&width, element->Unknown_004, sizeof(width));
	Check(width == 20, "its width kept at +0x04");
	OwnerDrawDialogElement const * const barElement = OwnerDraw::Dialogs.Find(bar);
	Check(barElement != nullptr && barElement->ControlType == 8 && barElement->ScrollOwner == List && barElement->Byte(0xCD) == 0,
		"registered as a scroll bar owned by the list");
	Check(BarInfos == 1 && BarMax == 1 && BarPos == 0, "told the range 4 - 58 / 15 and the top");
	Check(Logged("pos w1 0,0 80x60 2") && Logged("show w2 5") && Logged("top w2") && Logged("update w2")
			&& Logged("validate w0 10,20,109,79"),
		"the list narrowed, the bar shown, the dialog's area validated");
	Check(Send(0x18E) == 0 && BarInfos == 2, "each message tells the bar again");
	Check(Send(0x4EF) == reinterpret_cast<std::intptr_t>(bar), "0x4EF answers the bar");

	W19a::Log.clear();
	Send(0x5, 0, (40 << 16) | 50);
	Check(Logged("move w2 110,20 20x60 1"), "WM_SIZE moves the bar");
	auto * const picture = new BSurface(50, 40);
	element->CacheSurface = picture;
	int const counted = OwnerDraw::CacheSurfaceCount;
	Send(0x5, 0, (40 << 16) | 50);
	Check(element->CacheSurface == picture, "a picture of the size kept");
	Send(0x5, 0, (40 << 16) | 60);
	Check(element->CacheSurface == nullptr && OwnerDraw::CacheSurfaceCount == counted - 1, "another size frees it");

	Items.resize(6);
	BarPosition = 2;
	Check(Send(0x115) == 0 && element->Word(0xF0) == 2, "WM_VSCROLL scrolls to the bar's position");
	BarPosition = 9;
	Send(0x115);
	Check(element->Word(0xF0) == 3, "LB_SETTOPINDEX keeps the last items shown");
	Check(Send(0x197, static_cast<std::uintptr_t>(-4)) == 0 && element->Word(0xF0) == 0, "a negative top is 0");

	// Fitting again: destroyed, unless the dialog's controls are being set up.
	Items.resize(2);
	element->NeedsControlImage = 1;
	Send(0x400);
	Check(Bar() == bar, "kept while NeedsControlImage");
	element->NeedsControlImage = 0;
	W19a::Log.clear();
	Send(0x400);
	Check(Bar() == nullptr && Logged("destroy w2"), "destroyed");
	Check(OwnerDraw::Dialogs.Find(bar) == nullptr && OwnerDraw::DialogProcs.Find(bar) == nullptr
			&& OwnerDraw::SubclassProcs.Find(bar) == nullptr,
		"its entries removed");
	std::memcpy(&width, element->Unknown_004, sizeof(width));
	Check(width == 0 && Logged("pos w1 0,0 120x60 2") && Logged("validate w0 10,20,129,80"),
		"the list widened again (by its inset quirk), the area validated");
	Unstage();
}

// WM_PAINT: the selected item filled, a cell's picture drawn.
void TestPaint()
{
	OwnerDrawDialogElement * const element = Stage(0);
	for (char const * text : {"a", "b"}) {
		Send(0x4C8, 0, reinterpret_cast<std::intptr_t>(text));
	}
	Send(0x185, 1, 1);
	static BitFont font;
	element->Font = &font;
	OwnerDraw::ListSelectionFillColor = 0x0000FF; // red: 0xF800
	BSurface screen(300, 200);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &screen;
	bool const savedFocus = DSurface::IsFocused;
	DSurface::IsFocused = false; // no text printed
	Platform::UpdateRectHandler = [](void *, LTRBStruct * rect, int) {
		*rect = LTRBStruct{1, 2, 30, 40};
		return 1;
	};
	auto pixel = [&](int x, int y) {
		Point2D const at{x, y};
		return screen.GetPixel(&at);
	};
	W19a::Log.clear();
	Check(Send(0xF) == 0, "WM_PAINT answers 0");
	Check(pixel(11, 36) == 0xF800 && pixel(108, 50) == 0xF800 && pixel(60, 40) == 0xF800, "item 1 (11,36, 98 by 15) filled");
	Check(pixel(60, 30) != 0xF800 && pixel(60, 51) != 0xF800, "item 0 and below not");
	Check(Logged("validate w1 1,2,30,40"), "the update rectangle validated");
	Check(Forwarded.empty() || Forwarded.back() != "0xF 0x0", "not forwarded");

	// A picture in a column at x 30: 8 by 6, centred in item 0's height.
	Send(0x4A6, 0, 30);
	auto * const image = new BSurface(8, 6);
	for (int y = 0; y < 6; ++y) {
		for (int x = 0; x < 8; ++x) {
			Point2D const at{x, y};
			image->SetPixel(&at, 0x1234);
		}
	}
	NetShare::ListCell cell{2, WideWstring(), WideWstring(), -1, image, -1};
	Check(Send(0x4A8, 30, reinterpret_cast<std::intptr_t>(&cell)) == 30, "the picture cell set");
	Send(0xF);
	Check(pixel(41, 25) == 0x1234 && pixel(48, 30) == 0x1234, "at 11 + 30, 21 + (15 - 6) / 2");
	Check(pixel(41, 24) != 0x1234 && pixel(49, 25) != 0x1234, "not past it");
	DSurface::Alternate = savedAlternate;
	DSurface::IsFocused = savedFocus;
	Send(0x82);
	delete image;
	Unstage();
}

} // namespace

int main()
{
	static RulesClass rules;
	RulesClass::Instance = &rules;
	TestTexts();
	TestColumns();
	TestMessages();
	TestScrollBar();
	TestPaint();
	if (W25wOd::Failures != 0) {
		std::printf("%d failures\n", W25wOd::Failures);
		return 1;
	}
	std::printf("w25w_od2_listbox_test: all passed (Fixes %s)\n", Fixes::Enabled ? "on" : "off");
	return 0;
}
