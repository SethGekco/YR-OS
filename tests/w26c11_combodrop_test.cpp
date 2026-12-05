// VERIFIES 0x60D540
// VERIFIES 0x60DF90
//
// OwnerDraw::ComboDropWindowHandlerProc (wave 26, w26c11): the expected
// values worked out by hand from the disassembly of 0x60D540-0x60F313
// (0x60DF90 is inside it, the paint loop's cutting of a text). The world:
// w0 the dialog (300 by 200), w1 the combo box (10,20, 100 by 24, ID
// 0x7B; its stock procedure Stock in DialogProcs answers the item data),
// w2 the drop window (10,45, 100 by 36: client 0,0 to 100,36, display
// 10,45 to 110,81), w3 the dialog's tooltip control (ID 0x695); the
// scroll bar a test makes is w4. ControlInsetPx 1: the bar 0x14 wide.
// Items are 12 high, so three rows fit. The painted screen is checked
// against a twin the same verified helpers draw on in the executable's
// order (DrawBeveledBorder 0x6208F0, FillRect, InsetRect 0x72A9E0,
// DrawWideText 0x621040) with their arguments worked out by hand; the
// darkened picture's pixel by hand (Python: each channel of 0xFFFF times
// 0xBF, over 256, masked: 0xBDF7).
#include "w25w_od_world.h"
#include "w15a_ownedfont.h"

#include "bitfont/bitfont.h"
#include "graphics/surface.h"
#include "platform/com.h"
#include "platform/mouse.h"
#include "platform/postmessage.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "ui/ownerdrawhandlers2.h"
#include "ui/ownerdrawshims.h"

#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace {

using W25wOd::Check;
using ListNode = OwnerDrawDialogElement::ListNode;

std::uintptr_t const Stock = 0x5300;

std::vector<std::u16string> Texts;
std::vector<ListNode> Nodes;
int ItemHeight = 12;
int Selection = 2;
int BarPosition = 0;
std::map<int, std::u16string> Tips;
int Brushes = 0;
unsigned BrushColor = 0;

void * Dialog = nullptr;
void * Combo = nullptr;
void * Drop = nullptr;
void * Tip = nullptr;

std::string Hex(std::uintptr_t value)
{
	return W19a::Hex(value);
}

