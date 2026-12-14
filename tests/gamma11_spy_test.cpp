// Library Gamma 11 (Ares 2.0): spy veterancy per kind, EngineerRepairable=,
// GivesBounty=, FactoryOwners.Permanent= and .HasAllPlans=,
// Abductor.MaxHealth= and Abductor.ChangeOwner= against PSIONICSIMMUNE.
// The hooks (Gamma 1's Spy_Effects and veteran cameo, Gamma 6's Academy,
// InfantryClass's engineer cursor and arrival, Gamma 8's bounty, the
// scenario's clear) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma11.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

using namespace W12n;

namespace {

void Select(Library::Id id, CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types)
{
	Library::Clear();
	Library::Select(id);
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
}

void TestSpies()
{
	BuildingTypeClass & harbor = *new BuildingTypeClass("G11HARBOR"); // kept
	BuildingTypeClass & barracks = *new BuildingTypeClass("G11BARRACKS"); // kept
	BuildingTypeClass & oldFactory = *new BuildingTypeClass("G11OLDWAR"); // kept
	oldFactory.Factory = AbstractType::UnitType;
	UnitTypeClass & boat = *new UnitTypeClass("G11BOAT"); // kept
	boat.Naval = true;
	UnitTypeClass & tank = *new UnitTypeClass("G11LANDTANK"); // kept
	AircraftTypeClass & plane = *new AircraftTypeClass("G11PLANE"); // kept
	BuildingTypeClass & wall = *new BuildingTypeClass("G11WALLB"); // kept
	UnitTypeClass & raft = *new UnitTypeClass("G11RAFT"); // kept
	raft.Naval = true;
	raft.Trainable = false;
	CCINIClass ini;
	ini.WriteString("G11HARBOR", "SpyEffect.NavalVeterancy", "yes");
	ini.WriteString("G11HARBOR", "SpyEffect.AircraftVeterancy", "yes");
	ini.WriteString("G11BARRACKS", "SpyEffect.InfantryVeterancy", "yes");
	ini.WriteString("G11OLDWAR", "SpyEffect.UnitVeterancy", "yes");
	HouseClass & spy = *new HouseClass; // kept
	FakeBuilding & dock = *new FakeBuilding; // kept: a building leaves through its house
	dock.Type = &harbor;
	FakeBuilding & camp = *new FakeBuilding; // kept
	camp.Type = &barracks;
	auto const types = {static_cast<TechnoTypeClass *>(&harbor), static_cast<TechnoTypeClass *>(&barracks),
		static_cast<TechnoTypeClass *>(&oldFactory)};

	Select(Library::Id::Gamma10, ini, types);
	Check("gamma10: none", !Library::Gamma11::Spy_Veterancy(&dock, &spy)
		&& !Library::Gamma11::Spied_Builds_Veteran(&spy, &boat));

	Select(Library::Id::Gamma11, ini, types);
	Check("the harbor granted", Library::Gamma11::Spy_Veterancy(&dock, &spy));
	Check("naval units veteran", Library::Gamma11::Spied_Builds_Veteran(&spy, &boat));
	Check("aircraft veteran", Library::Gamma11::Spied_Builds_Veteran(&spy, &plane));
	Check("not land vehicles nor buildings", !Library::Gamma11::Spied_Builds_Veteran(&spy, &tank)
		&& !Library::Gamma11::Spied_Builds_Veteran(&spy, &wall));
	Check("Trainable=no: not veteran", !Library::Gamma11::Spied_Builds_Veteran(&spy, &raft));
	Check("no gamemd flag for them", !spy.WarFactoryInfiltrated && !spy.BarracksInfiltrated);
	FakeUnit ship;
	ship.Type = &boat;
	ship.Owner = &spy;
	Library::Gamma11::Spied_Veteran(&ship);
	Check("a new ship veteran", ship.Veterancy.IsVeteran());
	ship.Veterancy.Veterancy = 2.0f;
	Library::Gamma11::Spied_Veteran(&ship);
	Check("an elite one stays elite", ship.Veterancy.IsElite());
	Check("the barracks: gamemd's flag", Library::Gamma11::Spy_Veterancy(&camp, &spy) && spy.BarracksInfiltrated);
	FakeBuilding & factory = *new FakeBuilding; // kept
	factory.Type = &oldFactory;
	Check("UnitVeterancy= no longer read", !Library::Gamma11::Spy_Veterancy(&factory, &spy));
	Library::Gamma11::Scenario_Cleared();
	Check("gone with the scenario", !Library::Gamma11::Spied_Builds_Veteran(&spy, &boat));
	spy.BarracksInfiltrated = false;
	Library::Clear();
}

void TestEngineersAndBounty()
{
	BuildingTypeClass & fort = *new BuildingTypeClass("G11FORT"); // kept
	BuildingTypeClass & shed = *new BuildingTypeClass("G11SHED"); // kept
	BuildingTypeClass & hut = *new BuildingTypeClass("G11HUT"); // kept
	hut.Repairable = false;
	CCINIClass ini;
	ini.WriteString("G11FORT", "EngineerRepairable", "no");
	ini.WriteString("G11MEEK", "GivesBounty", "no");
	auto const types = {static_cast<TechnoTypeClass *>(&fort), static_cast<TechnoTypeClass *>(&shed),
		static_cast<TechnoTypeClass *>(&hut)};

	HouseTypeClass * countries[2] = {new HouseTypeClass("G11MEEK"), new HouseTypeClass("G11BOLD")}; // kept
	LentArray<HouseTypeClass *> lent(HouseTypeClass::Array, countries, 2);
	HouseClass & meek = *new HouseClass; // kept
	meek.Type = countries[0];
	HouseClass & bold = *new HouseClass; // kept
	bold.Type = countries[1];
	FakeUnit lamb;
	lamb.Owner = &meek;
	FakeUnit wolf;
	wolf.Owner = &bold;

	Select(Library::Id::Gamma10, ini, types);
	Library::Read_General(&ini);
	Check("gamma10: gamemd's, any building", Library::Gamma11::Engineer_Repairable(&fort)
		&& Library::Gamma11::Engineer_Repairable(&hut));
	Check("gamma10: bounty", Library::Gamma11::Gives_Bounty(&lamb));

	Select(Library::Id::Gamma11, ini, types);
	Library::Read_General(&ini);
	Check("EngineerRepairable=no", !Library::Gamma11::Engineer_Repairable(&fort));
	Check("not given: Repairable=", Library::Gamma11::Engineer_Repairable(&shed) && !Library::Gamma11::Engineer_Repairable(&hut));
	Check("GivesBounty=no", !Library::Gamma11::Gives_Bounty(&lamb));
	Check("not given: a bounty", Library::Gamma11::Gives_Bounty(&wolf));
	Library::Clear();
}

void TestPlans(World & world)
{
	world.Reset();
	LentRules lent;
	CCINIClass * const savedIni = CCINIClass::INI_Rules;
	CCINIClass rulesmd;
	CCINIClass::INI_Rules = &rulesmd;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 5;
	static HouseTypeClass redCountry;
	static HouseTypeClass blueCountry;
	std::strcpy(redCountry.ID, "G11RED");
	std::strcpy(blueCountry.ID, "G11BLUE");
	redCountry.ArrayIndex = 0;
	blueCountry.ArrayIndex = 1;
	static HouseTypeClass * countries[] = {&redCountry, &blueCountry};
	HouseTypeClass ** const savedCountries = HouseTypeClass::ArrayItems;
	int const savedCount = HouseTypeClass::ArrayCount;
	HouseTypeClass::ArrayItems = countries;
	HouseTypeClass::ArrayCount = 2;
	HouseClass & red = *new HouseClass; // kept
	red.Type = &redCountry;
	HouseClass & blue = *new HouseClass; // kept
	blue.Type = &blueCountry;
	blue.IsHumanPlayer = true;

	static UnitTypeClass tank;
	static BuildingTypeClass warf;
	static BuildingTypeClass lab;
	static BuildingTypeClass oldLab;
	static BuildingTypeClass library;
	static BuildingTypeClass annex;
	static BuildingTypeClass hall;
	std::strcpy(tank.ID, "G11PTANK");
	std::strcpy(warf.ID, "G11PWARF");
	std::strcpy(lab.ID, "G11PLAB");
	std::strcpy(oldLab.ID, "G11POLDLAB");
	std::strcpy(library.ID, "G11PLIB");
	std::strcpy(annex.ID, "G11PANNEX");
	std::strcpy(hall.ID, "G11PHALL");
	warf.Factory = AbstractType::UnitType;
	rulesmd.WriteString("G11PTANK", "FactoryOwners", "G11RED");
	rulesmd.WriteString("G11PLAB", "FactoryOwners.Permanent", "yes");
	rulesmd.WriteString("G11POLDLAB", "FactoryOwners.HaveAllPlans", "yes");
	rulesmd.WriteString("G11PLIB", "FactoryOwners.HasAllPlans", "yes");
	rulesmd.WriteString("G11PANNEX", "FactoryOwners.Permanent", "yes");
	auto const readAll = [&]() {
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&tank, &warf, &lab, &oldLab, &library, &annex, &hall}) {
			Library::Read_Techno_Type(type, &rulesmd);
		}
	};
	FakeBuilding & own = *new FakeBuilding; // kept
	own.Type = &warf;
	own.Owner = &blue;
	own.InitialOwner = &blue;
	FakeBuilding & old = *new FakeBuilding; // kept
	old.Type = &oldLab;
	old.Owner = &red;
	old.InitialOwner = &red;
	FakeBuilding & study = *new FakeBuilding; // kept
	study.Type = &library;
	study.Owner = &blue;
	study.InitialOwner = &red;
	FakeBuilding & grand = *new FakeBuilding; // kept
	grand.Type = &hall;
	grand.Owner = &red;
	grand.InitialOwner = &red;
	grand.Upgrades[0] = &annex;
	for (FakeBuilding * building : {&own, &old, &study, &grand}) {
		building->InLimbo = false;
	}
	blue.Buildings.AddItem(&own);

	Library::Clear();
	Library::Select(Library::Id::Gamma10);
	readAll();
	Check("gamma10: no HasAllPlans", !Library::Gamma6::Factory_Owners_Met(&blue, &tank));
	Library::Gamma6::Take_Plans(&old, &blue);
	Check("gamma10: HaveAllPlans= still read", Library::Gamma6::Factory_Owners_Met(&blue, &tank));

	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	readAll();
	Library::Gamma6::Take_Plans(&old, &blue);
	Check("gamma11: HaveAllPlans= no longer read", !Library::Gamma6::Factory_Owners_Met(&blue, &tank));
	blue.Buildings.AddItem(&study);
	Check("HasAllPlans=: red's plans while it stands", Library::Gamma6::Factory_Owners_Met(&blue, &tank));
	blue.Buildings.RemoveItem(blue.Buildings.FindItemIndex(&study));
	Check("lost with the building", !Library::Gamma6::Factory_Owners_Met(&blue, &tank));
	Library::Gamma6::Take_Plans(&grand, &blue);
	Check("Permanent= on an upgrade: for good", Library::Gamma6::Factory_Owners_Met(&blue, &tank));

	blue.Buildings.RemoveItem(blue.Buildings.FindItemIndex(&own));
	Library::Clear();
	HouseTypeClass::ArrayItems = savedCountries;
	HouseTypeClass::ArrayCount = savedCount;
	SessionClass::Instance.GameMode = savedMode;
	CCINIClass::INI_Rules = savedIni;
}

