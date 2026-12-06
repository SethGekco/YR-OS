// The input manager's key queue and window-message handler (wave 14b,
// middle range).
// VERIFIES 0x54EE60
// VERIFIES 0x54EE90
// VERIFIES 0x54F000
// VERIFIES 0x54F050
// VERIFIES 0x54F1C0
// VERIFIES 0x54F200
// VERIFIES 0x54F2F0
// VERIFIES 0x54F450
// VERIFIES 0x54F530
// VERIFIES 0x54F650
// VERIFIES 0x54F670
// VERIFIES 0x54F6B0
// VERIFIES 0x54F6D0
// VERIFIES 0x54F790
// VERIFIES 0x53EC40
// VERIFIES 0x53EC70
// Expected values worked out by hand from the disassembly (the jump tables
// at 0x54FB4C, 0x54FB64 and 0x54F588 / 0x54F59C read by hand). The message
// pump runs with a window and the recorder 0x53E770 (converted in wave
// 15a; its PeekMessageA put in through tests/w15a_peek.h)
// answering "no message"; MessagePumpCount counts its runs.
#include "game/globals.h"
#include "w15a_peek.h"
#include "messagelist/messagelistclass.h"
#include "platform/com.h"
#include "platform/keyboard.h"
#include "platform/windowops.h"
#include "runtime/pending.h"
#include "super/chronoscreeneffect.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <functional>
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

// What the queue holds from the read position on.
std::vector<unsigned> Queue(InputManagerClass const & input)
{
	std::vector<unsigned> items;
	for (int at = input.field_314; at != input.field_318; at = (at + 1) % 256) {
		items.push_back(input.Keycodes_w[at]);
	}
	return items;
}

bool Holds(InputManagerClass const & input, std::vector<unsigned> const & expected)
{
	return Queue(input) == expected;
}

// The recorder's PeekMessage: no message; `Hook` runs on each call.
std::function<void(int)> Hook;
int PeekCalls = 0;

int Pumps()
{
	return MessagePumpCount;
}

void Empty(InputManagerClass & input)
{
	input.field_314 = 0;
	input.field_318 = 0;
}

void TestConstruct()
{
	InputManagerClass input;
	Check("ctor: positions and ints clear", input.field_0 == 0 && input.field_4 == 0 && input.field_C == 0
		&& input.field_10 == 0 && input.field_314 == 0 && input.field_318 == 0);
	bool clear = true;
	for (unsigned char state : input.Keycodes_b) {
		clear = clear && state == 0;
	}
	Check("ctor: key bytes clear", clear);
}

void TestRing()
{
	InputManagerClass input;
	Check("empty: empty, not full, peek 0", input.Is_Buffer_Empty() && !input.Is_Buffer_Full()
		&& input.Peek_Element() == 0);
	Check("put", input.Put(0x41) && input.Put_Element(0x42) && Holds(input, {0x41, 0x42}));
	Check("peek: the first", input.Peek_Element() == 0x41 && !input.Is_Buffer_Empty());
	// 255 entries fill it.
	for (int i = 2; i < 255; ++i) {
		input.Put_Element(static_cast<unsigned short>(i));
	}
	Check("full after 255", input.Is_Buffer_Full() && input.field_318 == 255);
	Check("full: both puts refuse", !input.Put(7) && !input.Put_Element(7) && input.field_318 == 255);
	// Wrapping: read at 200, written up to 199.
	input.field_314 = 200;
	input.field_318 = 199;
	Check("full across the wrap", input.Is_Buffer_Full());
	input.field_314 = 0;
	input.field_318 = 255;
	input.field_314 = 10;
	Check("put wraps to 0", input.Put(0x55) && input.field_318 == 0 && input.Keycodes_w[255] == 0x55);
}

