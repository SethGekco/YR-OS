// VERIFIES 0x617250
//
// OwnerDraw::ComboBoxHandlerProc (wave 26): the expected values worked out
// by hand from the disassembly of 0x617250-0x618D3F. The combo box is w1
// (10,20, 100 by 24, ID 0x7B) in the dialog w0 (300 by 200): client 0,0
// to 100,24, display 10,20 to 110,44. The stock combo box behind it is a
// small model here (its procedure Stock in DialogProcs; the messages a
// test sends to w1 itself are answered as the stock procedure would answer
// them through the subclass). The painted screen is checked against a twin
// the same verified helpers draw on in the executable's order
// (CopyDimmedBackground 0x6214B0, BlendRect 0x621B80, DrawBeveledBorder
// 0x6208F0, Draw_Scroll_Arrow 0x620720, InsetRect 0x72A9E0, FillRect,
// DrawWideText 0x621040), with their arguments worked out by hand; the
// darkened picture's pixel by hand (Python: each channel of 0xFFFF times
// 0xBF, over 256, masked).
#include "w25w_od_world.h"
#include "w15a_ownedfont.h"

#include "bitfont/bitfont.h"
#include "graphics/surface.h"
#include "platform/dialogcontrol.h"
#include "platform/mouse.h"
#include "platform/postmessage.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "ui/ownerdrawhandlers2.h"
#include "ui/pcx.h"

#include <cstring>
#include <string>
#include <vector>

namespace {

using W25wOd::Check;
using ListNode = OwnerDrawDialogElement::ListNode;

std::uintptr_t const Stock = 0x5300;

struct StockItem
{
	std::string Text;
	std::intptr_t Data = 0;
};

std::vector<StockItem> Items;
int StockSelection = -1;
int Dropped = 0;
int ItemHeight = 12;
bool CountFails = false;
bool SetDataFails = false;
LTRBStruct DropRect{10, 20, 110, 144};
std::vector<std::string> Calls; // what the stock procedure got (but the queries)

void * Dialog = nullptr;
void * Combo = nullptr;

std::string Hex(std::uintptr_t value)
{
	return W19a::Hex(value);
}

// A window as wN, a small value (or a small negative one) in hex, anything
// else "ptr".
std::string Arg(std::uintptr_t value)
{
	int const index = W19a::IndexOf(reinterpret_cast<void const *>(value));
	if (index >= 0) {
		return "w" + std::to_string(index);
	}
	return value < 0x100000 || value > ~std::uintptr_t{0xFFFFF} ? Hex(value) : std::string("ptr");
}

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; *text != 0; ++text) {
		out.push_back(static_cast<char>(*text));
	}
	return out;
}

std::u16string Wide(std::string const & text)
{
	std::u16string out;
	for (char c : text) {
		out.push_back(static_cast<char16_t>(c));
	}
	return out;
}

std::intptr_t StockProcedure(unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	int const size = static_cast<int>(Items.size());
	int const at = static_cast<int>(wParam);
	switch (message) {
	case 0x146: // CB_GETCOUNT
		return CountFails ? -1 : size;
	case 0x147: // CB_GETCURSEL
		return StockSelection;
	case 0x150: // CB_GETITEMDATA
		return at >= 0 && at < size ? Items[at].Data : -1;
	case 0x199: // LB_GETITEMDATA: not a combo box message
		return 0;
	default:
		break;
	}
	Calls.push_back(Hex(message) + " " + Hex(static_cast<unsigned>(wParam)));
	switch (message) {
	case 0x143: // CB_ADDSTRING
		Items.push_back(StockItem{reinterpret_cast<char const *>(lParam)});
		return size;
	case 0x14A: { // CB_INSERTSTRING
		int const place = at == -1 ? size : at;
		if (place < 0 || place > size) {
			return -1;
		}
		Items.insert(Items.begin() + place, StockItem{reinterpret_cast<char const *>(lParam)});
		return place;
	}
	case 0x144: // CB_DELETESTRING
		if (at < 0 || at >= size) {
			return -1;
		}
		Items.erase(Items.begin() + at);
		return size - 1;
	case 0x151: // CB_SETITEMDATA
		if (SetDataFails || at < 0 || at >= size) {
			return -1;
		}
		Items[at].Data = lParam;
		return 1;
	case 0x14E: // CB_SETCURSEL
		StockSelection = at;
		return at;
	default:
		return 0;
	}
}

