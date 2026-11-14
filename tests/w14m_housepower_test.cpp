// VERIFIES 0x508C30 (HouseClass::UpdatePower)
// VERIFIES 0x4CA6E0 (HouseClass::UpdateFactoryRates (?))
//
// Wave 14b, middle range: the house's power count and the production
// rates. Expected values by hand from the pseudocode and the disassembly.
// The build times follow w11a_factory_test: a unit type's build speed is
// its Cost x BuildSpeed (0.5) x 0.9, chopped; at full power with one
// factory and both multipliers 1 that is the time.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "housetype/housetypeclass.h"
#include "session/sessionclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

void Ready(FakeBuilding & building, BuildingTypeClass & type, HouseClass & owner)
{
	building.Type = &type;
	building.Owner = &owner;
	type.Strength = 100;
	building.Health = 100;
	building.HasPower = true;
	building.InLimbo = false;
	building.IsOnMap = true;
	building.DiscoveredByCurrentPlayer = true;
}

void TestUpdatePower()
{
	world.Reset();
	static HouseTypeClass country;
	static HouseClass house;
	static HouseClass other;
	house.Type = &country;
	other.Type = &country;
	int const mode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
	HouseClass::CurrentPlayer = &other;

	BuildingTypeClass plantType;
	plantType.Power = 100;
	BuildingTypeClass userType;
	userType.Drain = 30;
	FakeBuilding plant, user, limbo, away;
	Ready(plant, plantType, house);
	Ready(user, userType, house);
	Ready(limbo, plantType, house);
	Ready(away, plantType, house);
	limbo.InLimbo = true;
	away.IsOnMap = false;
	BuildingClass * none = nullptr;
	house.Buildings.AddItem(&plant);
	house.Buildings.AddItem(none);
	house.Buildings.AddItem(&limbo);
	house.Buildings.AddItem(&user);
	house.Buildings.AddItem(&away);

	FactoryClass * const line = new FactoryClass;
	line->Owner = &house;

	house.RecheckPower = true;
	house.RecheckRadar = false;
	house.IsBeingDrained = true;
	house.UpdatePower();
	Check("power: the placed buildings summed", house.PowerOutput == 100 && house.PowerDrain == 30);
	Check("power: the flags", !house.RecheckPower && house.RecheckRadar && !house.IsBeingDrained);
	Check("power: the factory rate set (nothing made: 1)", line->Production.Rate == 1);

	// In a campaign a human's house counts only what the player has seen.
	user.DiscoveredByCurrentPlayer = false;
	house.UpdatePower();
	Check("power: skirmish, another's house, undiscovered counts", house.PowerDrain == 30);
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Campaign);
	house.UpdatePower();
	Check("power: campaign, a computer house, undiscovered counts", house.PowerDrain == 30);
	house.IsInPlayerControl = true;
	house.UpdatePower();
	Check("power: campaign, the player's house, undiscovered left out", house.PowerDrain == 0
		&& house.PowerOutput == 100);
	house.IsInPlayerControl = false;
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
	HouseClass::CurrentPlayer = &house;
	house.UpdatePower();
	Check("power: skirmish, the player's own house, undiscovered counts", house.PowerDrain == 30);
	HouseClass::CurrentPlayer = &other;
	user.DiscoveredByCurrentPlayer = true;

	// A drained plant: no output at all.
	FakeUnit tower;
	plant.DrainingMe = &tower;
	house.UpdatePower();
	Check("power: drained, no output", house.IsBeingDrained && house.PowerOutput == 0 && house.PowerDrain == 30);
	// A drained building without output does not count as drained.
	plant.DrainingMe = nullptr;
	user.DrainingMe = &tower;
	house.UpdatePower();
	Check("power: a drained consumer is not", !house.IsBeingDrained && house.PowerOutput == 100);
	user.DrainingMe = nullptr;

	// The blackout timer: running (frame 100, 50 from 80), stopped with
	// time left, and run out.
	house.PowerBlackoutTimer.StartTime = 80;
	house.PowerBlackoutTimer.TimeLeft = 50;
	house.UpdatePower();
	Check("power: a blackout running, no output", house.PowerOutput == 0 && house.PowerDrain == 30);
	house.PowerBlackoutTimer.StartTime = -1;
	house.PowerBlackoutTimer.TimeLeft = 5;
	house.UpdatePower();
	Check("power: a stopped blackout with time left, no output", house.PowerOutput == 0);
	house.PowerBlackoutTimer.StartTime = 40;
	house.PowerBlackoutTimer.TimeLeft = 50;
	house.UpdatePower();
	Check("power: a blackout run out, output", house.PowerOutput == 100);
	house.PowerBlackoutTimer.StartTime = -1;
	house.PowerBlackoutTimer.TimeLeft = 0;

	// Into low power: the superweapons are looked at
	// (UpdateSuperWeaponsUnavailable). A defeated house loses its present
	// weapon there and rechecks its tech tree.
	SuperWeaponTypeClass superType;
	SuperClass super{};
	super.Type = &superType;
	super.Owner = &house;
	super.IsPresent = true;
	house.Supers.AddItem(&super);
	house.Defeated = true;
	Game::IsActive = true;
	house.RecheckTechTree = false;
	userType.Drain = 150;
	house.UpdatePower();
	Check("power: into low power, the weapons looked at", house.PowerDrain == 150 && !super.IsPresent
		&& house.RecheckTechTree);
	super.IsPresent = true;
	house.RecheckTechTree = false;
	house.UpdatePower();
	Check("power: still low, not looked at", super.IsPresent && !house.RecheckTechTree);
	userType.Drain = 30;
	house.UpdatePower();
	Check("power: out of low power, looked at", !super.IsPresent && house.RecheckTechTree);
	Game::IsActive = false;
	house.Defeated = false;
	house.Supers.Clear();

	delete line;
	house.Buildings.Clear();
	SessionClass::Instance.GameMode = mode;
	HouseClass::CurrentPlayer = nullptr;
}

