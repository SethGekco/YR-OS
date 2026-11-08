#pragma once

#include "runtime/linkclass.h"

// Mouse and keyboard events a gadget answers to (YRpp GadgetFlag); bits of
// GadgetClass::Flags.
enum class GadgetFlag : unsigned
{
	LeftPress = 0x1,
	LeftHeld = 0x2,
	LeftRelease = 0x4,
	LeftUp = 0x8,
	RightPress = 0x10,
	RightHeld = 0x20,
	RightRelease = 0x40,
	RightUp = 0x80,
	Keyboard = 0x100,
};

// The base of every UI control (YRpp GadgetClass.h): a rectangle in a
// linked list of gadgets, with redraw and focus state. Virtual slots are
// numbered after LinkClass's ten; only the converted ones are declared
// (MERGE: Input, ExtractGadget, MarkListToRedraw, GetID, PeerToPeer,
// IsListToRedraw, IsToRedraw, OnMouseEnter/Leave, StickyProcess, Action,
// Clicked).
class GadgetClass : public LinkClass
{
public:
	GadgetClass() = default;
	GadgetClass(int x, int y, int width, int height, unsigned flags, bool sticky);

	// Slot 11: draws every gadget from this one to the end of the list.
	virtual void DrawAll(bool forced);
	// Slot 12: deletes every gadget of the list, from its head.
	virtual void DeleteList();
	// Slots 15 and 16: grey the gadget out or back in; either drops focus.
	virtual void Disable();
	virtual void Enable();
	// Slot 18 (+0x48).
	virtual void MarkRedraw();
	// Slots 20 to 22: the one gadget with keyboard focus.
	virtual void SetFocus();
	virtual void KillFocus();
	virtual bool IsFocused();
	// Slots 25 and 26.
	virtual void SetPosition(int x, int y);
	virtual void SetDimension(int width, int height);
	// Slot 27 (+0x6C): whether the gadget is to be drawn now; clears the
	// redraw flag.
	virtual bool Draw(bool forced);

	// The smallest enabled gadget at (x, y) from this one down the list, or
	// null.
	GadgetClass * ExtractGadgetAt(int x, int y);

	int X = 0;                 // +0x0C
	int Y = 0;                 // +0x10
	int Width = 0;             // +0x14
	int Height = 0;            // +0x18
	bool NeedsRedraw = false;  // +0x1C
	bool IsSticky = false;     // +0x1D
	bool Disabled = false;     // +0x1E
	unsigned Flags = 0;        // +0x20  GadgetFlag bits

	// The gadget holding keyboard focus (?), the global at 0x8B3E90; named
	// by behavior.
	static GadgetClass * Focused;
};
