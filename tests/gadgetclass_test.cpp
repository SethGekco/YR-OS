// VERIFIES 0x4E12F0 (GadgetClass::GadgetClass), VERIFIES 0x4E1570
// (DrawAll), VERIFIES 0x4E14C0 (DeleteList), VERIFIES 0x4E1460 (Disable),
// VERIFIES 0x4E1450 (Enable), VERIFIES 0x4E1960 (MarkRedraw),
// VERIFIES 0x4E19A0 (SetFocus), VERIFIES 0x4E19D0 (KillFocus), VERIFIES 0x4E19F0
// (IsFocused), VERIFIES 0x4E1A20 (SetPosition), VERIFIES 0x4E1A40
// (SetDimension), VERIFIES 0x4E1550 (Draw) and VERIFIES 0x4E15A0
// (ExtractGadgetAt). Expected states worked out by hand from the
// pseudocode. The list links are set directly.
#include "ui/gadgetclass.h"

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

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
