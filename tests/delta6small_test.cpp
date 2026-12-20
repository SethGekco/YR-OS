// Library Delta 6 (Phobos 0.5): small keys on earlier features.
// PowerPlantEnhancer.MaxCount= through BuildingClass::GetPowerOutput,
// FactoryPlant.MaxCount= through Delta4::Plant_Cost, LimboKill.Counts=
// through Delta3::Super_Launched, ParadropDelay= and ParadropEndDelay=
// (Delta6::Paradrop_Delay; the hook in Mission_ParaDropOverfly is checked
// by the code review), the [General] DefaultToGuardArea= default and
// BunkerableAnyway= through TechnoClass::CanEnterBunker, and
// NoTurret.TrackTarget= (Tracks_Target; the turn in UnitClass::
// UpdateFiring is checked by the code review).
// AllowBerzerkOnAllies= is checked in w12u_receivedamage_test.

#include "w12n_common.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <algorithm>
#include <cstdio>
#include <initializer_list>
#include <vector>

using namespace W12n;

namespace Library {
namespace Delta3 {
extern BuildingClass * (*Limbo_Make)(BuildingTypeClass *, HouseClass *);
extern void (*Limbo_Gone)(BuildingClass *);
} // namespace Delta3
} // namespace Library

namespace {

void Read(Library::Id id, CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types,
	std::initializer_list<SuperWeaponTypeClass *> supers = {})
{
	Library::Clear();
	Library::Select(id);
	Library::Read_General(&ini);
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
	for (SuperWeaponTypeClass * type : supers) {
		Library::Read_Super_Weapon_Type(type, &ini);
	}
}

FakeBuilding & Building(BuildingTypeClass & type, HouseClass & house)
{
	FakeBuilding & building = *new FakeBuilding; // kept
	building.Type = &type;
	building.Owner = &house;
	building.IsAlive = true;
	building.InLimbo = false;
	building.Health = type.Strength;
	building.HasPower = true;
	house.Buildings.AddItem(&building);
	return building;
}

void TestEnhancerMax()
{
	BuildingTypeClass & plant = *new BuildingTypeClass("D6SPLANT"); // kept
	plant.Strength = 1000;
	plant.Power = 100;
	BuildingTypeClass & booster = *new BuildingTypeClass("D6SBOOST"); // kept
	booster.Strength = 500;
	BuildingTypeClass & free = *new BuildingTypeClass("D6SFREE"); // kept
	free.Strength = 500;
	CCINIClass ini;
	ini.WriteString("D6SBOOST", "PowerPlantEnhancer.PowerPlants", "D6SPLANT");
	ini.WriteString("D6SBOOST", "PowerPlantEnhancer.Amount", "10");
	ini.WriteString("D6SBOOST", "PowerPlantEnhancer.Factor", "1.5");
	ini.WriteString("D6SBOOST", "PowerPlantEnhancer.MaxCount", "1");
	ini.WriteString("D6SFREE", "PowerPlantEnhancer.PowerPlants", "D6SPLANT");
	ini.WriteString("D6SFREE", "PowerPlantEnhancer.Amount", "5");
	auto const types = {static_cast<TechnoTypeClass *>(&plant), static_cast<TechnoTypeClass *>(&booster),
		static_cast<TechnoTypeClass *>(&free)};
	HouseClass & house = *new HouseClass; // kept
	FakeBuilding & generator = Building(plant, house);
	FakeBuilding & first = Building(booster, house);
	FakeBuilding & second = Building(booster, house);

	Read(Library::Id::Delta5, ini, types);
	CheckIs("Delta5: MaxCount= not read, both: 100 x 1.5 x 1.5 + 20", generator.BuildingClass::GetPowerOutput(), 245);
	Read(Library::Id::Delta6, ini, types);
	CheckIs("MaxCount=1: one of the two: 100 x 1.5 + 10", generator.BuildingClass::GetPowerOutput(), 160);
	first.EMPLockRemaining = 50;
	CheckIs("the first under EMP: the second counts", generator.BuildingClass::GetPowerOutput(), 160);
	first.EMPLockRemaining = 0;
	FakeBuilding & third = Building(free, house);
	FakeBuilding & fourth = Building(free, house);
	CheckIs("another type without MaxCount=: both of it as well", generator.BuildingClass::GetPowerOutput(), 170);

	Library::Clear();
	for (FakeBuilding * building : {&generator, &first, &second, &third, &fourth}) {
		building->InLimbo = true;
	}
	house.Buildings.Clear();
}

// PowerPlantEnhancer.Range= through BuildingClass::GetPowerOutput.
void TestEnhancerRange()
{
	BuildingTypeClass & plant = *new BuildingTypeClass("D6SRPLANT"); // kept
	plant.Strength = 1000;
	plant.Power = 100;
	BuildingTypeClass & booster = *new BuildingTypeClass("D6SRBOOST"); // kept
	booster.Strength = 500;
	CCINIClass ini;
	ini.WriteString("D6SRBOOST", "PowerPlantEnhancer.PowerPlants", "D6SRPLANT");
	ini.WriteString("D6SRBOOST", "PowerPlantEnhancer.Amount", "10");
	ini.WriteString("D6SRBOOST", "PowerPlantEnhancer.Range", "5");
	auto const types = {static_cast<TechnoTypeClass *>(&plant), static_cast<TechnoTypeClass *>(&booster)};
	HouseClass & house = *new HouseClass; // kept
	FakeBuilding & generator = Building(plant, house);
	generator.Location = CoordStruct{10 * 256 + 128, 10 * 256 + 128, 0};
	FakeBuilding & near = Building(booster, house);
	near.Location = CoordStruct{13 * 256 + 128, 10 * 256 + 128, 0};
	FakeBuilding & far = Building(booster, house);
	far.Location = CoordStruct{30 * 256 + 128, 10 * 256 + 128, 0};

	Read(Library::Id::Delta5, ini, types);
	CheckIs("Delta5: Range= not read, both: 100 + 20", generator.BuildingClass::GetPowerOutput(), 120);
	Read(Library::Id::Delta6, ini, types);
	CheckIs("Range=5: only the near one: 100 + 10", generator.BuildingClass::GetPowerOutput(), 110);
	far.Location = CoordStruct{12 * 256 + 128, 12 * 256 + 128, 0};
	CheckIs("moved near: both", generator.BuildingClass::GetPowerOutput(), 120);

	Library::Clear();
	for (FakeBuilding * building : {&generator, &near, &far}) {
		building->InLimbo = true;
	}
	house.Buildings.Clear();
}

void TestPlantMax()
{
	BuildingTypeClass & lab = *new BuildingTypeClass("D6SLAB"); // kept
	lab.UnitsCostBonus = 0.5f;
	UnitTypeClass & tank = *new UnitTypeClass("D6STANK"); // kept
	CCINIClass ini;
	ini.WriteString("D6SLAB", "FactoryPlant.MaxCount", "1");
	auto const types = {static_cast<TechnoTypeClass *>(&lab), static_cast<TechnoTypeClass *>(&tank)};
	HouseTypeClass & country = *new HouseTypeClass("D6SLAND"); // kept
	HouseClass & house = *new HouseClass; // kept
	house.Type = &country;
	FakeBuilding one;
	one.Type = &lab;
	FakeBuilding two;
	two.Type = &lab;
	house.FactoryPlants.AddItem(&one);
	house.FactoryPlants.AddItem(&two);
	house.CalculateCostMultipliers();

	Read(Library::Id::Delta5, ini, types);
	Check("Delta5: both plants (gamemd's 0.25)", Library::Delta4::Plant_Cost(&house, &tank) == 0.25);
	Read(Library::Id::Delta6, ini, types);
	Check("FactoryPlant.MaxCount=1: one plant", Library::Delta4::Plant_Cost(&house, &tank) == 0.5);
	ini.WriteString("D6SLAB", "FactoryPlant.MaxCount", "0");
	Read(Library::Id::Delta6, ini, types);
	Check("MaxCount=0: none", Library::Delta4::Plant_Cost(&house, &tank) == 1.0);
	ini.WriteString("D6SLAB", "FactoryPlant.MaxCount", "-1");
	Read(Library::Id::Delta6, ini, types);
	Check("MaxCount=-1: no limit", Library::Delta4::Plant_Cost(&house, &tank) == 0.25);

	Library::Clear();
	house.FactoryPlants.Clear();
}

std::vector<BuildingClass *> made;
std::vector<BuildingClass *> gone;

BuildingClass * Make(BuildingTypeClass * type, HouseClass * house)
{
	FakeBuilding * const building = new FakeBuilding; // kept
	building->Type = type;
	building->Owner = house;
	building->IsAlive = true;
	building->InLimbo = true;
	building->IsOnMap = false;
	building->Health = type->Strength;
	house->AddTracking(building);
	made.push_back(building);
	return building;
}

void Gone(BuildingClass * building)
{
	building->Owner->RemoveTracking(building);
	building->IsAlive = false;
	gone.push_back(building);
}

bool Went(BuildingClass const * building)
{
	return std::find(gone.begin(), gone.end(), building) != gone.end();
}

void TestKillCounts()
{
	BuildingTypeClass & hut = *new BuildingTypeClass("D6SHUT"); // kept
	hut.Strength = 100;
	SuperWeaponTypeClass & deliver = *new SuperWeaponTypeClass("D6SDELIVER"); // kept
	SuperWeaponTypeClass & kill = *new SuperWeaponTypeClass("D6SKILL");       // kept
	CCINIClass ini;
	ini.WriteString("D6SDELIVER", "LimboDelivery.Types", "D6SHUT, D6SHUT, D6SHUT, D6SHUT, D6SHUT");
	ini.WriteString("D6SDELIVER", "LimboDelivery.IDs", "4, 4, 4, 5, 5");
	ini.WriteString("D6SKILL", "LimboKill.IDs", "4, 5");
	ini.WriteString("D6SKILL", "LimboKill.Counts", "2");
	auto const types = {static_cast<TechnoTypeClass *>(&hut)};
	auto const supers = {&deliver, &kill};
	HouseTypeClass & land = *new HouseTypeClass("D6SLIMBO"); // kept
	HouseClass & own = *new HouseClass; // kept
	own.Type = &land;
	own.ArrayIndex = 0;
	SuperClass & giver = *new SuperClass(&deliver, &own); // kept
	SuperClass & killer = *new SuperClass(&kill, &own);   // kept
	auto const make = Library::Delta3::Limbo_Make;
	auto const go = Library::Delta3::Limbo_Gone;
	Library::Delta3::Limbo_Make = &Make;
	Library::Delta3::Limbo_Gone = &Gone;

	Read(Library::Id::Delta5, ini, types, supers);
	Library::Delta3::Super_Launched(&giver);
	Library::Delta3::Super_Launched(&killer);
	Check("Delta5: Counts= not read, every one goes", made.size() == 5 && gone.size() == 5);

	Read(Library::Id::Delta6, ini, types, supers);
	made.clear();
	gone.clear();
	Library::Delta3::Super_Launched(&giver);
	Check("five delivered", made.size() == 5 && Library::Delta3::Limbo_Count(&own, 4) == 3);
	Library::Delta3::Super_Launched(&killer);
	Check("Counts=2: two of ID 4, the first delivered", Went(made[0]) && Went(made[1]) && !Went(made[2])
		&& Library::Delta3::Limbo_Count(&own, 4) == 1);
	Check("no count for ID 5: both", Went(made[3]) && Went(made[4]) && Library::Delta3::Limbo_Count(&own, 5) == 0);
	Library::Delta3::Super_Launched(&killer);
	Check("again: the last of ID 4", Went(made[2]) && Library::Delta3::Limbo_Count(&own, 4) == 0);

	Library::Clear();
	Library::Delta3::Limbo_Make = make;
	Library::Delta3::Limbo_Gone = go;
	own.Buildings.Clear();
	made.clear();
	gone.clear();
}

void TestParadropDelay()
{
	AircraftTypeClass & quick = *new AircraftTypeClass("D6SQUICK"); // kept
	AircraftTypeClass & plain = *new AircraftTypeClass("D6SPLAIN"); // kept
	AircraftTypeClass & odd = *new AircraftTypeClass("D6SODD");     // kept
	CCINIClass ini;
	auto const types = {static_cast<TechnoTypeClass *>(&quick), static_cast<TechnoTypeClass *>(&plain),
		static_cast<TechnoTypeClass *>(&odd)};
	FakeAircraft quickOne;
	quickOne.Type = &quick;
	FakeAircraft plainOne;
	plainOne.Type = &plain;
	FakeAircraft oddOne;
	oddOne.Type = &odd;

	Read(Library::Id::Delta6, ini, types);
	Check("nothing given: 5 and 5", Library::Delta6::Paradrop_Delay(&plainOne, false, 5) == 5
		&& Library::Delta6::Paradrop_Delay(&plainOne, true, 5) == 5);
	ini.WriteString("General", "ParadropDelay", "3");
	ini.WriteString("General", "ParadropEndDelay", "9");
	ini.WriteString("D6SQUICK", "ParadropDelay", "2");
	ini.WriteString("D6SODD", "ParadropDelay", "-4");
	ini.WriteString("D6SODD", "ParadropEndDelay", "-1");
	Read(Library::Id::Delta5, ini, types);
	Check("Delta5: gamemd's 5", Library::Delta6::Paradrop_Delay(&quickOne, false, 5) == 5
		&& Library::Delta6::Paradrop_Delay(&quickOne, true, 5) == 5);
	Read(Library::Id::Delta6, ini, types);
	Check("[General]: 3 between, 9 at the end", Library::Delta6::Paradrop_Delay(&plainOne, false, 5) == 3
		&& Library::Delta6::Paradrop_Delay(&plainOne, true, 5) == 9);
	Check("the type's own 2, its end delay [General]'s", Library::Delta6::Paradrop_Delay(&quickOne, false, 5) == 2
		&& Library::Delta6::Paradrop_Delay(&quickOne, true, 5) == 9);
	Check("negative: 1 (the straight flight not built)", Library::Delta6::Paradrop_Delay(&oddOne, false, 5) == 1
		&& Library::Delta6::Paradrop_Delay(&oddOne, true, 5) == 1);
	Library::Clear();
}

void TestGuardDefault()
{
	UnitTypeClass & loose = *new UnitTypeClass("D6SLOOSE"); // kept
	UnitTypeClass & firm = *new UnitTypeClass("D6SFIRM");   // kept
	CCINIClass ini;
	ini.WriteString("General", "DefaultToGuardArea", "yes");
	ini.WriteString("D6SFIRM", "DefaultToGuardArea", "no");
	auto const types = {static_cast<TechnoTypeClass *>(&loose), static_cast<TechnoTypeClass *>(&firm)};

	loose.DefaultToGuardArea = false;
	firm.DefaultToGuardArea = false;
	Read(Library::Id::Delta5, ini, types);
	Check("Delta5: no default", !loose.DefaultToGuardArea);
	Read(Library::Id::Delta6, ini, types);
	Check("[General] DefaultToGuardArea=yes: a type without its own", loose.DefaultToGuardArea);
	Check("a type's own no stays", !firm.DefaultToGuardArea);
	// A map's [General] after the rules: the type that never gave it
	// follows; the one that did keeps its own.
	CCINIClass map;
	map.WriteString("General", "DefaultToGuardArea", "no");
	firm.DefaultToGuardArea = true; // as the type's own read would leave a yes
	Library::Read_General(&map);
	Library::Read_Techno_Type(&loose, &map);
	Library::Read_Techno_Type(&firm, &map);
	Check("the map's no: the type without its own follows", !loose.DefaultToGuardArea);
	Check("the type with its own keeps it", firm.DefaultToGuardArea);
	Library::Clear();
	loose.DefaultToGuardArea = false;
	firm.DefaultToGuardArea = false;
}

} // namespace

