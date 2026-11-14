// Name look-ups of the upper range (wave 14b): WarheadTypeClass::Find and
// the armor type index. Expected values by hand from the disassembly.
// VERIFIES 0x75E4A0
// VERIFIES 0x772A50
#include "types/warheadtypeclass.h"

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

void TestWarheadFind()
{
	// Never freed: a type's destructor tells the game about the pointer.
	WarheadTypeClass & ap = *new WarheadTypeClass;
	WarheadTypeClass & he = *new WarheadTypeClass;
	WarheadTypeClass & twin = *new WarheadTypeClass;
	std::strcpy(ap.ID, "AP");
	std::strcpy(he.ID, "HE");
	std::strcpy(twin.ID, "he");
	WarheadTypeClass * items[3] = {&ap, &he, &twin};
	auto & array = WarheadTypeClass::Array;
	WarheadTypeClass ** const savedItems = array.Items;
	int const savedCount = array.Count;
	array.Items = items;
	array.Count = 3;
	Check("find: case ignored", WarheadTypeClass::Find("ap") == &ap);
	Check("find: the first of two equal names", WarheadTypeClass::Find("He") == &he);
	Check("find: none", WarheadTypeClass::Find("Super") == nullptr);
	Check("find: \"none\" is a name like any other", WarheadTypeClass::Find("none") == nullptr);
	array.Count = 0;
	Check("find: an empty array", WarheadTypeClass::Find("AP") == nullptr);
	array.Items = savedItems;
	array.Count = savedCount;
}

void TestArmor()
{
	char const * const names[11] = {"none", "flak", "plate", "light", "medium", "heavy", "wood", "steel", "concrete",
		"special_1", "special_2"};
	bool all = true;
	for (int i = 0; i < 11; ++i) {
		all = all && ArmorType_FindIndex(names[i]) == i;
	}
	Check("armor: the eleven names", all);
	Check("armor: case ignored", ArmorType_FindIndex("Concrete") == 8 && ArmorType_FindIndex("SPECIAL_2") == 10);
	Check("armor: unknown is 0", ArmorType_FindIndex("special_3") == 0 && ArmorType_FindIndex("") == 0);
	Check("armor: null is 0", ArmorType_FindIndex(nullptr) == 0);
}

} // namespace

int main()
{
	TestWarheadFind();
	TestArmor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
