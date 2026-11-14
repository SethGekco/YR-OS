// A house sends its units home (wave 11b, middle range).
// VERIFIES 0x50C920 (HouseClass::SendUnitsToBase)
//
// Expected values by hand from the disassembly, except the free place:
// that comes from MapClass::NearByLocation (separately verified) asked with
// the arguments the disassembly passes, and a hand check pins it for the
// board used here. SetDestination is fakes.h's recorder; QueueMission and
// SetArchiveTarget are the converted bodies.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mission/missioncontrolclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <memory>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// A unit that says it is an aircraft.
class Plane : public FakeUnit
{
public:
	AbstractType WhatAmI() const override { return AbstractType::Aircraft; }
};

AbstractClass * const Old = reinterpret_cast<AbstractClass *>(static_cast<std::uintptr_t>(0x0A0A));

CellStruct Model(CellStruct center)
{
	CellStruct found{-1, -1};
	MapClass::Instance.NearByLocation(found, center, 0, -1, MovementZone::Normal, false, 4, 4, false, false, false, true,
		CellStruct{0, 0}, false, false);
	return found;
}

struct Units
{
	Units()
	{
		house = std::make_unique<HouseClass>();
		other = std::make_unique<HouseClass>();
		house->Type = &country;
		other->Type = &country;
		yard.ConstructionYard = true;
		mcv.DeploysInto = &yard;
		deployer.DeploysInto = &plainBuilding;
		plain.Type = &tank;
		mcvUnit.Type = &mcv;
		deploying.Type = &deployer;
		soldier.Type = &rifle;
		building.Type = &plainBuilding;
		plane.Type = &tank;
		foreign.Type = &tank;
		TechnoClass * const all[8] = {&plain, &mcvUnit, &deploying, &soldier, &building, &plane, &foreign, &plain};
		for (TechnoClass * techno : all) {
			techno->Owner = house.get();
			techno->ArchiveTarget = Old;
		}
		foreign.Owner = other.get();
	}
	~Units()
	{
		TechnoClass * const all[7] = {&plain, &mcvUnit, &deploying, &soldier, &building, &plane, &foreign};
		for (TechnoClass * techno : all) {
			techno->Owner = nullptr;
			techno->ArchiveTarget = nullptr;
		}
	}
	HouseTypeClass country;
	std::unique_ptr<HouseClass> house;
	std::unique_ptr<HouseClass> other;
	UnitTypeClass tank;
	UnitTypeClass mcv;
	UnitTypeClass deployer;
	BuildingTypeClass yard;
	BuildingTypeClass plainBuilding;
	InfantryTypeClass rifle;
	FakeUnit plain;
	FakeUnit mcvUnit;
	FakeUnit deploying;
	FakeInfantry soldier;
	FakeBuilding building;
	Plane plane;
	FakeUnit foreign;
};

// Whether `techno` was sent to `cell`: one more destination, that cell's
// object, no archive target, a Move queued and not started.
bool SentTo(FakeUnit const & techno, int before, int x, int y)
{
	return techno.DestinationsSet == before + 1
		&& techno.LastDestinationSet == MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)})
		&& techno.ArchiveTarget == nullptr && techno.QueuedMission == Mission::Move && techno.CurrentMission == Mission::None;
}

template<class T>
bool Untouched(T const & techno, int before)
{
	return techno.DestinationsSet == before && techno.ArchiveTarget == Old && techno.QueuedMission == Mission::None;
}

void Reset(Units & u)
{
	TechnoClass * const all[7] = {&u.plain, &u.mcvUnit, &u.deploying, &u.soldier, &u.building, &u.plane, &u.foreign};
	for (TechnoClass * techno : all) {
		techno->ArchiveTarget = Old;
		techno->QueuedMission = Mission::None;
	}
}

void TestSend()
{
	world.Reset();
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).OccupationFlags = 0;
		}
	}
	Unsorted::CurrentFrame = 100;
	// Speed type 0 walks clear ground here too.
	float const savedCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = 1.0f;
	auto units = std::make_unique<Units>();
	Units & u = *units;

	// The free 4 x 4 place near a free (7, 7) is (7, 7) itself.
	CellStruct const place = Model(CellStruct{7, 7});
	Check("model: (7, 7) is free", place.X == 7 && place.Y == 7);

	TechnoClass * listed[8] = {&u.plain, &u.mcvUnit, nullptr, &u.deploying, &u.soldier, &u.building, &u.plane, &u.foreign};
	{
		LentArray<TechnoClass *> lent(TechnoClass::Array, listed, 8);
		u.house->BaseCenter = CellStruct{7, 7};
		u.house->BaseSpawnCell = CellStruct{2, 2};
		u.house->SendUnitsToBase();
		// One cell further on both axes: (8, 8).
		Check("send: a plain unit", SentTo(u.plain, 0, 8, 8));
		Check("send: a unit that deploys into a building that is no yard", SentTo(u.deploying, 0, 8, 8));
		Check("send: infantry", u.soldier.DestinationsSet == 1
			&& u.soldier.LastDestinationSet == MapClass::Instance.GetCellAt(CellStruct{8, 8})
			&& u.soldier.ArchiveTarget == nullptr && u.soldier.QueuedMission == Mission::Move);
		Check("send: not an MCV", Untouched(u.mcvUnit, 0));
		Check("send: not a building", Untouched(u.building, 0));
		Check("send: not an aircraft", Untouched(u.plane, 0));
		Check("send: not another house's", Untouched(u.foreign, 0));

		// No base centre: the spawn cell's place (6, 8), so (7, 9).
		Reset(u);
		u.house->BaseCenter = CellStruct{0, 0};
		u.house->BaseSpawnCell = CellStruct{6, 8};
		u.house->SendUnitsToBase();
		Check("send: from the spawn cell", SentTo(u.plain, 1, 7, 9) && SentTo(u.deploying, 1, 7, 9));

		// Both cells zero: a place is found near (0, 0) (the model says
		// (1, 1)), but nobody is sent.
		Check("model: near (0, 0)", Model(CellStruct{0, 0}).X == 1);
		Reset(u);
		u.house->BaseSpawnCell = CellStruct{0, 0};
		u.house->SendUnitsToBase();
		Check("send: both cells zero, nobody", Untouched(u.plain, 2) && Untouched(u.deploying, 2)
			&& u.soldier.DestinationsSet == 2);

		// No place found (speed type 0 walks nothing again): nobody.
		GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = 0.0f;
		Check("model: no place", Model(CellStruct{7, 7}).X == 0 && Model(CellStruct{7, 7}).Y == 0);
		u.house->BaseCenter = CellStruct{7, 7};
		u.house->SendUnitsToBase();
		Check("send: no place, nobody", Untouched(u.plain, 2) && u.soldier.DestinationsSet == 2);
		GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = 1.0f;
	}
	// An empty list: nothing (and nothing read).
	{
		LentArray<TechnoClass *> lent(TechnoClass::Array, listed, 0);
		Reset(u);
		u.house->SendUnitsToBase();
		Check("send: no technos", Untouched(u.plain, 2));
	}
	units.reset();
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = savedCost;
	world.Reset();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	TestSend();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
