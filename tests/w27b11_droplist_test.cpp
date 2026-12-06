// DropListClass's copy and assignment (wave 27b, batch 11); nothing calls
// either. Expected values by hand from the disassembly:
// - The copy constructor (0x4B53E0): ControlClass's copy (0x48E570, on
//   GadgetClass's 0x4E1340, which nulls Next and Prev: the copy is in no
//   chain) and the edit fields +0x2C .. +0x44 (the text pointer shared);
//   +0x48 and +0x4C; the button: ControlClass's copy, then +0x2C .. +0x5C;
//   the list: ListClass's copy (0x557380: in no chain either, its items
//   copied into storage of its own, its two buttons and slider made its
//   peers); then the list (slot 33) and the button (slot 33) made peers of
//   the new box.
// - operator= (0x4B5210): nothing for itself (answers itself). Else
//   LinkClass::operator= (0x556600: out of its chain, in after the given
//   box), the gadget and edit fields +0x0C .. +0x44; the list's
//   GadgetClass::operator= (0x4B5780, the same relinking), +0x24 .. +0x30,
//   the item vector's assignment (0x4B5830, then Count and the increment),
//   +0x4C .. +0x54, the two buttons' assignment (0x4B5630) and the slider's
//   (0x4B56E0), each relinked after the given one and taking its peer (the
//   given list's, not re-peered: a quirk), +0x16C and +0x170; then +0x48
//   and +0x4C; the button's GadgetClass::operator= and +0x24 .. +0x5C; then
//   the list (slot 33) and the button (slot 33) made this box's peers;
//   answers this box.
// VERIFIES 0x4B53E0
// VERIFIES 0x4B5210
#include "bitfont/bitfont.h"
#include "graphics/shpstruct.h"
#include "ui/droplistclass.h"

#include <cstdint>
#include <cstdio>
#include <string>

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
unsigned const tabs[2] = {12, 40};

