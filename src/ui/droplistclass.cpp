#include "ui/droplistclass.h"

#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "graphics/shpstruct.h"
#include "pending/seams_lower.h"
#include "platform/wcsicmp.h"
#include "runtime/fixes.h"

namespace {

// The shape's frame size.
// FIX DropListNoShape: the executable reads it without a check, so a
// missing arrow shape reads through null (a fault); this answers 0.
int Shape_Width(SHPStruct const * shape)
{
	if constexpr (Fixes::Enabled) {
		if (shape == nullptr) {
			return 0;
		}
	}
	return shape->Width; // +0x02
}

int Shape_Height(SHPStruct const * shape)
{
	if constexpr (Fixes::Enabled) {
		if (shape == nullptr) {
			return 0;
		}
	}
	return shape->Height; // +0x04
}

// wcsncpy (0x7CA422, ledger/library.tsv): up to `count` characters, the
// rest of the `count` padded with zeros; no terminator when the source is
// as long.
// FIX DropListNullText: the executable copies from a null source too (an
// empty list's current item, or a null text added), a fault; this copies
// it as empty.
void Wide_Copy_N(WideChar * dest, WideChar const * source, int count)
{
	int i = 0;
	if (!Fixes::Enabled || source != nullptr) {
		for (; i < count && source[i] != 0; ++i) {
			dest[i] = source[i];
		}
	}
	for (; i < count; ++i) {
		dest[i] = 0;
	}
}

} // namespace

// gamemd 0x4B4E10 DropListClass::DropListClass(unsigned int, wchar_t*, int, TextPrintType, int, int, int, int, SHPStruct*, SHPStruct*)
DropListClass::DropListClass(unsigned id, WideChar * text, int maxLength, unsigned textFlags, int x, int y, int width,
	int height, SHPStruct * upShape, SHPStruct * downShape)
	: EditClass(id, text, maxLength, textFlags, x, y, width, 0x12,
		static_cast<unsigned>(EditFlag::Alpha) | static_cast<unsigned>(EditFlag::Digit)
			| static_cast<unsigned>(EditFlag::Other)) // 0x4C2FC0
	, bool_48(false)
	, SomeHeight(height)
	, SomeButton(0, downShape, x + width, y, 0, 0, false) // 0x69DD30
	, List(0, x, Shape_Height(downShape) + y, Shape_Width(downShape) + width, height, textFlags, upShape,
		downShape) // 0x557230
{
	Height = Drawing::GetFont()->LineHeight + 1; // 0x4A60D0, +0x1C
	List.MakePeer(this);       // slot 33
	SomeButton.MakePeer(this); // slot 33
}

// gamemd 0x4B53E0 DropListClass::DropListClass(DropListClass&) (?)
DropListClass::DropListClass(DropListClass & other)
	: EditClass(other)                 // 0x48E570, then +0x2C to +0x44
	, bool_48(other.bool_48)           // +0x48
	, SomeHeight(other.SomeHeight)     // +0x4C
	, SomeButton(other.SomeButton)     // +0x50: 0x48E570, then +0x2C to +0x5C
	, List(other.List)                 // +0xB0: 0x557380
{
	List.MakePeer(this);       // slot 33
	SomeButton.MakePeer(this); // slot 33
}

// gamemd 0x4B55F0 DropListClass::~DropListClass() (deleting)
DropListClass::~DropListClass()
{
	// ~ListClass (0x557600) on List, ~ShapeButtonClass (0x69DDC0) on the
	// button, then ~EditClass (0x4C30B0): the member and base chain.
}

// gamemd 0x4B4F20 DropListClass::Add(LinkClass &)
LinkClass * DropListClass::Add(LinkClass & other)
{
	SomeButton.Add(other);         // slot 3
	return LinkClass::Add(other);  // 0x5566A0
}

// gamemd 0x4B4F40 DropListClass::AddTail(LinkClass &)
LinkClass * DropListClass::AddTail(LinkClass & other)
{
	SomeButton.AddTail(other);        // slot 4
	return LinkClass::AddTail(other); // 0x556700
}

