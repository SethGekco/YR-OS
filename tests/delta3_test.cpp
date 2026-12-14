// Library Delta 3 (Phobos 0.3 and 0.3.0.1), batch a: the series and
// 0.3's changes to Delta 2's features, on the wave 10a world. The series
// (Delta 2's keys go on); the shield warhead keys renamed
// Shield.Penetrate= and Shield.Break=; script actions 71, 72 and 73
// renumbered 10100, 10103 and 10101; radiation: no owner by default
// (Rad.NoOwner= gone), a type's RadHasOwner= and RadHasInvoker= (an
// invoker forgotten when it goes), [Radiation]'s delays for every type
// unless UseGlobalRadApplicationDelay=no, RadSiteWarhead.Detonate= (the
// warhead goes off on the techno: MapClass::DamageArea's blow), and none
// off the map (0.3.0.1). Lighting is switched off so the light sources
// only record their levels.
#include "w10a_world.h"
#include "fakes.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta1.h"
#include "library/delta2.h"
#include "library/library.h"
#include "lighting/lightsourceclass.h"
#include "radsite/radsiteclass.h"
#include "team/scripttypeclass.h"
#include "team/teamclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

using namespace W10a;

namespace {

void TestSeries()
{
	Library::Clear();
	Check("none: series 0", Library::Delta_Series() == 0);
	Library::Select(Library::Id::Delta2);
	Check("Delta2: series 2", Library::Delta_Series() == 2);
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Check("Delta3: series 3, Delta 2 and 1 on", Library::Delta_Series() == 3 && Library::Delta2::In_Series()
		&& Library::Delta1::In_Series());
	Check("Delta3: the name", std::string(Library::Name(Library::Id::Delta3)) == "Delta3"
		&& Library::Find("Delta3") == Library::Id::Delta3);
	Library::Clear();
}

void Place(FakeUnit & unit, UnitTypeClass & type)
{
	unit.Type = &type;
	unit.IsAlive = true;
	unit.IsOnMap = true;
	unit.InLimbo = false;
	unit.Health = 100;
}

void TestShieldNames(World & world)
{
	world.Reset();
	UnitTypeClass & tank = *new UnitTypeClass("D3STANK");           // kept
	WarheadTypeClass & oldName = *new WarheadTypeClass("D3SOLD");   // kept
	WarheadTypeClass & newName = *new WarheadTypeClass("D3SNEW");   // kept
	WarheadTypeClass & oldBreak = *new WarheadTypeClass("D3SOLDB"); // kept
	WarheadTypeClass & newBreak = *new WarheadTypeClass("D3SNEWB"); // kept
	CCINIClass ini;
	ini.WriteString("ShieldTypes", "0", "D3SHIELD");
	ini.WriteString("D3SHIELD", "Strength", "1000");
	ini.WriteString("D3STANK", "ShieldType", "D3SHIELD");
	ini.WriteString("D3SOLD", "PenetratesShield", "yes");
	ini.WriteString("D3SNEW", "Shield.Penetrate", "yes");
	ini.WriteString("D3SOLDB", "BreaksShield", "yes");
	ini.WriteString("D3SNEWB", "Shield.Break", "yes");
	auto read = [&]() {
		Library::Delta2::Read_Shield_Types(&ini);
		Library::Read_Techno_Type(&tank, &ini);
		for (WarheadTypeClass * warhead : {&oldName, &newName, &oldBreak, &newBreak}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
	};
	FakeUnit unit;
	Place(unit, tank);
	auto passes = [&](WarheadTypeClass & warhead) {
		int damage = 30;
		return !Library::Delta2::Shield_Takes(&unit, &damage, 0, &warhead, false) && damage == 30;
	};
	auto breaks = [&](WarheadTypeClass & warhead) {
		int damage = 1;
		Library::Delta2::Shield_Takes(&unit, &damage, 0, &warhead, false);
		bool const broken = Library::Delta2::Shield_Strength(&unit) == 0;
		Library::Delta2::Forget_Shield(&unit);
		return broken;
	};

	Library::Clear();
	Library::Select(Library::Id::Delta2);
	read();
	Check("Delta2: PenetratesShield= passes", passes(oldName));
	Check("Delta2: Shield.Penetrate= not read", !passes(newName));
	Check("Delta2: BreaksShield= breaks", breaks(oldBreak));
	Check("Delta2: Shield.Break= not read", !breaks(newBreak));

	Library::Clear();
	Library::Select(Library::Id::Delta3);
	read();
	Check("Delta3: Shield.Penetrate= passes", passes(newName));
	Check("Delta3: PenetratesShield= not read", !passes(oldName));
	Check("Delta3: Shield.Break= breaks", breaks(newBreak));
	Check("Delta3: BreaksShield= not read", !breaks(oldBreak));
	Library::Delta2::Forget_Shield(&unit);
	Library::Clear();
}

void Member(FakeUnit & unit, UnitTypeClass & type, HouseClass * owner, FootClass * next)
{
	unit.Type = &type;
	unit.Owner = owner;
	unit.IsAlive = true;
	unit.IsOnMap = true;
	unit.InLimbo = false;
	unit.Health = 100;
	unit.NextTeamMember = next;
}

void TestScriptNumbers(World & world)
{
	world.Reset();
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	UnitTypeClass & apc = *new UnitTypeClass("D3IAPC");   // kept
	apc.Passengers = 3;
	apc.SizeLimit = 2.0;
	UnitTypeClass & bike = *new UnitTypeClass("D3IBIKE"); // kept
	static_cast<TechnoTypeClass &>(bike).Size = 2.0;
	UnitTypeClass & tank = *new UnitTypeClass("D3ITANK"); // kept
	tank.Ammo = 5;
	FakeUnit transport;
	FakeUnit rider;
	FakeUnit gunner;
	Member(gunner, tank, house.get(), nullptr);
	Member(rider, bike, house.get(), &gunner);
	Member(transport, apc, house.get(), &rider);
	TeamClass team;
	team.Owner = house.get();
	team.FirstUnit = &transport;
	ScriptActionNode node{};

	Library::Clear();
	Library::Select(Library::Id::Delta3);
	for (int old : {71, 72, 73}) {
		node.Action = old;
		char name[48];
		std::snprintf(name, sizeof(name), "Delta3: %d not ours", old);
		Check(name, !Library::Delta2::Script_Step(&team, node, true));
	}
	node.Action = 10103;
	team.StepCompleted = false;
	Check("10103 Load onto Transports", Library::Delta2::Script_Step(&team, node, true) && team.StepCompleted
		&& rider.LastDestinationSet == &transport && rider.QueuedMission == Mission::Enter);
	node.Action = 10101;
	team.StepCompleted = false;
	gunner.Ammo = 2;
	Library::Delta2::Script_Step(&team, node, true);
	Check("10101: not full: waits", !team.StepCompleted);
	gunner.Ammo = 5;
	Library::Delta2::Script_Step(&team, node, false);
	Check("10101: full: on", team.StepCompleted);
	node.Action = 10100;
	node.Argument = 2;
	team.StepCompleted = false;
	Check("10100 Timed Area Guard taken", Library::Delta2::Script_Step(&team, node, true));
	Check("10100: area guard", gunner.QueuedMission == Mission::Area_Guard && !team.StepCompleted);
	Unsorted::CurrentFrame += 30;
	Library::Delta2::Script_Step(&team, node, false);
	Check("10100: 2 seconds: on", team.StepCompleted);

	Library::Clear();
	Library::Select(Library::Id::Delta2);
	node.Action = 10101;
	Check("Delta2: 10101 not ours", !Library::Delta2::Script_Step(&team, node, true));
	node.Action = 73;
	Check("Delta2: 73 still ours", Library::Delta2::Script_Step(&team, node, true));
	team.FirstUnit = nullptr;
	team.Owner = nullptr;
	Library::Clear();
}

WeaponTypeClass * Weapon(char const * id, int level)
{
	WeaponTypeClass * const weapon = new WeaponTypeClass; // never deleted
	std::strcpy(weapon->ID, id);
	weapon->RadLevel = level;
	return weapon;
}

RadSiteClass * Site_On(CellStruct const & cell, char const * type, HouseClass const * owner)
{
	for (int index = 0; index < RadSiteClass::Array.Count; ++index) {
		RadSiteClass * const site = RadSiteClass::Array.Items[index];
		char const * const name = Library::Delta2::Rad_Site_Type(site);
		bool const sameType = type == nullptr ? name == nullptr : name != nullptr && std::strcmp(name, type) == 0;
		if (site->BaseCell.X == cell.X && site->BaseCell.Y == cell.Y && sameType
			&& Library::Delta2::Rad_Site_Owner(site) == owner) {
			return site;
		}
	}
	return nullptr;
}

void Stand(FakeFoot & foot, UnitTypeClass * type, HouseClass * owner, CellStruct const & cell)
{
	foot.TypePtr = type;
	foot.IsAlive = true;
	foot.InLimbo = false;
	foot.Owner = owner;
	foot.Location = CoordStruct{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
}

void TestRadiation(World & world)
{
	world.Reset();
	Unsorted::CurrentFrame = 100;
	world.Scenario.Theater = 0;
	RulesClass & rules = world.Rules;
	WarheadTypeClass * const plainWarhead = WarheadTypeClass::FindOrAllocate("D3PLAINWH");
	rules.RadDurationMultiple = 10;
	rules.RadApplicationDelay = 16;
	rules.RadLevelMax = 500;
	rules.RadLevelDelay = 90;
	rules.RadLightDelay = 60;
	rules.RadLevelFactor = 0.2;
	rules.RadLightFactor = 2.0;
	rules.RadTintFactor = 1.0;
	rules.RadColor = ColorStruct{0, 255, 0};
	rules.RadSiteWarhead = plainWarhead;
	WeaponTypeClass * const ownGun = Weapon("D3EOWN", 200);
	WeaponTypeClass * const invokeGun = Weapon("D3EINVOKE", 200);
	WeaponTypeClass * const blastGun = Weapon("D3EBLAST", 200);
	WeaponTypeClass * const plain = Weapon("D3EPLAIN", 100);
	CCINIClass ini;
	ini.WriteString("RadiationTypes", "0", "D3EOWNED");
	ini.WriteString("RadiationTypes", "1", "D3EINVOKED");
	ini.WriteString("RadiationTypes", "2", "D3EBOOM");
	for (char const * type : {"D3EOWNED", "D3EINVOKED", "D3EBOOM"}) {
		ini.WriteString(type, "RadApplicationDelay", "5");
		ini.WriteString(type, "RadLevelMax", "100");
		ini.WriteString(type, "RadLevelFactor", "0.5");
		ini.WriteString(type, "RadSiteWarhead", "D3ERADWH");
	}
	ini.WriteString("D3EOWNED", "RadHasOwner", "yes");
	ini.WriteString("D3EINVOKED", "RadHasInvoker", "yes");
	ini.WriteString("D3EBOOM", "RadSiteWarhead.Detonate", "yes");
	ini.WriteString("D3EOWN", "RadType", "D3EOWNED");
	ini.WriteString("D3EINVOKE", "RadType", "D3EINVOKED");
	ini.WriteString("D3EBLAST", "RadType", "D3EBOOM");
	ini.WriteString("D3EPLAIN", "Rad.NoOwner", "yes");
	WarheadTypeClass * const typed = WarheadTypeClass::FindOrAllocate("D3ERADWH");
	HouseTypeClass country;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	house->ArrayIndex = 0;
	auto enemy = std::make_unique<HouseClass>();
	enemy->Type = &country;
	enemy->ArrayIndex = 1;
	static UnitTypeClass * const tank = new UnitTypeClass;
	FakeFoot firer;
	Stand(firer, tank, house.get(), CellStruct{9, 6});
	auto read = [&]() {
		Library::Delta2::Read_Radiation_Types(&ini);
		for (WeaponTypeClass * weapon : {ownGun, invokeGun, blastGun, plain}) {
			Library::Read_Weapon_Type(weapon, &ini);
		}
	};
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	read();

	// No owner by default: plain radiation is gamemd's.
	CellStruct const base{5, 5};
	Check("plain: no owner: gamemd's", !Library::Delta2::Apply_Radiation(base, 1, plain, &firer));
	// RadHasOwner=: an owned site of the type.
	Check("RadHasOwner: its site", Library::Delta2::Apply_Radiation(base, 1, ownGun, &firer));
	RadSiteClass * const owned = Site_On(base, "D3EOWNED", house.get());
	Check("the owned site held by the cell", owned != nullptr && world.At(5, 5).GetRadSite() == owned);
	FakeFoot victim;
	Stand(victim, tank, enemy.get(), base);
	// UseGlobalRadApplicationDelay= (default yes): [Radiation]'s 16.
	Unsorted::CurrentFrame = 115;
	Check("global delay: frame 115 (the type's 5) not", !Library::Delta2::Irradiate(&victim) && victim.DamagesReceived == 0);
	Unsorted::CurrentFrame = 112;
	Check("global delay: frame 112 ([Radiation]'s 16) hit", Library::Delta2::Irradiate(&victim)
		&& victim.DamagesReceived == 1 && victim.LastDamage == 50 && victim.LastDamageWarhead == typed
		&& victim.LastDamageAttacker == nullptr && victim.LastDamageHouse == house.get());
	ini.WriteString("Radiation", "UseGlobalRadApplicationDelay", "no");
	read();
	Unsorted::CurrentFrame = 115;
	Check("UseGlobalRadApplicationDelay=no: the type's 5", Library::Delta2::Irradiate(&victim) && victim.DamagesReceived == 2);

	// RadHasInvoker=: the firer dealt it, until it is gone.
	CellStruct const second{7, 7};
	Check("RadHasInvoker: its site", Library::Delta2::Apply_Radiation(second, 1, invokeGun, &firer)
		&& Site_On(second, "D3EINVOKED", house.get()) != nullptr);
	FakeFoot struck;
	Stand(struck, tank, enemy.get(), second);
	Unsorted::CurrentFrame = 120;
	Check("the invoker dealt it", Library::Delta2::Irradiate(&struck) && struck.LastDamageAttacker == &firer
		&& struck.LastDamageHouse == house.get());
	firer.IsAlive = false;
	Unsorted::CurrentFrame = 125;
	Check("a dead invoker: none, the owner kept", Library::Delta2::Irradiate(&struck) && struck.DamagesReceived == 2
		&& struck.LastDamageAttacker == nullptr && struck.LastDamageHouse == house.get());
	firer.IsAlive = true;
	Library::Delta2::Forget_Rad_Invoker(&firer);
	Unsorted::CurrentFrame = 130;
	Check("a forgotten invoker: none", Library::Delta2::Irradiate(&struck) && struck.DamagesReceived == 3
		&& struck.LastDamageAttacker == nullptr && struck.LastDamageHouse == house.get());

	// RadSiteWarhead.Detonate=: the warhead goes off on the techno.
	CellStruct const third{9, 9};
	Check("Detonate: its site", Library::Delta2::Apply_Radiation(third, 1, blastGun, &firer)
		&& Site_On(third, "D3EBOOM", nullptr) != nullptr);
	FakeFoot blasted;
	Stand(blasted, tank, enemy.get(), third);
	blasted.IsOnMap = true;
	CellClass & blastCell = world.At(9, 9);
	blasted.NextObject = blastCell.FirstObject;
	blastCell.FirstObject = &blasted;
	Unsorted::CurrentFrame = 135;
	Check("Detonate: hit through the blast", Library::Delta2::Irradiate(&blasted) && blasted.DamagesReceived == 1
		&& blasted.LastDamageWarhead == typed && blasted.LastDamage == 50 && blasted.LastDamageHouse == nullptr);
	blastCell.FirstObject = blasted.NextObject;

	// [Radiation] keys: an owner (Rad.NoOwner= no longer read), and a
	// plain site that detonates is tracked.
	ini.WriteString("Radiation", "RadHasOwner", "yes");
	read();
	CellStruct const fourth{6, 4};
	Check("[Radiation] RadHasOwner, Rad.NoOwner= gone: owned", Library::Delta2::Apply_Radiation(fourth, 1, plain, &firer)
		&& Site_On(fourth, nullptr, house.get()) != nullptr);
	ini.WriteString("Radiation", "RadHasOwner", "no");
	ini.WriteString("Radiation", "RadSiteWarhead.Detonate", "yes");
	read();
	CellStruct const fifth{4, 6};
	int const before = RadSiteClass::Array.Count;
	Check("[Radiation] Detonate: plain tracked", Library::Delta2::Apply_Radiation(fifth, 1, plain, &firer)
		&& RadSiteClass::Array.Count == before + 1 && Library::Delta2::Plain_Rad_Level(fifth, 100) < 100);
	ini.WriteString("Radiation", "RadSiteWarhead.Detonate", "no");
	read();

	// 0.3.0.1: none off the map.
	int const count = RadSiteClass::Array.Count;
	Check("off the map: no site", Library::Delta2::Apply_Radiation(CellStruct{14, 2}, 1, ownGun, &firer)
		&& RadSiteClass::Array.Count == count);

	// Delta 2 for comparison: plain radiation owned, Rad.NoOwner= read.
	Library::Clear();
	Library::Select(Library::Id::Delta2);
	read();
	CellStruct const sixth{8, 6};
	Check("Delta2: Rad.NoOwner=: gamemd's", !Library::Delta2::Apply_Radiation(sixth, 1, plain, &firer));

	while (RadSiteClass::Array.Count > 0) {
		delete RadSiteClass::Array.Items[RadSiteClass::Array.Count - 1];
	}
	Check("the rules kept", rules.RadApplicationDelay == 16 && rules.RadSiteWarhead == plainWarhead);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	LightSourceClass::LightingEnabled = false;
	TestSeries();
	TestShieldNames(world);
	TestScriptNumbers(world);
	TestRadiation(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