void TestCheckAndGet()
{
	InputManagerClass input;
	int const before = Pumps();
	Check("check: empty is 0 after one pump", input.Check() == 0 && Pumps() == before + 1);
	input.Put(0x41);
	Check("check: the key, not taken", input.Check() == 0x41 && input.field_314 == 0 && Pumps() == before + 2);
	// Full: no pump.
	for (int i = 1; i < 255; ++i) {
		input.Put(0x50);
	}
	int const full = Pumps();
	Check("check: full, no pump", input.Check() == 0x41 && Pumps() == full);

	// Get: a key waiting is taken after two pumps.
	Empty(input);
	input.Put(0x141);
	int const get = Pumps();
	Check("get: the key", input.Get() == 0x141 && input.Is_Buffer_Empty() && Pumps() == get + 2);
	// A mouse button and its two words.
	input.Put(0x801);
	input.Put(100);
	input.Put(200);
	Check("get: mouse key", input.Get() == 0x801);
	Check("get: X and Y twice", input.field_0 == 100 && input.field_C == 100 && input.field_4 == 200
		&& input.field_10 == 200 && input.Is_Buffer_Empty());
	// A mouse key whose second word is missing: 0.
	input.Put(2);
	input.Put(50);
	Check("get: missing word", input.Get() == 2 && input.field_0 == 50 && input.field_4 == 0 && input.field_10 == 0);
	// Key 10: the character into field_8's low word.
	input.field_8 = 0x12340000;
	input.Put(10);
	input.Put('q');
	Check("get: key 10", input.Get() == 10 && input.field_8 == 0x12340071 && input.Is_Buffer_Empty());
	// Any other key leaves the words alone.
	input.Put(0x20);
	input.Put(0x30);
	Check("get: plain key", input.Get() == 0x20 && Holds(input, {0x30}));
	Empty(input);

	// Waiting: the pump's third run brings the key.
	PeekCalls = 0;
	Hook = [&input](int call) {
		if (call == 3) {
			input.Put(0x42);
		}
	};
	int const wait = Pumps();
	Check("get: waits for the key", input.Get() == 0x42 && Pumps() == wait + 4);
	Hook = nullptr;

	// Get_Next: one pump for a waiting key.
	input.Put(0x43);
	int const next = Pumps();
	Check("get next: the key after one pump", input.Get_Next() == 0x43 && Pumps() == next + 1);
	input.Put(4);
	input.Put(7);
	input.Put(8);
	Check("get next: mouse words", input.Get_Next() == 4 && input.field_0 == 7 && input.field_4 == 8);
	PeekCalls = 0;
	Hook = [&input](int call) {
		if (call == 2) {
			input.Put(0x44);
		}
	};
	int const nextWait = Pumps();
	Check("get next: waits", input.Get_Next() == 0x44 && Pumps() == nextWait + 2);
	Hook = nullptr;
}

void TestKeyStates()
{
	KeyStateMode = 0;
	RecordedKeyStates[0x41] = 7;
	Set_Key_State(0x141, false);
	Check("set: mode 0 records nothing", RecordedKeyStates[0x41] == 7);
	KeyStateMode = 1;
	Set_Key_State(0x141, false);
	Check("set: pressed is 0x8000 at the low byte", static_cast<unsigned short>(RecordedKeyStates[0x41]) == 0x8000);
	Set_Key_State(0x41, true);
	Check("set: released is 0", RecordedKeyStates[0x41] == 0);

	Platform::Keyboard_SyncStates[0x10] = static_cast<short>(0x8001);
	RecordedKeyStates[0x10] = 3;
	KeyStateMode = 0;
	Check("sync: mode 0 asks GetKeyState", static_cast<unsigned short>(Get_Key_State_Sync(0x10)) == 0x8001);
	KeyStateMode = 2;
	Check("sync: otherwise recorded, low byte", Get_Key_State_Sync(0x110) == 3);
	KeyStateMode = 0;
	Platform::Keyboard_SyncStates[0x10] = 0;
	RecordedKeyStates[0x10] = 0;
}

