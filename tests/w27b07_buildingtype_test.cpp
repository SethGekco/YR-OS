// BuildingTypeClass slots of wave 27, batch b07. Expected values by hand
// from the disassembly:
// - 0x465D90 (slot 11): `mov eax, 7`, BuildingType.
// - 0x465DB0 (slot 16): the dword at +0xDF8 (ArrayIndex).
// - 0x45EC20 (slot 36): FoundationData (+0xDFC) when set; else the
//   function-local static at 0x89C8E8, set once (guard bit 0 of 0x89C890)
//   to (0x7FFF, 0x7FFF); the argument is not read (`ret 4`).
// - 0x464AF0 (slot 31): the foundation tables 0x8192B8 and 0x819310 at
//   Shape (+0xEF0), each << 8, and Height (+0xEF4) times the dword at
//   0x89DDB8 (104), stored through the argument, which is answered. The
//   tables as the executable holds them (read from its bytes).
// VERIFIES 0x465D90
// VERIFIES 0x465DB0
// VERIFIES 0x45EC20
// VERIFIES 0x464AF0
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "game/initialvalues.h"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

// The 22 entries of 0x8192B8 (widths) and 0x819310 (heights).
int const Widths[22] = {1, 2, 1, 2, 2, 3, 3, 3, 4, 3, 1, 3, 4, 1, 1, 2, 2, 5, 4, 3, 6, 0};
int const Heights[22] = {1, 1, 2, 2, 3, 2, 3, 5, 2, 3, 3, 1, 3, 4, 5, 6, 5, 3, 4, 4, 4, 0};

void TestSlots()
{
	BuildingTypeClass & type = *new BuildingTypeClass();
	CheckIs("WhatAmI: 7", static_cast<int>(type.BuildingTypeClass::WhatAmI()), 7);
	CheckIs("WhatAmI through the slot", static_cast<int>(static_cast<AbstractClass &>(type).WhatAmI()), 7);
	type.ArrayIndex = 37;
	CheckIs("GetArrayIndex: +0xDF8", type.BuildingTypeClass::GetArrayIndex(), 37);
	type.ArrayIndex = -1;
	CheckIs("GetArrayIndex: -1", type.BuildingTypeClass::GetArrayIndex(), -1);
}

void TestFoundationData()
{
	BuildingTypeClass & type = *new BuildingTypeClass();
	type.FoundationData = nullptr;
	CellStruct const * const fallback = type.BuildingTypeClass::GetFoundationData(false);
	Check("GetFoundationData: none, the terminator alone", fallback != nullptr && fallback->X == 0x7FFF
		&& fallback->Y == 0x7FFF);
	Check("GetFoundationData: the same static each time, either argument",
		type.BuildingTypeClass::GetFoundationData(true) == fallback
		&& (*new BuildingTypeClass()).BuildingTypeClass::GetFoundationData(false) == fallback);
	CellStruct cells[3] = {{0, 0}, {1, 0}, {0x7FFF, 0x7FFF}};
	type.FoundationData = cells;
	Check("GetFoundationData: its own", type.BuildingTypeClass::GetFoundationData(false) == cells
		&& type.BuildingTypeClass::GetFoundationData(true) == cells);
	type.FoundationData = nullptr;
}

void TestDimension2()
{
	CheckIs("the level height at 0x89DDB8", InitialValues::g_89ddb8, 104);
	BuildingTypeClass & type = *new BuildingTypeClass();
	for (int shape = 0; shape < 22; ++shape) {
		type.Shape = static_cast<Foundation>(shape);
		type.Height = shape % 5 - 1;
		CoordStruct result{-1, -1, -1};
		CoordStruct * const answer = type.BuildingTypeClass::Dimension2(&result);
		std::string const what = "Dimension2: shape " + std::to_string(shape);
		Check(what.c_str(), answer == &result && result.X == Widths[shape] * 256 && result.Y == Heights[shape] * 256
			&& result.Z == (shape % 5 - 1) * 104);
	}
	type.Shape = static_cast<Foundation>(0);
	type.Height = 0;
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestSlots();
	TestFoundationData();
	TestDimension2();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
