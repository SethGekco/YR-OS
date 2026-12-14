// Library Gamma 6 (Ares 0.7): [BuildingType] IsPassable=: a tank
// (UnitClass::IsCellOccupied) and a soldier (InfantryClass's) may enter
// the cell of such a building, as of an InvisibleInGame one; other
// buildings still stop them, and before Gamma 6 the key means nothing.
// The guard scatter in InfantryClass::Update is checked by the code
// review.

#include "w12n_common.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

// A soldier whose level step (slot 108) answers "free".
struct Soldier : FakeInfantry
{
	int vt_entry_1B0(CellClass *, FacingType, int *, bool *, CellClass *) const override { return 0; }
};

} // namespace

int main()
{
	World * const world = new World; // never freed, as the other tests on this world
	world->Reset();
	SessionClass::Instance.GameMode = 0;
	float const savedCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = 1.0f;

	HouseTypeClass * const country = new HouseTypeClass; // never deleted
	static HouseClass house;
	house.Type = country;
	house.ArrayIndex = 0;
	house.IsHumanPlayer = true;

	BuildingTypeClass * const mine = new BuildingTypeClass("G6PSMINE"); // kept
	BuildingTypeClass * const hut = new BuildingTypeClass("G6PSHUT");   // kept
	CCINIClass rules;
	rules.WriteString("G6PSMINE", "IsPassable", "yes");
	auto const read = [&]() {
		Library::Read_Techno_Type(mine, &rules);
		Library::Read_Techno_Type(hut, &rules);
	};

	static UnitTypeClass tankType;
	FakeUnit tank;
	tank.Type = &tankType;
	tank.Owner = &house;
	Place(tank, Centre(5, 5));
	tank.PrimaryFacing.SetCurrent(Dir(0x4000));
	InfantryTypeClass * const soldierType = new InfantryTypeClass; // never deleted
	soldierType->Strength = 100;
	Soldier * const soldier = new Soldier; // never deleted
	soldier->Type = soldierType;
	soldier->Owner = &house;
	Place(*soldier, Centre(5, 6));
	soldier->CurrentMission = Mission::Guard;

	CellClass & cell = world->At(6, 5);
	Concrete<BuildingClass> building;
	building.Owner = &house;
	auto const put = [&](BuildingTypeClass * type) {
		building.Type = type;
		Place(building, Centre(6, 5));
		building.NextObject = nullptr;
		cell.OccupationFlags = 0;
		cell.InfantryOwnerIndex = -1;
		cell.FirstObject = &building;
	};
	auto const tankAsks = [&]() {
		return tank.UnitClass::IsCellOccupied(&cell, static_cast<FacingType>(2), 0, nullptr, false);
	};
	auto const soldierAsks = [&]() {
		return soldier->InfantryClass::IsCellOccupied(&cell, static_cast<FacingType>(1), 0, nullptr, false);
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	read();
	put(mine);
	Check("gamma5: IsPassable= not read", !Library::Gamma6::Is_Passable(&building));
	CheckIs("gamma5: the tank is stopped", tankAsks(), 7);
	CheckIs("gamma5: the soldier is stopped", soldierAsks(), 7);

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: IsPassable=yes", Library::Gamma6::Is_Passable(&building));
	CheckIs("gamma6: the tank drives over it", tankAsks(), 0);
	CheckIs("gamma6: the soldier walks over it", soldierAsks(), 0);
	put(hut);
	Check("gamma6: another building is not", !Library::Gamma6::Is_Passable(&building));
	CheckIs("gamma6: the tank is stopped by it", tankAsks(), 7);
	CheckIs("gamma6: the soldier is stopped by it", soldierAsks(), 7);
	Check("gamma6: not a building", !Library::Gamma6::Is_Passable(&tank));

	Library::Clear();
	put(mine);
	Check("cleared: none", !Library::Gamma6::Is_Passable(&building));

	cell.FirstObject = nullptr;
	building.InLimbo = true;
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = savedCost;
	world->Reset();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
