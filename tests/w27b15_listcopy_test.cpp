// ListClass's copy constructor (0x557380). Expected values by hand from the
// disassembly: ControlClass's copy (0x48E570: the gadget's fields, ID and
// the peer; in no chain); +0x2C and +0x30; the item list built empty
// (0, null) and assigned from the other's (0x4B5830: storage of its own,
// the whole capacity's item pointers copied), then its Count (+0x10) and
// increment (+0x14); +0x4C, +0x50 and the byte +0x54; each button
// (+0x58, +0xB8): ControlClass's copy, then the bytes +0x2C, +0x2D, the
// word +0x30 (ToggleClass's) and +0x34 .. +0x5C (ShapeButtonClass's); the
// slider (+0x118): GaugeClass's copy (0x5581A0), then +0x3C .. +0x50;
// +0x16C and +0x170; then the up button, the down button and the slider
// each made the copy's peers (slot 33). The original list is not touched.
// VERIFIES 0x557380
#include "bitfont/bitfont.h"
#include "graphics/shpstruct.h"
#include "ui/listclass.h"

#include <cstdint>
#include <cstdio>
#include <initializer_list>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

SHPStruct upShape{0, 8, 6, 1};
SHPStruct downShape{0, 10, 5, 1};
WideChar const alpha[] = u"Alpha";
WideChar const bravo[] = u"Bravo";
WideChar const charlie[] = u"Charlie";
WideChar const spare[] = u"Spare";
unsigned const tabs[2] = {12, 40};

