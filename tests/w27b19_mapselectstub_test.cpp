// MapSelect's stub 0x5AE4F0 (wave 27, w27b19): `xor eax, eax / ret 4`, no
// caller and no vtable slot. Expected values by hand from the disassembly:
// 0 whatever the argument; the screen untouched.
#include "shell/mapselect.h"

#include <climits>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// VERIFIES 0x5AE4F0
void TestStub()
{
	MapSelect screen;
	screen.Set_Pending(Wstring("VOICE"), 45);
	int const results[4] = {screen.Stub_5AE4F0(0), screen.Stub_5AE4F0(1), screen.Stub_5AE4F0(-1),
		screen.Stub_5AE4F0(INT_MIN)};
	Check("stub: 0 for any argument", results[0] == 0 && results[1] == 0 && results[2] == 0 && results[3] == 0);
	Check("stub: the screen untouched", screen.PendingName == "VOICE" && screen.PendingTimer.TimeLeft == 45);
}

} // namespace

int main()
{
	TestStub();
	if (failures == 0) {
		std::printf("w27b19_mapselectstub: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