// A window as wN, a small value (or a small negative one, 32 or 64 bits)
// in hex, anything else "ptr".
std::string Arg(std::uintptr_t value)
{
	int const index = W19a::IndexOf(reinterpret_cast<void const *>(value));
	if (index >= 0) {
		return "w" + std::to_string(index);
	}
	bool const small = value < 0x100000 || (value >= 0xFFF00000u && value <= 0xFFFFFFFFu) || value > ~std::uintptr_t{0xFFFFF};
	return small ? Hex(value) : std::string("ptr");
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

// The items: their texts and a node for each (the stock procedure's item
// data).
void SetItems(std::vector<std::string> const & texts)
{
	Texts.clear();
	for (std::string const & text : texts) {
		Texts.push_back(Wide(text));
	}
	Nodes.assign(Texts.size(), ListNode{});
	for (std::size_t i = 0; i < Texts.size(); ++i) {
		Nodes[i].Text = reinterpret_cast<WideChar *>(Texts[i].data());
	}
}

std::intptr_t Proc(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return OwnerDraw::ComboDropWindowHandlerProc(Drop, message, wParam, lParam);
}

std::intptr_t At(int x, int y)
{
	return static_cast<std::intptr_t>((y << 16) | x);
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

// The lines appear in the log in this order (others between them).
bool InOrder(std::vector<std::string> const & lines)
{
	std::size_t at = 0;
	for (std::string const & entry : W19a::Log) {
		if (at < lines.size() && entry == lines[at]) {
			++at;
		}
	}
	return at == lines.size();
}

bool Defaulted(unsigned message)
{
	std::vector<Platform::Message> const & seen = Platform_DefaultMessages();
	return !seen.empty() && seen.back().Window == Drop && seen.back().Id == message;
}

int BarWidthOf(OwnerDrawDialogElement const * element)
{
	int width = 0;
	std::memcpy(&width, element->Unknown_004, sizeof(width));
	return width;
}

void SetBarWidth(OwnerDrawDialogElement * element, int width)
{
	std::memcpy(element->Unknown_004, &width, sizeof(width));
}

// The world as said above: the four windows, w0 to w2 in Dialogs (the
// combo box's 50 item colours -1, as its 0x497 leaves them), the stock
// procedure behind w1, five items, the combo box known to the drop window.
OwnerDrawDialogElement * Stage()
{
	W25wOd::Reset();
	SetItems({"A", "AA", "AAA", "AAAA", "AAAAA"});
	ItemHeight = 12;
	Selection = 2;
	BarPosition = 0;
	Tips.clear();
	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 300, 200));
	Dialog = W19a::Handle(0);
	W19a::Win & combo = W19a::Add(Dialog, "ComboBox", 3, W19a::Box(10, 20, 100, 24));
	combo.Id = 0x7B;
	Combo = W19a::Handle(1);
	W19a::Add(Dialog, "ComboDropWin", 0x40000000, W19a::Box(10, 45, 100, 36));
	Drop = W19a::Handle(2);
	W19a::Win & tip = W19a::Add(Dialog, "tooltips_class32", 0, W19a::Box(0, 0, 10, 10));
	tip.Id = 0x695;
	Tip = W19a::Handle(3);
	W25wOd::Enter(Dialog, 0);
	OwnerDrawDialogElement * const comboElement = W25wOd::Enter(Combo, 3);
	for (int i = 0; i < 0x32; ++i) {
		comboElement->SetWord(0x110 + i * 4, -1);
	}
	OwnerDraw::DialogProcs.Insert(Combo, Stock);
	OwnerDraw::ComboDropComboBox = Combo;
	OwnerDraw::ControlInsetPx = 1;
	Unsorted::PCXInitialized = 1;
	Platform::Mouse_CaptureWindow = nullptr;
	Platform::Timer_Running = false;
	Platform_DefaultMessages().clear();
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		if (window == Combo) {
			switch (message) {
			case 0x146: // CB_GETCOUNT
				return static_cast<std::intptr_t>(Texts.size());
			case 0x154: // CB_GETITEMHEIGHT
				return ItemHeight;
			case 0x147: // CB_GETCURSEL
				return Selection;
			default:
				break;
			}
		}
		if (window == Drop && (message == 0x15B || message == 0x15C || message == 0x4E8)) {
			W19a::Log.push_back("self " + Hex(message) + " " + Hex(wParam));
			return OwnerDraw::ComboDropWindowHandlerProc(window, message, wParam, lParam);
		}
		if (window == Dialog && message == 0x4E9) {
			auto * const request = reinterpret_cast<OwnerDraw::TooltipTextRequest *>(lParam);
			W19a::Log.push_back("ask " + W19a::Name(request->Control) + " " + std::to_string(request->Value));
			auto const found = Tips.find(request->Value);
			if (found != Tips.end()) {
				request->Text = found->second.c_str();
			}
			return 0;
		}
		if (message == 0xE9) { // SBM_SETSCROLLINFO
			auto const * const info = reinterpret_cast<OwnerDraw::ScrollInfo const *>(lParam);
			W19a::Log.push_back("scroll " + W19a::Name(window) + " " + Hex(info->Size) + " " + Hex(info->Mask) + " "
				+ std::to_string(info->Min) + " " + std::to_string(info->Max) + " " + std::to_string(info->Pos));
			return 0;
		}
		if (message == 0xE1) { // SBM_GETPOS
			return BarPosition;
		}
		if (message == 0x4B2) {
			W19a::Log.push_back("tip " + W19a::Name(window) + " " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
			return 0;
		}
		W19a::Log.push_back("send " + W19a::Name(window) + " " + Hex(message) + " " + Arg(wParam) + " "
			+ Arg(static_cast<std::uintptr_t>(lParam)));
		return 0;
	};
	Platform::CallWindowProcHandler = [](std::uintptr_t procedure, void * window, unsigned message, std::uintptr_t wParam,
		std::intptr_t) -> std::intptr_t {
		if (procedure == Stock && window == Combo) {
			if (message == 0x199) { // LB_GETITEMDATA: not a combo box message
				return 0;
			}
			if (message == 0x150) { // CB_GETITEMDATA
				return wParam < Nodes.size() ? reinterpret_cast<std::intptr_t>(&Nodes[wParam]) : -1;
			}
		}
		W19a::Log.push_back("call " + Hex(procedure) + " " + W19a::Name(window) + " " + Hex(message));
		return 0;
	};
	Platform::PostMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) {
		W19a::Log.push_back("post " + W19a::Name(window) + " " + Hex(message) + " " + Hex(wParam) + " "
			+ Arg(static_cast<std::uintptr_t>(lParam)));
		return 1;
	};
	Platform::WindowPosHandler = [](void * window, void *, int x, int y, int width, int height, unsigned flags) {
		W19a::Log.push_back("pos " + W19a::Name(window) + " " + std::to_string(x) + "," + std::to_string(y) + " "
			+ std::to_string(width) + "x" + std::to_string(height) + " " + std::to_string(flags));
		return 1;
	};
	Platform::BringWindowToTopHandler = [](void * window) {
		W19a::Log.push_back("top " + W19a::Name(window));
		return 1;
	};
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		return dialog == Dialog && id == 0x695 ? Tip : nullptr;
	};
	Platform::SleepHandler = [](unsigned milliseconds) {
		W19a::Log.push_back("sleep " + std::to_string(milliseconds));
	};
	return W25wOd::Enter(Drop, 0xB);
}

