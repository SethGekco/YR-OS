// One round of gadget input (wave 17a, shell pass).
// VERIFIES 0x4E1640
//
// Expected values by hand from the disassembly. The gadgets record what
// Input asks of them (Draw, Clicked, OnMouseEnter, OnMouseLeave); the keys
// go into the input manager's queue as the window procedure would put
// them (a mouse button's key followed by its X and Y words); the mouse is
// a fixed one; the key states are Platform::Keyboard_AsyncStates.
#include "ui/gadgetclass.h"

#include "game/gameoptionsclass.h"
#include "platform/keyboard.h"
#include "runtime/fixes.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

std::vector<std::string> events;

// A gadget that records each call; Clicked takes the events when Takes is
// set (the key replaced by NewKey) and may change the held or focused
// gadget meanwhile.
struct Rec : GadgetClass
{
	Rec(char name, int x, int y)
		: GadgetClass(x, y, 10, 10, 0, false)
		, Name(name)
	{
	}

	bool Draw(bool forced) override
	{
		events.push_back(std::string("draw ") + Name + (forced ? " 1" : " 0"));
		return false;
	}

	bool Clicked(unsigned * key, unsigned flags, int x, int y, KeyModifier modifier) override
	{
		char line[96];
		std::snprintf(line, sizeof line, "click %c key %#x flags %#x at %d,%d mod %d", Name, *key, flags, x, y,
			static_cast<int>(modifier));
		events.push_back(line);
		if (ChangeStuck) {
			GadgetClass::StuckOn = NewStuck;
		}
		if (ChangeFocus) {
			GadgetClass::Focused = NewFocus;
		}
		if (Takes) {
			*key = NewKey;
		}
		return Takes;
	}

	void OnMouseEnter() override { events.push_back(std::string("enter ") + Name); }
	void OnMouseLeave() override { events.push_back(std::string("leave ") + Name); }

	char Name;
	bool Takes = false;
	unsigned NewKey = 0;
	bool ChangeStuck = false;
	GadgetClass * NewStuck = nullptr;
	bool ChangeFocus = false;
	GadgetClass * NewFocus = nullptr;
};

struct FixedMouse : WWMouseClass
{
	int GetX() const override
	{
		++Reads;
		return X;
	}
	int GetY() const override
	{
		++Reads;
		return Y;
	}
	int X = 0;
	int Y = 0;
	mutable int Reads = 0;
};

InputManagerClass * input = nullptr;
FixedMouse * mouse = nullptr;

void Key(unsigned short key)
{
	input->Put_Element(key);
}

void Button(unsigned short key, short x, short y)
{
	input->Put_Element(key);
	input->Put_Element(static_cast<unsigned short>(x));
	input->Put_Element(static_cast<unsigned short>(y));
}

void Press(int vk, bool down)
{
	Platform::Keyboard_AsyncStates[vk] = static_cast<short>(down ? 0x8000 : 0);
}

bool Events(std::vector<std::string> const & expected)
{
	if (events == expected) {
		return true;
	}
	for (std::string const & line : events) {
		std::printf("  got: %s\n", line.c_str());
	}
	return false;
}