// gamemd 0x4B4F60 DropListClass::AddHead(LinkClass &)
LinkClass * DropListClass::AddHead(LinkClass & other)
{
	SomeButton.AddHead(other);        // slot 5
	return LinkClass::AddHead(other); // 0x5566D0
}

// gamemd 0x4B4EE0 DropListClass::Zap()
void DropListClass::Zap()
{
	if (bool_48) {
		List.Remove(); // slot 9
		bool_48 = false;
	}
	List.Zap();       // slot 8
	SomeButton.Zap(); // slot 8
	LinkClass::Zap(); // 0x5565F0
}

// gamemd 0x4B4F80 DropListClass::Remove()
LinkClass * DropListClass::Remove()
{
	if (bool_48) {
		List.Remove(); // slot 9
		bool_48 = false;
	}
	SomeButton.Remove();          // slot 9
	return GadgetClass::Remove(); // 0x4E1480
}

// gamemd 0x4B50C0 DropListClass::PeerToPeer(unsigned int, unsigned int *, GadgetClass *)
void DropListClass::PeerToPeer(unsigned flags, unsigned * key, GadgetClass * sendTo)
{
	if (sendTo == &SomeButton && (flags & static_cast<unsigned>(GadgetFlag::LeftRelease)) != 0) {
		if (bool_48) {
			List.Remove(); // slot 9
			bool_48 = false;
			*key = ID | 0x8000;
		} else {
			// Expand in line.
			List.X = X;              // +0xBC
			List.Y = Y + 0x12;       // +0xC0
			List.Height = SomeHeight; // +0xC8
			List.Width = Width;      // +0xC4
			List.Add(*HeadOfList()); // slot 6; slot 3
			List.MarkRedraw();       // slot 18
			bool_48 = true;
		}
	}
	if (sendTo == &List) {
		Wide_Copy_N(Text, List.GetCurrentItem(), MaxLength); // slot 39; 0x7CA422
		MarkRedraw(); // slot 18
		*key = ID | 0x8000;
	}
}

// gamemd 0x4B50A0 DropListClass::KillFocus()
void DropListClass::KillFocus()
{
	if (bool_48) {
		List.Remove(); // slot 9
		bool_48 = false;
	}
}

// gamemd 0x4B54E0 DropListClass::SetPosition(int, int)
void DropListClass::SetPosition(int x, int y)
{
	GadgetClass::SetPosition(x, y); // 0x4E1A20
	List.SetPosition(x, Shape_Height(SomeButton.ShapeData) + y); // +0xA8; slot 25
	SomeButton.SetPosition(Width + x, y);                        // slot 25
}

// gamemd 0x4B4FB0 DropListClass::AddItem(wchar_t const *)
int DropListClass::AddItem(WideChar const * text)
{
	Wide_Copy_N(Text, text, MaxLength); // 0x7CA422
	MarkRedraw();                       // slot 18
	return List.AddItem(text);          // slot 34
}

// gamemd 0x4B4FF0 DropListClass::CurrentItem()
WideChar const * DropListClass::CurrentItem()
{
	return List.GetCurrentItem(); // slot 39
}

// gamemd 0x4B5010 DropListClass::CurrentIndex()
int DropListClass::CurrentIndex()
{
	return List.GetCurrentIndex(); // slot 38
}

// gamemd 0x4B5530 DropListClass::SetSelectedItem(wchar_t const *)
void DropListClass::SetSelectedItem(WideChar const * text)
{
	if (text == nullptr) {
		return;
	}
	for (int index = 0; index < GetCount(); ++index) { // slot 44
		if (Platform_Wcsicmp(text, List.GetItem(index)) == 0) { // slot 40; _wcsicmp, 0x7DD0F8
			SetSelectedIndex(index); // slot 43
			return;
		}
	}
}