void TestAbductor()
{
	WeaponTypeClass & beam = *new WeaponTypeClass("G11BEAM"); // kept
	UnitTypeClass & prison = *new UnitTypeClass("G11PRISON"); // kept
	prison.Passengers = 4;
	static_cast<TechnoTypeClass &>(prison).SizeLimit = 2.0;
	UnitTypeClass & tank = *new UnitTypeClass("G11ATANK"); // kept
	UnitTypeClass & mind = *new UnitTypeClass("G11AMIND"); // kept
	for (UnitTypeClass * type : {&tank, &mind}) {
		type->Strength = 400;
		static_cast<TechnoTypeClass &>(*type).Size = 1.0;
	}
	CCINIClass ini;
	ini.WriteString("G11BEAM", "Abductor", "yes");
	ini.WriteString("G11BEAM", "Abductor.ChangeOwner", "yes");
	ini.WriteString("G11BEAM", "Abductor.MaxHealth", "100");
	ini.WriteString("G11AMIND", "VeteranAbilities", "PSIONICSIMMUNE");
	HouseClass & home = *new HouseClass; // kept
	home.Type = new HouseTypeClass("G11AHOME"); // kept
	HouseClass & foe = *new HouseClass; // kept
	foe.Type = new HouseTypeClass("G11AFOE"); // kept
	FakeUnit firer;
	firer.Type = &prison;
	firer.Owner = &home;
	firer.IsAlive = true;
	firer.InLimbo = false;
	FakeUnit victims[3];
	UnitTypeClass * const types[3] = {&tank, &tank, &mind};
	for (int i = 0; i < 3; ++i) {
		victims[i].Type = types[i];
		victims[i].Owner = &foe;
		victims[i].IsAlive = true;
		victims[i].InLimbo = false;
		victims[i].Health = 80;
	}
	victims[1].Health = 150;
	victims[2].Veterancy.Veterancy = 1.0f;
	TypedFakeBullet bullet;
	bullet.Owner = &firer;
	auto const shoot = [&](FakeUnit & victim) {
		bullet.Target = &victim;
		bullet.WeaponType = &beam;
		return Library::Gamma2::Abduct(&bullet);
	};
	auto const read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_Weapon_Type(&beam, &ini);
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&prison, &tank, &mind}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};

	read(Library::Id::Gamma10);
	Check("gamma10: no MaxHealth", shoot(victims[1]));
	Check("gamma10: PSIONICSIMMUNE changes owner", shoot(victims[2]) && victims[2].LastOwningHouseSet == &home);
	firer.Passengers.FirstPassenger = nullptr;
	firer.Passengers.NumPassengers = 0;
	for (FakeUnit & victim : victims) {
		victim.InLimbo = false;
		victim.Owner = &foe;
		victim.LastOwningHouseSet = nullptr;
		victim.OwningHousesSet = 0;
	}

	read(Library::Id::Gamma11);
	Check("under MaxHealth: abducted", shoot(victims[0]) && victims[0].LastOwningHouseSet == &home);
	Check("above MaxHealth: damage", !shoot(victims[1]));
	Check("PSIONICSIMMUNE: abducted, its owner kept", shoot(victims[2]) && victims[2].OwningHousesSet == 0);
	firer.Passengers.FirstPassenger = nullptr;
	firer.Passengers.NumPassengers = 0;
	Library::Clear();
	bullet.Owner = nullptr;
	bullet.Target = nullptr;
	bullet.WeaponType = nullptr;
}

} // namespace

int main()
{
	static World world;
	TestSpies();
	TestEngineersAndBounty();
	TestPlans(world);
	TestAbductor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
