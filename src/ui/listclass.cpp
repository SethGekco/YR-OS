#include "ui/listclass.h"

#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "platform/wcsicmp.h"
#include "runtime/fixes.h"
#include "ui/tabbedtextprint.h"
#include "ui/wwmouseclass.h"

#include <new>

namespace {

// The pixel of palette entry `index` in FileSystem's PALETTE_PAL
// (0x87F6C4): a byte of its table at 1 byte a pixel, else a word.
unsigned PalettePixel(int index)
{
	ConvertClass const * const convert = ShapeButtonClass::PalettePal;
	if (convert->BytesPerPixel == 1) { // +0x04
		return static_cast<unsigned char const *>(convert->PaletteData)[index]; // +0x174
	}
	return static_cast<unsigned short const *>(convert->PaletteData)[index];
}

int Wider(int a, int b)
{
	return a > b ? a : b;
}

} // namespace

// gamemd 0x557230 ListClass::ListClass(unsigned int, int, int, int, int, TextPrintType, SHPStruct*, SHPStruct*)
ListClass::ListClass(unsigned id, int x, int y, int width, int height, unsigned flags, SHPStruct * upShape,
	SHPStruct * downShape)
	: ControlClass(id, x, y, width, height, 0x105u, false) // 0x48E520
	, UpButton(0, upShape, x + width, y, 0, 0, false)                // 0x69DD30
	, DownButton(0, downShape, x + width, y + height, 0, 0, false)
	, Scroller(0, x + width, y, 0, height, true)                     // 0x6B1B20
{
	// The vector is built in line (no storage, initialized, growth 10).
	DownButton.X -= DownButton.Width;
	UpButton.X -= UpButton.Width;
	DownButton.Y -= DownButton.Height;
	int const wider = Wider(UpButton.Width, DownButton.Width);
	Scroller.X -= wider;
	Scroller.Y = Y + UpButton.Height;
	Scroller.Height -= UpButton.Height + DownButton.Height;
	Scroller.Width = wider;
	TextFlags = flags;
	IsScrollActive = false;
	Tabs = nullptr;
	SelectedIndex = 0;
	CurrentTopIndex = 0;
	LineHeight = Drawing::GetFont()->LineHeight - 1; // 0x4A60D0, +0x1C
	if constexpr (Fixes::Enabled) {
		// FIX ListLineHeightZero: a font one pixel high gives a line height
		// of 0, which the executable divides by (here and in Action); this
		// puts no line in view (and takes the top line for a press).
		LineCount = LineHeight != 0 ? (height - 1) / LineHeight : 0;
	} else {
		LineCount = (height - 1) / LineHeight;
	}
}

// gamemd 0x557600 ListClass::~ListClass() (?)
// gamemd 0x558060 ListClass::~ListClass() (deleting)
ListClass::~ListClass()
{
	// DisableScrollBar in line (its redraw through the vtable).
	if (IsScrollActive) {
		Width += Scroller.Width;
		IsScrollActive = false;
		Scroller.Remove();   // slot 9
		UpButton.Remove();
		DownButton.Remove();
		MarkRedraw();        // slot 18
	}
	// Then ~SliderClass (0x6B1D00), the two ~ShapeButtonClass (0x69DDC0),
	// the vector's destructor in line and ~GadgetClass (0x4E1390).
}

// gamemd 0x557E10 ListClass::Add(LinkClass&) (?)
LinkClass * ListClass::Add(LinkClass & other)
{
	// Quirk kept: LinkClass::Add first removes this list through slot 9
	// (ListClass::Remove), which unlinks the scroll bar just added; with
	// the bar on, the result is the list alone after `other`.
	if (IsScrollActive) {
		Scroller.Add(other); // slot 3
		DownButton.Add(other);
		UpButton.Add(other);
	}
	return LinkClass::Add(other); // 0x5566A0
}

// gamemd 0x557EB0 ListClass::AddTail(LinkClass&) (?)
LinkClass * ListClass::AddTail(LinkClass & other)
{
	LinkClass::AddTail(other); // 0x556700
	if (IsScrollActive) {
		UpButton.AddTail(other); // slot 4
		DownButton.AddTail(other);
		Scroller.AddTail(other);
	}
	return HeadOfList(); // slot 6
}

// gamemd 0x557E60 ListClass::AddHead(LinkClass&) (?)
LinkClass * ListClass::AddHead(LinkClass & other)
{
	// Quirk kept: as in Add, LinkClass::AddHead's slot 9 removal unlinks
	// the scroll bar again.
	if (IsScrollActive) {
		Scroller.AddHead(other); // slot 5
		DownButton.AddHead(other);
		UpButton.AddHead(other);
	}
	return LinkClass::AddHead(other); // 0x5566D0
}