void Unstage()
{
	Platform::PostMessageHandler = nullptr;
	Platform::WindowPosHandler = nullptr;
	Platform::DialogItemHandler = nullptr;
	Platform::SleepHandler = nullptr;
	W25wOd::Uninstall();
}

// WM_CREATE: the combo box, the capture, the timer; the brush made once;
// the two windows every message notes.
void TestCreate()
{
	Stage();
	OwnerDraw::ComboDropComboBox = nullptr;
	OwnerDraw::ComboDropActiveDropHwnd = nullptr;
	OwnerDraw::ComboDropActiveParentHwnd = Combo;
	void * create[12] = {Combo}; // CREATESTRUCT: lpCreateParams first
	Check(Proc(0x1, 0, reinterpret_cast<std::intptr_t>(create)) == 0, "WM_CREATE: 0");
	Check(OwnerDraw::ComboDropComboBox == Combo, "the combo box from lpCreateParams");
	Check(Platform::Mouse_CaptureWindow == Drop, "the capture taken");
	Check(Platform::Timer_Running && Platform::Timer_Window == Drop && Platform::Timer_ID == 0 && Platform::Timer_Delay == 0x14,
		"timer 0, 20 ms");
	Check(OwnerDraw::ComboDropActiveDropHwnd == Drop && OwnerDraw::ComboDropActiveParentHwnd == nullptr,
		"noted before the combo box was known: no dialog");
	Check(Platform_DefaultMessages().empty(), "WM_CREATE: not to DefWindowProcA");
	Check(Brushes == 1 && BrushColor == 0x306030, "the brush made with the first message");
	Check(Proc(0x14) == 0 && OwnerDraw::ComboDropActiveParentHwnd == Dialog, "WM_ERASEBKGND: 0, the dialog noted");
	Check(Platform_DefaultMessages().empty() && Brushes == 1, "not again");
	Unstage();
}

// The scroll bar made when the items overflow, kept up to date, destroyed
// when they fit.
void TestBar()
{
	OwnerDrawDialogElement * const element = Stage();
	OwnerDrawDialogElement * const comboElement = OwnerDraw::Dialogs.Find(Combo);
	element->SetByte(0xCD, 1);      // the drop window's own byte: the bar's
	comboElement->SetByte(0xCD, 0); // the combo box's: sent with 0x4F1
	// Five items of 12 in 36: they overflow, the range 5 - 3.
	W19a::Log.clear();
	Check(Proc(0x5) == 0 && Defaulted(0x5), "WM_SIZE: DefWindowProcA's answer");
	void * const bar = W19a::Handle(4);
	Check(element->LinkedWindow == bar && BarWidthOf(element) == 0x14, "the bar made, its width kept");
	Check(Logged("create Scrollbar 0x50010001 90,45 20x36 in w0")
			|| Logged("create Scrollbar 0x50010001 90,45 20x36 in w0 extra"),
		"at the list's right less the bar, as high as the list, in the dialog");
	OwnerDrawDialogElement const * const barElement = OwnerDraw::Dialogs.Find(bar);
	Check(barElement != nullptr && barElement->ScrollOwner == Drop && barElement->Byte(0xCD) == 1,
		"the bar's element: the drop window its owner, the drop window's byte");
	Check(OwnerDraw::DialogProcs.Find(bar) != nullptr && OwnerDraw::SubclassProcs.Find(bar) != nullptr,
		"the bar subclassed (RegisterChildControlProc)");
	Check(InOrder({"send w4 0x497 0x0 0x0", "scroll w4 0x1C 0x5 0 2 0", "send w4 0x4F1 0x0 0x0", "pos w2 0,0 80x36 2",
			  "show w4 5", "top w4", "invalidate w4 all 0", "update w4", "send w4 0x4A9 w4 0x1", "send w4 0x4D2 0x0 0x1",
			  "validate w0 10,45,111,82"}),
		"the bar set up, the list narrowed, the dialog validated over both");

	// Made: every message hands it the range and the position.
	element->SetWord(0xF0, 1);
	W19a::Log.clear();
	Proc(0x5);
	Check(InOrder({"scroll w4 0x1C 0x5 0 2 1", "top w4"}) && !Logged("destroy w4"), "the bar kept up to date");
	W19a::Log.clear();
	Proc(0x154);
	Check(W19a::Log.empty(), "CB_GETITEMHEIGHT: not measured");
	// While it is made (1): no range, but brought to the top (quirk).
	element->LinkedWindow = reinterpret_cast<void *>(1);
	W19a::Log.clear();
	Proc(0x5);
	Check(W19a::Log.size() == 1 && W19a::Log[0] == "top ?", "the placeholder: to the top only");
	element->LinkedWindow = bar;

	// Three items fit: the bar destroyed, but not while the element needs
	// its picture.
	SetItems({"A", "B", "C"});
	element->NeedsControlImage = 1;
	W19a::Log.clear();
	Proc(0x5);
	Check(!Logged("destroy w4") && element->LinkedWindow == bar, "NeedsControlImage: kept");
	element->NeedsControlImage = 0;
	W19a::Windows[4].UserData = reinterpret_cast<std::intptr_t>(::operator new(8));
	W19a::Log.clear();
	Check(Proc(0x5) == 0 && Defaulted(0x5), "WM_SIZE again");
	Check(element->LinkedWindow == nullptr && BarWidthOf(element) == 0, "the bar forgotten");
	Check(OwnerDraw::Dialogs.Find(bar) == nullptr && OwnerDraw::DialogProcs.Find(bar) == nullptr
			&& OwnerDraw::SubclassProcs.Find(bar) == nullptr && W19a::Windows[4].UserData == 0,
		"its entries and its GWL_USERDATA freed");
	Check(InOrder({"scroll w4 0x1C 0x5 0 0 1", "top w4", "destroy w4", "setlong w4 -21 0x0", "pos w2 0,0 120x36 2",
			  "validate w0 10,45,130,82"}),
		"destroyed, the list widened by the bar, the dialog validated");
	W19a::Log.clear();
	Proc(0x5);
	Check(!Logged("destroy w4") && !Logged("validate w0 10,45,130,82"), "no bar: nothing more");
	Unstage();
}

