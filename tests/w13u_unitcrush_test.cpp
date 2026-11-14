// UnitClass::TryCrushCell (slot 333; wave 13b, upper range), run by its
// qualified name on the wave 10a ground. Expected values by hand from the
// disassembly: a crusher entering a cell scatters the soldiers there when
// only warned, otherwise crushes every crushable enemy close to it (the
// victim's Destroy, RegisterDestruction, Mark Up, Limbo and UnInit in that
// order, recorded by the test victims), lets a hijacker heading into it
// take it over, uncloaks after a crush and rocks forward after crushing a
// vehicle. The victims' slots are recorders; IsCrushable and the cell's
// scatter are the converted bodies.
// VERIFIES 0x7416A0
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"

#include <cstdio>
#include <string>

using namespace W12n;

namespace {

World * world = nullptr;

// The order of the crush calls, as letters: D(estroy), R(egister), M(ark
// up), then Limbo and UnInit from the fakes' counters.
template<class Base>
struct Victim : Base
{
	void Destroy() override { Calls += 'D'; }
	void RegisterDestruction(TechnoClass * destroyer) override
	{
		Calls += 'R';
		Destroyer = destroyer;
	}
	bool Mark(MarkType mark) override
	{
		Calls += mark == MarkType::Up ? 'M' : 'm';
		return true;
	}
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		ScatterCoords = coords;
		ScatterIgnoreMission = ignoreMission;
		ScatterIgnoreDestination = ignoreDestination;
	}
	std::string Calls;
	TechnoClass * Destroyer = nullptr;
	int Scatters = 0;
	CoordStruct ScatterCoords{-1, -1, -1};
	bool ScatterIgnoreMission = false;
	bool ScatterIgnoreDestination = true;
};

struct Rig
{
	HouseTypeClass Country;
	HouseClass House;
	HouseClass Enemy;
	UnitTypeClass TankType;
	InfantryTypeClass SoldierType;
	UnitTypeClass CarType;
	FakeUnit Tank;
	Victim<FakeInfantry> Soldier;
	Victim<FakeInfantry> Other;
	Victim<FakeUnit> Car;
	Rig()
	{
		House.Type = &Country;
		House.ArrayIndex = 0;
		Enemy.Type = &Country;
		Enemy.ArrayIndex = 1;
		TankType.Crusher = true;
		SoldierType.Crushable = true;
		SoldierType.CrushSound = -1;
		CarType.Crushable = true;
		CarType.CrushSound = -1;
		Tank.Type = &TankType;
		Tank.Owner = &House;
		Place(Tank, Centre(6, 5));
		for (FakeInfantry * soldier : {static_cast<FakeInfantry *>(&Soldier), static_cast<FakeInfantry *>(&Other)}) {
			soldier->Type = &SoldierType;
			soldier->Owner = &Enemy;
			Place(*soldier, CoordStruct{6 * 256 + 128 + 40, 5 * 256 + 128 + 40, 0});
			soldier->NextObject = nullptr;
		}
		Car.Type = &CarType;
		Car.Owner = &Enemy;
		Place(Car, CoordStruct{6 * 256 + 128 - 60, 5 * 256 + 128, 0});
		Car.NextObject = nullptr;
	}
	~Rig()
	{
		world->Reset();
		for (TechnoClass * t : {static_cast<TechnoClass *>(&Tank), static_cast<TechnoClass *>(&Soldier),
				 static_cast<TechnoClass *>(&Other), static_cast<TechnoClass *>(&Car)}) {
			t->Owner = nullptr;
			t->NextObject = nullptr;
		}
		Tank.Type = nullptr;
		Soldier.Type = nullptr;
		Other.Type = nullptr;
		Car.Type = nullptr;
	}
	CellClass & Cell() { return world->At(6, 5); }
	void Crush(bool warn = false) { Tank.UnitClass::TryCrushCell(CellStruct{6, 5}, warn); }
};