// gamemd 0x557F00 ListClass::Remove() (?)
LinkClass * ListClass::Remove()
{
	if (IsScrollActive) {
		Scroller.Remove(); // slot 9
		DownButton.Remove();
		UpButton.Remove();
	}
	return GadgetClass::Remove(); // 0x4E1480
}

// gamemd 0x557FD0 ListClass::MarkRedraw() (?)
void ListClass::MarkRedraw()
{
	if (IsScrollActive) {
		UpButton.MarkRedraw(); // slot 18
		DownButton.MarkRedraw();
		Scroller.MarkRedraw();
	}
	GadgetClass::MarkRedraw(); // 0x4E1960
}

// gamemd 0x557B10 ListClass::PeerToPeer(unsigned int, unsigned int *, GadgetClass *) (?)
void ListClass::PeerToPeer(unsigned flags, unsigned *, GadgetClass * sendTo)
{
	if ((flags & static_cast<unsigned>(GadgetFlag::LeftRelease)) != 0) {
		if (sendTo == &UpButton) {
			Step(true); // slot 49
		}
		if (sendTo == &DownButton) {
			Step(false);
		}
	}
	if (sendTo == &Scroller) {
		SetViewIndex(Scroller.GetValue()); // slots 48, 36
	}
}

// gamemd 0x557570 ListClass::SetPosition(int, int) (?)
void ListClass::SetPosition(int x, int y)
{
	int const upWidth = UpButton.Width;
	int const downWidth = DownButton.Width;
	UpButton.X = Width - upWidth + x;
	UpButton.Y = y;
	DownButton.X = Width - downWidth + x;
	int const belowUp = Height - DownButton.Height;
	DownButton.Y = y + belowUp;
	Scroller.X = Width - Wider(upWidth, downWidth) + x;
	Scroller.Y = y + UpButton.Height;
	Scroller.Height = belowUp - UpButton.Height;
	Scroller.Width = Wider(upWidth, downWidth);
}

// gamemd 0x557920 ListClass::Draw(bool) (?)
bool ListClass::Draw(bool forced)
{
	if (!GadgetClass::Draw(forced)) { // 0x4E1550
		return false;
	}
	WWMouseClass::Instance->func_20({X, Y, Width, Height}); // slot 8
	RectangleStruct const box = {X, Y, Width, Height};
	Draw_Box(&box, 4, true); // 0x4A5A50
	if (List.Count != 0) {
		for (int line = 0; line < LineCount; ++line) {
			int const index = CurrentTopIndex + line;
			if (index < List.Count) {
				DrawEntry(index, X + 1, LineHeight * line + 1 + Y, Width - 2, index == SelectedIndex); // slot 50
			}
		}
	}
	WWMouseClass::Instance->CallFunc10(); // slot 9
	return true;
}

// gamemd 0x557830 ListClass::Action(unsigned int, unsigned int *, KeyModifier) (?)
bool ListClass::Action(unsigned flags, unsigned * key, KeyModifier)
{
	unsigned const release = static_cast<unsigned>(GadgetFlag::LeftRelease);
	unsigned const keyboard = static_cast<unsigned>(GadgetFlag::Keyboard);
	if ((flags & release) != 0) {
		*key = 0;
		ControlClass::Action(flags & ~release, key, KeyModifier::None); // 0x48E5A0
		return true;
	}
	if ((flags & keyboard) != 0) {
		if (*key == 0x26) { // VK_UP
			StepSelectedIndex(-1); // slot 41
			*key = 0;
			return ControlClass::Action(flags, key, KeyModifier::None);
		}
		if (*key == 0x28) { // VK_DOWN
			StepSelectedIndex(1);
			*key = 0;
			return ControlClass::Action(flags, key, KeyModifier::None);
		}
		return ControlClass::Action(flags & ~keyboard, key, KeyModifier::None);
	}
	int const at = WWMouseClass::Instance->GetY(); // slot 12
	int line;
	if constexpr (Fixes::Enabled) {
		line = LineHeight != 0 ? (at - Y - 1) / LineHeight : 0; // FIX ListLineHeightZero (see the constructor)
	} else {
		line = (at - Y - 1) / LineHeight;
	}
	int selected = line + CurrentTopIndex;
	if (selected >= List.Count - 1) {
		selected = List.Count - 1;
	}
	SelectedIndex = selected;
	if (selected == -1) {
		SelectedIndex = 0;
	}
	return ControlClass::Action(flags, key, KeyModifier::None);
}

// gamemd 0x5576A0 ListClass::AddItem(const wchar_t*) (?)
int ListClass::AddItem(WideChar const * text)
{
	if (text != nullptr) {
		List.AddItem(text); // in line; nothing added when the vector may not grow
		MarkRedraw();       // slot 18
		if (List.Count > LineCount) {
			EnableScrollBar(); // slot 35
		}
		if (IsScrollActive) {
			Scroller.SetMaximum(List.Count); // slot 34
		}
	}
	return List.Count - 1;
}

