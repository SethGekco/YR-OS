// The list gadgets (wave 14a, dialog pass): SliderClass, ListClass,
// CheckListClass, GaugeClass's copy and the tabbed text printers.
// VERIFIES 0x5581A0 (GaugeClass copy)
// VERIFIES 0x6B1B20 (SliderClass::SliderClass)
// VERIFIES 0x6B1D00 (SliderClass::~SliderClass)
// VERIFIES 0x558180 (SliderClass deleting destructor)
// VERIFIES 0x6B1EE0 (SliderClass::RecalculateThumb)
// VERIFIES 0x6B1D40 (SliderClass::SetMaximum)
// VERIFIES 0x6B1E50 (SliderClass::SetValue)
// VERIFIES 0x558120 (SliderClass::GetThumbPixel)
// VERIFIES 0x6B2070 (SliderClass::DrawThumb)
// VERIFIES 0x6B20F0 (SliderClass::Draw)
// VERIFIES 0x6B2160 (SliderClass::PeerToPeer)
// VERIFIES 0x6B1F50 (SliderClass::Action)
// VERIFIES 0x6B1DC0 (SliderClass::SetThumbSize)
// VERIFIES 0x6B2000 (SliderClass::Bump)
// VERIFIES 0x6B2040 (SliderClass::Step)
// VERIFIES 0x557230 (ListClass::ListClass)
// VERIFIES 0x557600 (ListClass::~ListClass)
// VERIFIES 0x558060 (ListClass deleting destructor)
// VERIFIES 0x557E10 (ListClass::Add)
// VERIFIES 0x557EB0 (ListClass::AddTail)
// VERIFIES 0x557E60 (ListClass::AddHead)
// VERIFIES 0x557F00 (ListClass::Remove)
// VERIFIES 0x557FD0 (ListClass::MarkRedraw)
// VERIFIES 0x557B10 (ListClass::PeerToPeer)
// VERIFIES 0x557570 (ListClass::SetPosition)
// VERIFIES 0x557920 (ListClass::Draw)
// VERIFIES 0x557830 (ListClass::Action)
// VERIFIES 0x5576A0 (ListClass::AddItem)
// VERIFIES 0x557BE0 (ListClass::EnableScrollBar)
// VERIFIES 0x557A20 (ListClass::Bump)
// VERIFIES 0x4886B0 (ListClass::GetCount)
// VERIFIES 0x557B00 (ListClass::GetCurrentIndex)
// VERIFIES 0x557AE0 (ListClass::GetCurrentItem)
// VERIFIES 0x557AC0 (ListClass::GetItem)
// VERIFIES 0x557FB0 (ListClass::StepSelectedIndex)
// VERIFIES 0x557730 (ListClass::RemoveItemAt)
// VERIFIES 0x557800 (ListClass::RemoveItem)
// VERIFIES 0x557CB0 (ListClass::DisableScrollBar)
// VERIFIES 0x558010 (ListClass::SetSelectedItem)
// VERIFIES 0x557F40 (ListClass::SetSelectedIndex)
// VERIFIES 0x557D10 (ListClass::SetTabs)
// VERIFIES 0x557B70 (ListClass::SetViewIndex)
// VERIFIES 0x557A70 (ListClass::Step)
// VERIFIES 0x557D20 (ListClass::DrawEntry)
// VERIFIES 0x488280 (CheckListClass::CheckListClass)
// VERIFIES 0x4882D0 (CheckListClass::~CheckListClass)
// VERIFIES 0x4886E0 (CheckListClass deleting destructor)
// VERIFIES 0x4884A0 (CheckListClass::Action)
// VERIFIES 0x488310 (CheckListClass::AddItem)
// VERIFIES 0x488350 (CheckListClass::GetCurrentItem)
// VERIFIES 0x488360 (CheckListClass::GetItem)
// VERIFIES 0x4886C0 (CheckListClass::RemoveItemAt)
// VERIFIES 0x488380 (CheckListClass::RemoveItem)
// VERIFIES 0x4883F0 (CheckListClass::SetSelectedItem)
// VERIFIES 0x4886D0 (CheckListClass::SetSelectedIndex)
// VERIFIES 0x488520 (CheckListClass::DrawEntry)
// VERIFIES 0x4A6360 (Simple_Tabbed_Text_Print_Wide)
// VERIFIES 0x4A6500 (Tabbed_Text_Print_Wide)
//
// Expected values by hand from the disassembly. The thumb sizes that
// depend on the game's rounding (1/3 and 2/3 of 30 truncate to 9 and 19
// where nearest rounding gives 10 and 20) were worked from the doubles:
// 1/3 is 0.333...3148 and 30 times it lies between 9.9999999999999982
// and 10. The text colour of Tabbed_Text_Print_Wide is computed with the
// verified HsvColor::ToRgb and Drawing::RGB_To_Int.
#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "lighting/lightconvertclass.h"
#include "runtime/color.h"
#include "runtime/fixes.h"
#include "ui/checklistclass.h"
#include "ui/gaugeclass.h"
#include "ui/listclass.h"
#include "ui/sliderclass.h"
#include "ui/tabbedtextprint.h"
#include "ui/wwmouseclass.h"
#include "w15a_ownedfont.h"

#include <cstdio>
#include <cstring>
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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

// The draw calls of DSurface::Temp, in order: 'F' fill, 'L' line, 'R'
// rectangle, 'P' pixel.
struct Call
{
	char Kind;
	RectangleStruct Where;
	unsigned Color;
};