void TestRounds(Rec & a, Rec & b, Rec & c)
{
	// A new list, no key, the mouse over b: drawn forced, b hovered, every
	// gadget offered both buttons up (0x8 | 0x80).
	GadgetClass::LastList = nullptr;
	GadgetClass::StuckOn = &b;
	GadgetClass::Focused = &c;
	GadgetClass::Hovered = nullptr;
	mouse->X = 25;
	mouse->Y = 5;
	events.clear();
	unsigned answer = a.Input();
	Check("new list: no key", answer == 0);
	Check("new list: remembered, nothing held or focused", GadgetClass::LastList == &a
		&& GadgetClass::StuckOn == nullptr && GadgetClass::Focused == nullptr && GadgetClass::Hovered == &b);
	Check("new list: events", Events({
		"enter b",
		"draw a 1", "click a key 0 flags 0x88 at 25,5 mod 0",
		"draw b 1", "click b key 0 flags 0x88 at 25,5 mod 0",
		"draw c 1", "click c key 0 flags 0x88 at 25,5 mod 0",
	}));

	// The same list: not forced; the mouse moves to a (b left first), the
	// left button held.
	mouse->X = 5;
	Press(1, true);
	events.clear();
	a.Input();
	Check("same list: events", Events({
		"leave b", "enter a",
		"draw a 0", "click a key 0 flags 0x82 at 5,5 mod 0",
		"draw b 0", "click b key 0 flags 0x82 at 5,5 mod 0",
		"draw c 0", "click c key 0 flags 0x82 at 5,5 mod 0",
	}));
	Press(1, false);
	Press(2, true);
	events.clear();
	a.Input();
	Check("right held", events.size() == 6 && events[1] == "click a key 0 flags 0x28 at 5,5 mod 0");
	Press(2, false);
	// Swapped buttons: the left held reads as the right.
	Press(2, true);
	Platform::Keyboard_SwapButtons = 1;
	events.clear();
	a.Input();
	Check("swapped buttons", events.size() == 6 && events[1] == "click a key 0 flags 0x82 at 5,5 mod 0");
	Platform::Keyboard_SwapButtons = 0;
	Press(2, false);

	// Nobody under the mouse: a left, nothing entered.
	mouse->X = 100;
	events.clear();
	a.Input();
	Check("nowhere: a left", events.size() == 7 && events[0] == "leave a" && GadgetClass::Hovered == nullptr);

	// Mouse button keys: the position they came with (the mouse not read).
	struct Case
	{
		unsigned short Key;
		unsigned Flags;
	};
	Case const buttons[] = {{1, 0x1}, {2, 0x10}, {0x801, 0x4}, {0x802, 0x40}, {0x101, 0x100}, {0x202, 0x100}};
	for (Case const & one : buttons) {
		Button(one.Key, 27, 3);
		mouse->Reads = 0;
		events.clear();
		answer = a.Input();
		char want[96];
		std::snprintf(want, sizeof want, "click a key %#x flags %#x at 27,3 mod 0", one.Key, one.Flags);
		if (answer != one.Key || mouse->Reads != 0 || events.size() != 7 || events[0] != "enter b" || events[2] != want) {
			std::printf("button %#x:\n", one.Key);
			Events({});
			Check("a button key", false);
		}
		GadgetClass::Hovered = nullptr;
	}
	// The kept position comes from the input manager (another key moves it
	// only when it is a button's).
	Key(0x41);
	mouse->X = 5;
	mouse->Reads = 0;
	events.clear();
	answer = a.Input();
	Check("a key: the mouse's position", answer == 0x41 && mouse->Reads == 2 && events.size() == 7
		&& events[0] == "enter a" && events[2] == "click a key 0x41 flags 0x100 at 5,5 mod 0");
	// The middle button (4) comes with its position, but Input reads the
	// mouse's for it, and it is a key event.
	Button(4, 27, 3);
	mouse->Reads = 0;
	events.clear();
	answer = a.Input();
	Check("the middle button", answer == 4 && mouse->Reads == 2 && events.size() == 6
		&& events[1] == "click a key 0x4 flags 0x100 at 5,5 mod 0");
}

void TestModifiers(Rec & a)
{
	GameOptionsClass & options = GameOptionsClass::Instance;
	options.KeyForceSelect1 = 0x10;
	options.KeyForceSelect2 = 0xA0;
	options.KeyForceFire1 = 0x11;
	options.KeyForceFire2 = 0xA2;
	options.KeyForceMove1 = 0x12;
	options.KeyForceMove2 = 0xA4;
	struct Case
	{
		int Key;
		int Modifier;
	};
	Case const cases[] = {{0x10, 1}, {0xA0, 1}, {0x11, 2}, {0xA2, 2}, {0x12, 4}, {0xA4, 4}, {0x20, 0}};
	for (Case const & one : cases) {
		Press(one.Key, true);
		events.clear();
		a.Input();
		char want[96];
		std::snprintf(want, sizeof want, "click a key 0 flags 0x88 at 5,5 mod %d", one.Modifier);
		if (events.size() < 2 || events[1] != want) {
			std::printf("modifier key %#x:\n", one.Key);
			Events({});
			Check("a modifier", false);
		}
		Press(one.Key, false);
	}
	Press(0xA0, true);
	Press(0x11, true);
	Press(0xA4, true);
	events.clear();
	a.Input();
	Check("all three modifiers", events.size() >= 2 && events[1] == "click a key 0 flags 0x88 at 5,5 mod 7");
	// Option keys share the low byte only: 0x110 is Shift (0x10).
	Press(0xA0, false);
	Press(0x11, false);
	Press(0xA4, false);
	options.KeyForceSelect1 = 0x110;
	Press(0x10, true);
	events.clear();
	a.Input();
	Check("a key's low byte", events.size() >= 2 && events[1] == "click a key 0 flags 0x88 at 5,5 mod 1");
	Press(0x10, false);
	options.KeyForceSelect1 = 0x10;
}

void TestTaking(Rec & a, Rec & b, Rec & c)
{
	// b takes the events: c is neither drawn nor offered; b drawn again;
	// the key as b left it.
	b.Takes = true;
	b.NewKey = 0x55;
	Key(0x41);
	events.clear();
	unsigned answer = a.Input();
	Check("taken: the new key", answer == 0x55);
	Check("taken: events", Events({
		"draw a 0", "click a key 0x41 flags 0x100 at 5,5 mod 0",
		"draw b 0", "click b key 0x41 flags 0x100 at 5,5 mod 0", "draw b 0",
	}));
	b.Takes = false;

	// A disabled gadget is drawn, never offered (and not hovered).
	b.Disabled = true;
	mouse->X = 25;
	events.clear();
	a.Input();
	Check("disabled: events", Events({
		"leave a",
		"draw a 0", "click a key 0 flags 0x88 at 25,5 mod 0",
		"draw b 0",
		"draw c 0", "click c key 0 flags 0x88 at 25,5 mod 0",
	}));
	b.Disabled = false;
	mouse->X = 5;
	GadgetClass::Hovered = &a;
}