void TestPutKeyMessage()
{
	InputManagerClass input;
	Check("key: plain", input.Put_Key_Message(0x41, false) && Holds(input, {0x41}));
	Empty(input);
	Check("key: released", input.Put_Key_Message(0x41, true) && Holds(input, {0x841}));
	Empty(input);
	Platform::Keyboard_SyncStates[0x10] = static_cast<short>(0x8000);
	Check("key: shift", input.Put_Key_Message(0x41, false) && Holds(input, {0x141}));
	Empty(input);
	Platform::Keyboard_SyncStates[0x11] = static_cast<short>(0x8000);
	Platform::Keyboard_SyncStates[0x12] = static_cast<short>(0x8000);
	Check("key: shift, control, alt, released", input.Put_Key_Message(0x41, true) && Holds(input, {0xF41}));
	Empty(input);
	Check("key: shift-alt-tab is put", input.Put_Key_Message(9, false) && Holds(input, {0x709}));
	Empty(input);
	Platform::Keyboard_SyncStates[0x10] = 0;
	Platform::Keyboard_SyncStates[0x11] = 0;
	Check("key: alt-tab dropped with true", input.Put_Key_Message(9, false) && input.Is_Buffer_Empty());
	Check("key: a mouse key takes no bits", input.Put_Key_Message(1, false) && input.Put_Key_Message(4, true)
		&& input.Put_Key_Message(2, false) && input.Put_Key_Message(10, false) && Holds(input, {1, 0x804, 2, 10}));
	Empty(input);
	Platform::Keyboard_SyncStates[0x12] = 0;
	// The state is recorded (mode 1: the modifier states come from the
	// record then).
	KeyStateMode = 1;
	RecordedKeyStates[0x10] = static_cast<short>(0x8000);
	Check("key: recorded mode", input.Put_Key_Message(0x42, false) && Holds(input, {0x142})
		&& static_cast<unsigned short>(RecordedKeyStates[0x42]) == 0x8000);
	RecordedKeyStates[0x10] = 0;
	KeyStateMode = 0;
	Empty(input);
	// Locked input: everything but escape answers true unput.
	Unsorted::UserInputLocked = true;
	Check("key: locked", input.Put_Key_Message(0x41, false) && input.Is_Buffer_Empty());
	Check("key: locked escape", input.Put_Key_Message(0x1B, false) && Holds(input, {0x1B}));
	Unsorted::UserInputLocked = false;
	Empty(input);
	// The chrono screen effect: nothing.
	ChronoScreenEffect::Status = 1;
	Check("key: chrono effect", input.Put_Key_Message(0x1B, false) && input.Is_Buffer_Empty());
	ChronoScreenEffect::Status = 0;
	// Full: false.
	input.field_314 = 5;
	input.field_318 = 4;
	Check("key: full", !input.Put_Key_Message(0x41, false) && input.field_318 == 4);
}

void TestPutMouseMessage()
{
	InputManagerClass input;
	Check("mouse: a key is false", !input.Put_Mouse_Message(0x41, 1, 2, false) && input.Is_Buffer_Empty());
	Check("mouse: the button and the low words", input.Put_Mouse_Message(2, 0x12345, -1, false)
		&& Holds(input, {2, 0x2345, 0xFFFF}));
	Empty(input);
	Check("mouse: released", input.Put_Mouse_Message(0x104, 5, 6, true) && Holds(input, {0x904, 5, 6}));
	// 256 minus the distance at most 2: false.
	input.field_314 = 0;
	input.field_318 = 254;
	Check("mouse: no room", !input.Put_Mouse_Message(1, 5, 6, false) && input.field_318 == 254);
	// Quirk: a full ring whose positions are close counts as roomy; the
	// puts fail and the answer is still true.
	input.field_314 = 255;
	input.field_318 = 254;
	Check("mouse: full but close, true", input.Put_Mouse_Message(1, 5, 6, false) && input.field_318 == 254);
	Empty(input);
	Unsorted::UserInputLocked = true;
	Check("mouse: locked is true, nothing put", input.Put_Mouse_Message(1, 5, 6, false) && input.Is_Buffer_Empty());
	Unsorted::UserInputLocked = false;
}

struct AsciiCall
{
	unsigned Key;
	unsigned Scan;
	unsigned char Shift;
	unsigned char Control;
	unsigned char Alt;
};
std::vector<AsciiCall> AsciiCalls;
int AsciiCount = 1;
unsigned short AsciiCharacter = 'A';

