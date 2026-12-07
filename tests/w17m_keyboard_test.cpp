// The keyboard's dispatch (Game::KeyboardProcess, wave 17b, middle range)
// and the base command's own slots (CommandClass, vtable 0x7EBE3C): the
// key handed to the chat input first (Game::Message_Input 0x55E420,
// converted in wave 18a: in a campaign it passes a key on unless a typed
// line is up, which takes it; tests/w18a_chat_test.cpp checks the rest),
// the command bound to the
// key without its modifiers when it refuses to be overridden, else the
// one bound to the key as pressed; Execute only for a key going down; a
// command that swallows repeats takes up to ten copies of its key off the
// input queue; while the input is locked only a "Debug" command runs (the
// category compared without case); the special keys without a command
// (Escape: EventClass::Queue_Options 0x647040, converted in wave 18a, its
// Options event of the player's house looked for on OutList and logged;
// Tab: TabClass::Special_Dialog 0x6ABC40, converted in wave 18a by the
// interface pass, its special dialog 8 outside a campaign; the four arrows
// set and clear the scroll flags). The command index's lookups are
// IndexClass's template (its keyboard copies 0x55F6C0 and 0x55F6E0).
// Expected values by hand from the pseudocode and the disassembly.
// VERIFIES 0x55DEE0
// VERIFIES 0x55F6C0
// VERIFIES 0x55F6E0
// VERIFIES 0x535D00
// VERIFIES 0x535CF0
// VERIFIES 0x535BD0
// VERIFIES 0x535BE0
// VERIFIES 0x535BF0
#include "command/commandclass.h"
#include "event/eventclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "ui/inputmanagerclass.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using V = std::vector<std::string>;
V Log;

std::string Hex(unsigned value)
{
	char text[16];
	std::snprintf(text, sizeof(text), "0x%X", value);
	return text;
}

// A command whose slots answer what the test sets and whose Execute logs.
class Probe : public CommandClass
{
public:
	explicit Probe(char const * name) : Name(name) {}
	WideChar const * GetUICategory() const override { return Category; }
	bool PreventCombinationOverride(unsigned key) const override
	{
		Log.push_back(std::string(Name) + " prevent? " + Hex(key));
		return Prevent;
	}
	bool CheckLoop55E020(unsigned) const override { return Loop; }
	void Execute(unsigned key) const override { Log.push_back(std::string(Name) + " " + Hex(key)); }

	char const * Name;
	WideChar const * Category = nullptr;
	bool Prevent = false;
	bool Loop = false;
};

// A command with only a description: the base GetUIName answers it.
class Described : public CommandClass
{
public:
	WideChar const * GetUIDescription() const override { return u"Scatter"; }
};

// Counts the base destructor's runs through a derived one.
int Destroyed = 0;
class Counted : public CommandClass
{
public:
	~Counted() override { ++Destroyed; }
};

Probe KeyA("A");
Probe ShiftA("shift-A");
Probe KeyB("B");
Probe Left("left");

void Press(unsigned key)
{
	EventQueue<128> & out = EventClass::OutList;
	int const before = out.Count;
	Game::KeyboardProcess(key);
	if (out.Count == before + 1) {
		EventClass const & event = out[(out.Tail - 1) & 127];
		if (event.Type == EventType::Options && event.HouseIndex == 3) {
			Log.push_back("options");
		}
	}
	out.Count = out.Head = out.Tail = 0;
}

void Reset()
{
	Log.clear();
	Game::ScrollFlags = 0;
	Unsorted::UserInputLocked = false;
	KeyA.Prevent = false;
	KeyB.Loop = false;
	Left.Category = nullptr;
}