namespace {

void TestBunkerable()
{
	UnitTypeClass & cart = *new UnitTypeClass("D6SBCART"); // kept
	cart.Bunkerable = true;
	cart.Turret = false;
	UnitTypeClass & plain = *new UnitTypeClass("D6SBPLAIN"); // kept
	plain.Bunkerable = true;
	plain.Turret = false;
	UnitTypeClass & never = *new UnitTypeClass("D6SBNEVER"); // kept
	never.Bunkerable = false;
	FakeUnit cartOne;
	cartOne.Type = &cart;
	FakeUnit plainOne;
	plainOne.Type = &plain;
	FakeUnit neverOne;
	neverOne.Type = &never;
	CCINIClass ini;
	ini.WriteString("D6SBCART", "BunkerableAnyway", "yes");
	ini.WriteString("D6SBNEVER", "BunkerableAnyway", "yes");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		for (UnitTypeClass * type : {&cart, &plain, &never}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};
	read(Library::Id::Delta5);
	Check("Delta5: no turret, no bunker", !cartOne.CanEnterBunker());
	read(Library::Id::Delta6);
	Check("BunkerableAnyway=yes: in without a turret", cartOne.CanEnterBunker());
	Check("not given: gamemd's tests", !plainOne.CanEnterBunker());
	Check("Bunkerable=no still keeps it out", !neverOne.CanEnterBunker());
	Library::Clear();
}

void TestTrackTarget()
{
	UnitTypeClass & bare = *new UnitTypeClass("D6STBARE"); // kept
	bare.Turret = false;
	UnitTypeClass & stiff = *new UnitTypeClass("D6STSTIFF"); // kept
	stiff.Turret = false;
	UnitTypeClass & turret = *new UnitTypeClass("D6STTURRET"); // kept
	turret.Turret = true;
	FakeUnit bareOne;
	bareOne.Type = &bare;
	FakeUnit stiffOne;
	stiffOne.Type = &stiff;
	FakeUnit turretOne;
	turretOne.Type = &turret;
	CCINIClass ini;
	ini.WriteString("General", "NoTurret.TrackTarget", "yes");
	ini.WriteString("D6STSTIFF", "NoTurret.TrackTarget", "no");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		for (UnitTypeClass * type : {&bare, &stiff, &turret}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};
	read(Library::Id::Delta5);
	Check("Delta5: no", !Library::Delta6::Tracks_Target(&bareOne));
	read(Library::Id::Delta6);
	Check("[General] yes: tracks", Library::Delta6::Tracks_Target(&bareOne));
	Check("the type's own no", !Library::Delta6::Tracks_Target(&stiffOne));
	Check("a turret: not asked", !Library::Delta6::Tracks_Target(&turretOne));
	Library::Clear();
}

// Sinkable=, SinkSpeed=, Sinkable.SquidGrab=, HoverDrownable= asked
// directly; the deaths, the squid's cull and the hover's drop are checked
// in w15u_unitdamage_test, w17a_squid_test and w13m_hoverprocess_test.
void TestSinkKeys()
{
	UnitTypeClass & ship = *new UnitTypeClass("D6SKSHIP"); // kept
	UnitTypeClass & plain = *new UnitTypeClass("D6SKPLAIN"); // kept
	FakeUnit shipOne;
	shipOne.Type = &ship;
	FakeUnit plainOne;
	plainOne.Type = &plain;
	CCINIClass ini;
	ini.WriteString("General", "SinkSpeed", "7");
	ini.WriteString("General", "HoverDrownable", "no");
	ini.WriteString("D6SKSHIP", "Sinkable", "no");
	ini.WriteString("D6SKSHIP", "SinkSpeed", "9");
	ini.WriteString("D6SKSHIP", "Sinkable.SquidGrab", "no");
	ini.WriteString("D6SKSHIP", "HoverDrownable", "yes");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		for (UnitTypeClass * type : {&ship, &plain}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};
	read(Library::Id::Delta5);
	Check("Delta5: gamemd's", Library::Delta6::Sinkable(&shipOne) == -1 && Library::Delta6::Sink_Speed(&shipOne) == 5
		&& Library::Delta6::Squid_Sinks(&shipOne) && Library::Delta6::Hover_Drowns(&plainOne));
	read(Library::Id::Delta6);
	CheckIs("the type's Sinkable=no", Library::Delta6::Sinkable(&shipOne), 0);
	CheckIs("[General] Sinkable= not given: gamemd's", Library::Delta6::Sinkable(&plainOne), -1);
	CheckIs("the type's SinkSpeed=", Library::Delta6::Sink_Speed(&shipOne), 9);
	CheckIs("[General] SinkSpeed=", Library::Delta6::Sink_Speed(&plainOne), 7);
	Check("the type's SquidGrab=no", !Library::Delta6::Squid_Sinks(&shipOne));
	Check("SquidGrab= not given: yes", Library::Delta6::Squid_Sinks(&plainOne));
	Check("the type's HoverDrownable=yes over [General] no", Library::Delta6::Hover_Drowns(&shipOne));
	Check("[General] HoverDrownable=no", !Library::Delta6::Hover_Drowns(&plainOne));
	Library::Clear();
}

// BuildingSell=, BuildingSell.IgnoreUnsellable= and BuildingUndeploy=.
void TestBuildingSell()
{
	HouseTypeClass & country = *new HouseTypeClass; // kept
	HouseClass & house = *new HouseClass;           // kept
	house.Type = &country;
	WarheadTypeClass * const sell = new WarheadTypeClass("D6BSSELL");   // kept
	WarheadTypeClass * const force = new WarheadTypeClass("D6BSFORCE"); // kept
	WarheadTypeClass * const pack = new WarheadTypeClass("D6BSPACK");   // kept
	BuildingTypeClass & plain = *new BuildingTypeClass("D6BSPLAIN");    // kept
	BuildingTypeClass & yard = *new BuildingTypeClass("D6BSYARD");      // kept
	UnitTypeClass & mcv = *new UnitTypeClass("D6BSMCV");                // kept
	yard.UndeploysInto = &mcv;
	CCINIClass ini;
	ini.WriteString("D6BSSELL", "BuildingSell", "yes");
	ini.WriteString("D6BSFORCE", "BuildingSell", "yes");
	ini.WriteString("D6BSFORCE", "BuildingSell.IgnoreUnsellable", "yes");
	ini.WriteString("D6BSPACK", "BuildingUndeploy", "yes");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		for (WarheadTypeClass * warhead : {sell, force, pack}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
	};
	FakeBuilding building;
	building.Owner = &house;
	building.Location = CoordStruct{10 * 256 + 128, 10 * 256 + 128, 0};
	auto ready = [&](BuildingTypeClass & type) {
		building.Type = &type;
		building.HasBuildUp = true;
		building.BState = 1;
		building.CurrentMission = Mission::Guard;
		building.QueuedMission = Mission::None;
		building.ArchiveTarget = nullptr;
		type.Unsellable = false;
	};
	auto selling = [&]() {
		return building.CurrentMission == Mission::Selling || building.QueuedMission == Mission::Selling;
	};

	read(Library::Id::Delta5);
	ready(plain);
	Library::Delta6::Building_Hit(sell, &building);
	Check("Delta5: not sold", !selling());

	read(Library::Id::Delta6);
	ready(plain);
	Library::Delta6::Building_Hit(sell, &building);
	Check("BuildingSell=yes: sold", selling());
	ready(plain);
	plain.Unsellable = true;
	Library::Delta6::Building_Hit(sell, &building);
	Check("BuildingSell=yes, Unsellable=yes: not sold", !selling());
	plain.Unsellable = true;
	Library::Delta6::Building_Hit(force, &building);
	Check("IgnoreUnsellable=yes: sold all the same", selling());
	ready(plain);
	building.HasBuildUp = false;
	Library::Delta6::Building_Hit(force, &building);
	Check("IgnoreUnsellable=yes, no build-up: not sold", !selling());
	ready(plain);
	Library::Delta6::Building_Hit(pack, &building);
	Check("BuildingUndeploy=yes, no UndeploysInto=: nothing", !selling());
	ready(yard);
	Library::Delta6::Building_Hit(pack, &building);
	Check("BuildingUndeploy=yes: packs up on its own cell", selling()
		&& building.ArchiveTarget == building.GetCell());
	ready(yard);
	building.ArchiveTarget = building.GetCell();
	Library::Delta6::Building_Hit(sell, &building);
	Check("BuildingSell=yes, an UndeploysInto= one: sold, no cell", selling() && building.ArchiveTarget == nullptr);
	ready(plain);
	building.CurrentMission = Mission::Construction;
	Library::Delta6::Building_Hit(sell, &building);
	CheckIs("being built: left alone", static_cast<int>(building.QueuedMission), static_cast<int>(Mission::None));
	FakeUnit tank;
	Library::Delta6::Building_Hit(sell, &tank);
	Check("a vehicle: nothing", tank.QueuedMission == Mission::None);
	building.CurrentMission = Mission::None;
	building.QueuedMission = Mission::None;
	building.ArchiveTarget = nullptr;
	building.Type = &plain;
	Library::Clear();
}

struct Returned
{
	WarheadTypeClass * Warhead;
	int Damage;
	bool Full;
	TechnoClass * At;
	TechnoClass * From;
	HouseClass * House;
};
std::vector<Returned> returned;

void Record_Return(WarheadTypeClass * warhead, int damage, bool full, TechnoClass * at, TechnoClass * from,
	HouseClass * house)
{
	returned.push_back(Returned{warhead, damage, full, at, from, house});
}

// ReturnWarhead= (Phobos 0.5) through Delta 2's Detonated: one back at
// the firer from each techno reached, owned by it.
void TestReturnWarhead()
{
	HouseTypeClass & country = *new HouseTypeClass; // kept
	HouseClass & mine = *new HouseClass;            // kept
	HouseClass & theirs = *new HouseClass;          // kept
	mine.Type = theirs.Type = &country;
	mine.ArrayIndex = 0;
	theirs.ArrayIndex = 1;
	UnitTypeClass & tank = *new UnitTypeClass("D6RWTANK"); // kept
	WarheadTypeClass * const back = new WarheadTypeClass("D6RWBACK");     // kept
	WarheadTypeClass * const enemies = new WarheadTypeClass("D6RWENEMY"); // kept
	WarheadTypeClass * const foot = new WarheadTypeClass("D6RWFOOT");     // kept
	WarheadTypeClass * const never = new WarheadTypeClass("D6RWNEVER");   // kept
	WarheadTypeClass * const each = new WarheadTypeClass("D6RWEACH");     // kept
	WarheadTypeClass * const home = new WarheadTypeClass("D6RWHOME");     // kept
	for (WarheadTypeClass * const warhead : {back, enemies, foot, never, each, home}) {
		warhead->CellSpread = 2.0f;
		for (double & verses : warhead->Verses) {
			verses = 1.0;
		}
	}
	CCINIClass ini;
	for (char const * section : {"D6RWBACK", "D6RWENEMY", "D6RWFOOT", "D6RWNEVER", "D6RWEACH"}) {
		ini.WriteString(section, "ReturnWarhead", "D6RWHOME");
		ini.WriteString(section, "ReturnWarhead.Damage", "30");
		ini.WriteString(section, "ReturnWarhead.Chance", "100%");
	}
	ini.WriteString("D6RWENEMY", "ReturnWarhead.AffectsHouse", "enemies");
	ini.WriteString("D6RWENEMY", "ReturnWarhead.FullDetonation", "no");
	ini.WriteString("D6RWFOOT", "ReturnWarhead.AffectsTarget", "infantry");
	ini.WriteString("D6RWNEVER", "ReturnWarhead.Chance", "0");
	ini.WriteString("D6RWEACH", "ReturnWarhead.Chance", "0.0001");
	ini.WriteString("CombatDamage", "ReturnWarhead.ApplyChancePerTarget", "yes");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		for (WarheadTypeClass * const warhead : {back, enemies, foot, never, each, home}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
	};
	auto place = [&](FakeUnit & unit, HouseClass & house, int x) {
		unit.Type = &tank;
		unit.Owner = &house;
		unit.IsAlive = true;
		unit.IsOnMap = true;
		unit.InLimbo = false;
		unit.Health = 100;
		unit.Location = CoordStruct{x, 1000, 0};
	};
	FakeUnit firer;
	place(firer, mine, 1000 + 10 * 256);
	FakeUnit first;
	place(first, theirs, 1000);
	FakeUnit second;
	place(second, theirs, 1100);
	FakeUnit own;
	place(own, mine, 1200);
	FakeUnit far;
	place(far, theirs, 1000 + 4 * 256);
	auto (*const saved)(WarheadTypeClass *, int, bool, TechnoClass *, TechnoClass *, HouseClass *)
		= Library::Delta6::Return_Detonation;
	Library::Delta6::Return_Detonation = &Record_Return;
	CoordStruct const at{1000, 1000, 0};
	auto blow = [&](WarheadTypeClass * warhead, TechnoClass * by) {
		returned.clear();
		Library::Delta2::Detonated(warhead, at, by, nullptr);
		return static_cast<int>(returned.size());
	};

	read(Library::Id::Delta5);
	CheckIs("Delta5: none", blow(back, &firer), 0);
	read(Library::Id::Delta6);
	CheckIs("Delta6: one from each techno in the spread (all houses)", blow(back, &firer), 3);
	Check("... at the firer, from that techno, its house's, 30, a full detonation",
		returned[0].At == &firer && returned[0].Warhead == home && returned[0].Damage == 30 && returned[0].Full
		&& returned[0].From == &first && returned[0].House == &theirs);
	CheckIs("AffectsHouse=enemies: the two of the other house", blow(enemies, &firer), 2);
	Check("... FullDetonation=no", !returned[0].Full && !returned[1].Full);
	CheckIs("AffectsTarget=infantry: no vehicle sends one", blow(foot, &firer), 0);
	CheckIs("Chance=0: none", blow(never, &firer), 0);
	Check("ApplyChancePerTarget=yes ([CombatDamage]): the detonation's roll passes",
		Library::Delta6::Return_Roll(each));
	CheckIs("no firer: none", blow(back, nullptr), 0);
	firer.Health = 0;
	CheckIs("the firer dead: none", blow(back, &firer), 0);
	firer.Health = 100;
	place(firer, mine, 1050);
	CheckIs("the firer in its own spread: not from itself", blow(back, &firer), 3);
	Library::Delta6::Return_Detonation = saved;
	Library::Clear();
	for (FakeUnit * unit : {&firer, &first, &second, &own, &far}) {
		unit->IsAlive = false;
		unit->IsOnMap = false;
		unit->Owner = nullptr;
	}
}

} // namespace

int main()
{
	static World world;
	TestEnhancerMax();
	TestEnhancerRange();
	TestPlantMax();
	TestKillCounts();
	TestParadropDelay();
	TestGuardDefault();
	TestBunkerable();
	TestTrackTarget();
	TestSinkKeys();
	TestBuildingSell();
	TestReturnWarhead();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
