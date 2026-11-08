#include "ui/gadgetclass.h"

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