// The world: w0 the dialog, w1 the combo box (ID 0x7B, `style`), both in
// Dialogs, the stock procedure behind w1.
OwnerDrawDialogElement * Stage(std::intptr_t style)
{
	W25wOd::Reset();
	Items.clear();
	Calls.clear();
	StockSelection = -1;
	Dropped = 0;
	ItemHeight = 12;
	CountFails = false;
	SetDataFails = false;
	DropRect = LTRBStruct{10, 20, 110, 144};
	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 300, 200));
	Dialog = W19a::Handle(0);
	W19a::Win & combo = W19a::Add(Dialog, "ComboBox", style, W19a::Box(10, 20, 100, 24));
	combo.Id = 0x7B;
	Combo = W19a::Handle(1);
	W25wOd::Enter(Dialog, 0);
	OwnerDraw::DialogProcs.Insert(Combo, Stock);
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		if (window == Combo) {
			switch (message) {
			case 0x157: // CB_GETDROPPEDSTATE
				return Dropped;
			case 0x152: // CB_GETDROPPEDCONTROLRECT
				*reinterpret_cast<LTRBStruct *>(lParam) = DropRect;
				return 1;
			case 0x154: // CB_GETITEMHEIGHT
				return ItemHeight;
			case 0x146: // CB_GETCOUNT
				return static_cast<std::intptr_t>(Items.size());
			case 0x4B2:
				W19a::Log.push_back("text w1 wide " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
				return 0;
			case 0x4B4:
				W19a::Log.push_back("text w1 narrow " + std::string(reinterpret_cast<char const *>(lParam)));
				return 0;
			default:
				break;
			}
		}
		if (message == 0x4E8) {
			W19a::Log.push_back("send " + W19a::Name(window) + " 0x4E8 " + Hex(wParam) + " "
				+ Hex(static_cast<std::uintptr_t>(lParam) & 0xFFFFFFFFu) + (lParam < 0 ? " neg" : ""));
			return 7;
		}
		W19a::Log.push_back("send " + W19a::Name(window) + " " + Hex(message) + " " + Arg(wParam) + " "
			+ Arg(static_cast<std::uintptr_t>(lParam)));
		return message == 0xC ? 5 : 0;
	};
	Platform::CallWindowProcHandler = [](std::uintptr_t procedure, void * window, unsigned message, std::uintptr_t wParam,
		std::intptr_t lParam) -> std::intptr_t {
		if (procedure == Stock && window == Combo) {
			return StockProcedure(message, wParam, lParam);
		}
		W19a::Log.push_back("call " + Hex(procedure) + " " + W19a::Name(window) + " " + Hex(message));
		return 0x55;
	};
	Platform::PostMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t) {
		W19a::Log.push_back("post " + W19a::Name(window) + " " + Hex(message) + " " + Hex(wParam));
		return 1;
	};
	Platform::FocusHandler = [](void * window) -> void * {
		W19a::Log.push_back("focus " + W19a::Name(window));
		return nullptr;
	};
	Platform::DialogControlIdHandler = [](void * window) {
		W19a::Win const * const found = W19a::Find(window);
		return found != nullptr ? static_cast<int>(found->Id) : 0;
	};
	// GW_CHILD (5) and GW_HWNDNEXT (2) over the world's windows.
	Platform::GetWindowHandler = [](void * window, unsigned command) -> void * {
		int const from = W19a::IndexOf(window);
		void * const parent = command == 5 ? window : W19a::Windows[from].Parent;
		for (int i = command == 5 ? 0 : from + 1; i < W19a::Count; ++i) {
			if (W19a::Windows[i].Parent == parent) {
				return W19a::Handle(i);
			}
		}
		return nullptr;
	};
	return W25wOd::Enter(Combo, 3);
}

void Unstage()
{
	Platform::PostMessageHandler = nullptr;
	Platform::FocusHandler = nullptr;
	Platform::DialogControlIdHandler = nullptr;
	W25wOd::Uninstall();
}

std::intptr_t Send(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return OwnerDraw::ComboBoxHandlerProc(Combo, message, wParam, lParam);
}

std::intptr_t Text(char const * text)
{
	return reinterpret_cast<std::intptr_t>(text);
}

