// Name lookups of 0x401000..0x4FFFFF no caller reaches (wave 25b, lower
// range): the warhead, projectile and animation types' IDs by index, the
// categories' long names and the edges' names by index, and the bullet's
// homing test. The building type's outside cells by shape and the largest
// drain of a list. Expected values by hand from the disassembly.
// VERIFIES 0x40F5C0
// VERIFIES 0x46C4D0
// VERIFIES 0x427C90
// VERIFIES 0x473940
// VERIFIES 0x48DBC0
// VERIFIES 0x46B030
// VERIFIES 0x465550
// VERIFIES 0x465930
#include "fakes.h"
#include "w12a_typerules.h"

#include "animtype/animtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "rules/nametables.h"
#include "runtime/fixes.h"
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

// The index of `type` in `array`, added at the end when the constructor
// did not put it there.
template<class T>
int IndexIn(DynamicVectorClass<T *> & array, T * type)
{
	for (int i = 0; i < array.Count; ++i) {
		if (array.Items[i] == type) {
			return i;
		}
	}
	array.AddItem(type);
	return array.Count - 1;
}

bool Same(char const * a, char const * b)
{
	return a != nullptr && b != nullptr && std::strcmp(a, b) == 0;
}

void TestTypes()
{
	WarheadTypeClass & warhead = *new WarheadTypeClass("W25LHEAD");
	int const w = IndexIn(WarheadTypeClass::Array, &warhead);
	Check("warhead: its ID", Same(WarheadTypeClass::NameOf(w), "W25LHEAD"));
	Check("warhead: -1, the count, beyond: null", WarheadTypeClass::NameOf(-1) == nullptr
		&& WarheadTypeClass::NameOf(WarheadTypeClass::Array.Count) == nullptr
		&& WarheadTypeClass::NameOf(-2) == nullptr);

	BulletTypeClass & bullet = *new BulletTypeClass("W25LBULLET");
	int const b = IndexIn(BulletTypeClass::Array, &bullet);
	Check("projectile: its ID", Same(BulletTypeClass::NameOf(b), "W25LBULLET"));
	Check("projectile: the count, -1: null", BulletTypeClass::NameOf(BulletTypeClass::Array.Count) == nullptr
		&& BulletTypeClass::NameOf(-1) == nullptr);

	AnimTypeClass & anim = *new AnimTypeClass("W25LANIM");
	int const a = IndexIn(AnimTypeClass::Array, &anim);
	Check("animation: its ID", Same(AnimTypeClass::NameOf(a), "W25LANIM"));
	Check("animation: above the count, -1: empty", Same(AnimTypeClass::NameOf(AnimTypeClass::Array.Count + 1), "")
		&& Same(AnimTypeClass::NameOf(-1), ""));
	if constexpr (Fixes::Enabled) {
		Check("FIX animation: the count itself, empty", Same(AnimTypeClass::NameOf(AnimTypeClass::Array.Count), ""));
	}

	static BulletTypeClass homing;
	static TypedFakeBullet shot;
	shot.Type = &homing;
	homing.ROT = 1;
	Check("bullet: ROT 1 homes", shot.BulletClass::IsHoming());
	homing.ROT = 0;
	Check("bullet: ROT 0 does not", !shot.BulletClass::IsHoming());
	homing.ROT = -3;
	Check("bullet: a negative ROT does not", !shot.BulletClass::IsHoming());
	shot.Type = nullptr;
}

void TestTables()
{
	Check("category: long names", Same(NameTables::CategoryLongName(0), "Soldier")
		&& Same(NameTables::CategoryLongName(3), "Recon Vehicle")
		&& Same(NameTables::CategoryLongName(10), "Air Transport"));
	Check("category: outside", Same(NameTables::CategoryLongName(11), "<none>")
		&& Same(NameTables::CategoryLongName(-1), "<none>"));
	Check("edges", Same(NameTables::EdgeName(0), "North") && Same(NameTables::EdgeName(4), "Air")
		&& Same(NameTables::EdgeName(5), "None") && Same(NameTables::EdgeName(-1), "None"));
}

void TestBuildingTypes()
{
	BuildingTypeClass & type = *new BuildingTypeClass;
	type.Shape = Foundation::_2x2;
	Check("outside cells: 2x2", type.GetOutsideCells() == BuildingTypeClass::FoundationOutsideCells[3]);
	type.Shape = Foundation::_3x3;
	Check("outside cells: 3x3", type.GetOutsideCells() == BuildingTypeClass::FoundationOutsideCells[6]);
	type.Shape = Foundation::_3x3Refinery;
	Check("outside cells: the refinery takes 3x3's", type.GetOutsideCells() == BuildingTypeClass::FoundationOutsideCells[6]);
	type.Shape = Foundation::_4x2;
	Check("outside cells: 4x2", type.GetOutsideCells() == BuildingTypeClass::FoundationOutsideCells[8]);
	type.Shape = Foundation::_0x0;
	Check("outside cells: 0x0, the last list", type.GetOutsideCells() == BuildingTypeClass::FoundationOutsideCells[21]);

	BuildingTypeClass & small = *new BuildingTypeClass;
	BuildingTypeClass & large = *new BuildingTypeClass;
	BuildingTypeClass & giving = *new BuildingTypeClass;
	small.Drain = 5;
	large.Drain = 20;
	giving.Drain = -3;
	DynamicVectorClass<BuildingTypeClass *> types;
	Check("max drain: no types, 0", BuildingTypeClass::MaxDrain(types) == 0);
	types.AddItem(&giving);
	Check("max drain: none above 0, 0", BuildingTypeClass::MaxDrain(types) == 0);
	types.AddItem(&small);
	types.AddItem(&large);
	types.AddItem(&small);
	Check("max drain: the largest", BuildingTypeClass::MaxDrain(types) == 20);
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestTypes();
	TestTables();
	TestBuildingTypes();
	if (failures == 0) {
		std::printf("w25l_names: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