// gamemd 0x557BE0 ListClass::EnableScrollBar() (?)
bool ListClass::EnableScrollBar()
{
	if (IsScrollActive) {
		return false;
	}
	IsScrollActive = true;
	MarkRedraw(); // slot 18
	Width -= Scroller.Width;
	UpButton.MakePeer(this); // slot 33
	DownButton.MakePeer(this);
	Scroller.MakePeer(this);
	UpButton.Add(*this); // slot 3
	DownButton.Add(*this);
	Scroller.Add(*this);
	UpButton.MarkRedraw(); // slot 18
	DownButton.MarkRedraw();
	Scroller.MarkRedraw();
	Scroller.SetMaximum(List.Count);     // slot 34
	Scroller.SetThumbSize(LineCount);    // slot 42
	Scroller.SetValue(CurrentTopIndex);  // slot 35
	return true;
}

// gamemd 0x557A20 ListClass::Bump(bool) (?)
void ListClass::Bump(bool up)
{
	// The slider's slot 44 (Step, by one), not its Bump.
	if (IsScrollActive && Scroller.Step(up)) {
		CurrentTopIndex = Scroller.GetValue(); // slot 36
		MarkRedraw();                          // slot 18
	}
}

// gamemd 0x4886B0 ListClass::GetCount() (?)
int ListClass::GetCount()
{
	return List.Count;
}

// gamemd 0x557B00 ListClass::GetCurrentIndex() (?)
int ListClass::GetCurrentIndex()
{
	return SelectedIndex;
}

// gamemd 0x557AE0 ListClass::GetCurrentItem() (?)
WideChar const * ListClass::GetCurrentItem()
{
	if (SelectedIndex >= List.Count) {
		return nullptr;
	}
	if constexpr (Fixes::Enabled) {
		// FIX ListCurrentItemNegative: the executable reads before the
		// items for a negative selection (a press above the first line;
		// garbage C++ cannot reproduce); this answers null.
		if (SelectedIndex < 0) {
			return nullptr;
		}
	}
	return List.Items[SelectedIndex];
}

// gamemd 0x557AC0 ListClass::GetItem(int) (?)
WideChar const * ListClass::GetItem(int index)
{
	if (List.Count == 0) {
		return nullptr;
	}
	if (index >= List.Count - 1) {
		index = List.Count - 1;
	}
	if constexpr (Fixes::Enabled) {
		// FIX ListItemNegative: the executable reads before the items for
		// a negative index (garbage C++ cannot reproduce); this answers
		// null.
		if (index < 0) {
			return nullptr;
		}
	}
	return List.Items[index];
}

// gamemd 0x557FB0 ListClass::StepSelectedIndex(int) (?)
int ListClass::StepSelectedIndex(int step)
{
	int const old = SelectedIndex;
	SetSelectedIndex(step + old); // slot 46
	return old;
}

// gamemd 0x557730 ListClass::RemoveItemAt(int) (?)
void ListClass::RemoveItemAt(int index)
{
	if (static_cast<unsigned>(index) >= static_cast<unsigned>(List.Count)) {
		return;
	}
	List.RemoveItem(index); // in line
	if (List.Count <= LineCount) {
		DisableScrollBar(); // slot 44
	}
	if (IsScrollActive) {
		Scroller.SetMaximum(List.Count); // slot 34
	}
	if (SelectedIndex >= List.Count) {
		--SelectedIndex;
		if (SelectedIndex < 0) {
			SelectedIndex = 0;
		}
	}
	if (CurrentTopIndex >= List.Count) {
		--CurrentTopIndex;
		if (CurrentTopIndex < 0) {
			CurrentTopIndex = 0;
		}
		if (IsScrollActive) {
			Scroller.Step(true); // slot 44
		}
	}
}

// gamemd 0x557800 ListClass::RemoveItem(const wchar_t*) (?)
void ListClass::RemoveItem(WideChar const * text)
{
	if (text != nullptr) {
		RemoveItemAt(List.FindItemIndex(text)); // the vector's slot 4, then slot 42
	}
}

// gamemd 0x557CB0 ListClass::DisableScrollBar() (?)
bool ListClass::DisableScrollBar()
{
	if (!IsScrollActive) {
		return false;
	}
	Width += Scroller.Width;
	IsScrollActive = false;
	Scroller.Remove(); // slot 9
	UpButton.Remove();
	DownButton.Remove();
	MarkRedraw(); // slot 18
	return true;
}

