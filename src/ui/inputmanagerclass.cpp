#include "ui/inputmanagerclass.h"

#include "runtime/pending.h"

InputManagerClass * InputManagerClass::Instance = nullptr; // 0x87F770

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

// pending 0x5D4D50 Message_Pump() (?)
void Message_Pump()
{
	Pending::Call<void>(0x5D4D50);
}