// The paint helpers' pixels.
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

// WM_PAINT: the picture, the frame, the rows, the copy to the Primary.
void TestPaint()
{
	OwnerDrawDialogElement * const element = Stage();
	OwnerDrawDialogElement * const comboElement = OwnerDraw::Dialogs.Find(Combo);
	OwnerDrawDialogElement * const dialogElement = OwnerDraw::Dialogs.Find(Dialog);
	OwnerDraw::ColorShiftRed = 0xF800;
	OwnerDraw::ColorShiftGreen = 0x07E0;
	OwnerDraw::ColorShiftBlue = 0x001F;
	OwnerDraw::DefaultBorderColor = 0x00FF0000;     // blue: 0x001F
	OwnerDraw::AltBorderColor = 0x0000FF00;         // green: 0x07E0
	OwnerDraw::ListSelectionFillColor = 0x0000FF00; // green
	OwnerDraw::AltSelectionFillColor = 0x000000FF;  // red: 0xF800
	OwnerDraw::PrimaryTextColor = 0x00FFFFFF;
	OwnerDraw::AltComboTextColor = 0x00EEEEEE;
	static BitFont font;
	Make_Font(font);
	dialogElement->Font = &font;
	element->SetAlpha(0x40);
	// Item 2 cut to 80 A's and "..." (room 100 - 0x14); item 3 has 0x7F
	// characters (its cut writes two past the 0x80: the quirk's room);
	// item 4 does not fit the 36 rows from item 1.
	SetItems({"A", "AA", std::string(85, 'A'), std::string(0x7F, 'A'), "AAAAA"});
	element->SetWord(0xF0, 1); // the first shown
	element->SetWord(0xE8, 2); // hovered
	comboElement->SetWord(0x110 + 3 * 4, 0x000000FF); // item 3 red
	comboElement->SetByte(0xCC, 1);                   // the colours shown
	W19a::Add(Dialog, "ScrollBar", 0, W19a::Box(90, 45, 20, 36));
	element->LinkedWindow = W19a::Handle(4); // a bar (the frame widened over it)

	auto * const dialogPicture = new BSurface(300, 200);
	Fill(*dialogPicture, 0xFFFF);
	dialogElement->CacheSurface = dialogPicture;
	BSurface screen(300, 200);
	BSurface primary(300, 200);
	BSurface twin(300, 200);
	Fill(screen, 0x7BEF);
	Fill(primary, 0x1111);
	Fill(twin, 0x7BEF);
	Surface * const savedAlternate = DSurface::Alternate;
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Alternate = &screen;
	DSurface::Primary = &primary;

	int const pictures = OwnerDraw::CacheSurfaceCount;
	W19a::Log.clear();
	Check(Proc(0xF) == 0 && Logged("validate w2 all") && Platform_DefaultMessages().empty(), "WM_PAINT: 0, validated");
	Surface * const picture = element->CacheSurface;
	Check(picture != nullptr && picture->GetWidth() == 100 && picture->GetHeight() == 36
			&& OwnerDraw::CacheSurfaceCount == pictures + 1,
		"the picture made at the client area's size");
	Check(PixelAt(*picture, 0, 0) == 0xBDF7 && PixelAt(*picture, 99, 35) == 0xBDF7, "the picture: the dialog's, darkened");

	DSurface::Alternate = &twin;
	twin.FillRect(RectangleStruct{10, 45, 100, 36}, 0xBDF7); // the picture copied
	RectangleStruct frame{10, 45, 100, 36};
	OwnerDraw::DrawBeveledBorder(&twin, &frame, 2, 0x001F);
	RectangleStruct wider{10, 45, 120, 36};
	OwnerDraw::DrawBeveledBorder(&twin, &wider, 2, 0x001F);
	LTRBStruct area1{13, 45, 110, 57};
	OwnerDraw::DrawWideText(&twin, u"AA", &area1, &font, 0x00FFFFFF, 4, 0xC, 0, 0, 0);
	twin.FillRect(RectangleStruct{10, 57, 100, 12}, 0x07E0); // hovered
	std::u16string const cut = Wide(std::string(80, 'A') + "...");
	LTRBStruct area2{13, 57, 110, 69};
	OwnerDraw::DrawWideText(&twin, cut.c_str(), &area2, &font, 0x00FFFFFF, 4, 0xC, 0, 0, 0);
	twin.FillRect(RectangleStruct{12, 71, 96, 8}, 0xF800); // item 3's colour, two inside
	LTRBStruct area3{13, 69, 110, 81};
	OwnerDraw::DrawWideText(&twin, cut.c_str(), &area3, &font, 0x000000FF, 4, 0xC, 0, 0, 0);
	DSurface::Alternate = &screen;
	Check(Same(screen, twin), "the screen as the twin");
	bool copied = true;
	for (int y = 0; y < 200; ++y) {
		for (int x = 0; x < 300; ++x) {
			bool const inside = x >= 10 && x < 110 && y >= 45 && y < 81;
			copied = copied && PixelAt(primary, x, y) == (inside ? PixelAt(screen, x, y) : 0x1111);
		}
	}
	Check(copied, "the list (not the bar's frame) copied to the Primary at the window rectangle");

	// Again: the picture kept; the alternate look; item 1 hovered; the
	// colours not shown (item 3's text still red); no bar.
	comboElement->SetByte(0xCD, 1);
	comboElement->SetByte(0xCC, 0);
	element->SetWord(0xE8, 1);
	element->LinkedWindow = nullptr;
	Fill(screen, 0x7BEF);
	Fill(twin, 0x7BEF);
	Proc(0xF);
	Check(element->CacheSurface == picture && OwnerDraw::CacheSurfaceCount == pictures + 1, "the picture kept");
	Check(font.Color == 0xF800, "the last text in the item's colour");
	DSurface::Alternate = &twin;
	twin.FillRect(RectangleStruct{10, 45, 100, 36}, 0xBDF7);
	RectangleStruct frame2{10, 45, 100, 36};
	OwnerDraw::DrawBeveledBorder(&twin, &frame2, 2, 0x07E0);
	twin.FillRect(RectangleStruct{10, 45, 100, 12}, 0xF800); // hovered, the alternate fill
	OwnerDraw::DrawWideText(&twin, u"AA", &area1, &font, 0x00EEEEEE, 4, 0xC, 0, 0, 0);
	OwnerDraw::DrawWideText(&twin, cut.c_str(), &area2, &font, 0x00EEEEEE, 4, 0xC, 0, 0, 0);
	OwnerDraw::DrawWideText(&twin, cut.c_str(), &area3, &font, 0x000000FF, 4, 0xC, 0, 0, 0);
	DSurface::Alternate = &screen;
	Check(Same(screen, twin), "the alternate look: the screen as the twin (item 3 red, unfilled)");

	// From item 3: two rows, then the items end.
	comboElement->SetByte(0xCD, 0);
	element->SetWord(0xF0, 3);
	element->SetWord(0xE8, -1);
	SetItems({"A", "A", "A", "AAA", "AAAA"});
	Fill(screen, 0x7BEF);
	Fill(twin, 0x7BEF);
	Proc(0xF);
	DSurface::Alternate = &twin;
	twin.FillRect(RectangleStruct{10, 45, 100, 36}, 0xBDF7);
	RectangleStruct frame3{10, 45, 100, 36};
	OwnerDraw::DrawBeveledBorder(&twin, &frame3, 2, 0x001F);
	OwnerDraw::DrawWideText(&twin, u"AAA", &area1, &font, 0x000000FF, 4, 0xC, 0, 0, 0);
	OwnerDraw::DrawWideText(&twin, u"AAAA", &area2, &font, 0x00FFFFFF, 4, 0xC, 0, 0, 0);
	DSurface::Alternate = &screen;
	Check(Same(screen, twin), "from item 3: two rows");

	delete element->CacheSurface;
	element->CacheSurface = nullptr;
	OwnerDraw::CacheSurfaceCount = pictures;
	dialogElement->CacheSurface = nullptr;
	dialogElement->Font = nullptr;
	delete dialogPicture;
	DSurface::Alternate = savedAlternate;
	DSurface::Primary = savedPrimary;
	W15aFont::Drop(font);
	Unstage();
}