void TestToAscii()
{
	InputManagerClass input;
	Platform::Keyboard_MapVirtualKeyHandler = [](unsigned code, unsigned mapType) -> unsigned {
		return mapType == 0 ? code + 0x1000 : 0;
	};
	Platform::Keyboard_ToAsciiHandler = [](unsigned key, unsigned scan, unsigned char const * states,
		unsigned short * characters, unsigned flags) -> int {
		AsciiCalls.push_back({key, scan, states[0x10], states[0x11], states[0x12]});
		if (flags == 0 && AsciiCount > 0) {
			*characters = AsciiCharacter;
		}
		return AsciiCount;
	};
	Check("ascii: released", input.To_ASCII(0x841) == 0 && AsciiCalls.empty());
	Check("ascii: 0x24 is 8, 0x23 backslash", input.To_ASCII(0x124) == 8 && input.To_ASCII(0x23) == 0x5C
		&& AsciiCalls.empty());
	AsciiCharacter = 'A';
	Check("ascii: one character", input.To_ASCII(0x141) == 'A');
	Check("ascii: the whole word, shift set meanwhile", AsciiCalls.size() == 1 && AsciiCalls[0].Key == 0x141
		&& AsciiCalls[0].Scan == 0x1141 && AsciiCalls[0].Shift == 0x80 && AsciiCalls[0].Control == 0
		&& AsciiCalls[0].Alt == 0);
	Check("ascii: shift cleared after", input.Keycodes_b[0x10] == 0);
	AsciiCalls.clear();
	input.Keycodes_b[0x10] = 0x80;
	input.Keycodes_b[0x11] = 0x81;
	Check("ascii: control and alt", input.To_ASCII(0x641) == 'A' && AsciiCalls[0].Control == 0x80
		&& AsciiCalls[0].Alt == 0x80 && AsciiCalls[0].Shift == 0x80);
	Check("ascii: cleared, not restored; shift untouched", input.Keycodes_b[0x11] == 0 && input.Keycodes_b[0x12] == 0
		&& input.Keycodes_b[0x10] == 0x80);
	AsciiCount = 2;
	Check("ascii: two characters is 0", input.To_ASCII(0x41) == 0);
	AsciiCount = 0;
	Check("ascii: none is 0", input.To_ASCII(0x41) == 0);
	AsciiCount = -1;
	Check("ascii: a dead key is 0", input.To_ASCII(0x41) == 0);
	AsciiCount = 1;
	Platform::Keyboard_MapVirtualKeyHandler = nullptr;
	Platform::Keyboard_ToAsciiHandler = nullptr;
#ifndef _WIN32
	// On Windows the real ToAscii answers through the keyboard layout.
	Check("ascii: no layout on the host", input.To_ASCII(0x41) == 0);
#endif
}

void TestKeyCharacter()
{
	InputManagerClass input;
	Check("char: released", input.Key_Character(0x808) == 0);
	Check("char: backspace, enter, escape", input.Key_Character(8) == 8 && input.Key_Character(0x10D) == 13
		&& input.Key_Character(0x21B) == 27);
	Check("char: 0x23 and 0x24", input.Key_Character(0x23) == 0x5C && input.Key_Character(0x24) == 8);
	Check("char: anything else", input.Key_Character(0x41) == 0 && input.Key_Character(9) == 0
		&& input.Key_Character(0x25) == 0 && input.Key_Character(7) == 0);
	input.field_8 = 0x12340071;
	Check("char: key 10 answers field_8's byte", input.Key_Character(10) == 'q' && input.field_8 == 0x12340000);
	input.field_8 = 13;
	Check("char: a carriage return is 0", input.Key_Character(10) == 0 && input.field_8 == 0);
}

int Shift(void *, Point2D * point)
{
	point->X += 100;
	point->Y += 200;
	return 1;
}

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void func_44(int * x, int * y) override
	{
		*x -= 1;
		*y -= 2;
	}
};