std::intptr_t Text(std::u16string const & text)
{
	return reinterpret_cast<std::intptr_t>(text.c_str());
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

bool Called(std::string const & line)
{
	for (std::string const & entry : Calls) {
		if (entry == line) {
			return true;
		}
	}
	return false;
}

// Gamma (narrow), Alpha (wide), Delta (wide), beta (narrow).
void FourItems()
{
	std::u16string const alpha = Wide("Alpha");
	std::u16string const delta = Wide("Delta");
	Send(0x4C2, 0, Text(alpha));
	Send(0x4BC, 0, Text("beta"));
	Send(0x4BB, 0, Text("Gamma"));
	Send(0x4C1, 2, Text(delta));
}

ListNode const * NodeOf(int index)
{
	return reinterpret_cast<ListNode const *>(Items[static_cast<std::size_t>(index)].Data);
}

// A window not in Dialogs goes to its own procedure.
void TestNoElement()
{
	Stage(3);
	W19a::Add(Dialog, "ComboBox", 3, W19a::Box(0, 0, 50, 20));
	void * const other = W19a::Handle(2);
	OwnerDraw::DialogProcs.Insert(other, 0x5301);
	Check(OwnerDraw::ComboBoxHandlerProc(other, 0xF, 0, 0) == 0x55 && W19a::Log.back() == "call 0x5301 w2 0xF",
		"not in Dialogs: the stock procedure's answer");
	Unstage();
}

// 0x4BB/0x4BC/0x4C1/0x4C2, the item data, the texts.
void TestTexts()
{
	OwnerDrawDialogElement * const element = Stage(3);
	std::u16string const alpha = Wide("Alpha");
	Check(Send(0x4C2, 0, Text(alpha)) == 0, "0x4C2 adds a wide text at 0");
	Check(Send(0x4BC, 0, Text("beta")) == 1, "0x4BC adds a narrow text at 1");
	Check(Send(0x4BB, 0, Text("Gamma")) == 0, "0x4BB inserts a narrow text at 0");
	std::u16string const delta = Wide("Delta");
	Check(Send(0x4C1, 2, Text(delta)) == 2, "0x4C1 inserts a wide text at 2");
	Check(Items.size() == 4 && Items[0].Text == "Gamma" && Items[1].Text == "Alpha" && Items[2].Text == "Delta"
			&& Items[3].Text == "beta",
		"the stock items got the narrow texts");
	Check(Calls.size() == 8 && Calls[0] == "0x143 0x0" && Calls[1] == "0x151 0x0" && Calls[2] == "0x143 0x0"
			&& Calls[3] == "0x151 0x1" && Calls[4] == "0x14A 0x0" && Calls[5] == "0x151 0x0" && Calls[6] == "0x14A 0x2"
			&& Calls[7] == "0x151 0x2",
		"CB_ADDSTRING/CB_INSERTSTRING, then CB_SETITEMDATA at the place");
	// The nodes: newest first in the element's list, the item data.
	ListNode const * node = element->List;
	Check(node != nullptr && Narrow(node->Text) == "Delta" && node->Data == 1 && node->Value == 0
			&& node == NodeOf(2),
		"Delta's node first, wide");
	node = node->Next;
	Check(node != nullptr && Narrow(node->Text) == "Gamma" && node->Data == 0 && node == NodeOf(0), "then Gamma's, narrow");
	node = node->Next;
	Check(node != nullptr && Narrow(node->Text) == "beta" && node->Next != nullptr
			&& Narrow(node->Next->Text) == "Alpha" && node->Next->Next == nullptr,
		"then beta's and Alpha's");

	// The texts back.
	WideChar wide[32];
	char narrow[32];
	Check(Send(0x4C3, 1, Text(reinterpret_cast<char const *>(wide))) == 5 && Narrow(wide) == "Alpha", "0x4C3: wide text");
	Check(Send(0x4BD, 0, Text(narrow)) == 5 && std::string(narrow) == "Gamma", "0x4BD: narrow text");
	Check(Send(0x149, 3) == 4, "CB_GETLBTEXTLEN: beta's length");
	Check(Send(0x4D0, 2) == 1 && Send(0x4D0, 0) == 0, "0x4D0: whether given wide");
	narrow[0] = 'x';
	Check(Send(0x4BD, static_cast<std::uintptr_t>(-1), Text(narrow)) == 0 && narrow[0] == 0, "wParam -1: 0, emptied");
	wide[0] = 'x';
	Check(Send(0x4C3, 9, Text(reinterpret_cast<char const *>(wide))) == 0 && wide[0] == 0, "no item: 0, emptied");

	// The item data: the node's Value.
	Check(Send(0x151, 1, 77) == Items[1].Data && NodeOf(1)->Value == 77, "CB_SETITEMDATA answers the node");
	Check(Send(0x150, 1) == 77 && Send(0x199, 1) == 77, "CB_GETITEMDATA and 0x199: the Value");
	Check(Send(0x19A, 1, 5) == Items[1].Data && Send(0x150, 1) == 5, "0x19A sets it too");
	Check(Send(0x150, 9) == -1, "no item: -1");
	Items.push_back(StockItem{"bare"});
	Check(Send(0x150, 4) == -1 && Send(0x4D0, 4) == 0, "an item without a node: -1, 0");
	Items.pop_back();

	// CB_SETITEMDATA failing: the item deleted, the node freed, its answer.
	Calls.clear();
	SetDataFails = true;
	Check(Send(0x4BC, 0, Text("eps")) == -1 && Called("0x144 0x4") && Items.size() == 4 && element->List == NodeOf(2),
		"SETITEMDATA fails: -1, CB_DELETESTRING, no new node");
	SetDataFails = false;
	Check(Send(0x4BB, 9, Text("eps")) == -1 && Items.size() == 4, "CB_INSERTSTRING fails: its answer");
	Unstage();
}

// 0x4B8-0x4BA and 0x4BE-0x4C0.
void TestFind()
{
	OwnerDrawDialogElement * const element = Stage(3);
	FourItems();
	Check(Send(0x4B8, 0, Text("al")) == 1, "0x4B8: narrow prefix");
	Check(Send(0x4B9, 0, Text("BETA")) == 3, "0x4B9: narrow whole, case folded");
	Check(Send(0x4B9, 0, Text("bet")) == -1, "0x4B9: a prefix is not whole");
	std::u16string const g = Wide("g");
	Check(Send(0x4BE, 2, Text(g)) == -1 && Send(0x4BE, 0, Text(g)) == 0, "0x4BE: from wParam on");
	std::u16string const deltaText = Wide("delta");
	Check(Send(0x4BF, 0, Text(deltaText)) == 2, "0x4BF: wide whole");
	Check(Send(0x4BF, 4, Text(deltaText)) == -1, "wParam at the count: -1");
	W19a::Log.clear();
	Calls.clear();
	std::u16string const d = Wide("D");
	Check(Send(0x4C0, 0, Text(d)) == 2 && element->Word(0xF8) == 2 && Logged("text w1 wide Delta")
			&& Called("0x14E 0x2"),
		"0x4C0: selected (CB_SETCURSEL through the procedure itself)");
	W19a::Log.clear();
	Check(Send(0x4BA, 0, Text("Gam")) == 0 && element->Word(0xF8) == 0 && Logged("text w1 narrow Gamma"),
		"0x4BA: selected, the narrow text");
	CountFails = true;
	Check(Send(0x4B8, 0, Text("al")) == 0, "CB_GETCOUNT -1: 0");
	CountFails = false;
	if constexpr (Fixes::Enabled) {
		// FIX ComboBoxFindNoNode: an item without a node is passed over.
		Items.insert(Items.begin(), StockItem{"bare"});
		Check(Send(0x4B9, 0, Text("beta")) == 4, "FIX ComboBoxFindNoNode: found past it");
		Items.erase(Items.begin());
		// FIX ComboBoxFindTextOverrun: 0x13FF characters widened at most.
		std::string const longText(0x1500, 'G');
		Check(Send(0x4B8, 0, Text(longText.c_str())) == -1, "FIX ComboBoxFindTextOverrun: widened, not found");
	}
	Unstage();
}

// CB_GETCURSEL, CB_SETCURSEL, 0x497, 0x498 and the flags.
void TestSelection()
{
	OwnerDrawDialogElement * element = Stage(3);
	static BitFont font;
	font.LineHeight = 10;
	element->Font = &font;
	FourItems();
	W19a::Log.clear();
	Check(Send(0x497) == 0 && Logged("send w1 0x153 " + Hex(static_cast<std::uintptr_t>(-1)) + " 0xC") && Logged("send w1 0x153 0x0 0x10")
			&& element->ComboHeightsSet == 1,
		"0x497: the box 12 high, the items 16");
	Check(element->Word(0xF8) == -1 && element->Word(0x110) == -1 && element->Word(0x110 + 49 * 4) == -1,
		"0x497: no selection, no colours");
	Check(Send(0x147) == -1, "CB_GETCURSEL: -1");
	W19a::Log.clear();
	ItemHeight = 16;
	Send(0x497);
	Check(W19a::Log.empty(), "0x497 again with the heights set: nothing sent");
	ItemHeight = 15;
	Send(0x497);
	Check(Logged("send w1 0x153 0x0 0x10"), "0x497 with another item height: set again");

	W19a::Log.clear();
	Calls.clear();
	StockSelection = 0x66;
	Check(Send(0x14E, static_cast<std::uintptr_t>(-1)) == -1 && element->Word(0xF8) == -1 && Logged("text w1 narrow ")
			&& Logged("invalidate w1 all 0") && StockSelection == -1,
		"CB_SETCURSEL -1: the empty text, invalidated, the stock procedure's answer");
	W19a::Log.clear();
	Check(Send(0x14E, 1) == 1 && element->Word(0xF8) == 1 && Logged("text w1 wide Alpha") && Send(0x147) == 1,
		"CB_SETCURSEL 1: the wide text");
	W19a::Win & combo = W19a::Windows[1];
	combo.Style = 2; // CBS_DROPDOWN
	W19a::Log.clear();
	Calls.clear();
	Check(Send(0x14E, 3) == 0 && element->Word(0xF8) == 3 && Logged("text w1 narrow beta") && Calls.empty(),
		"CB_SETCURSEL of a CBS_DROPDOWN box: 0, not forwarded");
	combo.Style = 3;

	Calls.clear();
	Check(Send(0x498, 0, 0x123) == 0 && element->Word(0x110) == 0x123 && Called("0x498 0x0"), "0x498: colour 0, forwarded");
	Send(0x498, 0x32, 0x456);
	Check(element->Word(0x1D8) == 0x456, "0x498 0x32: the word after the colours (quirk)");
	Send(0x498, 0x33, 0x789);
	Check(element->Word(0x1DC) != 0x789 && Called("0x498 0x33"), "0x498 0x33: forwarded only");
	Send(0x4DD, 0, 1);
	Send(0x4F1, 0, 1);
	Send(0x4DE, 0, 4);
	Check(element->Byte(0xCC) == 1 && element->Byte(0xCD) == 1 && element->Word(0xD0) == 4, "0x4DD, 0x4F1, 0x4DE");
	Send(0x4DD, 0, 2);
	Send(0x4F1, 0, 2);
	Check(element->Byte(0xCC) == 0 && element->Byte(0xCD) == 0, "0x4DD, 0x4F1 with 2: clear");
	element->Font = nullptr;
	Unstage();
}

// The other messages.
void TestMessages()
{
	OwnerDrawDialogElement * const element = Stage(3);
	FourItems();
	W19a::Log.clear();
	Calls.clear();
	Check(Send(0x4DA, 3, 4) == 0 && Logged("send w0 0x4DA 0x3 0x4") && Called("0x4DA 0x3"), "0x4DA: the parent too");
	Calls.clear();
	Check(Send(0x14) == 0 && Calls.empty(), "WM_ERASEBKGND: 0");
	Check(Send(0x30, 9) == 0 && Called("0x30 0x9"), "WM_SETFONT: the stock procedure");
	Calls.clear();
	W19a::Log.clear();
	Check(Send(0x2) == 0 && Logged("send w1 0x14F 0x0 0x0") && Called("0x2 0x0"),
		"WM_DESTROY: CB_SHOWDROPDOWN 0 sent, forwarded");

	// WM_DELETEITEM: the node freed, the selection cleared when it was it.
	element->SetWord(0xF8, 1);
	OwnerDraw::DeleteItemStruct item;
	item.ItemID = 1;
	item.ItemData = static_cast<std::uintptr_t>(Items[1].Data);
	Calls.clear();
	Send(0x2D, 0, reinterpret_cast<std::intptr_t>(&item));
	bool listed = false;
	for (ListNode const * node = element->List; node != nullptr; node = node->Next) {
		listed = listed || Narrow(node->Text) == "Alpha";
	}
	Check(!listed && element->Word(0xF8) == -1 && Called("0x2D 0x0"), "WM_DELETEITEM: freed, selection cleared");
	item.ItemID = 2;
	item.ItemData = static_cast<std::uintptr_t>(Items[2].Data);
	element->SetWord(0xF8, 1);
	Send(0x2D, 0, reinterpret_cast<std::intptr_t>(&item));
	Check(element->Word(0xF8) == 1, "WM_DELETEITEM of another item: the selection kept");

	// WM_COMMAND: EN_CHANGE of a CBS_DROPDOWN box told as CBN_EDITCHANGE.
	W19a::Win & combo = W19a::Windows[1];
	combo.Style = 2;
	W19a::Log.clear();
	Calls.clear();
	Check(Send(0x111, 0x3000400) == 0 && Logged("send w0 0x111 0x5007B w1") && Calls.empty(), "EN_CHANGE: CBN_EDITCHANGE");
	Check(Send(0x111, 0x1000400) == 0 && Called("0x111 0x1000400"), "another code: forwarded");
	combo.Style = 3;
	Calls.clear();
	Check(Send(0x111, 0x3000400) == 0 && Called("0x111 0x3000400"), "a drop-down list: forwarded");

	// Clicks: on the arrow (x above 100 - 0x14) CB_SHOWDROPDOWN posted.
	W19a::Log.clear();
	Check(Send(0x201, 0, 81) == 0 && Logged("post w1 0x14F 0x1"), "a click on the arrow opens");
	Dropped = 1;
	W19a::Log.clear();
	Check(Send(0x203, 0, (5 << 16) | 90) == 0 && Logged("post w1 0x14F 0x0"), "a double click closes it");
	W19a::Log.clear();
	Check(Send(0x201, 0, 80) == 0 && W19a::Log.empty(), "a click on the box: nothing");

	// The edit's messages go to the "listbox" children of a box with an edit.
	W19a::Add(Combo, "Edit", 0, W19a::Box(0, 0, 10, 10));
	W19a::Add(Combo, "ListBox", 0, W19a::Box(0, 0, 10, 10));
	combo.Style = 2;
	W19a::Log.clear();
	Calls.clear();
	Check(Send(0xC, 0, Text("hi")) == 5 && Logged("send w3 0xC 0x0 ptr") && !Logged("send w2 0xC 0x0 ptr") && Calls.empty(),
		"WM_SETTEXT: to the listbox child, its answer");
	Check(Send(0x141, 10) == 0 && Logged("send w3 0xC5 0xA 0x0"), "CB_LIMITTEXT as EM_LIMITTEXT");
	Check(Send(0x7) == 0 && Logged("focus w3") && !Logged("focus w2"), "WM_SETFOCUS: the focus to it");
	Check(Send(0x4B3, 1, 2) == 0 && Logged("send w3 0x4B3 0x1 0x2"), "0x4B3 too");
	combo.Style = 3;
	Calls.clear();
	Check(Send(0xC, 0, Text("hi")) == 0 && Called("0xC 0x0"), "a drop-down list: the stock procedure");
	Unstage();
}

// CB_SHOWDROPDOWN and 0x4E8.
void TestDropDown()
{
	OwnerDrawDialogElement * const element = Stage(3);
	FourItems();
	Items.pop_back(); // three items
	W19a::Log.clear();
	int const takes = Platform::Mouse_CaptureTakes;
	int const releases = Platform::Mouse_CaptureReleases;
	Check(Send(0x4E8, 0, 5) == -1, "0x4E8 without a drop window: -1");
	// The drop rectangle 100 high (rows 99 / 12 = 8) holds more rows than
	// the 3 items: 3 * 12 + 1 = 37, in whole items 36; at 10, 20 + 24 + 1.
	Check(Send(0x14F, 1) == 1, "CB_SHOWDROPDOWN 1: 1");
	void * const drop = element->ComboDropWindow;
	Check(drop == W19a::Handle(2) && Logged("create ComboDropWin 0x40000000 10,45 100x36 in w0 extra"),
		"the drop window made under the box");
	OwnerDrawDialogElement * const dropElement = OwnerDraw::Dialogs.Find(drop);
	Check(dropElement != nullptr && dropElement->ControlType == 0xB, "in Dialogs with a default element");
	Check(Logged("send w2 0x7E8 0x0 0x0") && Logged("send w0 0x4A9 w2 0x1") && Logged("show w2 1")
			&& Platform::Mouse_CaptureWindow == drop && Platform::Mouse_CaptureTakes == takes + 1,
		"told 0x7E8, brought up, the capture, shown");
	W19a::Log.clear();
	Check(Send(0x14F, 1) == 1 && W19a::Log.empty(), "open again: 1, nothing");

	// 0x4E8: the point moved from the box's window to the drop window's.
	Check(Send(0x4E8, 0, (30 << 16) | 15) == 7 && Logged("send w2 0x4E8 0x0 0x5000F"), "0x4E8: asked of the drop window");
	Check(Send(0x4E8, 0, (10 << 16) | 15) == 7 && Logged("send w2 0x4E8 0x0 0xFFF1000F neg"), "0x4E8 above it: negative");

	// Closed: its picture and entry freed.
	dropElement->CacheSurface = new BSurface(4, 4);
	int const pictures = ++OwnerDraw::CacheSurfaceCount;
	W19a::Log.clear();
	Check(Send(0x14F, 0) == 1 && element->ComboDropWindow == nullptr, "CB_SHOWDROPDOWN 0: 1, closed");
	Check(Platform::Mouse_CaptureReleases == releases + 1 && Logged("send w0 0x4A9 w2 0x0") && Logged("destroy w2")
			&& OwnerDraw::Dialogs.Find(drop) == nullptr && OwnerDraw::CacheSurfaceCount == pictures - 1,
		"the capture released, the dialog told, destroyed, its picture and entry freed");
	W19a::Log.clear();
	Check(Send(0x14F, 0) == 1 && W19a::Log.empty(), "close again: 1, nothing");

	// At most 2 rows (0x4DE): 2 * 12 + 1 = 25, 24.
	Send(0x4DE, 0, 2);
	W19a::Log.clear();
	Send(0x14F, 1);
	Check(Logged("create ComboDropWin 0x40000000 10,45 100x24 in w0 extra"), "at most 2 rows");
	Send(0x14F, 0);
	Send(0x4DE, 0, 0);
	// No items: one row, 13, 12.
	Items.clear();
	W19a::Log.clear();
	Send(0x14F, 1);
	Check(Logged("create ComboDropWin 0x40000000 10,45 100x12 in w0 extra"), "no items: one row");
	Send(0x14F, 0);
	// More items than rows in a dialog 100 high: the drop rectangle cut to
	// 100 (rows 79 / 12 = 6 of 20), then to the dialog's bottom: 100 - 44
	// = 56, 48.
	for (int i = 0; i < 20; ++i) {
		Items.push_back(StockItem{"x"});
	}
	W19a::Windows[0].Rect = W19a::Box(0, 0, 300, 100);
	W19a::Log.clear();
	Send(0x14F, 1);
	Check(Logged("create ComboDropWin 0x40000000 10,45 100x48 in w0 extra"), "cut to the dialog's bottom");
	Send(0x14F, 0);
	if constexpr (Fixes::Enabled) {
		// FIX ComboBoxZeroItemHeight: a height of 0 counts as 1 (rows 79
		// of 20: 21).
		ItemHeight = 0;
		W19a::Log.clear();
		Send(0x14F, 1);
		Check(Logged("create ComboDropWin 0x40000000 10,45 100x21 in w0 extra"), "FIX ComboBoxZeroItemHeight");
		Send(0x14F, 0);
	}
	Items.clear();
	Unstage();
}

unsigned short PixelAt(Surface & surface, int x, int y)
{
	Point2D const at{x, y};
	return static_cast<unsigned short>(surface.GetPixel(&at));
}

void Fill(Surface & surface, unsigned short color)
{
	for (int y = 0; y < surface.GetHeight(); ++y) {
		for (int x = 0; x < surface.GetWidth(); ++x) {
			Point2D const at{x, y};
			surface.SetPixel(&at, color);
		}
	}
}

bool Same(Surface & a, Surface & b)
{
	for (int y = 0; y < a.GetHeight(); ++y) {
		for (int x = 0; x < a.GetWidth(); ++x) {
			if (PixelAt(a, x, y) != PixelAt(b, x, y)) {
				return false;
			}
		}
	}
	return true;
}

// A font: 'A' one pixel wide, '.' none, no spacing (a text's width is its
// count of A's).
std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[2 * 4] = {
	1, 0x80, 0x80, 0x80,
	0, 0x00, 0x00, 0x00,
};

void Make_Font(BitFont & font)
{
	BitFont::InternalData data{};
	data.SymbolDataSize = 4;
	data.FontHeight = 3;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	symbols[u'A'] = 1;
	symbols[u'.'] = 2;
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.CharSpacing = 0;
}

void TestPaint()
{
	OwnerDrawDialogElement * element = Stage(3);
	unsigned short const savedRed = OwnerDraw::ColorShiftRed;
	unsigned short const savedGreen = OwnerDraw::ColorShiftGreen;
	unsigned short const savedBlue = OwnerDraw::ColorShiftBlue;
	unsigned const savedBorder = OwnerDraw::DefaultBorderColor;
	unsigned const savedAltDisabledBorder = OwnerDraw::AltDisabledBorderColor;
	unsigned const savedText = OwnerDraw::PrimaryTextColor;
	OwnerDraw::ColorShiftRed = 0xF800;
	OwnerDraw::ColorShiftGreen = 0x07E0;
	OwnerDraw::ColorShiftBlue = 0x001F;
	OwnerDraw::DefaultBorderColor = 0x00FF0000;     // blue: 0x001F
	OwnerDraw::AltDisabledBorderColor = 0x0000FF00; // green: 0x07E0
	OwnerDraw::PrimaryTextColor = 0x00FFFFFF;
	static BitFont font;
	Make_Font(font);
	element->Font = &font;
	element->SetAlpha(0x40);
	std::u16string const four = Wide("AAAA");
	Send(0x4C2, 0, Text(four));
	StockSelection = 0;

	// The dialog's picture white; the screens grey.
	OwnerDrawDialogElement * const dialogElement = OwnerDraw::Dialogs.Find(Dialog);
	auto * const dialogPicture = new BSurface(300, 200);
	Fill(*dialogPicture, 0xFFFF);
	dialogElement->CacheSurface = dialogPicture;
	BSurface screen(300, 200);
	BSurface twin(300, 200);
	Fill(screen, 0x7BEF);
	Fill(twin, 0x7BEF);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &screen;
	auto * const down = new BSurface(6, 8);
	auto * const up = new BSurface(6, 8);
	Fill(*down, 0x1234);
	Fill(*up, 0x4321);
	PCX::Entry entry;
	entry.Surface = down;
	PCX::Instance.Pictures.Insert(Wstring("dnarrowr.pcx"), entry);
	entry.Surface = up;
	PCX::Instance.Pictures.Insert(Wstring("guparrowp.pcx"), entry);

	int const pictures = OwnerDraw::CacheSurfaceCount;
	W19a::Log.clear();
	Check(Send(0xF) == 0 && Logged("validate w1 all"), "WM_PAINT: 0, validated");
	Surface * const picture = element->CacheSurface;
	Check(picture != nullptr && picture->GetWidth() == 100 && picture->GetHeight() == 24
			&& OwnerDraw::CacheSurfaceCount == pictures + 1,
		"the picture made at the display rectangle's size");
	// White darkened by 0xBF / 256: red 0xB800, green 0x05E0, blue 0x17.
	Check(PixelAt(*picture, 0, 0) == 0xBDF7 && PixelAt(*picture, 99, 23) == 0xBDF7, "the picture: the parent's, darkened");
	Check(Narrow(OwnerDraw::ComboBoxText) == "AAAA", "the selected item's text");
	Check(PixelAt(screen, 91, 21) == 0x1234 && PixelAt(screen, 96, 28) == 0x1234 && PixelAt(screen, 90, 21) != 0x1234,
		"the down arrow at 110 - 19, 21");

	DSurface::Alternate = &twin;
	RectangleStruct place{10, 20, 100, 24};
	OwnerDraw::CopyDimmedBackground(&place, Combo, 0x40);
	OwnerDraw::BlendRect(&place, &twin, 0, 0x40);
	OwnerDraw::DrawBeveledBorder(&twin, &place, 2, 0x001F);
	RectangleStruct const arrow{91, 21, 100, 24};
	OwnerDraw::Draw_Scroll_Arrow(&twin, &arrow, false, false, false);
	LTRBStruct area{12, 20, 110, 44};
	OwnerDraw::DrawWideText(&twin, u"AAAA", &area, &font, 0x00FFFFFF, 4, 0xC, 0, 0, 0);
	DSurface::Alternate = &screen;
	Check(Same(screen, twin), "the screen as the twin");

	// Disabled, the alternate look, dropped, the item's colour shown.
	W19a::Windows[1].Style = 3 | 0x08000000;
	element->SetByte(0xCD, 1);
	element->SetByte(0xCC, 1);
	element->SetWord(0x110, 0x000000FF); // red: 0xF800
	Dropped = 1;
	Send(0xF);
	Check(element->CacheSurface == picture && OwnerDraw::CacheSurfaceCount == pictures + 1, "the picture kept");
	Check(font.Color == 0xF800, "the text in the item's colour");
	DSurface::Alternate = &twin;
	RectangleStruct second{10, 20, 100, 24};
	OwnerDraw::CopyDimmedBackground(&second, Combo, 0x40);
	OwnerDraw::BlendRect(&second, &twin, 0, 0x40);
	OwnerDraw::DrawBeveledBorder(&twin, &second, 2, 0x07E0);
	OwnerDraw::Draw_Scroll_Arrow(&twin, &arrow, true, true, true);
	OwnerDraw::BlendRect(&second, &twin, 0, 0x40);
	RectangleStruct const fill{12, 22, 76, 20};
	twin.FillRect(fill, 0xF800);
	OwnerDraw::DrawWideText(&twin, u"AAAA", &area, &font, 0x000000FF, 4, 0xC, 0, 0, 0);
	DSurface::Alternate = &screen;
	Check(Same(screen, twin), "disabled: the screen as the twin (the up arrow, pressed and framed, blended over)");

	// A box with an edit: no text, the stock procedure not asked.
	W19a::Windows[1].Style = 2;
	OwnerDraw::ComboBoxText[0] = 'Z';
	Calls.clear();
	Check(Send(0xF) == 0 && OwnerDraw::ComboBoxText[0] == 'Z', "CBS_DROPDOWN: no text");

	PCX::Entry out;
	PCX::Instance.Pictures.Remove(Wstring("dnarrowr.pcx"), &out);
	PCX::Instance.Pictures.Remove(Wstring("guparrowp.pcx"), &out);
	delete down;
	delete up;
	element = OwnerDraw::Dialogs.Find(Combo);
	delete element->CacheSurface;
	element->CacheSurface = nullptr;
	element->Font = nullptr;
	OwnerDraw::Dialogs.Find(Dialog)->CacheSurface = nullptr;
	delete dialogPicture;
	OwnerDraw::CacheSurfaceCount = pictures;
	DSurface::Alternate = savedAlternate;
	OwnerDraw::ColorShiftRed = savedRed;
	OwnerDraw::ColorShiftGreen = savedGreen;
	OwnerDraw::ColorShiftBlue = savedBlue;
	OwnerDraw::DefaultBorderColor = savedBorder;
	OwnerDraw::AltDisabledBorderColor = savedAltDisabledBorder;
	OwnerDraw::PrimaryTextColor = savedText;
	W15aFont::Drop(font);
	Unstage();
}

// The cutting of the text (room: the client width less 0x14, 80) and its
// overrun into AltDisabledTextColor.
std::string PaintedText(OwnerDrawDialogElement * element, std::string const & text)
{
	std::u16string const wide = Wide(text);
	Items.clear();
	element->List = nullptr; // (the nodes stay with the list freed below)
	Send(0x4C2, 0, Text(wide));
	StockSelection = 0;
	Send(0xF);
	return Narrow(OwnerDraw::ComboBoxText);
}

void TestCut()
{
	OwnerDrawDialogElement * const element = Stage(3);
	static BitFont font;
	Make_Font(font);
	element->Font = &font;
	element->CacheSurface = new BSurface(100, 24);
	BSurface screen(300, 200);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &screen;
	unsigned const savedColor = OwnerDraw::AltDisabledTextColor;
	std::vector<ListNode *> nodes;
	auto keep = [&]() {
		nodes.push_back(element->List);
	};

	Check(PaintedText(element, std::string(80, 'A')) == std::string(80, 'A'), "80 wide: not cut");
	keep();
	Check(PaintedText(element, std::string(85, 'A')) == std::string(80, 'A') + "...", "85 wide: cut to 80 and ...");
	keep();
	OwnerDraw::AltDisabledTextColor = 0x8F8F8F;
	Check(PaintedText(element, std::string(254, 'A')) == std::string(80, 'A') + "...", "254: cut");
	keep();
	Check(OwnerDraw::AltDisabledTextColor == (Fixes::Enabled ? 0x8F8F8Fu : 0x008F0000u),
		"254: the first cut's terminator over the colour's low half (FIX ComboBoxTextOverrun keeps it)");
	OwnerDraw::AltDisabledTextColor = 0x8F8F8F;
	Check(PaintedText(element, std::string(300, 'A')) == std::string(80, 'A') + "...", "300: 255 copied, cut");
	keep();
	Check(OwnerDraw::AltDisabledTextColor == (Fixes::Enabled ? 0x8F8F8Fu : 0u), "255: the colour cleared");
	// Room for 254: one cut, the colour 0x2E (the third '.') and 0.
	W19a::Windows[1].Client.Right = 274;
	OwnerDraw::AltDisabledTextColor = 0x8F8F8F;
	Check(PaintedText(element, std::string(255, 'A')) == std::string(254, 'A') + "...", "255 in 254: one cut");
	keep();
	Check(OwnerDraw::AltDisabledTextColor == (Fixes::Enabled ? 0x8F8F8Fu : 0x2Eu), "one cut: the colour 0x2E");

	OwnerDraw::AltDisabledTextColor = savedColor;
	for (ListNode * node : nodes) {
		::operator delete(node);
	}
	element->List = nullptr;
	delete element->CacheSurface;
	element->CacheSurface = nullptr;
	element->Font = nullptr;
	DSurface::Alternate = savedAlternate;
	W15aFont::Drop(font);
	Unstage();
}

void TestFixes()
{
	if constexpr (!Fixes::Enabled) {
		return;
	}
	Stage(3);
	FourItems();
	// FIX ComboBoxTextNoBuffer: the length, nothing copied.
	Check(Send(0x4C3, 1, 0) == 5, "FIX ComboBoxTextNoBuffer");
	// FIX ComboBoxSelectionTextOverrun: at most 0x287F characters narrowed
	// (a text given narrow, item 4).
	std::string const longText(0x2900, 'q');
	Send(0x4BC, 0, Text(longText.c_str()));
	std::size_t length = 0;
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t, std::intptr_t lParam) -> std::intptr_t {
		if (window == Combo && message == 0x4B4) {
			W19a::Log.push_back(std::to_string(std::strlen(reinterpret_cast<char const *>(lParam))));
		}
		return 0;
	};
	W19a::Log.clear();
	Send(0x14E, 4);
	length = W19a::Log.empty() ? 0 : std::stoul(W19a::Log.front());
	Check(length == 0x287F, "FIX ComboBoxSelectionTextOverrun");
	Unstage();
}

} // namespace

int main()
{
	static RulesClass rules;
	RulesClass::Instance = &rules;
	TestNoElement();
	TestTexts();
	TestFind();
	TestSelection();
	TestMessages();
	TestDropDown();
	TestPaint();
	TestCut();
	TestFixes();
	if (W25wOd::Failures != 0) {
		std::printf("%d failures\n", W25wOd::Failures);
		return 1;
	}
	std::printf("w26c06_combobox_test: all passed (Fixes %s)\n", Fixes::Enabled ? "on" : "off");
	return 0;
}