void TestBase()
{
	CommandClass base;
	Check("base: no name", base.GetName() == nullptr);
	Check("base: no category, no description", base.GetUICategory() == nullptr && base.GetUIDescription() == nullptr);
	Check("base: the shown name is the description (null)", base.GetUIName() == nullptr);
	Described described;
	WideChar const * const name = described.GetUIName();
	Check("base: the shown name through slot 4", name != nullptr && name[0] == u'S' && name[6] == u'r');
	Check("base: combinations may override", !base.PreventCombinationOverride(0x41)
		&& !base.PreventCombinationOverride(0x141));
	Check("base: a key going down triggers", base.ExtraTriggerCondition(0x41) && base.ExtraTriggerCondition(0x141)
		&& base.ExtraTriggerCondition(0x7FF) && base.ExtraTriggerCondition(0x1041));
	Check("base: a key let go does not", !base.ExtraTriggerCondition(0x841) && !base.ExtraTriggerCondition(0x800)
		&& !base.ExtraTriggerCondition(0xFFFFFFFF));
	Check("base: no repeats swallowed", !base.CheckLoop55E020(0x41));
	base.Execute(0x41);
	CommandClass * counted = new Counted;
	delete counted;
	Check("base: the destructor through the vtable", Destroyed == 1);
}

void TestDispatch()
{
	// Nothing for a key the chat input swallowed: with a typed line up, a
	// key that types no character there (Key_Character 0 for a letter) is
	// taken.
	Reset();
	MessageListClass::Instance.AddEdit(0, 0, nullptr); // 0x5D4210
	Press(0x41);
	Check("swallowed: nothing ran", Log.empty() && MessageListClass::Instance.IsEdit);
	MessageListClass::Instance.RemoveEdit(); // 0x5D4390

	// A key bound: its command runs with the key.
	Reset();
	Press(0x41);
	Check("bound: asked, then run", Log == V{"A prevent? 0x41", "A 0x41"});

	// Let go: found, not run (the release bit dropped for the lookup).
	Reset();
	Press(0x841);
	Check("released: found, not run", Log == V{"A prevent? 0x41"} && Game::ScrollFlags == 0);

	// Shift-A: the bare key's command lets combinations override, so the
	// one bound to shift-A runs.
	Reset();
	Press(0x141);
	Check("combination: its own command", Log == V{"A prevent? 0x141", "shift-A 0x141"});

	// Shift-A let go: the combination's command is found by the key less
	// its release bit, and not run.
	Reset();
	Press(0x941);
	Check("combination released", Log == V{"A prevent? 0x141"});

	// The bare key's command refuses: it runs with the whole key.
	Reset();
	KeyA.Prevent = true;
	Press(0x141);
	Check("no override: the bare key's command", Log == V{"A prevent? 0x141", "A 0x141"});

	// Control-A: nothing bound to it, and the bare key's command does not
	// refuse: no command, no special key.
	Reset();
	Press(0x241);
	Check("unbound combination: nothing", Log == V{"A prevent? 0x241"});

	// A key nothing is bound to, not special.
	Reset();
	Press(0x5A);
	Check("unbound: nothing", Log == V{} && Game::ScrollFlags == 0);
}

void TestLocked()
{
	// Locked: the left arrow's command has no category (the base's null):
	// the executable compares it with "Debug" through the null; FIX
	// HotkeyNullCategory does not run it and the arrow scrolls.
	if constexpr (Fixes::Enabled) {
		Reset();
		Unsorted::UserInputLocked = true;
		Press(0x25);
		Check("locked: not a debug command (fixed)", Log == V{"left prevent? 0x25"} && Game::ScrollFlags == 0x100);
	}

	Reset();
	Unsorted::UserInputLocked = true;
	Left.Category = u"Interface";
	Press(0x25);
	Check("locked: another category", Log == V{"left prevent? 0x25"} && Game::ScrollFlags == 0x100);

	Reset();
	Unsorted::UserInputLocked = true;
	Left.Category = u"dEBUG";
	Press(0x25);
	Check("locked: a debug command runs", Log == V{"left prevent? 0x25", "left 0x25"}
		&& Game::ScrollFlags == 0);

	// Unlocked, the category is not asked: the command runs.
	Reset();
	Press(0x25);
	Check("unlocked: any command", Log == V{"left prevent? 0x25", "left 0x25"} && Game::ScrollFlags == 0);
}

int Waiting(InputManagerClass & input)
{
	int count = 0;
	while (input.Check() != 0) {
		input.Get();
		++count;
	}
	return count;
}