// 0x15B, 0x15C, 0x4E8, 0x4EA, 0x7E8, WM_VSCROLL, WM_TIMER, WM_NCDESTROY,
// WM_DESTROY.
void TestMessages()
{
	OwnerDrawDialogElement * const element = Stage();
	element->SetWord(0xF0, 2);
	Check(Proc(0x15B) == 2, "0x15B: the first shown");
	W19a::Log.clear();
	Check(Proc(0x15C, 1) == 0 && element->Word(0xF0) == 1 && Logged("invalidate w2 all 0"), "0x15C: set, invalidated");
	W19a::Log.clear();
	Check(Proc(0x15C, 1) == 0 && !Logged("invalidate w2 all 0"), "the same: not invalidated");
	Proc(0x15C, 9);
	Check(element->Word(0xF0) == 2, "at most 5 - 3");
	Proc(0x15C, static_cast<std::uintptr_t>(-3));
	Check(element->Word(0xF0) == 0, "at least 0");
	SetItems({"A", "B", "C"});
	element->SetWord(0xF0, 1);
	Proc(0x15C, 1);
	Check(element->Word(0xF0) == 0, "all fit: 0");
	SetItems({});
	Platform_DefaultMessages().clear();
	Check(Proc(0x15C, 1) == 0 && Defaulted(0x15C), "no items: DefWindowProcA");
	SetItems({"A", "B", "C", "D", "E"});
	ItemHeight = 0;
	Platform_DefaultMessages().clear();
	Check(Proc(0x15C, 1) == 0 && Defaulted(0x15C), "no item height: DefWindowProcA");
	ItemHeight = 12;

	// 0x4E8: the item at a point.
	element->SetWord(0xF0, 1);
	Check(Proc(0x4E8, 0, At(5, 13)) == 2, "0x4E8: row 1 from item 1");
	Check(Proc(0x4E8, 0, At(0, 0)) == 1, "the corner: the first shown");
	Check(Proc(0x4E8, 0, At(100, 5)) == -1 && Proc(0x4E8, 0, At(5, 36)) == -1, "outside: -1");
	element->SetWord(0xF0, 3);
	Check(Proc(0x4E8, 0, At(99, 35)) == 4, "past the items: the last");

	Check(Proc(0x4EA) == reinterpret_cast<std::intptr_t>(Combo), "0x4EA: the combo box");
	Selection = 3;
	Check(Proc(0x7E8) == 0 && element->Word(0xE8) == 3, "0x7E8: the selection hovered");
	Platform_DefaultMessages().clear();
	Check(Proc(0x14) == 0 && Platform_DefaultMessages().empty(), "WM_ERASEBKGND: 0");

	// WM_VSCROLL: the first shown follows the bar (not measured itself).
	W19a::Add(Dialog, "ScrollBar", 0, W19a::Box(90, 45, 20, 36));
	element->LinkedWindow = W19a::Handle(4);
	element->SetWord(0xF0, 0);
	BarPosition = 2;
	W19a::Log.clear();
	Check(Proc(0x115) == 0 && element->Word(0xF0) == 2 && Defaulted(0x115), "WM_VSCROLL: set, DefWindowProcA");
	Check(InOrder({"self 0x15B 0x0", "self 0x15C 0x2"}), "asked with 0x15B, set with 0x15C");
	W19a::Log.clear();
	Proc(0x115);
	Check(Logged("self 0x15B 0x0") && !Logged("self 0x15C 0x2"), "the same: not set");

	// WM_TIMER: the capture taken again while the window has it.
	Platform::Mouse_CaptureWindow = Drop;
	int const releases = Platform::Mouse_CaptureReleases;
	int const takes = Platform::Mouse_CaptureTakes;
	W19a::Log.clear();
	Check(Proc(0x113) == 0 && Defaulted(0x113), "WM_TIMER: DefWindowProcA");
	Check(Platform::Mouse_CaptureWindow == Drop && Platform::Mouse_CaptureReleases == releases + 1
			&& Platform::Mouse_CaptureTakes == takes + 1 && Logged("sleep 0"),
		"released, Sleep(0), taken again");
	Platform::Mouse_CaptureWindow = Combo;
	W19a::Log.clear();
	Proc(0x113);
	Check(Platform::Mouse_CaptureWindow == Combo && Platform::Mouse_CaptureReleases == releases + 1
			&& !Logged("sleep 0"),
		"another window's capture: nothing");

	// WM_NCDESTROY: the two windows forgotten, the capture and the timer go.
	Platform::Mouse_CaptureWindow = Drop;
	Platform::Timer_Set(Drop, 0, 0x14);
	Check(Proc(0x82) == 0 && Defaulted(0x82), "WM_NCDESTROY: DefWindowProcA");
	Check(OwnerDraw::ComboDropActiveDropHwnd == nullptr && OwnerDraw::ComboDropActiveParentHwnd == nullptr
			&& Platform::Mouse_CaptureWindow == nullptr && !Platform::Timer_Running,
		"forgotten, released, the timer killed");
	Check(Proc(0x2) == 0 && Defaulted(0x2), "WM_DESTROY: DefWindowProcA");

	// A window not in Dialogs: 0x15B goes to DefWindowProcA.
	W19a::Add(Dialog, "ComboDropWin", 0, W19a::Box(0, 0, 50, 20));
	void * const other = W19a::Handle(5);
	Platform_DefaultMessages().clear();
	Check(OwnerDraw::ComboDropWindowHandlerProc(other, 0x15B, 0, 0) == 0 && !Platform_DefaultMessages().empty()
			&& Platform_DefaultMessages().back().Id == 0x15B,
		"no element: 0x15B to DefWindowProcA");
	Unstage();
}

