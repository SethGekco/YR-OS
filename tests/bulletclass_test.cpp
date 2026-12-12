// VERIFIES 0x468430 (BulletClass::LoseTarget). Expected states worked out
// by hand from the pseudocode.
#include "bullet/bulletclass.h"
#include "fakes.h"

#include "game/globals.h"
#include "map/mapclass.h"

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

class Bullet : public TypedFakeBullet
{
public:
	HouseClass * GetOwningHouse() const override { return nullptr; }
	ObjectTypeClass * GetType() const override { return nullptr; }
};

class Thing : public AbstractClass
{
public:
	Thing(CoordStruct coords, bool inAir) : Coords(coords), InAir(inAir) {}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	CoordStruct * GetCoords(CoordStruct * out) const override
	{
		*out = Coords;
		return out;
	}
	bool IsInAir() const override { return InAir; }
	CoordStruct Coords;
	bool InAir;
};

} // namespace

int main()
{
	std::vector<CellClass *> cells(0x40000, nullptr);
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	CellClass cell;
	cell.MapCoords = CellStruct{3, 4};
	cells[4 * 0x200 + 3] = &cell;

	Thing ground(CoordStruct{0x380, 0x480, 0}, false);
	Thing flying(CoordStruct{0x380, 0x480, 500}, true);
	Thing origin(CoordStruct{0x80, 0xFF, 0}, false);
	Bullet bullet;

	Unsorted::ScenarioInit = 0;
	bullet.Target = &ground;
	bullet.LoseTarget();
	Check("a ground target becomes its cell", bullet.Target == &cell);
	bullet.Target = &flying;
	bullet.LoseTarget();
	Check("a flying target is dropped", bullet.Target == nullptr);
	bullet.Target = &origin;
	bullet.LoseTarget();
	Check("the zero cell is dropped", bullet.Target == nullptr);
	Thing negative(CoordStruct{-0x80, 0x480, 0}, false);
	bullet.Target = &negative;
	bullet.LoseTarget();
	Check("leptons divide toward zero: (-128, 1152) is cell (0, 4), not on the map", bullet.Target == &MapClass::InvalidCell
		&& MapClass::InvalidCell.MapCoords == CellStruct{0, 4});
	Unsorted::ScenarioInit = 1;
	bullet.Target = &ground;
	bullet.LoseTarget();
	Check("during scenario setup the target is dropped", bullet.Target == nullptr);
	Unsorted::ScenarioInit = 0;

	MapClass::Instance.Cells.Items = nullptr;
	MapClass::Instance.Cells.Capacity = 0;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