void TestRepeats(InputManagerClass & input)
{
	// The same key twice more in the queue, then another: both copies
	// taken, the other left.
	Reset();
	KeyB.Loop = true;
	input.Put(0x42);
	input.Put(0x42);
	input.Put(0x43);
	Press(0x42);
	Check("repeats: run once", Log == V{"B prevent? 0x42", "B 0x42"});
	Check("repeats: the next key waits", input.Check() == 0x43 && Waiting(input) == 1);

	// Twelve copies: ten taken.
	Reset();
	KeyB.Loop = true;
	for (int i = 0; i < 12; ++i) {
		input.Put(0x42);
	}
	Press(0x42);
	Check("repeats: at most ten", Waiting(input) == 2);

	// The queue starts with another key: nothing taken.
	Reset();
	KeyB.Loop = true;
	input.Put(0x43);
	input.Put(0x42);
	Press(0x42);
	Check("repeats: only from the front", Waiting(input) == 2);

	// Not run when let go, the repeats still swallowed (compared with the
	// whole key).
	Reset();
	KeyB.Loop = true;
	input.Put(0x842);
	input.Put(0x842);
	Press(0x842);
	Check("repeats: a release", Log == V{"B prevent? 0x42"} && Waiting(input) == 0);

	// Without the loop slot: the queue is not looked at.
	Reset();
	input.Put(0x42);
	Press(0x42);
	Check("no repeats: the queue kept", Waiting(input) == 1);
}

void TestSpecial()
{
	Reset();
	Press(0x1B);
	Check("Escape: the options event", Log == V{"options"});
	Reset();
	Press(0x41B); // with alt: the modifiers dropped
	Check("Escape with a modifier", Log == V{"options"});
	Reset();
	Press(0x81B);
	Check("Escape let go: still", Log == V{"options"});
	Reset();
	// Tab: the special dialog 8 outside a campaign, nothing in one.
	int const savedMode = SessionClass::Instance.GameMode;
	int const savedDialog = Game::SpecialDialog;
	SessionClass::Instance.GameMode = 5; // skirmish
	Game::SpecialDialog = 0;
	Press(9);
	Check("Tab: the special dialog", Log.empty() && Game::SpecialDialog == 8);
	SessionClass::Instance.GameMode = 0;
	Game::SpecialDialog = 0;
	Press(9);
	Check("Tab in a campaign: none", Log.empty() && Game::SpecialDialog == 0);
	SessionClass::Instance.GameMode = savedMode;
	Game::SpecialDialog = savedDialog;

	// The arrows: pressed sets their bit, let go clears it; the other bits
	// are kept.
	Reset();
	Press(0x27);
	Check("right", Game::ScrollFlags == 0x1000);
	Press(0x26);
	Check("up", Game::ScrollFlags == 0x1001);
	Press(0x128); // shift-down
	Check("down with a modifier", Game::ScrollFlags == 0x1011);
	Press(0x827);
	Check("right let go", Game::ScrollFlags == 0x11);
	Press(0x826);
	Press(0x828);
	Check("up and down let go", Game::ScrollFlags == 0);
	Game::ScrollFlags = 0xFFFFFFFFu;
	Press(0x1828); // control-down let go
	Check("let go with a modifier", Game::ScrollFlags == 0xFFFFFFEFu);
	Game::ScrollFlags = 0;
	// Bound, the left arrow runs its command and does not scroll.
	Press(0x25);
	Check("a bound arrow", Game::ScrollFlags == 0);
	Check("the arrows reach no command", Log.size() == 2 && Log[1] == "left 0x25");
}

} // namespace

int main()
{
	static InputManagerClass input;
	InputManagerClass * const savedInput = InputManagerClass::Instance;
	InputManagerClass::Instance = &input;

	// The player's house for the Options event (Queue_Options reads it).
	static HouseClass player;
	player.ArrayIndex = 3;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;

	CommandClass::Hotkeys.Add_Index(0x41, &KeyA);
	CommandClass::Hotkeys.Add_Index(0x141, &ShiftA);
	CommandClass::Hotkeys.Add_Index(0x42, &KeyB);
	CommandClass::Hotkeys.Add_Index(0x25, &Left);

	TestBase();
	TestDispatch();
	TestLocked();
	TestRepeats(input);
	TestSpecial();

	CommandClass::Hotkeys.Clear();
	Reset();
	InputManagerClass::Instance = savedInput;
	HouseClass::CurrentPlayer = savedPlayer;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
