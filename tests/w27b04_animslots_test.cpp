// AnimClass's small slots and AnimTypeClass::GetArrayIndex, called by their
// qualified names and through the vtable. Expected values by hand from the
// disassembly:
// - GetYSort (slot 46, 0x422BC0): a direct call of ObjectClass's GetYSort
//   (0x5F6BD0) plus the word at +0x104 (YSortAdjust).
// - GetFoundationData (slot 66, 0x4238D0): a function-local static at
//   0x89A160 set to 0x7FFF7FFF (X and Y 0x7FFF) the first time only (guard
//   bit 0 of 0x89A190), its address answered whatever the argument.
// - InWhichLayer (slot 30, 0x424CB0): 2 (Ground) with an owner object
//   (+0xCC), else the type's Layer (+0xC8, +0x364), else 3 (Air).
// - GetEnd (slot 123, 0x425510): the type's End (+0x2C0), unchecked.
// - GetType (slot 34, 0x425520): the word at +0xC8.
// - GetZ (slot 116, 0x425630): Location.Z (+0xA4), plus the owner object's
//   own Location.Z read as a field (no call) when there is one.
// - AnimTypeClass::GetArrayIndex (slot 16, 0x428E60): the word at +0x294.
#include "fakes.h"
#include "w12a_typerules.h"

#include "animtype/animtypeclass.h"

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

// An object to follow whose slots answer other than its fields: an
// animation that reads the field shows it did not ask.
class Followed : public FakeObject
{
public:
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		*result = CoordStruct{-1, -2, -3};
		return result;
	}
	int GetZ() const override { return 99999; }
};

void TestYSort()
{
	FakeAnim anim;
	anim.Location = CoordStruct{700, 300, 50};
	int const base = anim.ObjectClass::GetYSort();
	anim.YSortAdjust = -7;
	Check("ysort: ObjectClass's key plus YSortAdjust", anim.AnimClass::GetYSort() == base - 7);
	anim.YSortAdjust = 1000;
	ObjectClass const & object = anim;
	Check("ysort: slot 46", object.GetYSort() == base + 1000);
	anim.Location = CoordStruct{1700, 300, 50};
	int const moved = anim.ObjectClass::GetYSort();
	Check("ysort: the base follows the object", anim.AnimClass::GetYSort() == moved + 1000);
}

void TestFoundation()
{
	FakeAnim anim;
	FakeAnim other;
	CellStruct * const first = anim.AnimClass::GetFoundationData(false);
	Check("foundation: one terminator", first != nullptr && first[0].X == 0x7FFF && first[0].Y == 0x7FFF);
	ObjectClass const & object = other;
	Check("foundation: the same static for any argument and any animation",
		anim.AnimClass::GetFoundationData(true) == first && object.GetFoundationData(false) == first
		&& object.GetFoundationData(true) == first);
	// Set the first time only: a change made through the answer stays.
	first[0].X = 5;
	Check("foundation: not set again", anim.AnimClass::GetFoundationData(false)[0].X == 5);
	first[0].X = 0x7FFF;
}

void TestLayerTypeEndZ()
{
	AnimTypeClass type;
	FakeAnim anim;
	ObjectClass const & object = anim;
	Check("layer: no owner, no type: Air (3)", static_cast<int>(anim.AnimClass::InWhichLayer()) == 3
		&& static_cast<int>(object.InWhichLayer()) == 3);
	Check("type: none", anim.AnimClass::GetType() == nullptr && object.GetType() == nullptr);

	anim.Type = &type;
	type.Layer = Layer::Top;
	Check("layer: the type's", static_cast<int>(anim.AnimClass::InWhichLayer()) == 4);
	type.Layer = Layer::None;
	Check("layer: the type's, any value", static_cast<int>(object.InWhichLayer()) == -1);
	Check("type: the field (slot 34)", anim.AnimClass::GetType() == &type && object.GetType() == &type);

	type.End = 31;
	AnimClass const & base = anim;
	Check("end: the type's", anim.AnimClass::GetEnd() == 31 && base.GetEnd() == 31);
	type.End = -1;
	Check("end: -1 as it is", anim.AnimClass::GetEnd() == -1);

	anim.Location = CoordStruct{10, 20, 30};
	Check("z: free-standing, the field", anim.AnimClass::GetZ() == 30 && object.GetZ() == 30);

	Followed owner;
	owner.Location = CoordStruct{100, 200, -45};
	anim.OwnerObject = &owner;
	type.Layer = Layer::Top;
	Check("layer: an owner object wins over the type: Ground (2)",
		static_cast<int>(anim.AnimClass::InWhichLayer()) == 2);
	anim.Type = nullptr;
	Check("layer: an owner object without a type: Ground (2)", static_cast<int>(object.InWhichLayer()) == 2);
	anim.Type = &type;
	Check("z: plus the owner's Location.Z, not its slots", anim.AnimClass::GetZ() == -15 && object.GetZ() == -15);
	anim.OwnerObject = nullptr;
	anim.Type = nullptr;
}

void TestArrayIndex()
{
	AnimTypeClass type;
	AbstractClass const & slot = type;
	type.ArrayIndex = 9;
	Check("array index: the field", type.AnimTypeClass::GetArrayIndex() == 9 && slot.GetArrayIndex() == 9);
	type.ArrayIndex = -1;
	Check("array index: -1 as it is", slot.GetArrayIndex() == -1);
}

} // namespace

int main()
{
	RulesToTheEnd();
	// VERIFIES 0x422BC0
	TestYSort();
	// VERIFIES 0x4238D0
	TestFoundation();
	// VERIFIES 0x424CB0
	// VERIFIES 0x425510
	// VERIFIES 0x425520
	// VERIFIES 0x425630
	TestLayerTypeEndZ();
	// VERIFIES 0x428E60
	TestArrayIndex();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
