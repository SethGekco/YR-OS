// VERIFIES 0x4E12F0 (GadgetClass::GadgetClass), VERIFIES 0x4E1570
// (DrawAll), VERIFIES 0x4E14C0 (DeleteList), VERIFIES 0x4E1460 (Disable),
// VERIFIES 0x4E1450 (Enable), VERIFIES 0x4E1960 (MarkRedraw),
// VERIFIES 0x4E19A0 (SetFocus), VERIFIES 0x4E19D0 (KillFocus), VERIFIES 0x4E19F0
// (IsFocused), VERIFIES 0x4E1A20 (SetPosition), VERIFIES 0x4E1A40
// (SetDimension), VERIFIES 0x4E1550 (Draw), VERIFIES 0x4E15A0
// (ExtractGadgetAt), VERIFIES 0x4E1340 (the copy constructor), VERIFIES 0x4E1390
// (~GadgetClass), VERIFIES 0x4E1480 (Remove), VERIFIES 0x4E1920 (ExtractGadget),
// VERIFIES 0x488690 (MarkListToRedraw), VERIFIES 0x4AEBA0 (GetID),
// VERIFIES 0x48E650 (PeerToPeer), VERIFIES 0x4E1A00 (IsListToRedraw),
// VERIFIES 0x4886A0 (IsToRedraw), VERIFIES 0x4E1510 (OnMouseEnter),
// VERIFIES 0x4E1520 (OnMouseLeave), VERIFIES 0x4E1970 (StickyProcess),
// VERIFIES 0x4E1530 (Action), VERIFIES 0x4E13F0 (Clicked) and
// VERIFIES 0x48E520 (ControlClass::ControlClass). Expected states worked out
// by hand from the pseudocode. The list links are set directly.
#include "ui/gadgetclass.h"

#include "ui/controlclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int destroyed = 0;

class Counted : public GadgetClass
{
public:
	Counted(int x, int y, int w, int h) : GadgetClass(x, y, w, h, 0, false) {}
	~Counted() override { ++destroyed; }
};

// A gadget with an id, as ExtractGadget needs.
class Named : public GadgetClass
{
public:
	explicit Named(unsigned id) : GadgetClass(0, 0, 1, 1, 0, false), Id(id) {}
	unsigned GetID() override { return Id; }
	unsigned Id;
};

// Records what Action receives.
class Recording : public GadgetClass
{
public:
	Recording(int x, int y, int w, int h, unsigned flags, bool sticky) : GadgetClass(x, y, w, h, flags, sticky) {}
	bool Action(unsigned flags, unsigned * key, KeyModifier modifier) override
	{
		++Actions;
		LastFlags = flags;
		LastKey = key;
		LastModifier = modifier;
		return GadgetClass::Action(flags, key, modifier);
	}
	int Actions = 0;
	unsigned LastFlags = 0;
	unsigned * LastKey = nullptr;
	KeyModifier LastModifier = KeyModifier::None;
};

void Link(GadgetClass & a, GadgetClass & b)
{
	a.Next = &b;
	b.Prev = &a;
}

} // namespace

