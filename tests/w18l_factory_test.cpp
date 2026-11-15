// FactoryClass (wave 18, lower range): whether a line is on hold. Expected
// values by hand from the disassembly (the byte at +0x5C).
// VERIFIES 0x4C9C50
#include "factory/factoryclass.h"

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

void TestIsOnHold()
{
	FactoryClass * const factory = new FactoryClass;
	Check("on hold: a new line is not", !factory->IsOnHold());
	factory->OnHold = true;
	Check("on hold: held", factory->IsOnHold());
	factory->OnHold = false;
	Check("on hold: resumed", !factory->IsOnHold());
	delete factory;
}

} // namespace

int main()
{
	TestIsOnHold();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_factory: all passed\n");
	return 0;
}
