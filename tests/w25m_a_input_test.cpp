// VERIFIES 0x54EE50 (InputManagerClass::Empty)
// VERIFIES 0x54EFC0 (InputManagerClass::Is_Mouse_Key)
// VERIFIES 0x54EFF0 (InputManagerClass::Is_Character_Key)
// VERIFIES 0x54F3D0 (InputManagerClass::Put_Character_Message)
// VERIFIES 0x54F610 (InputManagerClass::Get_Element)
// VERIFIES 0x54F6F0 (InputManagerClass::Pump_Unless_Full)
//
// The input manager's code found between the functions (wave 25b, middle
// range). Expected values by hand from the disassembly. Put_Key_Message
// (0x54F200, verified in w14m_inputmanager_test.cpp) runs for real; the
// message pump (0x5D4D50) runs with a window and peeks through the
// recorder of tests/w15a_peek.h (no message), counted by MessagePumpCount.
#include "w15a_peek.h"

#include "game/globals.h"
#include "ui/inputmanagerclass.h"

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

void TestKeys()
{
	InputManagerClass::Empty();
	Check("mouse keys: 1, 4, 2 by the low byte", InputManagerClass::Is_Mouse_Key(1) && InputManagerClass::Is_Mouse_Key(4)
		&& InputManagerClass::Is_Mouse_Key(2) && InputManagerClass::Is_Mouse_Key(0x801)
		&& InputManagerClass::Is_Mouse_Key(0x304));
	Check("mouse keys: not others", !InputManagerClass::Is_Mouse_Key(3) && !InputManagerClass::Is_Mouse_Key(0)
		&& !InputManagerClass::Is_Mouse_Key(10) && !InputManagerClass::Is_Mouse_Key(0x100));
	Check("character key: 10 by the low byte", InputManagerClass::Is_Character_Key(10)
		&& InputManagerClass::Is_Character_Key(0x90A) && !InputManagerClass::Is_Character_Key(11)
		&& !InputManagerClass::Is_Character_Key(0));
}

void TestQueue()
{
	InputManagerClass input;
	// A character: key 10 then the character.
	Check("character: queued", input.Put_Character_Message('q') && input.field_318 == 2
		&& input.Keycodes_w[0] == 10 && input.Keycodes_w[1] == 'q');
	// Taken back word by word.
	Check("get element: key 10", input.Get_Element() == 10 && input.field_314 == 1);
	Check("get element: the character", input.Get_Element() == 'q' && input.field_314 == 2);
	Check("get element: empty, 0", input.Get_Element() == 0 && input.field_314 == 2);

	// Locked input: true, nothing queued.
	Unsorted::UserInputLocked = true;
	Check("character: locked, true and nothing", input.Put_Character_Message('z') && input.field_318 == 2);
	Unsorted::UserInputLocked = false;

	// Room for one word only: false, nothing queued.
	input.field_314 = 0;
	input.field_318 = 255;
	Check("character: no room for two, false", !input.Put_Character_Message('z') && input.field_318 == 255);
	// Room for two words: key 10 fills the last slot, the character finds
	// the queue full (the ring holds 255 words) and is dropped; true.
	input.field_318 = 254;
	Check("character: key 10 fits, the character dropped", input.Put_Character_Message('y') && input.field_318 == 255
		&& input.Keycodes_w[254] == 10);

	// The ring wraps at 256.
	input.field_314 = 255;
	input.Keycodes_w[255] = 0x1234;
	input.field_318 = 0;
	Check("get element: the ring wraps", input.Get_Element() == 0x1234 && input.field_314 == 0);
}

void TestPump()
{
	InputManagerClass input;
	int const before = MessagePumpCount;
	input.Pump_Unless_Full();
	Check("pump: not full, once", MessagePumpCount == before + 1);
	input.field_314 = 5;
	input.field_318 = 4;
	input.Pump_Unless_Full();
	Check("pump: full, not", MessagePumpCount == before + 1);
	input.field_314 = 0;
	input.field_318 = 255;
	input.Pump_Unless_Full();
	Check("pump: full across the wrap, not", MessagePumpCount == before + 1);
}

} // namespace

int main()
{
	Game::hWnd = reinterpret_cast<decltype(Game::hWnd)>(0x10);
	W15aPeek::Queue peek([](Platform::Message *, void *, unsigned, unsigned, unsigned) -> int { return 0; });
	TestKeys();
	TestQueue();
	TestPump();
	Game::hWnd = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
