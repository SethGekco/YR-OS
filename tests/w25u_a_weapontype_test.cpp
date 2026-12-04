// The weapon type's plain destructor 0x771F50 (wave 25b, the code between
// the functions: the deleting destructor 0x7730F0 holds the same body in
// line). The type leaves Array, the later ones move up. Expected values by
// hand from the pseudocode.
// VERIFIES 0x771F50
#include "rules/rulesclass.h"
#include "types/weapontypeclass.h"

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
	// The destructor tells the rules a type expired (0x7258D0): a rules
	// object must be there.
	static RulesClass rules;
	RulesClass::Instance = &rules;
	int const before = WeaponTypeClass::Array.Count;
	WeaponTypeClass * const first = new WeaponTypeClass;
	WeaponTypeClass * const second = new WeaponTypeClass;
	WeaponTypeClass::Array.AddItem(first);
	WeaponTypeClass::Array.AddItem(second);
	Check("made: both listed", WeaponTypeClass::Array.Count == before + 2
		&& WeaponTypeClass::Array.Items[before] == first && WeaponTypeClass::Array.Items[before + 1] == second);
	delete first;
	Check("destroyed: out of Array, the next moved up", WeaponTypeClass::Array.Count == before + 1
		&& WeaponTypeClass::Array.Items[before] == second);
	delete second;
	Check("destroyed: both gone", WeaponTypeClass::Array.Count == before);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25u_a_weapontype: all checks passed\n");
	return 0;
}