// WM_MOUSEMOVE: the hovered item and its tooltip.
void TestMouseMove()
{
	OwnerDrawDialogElement * const element = Stage();
	element->SetWord(0xE8, 0);
	Tips[1] = u"First";
	Tips[-1] = u"Combo";
	W19a::Log.clear();
	Check(Proc(0x200, 0, At(5, 13)) == 0 && Platform_DefaultMessages().empty(), "WM_MOUSEMOVE: 0");
	Check(element->Word(0xE8) == 1 && InOrder({"self 0x4E8 0x0", "invalidate w2 all 0", "ask w1 1", "tip w3 First"}),
		"item 1 hovered, invalidated, its tooltip");
	W19a::Log.clear();
	Proc(0x200, 0, At(5, 13));
	Check(!Logged("invalidate w2 all 0") && Logged("tip w3 First"), "the same item: not invalidated");
	W19a::Log.clear();
	Proc(0x200, 0, At(5, 30));
	Check(element->Word(0xE8) == 2 && InOrder({"ask w1 2", "ask w1 -1", "tip w3 Combo"}), "no text: the combo box's");
	Tips.erase(-1);
	W19a::Log.clear();
	Proc(0x200, 0, At(5, 30));
	Check(Logged("ask w1 -1") && W19a::Log.back() == "ask w1 -1", "neither: no text given");
	W19a::Log.clear();
	Check(Proc(0x200, 0, At(100, 5)) == 0 && element->Word(0xE8) == 2 && W19a::Log.back() == "self 0x4E8 0x0",
		"outside: nothing");
	Platform::DialogItemHandler = nullptr;
	W19a::Log.clear();
	Proc(0x200, 0, At(5, 2));
	Check(element->Word(0xE8) == 0 && !Logged("ask w1 0"), "no tooltip control: hovered only");
	Unstage();
}