void TestHeldAndFocused(Rec & a, Rec & b, Rec & c)
{
	GameOptionsClass::Instance.KeyForceFire1 = 0x11;
	Press(0x11, true); // Ctrl: not passed to a held or focused gadget

	// A held gadget takes everything alone: drawn, offered without
	// modifiers, drawn again.
	GadgetClass::StuckOn = &c;
	Button(1, 5, 5);
	events.clear();
	unsigned answer = a.Input();
	Check("held: the key", answer == 1);
	Check("held: events", Events({"draw c 0", "click c key 0x1 flags 0x1 at 5,5 mod 0", "draw c 0"}));
	// Let go in Clicked: still drawn after (the one that was held).
	c.ChangeStuck = true;
	c.NewStuck = nullptr;
	events.clear();
	a.Input();
	Check("held, let go: events", Events({"draw c 0", "click c key 0 flags 0x88 at 5,5 mod 0", "draw c 0"})
		&& GadgetClass::StuckOn == nullptr);
	// Handed to another: that one drawn after.
	GadgetClass::StuckOn = &c;
	c.NewStuck = &b;
	c.Takes = true;
	c.NewKey = 0x77;
	events.clear();
	answer = a.Input();
	Check("held, handed on: events", answer == 0x77 && Events({"draw c 0", "click c key 0 flags 0x88 at 5,5 mod 0", "draw b 0"}));
	c.ChangeStuck = false;
	c.Takes = false;
	GadgetClass::StuckOn = nullptr;

	// The focused gadget takes a key event alone (whatever Clicked
	// answers): drawn, offered without modifiers, drawn again.
	GadgetClass::Focused = &b;
	Key(0x41);
	events.clear();
	answer = a.Input();
	Check("focused: the key", answer == 0x41);
	Check("focused: events", Events({"draw b 0", "click b key 0x41 flags 0x100 at 5,5 mod 0", "draw b 0"}));
	// The focus dropped in Clicked: not drawn after.
	b.ChangeFocus = true;
	b.NewFocus = nullptr;
	Key(0x42);
	events.clear();
	a.Input();
	Check("focused, dropped: events", Events({"draw b 0", "click b key 0x42 flags 0x100 at 5,5 mod 0"}));
	// Moved to another: that one drawn after.
	GadgetClass::Focused = &b;
	b.NewFocus = &c;
	Key(0x43);
	events.clear();
	a.Input();
	Check("focused, moved: events", Events({"draw b 0", "click b key 0x43 flags 0x100 at 5,5 mod 0", "draw c 0"}));
	b.ChangeFocus = false;
	// A mouse event is not the focused gadget's alone.
	GadgetClass::Focused = &b;
	Button(2, 5, 5);
	events.clear();
	a.Input();
	Check("focused, a button: the list", events.size() == 6 && events[1] == "click a key 0x2 flags 0x10 at 5,5 mod 2");
	events.clear();
	a.Input();
	Check("focused, no key: the list", events.size() == 6 && events[1] == "click a key 0 flags 0x88 at 5,5 mod 2");
	GadgetClass::Focused = nullptr;
	Press(0x11, false);
}

} // namespace

int main()
{
	static InputManagerClass manager;
	static FixedMouse fixed;
	input = &manager;
	mouse = &fixed;
	InputManagerClass::Instance = &manager;
	WWMouseClass::Instance = &fixed;

	// Three gadgets in a row: a at x 0, b at 20, c at 40.
	static Rec a('a', 0, 0);
	static Rec b('b', 20, 0);
	static Rec c('c', 40, 0);
	b.Add(a); // b after a
	c.Add(b);
	Check("the list", a.GetNext() == &b && b.GetNext() == &c && c.GetNext() == nullptr);

	TestRounds(a, b, c);
	TestModifiers(a);
	TestTaking(a, b, c);
	TestHeldAndFocused(a, b, c);

	// Deleted while hovered: the executable keeps the pointer; FIX
	// GadgetHoveredFreed forgets it.
	GadgetClass const * goneAddress = nullptr;
	{
		Rec gone('g', 60, 0);
		goneAddress = &gone;
		GadgetClass::Hovered = &gone;
	}
	if constexpr (Fixes::Enabled) {
		Check("deleted: not hovered (fix)", GadgetClass::Hovered == nullptr);
	} else {
		Check("deleted: still hovered (dangling)", GadgetClass::Hovered == goneAddress);
	}

	GadgetClass::LastList = nullptr;
	GadgetClass::Hovered = nullptr;
	InputManagerClass::Instance = nullptr;
	WWMouseClass::Instance = nullptr;
	if (failures == 0) {
		std::printf("w17s_gadgetinput_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
