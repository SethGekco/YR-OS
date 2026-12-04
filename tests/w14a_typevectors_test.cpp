// The two VectorClass constructors RulesClass's type lists are built with
// (the body of 0x477BE0 again, for VoxelAnimTypeClass and TerrainTypeClass
// pointers) and UnitTypeClass's deleting destructor, converted in wave
// 14a. Expected values by hand from the disassembly.
// VERIFIES 0x67C310
// VERIFIES 0x67C430
// VERIFIES 0x748190
// VERIFIES 0x7472F0 (UnitTypeClass::~UnitTypeClass, the complete form of 0x748190: the same body)
#include "w12a_typerules.h"

#include "terraintype/terraintypeclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimtypeclass.h"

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

// Empty, on a block given, and allocated: as 0x477BE0 (vectorclass_test).
template<class T>
void TestVector(char const * kind)
{
	char what[96];
	VectorClass<T> empty(0);
	std::snprintf(what, sizeof what, "%s: empty", kind);
	Check(what, empty.Items == nullptr && empty.Capacity == 0 && empty.IsInitialized && !empty.IsAllocated);
	T storage[3] = {};
	VectorClass<T> borrowed(3, storage);
	std::snprintf(what, sizeof what, "%s: the block given, not owned", kind);
	Check(what, borrowed.Items == storage && borrowed.Capacity == 3 && borrowed.IsInitialized && !borrowed.IsAllocated);
	VectorClass<T> owned(4);
	std::snprintf(what, sizeof what, "%s: allocated", kind);
	Check(what, owned.Items != nullptr && owned.Capacity == 4 && owned.IsInitialized && owned.IsAllocated);
}

// The deleting destructor: the type leaves UnitTypeClass::Array and is
// announced (the rules forget it).
void TestUnitTypeDelete()
{
	int const before = UnitTypeClass::Array.Count;
	UnitTypeClass * const type = UnitTypeClass::FindOrAllocate("W14ATANK");
	Check("made: in the list", type != nullptr && UnitTypeClass::Array.Count == before + 1
		&& UnitTypeClass::Array.Items[before] == type);
	if (type == nullptr) {
		return;
	}
	RulesClass::Instance->LargeVisceroid = type;
	delete type;
	Check("deleted: out of the list", UnitTypeClass::Array.Count == before);
	Check("deleted: announced (the rules forget it)", RulesClass::Instance->LargeVisceroid == nullptr);
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestVector<VoxelAnimTypeClass const *>("voxel animation types");
	TestVector<TerrainTypeClass const *>("terrain types");
	TestUnitTypeDelete();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
