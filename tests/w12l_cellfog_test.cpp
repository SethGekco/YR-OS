// VERIFIES 0x486A70
// Expected values by hand from the disassembly: the fog falling on a
// cell (CellClass::FogCell) on the wave 10a ground. The column of cells
// down the screen from (3, 3): the n-th (from 0, one step south-east
// each) is taken when its level is 2n-1, 2n or 2n+1 and it is not fogged
// yet. A 1 x 1 building on (3, 3) freezes into the cell's new list
// (BuildingClass::IsAllFogged and FreezeInFog, separately verified); a
// vehicle on (4, 4) is deselected (a recorder of slot 84) and that cell's
// empty list goes; a cell already fogged keeps its list and its vehicle.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "house/houseclass.h"
#include "scenario/scenarioclass.h"

#include <cstdio>

using namespace W10a;

namespace {

World * world = nullptr;

struct Watched : FakeTechno
{
	Watched() : FakeTechno(AbstractType::Unit) {}
	void Deselect() override { ++Deselects; }
	int Deselects = 0;
};

void TestFogCell()
{
	world->Reset();
	unsigned const fogged = static_cast<unsigned>(CellFlag::Fogged);
	unsigned const savedFlags = ScenarioClass::Instance->SpecialFlags;

	HouseClass * const house = new HouseClass();
	BuildingTypeClass * const type = new BuildingTypeClass();
	type->Strength = 100;
	static CellStruct oneCell[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	type->FoundationData = oneCell;
	FakeBuilding * const building = new FakeBuilding();
	building->Type = type;
	building->Owner = house;
	building->Location = CoordStruct{3 * 256 + 128, 3 * 256 + 128, 0};
	building->InLimbo = false;
	world->At(3, 3).FirstObject = building;

	Watched car;
	car.Location = CoordStruct{4 * 256 + 128, 4 * 256 + 128, 0};
	world->At(4, 4).Level = 2;
	world->At(4, 4).FirstObject = &car;

	world->At(5, 5).Level = 0; // outside its window (3 to 5)

	Watched parked;
	world->At(6, 6).Level = 6;
	world->At(6, 6).Flags |= fogged;
	DynamicVectorClass<FoggedObjectClass *> * const kept = new DynamicVectorClass<FoggedObjectClass *>();
	world->At(6, 6).FoggedObjects = kept;
	world->At(6, 6).FirstObject = &parked;

	world->At(7, 7).Level = 7;

	// Without fog of war: nothing.
	ScenarioClass::Instance->SpecialFlags = 0;
	world->At(3, 3).FogCell();
	Check("no fog of war: nothing", (world->At(3, 3).Flags & fogged) == 0 && (world->At(4, 4).Flags & fogged) == 0
		&& car.Deselects == 0 && world->At(3, 3).FoggedObjects == nullptr);

	ScenarioClass::Instance->SpecialFlags = static_cast<unsigned>(ScenarioFlag::FogOfWar);
	int const before = FoggedObjectClass::Array.Count;
	world->At(3, 3).FogCell();
	Check("fog: the column's cells in their windows", (world->At(3, 3).Flags & fogged) != 0
		&& (world->At(4, 4).Flags & fogged) != 0 && (world->At(5, 5).Flags & fogged) == 0
		&& (world->At(7, 7).Flags & fogged) != 0);
	Check("fog: off the column untouched", (world->At(4, 3).Flags & fogged) == 0 && (world->At(8, 8).Flags & fogged) == 0);
	DynamicVectorClass<FoggedObjectClass *> * const list = world->At(3, 3).FoggedObjects;
	FoggedObjectClass * const made = FoggedObjectClass::Array.Count == before + 1 ? FoggedObjectClass::Array.Items[before] : nullptr;
	Check("fog: the building frozen into the cell's new list", made != nullptr && list != nullptr && list->Count == 1
		&& list->Items[0] == made);
	Check("fog: the list made for one, growing by one", list != nullptr && list->Capacity == 1 && list->CapacityIncrement == 1);
	Check("fog: the flag (not strange, translucency not 15)", made != nullptr && made->unknown_74);
	Check("fog: the vehicle deselected, its cell's empty list gone", car.Deselects == 1
		&& world->At(4, 4).FoggedObjects == nullptr);
	Check("fog: an already fogged cell keeps its list and its vehicle", world->At(6, 6).FoggedObjects == kept
		&& parked.Deselects == 0);
	Check("fog: the cell out of its window has no list", world->At(5, 5).FoggedObjects == nullptr
		&& world->At(7, 7).FoggedObjects == nullptr);

	// A building of translucency 15 freezes with the flag off.
	world->At(3, 3).ClearFoggedObjects();
	world->At(3, 3).Flags &= ~fogged;
	building->Translucency = 15;
	world->At(3, 3).FogCell();
	FoggedObjectClass * const faded = FoggedObjectClass::Array.Count == before + 1 ? FoggedObjectClass::Array.Items[before] : nullptr;
	Check("fog: translucency 15: the flag off", faded != nullptr && !faded->unknown_74);
	world->At(3, 3).ClearFoggedObjects();

	ScenarioClass::Instance->SpecialFlags = savedFlags;
	world->At(6, 6).FoggedObjects = nullptr;
	delete kept;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).Flags &= ~fogged;
			world->At(x, y).FirstObject = nullptr;
			world->At(x, y).Level = 0;
		}
	}
	Retire(*building);
	delete building;
	type->FoundationData = nullptr;
	delete type;
	delete house;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	TestFogCell();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