// gamemd 0x558010 ListClass::SetSelectedItem(const wchar_t*) (?)
void ListClass::SetSelectedItem(WideChar const * text)
{
	if (text == nullptr || List.Count <= 0) {
		return;
	}
	for (int index = 0; index < List.Count; ++index) {
		if (Platform_Wcsicmp(List.Items[index], text) == 0) { // _wcsicmp, 0x7DD0F8
			SetSelectedIndex(index); // slot 46
			return;
		}
	}
}

// gamemd 0x557F40 ListClass::SetSelectedIndex(int) (?)
void ListClass::SetSelectedIndex(int index)
{
	if (static_cast<unsigned>(index) >= static_cast<unsigned>(List.Count)) {
		SelectedIndex = 0;
		return;
	}
	SelectedIndex = index;
	MarkRedraw(); // slot 18
	if (SelectedIndex < CurrentTopIndex) {
		SetViewIndex(SelectedIndex); // slot 48
	}
	if (SelectedIndex >= CurrentTopIndex + LineCount) {
		SetViewIndex(SelectedIndex - LineCount + 1);
	}
}

// gamemd 0x557D10 ListClass::SetTabs(void*) (?)
void ListClass::SetTabs(unsigned const * tabs)
{
	Tabs = tabs;
}

// gamemd 0x557B70 ListClass::SetViewIndex(int) (?)
bool ListClass::SetViewIndex(int index)
{
	int last = List.Count - LineCount;
	if (last < 0) {
		last = 0;
	}
	if (index < 0) {
		index = 0;
	} else if (index > last) {
		index = last;
	}
	if (index == CurrentTopIndex) {
		return false;
	}
	CurrentTopIndex = index;
	MarkRedraw(); // slot 18
	if (IsScrollActive) {
		Scroller.SetValue(CurrentTopIndex); // slot 35
	}
	return true;
}

// gamemd 0x557A70 ListClass::Step(bool) (?)
void ListClass::Step(bool up)
{
	if (IsScrollActive && Scroller.Step(up)) { // slot 44
		CurrentTopIndex = Scroller.GetValue(); // slot 36
		MarkRedraw();                          // slot 18
	}
}

// gamemd 0x557D20 ListClass::DrawEntry(int, int, int, int, bool) (?)
void ListClass::DrawEntry(int index, int x, int y, int width, bool selected)
{
	unsigned style = TextFlags;
	int const scheme = GetColorScheme(); // 0x4E12D0
	if (selected) {
		style |= 0x2000;
		unsigned const color = PalettePixel(ColorScheme::Array.Items[scheme]->unknown_31C); // 0xB054D4
		RectangleStruct const bar = {x, y, width, LineHeight};
		DSurface::Temp->FillRect(bar, color); // slot 5
	} else if ((style & 0x4000) == 0) {
		style |= 0x1000;
	}
	Point2D const where = {x, y};
	RectangleStruct whole;
	Point2D printed;
	// The item is not checked against the count (the callers stay inside
	// it).
	Tabbed_Text_Print_Wide(&printed, List.Items[index], DSurface::Temp, DSurface::Temp->GetRect(&whole), &where,
		ColorScheme::Array.Items[scheme], 0, style, static_cast<unsigned>(width), Tabs); // 0x4A6500, slot 30
}

// gamemd 0x5DAC80 ListClass::Delete_All_Items() (?)
void ListClass::Delete_All_Items()
{
	while (GetCount() != 0) { // slot 37
		WideChar const * const text = GetItem(0); // slot 40
		RemoveItem(text);                         // slot 43
		::operator delete(const_cast<WideChar *>(text)); // 0x7C8B3D
	}
	MarkRedraw(); // slot 18
}

// gamemd 0x557380 ListClass::ListClass(ListClass &)
ListClass::ListClass(ListClass & other)
	: ControlClass(other),                 // 0x48E570
	  TextFlags(other.TextFlags),          // +0x2C
	  Tabs(other.Tabs),                    // +0x30
	  List(other.List),                    // +0x34: VectorClass(0, null), operator= (0x4B5830), Count, increment
	  LineHeight(other.LineHeight),        // +0x4C
	  LineCount(other.LineCount),          // +0x50
	  IsScrollActive(other.IsScrollActive), // +0x54
	  UpButton(other.UpButton),            // +0x58: ControlClass's copy, then ToggleClass's and ShapeButtonClass's fields
	  DownButton(other.DownButton),        // +0xB8
	  Scroller(other.Scroller),            // +0x118: GaugeClass's copy (0x5581A0), then SliderClass's fields
	  SelectedIndex(other.SelectedIndex),  // +0x16C
	  CurrentTopIndex(other.CurrentTopIndex) // +0x170
{
	UpButton.MakePeer(this); // slot 33
	DownButton.MakePeer(this);
	Scroller.MakePeer(this);
}