void TestMessageHandler()
{
	InputManagerClass input;
	// A handle no window can have, also under Wine, whose handles are
	// shared by every process of the session (0x40 was a live window
	// there whenever enough windows had been made before).
	void * const window = reinterpret_cast<void *>(0xFFF0);
	auto & defaults = Platform_DefaultMessages();
	defaults.clear();
	Check("keydown", input.Message_Handler(window, 0x100, 0x41, 0) && Holds(input, {0x41}));
	Check("keydown: handed on", defaults.size() == 1 && defaults[0].Window == window && defaults[0].Id == 0x100
		&& defaults[0].WParam == 0x41 && defaults[0].LParam == 0);
	Empty(input);
	Check("keydown: a repeat is not put", input.Message_Handler(window, 0x100, 0x41, 0x40000000) && input.Is_Buffer_Empty());
	Check("keydown: scroll lock is not put", input.Message_Handler(window, 0x104, 0x91, 0) && input.Is_Buffer_Empty());
	Check("syskeydown", input.Message_Handler(window, 0x104, 0x12, 0) && Holds(input, {0x12}));
	Empty(input);
	Check("keyup and syskeyup", input.Message_Handler(window, 0x101, 0x41, 0) && input.Message_Handler(window, 0x105, 0x12, 0)
		&& Holds(input, {0x841, 0x812}));
	Empty(input);
	// WM_CHAR only while a message is edited.
	MessageListClass::Instance.IsEdit = false;
	Check("char: not editing", input.Message_Handler(window, 0x102, 0x178, 0) && input.Is_Buffer_Empty());
	MessageListClass::Instance.IsEdit = true;
	Check("char: editing", input.Message_Handler(window, 0x102, 0x178, 0) && Holds(input, {10, 0x78}));
	Empty(input);
	input.field_314 = 0;
	input.field_318 = 255; // 256 minus 255: 1
	Check("char: no room", input.Message_Handler(window, 0x102, 0x78, 0) && input.field_318 == 255);
	MessageListClass::Instance.IsEdit = false;
	Empty(input);
	defaults.clear();
	Check("deadchar: false, not handed on", !input.Message_Handler(window, 0x103, 0x41, 0) && defaults.empty());
	Check("mousemove and wheel: false", !input.Message_Handler(window, 0x200, 0, 0)
		&& !input.Message_Handler(window, 0x20A, 0, 0) && !input.Message_Handler(window, 0xFF, 0, 0) && defaults.empty());

	// The buttons: low and high words of lParam, no screen move without a
	// window.
	long const at = (30 << 16) | 20;
	Check("left down", input.Message_Handler(window, 0x201, 0, at) && Holds(input, {1, 20, 30}));
	Empty(input);
	Check("left up", input.Message_Handler(window, 0x202, 0, at) && Holds(input, {0x801, 20, 30}));
	Empty(input);
	Check("left double", input.Message_Handler(window, 0x203, 0, at) && Holds(input, {1, 20, 30, 0x801, 20, 30}));
	Empty(input);
	Check("right down", input.Message_Handler(window, 0x204, 0, at) && Holds(input, {2, 20, 30}));
	Empty(input);
	Check("right up", input.Message_Handler(window, 0x205, 0, at) && Holds(input, {0x802, 20, 30}));
	Empty(input);
	Check("right double", input.Message_Handler(window, 0x206, 0, at) && Holds(input, {2, 20, 30, 0x802, 20, 30}));
	Empty(input);
	Check("middle down", input.Message_Handler(window, 0x207, 0, at) && Holds(input, {4, 20, 30}));
	Empty(input);
	Check("middle up", input.Message_Handler(window, 0x208, 0, at) && Holds(input, {0x804, 20, 30}));
	Empty(input);
	Check("middle double", input.Message_Handler(window, 0x209, 0, at) && Holds(input, {4, 20, 30, 0x804, 20, 30}));
	Empty(input);
	Check("all handed on", defaults.size() == 9);

	// The high word is unsigned.
	Check("left down: high word", input.Message_Handler(window, 0x201, 0, static_cast<long>(0xFFFF0001u))
		&& Holds(input, {1, 1, 0xFFFF}));
	Empty(input);
	// To the screen, then through the mouse.
	Platform::ClientToScreenHandler = Shift;
	Mouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	Check("left down: screen and mouse", input.Message_Handler(window, 0x201, 0, at) && Holds(input, {1, 119, 228}));
	WWMouseClass::Instance = savedMouse;
	Platform::ClientToScreenHandler = nullptr;
	Empty(input);

	// Left: X only when the button left room. Read 100, written 98: the
	// button fills the ring, X and Y are dropped.
	input.field_314 = 100;
	input.field_318 = 98;
	Check("left: full after the button", input.Message_Handler(window, 0x201, 0, at) && input.field_318 == 99
		&& input.Keycodes_w[98] == 1);
	// 256 minus the distance below 3: nothing.
	input.field_314 = 0;
	input.field_318 = 254;
	Check("left: no room", input.Message_Handler(window, 0x201, 0, at) && input.field_318 == 254);
	Check("middle: no room", input.Message_Handler(window, 0x207, 0, at) && input.field_318 == 254);
	Empty(input);
	// Locked: nothing put, still handed on.
	Unsorted::UserInputLocked = true;
	defaults.clear();
	Check("locked: buttons", input.Message_Handler(window, 0x201, 0, at) && input.Message_Handler(window, 0x207, 0, at)
		&& input.Message_Handler(window, 0x204, 0, at) && input.Is_Buffer_Empty() && defaults.size() == 3);
	Unsorted::UserInputLocked = false;
	defaults.clear();
}

} // namespace

int main()
{
	// The pump runs with a window; the recorder answers no message.
	Game::hWnd = reinterpret_cast<decltype(Game::hWnd)>(0x10);
	W15aPeek::Queue peek([](Platform::Message *, void *, unsigned, unsigned, unsigned) -> int {
			++PeekCalls;
			if (Hook) {
				Hook(PeekCalls);
			}
			return 0;
		});
	TestConstruct();
	TestRing();
	TestCheckAndGet();
	TestKeyStates();
	TestPutKeyMessage();
	TestPutMouseMessage();
	TestToAscii();
	TestKeyCharacter();
	TestMessageHandler();
	Game::hWnd = nullptr;
	if (failures == 0) {
		std::printf("w14m_inputmanager_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