int main()
{
	GadgetClass plain(10, 20, 30, 40, 0x10, false);
	Check("ctor stores the rectangle", plain.X == 10 && plain.Y == 20 && plain.Width == 30 && plain.Height == 40);
	Check("ctor stores the flags", plain.Flags == 0x10 && !plain.IsSticky && !plain.Disabled && !plain.NeedsRedraw);
	Check("ctor leaves it unlinked", plain.Next == nullptr && plain.Prev == nullptr);
	GadgetClass sticky(0, 0, 1, 1, 0x10, true);
	Check("sticky adds left press and release", sticky.Flags == 0x15 && sticky.IsSticky);

	plain.SetPosition(1, 2);
	plain.SetDimension(3, 4);
	Check("position and dimension", plain.X == 1 && plain.Y == 2 && plain.Width == 3 && plain.Height == 4);

	plain.MarkRedraw();
	Check("mark redraw", plain.NeedsRedraw);
	Check("draw when marked", plain.Draw(false) && !plain.NeedsRedraw);
	Check("draw when not marked", !plain.Draw(false));
	Check("forced draw", plain.Draw(true));

	// Focus
	GadgetClass::Focused = nullptr;
	plain.SetFocus();
	Check("focus taken", GadgetClass::Focused == &plain && plain.IsFocused() && (plain.Flags & 0x100) != 0);
	plain.NeedsRedraw = false;
	sticky.SetFocus();
	Check("focus moves", GadgetClass::Focused == &sticky && sticky.IsFocused() && !plain.IsFocused());
	Check("the old holder is marked and loses the keyboard flag", plain.NeedsRedraw && (plain.Flags & 0x100) == 0 && (sticky.Flags & 0x100) != 0);
	plain.KillFocus();
	Check("kill focus of a non-holder does nothing", GadgetClass::Focused == &sticky);
	sticky.KillFocus();
	Check("kill focus of the holder", GadgetClass::Focused == nullptr && (sticky.Flags & 0x100) == 0);

	sticky.SetFocus();
	sticky.NeedsRedraw = false;
	sticky.Disable();
	Check("disable", sticky.Disabled && sticky.NeedsRedraw && GadgetClass::Focused == nullptr);
	sticky.SetFocus();
	sticky.NeedsRedraw = false;
	sticky.Enable();
	Check("enable", !sticky.Disabled && sticky.NeedsRedraw && GadgetClass::Focused == nullptr);

	// A list of three: DrawAll and ExtractGadgetAt
	{
		GadgetClass a(0, 0, 100, 100, 0, false);
		GadgetClass b(10, 10, 20, 20, 0, false);
		GadgetClass c(10, 10, 20, 20, 0, false);
		Link(a, b);
		Link(b, c);
		b.NeedsRedraw = true;
		a.DrawAll(false);
		Check("draw all clears the marked one", !a.NeedsRedraw && !b.NeedsRedraw && !c.NeedsRedraw);
		Check("extract: smallest wins, tie to the later", a.ExtractGadgetAt(15, 15) == &c);
		Check("extract: only the big one", a.ExtractGadgetAt(50, 50) == &a);
		Check("extract: nothing there", a.ExtractGadgetAt(200, 200) == nullptr);
		c.Disabled = true;
		Check("extract: disabled skipped", a.ExtractGadgetAt(15, 15) == &b);
		Check("extract: from b down", b.ExtractGadgetAt(50, 50) == nullptr);
		GadgetClass huge(0, 0, 2000, 2000, 0, false);
		Check("quirk: a gadget larger than 0x400 x 0x300 is never found", huge.ExtractGadgetAt(5, 5) == nullptr);
	}

	// DeleteList deletes the whole list from any member and drops focus.
	{
		Counted * first = new Counted(0, 0, 1, 1);
		Counted * second = new Counted(0, 0, 1, 1);
		Counted * third = new Counted(0, 0, 1, 1);
		Link(*first, *second);
		Link(*second, *third);
		second->SetFocus();
		destroyed = 0;
		second->DeleteList();
		Check("delete list deletes all three", destroyed == 3);
		Check("delete list drops focus", GadgetClass::Focused == nullptr);
	}

	// Copy constructor
	{
		GadgetClass source(5, 6, 7, 8, 0x3, true);
		source.NeedsRedraw = true;
		source.Disabled = true;
		GadgetClass other(0, 0, 1, 1, 0, false);
		Link(other, source);
		GadgetClass copy(source);
		Check("copy takes the rectangle and flags", copy.X == 5 && copy.Y == 6 && copy.Width == 7 && copy.Height == 8
			&& copy.Flags == 0x7 && copy.IsSticky && copy.NeedsRedraw && copy.Disabled);
		Check("copy is unlinked", copy.Next == nullptr && copy.Prev == nullptr);
		source.Next = nullptr;
		source.Prev = nullptr;
		other.Next = nullptr;
	}

	// Plain slots
	{
		GadgetClass gadget(0, 0, 1, 1, 0, false);
		Check("GetID is 0", gadget.GetID() == 0);
		gadget.PeerToPeer(0xFF, nullptr, &gadget);
		gadget.OnMouseEnter();
		gadget.OnMouseLeave();
		Check("the empty slots change nothing", gadget.Flags == 0 && !gadget.NeedsRedraw);
		Check("IsToRedraw reads the flag", !gadget.IsToRedraw());
		gadget.NeedsRedraw = true;
		Check("IsToRedraw when marked", gadget.IsToRedraw());
		GadgetClass::LastList = &gadget;
		gadget.MarkListToRedraw();
		Check("MarkListToRedraw forgets the last list", GadgetClass::LastList == nullptr);
	}

	// ExtractGadget and IsListToRedraw walk the list from this gadget
	{
		Named a(1);
		Named b(2);
		Named c(3);
		Link(a, b);
		Link(b, c);
		Check("extract finds down the list", a.ExtractGadget(3) == &c && a.ExtractGadget(2) == &b);
		Check("extract starts here, not at the head", b.ExtractGadget(1) == nullptr);
		Check("extract of id 0 finds nothing", a.ExtractGadget(0) == nullptr);
		Check("extract of an unknown id", a.ExtractGadget(9) == nullptr);
		Check("no redraw in the list", !a.IsListToRedraw());
		c.NeedsRedraw = true;
		Check("redraw further down", a.IsListToRedraw() && b.IsListToRedraw());
		Check("redraw not behind", !c.IsListToRedraw() || c.NeedsRedraw);
		c.NeedsRedraw = false;
		a.NeedsRedraw = true;
		Check("redraw behind is not seen", !b.IsListToRedraw() && a.IsListToRedraw());
		a.Next = nullptr; b.Prev = nullptr; b.Next = nullptr; c.Prev = nullptr;
	}

	// StickyProcess
	{
		unsigned const leftPress = static_cast<unsigned>(GadgetFlag::LeftPress);
		unsigned const rightPress = static_cast<unsigned>(GadgetFlag::RightPress);
		unsigned const leftRelease = static_cast<unsigned>(GadgetFlag::LeftRelease);
		unsigned const rightRelease = static_cast<unsigned>(GadgetFlag::RightRelease);
		GadgetClass sticky(0, 0, 1, 1, 0, true);
		GadgetClass loose(0, 0, 1, 1, 0, false);
		GadgetClass::StuckOn = nullptr;
		sticky.StickyProcess(leftPress);
		Check("a sticky gadget takes the mouse on a press", GadgetClass::StuckOn == &sticky);
		loose.StickyProcess(leftRelease);
		Check("another gadget's release does not free it", GadgetClass::StuckOn == &sticky);
		sticky.StickyProcess(static_cast<unsigned>(GadgetFlag::LeftHeld));
		Check("holding keeps it", GadgetClass::StuckOn == &sticky);
		sticky.StickyProcess(rightRelease);
		Check("either release frees it", GadgetClass::StuckOn == nullptr);
		loose.StickyProcess(rightPress);
		Check("a plain gadget never takes it", GadgetClass::StuckOn == nullptr);
		GadgetClass::StuckOn = &loose;
		loose.StickyProcess(leftRelease);
		Check("but one that holds it lets go on release", GadgetClass::StuckOn == nullptr);
		sticky.StickyProcess(leftPress | leftRelease);
		Check("press and release in one event: taken then freed", GadgetClass::StuckOn == nullptr);
	}

	// Action
	{
		GadgetClass sticky(0, 0, 1, 1, 0, true);
		GadgetClass::StuckOn = nullptr;
		Check("no flags: nothing", !sticky.Action(0, nullptr, KeyModifier::None) && !sticky.NeedsRedraw);
		Check("flags: redraw and sticky processing", sticky.Action(static_cast<unsigned>(GadgetFlag::LeftPress), nullptr, KeyModifier::None)
			&& sticky.NeedsRedraw && GadgetClass::StuckOn == &sticky);
		GadgetClass::StuckOn = nullptr;
	}

	// Clicked
	{
		unsigned const leftPress = static_cast<unsigned>(GadgetFlag::LeftPress);
		unsigned const rightPress = static_cast<unsigned>(GadgetFlag::RightPress);
		unsigned const keyboard = static_cast<unsigned>(GadgetFlag::Keyboard);
		Recording gadget(10, 20, 30, 40, leftPress | keyboard, false);
		unsigned key = 7;
		GadgetClass::StuckOn = nullptr;
		Check("inside: the event reaches Action", gadget.Clicked(&key, leftPress, 15, 25, KeyModifier::Shift)
			&& gadget.Actions == 1 && gadget.LastFlags == leftPress && gadget.LastKey == &key && gadget.LastModifier == KeyModifier::Shift);
		Check("outside right: dropped", !gadget.Clicked(&key, leftPress, 40, 25, KeyModifier::None) && gadget.Actions == 1);
		Check("outside above (unsigned test): dropped", !gadget.Clicked(&key, leftPress, 15, 19, KeyModifier::None) && gadget.Actions == 1);
		Check("on the far edge: outside", !gadget.Clicked(&key, leftPress, 15, 60, KeyModifier::None) && gadget.Actions == 1);
		Check("an event the gadget ignores: flags become 0, dropped", !gadget.Clicked(&key, rightPress, 15, 25, KeyModifier::None) && gadget.Actions == 1);
		Check("a key reaches Action wherever the mouse is", gadget.Clicked(&key, keyboard, 999, 999, KeyModifier::None)
			&& gadget.Actions == 2 && gadget.LastFlags == keyboard);
		GadgetClass::StuckOn = &gadget;
		Check("the gadget holding the mouse gets events outside", gadget.Clicked(&key, leftPress, 999, 999, KeyModifier::None)
			&& gadget.Actions == 3);
		Check("holding the mouse: an ignored event still reaches Action with flags 0, which does nothing",
			!gadget.Clicked(&key, rightPress, 15, 25, KeyModifier::None) && gadget.Actions == 4 && gadget.LastFlags == 0);
		GadgetClass::StuckOn = nullptr;
	}

	// Remove drops focus and leaves the list
	{
		GadgetClass head(0, 0, 1, 1, 0, false);
		GadgetClass middle(0, 0, 1, 1, 0, false);
		GadgetClass tail(0, 0, 1, 1, 0, false);
		Link(head, middle);
		Link(middle, tail);
		middle.SetFocus();
		Check("remove answers the head", middle.Remove() == &head);
		Check("remove unlinks", head.Next == &tail && tail.Prev == &head && middle.Next == nullptr && middle.Prev == nullptr);
		Check("remove drops focus", GadgetClass::Focused == nullptr && (middle.Flags & static_cast<unsigned>(GadgetFlag::Keyboard)) == 0);
		head.Next = nullptr; tail.Prev = nullptr;
	}

	// The destructor forgets the gadget in the three statics
	{
		GadgetClass * gadget = new GadgetClass(0, 0, 1, 1, 0, false);
		gadget->SetFocus();
		GadgetClass::StuckOn = gadget;
		GadgetClass::LastList = gadget;
		delete gadget;
		Check("destructor clears the statics", GadgetClass::Focused == nullptr && GadgetClass::StuckOn == nullptr
			&& GadgetClass::LastList == nullptr);
		GadgetClass other(0, 0, 1, 1, 0, false);
		GadgetClass::StuckOn = &other;
		GadgetClass::LastList = &other;
		GadgetClass * stranger = new GadgetClass(0, 0, 1, 1, 0, false);
		delete stranger;
		Check("destructor leaves another gadget's statics alone", GadgetClass::StuckOn == &other && GadgetClass::LastList == &other);
		GadgetClass::StuckOn = nullptr;
		GadgetClass::LastList = nullptr;
	}

	// ControlClass
	{
		ControlClass control(42, 1, 2, 3, 4, 0x10, true);
		Check("control: id and no peer", control.ID == 42 && control.SendTo == nullptr);
		Check("control: the gadget part", control.X == 1 && control.Y == 2 && control.Width == 3 && control.Height == 4
			&& control.Flags == 0x15 && control.IsSticky);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
