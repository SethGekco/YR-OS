// CRCEngine's constructor from a starting value (wave 21a, foundation
// pass): the value stored as it is, nothing staged. Expected values by
// hand from the disassembly of 0x52AEC0 (three stores: the value, 0, 0).
// VERIFIES 0x52AEC0
#include "runtime/crc.h"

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

} // namespace

int main()
{
	CRCEngine started(0x12345678u);
	Check("the value as given, nothing staged", started() == 0x12345678u);
	CRCEngine zero(0);
	CRCEngine plain;
	Check("started from 0: the same as the default engine over a name",
		zero("RULES", 5) == plain("RULES", 5));
	CRCEngine fromValue(0xDEADBEEFu);
	CRCEngine other(0xDEADBEEFu);
	Check("a whole word folds the same from the same start", fromValue("abcd", 4) == other("abcd", 4)
		&& fromValue() != 0xDEADBEEFu);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