// WM_LBUTTONDOWN and WM_LBUTTONDBLCLK.
void TestClicks()
{
	OwnerDrawDialogElement * const element = Stage();
	W19a::Add(Dialog, "ScrollBar", 0, W19a::Box(90, 45, 20, 36));
	void * const bar = W19a::Handle(4);
	element->LinkedWindow = bar;
	SetBarWidth(element, 0x14);
	element->SetWord(0xF0, 1);

	// Beside the list on the bar: the bar gets it.
	W19a::Log.clear();
	Check(Proc(0x201, 1, At(105, 10)) == 0 && Defaulted(0x201), "on the bar: DefWindowProcA");
	Check(Logged("send w4 0x201 0x1 0xA0069") && !Logged("send w1 0x14F 0x0 0x0"), "the click to the bar");

	// In the list: the item picked, the bar destroyed (the items overflow),
	// the drop closed, the dialog told.
	Platform::Mouse_CaptureWindow = Drop;
	Platform_DefaultMessages().clear();
	W19a::Log.clear();
	Check(Proc(0x201, 1, At(50, 30)) == 0 && Platform_DefaultMessages().empty(), "in the list: 0");
	Check(InOrder({"send w1 0x14E 0x3 0x0", "destroy w4", "send w1 0x14F 0x0 0x0", "post w0 0x111 0x1007B w1"})
			&& Platform::Mouse_CaptureWindow == nullptr,
		"row 2 from item 1 picked, the bar destroyed, released, closed, CBN_SELCHANGE");
	W19a::Log.clear();
	Proc(0x203, 0, At(100, 36));
	Check(Logged("send w1 0x14E 0x4 0x0") && Logged("post w0 0x111 0x1007B w1"),
		"a double click on the bottom right corner: the last item");
	SetItems({});
	W19a::Log.clear();
	Proc(0x201, 0, At(5, 5));
	Check(Logged("send w1 0x14E 0xFFFFFFFF 0x0"), "no items: -1 selected");
	SetItems({"A", "B", "C", "D", "E"});

	// Outside: the drop closed, nothing picked.
	Platform::Mouse_CaptureWindow = Drop;
	W19a::Log.clear();
	Check(Proc(0x201, 0, At(150, 10)) == 0 && Platform::Mouse_CaptureWindow == nullptr, "outside: 0, released");
	Check(InOrder({"destroy w4", "send w1 0x14F 0x0 0x0"}) && !Logged("send w1 0x14E 0x0 0x0")
			&& !Logged("post w0 0x111 0x1007B w1"),
		"the bar destroyed, closed, nothing posted");
	W19a::Log.clear();
	Proc(0x201, 0, At(105, 0));
	Check(Logged("send w1 0x14F 0x0 0x0") && !Logged("send w4 0x201 0x0 0x69"), "the bar's column at y 0: outside");
	SetItems({"A", "B"});
	W19a::Log.clear();
	Proc(0x201, 0, At(150, 10));
	Check(!Logged("destroy w4") && Logged("send w1 0x14F 0x0 0x0"), "the items fit: no bar destroyed");
	Unstage();
}