// DSurface::Temp: 64 by 48 words for the font, and the calls recorded.
class Canvas : public Surface
{
public:
	static constexpr int W = 64;
	static constexpr int H = 48;
	Canvas() : Surface(W, H) { Clear(); }
	void Clear()
	{
		for (unsigned short & pixel : Pixels) {
			pixel = 0;
		}
		Calls.clear();
	}
	void * Lock(int, int) override { return Pixels; }
	bool Unlock() override { return true; }
	int GetPitch() const override { return W * 2; }
	int GetBytesPerPixel() const override { return 2; }
	int GetWidth() const override { return W; }
	int GetHeight() const override { return H; }
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Calls.push_back(Call{'F', rect, color});
		return true;
	}
	bool DrawLine(Point2D const * start, Point2D const * end, unsigned color) override
	{
		Calls.push_back(Call{'L', {start->X, start->Y, end->X, end->Y}, color});
		return true;
	}
	bool DrawRect(RectangleStruct const * rect, unsigned color) override
	{
		Calls.push_back(Call{'R', *rect, color});
		return true;
	}
	bool SetPixel(Point2D const * point, unsigned color) override
	{
		Calls.push_back(Call{'P', {point->X, point->Y, 0, 0}, color});
		return true;
	}
	unsigned short At(int x, int y) const { return Pixels[y * W + x]; }
	int Count() const
	{
		int n = 0;
		for (unsigned short pixel : Pixels) {
			n += pixel != 0;
		}
		return n;
	}
	unsigned short Pixels[W * H];
	std::vector<Call> Calls;
};

// The pixels of the gadget scheme's shades in its LightConvert's table
// (entry i is 0x200 + i): shades +0x31C 1, +0x320 2, +0x324 3, +0x328 4,
// +0x32C 5. Draw_Box fills with +0x320's; style 0 draws its bottom and
// right edges in +0x328's, style 1 in +0x31C's; style 4 is a rectangle
// in +0x32C's.
constexpr unsigned BoxFill = 0x202;
constexpr unsigned Style0Edge = 0x204;
constexpr unsigned Style1Edge = 0x201;
constexpr unsigned Style4Edge = 0x205;
// PALETTE_PAL's table: entry i is 0x100 + i; the selected line's bar is
// entry 1 (the scheme's +0x31C).
constexpr unsigned BarColor = 0x101;

Canvas * canvas = nullptr;

// The boxes Draw_Box drew: (style, rect) read back from the calls.
struct Box
{
	int Style;
	RectangleStruct Where;
};

std::vector<Box> Boxes()
{
	std::vector<Box> out;
	std::vector<Call> const & calls = canvas->Calls;
	for (size_t i = 0; i < calls.size(); ++i) {
		if (calls[i].Kind != 'F' || calls[i].Color != BoxFill || i + 1 >= calls.size()) {
			continue;
		}
		Call const & next = calls[i + 1];
		if (next.Kind == 'R' && next.Color == Style4Edge) {
			out.push_back(Box{4, calls[i].Where});
		} else if (next.Kind == 'L') {
			out.push_back(Box{next.Color == Style0Edge ? 0 : next.Color == Style1Edge ? 1 : -1, calls[i].Where});
		}
	}
	return out;
}

bool BoxIs(std::vector<Box> const & boxes, size_t i, int style, RectangleStruct where)
{
	return i < boxes.size() && boxes[i].Style == style && Same(boxes[i].Where, where);
}

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void func_20(RectangleStruct rect) override
	{
		++Hides;
		Hidden = rect;
	}
	void CallFunc10() override { ++Shows; }
	int GetX() const override { return X; }
	int GetY() const override { return Y; }
	int Hides = 0;
	int Shows = 0;
	RectangleStruct Hidden = {};
	int X = 0;
	int Y = 0;
};

Mouse * mouse = nullptr;

// The font: 'A' 5 wide (#.#.# / .#.#. / #####), 'B' 3 wide (### / #.# /
// ###), character 3 (the check mark) 2 wide (## / ## / ##), the space 2
// wide and blank; line height 4.
std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[4 * 4] = {
	5, 0xA8, 0x50, 0xF8,
	3, 0xE0, 0xA0, 0xE0,
	2, 0xC0, 0xC0, 0xC0,
	2, 0x00, 0x00, 0x00,
};
BitFont::InternalData fontData{};