void TestFactoryRates()
{
	world.Reset();
	world.Rules.BuildSpeed = 0.5;
	static HouseTypeClass country;
	static HouseClass house;
	static HouseClass other;
	house.Type = &country;
	other.Type = &country;
	house.NumWarFactories = 1;
	UnitTypeClass cheap, plain, dear;
	cheap.Cost = 100;   // 45: rate 0, held at 1
	plain.Cost = 1000;  // 450: rate 8
	dear.Cost = 40000;  // 18000: rate 333, held at 255
	FakeUnit a, b, c;
	UnitTypeClass * types[3] = {&cheap, &plain, &dear};
	FakeUnit * units[3] = {&a, &b, &c};
	for (int i = 0; i < 3; ++i) {
		types[i]->BuildTimeMultiplier = 1.0f;
		units[i]->Type = types[i];
		units[i]->Owner = &house;
	}
	Check("rates: the build times", a.TimeToBuild() == 45 && b.TimeToBuild() == 450 && c.TimeToBuild() == 18000);

	FactoryClass * lines[4];
	for (int i = 0; i < 3; ++i) {
		lines[i] = new FactoryClass;
		lines[i]->Owner = &house;
		lines[i]->Object = units[i];
	}
	lines[3] = new FactoryClass;
	lines[3]->Owner = &other;
	lines[3]->Object = &b;
	house.UpdateFactoryRates();
	Check("rates: held to 1 .. 255", lines[0]->Production.Rate == 1 && lines[1]->Production.Rate == 8
		&& lines[2]->Production.Rate == 255);
	Check("rates: another house's factory untouched", lines[3]->Production.Rate == 0);
	lines[1]->Object = nullptr;
	house.UpdateFactoryRates();
	Check("rates: nothing in production, 1", lines[1]->Production.Rate == 1);
	for (FactoryClass * line : lines) {
		line->Object = nullptr;
		delete line;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	TestUpdatePower();
	TestFactoryRates();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