void TestFixes()
{
	if constexpr (!Fixes::Enabled) {
		return;
	}
	OwnerDrawDialogElement * const element = Stage();
	element->SetWord(0xF0, 1);
	ItemHeight = 0;
	// FIX ComboDropZeroItemHeight: 0 counted as 1 (the executable divides
	// by it).
	Check(Proc(0x4E8, 0, At(5, 2)) == 3, "FIX ComboDropZeroItemHeight: 0x4E8");
	W19a::Log.clear();
	Proc(0x201, 0, At(5, 2));
	Check(Logged("send w1 0x14E 0x3 0x0"), "FIX ComboDropZeroItemHeight: a click");
	ItemHeight = 12;
	// FIX ComboDropRectsUnset: a drop window the world does not know (its
	// display rectangle, and its parent's, not written: zero), with a bar
	// and no items: the bar destroyed, the parent (none) validated from
	// the corner 0, 0 over the bar's width.
	void * const unknown = W19a::Handle(20);
	OwnerDrawDialogElement * const lost = W25wOd::Enter(unknown, 0xB);
	lost->LinkedWindow = W19a::Handle(21);
	SetItems({});
	W19a::Log.clear();
	Check(OwnerDraw::ComboDropWindowHandlerProc(unknown, 0x5, 0, 0) == 0, "FIX ComboDropRectsUnset: WM_SIZE");
	Check(lost->LinkedWindow == nullptr && Logged("destroy w21") && Logged("pos w20 0,0 20x0 2")
			&& Logged("validate null 0,0,20,1"),
		"FIX ComboDropRectsUnset: zero rectangles");
	Unstage();
}

} // namespace

int main()
{
	static RulesClass rules;
	RulesClass::Instance = &rules;
	Platform::CreateSolidBrushHandler = [](unsigned color) -> void * {
		++Brushes;
		BrushColor = color;
		return nullptr;
	};
	TestCreate();
	TestBar();
	TestPaint();
	TestMessages();
	TestMouseMove();
	TestClicks();
	TestFixes();
	Platform::CreateSolidBrushHandler = nullptr;
	if (W25wOd::Failures != 0) {
		std::printf("%d failures\n", W25wOd::Failures);
		return 1;
	}
	std::printf("w26c11_combodrop_test: all passed (Fixes %s)\n", Fixes::Enabled ? "on" : "off");
	return 0;
}
