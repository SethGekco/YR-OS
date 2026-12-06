// InputManagerClass::DoSomething (0x54F720). Expected values by hand from
// the disassembly: the message pump (0x5D4D50) runs first unless the queue
// is full ((write + 1) as a signed remainder of 256 equals the read
// position); then the read position becomes the write position; then the
// pump runs again (the test (write + 1) mod 256 against write never
// fails), and the read position becomes the write position once more, read
// again after that pump. The pump runs with a window and peeks through the
// recorder of tests/w15a_peek.h (no message: one peek per pump); the
// recorder moves the write position as a key arriving during a pump would
// and notes the read position each pump saw.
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

InputManagerClass * input = nullptr;
int pumps = 0;
int seenRead[4] = {};
int writeAfter[4] = {};

// VERIFIES 0x54F720
void TestDoSomething()
{
	static InputManagerClass manager;
	input = &manager;
	W15aPeek::Queue peek([](Platform::Message *, void *, unsigned, unsigned, unsigned) -> int {
		if (pumps < 4) {
			seenRead[pumps] = input->field_314;
			input->field_318 = writeAfter[pumps];
		}
		++pumps;
		return 0;
	});

	// Not full: two pumps; the second sees the write position the first
	// left; the read position ends at the write position the second left.
	manager.field_314 = 3;
	manager.field_318 = 7;
	pumps = 0;
	writeAfter[0] = 9;
	writeAfter[1] = 11;
	int const before = MessagePumpCount;
	manager.DoSomething();
	Check("not full: two pumps", pumps == 2 && MessagePumpCount == before + 2);
	Check("not full: the first pump sees the old read position", seenRead[0] == 3);
	Check("not full: the second sees the write position read after the first", seenRead[1] == 9);
	Check("not full: read = write after the second pump", manager.field_314 == 11 && manager.field_318 == 11);

	// Full: only the second pump.
	manager.field_314 = 5;
	manager.field_318 = 4;
	pumps = 0;
	writeAfter[0] = 6;
	manager.DoSomething();
	Check("full: one pump", pumps == 1);
	Check("full: the pump sees read = write", seenRead[0] == 4);
	Check("full: read = the write position after the pump", manager.field_314 == 6 && manager.field_318 == 6);

	// Full across the wrap (write 255, read 0).
	manager.field_314 = 0;
	manager.field_318 = 255;
	pumps = 0;
	writeAfter[0] = 255;
	manager.DoSomething();
	Check("full across the wrap: one pump", pumps == 1 && seenRead[0] == 255 && manager.field_314 == 255);

	// Write 255, read 1: not full (the next position is 0).
	manager.field_314 = 1;
	manager.field_318 = 255;
	pumps = 0;
	writeAfter[0] = 255;
	writeAfter[1] = 0;
	manager.DoSomething();
	Check("write 255, read 1: two pumps", pumps == 2 && seenRead[0] == 1 && seenRead[1] == 255
		&& manager.field_314 == 0 && manager.field_318 == 0);

	// Empty (read = write): not full, two pumps.
	manager.field_314 = 20;
	manager.field_318 = 20;
	pumps = 0;
	writeAfter[0] = 20;
	writeAfter[1] = 20;
	manager.DoSomething();
	Check("empty: two pumps, nothing moved", pumps == 2 && manager.field_314 == 20 && manager.field_318 == 20);
}

} // namespace

int main()
{
	Game::hWnd = reinterpret_cast<decltype(Game::hWnd)>(0x10);
	TestDoSomething();
	Game::hWnd = nullptr;
	if (failures == 0) {
		std::printf("w27b15 input DoSomething: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
