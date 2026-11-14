// VERIFIES 0x7177C0
// VERIFIES 0x7177E0
// VERIFIES 0x7177C0 (TechnoTypeClass::GetWeapon) and 0x7177E0
// (GetEliteWeapon). Expected values read off the pseudocode (slot address =
// base + 0x1C * index).
#include "buildingtype/buildingtypeclass.h"
#include "w12a_typerules.h"

#include <cstdio>

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	int failures = 0;
	// TechnoTypeClass is abstract; a building type stands in for it.
	static BuildingTypeClass type;
	if (type.GetWeapon(0) != &type.Weapon[0] || type.GetWeapon(3) != &type.Weapon[3]
	    || type.GetWeapon(17) != &type.Weapon[17]) {
		std::printf("FAIL GetWeapon\n");
		++failures;
	}
	if (type.GetEliteWeapon(0) != &type.EliteWeapon[0] || type.GetEliteWeapon(17) != &type.EliteWeapon[17]) {
		std::printf("FAIL GetEliteWeapon\n");
		++failures;
	}
	// The stride is 0x1C in the executable; here it is the host's sizeof.
	if (reinterpret_cast<char *>(type.GetWeapon(2)) - reinterpret_cast<char *>(type.GetWeapon(0))
	    != static_cast<long>(2 * sizeof(WeaponStruct))) {
		std::printf("FAIL weapon slot stride\n");
		++failures;
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
