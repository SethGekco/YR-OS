// Library Gamma 1 (Ares 0.1), part m: prerequisites (Prerequisite.
// RequiredTheaters=, .Negative=, .Lists=, .List#=, .StolenTechs=;
// [GenericPrerequisites]), spy effects (SpyEffect.*=) and per-building
// Secret Labs (SecretLab.PossibleBoons=, .GenerateOnCapture=;
// Secret.RequiredHouses=, Secret.ForbiddenHouses=).

#include "w10a_world.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <memory>

using namespace W10a;

namespace {

World * worldPointer = nullptr;

void Set(CounterClass & counter, int index, int value)
{
	counter.GetItemCount(index); // grows it
	counter.Items[index] = value;
}

UnitTypeClass & Unit(char const * id)
{
	UnitTypeClass & type = *new UnitTypeClass(id); // kept: registered, CanBuild counts by index
	type.RequiredHouses = 0xFFFFFFFFu;
	type.ForbiddenHouses = 0xFFFFFFFFu;
	type.BuildLimit = 0x7FFFFFFF;
	type.TechLevel = 1;
	return type;
}

void TestPrerequisites()
{
	World & world = *worldPointer;
	int const oldMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 5; // a skirmish
	int const oldTheater = world.Scenario.Theater;
	world.Scenario.Theater = 0; // temperate

	BuildingTypeClass & barA = *new BuildingTypeClass("G1PQBARA"); // kept: registered
	BuildingTypeClass & techA = *new BuildingTypeClass("G1PQTECA");
	BuildingTypeClass & barB = *new BuildingTypeClass("G1PQBARB");
	BuildingTypeClass & techB = *new BuildingTypeClass("G1PQTECB");
	BuildingTypeClass & banned = *new BuildingTypeClass("G1PQBAN");
	BuildingTypeClass & yard = *new BuildingTypeClass("G1PQYARD");

	HouseTypeClass & country = *new HouseTypeClass("G1PQLAND"); // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	house->TechLevel = 10;
	house->IsHumanPlayer = true; // a computer house skips the prerequisites
	auto const own = [&](BuildingTypeClass const & type, int count) {
		Set(house->ActiveBuildingTypes, type.ArrayIndex, count);
	};

	// Two lists: either barracks with its battle lab.
	UnitTypeClass & either = Unit("G1PQEITHER");
	either.Prerequisite.AddItem(barA.ArrayIndex); // as gamemd reads Prerequisite=
	either.Prerequisite.AddItem(techA.ArrayIndex);
	UnitTypeClass & snowy = Unit("G1PQSNOWY");
	UnitTypeClass & zero = Unit("G1PQZERO");
	zero.Prerequisite.AddItem(barA.ArrayIndex);
	UnitTypeClass & naval = Unit("G1PQNAVAL"); // NAVALYARD: gamemd drops the name
	UnitTypeClass & powered = Unit("G1PQPOWER");
	powered.Prerequisite.AddItem(-1);
	UnitTypeClass & stolen = Unit("G1PQSTOLEN");

	CCINIClass ini;
	ini.WriteString("G1PQEITHER", "Prerequisite", "G1PQBARA,G1PQTECA");
	ini.WriteString("G1PQEITHER", "Prerequisite.Lists", "1");
	ini.WriteString("G1PQEITHER", "Prerequisite.List1", "g1pqbarb, G1PQTECB");
	ini.WriteString("G1PQEITHER", "Prerequisite.Negative", "G1PQBAN");
	ini.WriteString("G1PQSNOWY", "Prerequisite.RequiredTheaters", "snow,DESERT");
	ini.WriteString("G1PQZERO", "Prerequisite", "G1PQBARA");
	ini.WriteString("G1PQZERO", "Prerequisite.List0", "G1PQYARD");
	ini.WriteString("G1PQNAVAL", "Prerequisite", "NAVALYARD");
	ini.WriteString("G1PQPOWER", "Prerequisite", "POWER");
	ini.WriteString("G1PQSTOLEN", "Prerequisite.StolenTechs", "3,5");
	ini.WriteString("GenericPrerequisites", "NavalYard", "G1PQYARD");
	ini.WriteString("GenericPrerequisites", "POWER", "G1PQTECB");

	CanBuildResult const yes = CanBuildResult::Buildable;
	CanBuildResult const no = CanBuildResult::Unbuildable;
	auto const read = [&] {
		Library::Gamma1::Read_Generic_Prerequisites(&ini);
		for (UnitTypeClass * const type : {&either, &snowy, &zero, &naval, &powered, &stolen}) {
			Library::Gamma1::Read_Prerequisites(type, &ini);
		}
	};

	Library::Clear();
	read(); // not chosen: read, but not asked
	own(barB, 1);
	own(techB, 1);
	Check("gamemd: the first list only", house->CanBuild(&either, false, false) == no);
	Check("gamemd: no theater asked", house->CanBuild(&snowy, false, false) == yes);
	Check("gamemd: an unknown group dropped", house->CanBuild(&naval, false, false) == yes);
	Check("gamemd: no stolen tech asked", house->CanBuild(&stolen, false, false) == yes);

	Library::Select(Library::Id::Gamma1);
	read();
	Check("the second list will do", house->CanBuild(&either, false, false) == yes);
	own(barB, 0);
	Check("half a list will not", house->CanBuild(&either, false, false) == no);
	own(barA, 1);
	own(techA, 1);
	Check("the first list still does", house->CanBuild(&either, false, false) == yes);
	own(banned, 1);
	Check("a negative prerequisite owned", house->CanBuild(&either, false, false) == no);
	either.PrerequisiteOverride.AddItem(yard.ArrayIndex);
	own(yard, 1);
	Check("PrerequisiteOverride does not lift a negative one", house->CanBuild(&either, false, false) == no);
	own(banned, 0);
	own(barA, 0);
	Check("PrerequisiteOverride lifts the lists", house->CanBuild(&either, false, false) == yes);
	either.PrerequisiteOverride.Clear();
	own(yard, 0);

	Check("temperate: not a required theater", house->CanBuild(&snowy, false, false) == no);
	world.Scenario.Theater = 1; // snow
	Check("snow: required", house->CanBuild(&snowy, false, false) == yes);
	world.Scenario.Theater = 3; // desert
	Check("desert: required", house->CanBuild(&snowy, false, false) == yes);
	world.Scenario.Theater = 0;

	own(barA, 1);
	Check("List0 takes Prerequisite's place", house->CanBuild(&zero, false, false) == no);
	own(barA, 0);
	own(yard, 1);
	Check("List0 met", house->CanBuild(&zero, false, false) == yes);
	own(yard, 0);

	Check("a new group not met", house->CanBuild(&naval, false, false) == no);
	own(yard, 1);
	Check("a new group met", house->CanBuild(&naval, false, false) == yes);
	own(yard, 0);
	own(techB, 0);
	Check("POWER named again: the old list no longer counts", house->CanBuild(&powered, false, false) == no);
	own(techB, 1);
	Check("POWER named again: its new buildings", house->CanBuild(&powered, false, false) == yes);

	Check("no techs stolen", house->CanBuild(&stolen, false, false) == no);
	Library::Gamma1::Steal_Tech_Index(house.get(), 3);
	Check("one of two stolen", house->CanBuild(&stolen, false, false) == no);
	Library::Gamma1::Steal_Tech_Index(house.get(), 5);
	Check("both stolen", house->CanBuild(&stolen, false, false) == yes
		&& Library::Gamma1::Tech_Stolen(house.get(), 5));
	Library::Gamma1::Forget_House_Techs(house.get());
	Check("forgotten with the house", house->CanBuild(&stolen, false, false) == no);

	// A rules read starts the groups over.
	Library::Gamma1::Steal_Tech_Index(house.get(), 3);
	Library::Clear();
	Check("cleared: the first list only again", house->CanBuild(&either, false, false) == no);
	Library::Select(Library::Id::Gamma1);
	Check("cleared: no keys kept", house->CanBuild(&naval, false, false) == yes
		&& !Library::Gamma1::Tech_Stolen(house.get(), 3));
	Library::Clear();

	world.Scenario.Theater = oldTheater;
	SessionClass::Instance.GameMode = oldMode;
}

void TestSpies()
{
	int const oldMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 5;
	HouseTypeClass & ownerLand = *new HouseTypeClass("G1SPOWNER"); // kept
	HouseTypeClass & spyLand = *new HouseTypeClass("G1SPSPY");
	auto owner = std::make_unique<HouseClass>();
	owner->Type = &ownerLand;
	auto spy = std::make_unique<HouseClass>();
	spy->Type = &spyLand;

	SuperWeaponTypeClass & sweep = *new SuperWeaponTypeClass("G1SPSWEEP"); // kept
	SuperClass first{};
	SuperClass second{};
	for (SuperClass * const super : {&first, &second}) {
		super->Type = &sweep;
		super->Owner = owner.get();
		super->IsPresent = true;
		super->IsReady = true;
		super->CustomChargeTime = 100;
		super->RechargeTimer.StartTime = 0; // running
		super->RechargeTimer.TimeLeft = 0;
	}
	owner->Supers.AddItem(&first);
	owner->Supers.AddItem(&second);

	BuildingTypeClass & factory = *new BuildingTypeClass("G1SPFACT"); // kept
	factory.Factory = AbstractType::UnitType;
	factory.Power = 50; // gamemd would black the base out
	factory.SuperWeapon = 0;
	BuildingTypeClass & addOn = *new BuildingTypeClass("G1SPADDON");
	addOn.SuperWeapon = 1;
	BuildingTypeClass & vault = *new BuildingTypeClass("G1SPVAULT");
	vault.Power = 50;

	CCINIClass ini;
	ini.WriteString("G1SPFACT", "SpyEffect.Custom", "yes");
	ini.WriteString("G1SPFACT", "SpyEffect.StolenMoneyAmount", "500");
	ini.WriteString("G1SPFACT", "SpyEffect.ResetSuperweapons", "yes");
	ini.WriteString("G1SPFACT", "SpyEffect.StolenTechIndex", "2");
	ini.WriteString("G1SPFACT", "SpyEffect.UnitVeterancy", "yes");
	ini.WriteString("G1SPFACT", "SpyEffect.RevealProduction", "yes");
	ini.WriteString("G1SPVAULT", "SpyEffect.Custom", "yes");
	ini.WriteString("G1SPVAULT", "SpyEffect.PowerOutageDuration", "300");
	ini.WriteString("G1SPVAULT", "SpyEffect.StolenMoneyPercentage", "0.25");

	FakeBuilding plant;
	plant.Type = &factory;
	plant.Owner = owner.get();
	plant.Upgrades[0] = &addOn;
	FakeBuilding bank;
	bank.Type = &vault;
	bank.Owner = owner.get();

	unsigned const spyBit = 1u << (static_cast<unsigned>(spyLand.ArrayIndex) & 31u);
	Library::Clear();
	Library::Gamma1::Read_Spy_And_Lab(&factory, &ini);
	Check("gamemd: not asked", !Library::Gamma1::Spy_Effects(&plant, spy.get(), false));

	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Read_Spy_And_Lab(&factory, &ini);
	Library::Gamma1::Read_Spy_And_Lab(&vault, &ini);
	Library::Gamma1::Read_Spy_And_Lab(&addOn, &ini);
	owner->Balance = 300;
	spy->Balance = 0;
	Unsorted::CurrentFrame = 40;
	plant.Infiltrate(spy.get());
	Check("custom: gamemd's black-out not made", owner->PowerBlackoutTimer.TimeLeft == 0);
	Check("the money, no more than there is", owner->Balance == 0 && spy->Balance == 300);
	Check("the building's super weapons and its upgrade's started over", !first.IsReady && !second.IsReady
		&& first.RechargeTimer.StartTime == 40 && second.RechargeTimer.TimeLeft == 100);
	Check("the tech stolen", Library::Gamma1::Tech_Stolen(spy.get(), 2) && spy->RecheckTechTree);
	Check("vehicles start veteran", spy->WarFactoryInfiltrated && !spy->BarracksInfiltrated);
	Check("the production shown to the spy", (plant.DisplayProductionTo & spyBit) != 0);

	owner->Balance = 1000;
	spy->Balance = 0;
	plant.DisplayProductionTo = 0;
	bank.Infiltrate(spy.get());
	Check("a quarter of the money", owner->Balance == 750 && spy->Balance == 250);
	Check("the outage's own length", owner->PowerBlackoutTimer.TimeLeft == 300);
	Check("nothing else", bank.DisplayProductionTo == 0 && !Library::Gamma1::Tech_Stolen(spy.get(), 0));

	FakeBuilding plain;
	plain.Type = &addOn;
	plain.Owner = owner.get();
	Check("no SpyEffect.Custom: gamemd's", !Library::Gamma1::Spy_Effects(&plain, spy.get(), false));

	Library::Clear();
	Check("cleared: gamemd's", !Library::Gamma1::Spy_Effects(&plant, spy.get(), false));
	owner->Supers.Clear();
	Retire(plant);
	Retire(bank);
	Retire(plain);
	SessionClass::Instance.GameMode = oldMode;
}

void TestLabs()
{
	int const oldMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 5;
	HouseTypeClass & land = *new HouseTypeClass("G1SLLAND"); // kept: registered
	HouseTypeClass & other = *new HouseTypeClass("G1SLOTHER");
	auto house = std::make_unique<HouseClass>();
	house->Type = &land;
	house->IsHumanPlayer = true;

	BuildingTypeClass & labType = *new BuildingTypeClass("G1SLLAB"); // kept
	labType.SecretLab = true;
	BuildingTypeClass & plainLab = *new BuildingTypeClass("G1SLPLAIN");
	plainLab.SecretLab = true;
	UnitTypeClass & tank = *new UnitTypeClass("G1SLTANK"); // TechLevel -1: never buildable
	AircraftTypeClass & plane = *new AircraftTypeClass("G1SLPLANE");

	CCINIClass ini;
	ini.WriteString("G1SLLAB", "SecretLab.PossibleBoons", "G1SLTANK,g1slplane,G1SLNOTHING");
	ini.WriteString("G1SLLAB", "SecretLab.GenerateOnCapture", "yes");
	ini.WriteString("G1SLPLANE", "Secret.RequiredHouses", "G1SLOTHER");
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Read_Spy_And_Lab(&labType, &ini);
	Library::Gamma1::Read_Spy_And_Lab(&plainLab, &ini);
	Library::Gamma1::Read_Spy_And_Lab(&tank, &ini);
	Library::Gamma1::Read_Spy_And_Lab(&plane, &ini);

	FakeBuilding lab;
	lab.Type = &labType;
	lab.Owner = house.get();
	bool tankOnly = true;
	for (int i = 0; i < 32; ++i) {
		lab.SecretProduction = nullptr;
		Library::Gamma1::Draw_Boon(&lab);
		tankOnly = tankOnly && lab.SecretProduction == &tank;
	}
	Check("the building's own boons; the plane not for this country", tankOnly);

	house->Type = &other;
	bool seenTank = false;
	bool seenPlane = false;
	for (int i = 0; i < 64; ++i) {
		Library::Gamma1::Draw_Boon(&lab);
		seenTank = seenTank || lab.SecretProduction == &tank;
		seenPlane = seenPlane || lab.SecretProduction == &plane;
	}
	Check("the required country: an aircraft boon too", seenTank && seenPlane);

	ini.WriteString("G1SLTANK", "Secret.ForbiddenHouses", "G1SLOTHER");
	Library::Gamma1::Read_Spy_And_Lab(&tank, &ini);
	bool planeOnly = true;
	for (int i = 0; i < 32; ++i) {
		Library::Gamma1::Draw_Boon(&lab);
		planeOnly = planeOnly && lab.SecretProduction == &plane;
	}
	Check("a forbidden country", planeOnly);

	lab.SecretProduction = &tank;
	Library::Gamma1::Captured_Secret_Lab(&lab);
	Check("captured: drawn again", lab.SecretProduction == &plane);
	FakeBuilding kept;
	kept.Type = &plainLab;
	kept.Owner = house.get();
	kept.SecretProduction = &tank;
	Library::Gamma1::Captured_Secret_Lab(&kept);
	Check("captured, no GenerateOnCapture: kept", kept.SecretProduction == &tank);

	Library::Clear();
	lab.SecretProduction = &tank;
	Library::Gamma1::Captured_Secret_Lab(&lab);
	Check("not chosen: kept", lab.SecretProduction == &tank);
	SessionClass::Instance.GameMode = oldMode;
	(void)other;
}

} // namespace

int main()
{
	static World world;
	worldPointer = &world;
	TestPrerequisites();
	TestSpies();
	TestLabs();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
