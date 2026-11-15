// The kind named by a string (wave 18, lower range): the reverse look-up of
// the RTTI name table at 0x816EE0. Expected values by hand from the table
// as it stands in the executable (read with a dump of 0x816EE0).
// VERIFIES 0x40DCE0
#include "abstract/abstractclass.h"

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

void Test()
{
	Check("unit", AbstractClass::GetRTTIType("Unit") == AbstractType::Unit);
	Check("case-insensitive", AbstractClass::GetRTTIType("bUiLdInGtYpE") == AbstractType::BuildingType);
	Check("the last entry", AbstractClass::GetRTTIType("DiskLaser") == static_cast<AbstractType>(73));
	// Temporal (70) is listed before RadSite (69): both still found.
	Check("temporal", AbstractClass::GetRTTIType("TEMPORAL") == static_cast<AbstractType>(70));
	Check("radsite", AbstractClass::GetRTTIType("radsite") == static_cast<AbstractType>(69));
	Check("<none> is None", AbstractClass::GetRTTIType("<NONE>") == AbstractType::None);
	Check("unknown is None", AbstractClass::GetRTTIType("Unknown") == AbstractType::None
		&& AbstractClass::GetRTTIType("") == AbstractType::None
		&& AbstractClass::GetRTTIType("Units") == AbstractType::None);
	// The round trip through GetRTTIName for every listed kind.
	bool round = true;
	for (int kind = 1; kind <= 73; ++kind) {
		char const * const name = AbstractClass::GetRTTIName(static_cast<AbstractType>(kind));
		round = round && AbstractClass::GetRTTIType(name) == static_cast<AbstractType>(kind);
	}
	Check("round trip 1 .. 73", round);
}

} // namespace

int main()
{
	Test();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_rttitype: all passed\n");
	return 0;
}
