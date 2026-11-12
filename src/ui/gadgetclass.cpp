#include "ui/gadgetclass.h"

GadgetClass * GadgetClass::StuckOn = nullptr;
GadgetClass * GadgetClass::LastList = nullptr;
GadgetClass * GadgetClass::Focused = nullptr;

// gamemd 0x4E12F0 GadgetClass::GadgetClass(int, int, int, int, GadgetFlag, bool)
GadgetClass::GadgetClass(int x, int y, int width, int height, unsigned flags, bool sticky)
	: X(x)
	, Y(y)
	, Width(width)
	, Height(height)
	, NeedsRedraw(false)
	, IsSticky(sticky)
	, Disabled(false)
	, Flags(flags)
{
	// The LinkClass part (Next, Prev) is nulled by the original here; the
	// base constructor does it. A sticky gadget always answers the left
	// button's press and release.
	if (sticky) {
		Flags = flags | static_cast<unsigned>(GadgetFlag::LeftPress) | static_cast<unsigned>(GadgetFlag::LeftRelease);
	}
}

// gamemd 0x4E1570 GadgetClass::DrawAll(bool)
void GadgetClass::DrawAll(bool forced)
{
	for (GadgetClass * gadget = this; gadget != nullptr; gadget = static_cast<GadgetClass *>(gadget->GetNext())) {
		gadget->Draw(forced); // through the vtable
	}
}

// gamemd 0x4E14C0 GadgetClass::DeleteList()
void GadgetClass::DeleteList()
{
	// Walk to the head, then delete forward. Each gadget loses focus
	// first (vtable slot 21, KillFocus), and is deleted through its
	// virtual destructor.
	GadgetClass * gadget = this;
	while (gadget->GetPrev() != nullptr) {
		gadget = static_cast<GadgetClass *>(gadget->GetPrev());
	}
	while (gadget != nullptr) {
		gadget->KillFocus();
		GadgetClass * next = static_cast<GadgetClass *>(gadget->GetNext());
		delete gadget;
		gadget = next;
	}
}

// gamemd 0x4E1460 GadgetClass::Disable()
void GadgetClass::Disable()
{
	Disabled = true;
	NeedsRedraw = true;
	KillFocus(); // vtable slot 21
}

// gamemd 0x4E1450 GadgetClass::Enable()
void GadgetClass::Enable()
{
	Disabled = false;
	NeedsRedraw = true;
	KillFocus(); // vtable slot 21
}

// gamemd 0x4E1960 GadgetClass::MarkRedraw()
void GadgetClass::MarkRedraw()
{
	NeedsRedraw = true;
}

// gamemd 0x4E19A0 GadgetClass::SetFocus()
void GadgetClass::SetFocus()
{
	// The previous holder is redrawn and told to let go (slots 18 and 21,
	// through its vtable), even when it is this gadget.
	if (Focused != nullptr) {
		Focused->MarkRedraw();
		Focused->KillFocus();
	}
	Flags |= static_cast<unsigned>(GadgetFlag::Keyboard);
	Focused = this;
}

// gamemd 0x4E19D0 GadgetClass::KillFocus()
void GadgetClass::KillFocus()
{
	if (Focused == this) {
		Flags &= ~static_cast<unsigned>(GadgetFlag::Keyboard);
		Focused = nullptr;
	}
}

// gamemd 0x4E19F0 GadgetClass::IsFocused()
bool GadgetClass::IsFocused()
{
	return Focused == this;
}

// gamemd 0x4E1A20 GadgetClass::SetPosition(int, int)
void GadgetClass::SetPosition(int x, int y)
{
	X = x;
	Y = y;
}

// gamemd 0x4E1A40 GadgetClass::SetDimension(int, int)
void GadgetClass::SetDimension(int width, int height)
{
	Width = width;
	Height = height;
}

// gamemd 0x4E1550 GadgetClass::Draw(bool)
bool GadgetClass::Draw(bool forced)
{
	if (!forced && !NeedsRedraw) {
		return false;
	}
	NeedsRedraw = false;
	return true;
}

// gamemd 0x4E15A0 GadgetClass::ExtractGadgetAt(int, int)
GadgetClass * GadgetClass::ExtractGadgetAt(int x, int y)
{
	// Of the enabled gadgets containing the point, the one with the
	// smallest area wins (a tie goes to the later one). The search starts
	// from an area of 0x400 x 0x300, so a gadget larger than that is never
	// found.
	GadgetClass * found = nullptr;
	int bestWidth = 0x400;
	int bestHeight = 0x300;
	for (GadgetClass * gadget = this; gadget != nullptr; gadget = static_cast<GadgetClass *>(gadget->GetNext())) {
		if (gadget->Disabled) {
			continue;
		}
		int const width = gadget->Width;
		int const height = gadget->Height;
		if (gadget->X <= x && x < gadget->X + width && gadget->Y <= y && y < gadget->Y + height
			&& (height * width - bestHeight * bestWidth == 0 || height * width < bestHeight * bestWidth)) {
			found = gadget;
			bestWidth = width;
			bestHeight = height;
		}
	}
	return found;
}

// gamemd 0x4E1340 GadgetClass::GadgetClass(GadgetClass&)
GadgetClass::GadgetClass(GadgetClass & other)
	: LinkClass()
	, X(other.X)
	, Y(other.Y)
	, Width(other.Width)
	, Height(other.Height)
	, NeedsRedraw(other.NeedsRedraw)
	, IsSticky(other.IsSticky)
	, Disabled(other.Disabled)
	, Flags(other.Flags)
{
	// The original nulls Next and Prev itself (the LinkClass part) and
	// stores the LinkClass and then the GadgetClass vtable pointer.
}