void TestCrush()
{
	Rig r;
	r.Cell().FirstObject = &r.Soldier;
	r.Soldier.NextObject = &r.Car;
	r.Tank.RockingForwardsPerFrame = 0.0f;
	r.Tank.Uncloaks = 0;
	r.Crush();
	Check("crush: the soldier, in order", r.Soldier.Calls == "DRM" && r.Soldier.Destroyer == &r.Tank
		&& r.Soldier.Limbos == 1 && r.Soldier.UnInits == 1);
	Check("crush: the car too", r.Car.Calls == "DRM" && r.Car.Limbos == 1 && r.Car.UnInits == 1);
	Check("crush: uncloaked", r.Tank.Uncloaks == 1);
	Check("crush: rocks after a vehicle", r.Tank.RockingForwardsPerFrame == -0.05f);

	// Rocking already: kept. Only a soldier: no rock.
	r.Soldier.Calls.clear();
	r.Soldier.NextObject = nullptr;
	r.Tank.RockingForwardsPerFrame = 0.25f;
	r.Cell().FirstObject = &r.Car;
	r.Car.NextObject = nullptr;
	r.Car.Calls.clear();
	r.Crush();
	Check("crush: rocking kept", r.Car.Calls == "DRM" && r.Tank.RockingForwardsPerFrame == 0.25f);
	r.Tank.RockingForwardsPerFrame = 0.0f;
	r.Cell().FirstObject = &r.Soldier;
	r.Crush();
	Check("crush: a soldier only, no rock", r.Soldier.Calls == "DRM" && r.Tank.RockingForwardsPerFrame == 0.0f
		&& r.Tank.Uncloaks == 3);
}

void TestSpared()
{
	Rig r;
	r.Cell().FirstObject = &r.Soldier;
	r.Soldier.NextObject = &r.Other;
	// The other soldier 0x80 leptons away: spared; the first, falling:
	// spared; nothing crushed, no uncloak.
	r.Other.Location = CoordStruct{6 * 256 + 128 + 0x80, 5 * 256 + 128, 0};
	r.Soldier.IsFallingDown = true;
	r.Crush();
	Check("spared: falling and far", r.Soldier.Calls.empty() && r.Other.Calls.empty() && r.Tank.Uncloaks == 0);
	r.Soldier.IsFallingDown = false;
	r.Other.Location = CoordStruct{6 * 256 + 128 + 0x7F, 5 * 256 + 128, 0};
	// An ally: not crushable.
	r.Soldier.Owner = &r.House;
	r.Crush();
	Check("spared: an ally", r.Soldier.Calls.empty() && r.Other.Calls == "DRM");
	r.Soldier.Owner = &r.Enemy;
	r.Other.Calls.clear();
	// Not a crusher: nothing.
	r.TankType.Crusher = false;
	r.Crush();
	Check("spared: no crusher", r.Soldier.Calls.empty() && r.Other.Calls.empty());
	r.TankType.Crusher = true;
	// Not crushable.
	r.SoldierType.Crushable = false;
	r.Crush();
	Check("spared: not crushable", r.Soldier.Calls.empty() && r.Other.Calls.empty());
	r.SoldierType.Crushable = true;
}

