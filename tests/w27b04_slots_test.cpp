// Two runs of one-line slots, table-driven. Expected values by hand from
// the disassembly:
// - WhatAmI (slot 11), `mov eax, N; ret`: AlphaShapeClass 0x3E (0x420D80),
//   AnimClass 4 (0x426580), AnimTypeClass 5 (0x428E50), BuildingLightClass
//   0x13 (0x4370B0), BombClass 0x44 (0x4393E0).
// - ObjectClass's entries every object class without an override shares
//   (the vtables of ObjectClass, AnimClass, BuildingLightClass, MissionClass
//   and others): DrawBehind (slot 67, 0x426440) a lone `ret 8`, Destroy
//   (slot 92, 0x4264A0) a lone `ret`, IsCellOccupied (slot 107, 0x4264C0)
//   `xor eax, eax; ret 0x14`, GetRemapColour (slot 121, 0x426520)
//   `xor eax, eax; ret`: nothing written, 0 and null answered.
#include "fakes.h"
#include "w12a_typerules.h"

#include "alphashape/alphashapeclass.h"
#include "animtype/animtypeclass.h"
#include "bomb/bombclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestWhatAmI()
{
	AlphaShapeClass shape;
	FakeAnim anim;
	AnimTypeClass animType;
	FakeBuildingLight light;
	BombClass bomb;
	struct Row
	{
		char const * Name;
		AbstractClass const * Object;
		int Expected;
		AbstractType Qualified;
	};
	Row const rows[] = {
		{"AlphaShapeClass", &shape, 0x3E, shape.AlphaShapeClass::WhatAmI()},
		{"AnimClass", &anim, 4, anim.AnimClass::WhatAmI()},
		{"AnimTypeClass", &animType, 5, animType.AnimTypeClass::WhatAmI()},
		{"BuildingLightClass", &light, 0x13, light.BuildingLightClass::WhatAmI()},
		{"BombClass", &bomb, 0x44, bomb.BombClass::WhatAmI()},
	};
	for (Row const & row : rows) {
		char what[96];
		std::snprintf(what, sizeof what, "WhatAmI of %s is 0x%X", row.Name, row.Expected);
		Check(what, static_cast<int>(row.Object->WhatAmI()) == row.Expected
			&& static_cast<int>(row.Qualified) == row.Expected);
	}
}

// One object's bytes before and after its four slots were called through
// ObjectClass's vtable, and their answers.
template<class T>
void ObjectSlots(char const * name, T & object)
{
	std::vector<unsigned char> before(sizeof(T));
	std::memcpy(before.data(), static_cast<void const *>(&object), sizeof(T));
	ObjectClass & slots = object;
	Point2D const where{12, 34};
	RectangleStruct const bounds{1, 2, 3, 4};
	slots.DrawBehind(&where, &bounds);
	slots.DrawBehind(nullptr, nullptr);
	slots.Destroy();
	CellClass cell;
	int const occupied = slots.IsCellOccupied(&cell, FacingType::South, 3, &cell, true);
	int const nothing = slots.IsCellOccupied(nullptr, FacingType::North, -1, nullptr, false);
	LightConvertClass * const remap = slots.GetRemapColour();
	char what[96];
	std::snprintf(what, sizeof what, "%s: IsCellOccupied 0, GetRemapColour null", name);
	Check(what, occupied == 0 && nothing == 0 && remap == nullptr);
	std::snprintf(what, sizeof what, "%s: nothing written", name);
	Check(what, std::memcmp(before.data(), static_cast<void const *>(&object), sizeof(T)) == 0);
}

void TestObjectSlots()
{
	FakeObject object;
	object.Location = CoordStruct{1, 2, 3};
	object.Health = 77;
	ObjectSlots("ObjectClass", object);
	FakeAnim anim;
	anim.Location = CoordStruct{4, 5, 6};
	ObjectSlots("AnimClass", anim);
	FakeBuildingLight light;
	ObjectSlots("BuildingLightClass", light);
	FakeMission mission;
	ObjectSlots("MissionClass", mission);

	// By their qualified names.
	Point2D const where{0, 0};
	RectangleStruct const bounds{0, 0, 0, 0};
	object.ObjectClass::DrawBehind(&where, &bounds);
	object.ObjectClass::Destroy();
	Check("ObjectClass: qualified answers", object.ObjectClass::IsCellOccupied(nullptr, FacingType::East, 0, nullptr, false) == 0
		&& object.ObjectClass::GetRemapColour() == nullptr && object.Health == 77);
}

} // namespace

int main()
{
	RulesToTheEnd();
	// VERIFIES 0x420D80
	// VERIFIES 0x426580
	// VERIFIES 0x428E50
	// VERIFIES 0x4370B0
	// VERIFIES 0x4393E0
	TestWhatAmI();
	// VERIFIES 0x426440
	// VERIFIES 0x4264A0
	// VERIFIES 0x4264C0
	// VERIFIES 0x426520
	TestObjectSlots();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