template<class T>
T * Fake(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

void MarkButton(ShapeButtonClass & button, int base)
{
	button.X = base + 1;
	button.Y = base + 2;
	button.Width = base + 3;
	button.Height = base + 4;
	button.NeedsRedraw = true;
	button.IsSticky = true;
	button.Disabled = true;
	button.Flags = static_cast<unsigned>(base + 5);
	button.ID = static_cast<unsigned>(base + 6);
	button.SendTo = Fake<GadgetClass>(0x9000 + base);
	button.IsPressed = true;
	button.IsOn = true;
	button.ToggleType = base + 7;
	button.IsToFlash = true;
	button.FlashDelay = base + 8;
	button.FlashCounter = base + 9;
	button.UseFlash = true;
	button.DrawPosition = Point2D{base + 10, base + 11};
	button.UseSidebarSurface = true;
	button.Drawer = Fake<ConvertClass>(0x1000 + base); // compared only
	button.IsDrawn = true;
	button.IsAlpha = true;
	button.IsShapeLoaded = true;
}

bool SameButton(ShapeButtonClass const & a, ShapeButtonClass const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height && a.NeedsRedraw == b.NeedsRedraw
		&& a.IsSticky == b.IsSticky && a.Disabled == b.Disabled && a.Flags == b.Flags && a.ID == b.ID
		&& a.IsPressed == b.IsPressed && a.IsOn == b.IsOn && a.ToggleType == b.ToggleType
		&& a.IsToFlash == b.IsToFlash && a.FlashDelay == b.FlashDelay && a.FlashCounter == b.FlashCounter
		&& a.UseFlash == b.UseFlash && a.DrawPosition.X == b.DrawPosition.X && a.DrawPosition.Y == b.DrawPosition.Y
		&& a.UseSidebarSurface == b.UseSidebarSurface && a.Drawer == b.Drawer && a.IsDrawn == b.IsDrawn
		&& a.IsAlpha == b.IsAlpha && a.ShapeData == b.ShapeData && a.IsShapeLoaded == b.IsShapeLoaded;
}

void TestCopy()
{
	ListClass a(77, 20, 30, 120, 60, 0x105, &upShape, &downShape);
	a.AddItem(alpha);
	a.AddItem(bravo);
	a.AddItem(charlie);
	// An item past the Count, within the capacity: the assignment copies the
	// whole capacity.
	a.List.Items[5] = spare;
	a.X = 21;
	a.Y = 31;
	a.Width = 121;
	a.Height = 61;
	a.NeedsRedraw = true;
	a.IsSticky = true;
	a.Disabled = true;
	a.Flags = 0x305;
	a.SendTo = Fake<GadgetClass>(0x4400);
	a.TextFlags = 0x4011;
	a.Tabs = tabs;
	a.List.CapacityIncrement = 7;
	a.LineHeight = 9;
	a.LineCount = 6;
	a.IsScrollActive = true;
	MarkButton(a.UpButton, 100);
	MarkButton(a.DownButton, 200);
	SliderClass & s = a.Scroller;
	s.X = 301;
	s.Y = 302;
	s.Width = 303;
	s.Height = 304;
	s.Flags = 305;
	s.ID = 306;
	s.SendTo = Fake<GadgetClass>(0x4500);
	s.IsColorized = true;
	s.HasThumb = true;
	s.IsHorizontal = true;
	s.MaxValue = 307;
	s.CurrentValue = 308;
	s.ClickDiff = 309;
	s.PlusGadget = Fake<ShapeButtonClass>(0x4600);
	s.MinusGadget = Fake<ShapeButtonClass>(0x4700);
	s.BelongToList = true;
	s.Thumb = 310;
	s.ThumbSize = 311;
	s.ThumbStart = 312;
	a.SelectedIndex = 2;
	a.CurrentTopIndex = 1;
	WideChar const ** const itemsBefore = a.List.Items;

	ListClass c(a);

	Check("the control: gadget fields", c.X == 21 && c.Y == 31 && c.Width == 121 && c.Height == 61 && c.NeedsRedraw
		&& c.IsSticky && c.Disabled && c.Flags == 0x305);
	Check("the control: ID and peer", c.ID == 77 && c.SendTo == Fake<GadgetClass>(0x4400));
	Check("in no chain", c.Next == nullptr && c.Prev == nullptr);
	Check("text flags and tabs", c.TextFlags == 0x4011 && c.Tabs == tabs);
	Check("the items: storage of its own", c.List.Items != nullptr && c.List.Items != a.List.Items
		&& c.List.IsAllocated && c.List.IsInitialized);
	Check("the items: capacity, count and increment", c.List.Capacity == a.List.Capacity && c.List.Count == 3
		&& c.List.CapacityIncrement == 7);
	bool shared = true;
	for (int i = 0; i < a.List.Capacity; ++i) {
		shared = shared && c.List.Items[i] == a.List.Items[i];
	}
	Check("the items: every pointer of the capacity copied, the texts shared", shared
		&& c.List.Items[0] == alpha && c.List.Items[2] == charlie && c.List.Items[5] == spare);
	Check("line height, count, scroll flag", c.LineHeight == 9 && c.LineCount == 6 && c.IsScrollActive);
	Check("the up button copied", SameButton(c.UpButton, a.UpButton) && c.UpButton.FlashDelay == 108);
	Check("the down button copied", SameButton(c.DownButton, a.DownButton) && c.DownButton.ToggleType == 207);
	Check("the buttons in no chain", c.UpButton.Next == nullptr && c.UpButton.Prev == nullptr
		&& c.DownButton.Next == nullptr && c.DownButton.Prev == nullptr);
	SliderClass const & t = c.Scroller;
	Check("the slider: gadget and gauge fields", t.X == 301 && t.Y == 302 && t.Width == 303 && t.Height == 304
		&& t.Flags == 305 && t.ID == 306 && t.IsColorized && t.HasThumb && t.IsHorizontal && t.MaxValue == 307
		&& t.CurrentValue == 308 && t.ClickDiff == 309);
	Check("the slider: its own fields", t.PlusGadget == Fake<ShapeButtonClass>(0x4600)
		&& t.MinusGadget == Fake<ShapeButtonClass>(0x4700) && t.BelongToList && t.Thumb == 310 && t.ThumbSize == 311
		&& t.ThumbStart == 312);
	Check("selection and top line", c.SelectedIndex == 2 && c.CurrentTopIndex == 1);
	Check("the buttons and the slider are the copy's", c.UpButton.SendTo == &c && c.DownButton.SendTo == &c
		&& c.Scroller.SendTo == &c);
	Check("the original untouched", a.List.Items == itemsBefore && a.UpButton.SendTo == Fake<GadgetClass>(0x9064)
		&& a.DownButton.SendTo == Fake<GadgetClass>(0x90C8) && a.Scroller.SendTo == Fake<GadgetClass>(0x4500)
		&& a.List.Count == 3);

	// An empty list copies as an empty one (Capacity 0: no storage).
	ListClass e(5, 0, 0, 40, 40, 0, &upShape, &downShape);
	ListClass f(e);
	Check("empty: no storage", f.List.Items == nullptr && f.List.Capacity == 0 && !f.List.IsAllocated
		&& f.List.Count == 0 && f.List.CapacityIncrement == 10);
	Check("empty: peers", f.UpButton.SendTo == &f && f.DownButton.SendTo == &f && f.Scroller.SendTo == &f);

	// The scroll bar is not shown on either and the sliders own no buttons:
	// the destructors take and free nothing (nor
	// the buttons, whose shapes are not their own).
	a.IsScrollActive = false;
	c.IsScrollActive = false;
	for (SliderClass * slider : {&a.Scroller, &c.Scroller}) {
		slider->PlusGadget = nullptr;
		slider->MinusGadget = nullptr;
	}
	for (ShapeButtonClass * button : {&a.UpButton, &a.DownButton, &c.UpButton, &c.DownButton}) {
		button->IsShapeLoaded = false; // the shapes are static
	}
}

} // namespace

int main()
{
	BitFont font;
	font.LineHeight = 4;
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	TestCopy();
	BitFont::Instance = savedFont;
	if (failures == 0) {
		std::printf("w27b15 list copy: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