// Every field of `box` that the copy and the assignment take, made
// distinct.
void Mark(DropListClass & box, int base)
{
	box.X = base + 1;
	box.Y = base + 2;
	box.Width = base + 3;
	box.Height = base + 4;
	box.NeedsRedraw = true;
	box.IsSticky = true;
	box.Disabled = true;
	box.Flags = static_cast<unsigned>(base + 5);
	box.ID = static_cast<unsigned>(base + 6);
	box.TextFlags = static_cast<unsigned>(base + 7);
	box.EditFlags = static_cast<unsigned>(base + 8);
	box.MaxLength = base + 9;
	box.Length = base + 10;
	box.Color = base + 11;
	box.IsReadOnly = base + 12;
	box.bool_48 = true;
	box.SomeHeight = base + 13;
	ShapeButtonClass & button = box.SomeButton;
	button.X = base + 20;
	button.Y = base + 21;
	button.Width = base + 22;
	button.Height = base + 23;
	button.Flags = static_cast<unsigned>(base + 24);
	button.ID = static_cast<unsigned>(base + 25);
	button.IsPressed = true;
	button.IsOn = true;
	button.ToggleType = base + 26;
	button.IsToFlash = true;
	button.FlashDelay = base + 27;
	button.FlashCounter = base + 28;
	button.UseFlash = true;
	button.DrawPosition = Point2D{base + 29, base + 30};
	button.UseSidebarSurface = true;
	button.Drawer = reinterpret_cast<ConvertClass *>(static_cast<std::uintptr_t>(0x1000 + base)); // compared only
	button.IsDrawn = true;
	button.IsAlpha = true;
	ListClass & list = box.List;
	list.X = base + 40;
	list.Y = base + 41;
	list.ID = static_cast<unsigned>(base + 42);
	list.TextFlags = static_cast<unsigned>(base + 43);
	list.Tabs = tabs;
	list.LineHeight = base + 44;
	list.LineCount = base + 45;
	list.SelectedIndex = 1;
	list.CurrentTopIndex = 2;
	list.UpButton.FlashDelay = base + 46;
	list.DownButton.FlashDelay = base + 47;
	list.Scroller.MaxValue = base + 48;
	list.Scroller.CurrentValue = base + 49;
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

// Every field but the links and the peers.
bool SameBox(DropListClass const & a, DropListClass const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height && a.NeedsRedraw == b.NeedsRedraw
		&& a.IsSticky == b.IsSticky && a.Disabled == b.Disabled && a.Flags == b.Flags && a.ID == b.ID
		&& a.TextFlags == b.TextFlags && a.EditFlags == b.EditFlags && a.Text == b.Text && a.MaxLength == b.MaxLength
		&& a.Length == b.Length && a.Color == b.Color && a.IsReadOnly == b.IsReadOnly && a.bool_48 == b.bool_48
		&& a.SomeHeight == b.SomeHeight && SameButton(a.SomeButton, b.SomeButton);
}

bool SameList(ListClass const & a, ListClass const & b)
{
	bool same = a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height && a.ID == b.ID
		&& a.TextFlags == b.TextFlags && a.Tabs == b.Tabs && a.LineHeight == b.LineHeight
		&& a.LineCount == b.LineCount && a.IsScrollActive == b.IsScrollActive && a.SelectedIndex == b.SelectedIndex
		&& a.CurrentTopIndex == b.CurrentTopIndex && a.List.Count == b.List.Count
		&& a.List.Capacity == b.List.Capacity && a.List.CapacityIncrement == b.List.CapacityIncrement
		&& a.UpButton.FlashDelay == b.UpButton.FlashDelay && a.DownButton.FlashDelay == b.DownButton.FlashDelay
		&& a.Scroller.MaxValue == b.Scroller.MaxValue && a.Scroller.CurrentValue == b.Scroller.CurrentValue;
	for (int i = 0; same && i < a.List.Count; ++i) {
		same = a.List.Items[i] == b.List.Items[i];
	}
	return same;
}

void TestCopy()
{
	WideChar text[16] = u"Q";
	DropListClass a(9, text, 12, 0x105, 20, 30, 50, 40, &upShape, &downShape);
	a.AddItem(alpha);
	a.AddItem(bravo);
	a.AddItem(charlie);
	Mark(a, 100);

	DropListClass c(a);
	Check("copy: every field", SameBox(a, c));
	Check("copy: the list's fields and items", SameList(a.List, c.List));
	Check("copy: the items in storage of its own", c.List.List.Items != a.List.List.Items);
	Check("copy: in no chain, the original's untouched", a.Next == nullptr && c.Prev == nullptr && c.Next == nullptr);
	Check("copy: the button in no chain", a.SomeButton.Next == nullptr && c.SomeButton.Prev == nullptr
		&& c.SomeButton.Next == nullptr);
	Check("copy: the list in no chain", a.List.Next == nullptr && c.List.Prev == nullptr && c.List.Next == nullptr);
	Check("copy: the list and the button are the copy's", c.List.SendTo == &c && c.SomeButton.SendTo == &c
		&& a.List.SendTo == &a && a.SomeButton.SendTo == &a);
	Check("copy: the list's buttons and slider are its list's", c.List.UpButton.SendTo == &c.List
		&& c.List.DownButton.SendTo == &c.List && c.List.Scroller.SendTo == &c.List);
}

void TestAssign()
{
	WideChar textA[16] = u"Q";
	WideChar textB[16] = u"R";
	DropListClass a(9, textA, 12, 0x105, 20, 30, 50, 40, &upShape, &downShape);
	a.AddItem(alpha);
	a.AddItem(bravo);
	Mark(a, 100);
	DropListClass b(3, textB, 6, 0, 1, 2, 30, 20, &downShape, &upShape);
	b.AddItem(charlie);
	Mark(b, 500);
	DropListClass other(4, textB, 6, 0, 1, 2, 30, 20, &downShape, &upShape);
	// b sits in a chain of its own after `other`; `a` has one after it.
	DropListClass after(5, textB, 6, 0, 1, 2, 30, 20, &downShape, &upShape);
	other.Next = &b;
	b.Prev = &other;
	a.Next = &after;
	after.Prev = &a;

	// The given list's buttons and slider with their list as peer (as
	// EnableScrollBar makes them; the list here has no scroll bar).
	a.List.UpButton.MakePeer(&a.List);
	a.List.DownButton.MakePeer(&a.List);
	a.List.Scroller.MakePeer(&a.List);
	b.List.UpButton.MakePeer(&b.List);
	b.List.DownButton.MakePeer(&b.List);
	b.List.Scroller.MakePeer(&b.List);
	DropListClass & answer = (b = a);
	Check("assign: answers the box", &answer == &b);
	Check("assign: every field", SameBox(a, b));
	Check("assign: the list's fields and items", SameList(a.List, b.List));
	Check("assign: the items in storage of its own", b.List.List.Items != a.List.List.Items);
	Check("assign: out of its old chain", other.Next == nullptr);
	Check("assign: in after the given box", a.Next == &b && b.Prev == &a && b.Next == &after && after.Prev == &b);
	Check("assign: the button and the list relinked", a.SomeButton.Next == &b.SomeButton
		&& a.List.Next == &b.List && a.List.UpButton.Next == &b.List.UpButton
		&& a.List.Scroller.Next == &b.List.Scroller);
	Check("assign: the list and the button are this box's", b.List.SendTo == &b && b.SomeButton.SendTo == &b);
	Check("assign: quirk, the list's buttons and slider keep the given list as peer",
		b.List.UpButton.SendTo == &a.List && b.List.DownButton.SendTo == &a.List
		&& b.List.Scroller.SendTo == &a.List);

	// Itself: nothing.
	b.X = 777;
	DropListClass & self = (b = b);
	Check("assign: itself, answered and untouched", &self == &b && b.X == 777 && a.Next == &b && b.Next == &after);
	// Before the boxes die, the peers set back to their own lists.
	b.List.UpButton.SendTo = &b.List;
	b.List.DownButton.SendTo = &b.List;
	b.List.Scroller.SendTo = &b.List;
}

} // namespace

int main()
{
	BitFont font;
	font.LineHeight = 4;
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	TestCopy();
	TestAssign();
	BitFont::Instance = savedFont;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
