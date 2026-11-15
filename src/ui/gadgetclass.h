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

// The shift keys held during an input event (YRpp KeyModifier).
enum class KeyModifier : int
{
	None = 0,
	Shift = 1,
	Ctrl = 2,
	Alt = 4,
};

// The base of every UI control (YRpp GadgetClass.h): a rectangle in a
// linked list of gadgets, with redraw and focus state. Virtual slots are
// numbered after LinkClass's ten and declared in the executable's order.
class GadgetClass : public LinkClass
{
public:
	GadgetClass() = default;
	GadgetClass(int x, int y, int width, int height, unsigned flags, bool sticky);
	// A copy of another gadget's rectangle and flags, unlinked.
	GadgetClass(GadgetClass & other);

	// Slot 0: forgets the gadget wherever the three statics point at it
	// (the focused one loses its keyboard flag), then leaves its list.
	~GadgetClass() override;

	// Slots 1 and 2: the neighbours as gadgets. Both are jumps to
	// LinkClass's bodies (0x556620, 0x556630) the linker kept as functions
	// of their own.
	// gamemd 0x4E14A0 GadgetClass::GetNext()
	GadgetClass * GetNext() const override { return static_cast<GadgetClass *>(LinkClass::GetNext()); }
	// gamemd 0x4E14B0 GadgetClass::GetPrev()
	GadgetClass * GetPrev() const override { return static_cast<GadgetClass *>(LinkClass::GetPrev()); }

	// Moves this gadget into `other`'s list right after it
	// (LinkClass::operator=) and takes over its rectangle, redraw, sticky
	// and disabled state and flags.
	GadgetClass & operator=(GadgetClass & other);

	// Slot 9: drops focus, then leaves the list; the list's head.
	LinkClass * Remove() override;

	// YRpp's name: the colour scheme the gadgets are drawn in. Finds the
	// scheme named by ColorSchemeName ("Grey") with one shade row
	// (ColorScheme::Find) and answers its ArrayIndex, the dword at its
	// start (one more than its index in ColorScheme::Array); 0 when there
	// is no such scheme. (YRpp declares a pointer.)
	static int GetColorScheme();

	// The name GetColorScheme looks for: the pointer at 0x822724, to the
	// text "Grey" at 0x822728.
	static char const * ColorSchemeName;

	// Slot 10: one round of input for the list this gadget heads (every
	// gadget class shares this body). A list that is not the last one
	// handled becomes it: drawn whole (forced) this time, and nothing held
	// (StuckOn) or focused. The key is the input manager's next one
	// (InputManagerClass::Check, then Get), 0 without one; the position
	// is where a mouse button key (low byte 1 or 2) was pressed or let go
	// (the input manager's field_0 and field_4), else the mouse's (GetX,
	// GetY). The gadget there (ExtractGadgetAt) becomes Hovered: the old
	// one is told OnMouseLeave, then the new one OnMouseEnter. The events:
	// key 1, 2, 0x801 and 0x802 are LeftPress, RightPress, LeftRelease and
	// RightRelease, any other key Keyboard; without a key the buttons'
	// states (InputManagerClass::IsKeyPressed of 1 and 2) give LeftHeld or
	// LeftUp and RightHeld or RightUp. The modifiers are the option keys
	// (GameOptionsClass): either ForceSelect key Shift, either ForceFire
	// key Ctrl, either ForceMove key Alt. A held gadget takes the events
	// alone, without modifiers (drawn before and after); else the focused
	// gadget takes a key event alone so (drawn after only while it keeps
	// the focus); else each gadget from this one on is drawn and, unless
	// disabled, offered them (Clicked) until one takes them, which is
	// drawn again. The answer is the key as Clicked left it.
	virtual unsigned Input();
	// Slot 11: draws every gadget from this one to the end of the list.
	virtual void DrawAll(bool forced);
	// Slot 12: deletes every gadget of the list, from its head.
	virtual void DeleteList();
	// Slot 13: the first gadget from this one on whose GetID is `id`, or
	// null (also for id 0).
	virtual GadgetClass * ExtractGadget(unsigned id);
	// Slot 14: forgets the last list drawn, so the next Input redraws.
	virtual void MarkListToRedraw();
	// Slots 15 and 16: grey the gadget out or back in; either drops focus.
	virtual void Disable();
	virtual void Enable();
	// Slot 17: a plain gadget has no id.
	virtual unsigned GetID();
	// Slot 18 (+0x48).
	virtual void MarkRedraw();
	// Slot 19: nothing here; controls forward events to a peer.
	virtual void PeerToPeer(unsigned flags, unsigned * key, GadgetClass * sendTo);
	// Slots 20 to 22: the one gadget with keyboard focus.
	virtual void SetFocus();
	virtual void KillFocus();
	virtual bool IsFocused();
	// Slot 23: whether any gadget from this one on needs a redraw.
	virtual bool IsListToRedraw();
	// Slot 24.
	virtual bool IsToRedraw();
	// Slots 25 and 26.
	virtual void SetPosition(int x, int y);
	virtual void SetDimension(int width, int height);
	// Slot 27 (+0x6C): whether the gadget is to be drawn now; clears the
	// redraw flag.
	virtual bool Draw(bool forced);
	// Slots 28 and 29: nothing here.
	virtual void OnMouseEnter();
	virtual void OnMouseLeave();
	// Slot 30: a sticky gadget grabs the mouse on a press and lets go on a
	// release; see the definition.
	virtual void StickyProcess(unsigned flags);
	// Slot 31: with any event bit set, marks the gadget for redraw and runs
	// StickyProcess; true when it did.
	virtual bool Action(unsigned flags, unsigned * key, KeyModifier modifier);
	// Slot 32: the events this gadget answers to, at (x, y): those outside
	// its rectangle are dropped unless the gadget holds the mouse or the
	// event is a key; what is left goes to Action.
	virtual bool Clicked(unsigned * key, unsigned flags, int x, int y, KeyModifier modifier);

	// The smallest enabled gadget at (x, y) from this one down the list, or
	// null.
	GadgetClass * ExtractGadgetAt(int x, int y);

	// (?) Whether the gadget takes input: Disabled (+0x1E) is clear. Not a
	// virtual; the sidebar's strips ask it of their buttons.
	bool IsEnabled() const;

	int X = 0;                 // +0x0C
	int Y = 0;                 // +0x10
	int Width = 0;             // +0x14
	int Height = 0;            // +0x18
	bool NeedsRedraw = false;  // +0x1C
	bool IsSticky = false;     // +0x1D
	bool Disabled = false;     // +0x1E
	unsigned Flags = 0;        // +0x20  GadgetFlag bits

	// (?) The gadget holding the mouse since a press on it, the global at
	// 0x8B3E88; named by behavior.
	static GadgetClass * StuckOn;
	// (?) The list last drawn by Input, the global at 0x8B3E8C; named by
	// behavior (MarkListToRedraw forgets it).
	static GadgetClass * LastList;
	// The gadget holding keyboard focus (?), the global at 0x8B3E90; named
	// by behavior.
	static GadgetClass * Focused;
	// (?) The gadget the mouse was over at the last Input, the global at
	// 0x8B3E94 (only Input reads and writes it); named by behavior.
	static GadgetClass * Hovered;
};