// gamemd 0x4E1390 GadgetClass::~GadgetClass()
GadgetClass::~GadgetClass()
{
	// The vtable is reset to GadgetClass's first. The focus test is made
	// twice in the original; the second can never be true.
	if (this == Focused) {
		Flags &= ~static_cast<unsigned>(GadgetFlag::Keyboard);
		Focused = nullptr;
	}
	if (this == StuckOn) {
		StuckOn = nullptr;
	}
	if (this == LastList) {
		LastList = nullptr;
	}
	if (this == Focused) {
		Focused = nullptr;
	}
	// LinkClass::~LinkClass (0x5565A0) follows: the base destructor.
}

// gamemd 0x4E1480 GadgetClass::Remove()
LinkClass * GadgetClass::Remove()
{
	KillFocus(); // vtable slot 21
	return LinkClass::Remove();
}

// gamemd 0x4E1920 GadgetClass::ExtractGadget(unsigned int)
GadgetClass * GadgetClass::ExtractGadget(unsigned id)
{
	// GetNext (slot 1) and GetID (slot 17) through the vtable.
	if (id != 0) {
		for (GadgetClass * gadget = this; gadget != nullptr; gadget = static_cast<GadgetClass *>(gadget->GetNext())) {
			if (gadget->GetID() == id) {
				return gadget;
			}
		}
	}
	return nullptr;
}

// gamemd 0x488690 GadgetClass::MarkListToRedraw()
void GadgetClass::MarkListToRedraw()
{
	LastList = nullptr;
}

// gamemd 0x4AEBA0 GadgetClass::GetID()
unsigned GadgetClass::GetID()
{
	return 0;
}

// gamemd 0x48E650 GadgetClass::PeerToPeer(unsigned int, DWORD*, GadgetClass*)
void GadgetClass::PeerToPeer(unsigned, unsigned *, GadgetClass *)
{
}

// gamemd 0x4E1A00 GadgetClass::IsListToRedraw()
bool GadgetClass::IsListToRedraw()
{
	// Reads each gadget's flag directly, not through IsToRedraw.
	for (GadgetClass * gadget = this; gadget != nullptr; gadget = static_cast<GadgetClass *>(gadget->GetNext())) {
		if (gadget->NeedsRedraw) {
			return true;
		}
	}
	return false;
}

// gamemd 0x4886A0 GadgetClass::IsToRedraw()
bool GadgetClass::IsToRedraw()
{
	return NeedsRedraw;
}

// gamemd 0x4E1510 GadgetClass::OnMouseEnter()
void GadgetClass::OnMouseEnter()
{
}

// gamemd 0x4E1520 GadgetClass::OnMouseLeave()
void GadgetClass::OnMouseLeave()
{
}

// gamemd 0x4E1970 GadgetClass::StickyProcess(GadgetFlag)
void GadgetClass::StickyProcess(unsigned flags)
{
	// A sticky gadget takes the mouse on either button's press; a gadget
	// that holds it (sticky or not) keeps it until either button's
	// release. Only the low byte of the flags is looked at.
	unsigned const press = static_cast<unsigned>(GadgetFlag::LeftPress) | static_cast<unsigned>(GadgetFlag::RightPress);
	unsigned const release = static_cast<unsigned>(GadgetFlag::LeftRelease) | static_cast<unsigned>(GadgetFlag::RightRelease);
	if (IsSticky && (flags & press) != 0) {
		StuckOn = this;
	} else if (StuckOn != this) {
		return;
	}
	if ((flags & release) != 0) {
		StuckOn = nullptr;
	}
}

// gamemd 0x4E1530 GadgetClass::Action(GadgetFlag, DWORD*, KeyModifier)
bool GadgetClass::Action(unsigned flags, unsigned *, KeyModifier)
{
	if (flags != 0) {
		NeedsRedraw = true;
		StickyProcess(flags); // vtable slot 30
		return true;
	}
	return false;
}

// gamemd 0x4E13F0 GadgetClass::Clicked(DWORD*, GadgetFlag, int, int, KeyModifier)
bool GadgetClass::Clicked(unsigned * key, unsigned flags, int x, int y, KeyModifier modifier)
{
	flags &= Flags;
	// The point test is unsigned: a point left of or above the gadget is
	// outside as well.
	bool const outside = static_cast<unsigned>(x - X) >= static_cast<unsigned>(Width)
		|| static_cast<unsigned>(y - Y) >= static_cast<unsigned>(Height);
	if (this != StuckOn && (flags & static_cast<unsigned>(GadgetFlag::Keyboard)) == 0 && (flags == 0 || outside)) {
		return false;
	}
	return Action(flags, key, modifier); // vtable slot 31
}

// gamemd 0x4B5780 GadgetClass::operator=(GadgetClass&)
GadgetClass & GadgetClass::operator=(GadgetClass & other)
{
	LinkClass::operator=(other);
	X = other.X;
	Y = other.Y;
	Width = other.Width;
	Height = other.Height;
	NeedsRedraw = other.NeedsRedraw;
	IsSticky = other.IsSticky;
	Disabled = other.Disabled;
	Flags = other.Flags;
	return *this;
}

#include "convert/colorscheme.h"

char const * GadgetClass::ColorSchemeName = "Grey"; // 0x822724

// gamemd 0x4E12D0 GadgetClass::GetColorScheme()
int GadgetClass::GetColorScheme()
{
	ColorScheme const * const scheme = ColorScheme::Find(ColorSchemeName, 1); // ECX, EDX
	if (scheme != nullptr) {
		return scheme->ArrayIndex; // +0x00
	}
	return 0;
}

// gamemd 0x4E1470 GadgetClass::IsEnabled() const (?)
bool GadgetClass::IsEnabled() const
{
	return !Disabled; // +0x1E
}
