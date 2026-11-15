// BuildingTypeClass::FindOrAllocateIn over a given list (wave 18, lower
// range): the template copy at 0x466000 that takes the list in EDX.
// Expected values by hand from the disassembly.
// VERIFIES 0x466000
// VERIFIES 0x428F70
#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "w12a_typerules.h"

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

void Test()
{
	int const before = BuildingTypeClass::Array.Count;
	BuildingTypeClass * const power = new BuildingTypeClass("W18LPOWR");
	BuildingTypeClass * const barracks = new BuildingTypeClass("W18LBARR");
	// A list of the test's own that holds only the barracks.
	DynamicVectorClass<BuildingTypeClass *> own;
	own.AddItem(barracks);

	Check("<none> and none", BuildingTypeClass::FindOrAllocateIn("<None>", own) == nullptr
		&& BuildingTypeClass::FindOrAllocateIn("NONE", own) == nullptr
		&& BuildingTypeClass::Array.Count == before + 2);
	Check("found in the list, any case", BuildingTypeClass::FindOrAllocateIn("w18lbarr", own) == barracks
		&& BuildingTypeClass::Array.Count == before + 2);
	Check("the global list", BuildingTypeClass::FindOrAllocateIn("W18LPOWR", BuildingTypeClass::Array) == power);
	// Not in the given list: a new type is made (it joins Array, not the
	// list), although Array holds one of that name.
	BuildingTypeClass * const made = BuildingTypeClass::FindOrAllocateIn("w18lpowr", own);
	Check("made though Array has it", made != nullptr && made != power && std::strcmp(made->ID, "w18lpowr") == 0
		&& BuildingTypeClass::Array.Count == before + 3 && BuildingTypeClass::Array.Items[before + 2] == made
		&& own.Count == 1);

	delete made;
	delete barracks;
	delete power;
	Check("all gone", BuildingTypeClass::Array.Count == before);
}

// AnimTypeClass's copy (0x428F70): the same steps.
void TestAnim()
{
	int const before = AnimTypeClass::Array.Count;
	AnimTypeClass * const boom = new AnimTypeClass("W18LBOOM");
	AnimTypeClass * const smoke = new AnimTypeClass("W18LSMOK");
	DynamicVectorClass<AnimTypeClass *> own;
	own.AddItem(smoke);

	Check("anim: <none> and none", AnimTypeClass::FindOrAllocateIn("<NONE>", own) == nullptr
		&& AnimTypeClass::FindOrAllocateIn("None", own) == nullptr && AnimTypeClass::Array.Count == before + 2);
	Check("anim: found in the list", AnimTypeClass::FindOrAllocateIn("w18lsmok", own) == smoke);
	Check("anim: the global list", AnimTypeClass::FindOrAllocateIn("W18LBOOM", AnimTypeClass::Array) == boom);
	AnimTypeClass * const made = AnimTypeClass::FindOrAllocateIn("W18LBOOM", own);
	Check("anim: made though Array has it", made != nullptr && made != boom && AnimTypeClass::Array.Count == before + 3
		&& AnimTypeClass::Array.Items[before + 2] == made && own.Count == 1);
	delete made;
	delete smoke;
	delete boom;
	Check("anim: all gone", AnimTypeClass::Array.Count == before);
}

} // namespace

int main()
{
	RulesToTheEnd(); // the type destructor tells the rules
	Test();
	TestAnim();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_findoralloc: all passed\n");
	return 0;
}
