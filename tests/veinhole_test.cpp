// VERIFIES 0x74CD60 (VeinholeMonsterClass::GetVeinholeMonsterFrom),
// VERIFIES 0x74F310 (VeinholeMonsterClass::WhatAmI) and VERIFIES 0x71D300
// (TerrainClass::WhatAmI). Expected values read off the pseudocode.
#include "fakes.h"

#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "terrain/veinholemonsterclass.h"

#include <cstdio>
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

class FakeVeinhole : public Concrete<VeinholeMonsterClass>
{
public:
	ObjectTypeClass * GetType() const override { return nullptr; }
};

} // namespace

int main()
{
	// The monsters' destructors look at the 5 x 5 cells around them: a map
	// of empty cells (each the map's InvalidCell), kept until they are gone.
	static std::vector<CellClass *> noCells(0x40000, nullptr);
	MapClass::Instance.Cells.Items = noCells.data();
	FakeVeinhole a;
	FakeVeinhole b;
	FakeVeinhole c;
	a.Position = CellStruct{10, 20};
	b.Position = CellStruct{30, 40};
	c.Position = CellStruct{10, 20};
	VeinholeMonsterClass * items[3] = {&a, &b, &c};
	VeinholeMonsterClass::ArrayItems = items;
	VeinholeMonsterClass::ArrayCount = 3;

	CellStruct cell{10, 20};
	Check("the last match wins", VeinholeMonsterClass::GetVeinholeMonsterFrom(&cell) == &c);
	cell = CellStruct{30, 40};
	Check("b", VeinholeMonsterClass::GetVeinholeMonsterFrom(&cell) == &b);
	cell = CellStruct{10, 40};
	Check("both coordinates must match", VeinholeMonsterClass::GetVeinholeMonsterFrom(&cell) == nullptr);
	VeinholeMonsterClass::ArrayCount = 0;
	cell = CellStruct{10, 20};
	Check("empty array", VeinholeMonsterClass::GetVeinholeMonsterFrom(&cell) == nullptr);
	VeinholeMonsterClass::ArrayItems = nullptr;

	Check("kinds", a.WhatAmI() == AbstractType::VeinholeMonster && FakeTerrain().WhatAmI() == AbstractType::Terrain);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