void MakeFont(BitFont & font)
{
	fontData.SymbolDataSize = 4;
	fontData.FontHeight = 3;
	fontData.SymbolTable = symbols.data();
	fontData.Bitmaps = bitmaps;
	symbols[u'A'] = 1;
	symbols[u'B'] = 2;
	symbols[3] = 3;
	symbols[u' '] = 4;
	// Data of its own: the destructor frees it.
	W15aFont::Own(font, fontData, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
	font.Color = 0x1234;
}

// The tab stops the tests use.
unsigned const Stops[] = {8, 12, 1000};

void Reset()
{
	canvas->Clear();
	mouse->Hides = 0;
	mouse->Shows = 0;
}

// --- GaugeClass's copy and SliderClass ------------------------------------

void TestGaugeCopy()
{
	GaugeClass gauge(5, 10, 20, 102, 8);
	gauge.MaxValue = 40;
	gauge.CurrentValue = 7;
	gauge.ClickDiff = 3;
	gauge.IsColorized = false;
	ControlClass other(1, 0, 0, 1, 1, 0u, false);
	gauge.Add(other);
	GaugeClass copy(gauge);
	Check("gauge copy: the gauge", copy.MaxValue == 40 && copy.CurrentValue == 7 && copy.ClickDiff == 3
		&& !copy.IsColorized && copy.HasThumb && copy.IsHorizontal);
	Check("gauge copy: the control", copy.ID == 5 && copy.X == 10 && copy.Y == 20 && copy.Width == 102
		&& copy.Height == 8 && copy.Flags == 7 && copy.IsSticky);
	Check("gauge copy: unlinked", copy.Next == nullptr && copy.Prev == nullptr);
}

void TestSlider()
{
	// A slider of its own: its buttons (no shapes here: 0 by 0).
	SliderClass own(9, 10, 20, 100, 8, false);
	Check("own slider: plus button", own.PlusGadget != nullptr && own.PlusGadget->X == 112
		&& own.PlusGadget->Y == 20 && own.PlusGadget->ID == 9 && own.PlusGadget->SendTo == &own
		&& own.PlusGadget->NeedsRedraw);
	Check("own slider: minus button", own.MinusGadget != nullptr && own.MinusGadget->X == 4
		&& own.MinusGadget->Y == 20 && own.MinusGadget->ID == 9 && own.MinusGadget->SendTo == &own);
	Check("own slider: the list is slider, minus, plus", own.Next == own.MinusGadget
		&& own.MinusGadget->Next == own.PlusGadget && own.PlusGadget->Next == nullptr);
	Check("own slider: the thumb", own.Thumb == 1 && own.ThumbSize == 4 && own.ThumbStart == 0);
	Check("own slider: the gauge", own.IsHorizontal && own.MaxValue == 255 && !own.IsColorized
		&& !own.BelongToList && own.HasThumb && own.ID == 9);

	// A list's slider, 6 by 30, vertical.
	SliderClass bar(3, 50, 5, 6, 30, true);
	Check("list slider: no buttons", bar.PlusGadget == nullptr && bar.MinusGadget == nullptr && bar.BelongToList
		&& !bar.IsHorizontal);
	Check("list slider: thumb of 1/255", bar.Thumb == 1 && bar.ThumbSize == 4 && bar.ThumbStart == 0);
	bar.NeedsRedraw = false;
	Check("set maximum 3", bar.SetMaximum(3) && bar.MaxValue == 3 && bar.NeedsRedraw);
	CheckIs("thumb size, 1/3 of 30 truncated", bar.ThumbSize, 9);
	Check("same maximum", !bar.SetMaximum(3));
	Check("set value 1", bar.SetValue(1) && bar.CurrentValue == 1);
	CheckIs("thumb start, 1/3 of 30", bar.ThumbStart, 9);
	Check("set value 5 cut to 2", bar.SetValue(5) && bar.CurrentValue == 2);
	CheckIs("thumb start, 2/3 of 30 truncated", bar.ThumbStart, 19);
	Check("set value -4", bar.SetValue(-4) && bar.CurrentValue == 0 && bar.ThumbStart == 0);
	Check("same value", !bar.SetValue(0));
	CheckIs("thumb pixel", bar.GetThumbPixel(), 9);
	bar.NeedsRedraw = false;
	bar.SetThumbSize(10);
	Check("thumb size cut to the maximum", bar.Thumb == 3 && bar.ThumbSize == 30 && bar.ThumbStart == 0
		&& bar.NeedsRedraw);
	bar.SetThumbSize(0);
	Check("thumb size at least 1", bar.Thumb == 1 && bar.ThumbSize == 9);
	Check("bump up", bar.Bump(false) && bar.CurrentValue == 1);
	Check("bump down", bar.Bump(true) && bar.CurrentValue == 0);
	Check("step up", bar.Step(false) && bar.CurrentValue == 1);
	Check("step down", bar.Step(true) && bar.CurrentValue == 0);
	Check("step below 0", !bar.Step(true) && bar.CurrentValue == 0);

	// Drawing.
	Reset();
	bar.NeedsRedraw = false;
	Check("list slider: nothing to draw", !bar.Draw(false) && canvas->Calls.empty());
	Check("list slider: drawn", bar.Draw(true));
	std::vector<Box> boxes = Boxes();
	Check("list slider: box and thumb", boxes.size() == 2 && BoxIs(boxes, 0, 0, {50, 5, 6, 30})
		&& BoxIs(boxes, 1, 1, {50, 5, 6, 9}));
	Check("list slider: the cursor is left alone", mouse->Hides == 0 && mouse->Shows == 0);
	Reset();
	Check("own slider: GaugeClass's draw", own.Draw(true));
	boxes = Boxes();
	Check("own slider: box and its thumb, not colourised", boxes.size() == 2 && BoxIs(boxes, 0, 0, {10, 20, 100, 8})
		&& BoxIs(boxes, 1, 1, {10, 20, 4, 8}) && canvas->Calls.size() == 2 * 7);
	Check("own slider: cursor hidden and shown", mouse->Hides == 1 && mouse->Shows == 1);
	bar.CurrentValue = 2;
	bar.RecalculateThumb();
	Reset();
	bar.DrawThumb();
	boxes = Boxes();
	Check("vertical thumb", boxes.size() == 1 && BoxIs(boxes, 0, 1, {50, 24, 6, 9}));
	bar.CurrentValue = 0;
	bar.RecalculateThumb();

	// The buttons.
	unsigned key = 77;
	own.PeerToPeer(4, &key, own.PlusGadget);
	Check("plus released: up one", own.CurrentValue == 1);
	own.PeerToPeer(1, &key, own.PlusGadget);
	Check("plus pressed: nothing", own.CurrentValue == 1);
	own.PeerToPeer(4, &key, own.MinusGadget);
	Check("minus released: down one", own.CurrentValue == 0 && key == 77);

	// Clicks on the list slider (Y 5, maximum 3, thumb 1 of 9 pixels).
	key = 77;
	Check("release: GaugeClass's", bar.Action(4, &key, KeyModifier::Shift) && key == 0x8003);
	bar.SetValue(1);
	mouse->Y = 14;
	key = 77;
	Check("press above the thumb", bar.Action(1, &key, KeyModifier::None) && key == 0 && bar.CurrentValue == 0);
	mouse->Y = 16;
	key = 77;
	Check("press below the thumb", bar.Action(1, &key, KeyModifier::None) && key == 0 && bar.CurrentValue == 1);
	mouse->Y = 20;
	key = 77;
	Check("press on the thumb", bar.Action(1, &key, KeyModifier::None) && key == 0 && bar.CurrentValue == 1
		&& bar.ClickDiff == 4 && GadgetClass::StuckOn == &bar);
	GadgetClass::StuckOn = nullptr;

	// Deleting a slider deletes its buttons (they leave the list).
	SliderClass * const doomed = new SliderClass(2, 0, 0, 40, 4, false);
	ControlClass anchor(1, 0, 0, 1, 1, 0u, false);
	anchor.Add(*doomed->PlusGadget);
	Check("before deleting: slider, minus, plus, anchor", anchor.Prev == doomed->PlusGadget);
	delete doomed;
	Check("after deleting: the anchor alone", anchor.Prev == nullptr && anchor.Next == nullptr);
}

// --- ListClass ---------------------------------------------------------------

SHPStruct upShape{0, 8, 6, 1};
SHPStruct downShape{0, 10, 5, 1};

WideChar const t0[] = u"t0";
WideChar const t1[] = u"t1";
WideChar const t2[] = u"t2";
WideChar const t3[] = u"t3";
WideChar const t4[] = u"t4";
WideChar const t5[] = u"t5";
WideChar const t6[] = u"t6";
WideChar const t7[] = u"t7";
WideChar const t8[] = u"t8";
WideChar const t9[] = u"t9";
WideChar const t10[] = u"t10";
WideChar const t11[] = u"t11";
WideChar const * const texts[] = {t0, t1, t2, t3, t4, t5, t6, t7, t8, t9, t10, t11};

struct EntryCall
{
	int Index, X, Y, Width;
	bool Selected;
};

// A list that records its entries instead of printing them.
struct RecordingList : ListClass
{
	using ListClass::ListClass;
	void DrawEntry(int index, int x, int y, int width, bool selected) override
	{
		Entries.push_back(EntryCall{index, x, y, width, selected});
	}
	std::vector<EntryCall> Entries;
};

void TestListBasics()
{
	RecordingList list(7, 20, 30, 100, 31, 0x10, &upShape, &downShape);
	Check("list: the control", list.ID == 7 && list.X == 20 && list.Y == 30 && list.Width == 100 && list.Height == 31
		&& list.Flags == 0x105 && !list.IsSticky);
	Check("list: up button", list.UpButton.X == 112 && list.UpButton.Y == 30 && list.UpButton.Width == 8
		&& list.UpButton.Height == 6 && list.UpButton.ID == 0);
	Check("list: down button", list.DownButton.X == 110 && list.DownButton.Y == 56 && list.DownButton.Width == 10);
	Check("list: slider", list.Scroller.X == 110 && list.Scroller.Y == 36 && list.Scroller.Width == 10
		&& list.Scroller.Height == 20 && list.Scroller.BelongToList && !list.Scroller.IsHorizontal
		&& list.Scroller.ThumbSize == 4);
	Check("list: lines", list.TextFlags == 0x10 && list.LineHeight == 3 && list.LineCount == 10 && list.List.Count == 0
		&& !list.IsScrollActive && list.SelectedIndex == 0 && list.CurrentTopIndex == 0 && list.Tabs == nullptr);
	Check("list: alone", list.Next == nullptr && list.UpButton.Next == nullptr);

	// Lines.
	for (int i = 0; i < 10; ++i) {
		CheckIs("add item answers its index", list.AddItem(texts[i]), i);
	}
	Check("ten lines fit", !list.IsScrollActive && list.Width == 100);
	list.NeedsRedraw = false;
	CheckIs("the eleventh", list.AddItem(texts[10]), 10);
	Check("the scroll bar", list.IsScrollActive && list.Width == 90 && list.NeedsRedraw);
	Check("scroll bar peers", list.UpButton.SendTo == &list && list.DownButton.SendTo == &list
		&& list.Scroller.SendTo == &list);
	Check("scroll bar links: list, slider, down, up", list.Next == &list.Scroller
		&& list.Scroller.Next == &list.DownButton && list.DownButton.Next == &list.UpButton);
	Check("slider set", list.Scroller.MaxValue == 11 && list.Scroller.Thumb == 10 && list.Scroller.ThumbSize == 18
		&& list.Scroller.CurrentValue == 0);
	CheckIs("the twelfth", list.AddItem(texts[11]), 11);
	Check("slider maximum 12", list.Scroller.MaxValue == 12 && list.Scroller.ThumbSize == 16);
	CheckIs("a null item is not added", list.AddItem(nullptr), 11);
	CheckIs("count", list.GetCount(), 12);
	Check("get item", list.GetItem(3) == t3 && list.GetItem(50) == t11);
	if constexpr (Fixes::Enabled) {
		// The executable reads before the items.
		Check("get item: negative (fix)", list.GetItem(-1) == nullptr);
	}
	Check("current item", list.GetCurrentItem() == t0 && list.GetCurrentIndex() == 0);
	Check("enable again", !list.EnableScrollBar());

	// Selection and view.
	list.SetSelectedIndex(11);
	Check("select the last: brought into view", list.SelectedIndex == 11 && list.CurrentTopIndex == 2
		&& list.Scroller.CurrentValue == 2 && list.Scroller.ThumbStart == 3);
	list.SetSelectedIndex(1);
	Check("select above the view", list.SelectedIndex == 1 && list.CurrentTopIndex == 1 && list.Scroller.CurrentValue == 1);
	list.SetSelectedIndex(12);
	Check("select past the end: line 0, view kept", list.SelectedIndex == 0 && list.CurrentTopIndex == 1);
	list.SetSelectedIndex(4);
	list.SetSelectedIndex(-1);
	Check("select -1: line 0", list.SelectedIndex == 0);
	CheckIs("step the selection answers the old one", list.StepSelectedIndex(3), 0);
	CheckIs("stepped", list.SelectedIndex, 3);
	list.SetSelectedItem(u"T5");
	CheckIs("select by text ignoring case", list.SelectedIndex, 5);
	list.SetSelectedItem(u"none");
	list.SetSelectedItem(nullptr);
	CheckIs("select a missing text", list.SelectedIndex, 5);
	Check("view to -3", list.SetViewIndex(-3) && list.CurrentTopIndex == 0 && list.Scroller.CurrentValue == 0);
	Check("view unchanged", !list.SetViewIndex(0));
	Check("view to 99", list.SetViewIndex(99) && list.CurrentTopIndex == 2);
	list.Step(false);
	CheckIs("step past the end", list.CurrentTopIndex, 2);
	list.Step(true);
	CheckIs("step up", list.CurrentTopIndex, 1);
	list.Bump(true);
	CheckIs("bump up (by one)", list.CurrentTopIndex, 0);
	list.Bump(true);
	CheckIs("bump at the top", list.CurrentTopIndex, 0);
	list.Bump(false);
	CheckIs("bump down", list.CurrentTopIndex, 1);

	// The scroll bar's messages.
	unsigned key = 77;
	list.SetViewIndex(2);
	list.PeerToPeer(4, &key, &list.UpButton);
	CheckIs("up released", list.CurrentTopIndex, 1);
	list.PeerToPeer(4, &key, &list.DownButton);
	CheckIs("down released", list.CurrentTopIndex, 2);
	list.PeerToPeer(1, &key, &list.UpButton);
	CheckIs("up pressed: nothing", list.CurrentTopIndex, 2);
	list.Scroller.CurrentValue = 0;
	list.PeerToPeer(0, &key, &list.Scroller);
	CheckIs("the slider moves the view", list.CurrentTopIndex, 0);

	// Redraw marks.
	list.NeedsRedraw = list.UpButton.NeedsRedraw = list.DownButton.NeedsRedraw = list.Scroller.NeedsRedraw = false;
	list.MarkRedraw();
	Check("redraw marks the scroll bar", list.NeedsRedraw && list.UpButton.NeedsRedraw && list.DownButton.NeedsRedraw
		&& list.Scroller.NeedsRedraw);

	// Position: the scroll bar only.
	list.SetPosition(200, 300);
	Check("position: up", list.UpButton.X == 282 && list.UpButton.Y == 300);
	Check("position: down", list.DownButton.X == 280 && list.DownButton.Y == 326);
	Check("position: slider", list.Scroller.X == 280 && list.Scroller.Y == 306 && list.Scroller.Height == 20
		&& list.Scroller.Width == 10);
	Check("position: the list stays", list.X == 20 && list.Y == 30);
	list.SetPosition(20, 30);

	// Drawing: the lines in view.
	Reset();
	list.NeedsRedraw = false;
	Check("draw: not needed", !list.Draw(false) && canvas->Calls.empty() && mouse->Hides == 0);
	list.SetViewIndex(1);
	list.SetSelectedIndex(4);
	list.Entries.clear();
	Check("draw", list.Draw(true));
	std::vector<Box> const boxes = Boxes();
	Check("draw: cursor", mouse->Hides == 1 && mouse->Shows == 1 && Same(mouse->Hidden, {20, 30, 90, 31}));
	Check("draw: box of style 4", boxes.size() == 1 && BoxIs(boxes, 0, 4, {20, 30, 90, 31}));
	Check("draw: ten lines", list.Entries.size() == 10);
	Check("draw: the first in view", !list.Entries.empty() && list.Entries[0].Index == 1 && list.Entries[0].X == 21
		&& list.Entries[0].Y == 31 && list.Entries[0].Width == 88 && !list.Entries[0].Selected);
	Check("draw: the selected one", list.Entries.size() > 3 && list.Entries[3].Index == 4 && list.Entries[3].Y == 40
		&& list.Entries[3].Selected);

	// Mouse and keys.
	key = 77;
	Check("release swallowed", list.Action(4, &key, KeyModifier::None) && key == 0);
	key = 0x26;
	Check("up arrow", list.Action(0x100, &key, KeyModifier::None) && list.SelectedIndex == 3 && key == 0x8007);
	key = 0x28;
	Check("down arrow", list.Action(0x100, &key, KeyModifier::None) && list.SelectedIndex == 4 && key == 0x8007);
	key = 0x41;
	Check("other key: passed on without the keyboard bit", !list.Action(0x100, &key, KeyModifier::None) && key == 0x41
		&& list.SelectedIndex == 4);
	list.SetViewIndex(0);
	mouse->Y = 40;
	key = 77;
	Check("press selects", list.Action(1, &key, KeyModifier::None) && list.SelectedIndex == 3 && key == 0x8007);
	mouse->Y = 200;
	list.Action(1, &key, KeyModifier::None);
	CheckIs("press below the lines: the last", list.SelectedIndex, 11);
	mouse->Y = 25;
	list.Action(1, &key, KeyModifier::None);
	CheckIs("press above: a negative line (quirk kept)", list.SelectedIndex, -2);
	if constexpr (Fixes::Enabled) {
		// The executable reads before the items.
		CheckIs("no current item for it (fix)", list.GetCurrentItem() == nullptr, 1);
	}
	list.SetViewIndex(2);
	mouse->Y = 22;
	list.Action(1, &key, KeyModifier::None);
	CheckIs("press giving -1: line 0", list.SelectedIndex, 0);
	list.SetViewIndex(0);

	// Tabs.
	list.SetTabs(Stops);
	Check("tabs", list.Tabs == Stops);

	// Removing.
	list.RemoveItemAt(20);
	CheckIs("remove out of range", list.GetCount(), 12);
	list.SetSelectedIndex(5);
	list.RemoveItemAt(0);
	Check("remove the first", list.GetCount() == 11 && list.GetItem(0) == t1 && list.IsScrollActive
		&& list.Scroller.MaxValue == 11 && list.SelectedIndex == 5);
	list.RemoveItem(t3);
	Check("remove by pointer: the bar goes", list.GetCount() == 10 && list.GetItem(2) == t4 && !list.IsScrollActive
		&& list.Width == 100 && list.Next == nullptr && list.Scroller.Next == nullptr && list.Scroller.Prev == nullptr);
	list.RemoveItem(u"t4"); // another pointer
	list.RemoveItem(nullptr);
	CheckIs("remove a pointer not in the list", list.GetCount(), 10);
	Check("disable again", !list.DisableScrollBar());
	list.SetSelectedIndex(9);
	list.RemoveItemAt(9);
	CheckIs("the selection follows the end", list.SelectedIndex, 8);
	list.CurrentTopIndex = 8;
	list.RemoveItemAt(0);
	CheckIs("the top line follows the end", list.CurrentTopIndex, 7);
	list.CurrentTopIndex = 0;
	list.SelectedIndex = 0;
	list.RemoveItemAt(0);
	Check("the selection does not go below 0", list.SelectedIndex == 0 && list.GetCount() == 7);
}

void TestListLinks()
{
	ListClass list(1, 0, 0, 60, 31, 0, &upShape, &downShape);
	for (WideChar const * text : texts) {
		list.AddItem(text);
	}
	ControlClass anchor(2, 0, 0, 1, 1, 0u, false);
	// Quirk kept: LinkClass::Add removes the list first through slot 9,
	// which is ListClass's Remove, so the scroll bar just put after the
	// anchor leaves again: anchor, list.
	LinkClass * head = list.Add(anchor);
	Check("add: anchor, list (the scroll bar unlinked)", head == &anchor && anchor.Next == &list && list.Next == nullptr
		&& list.UpButton.Prev == nullptr && list.UpButton.Next == nullptr && list.DownButton.Next == nullptr
		&& list.Scroller.Prev == nullptr && list.Scroller.Next == nullptr);
	list.Remove();
	Check("remove: the anchor alone", anchor.Next == nullptr && list.Next == nullptr && list.Prev == nullptr
		&& list.UpButton.Prev == nullptr);
	head = list.AddTail(anchor);
	Check("add at the tail: anchor, list, up, down, slider", head == &anchor && anchor.Next == &list
		&& list.Next == &list.UpButton && list.UpButton.Next == &list.DownButton
		&& list.DownButton.Next == &list.Scroller);
	list.Remove();
	head = list.AddHead(anchor);
	Check("add at the head: list, anchor (the same quirk)", head == &list && list.Next == &anchor
		&& anchor.Next == nullptr && list.UpButton.Next == nullptr && list.Scroller.Next == nullptr
		&& list.Scroller.Prev == nullptr);
	list.Remove();
	// Before the scroll bar is on (the usual order): AddItem links it after
	// the list wherever the list is.
	ListClass fresh(5, 0, 0, 60, 31, 0, &upShape, &downShape);
	fresh.Add(anchor);
	for (WideChar const * text : texts) {
		fresh.AddItem(text);
	}
	Check("scroll bar after adding: anchor, list, slider, down, up", anchor.Next == &fresh
		&& fresh.Next == &fresh.Scroller && fresh.Scroller.Next == &fresh.DownButton
		&& fresh.DownButton.Next == &fresh.UpButton && fresh.UpButton.Next == nullptr);
	fresh.Remove();
	Check("removed with its scroll bar", anchor.Next == nullptr && fresh.Scroller.Prev == nullptr);
	// The destructor takes the scroll bar away.
	{
		ListClass * const doomed = new ListClass(3, 0, 0, 60, 31, 0, &upShape, &downShape);
		for (WideChar const * text : texts) {
			doomed->AddItem(text);
		}
		ControlClass tail(4, 0, 0, 1, 1, 0u, false);
		tail.Add(*doomed);
		Check("before deleting: list, tail, slider", doomed->Next == &tail && tail.Next == &doomed->Scroller);
		delete doomed;
		Check("after deleting: the tail alone", tail.Next == nullptr && tail.Prev == nullptr);
	}
}

void TestDrawEntry(ColorScheme * gadgets)
{
	ListClass list(1, 0, 0, 60, 31, 0x10, &upShape, &downShape);
	WideChar const tabbed[] = u"A\tB";
	list.AddItem(tabbed);
	list.AddItem(u"AAA");
	list.SetTabs(Stops);
	ColorStruct rgb;
	HsvColor const hsv{gadgets->BaseColor.R, gadgets->BaseColor.G, gadgets->BaseColor.B};
	hsv.ToRgb(&rgb);
	unsigned short const color = static_cast<unsigned short>(Drawing::RGB_To_Int(rgb.R, rgb.G, rgb.B));
	Check("the text colour is not 0", color != 0);

	Reset();
	list.DrawEntry(0, 2, 3, 40, false);
	Check("entry: no bar", canvas->Calls.empty());
	Check("entry: A at 2", canvas->At(2, 3) == color && canvas->At(4, 3) == color && canvas->At(3, 3) == 0);
	Check("entry: B at the stop 8", canvas->At(10, 3) == color && canvas->At(11, 3) == color && canvas->At(12, 3) == color);
	CheckIs("entry: A and B", canvas->Count(), 10 + 8);

	Reset();
	list.DrawEntry(1, 2, 3, 12, true);
	Check("selected entry: the bar", canvas->Calls.size() == 1 && canvas->Calls[0].Kind == 'F'
		&& canvas->Calls[0].Color == BarColor && Same(canvas->Calls[0].Where, {2, 3, 12, 3}));
	CheckIs("selected entry: cut to two A within 12", canvas->Count(), 20);
}

// --- CheckListClass ----------------------------------------------------------

void TestCheckList()
{
	CheckListClass check(4, 0, 0, 60, 31, 0, &upShape, &downShape);
	Check("check list: read-write", !check.IsReadOnly && check.LineCount == 10);
	WideChar const one[] = u"one";
	WideChar const two[] = u"Two";
	WideChar const three[] = u"three";
	CheckIs("add one", check.AddItem(one), 0);
	check.AddItem(two);
	check.AddItem(three);
	Check("items are the texts", check.GetItem(0) == one && check.GetItem(2) == three && check.GetItem(9) == three
		&& check.GetCurrentItem() == one);
	auto * const entry1 = reinterpret_cast<CheckListClass::Entry *>(const_cast<WideChar *>(check.ListClass::GetItem(1)));
	Check("entries unchecked", entry1 != nullptr && entry1->Text == two && !entry1->Checked);

	// A press selects line 1 and flips its mark.
	unsigned key = 0;
	mouse->Y = 4;
	check.NeedsRedraw = false;
	Check("press", check.Action(1, &key, KeyModifier::None) && check.SelectedIndex == 1 && key == 0x8004);
	Check("press: checked", entry1->Checked && check.NeedsRedraw);
	check.Action(1, &key, KeyModifier::None);
	Check("press again: unchecked", !entry1->Checked);
	key = 0;
	check.Action(4, &key, KeyModifier::None);
	Check("release: no flip", !entry1->Checked);
	check.IsReadOnly = true;
	key = 5;
	Check("read-only: nothing", !check.Action(1, &key, KeyModifier::None) && !entry1->Checked && key == 5);
	check.IsReadOnly = false;

	check.SetSelectedItem(u"THREE");
	CheckIs("select by text", check.SelectedIndex, 2);
	check.SetSelectedIndex(0);
	CheckIs("select by index", check.SelectedIndex, 0);
	check.RemoveItem(u"two");
	Check("remove by text", check.GetCount() == 2 && check.GetItem(1) == three);
	auto * const first = reinterpret_cast<CheckListClass::Entry *>(const_cast<WideChar *>(check.ListClass::GetItem(0)));
	check.RemoveItemAt(0);
	Check("remove by index (the entry is kept)", check.GetCount() == 1 && first->Text == one);
	delete first;

	// Drawing: the mark, a space, the text.
	check.AddItem(u"A");
	auto * const mark = reinterpret_cast<CheckListClass::Entry *>(const_cast<WideChar *>(check.ListClass::GetItem(1)));
	Reset();
	check.DrawEntry(1, 1, 2, 40, false);
	Check("unchecked: no mark", canvas->At(1, 2) == 0 && canvas->Count() == 10);
	mark->Checked = true;
	Reset();
	check.DrawEntry(1, 1, 2, 40, true);
	Check("checked: the mark", canvas->At(1, 2) != 0 && canvas->At(2, 2) != 0 && canvas->Count() == 10 + 6);
	Check("checked and selected: the bar", canvas->Calls.size() == 1 && canvas->Calls[0].Color == BarColor
		&& Same(canvas->Calls[0].Where, {1, 2, 40, 3}));
	Reset();
	check.DrawEntry(2, 1, 2, 40, true);
	Check("past the count: nothing", canvas->Calls.empty() && canvas->Count() == 0);
	// The destructor deletes the two remaining entries.
}

// --- the tabbed printers -------------------------------------------------------

void TestTabbedPrint(ColorScheme * gadgets)
{
	RectangleStruct const clip{0, 0, Canvas::W, Canvas::H};
	Point2D const position{2, 3};
	Point2D result{-1, -1};

	Reset();
	Point2D * answer = Simple_Tabbed_Text_Print_Wide(&result, u"A\tB", canvas, &clip, &position, 0x0F0F, 0, 0, 40, Stops);
	Check("tabbed: answers the result", answer == &result);
	Check("tabbed: the last piece's start", result.X == 10 && result.Y == 3);
	Check("tabbed: drawn", canvas->At(2, 3) == 0x0F0F && canvas->At(10, 3) == 0x0F0F && canvas->Count() == 18);

	Reset();
	Simple_Tabbed_Text_Print_Wide(&result, u"A\tB", canvas, &clip, &position, 0x0F0F, 0, 0, 40, nullptr);
	Check("no stops: the next column at 50 * 5 + 50, past the width", result.X == 2 && canvas->Count() == 10);
	Reset();
	Simple_Tabbed_Text_Print_Wide(&result, u"A\tB", canvas, &clip, &position, 0x0F0F, 0, 0, 400, nullptr);
	Check("no stops: B at 300", result.X == 302 && canvas->Count() == 10);

	Reset();
	Simple_Tabbed_Text_Print_Wide(&result, u"A\tB\tA", canvas, &clip, &position, 0x0F0F, 0, 0, 40, Stops);
	Check("the stops walk on: A at 0, B at 8, A at 12", result.X == 14 && canvas->At(14, 3) == 0x0F0F
		&& canvas->Count() == 28);

	Reset();
	Simple_Tabbed_Text_Print_Wide(&result, u"AAA", canvas, &clip, &position, 0x0F0F, 0, 0, 12, Stops);
	Check("cut at the width: two A", result.X == 2 && canvas->Count() == 20);
	Reset();
	Simple_Tabbed_Text_Print_Wide(&result, u"AAA\tB", canvas, &clip, &position, 0x0F0F, 0, 0, 12, Stops);
	Check("cut: nothing after it", canvas->Count() == 20);
	Reset();
	Simple_Tabbed_Text_Print_Wide(&result, u"A", canvas, &clip, &position, 0x0F0F, 0, 0, 0, Stops);
	Check("width 0: nothing", result.X == 2 && result.Y == 3 && canvas->Count() == 0);
	Reset();
	Simple_Tabbed_Text_Print_Wide(&result, nullptr, canvas, &clip, &position, 0x0F0F, 0, 0, 40, Stops);
	Check("no text: the position", result.X == 2 && result.Y == 3 && canvas->Count() == 0);
	Reset();
	Simple_Tabbed_Text_Print_Wide(&result, u"\tB", canvas, &clip, &position, 0x0F0F, 0, 0, 40, Stops);
	Check("an empty first piece: B at 8", result.X == 10 && canvas->Count() == 8);

	ColorStruct rgb;
	HsvColor const hsv{gadgets->BaseColor.R, gadgets->BaseColor.G, gadgets->BaseColor.B};
	hsv.ToRgb(&rgb);
	unsigned short const color = static_cast<unsigned short>(Drawing::RGB_To_Int(rgb.R, rgb.G, rgb.B));
	Reset();
	answer = Tabbed_Text_Print_Wide(&result, u"B\tA", canvas, &clip, &position, gadgets, 0, 0, 40, Stops);
	Check("scheme colour: answer", answer == &result && result.X == 10 && result.Y == 3);
	Check("scheme colour: drawn in it", canvas->At(2, 3) == color && canvas->At(10, 3) == color && canvas->Count() == 18);
}

} // namespace

