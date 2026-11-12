#include "ui/inputmanagerclass.h"

#include "platform/keyboard.h"
#include "runtime/pending.h"

InputManagerClass * InputManagerClass::Instance = nullptr; // 0x87F770
int KeyStateMode = 0;                   // 0xAA0444
short RecordedKeyStates[256] = {};      // 0xAA0168

namespace {

// (index + 1) modulo 256 as the executable computes it: `and 0x800000FF`
// and the fix-up for a negative value, a signed remainder (the increment
// wraps as in 32-bit arithmetic).
int Next_Position(int index)
{
	return static_cast<int>(static_cast<unsigned>(index) + 1u) % 256;
}

} // namespace

// gamemd 0x54F720 InputManagerClass::DoSomething()
void InputManagerClass::DoSomething()
{
	if (Next_Position(field_318) != field_314) { // +0x318, +0x314
		Message_Pump(); // 0x5D4D50
	}
	int const written = field_318;
	field_314 = written;
	// Always true.
	if (Next_Position(written) != written) {
		Message_Pump();
	}
	field_314 = field_318;
}

// gamemd 0x53EC90 Get_Key_State(unsigned) (?)
short Get_Key_State(unsigned key)
{
	if (KeyStateMode == 0) { // 0xAA0444
		// GetAsyncKeyState takes the whole register.
		return Platform::Keyboard_GetAsyncKeyState(static_cast<int>(key));
	}
	return RecordedKeyStates[key & 0xFF]; // 0xAA0168
}

// gamemd 0x54F5C0 InputManagerClass::IsKeyPressed(int)
bool InputManagerClass::IsKeyPressed(int key)
{
	unsigned code = static_cast<unsigned>(key) & 0xFF;
	if ((code == 1 || code == 2) && Platform::Keyboard_GetSwapButtonMetric() == 1) { // GetSystemMetrics(SM_SWAPBUTTON)
		code = code == 1 ? 2 : 1;
	}
	return Get_Key_State(code & 0xFFFF) != 0; // 0x53EC90
}

// pending 0x5D4D50 Message_Pump() (?)
void Message_Pump()
{
	Pending::Call<void>(0x5D4D50);
}