// gamemd 0x4B5030 DropListClass::SetSelectedIndex(int)
void DropListClass::SetSelectedIndex(int index)
{
	if (static_cast<unsigned>(index) < static_cast<unsigned>(List.GetCount())) { // slot 37
		List.SetSelectedIndex(index); // slot 46
		// wcscpy (0x7CA489): unbounded, as in the original; the caller's
		// buffer must hold every line.
		WideChar const * const line = List.GetItem(CurrentIndex()); // slot 41; slot 40
		int i = 0;
		for (; line[i] != 0; ++i) {
			Text[i] = line[i];
		}
		Text[i] = 0;
		return;
	}
	Text[0] = 0;
}

// gamemd 0x4B55B0 DropListClass::GetCount()
int DropListClass::GetCount()
{
	return List.GetCount(); // slot 37
}

// gamemd 0x4B55D0 DropListClass::GetItem(int)
WideChar const * DropListClass::GetItem(int index)
{
	return List.GetItem(index); // slot 40
}

// gamemd 0x4B5190 DropListClass::Expand() (?)
void DropListClass::Expand()
{
	if (bool_48) {
		return;
	}
	List.X = X;
	List.Width = Width;
	List.Y = Y + 0x12;
	List.Height = SomeHeight;
	List.Add(*HeadOfList()); // slot 6; slot 3
	List.MarkRedraw();       // slot 18
	bool_48 = true;
}

// gamemd 0x4B5210 DropListClass::operator=(DropListClass const&) (?)
DropListClass & DropListClass::operator=(DropListClass & other)
{
	if (this == &other) {
		return *this;
	}
	// The box: EditClass's assignment in line.
	LinkClass::operator=(other); // 0x556600
	X = other.X;                     // +0x0C
	Y = other.Y;                     // +0x10
	Width = other.Width;             // +0x14
	Height = other.Height;           // +0x18
	NeedsRedraw = other.NeedsRedraw; // +0x1C
	IsSticky = other.IsSticky;       // +0x1D
	Disabled = other.Disabled;       // +0x1E
	Flags = other.Flags;             // +0x20
	ID = other.ID;                   // +0x24
	SendTo = other.SendTo;           // +0x28
	TextFlags = other.TextFlags;     // +0x2C
	EditFlags = other.EditFlags;     // +0x30
	Text = other.Text;               // +0x34  the buffer is shared
	MaxLength = other.MaxLength;     // +0x38
	Length = other.Length;           // +0x3C
	Color = other.Color;             // +0x40
	IsReadOnly = other.IsReadOnly;   // +0x44
	// The list: ListClass's assignment in line.
	List.GadgetClass::operator=(other.List); // 0x4B5780
	List.ID = other.List.ID;                 // +0xD4
	List.SendTo = other.List.SendTo;         // +0xD8
	List.TextFlags = other.List.TextFlags;   // +0xDC
	List.Tabs = other.List.Tabs;             // +0xE0
	List.List = other.List.List;             // 0x4B5830 (VectorClass<unsigned short const *>::operator=), then Count and CapacityIncrement
	List.LineHeight = other.List.LineHeight; // +0xFC
	List.LineCount = other.List.LineCount;   // +0x100
	List.IsScrollActive = other.List.IsScrollActive; // +0x104
	List.UpButton = other.List.UpButton;     // 0x4B5630
	List.DownButton = other.List.DownButton; // 0x4B5630
	List.Scroller = other.List.Scroller; // 0x4B56E0
	List.SelectedIndex = other.List.SelectedIndex;     // +0x21C
	List.CurrentTopIndex = other.List.CurrentTopIndex; // +0x220
	bool_48 = other.bool_48;       // +0x48
	SomeHeight = other.SomeHeight; // +0x4C
	// The button: GadgetClass's assignment (0x4B5780), then the fields
	// from +0x24 on in line. Modelling: ShapeButtonClass's assignment
	// (0x4B5630) is LinkClass's and every one of those fields.
	SomeButton = other.SomeButton;
	List.MakePeer(this);       // slot 33
	SomeButton.MakePeer(this); // slot 33
	return *this;
}

// gamemd 0x4B51F0 DropListClass::Collapse() (?)
void DropListClass::Collapse()
{
	if (bool_48) {
		List.Remove(); // slot 9
		bool_48 = false;
	}
}