int main()
{
	Canvas surface;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &surface;
	canvas = &surface;
	Mouse pointer;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &pointer;
	mouse = &pointer;
	BitFont font;
	MakeFont(font);
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;

	// PALETTE_PAL: entry i is 0x100 + i.
	static unsigned short words[16];
	for (int i = 0; i < 16; ++i) {
		words[i] = static_cast<unsigned short>(0x100 + i);
	}
	BytePalette palette = {};
	ConvertClass * const convert = new ConvertClass(palette, palette, &surface, 1, true);
	void * const savedData = convert->PaletteData;
	int const savedBytes = convert->BytesPerPixel;
	convert->PaletteData = words;
	convert->BytesPerPixel = 2;
	ConvertClass * const savedPal = ShapeButtonClass::PalettePal;
	ShapeButtonClass::PalettePal = convert;

	ColorScheme * const scheme = new ColorScheme();
	// Named, as every scheme of the game is (the executable hands each
	// listed name to _stricmp), and not the gadgets' "Grey".
	scheme->ID = strdup("Plain");
	ColorScheme * const gadgets = ColorScheme::Array.Items[GadgetClass::GetColorScheme()];
	gadgets->BaseColor = ColorStruct{0, 0, 255};
	static unsigned short boxWords[16];
	for (int i = 0; i < 16; ++i) {
		boxWords[i] = static_cast<unsigned short>(0x200 + i);
	}
	gadgets->unknown_31C = 1;
	gadgets->unknown_320 = 2;
	gadgets->unknown_324 = 3;
	gadgets->unknown_328 = 4;
	gadgets->unknown_32C = 5;
	LightConvertClass * const boxConvert
		= new LightConvertClass(&palette, &palette, &surface, 1000, 1000, 1000, false, nullptr, 1);
	void * const savedBoxData = boxConvert->PaletteData;
	int const savedBoxBytes = boxConvert->BytesPerPixel;
	boxConvert->PaletteData = boxWords;
	boxConvert->BytesPerPixel = 2;
	LightConvertClass * const savedLight = gadgets->LightConvert;
	gadgets->LightConvert = boxConvert;

	TestGaugeCopy();
	TestSlider();
	TestListBasics();
	TestListLinks();
	TestDrawEntry(gadgets);
	TestCheckList();
	TestTabbedPrint(gadgets);

	boxConvert->PaletteData = savedBoxData;
	boxConvert->BytesPerPixel = savedBoxBytes;
	gadgets->LightConvert = savedLight;
	delete boxConvert;
	delete scheme;
	ShapeButtonClass::PalettePal = savedPal;
	convert->PaletteData = savedData;
	convert->BytesPerPixel = savedBytes;
	delete convert;
	BitFont::Instance = savedFont;
	WWMouseClass::Instance = savedMouse;
	DSurface::Temp = savedTemp;
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w14d_listclass_test: all passed\n");
	return 0;
}
