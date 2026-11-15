// VERIFIES 0x452D40
// Every laser fence post puts its fences up (wave 17b, lower range):
// BuildingClass::BuildAllLaserFences over BuildingClass::Array on the
// wave 10a ground, with the posts and sections of tests/w11y_fence_test
// (the frames are CreateEndPost's: lit east from a post 1 then 2, dark 8
// or 12). Expected values by hand from the disassembly.
#include "w11y_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "types/warheadtypeclass.h"

#include <cstdio>

using namespace W11y;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

HouseClass * const Ours = reinterpret_cast<HouseClass *>(0x1000); // only compared

// A fence post or section standing on a cell (as in w11y_fence_test).
struct Standing : FakeBuilding
{
	Standing(BuildingTypeClass * type, int x, int y, unsigned short facing = 0)
	{
		Type = type;
		Owner = Ours;
		Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
		InLimbo = false;
		IsAlive = true;
		HasPower = true;
		StuffEnabled = true;
		PrimaryFacing.SetCurrent(DirStruct{facing, 0});
		Cell = &world.At(x, y);
		NextObject = Cell->FirstObject;
		Cell->FirstObject = this;
	}
	~Standing()
	{
		for (ObjectClass ** link = &Cell->FirstObject; *link != nullptr; link = &(*link)->NextObject) {
			if (*link == this) {
				*link = NextObject;
				break;
			}
		}
		NextObject = nullptr;
		Retire(*this);
	}
	CellClass * Cell;
};

unsigned short const East = 0x4000; // a section lying east-west

BuildingTypeClass & PostType()
{
	static BuildingTypeClass type;
	type.LaserFencePost = true;
	type.GuardRange = 4 * 256;
	return type;
}

BuildingTypeClass & FenceType()
{
	static BuildingTypeClass type;
	type.LaserFence = true;
	return type;
}

void Run()
{
	static WarheadTypeClass warhead;
	world.Rules.C4Warhead = &warhead;
	Standing a(&PostType(), 5, 5);
	Standing f1(&FenceType(), 6, 5, East);
	Standing f2(&FenceType(), 7, 5, East);
	Standing b(&PostType(), 8, 5);
	DynamicVectorClass<BuildingClass *> & array = BuildingClass::Array;
	int const before = array.Count;
	array.AddItem(&f1);
	array.AddItem(nullptr);
	array.AddItem(&a);
	array.AddItem(&f2);
	array.AddItem(&b);
	auto dark = [&] {
		f1.LaserFenceFrame = 12;
		f2.LaserFenceFrame = 12;
	};
	auto lit = [&] { return f1.LaserFenceFrame == 1 && f2.LaserFenceFrame == 2; };
	auto untouched = [&] { return f1.LaserFenceFrame == 12 && f2.LaserFenceFrame == 12; };

	dark();
	BuildingClass::BuildAllLaserFences();
	Check("the posts frame their fence: lit, east from the first post", lit());

	int const savedInit = Unsorted::ScenarioInit;
	Unsorted::ScenarioInit = 1;
	dark();
	BuildingClass::BuildAllLaserFences();
	Check("while the scenario is set up: nothing", untouched());
	Unsorted::ScenarioInit = savedInit;

	a.InLimbo = b.InLimbo = true;
	dark();
	BuildingClass::BuildAllLaserFences();
	Check("posts off the map: nothing", untouched());
	b.InLimbo = false;
	BuildingClass::BuildAllLaserFences();
	Check("one post on the map: framed from it (west: first 2, last 1)", lit());
	a.InLimbo = false;

	a.IsAlive = b.IsAlive = false;
	dark();
	BuildingClass::BuildAllLaserFences();
	Check("dead posts: nothing", untouched());
	a.IsAlive = b.IsAlive = true;

	// A post that cannot hold its fence frames it dark (8 east-west).
	a.HasPower = b.HasPower = false;
	dark();
	BuildingClass::BuildAllLaserFences();
	Check("posts without power: dark", f1.LaserFenceFrame == 8 && f2.LaserFenceFrame == 8);
	a.HasPower = b.HasPower = true;

	array.Count = before;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the types die announcing themselves to the rules
	static World theWorld;
	worldPointer = &theWorld;
	Game::IsActive = true; // CellClass::GetBuilding looks at the cells only in a running game
	Run();
	Game::IsActive = false;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
