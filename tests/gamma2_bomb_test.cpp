// Library Gamma 2 (Ares 0.2): "Disappearing Ivan Bombs". The bomb goes
// over to the building or vehicle deployed into, stays through a
// building's owner change, and goes off when its object is sold.

#include "w10a_world.h"
#include "fakes.h"

#include "bomb/bombclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"
#include "buildingtype/buildingtypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

void TestMove()
{
	UnitTypeClass truck;
	BuildingTypeClass yard;
	FakeUnit unit;
	unit.Type = &truck;
	FakeBuilding building;
	building.Type = &yard;
	BombClass bomb;
	bomb.Target = &unit;
	unit.AttachedBomb = &bomb;
	unit.BombVisible = true;

	Library::Clear();
	Library::Gamma2::Move_Bomb(&unit, &building);
	Check("gamemd: the bomb stays (and goes with the vehicle)", unit.AttachedBomb == &bomb
		&& building.AttachedBomb == nullptr && bomb.Target == &unit);

	Library::Select(Library::Id::Gamma2);
	Library::Gamma2::Move_Bomb(&unit, &building);
	Check("the building takes the bomb", building.AttachedBomb == &bomb && bomb.Target == &building
		&& building.BombVisible);
	Check("the vehicle has none", unit.AttachedBomb == nullptr && !unit.BombVisible);

	Library::Gamma2::Move_Bomb(&building, &unit);
	Check("and back to a vehicle", unit.AttachedBomb == &bomb && bomb.Target == &unit && unit.BombVisible
		&& building.AttachedBomb == nullptr);

	BombClass other;
	other.Target = &building;
	building.AttachedBomb = &other;
	Library::Gamma2::Move_Bomb(&unit, &building);
	Check("one bomb each: nothing moves", unit.AttachedBomb == &bomb && building.AttachedBomb == &other
		&& bomb.Target == &unit && other.Target == &building);
	Library::Gamma2::Move_Bomb(nullptr, &unit);
	Library::Gamma2::Move_Bomb(&unit, nullptr);
	Library::Gamma2::Move_Bomb(&unit, &unit);
	Check("no object: nothing", unit.AttachedBomb == &bomb && bomb.Target == &unit);

	unit.AttachedBomb = nullptr;
	building.AttachedBomb = nullptr;
	Library::Clear();
}

void TestKeep()
{
	Library::Clear();
	Check("gamemd: an owner change disarms", !Library::Gamma2::Keep_Bomb());
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: as gamemd", !Library::Gamma2::Keep_Bomb());
	Library::Select(Library::Id::Gamma2);
	Check("the bomb stays", Library::Gamma2::Keep_Bomb());
	Library::Clear();
}

void TestSold(World & world)
{
	UnitTypeClass truck;
	FakeUnit unit;
	unit.Type = &truck;
	BombClass bomb;
	bomb.Target = &unit;
	unit.AttachedBomb = &bomb;
	unit.BombVisible = true;
	// No warhead: the bookkeeping without a blast on a map.
	world.Rules.IvanWarhead = nullptr;

	Library::Clear();
	Check("gamemd: nothing", !Library::Gamma2::Sold_Bomb(&unit) && unit.AttachedBomb == &bomb && !bomb.Harmless);

	Library::Select(Library::Id::Gamma2);
	Check("the bomb goes off", Library::Gamma2::Sold_Bomb(&unit));
	Check("off the vehicle, harmless", unit.AttachedBomb == nullptr && !unit.BombVisible && bomb.Harmless
		&& bomb.Target == nullptr);
	Check("no bomb: nothing", !Library::Gamma2::Sold_Bomb(&unit) && !Library::Gamma2::Sold_Bomb(nullptr));
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestMove();
	TestKeep();
	TestSold(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