void TestBridgeAndWarn()
{
	Rig r;
	// On a bridge at a bridgehead: the bridge's objects, not the ground's.
	r.Cell().Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	r.Cell().FirstObject = &r.Soldier;
	r.Cell().AltObject = &r.Other;
	r.Tank.OnBridge = true;
	r.Crush();
	Check("bridge: the bridge's", r.Soldier.Calls.empty() && r.Other.Calls == "DRM");
	// Four levels above the cell (not on a bridge): the bridge's too.
	r.Other.Calls.clear();
	r.Tank.OnBridge = false;
	world->At(6, 5).Level = 0;
	r.Tank.Location = Centre(6, 6);
	r.Other.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128 - 40, 0};
	world->At(6, 6).Level = 4;
	r.Crush();
	Check("bridge: four levels above", r.Soldier.Calls.empty() && r.Other.Calls == "DRM");
	world->At(6, 6).Level = 3;
	r.Other.Calls.clear();
	r.Soldier.Location = r.Other.Location;
	r.Crush();
	Check("bridge: three levels, the ground's", r.Soldier.Calls == "DRM" && r.Other.Calls.empty());
	world->At(6, 6).Level = 0;
	r.Cell().Flags = 0;
	r.Soldier.Calls.clear();
	r.Tank.Location = Centre(6, 5);

	// Warned: the soldiers scatter (anywhere, true, false) when any of the
	// five soldier bits is set; nothing is crushed.
	RulesClass::Instance->PlayerScatter = true;
	r.Cell().AltObject = nullptr;
	r.Cell().FirstObject = &r.Soldier;
	r.Soldier.NextObject = nullptr;
	r.Cell().OccupationFlags = 0x20;
	r.Crush(true);
	Check("warn: no soldier bits, no scatter", r.Soldier.Scatters == 0);
	r.Cell().OccupationFlags = 0x04;
	r.Crush(true);
	Check("warn: scattered", r.Soldier.Scatters == 1 && r.Soldier.ScatterCoords == CoordStruct{0, 0, 0}
		&& r.Soldier.ScatterIgnoreMission && !r.Soldier.ScatterIgnoreDestination && r.Soldier.Calls.empty());
	// On the bridge: the bridge's bits and objects.
	r.Cell().Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	r.Tank.OnBridge = true;
	r.Cell().FirstObject = nullptr;
	r.Cell().AltObject = &r.Other;
	r.Cell().AltOccupationFlags = 0;
	r.Crush(true);
	Check("warn: bridge bits clear", r.Other.Scatters == 0);
	r.Cell().AltOccupationFlags = 0x01;
	r.Crush(true);
	Check("warn: bridge scattered", r.Other.Scatters == 1);
	r.Cell().Flags = 0;
	r.Cell().OccupationFlags = 0;
	r.Cell().AltOccupationFlags = 0;
	r.Tank.OnBridge = false;
	RulesClass::Instance->PlayerScatter = false;
}

void TestHijacker()
{
	Rig r;
	r.SoldierType.VehicleThief = true;
	r.Soldier.Destination = &r.Tank;
	r.Soldier.IsOwnedByCurrentPlayer = true;
	r.Tank.IsOwnedByCurrentPlayer = false;
	r.Cell().FirstObject = &r.Soldier;
	r.Soldier.NextObject = nullptr;
	r.Crush();
	Check("hijack: not crushed", r.Soldier.Calls.empty() && r.Soldier.Limbos == 0 && r.Soldier.UnInits == 1);
	Check("hijack: taken over", r.Tank.IsOwnedByCurrentPlayer && r.Tank.Disappears == 1 && !r.Tank.LastDisappearPermanent
		&& r.Tank.OwningHousesSet == 1 && r.Tank.LastOwningHouseSet == &r.Enemy && r.Tank.LastOwningHouseAnnounce);
	Check("hijack: no uncloak", r.Tank.Uncloaks == 0);
	// Heading elsewhere: crushed like any soldier.
	r.Soldier.Destination = nullptr;
	r.Crush();
	Check("hijack: elsewhere, crushed", r.Soldier.Calls == "DRM" && r.Tank.Disappears == 1);
	// A train crushes hijackers too.
	r.Soldier.Calls.clear();
	r.Soldier.Destination = &r.Tank;
	r.TankType.IsTrain = true;
	r.Crush();
	Check("hijack: a train crushes", r.Soldier.Calls == "DRM" && r.Tank.OwningHousesSet == 1);
	r.Soldier.Destination = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	TestCrush();
	TestSpared();
	TestBridgeAndWarn();
	TestHijacker();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
