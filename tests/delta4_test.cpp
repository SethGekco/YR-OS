// Library Delta 4 (Phobos 0.4 and 0.4.0.1): the series and its changes to
// Delta 1 to 3's keys. EffectsRequireVerses= (critical hits, RemoveDisguise=,
// the shield keys through a non-zero Verses=); CellSpread reaching a
// building through any foundation cell; LaunchSW='s cost asked for any
// launch; the jumpjet layer and turning keys retired (a jumpjet vehicle
// faces its target for a weapon that is not OmniFire=); trigger action
// 125's buildup whatever its third parameter; ExtraShadow= on debris.

#include "w12n_common.h"

#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta1.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/library.h"
#include "bullet/bulletclass.h"
#include "map/mapclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "trigger/tactionclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

namespace Library {
namespace Delta3 {
extern void (*Super_Launch)(SuperClass *, CellStruct const &, bool);
} // namespace Delta3
} // namespace Library

using namespace W12n;


namespace Library::Delta4 {
extern void (*Anim_Maker)(AnimTypeClass *, CoordStruct const &, HouseClass *, TechnoClass *, bool);
extern bool (*Full_Detonator)(WarheadTypeClass *, int, AbstractClass *, CoordStruct const &, TechnoClass *, HouseClass *);
extern void (*Area_Detonator)(WarheadTypeClass *, int, CoordStruct const &, TechnoClass *, HouseClass *, AbstractClass *);
} // namespace Library::Delta4

namespace {

void Series(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

struct Blow
{
	void const * Victim;
	int Damage;
};
std::vector<Blow> blows;

struct Struck : FakeUnit
{
	DamageState ReceiveDamage(int * damage, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override
	{
		blows.push_back(Blow{this, *damage});
		return DamageState::Unaffected;
	}
};

template<class T>
void Place(T & techno, int x, int y)
{
	techno.IsAlive = true;
	techno.IsOnMap = true;
	techno.InLimbo = false;
	techno.Health = 100;
	techno.Location = CoordStruct{x, y, 0};
}

int Blows_On(void const * victim)
{
	int count = 0;
	for (Blow const & blow : blows) {
		count += blow.Victim == victim ? 1 : 0;
	}
	return count;
}

void TestSeries()
{
	Series(Library::Id::Delta4);
	CheckIs("Delta_Series", Library::Delta_Series(), 4);
	Check("Delta 3's changes go on", Library::Delta3::In_Series() && Library::Delta4::In_Series());
	Check("the name", std::strcmp(Library::Name(Library::Id::Delta4), "Delta4") == 0
		&& Library::Find("Delta4") == Library::Id::Delta4);
	Series(Library::Id::Delta3);
	Check("Delta3: not the series", !Library::Delta4::In_Series());
	Library::Clear();
}

void TestVerses()
{
	LentRules lent;
	UnitTypeClass & tank = *new UnitTypeClass("D4VTANK"); // kept
	tank.Strength = 200;
	tank.Armor = 2;
	InfantryTypeClass & spyType = *new InfantryTypeClass("D4VSPY"); // kept
	spyType.CanDisguise = true;
	spyType.Strength = 100;
	spyType.Armor = 0;
	WarheadTypeClass & crit = *new WarheadTypeClass("D4VCRIT"); // kept
	crit.CellSpread = 2.0f;
	WarheadTypeClass & free = *new WarheadTypeClass("D4VFREE"); // kept
	free.CellSpread = 2.0f;
	for (WarheadTypeClass * warhead : {&crit, &free}) {
		for (double & verse : warhead->Verses) {
			verse = 1.0;
		}
		warhead->Verses[2] = 0.0; // the tank's armor
	}
	CCINIClass ini;
	for (char const * name : {"D4VCRIT", "D4VFREE"}) {
		ini.WriteString(name, "RemoveDisguise", "yes");
		ini.WriteString(name, "Crit.Chance", "100%");
		ini.WriteString(name, "Crit.ExtraDamage", "30");
	}
	ini.WriteString("D4VFREE", "EffectsRequireVerses", "no");

	HouseTypeClass & country = *new HouseTypeClass("D4VLAND"); // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	Struck tankOne;
	tankOne.Type = &tank;
	Place(tankOne, 1000, 1000);
	tankOne.Owner = house.get();
	FakeInfantry spy;
	spy.Type = &spyType;
	Place(spy, 900, 1000);
	spy.Owner = house.get();

	Series(Library::Id::Delta3);
	Library::Read_Warhead_Type(&crit, &ini);
	Library::Read_Warhead_Type(&free, &ini);
	blows.clear();
	spy.Disguised = true;
	Library::Delta2::Detonated(&crit, CoordStruct{1000, 1000, 0}, nullptr, nullptr, nullptr);
	Check("delta3: the crit whatever the Verses", Blows_On(&tankOne) == 1);
	Check("delta3: the disguise off", !spy.Disguised);

	Series(Library::Id::Delta4);
	Library::Read_Warhead_Type(&crit, &ini);
	Library::Read_Warhead_Type(&free, &ini);
	Check("delta4: a Verses of 0 stops the effects", !Library::Delta4::Effects_Reach(&crit, &tankOne));
	Check("delta4: a non-zero Verses lets them", Library::Delta4::Effects_Reach(&crit, &spy));
	Check("delta4: EffectsRequireVerses=no", Library::Delta4::Effects_Reach(&free, &tankOne));
	blows.clear();
	spy.Disguised = true;
	Library::Delta2::Detonated(&crit, CoordStruct{1000, 1000, 0}, nullptr, nullptr, nullptr);
	Check("delta4: no crit through a Verses of 0", Blows_On(&tankOne) == 0);
	Check("delta4: the disguise off through a non-zero one", !spy.Disguised);
	blows.clear();
	Library::Delta2::Detonated(&free, CoordStruct{1000, 1000, 0}, nullptr, nullptr, nullptr);
	Check("delta4: EffectsRequireVerses=no: the crit", Blows_On(&tankOne) == 1);
	crit.Verses[2] = -0.5;
	Check("delta4: a negative Verses is not 0", Library::Delta4::Effects_Reach(&crit, &tankOne));
	crit.Verses[2] = 0.0;
	Library::Clear();
	Check("none: always", Library::Delta4::Effects_Reach(&crit, &tankOne));
}

void TestSpread()
{
	BuildingTypeClass & type = *new BuildingTypeClass("D4SBLDG"); // kept
	static CellStruct foundation[] = {{0, 0}, {1, 0}, {2, 0}, {0, 1}, {1, 1}, {2, 1}, {0x7FFF, 0x7FFF}};
	type.FoundationData = foundation;
	FakeBuilding building;
	building.Type = &type;
	Place(building, 10 * 256, 10 * 256);
	CoordStruct centre;
	building.GetCoords(&centre);
	// Beside the far cell (12, 11), more than a cell from the building's
	// centre.
	CoordStruct const beside{12 * 256 + 128 + 200, 11 * 256 + 128, centre.Z};
	Series(Library::Id::Delta3);
	Check("delta3: through the centre only", !Library::Delta4::Spread_Reaches(&building, beside, 256));
	Series(Library::Id::Delta4);
	Check("delta4: through a foundation cell", Library::Delta4::Spread_Reaches(&building, beside, 256));
	Check("delta4: not beyond reach", !Library::Delta4::Spread_Reaches(&building, beside, 150));
	FakeUnit tank;
	Place(tank, 12 * 256 + 128, 11 * 256 + 128);
	UnitTypeClass & tankType = *new UnitTypeClass("D4X1"); // kept
	tank.Type = &tankType;
	Check("delta4: anything else through its centre", Library::Delta4::Spread_Reaches(&tank, beside, 256)
		&& !Library::Delta4::Spread_Reaches(&tank, beside, 150));
	building.Type = nullptr;
	Library::Clear();
}

std::vector<SuperClass *> launched;

void Record_Launch(SuperClass * super, CellStruct const &, bool)
{
	launched.push_back(super);
}

void TestLaunch()
{
	SuperWeaponTypeClass & costly = *new SuperWeaponTypeClass("D4LSW"); // kept
	WarheadTypeClass & free = *new WarheadTypeClass("D4LWH"); // kept
	CCINIClass ini;
	ini.WriteString("D4LWH", "LaunchSW", "D4LSW");
	ini.WriteString("D4LWH", "LaunchSW.RealLaunch", "no");
	ini.WriteString("D4LSW", "Money.Amount", "-500");

	HouseTypeClass & country = *new HouseTypeClass("D4LLAND"); // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	SuperClass hadNot{};
	hadNot.Type = &costly;
	hadNot.Owner = house.get();
	hadNot.IsPresent = false;
	house->Supers.AddItem(&hadNot);
	UnitTypeClass & gunType = *new UnitTypeClass("D4X2"); // kept
	FakeUnit gun;
	gun.Type = &gunType;
	gun.Owner = house.get();
	BulletClass & shot = *new BulletClass; // kept
	shot.WH = &free;
	shot.Owner = &gun;
	auto const realLaunch = Library::Delta3::Super_Launch;
	Library::Delta3::Super_Launch = &Record_Launch;
	auto choose = [&](Library::Id delta) {
		Library::Clear();
		Library::Select(Library::Id::Gamma1);
		Library::Select(delta);
		Library::Read_Super_Weapon_Type(&costly, &ini);
		Library::Read_Warhead_Type(&free, &ini);
	};

	choose(Library::Id::Delta3);
	house->Balance = 100;
	launched.clear();
	Library::Delta3::Detonated(&shot, CoordStruct{1000, 1000, 0});
	Check("delta3: not real: launched, nothing asked", launched.size() == 1 && house->Balance == 100);

	choose(Library::Id::Delta4);
	launched.clear();
	Library::Delta3::Detonated(&shot, CoordStruct{1000, 1000, 0});
	Check("delta4: not real: a cost the house cannot meet, not launched", launched.empty() && house->Balance == 100);
	house->Balance = 800;
	Library::Delta3::Detonated(&shot, CoordStruct{1000, 1000, 0});
	Check("delta4: not real: met, paid and launched (not owned)", launched.size() == 1 && launched[0] == &hadNot
		&& house->Balance == 300);

	Library::Delta3::Super_Launch = realLaunch;
	house->Supers.Clear();
	gun.Owner = nullptr;
	shot.Owner = nullptr;
	Library::Clear();
}

void TestJumpjet()
{
	WeaponTypeClass & omni = *new WeaponTypeClass("D4JOMNI"); // kept
	omni.OmniFire = true;
	omni.Range = 2560;
	WeaponTypeClass & ahead = *new WeaponTypeClass("D4JAHEAD"); // kept
	ahead.Range = 2560;
	UnitTypeClass & omniType = *new UnitTypeClass("D4JOT"); // kept
	omniType.Weapon[0].WeaponType = &omni;
	UnitTypeClass & aheadType = *new UnitTypeClass("D4JAT"); // kept
	aheadType.Weapon[0].WeaponType = &ahead;
	UnitTypeClass & spinType = *new UnitTypeClass("D4JST"); // kept
	spinType.Weapon[0].WeaponType = &ahead;
	spinType.TurretSpins = true;
	FakeUnit target;
	UnitTypeClass & targetType = *new UnitTypeClass("D4X3"); // kept
	target.Type = &targetType;
	Place(target, 3000, 3000);
	FakeUnit omniJet;
	omniJet.Type = &omniType;
	FakeUnit aheadJet;
	aheadJet.Type = &aheadType;
	FakeUnit spinJet;
	spinJet.Type = &spinType;
	CCINIClass rules;
	rules.WriteString("JumpjetControls", "TurnToTarget", "yes");
	rules.WriteString("JumpjetControls", "AllowLayerDeviation", "no");
	for (FakeUnit * jet : {&omniJet, &aheadJet, &spinJet}) {
		Place(*jet, 1000, 1000);
		jet->Target = &target;
	}

	Series(Library::Id::Delta3);
	Library::Delta3::Read_Jumpjet_Rules(&rules);
	Check("delta3: TurnToTarget=yes turns either", Library::Delta3::Jumpjet_Turns(&omniJet)
		&& Library::Delta3::Jumpjet_Turns(&aheadJet));
	Check("delta3: AllowLayerDeviation=no", !Library::Delta3::Layer_Deviates(&aheadJet));

	Series(Library::Id::Delta4);
	Library::Delta3::Read_Jumpjet_Rules(&rules);
	Check("delta4: an OmniFire= weapon: no turn", !Library::Delta3::Jumpjet_Turns(&omniJet));
	Check("delta4: any other weapon: the turn", Library::Delta3::Jumpjet_Turns(&aheadJet));
	Check("delta4: never TurretSpins", !Library::Delta3::Jumpjet_Turns(&spinJet));
	aheadJet.Target = nullptr;
	Check("delta4: no target, no turn", !Library::Delta3::Jumpjet_Turns(&aheadJet));
	Check("delta4: the layer keys retired", Library::Delta3::Layer_Deviates(&aheadJet));
	for (FakeUnit * jet : {&omniJet, &aheadJet, &spinJet}) {
		jet->Target = nullptr;
	}
	Library::Clear();
}

void TestBuildup()
{
	BuildingTypeClass & type = *new BuildingTypeClass("D4BBLDG"); // kept
	static SHPStruct shape{};
	type.Buildup = &shape;
	FakeBuilding building;
	building.Type = &type;
	building.IsAlive = true;
	TActionClass & action = *new TActionClass; // kept
	action.Param3 = 0;
	Series(Library::Id::Delta3);
	building.QueuedMission = Mission::None;
	Library::Delta2::Build_At_Placed(&action, &building);
	Check("delta3: no third parameter, no buildup", building.QueuedMission == Mission::None);
	Series(Library::Id::Delta4);
	Library::Delta2::Build_At_Placed(&action, &building);
	Check("delta4: the buildup all the same", building.QueuedMission == Mission::Construction);
	type.Buildup = nullptr;
	building.QueuedMission = Mission::None;
	Library::Delta2::Build_At_Placed(&action, &building);
	Check("delta4: none without a buildup", building.QueuedMission == Mission::None);
	building.Type = nullptr;
	Library::Clear();
}

void TestShadow()
{
	AnimTypeClass & debris = *new AnimTypeClass("D4DEBRIS"); // kept
	debris.Shadow = false;
	AnimTypeClass & dark = *new AnimTypeClass("D4DARK"); // kept
	dark.Shadow = true;
	CCINIClass art;
	art.WriteString("D4DARK", "ExtraShadow", "no");
	Series(Library::Id::Delta3);
	Library::Read_Anim_Type(&debris, &art);
	Library::Read_Anim_Type(&dark, &art);
	Check("delta3: Shadow= asked", !Library::Delta1::Debris_Shadow(&debris) && Library::Delta1::Debris_Shadow(&dark));
	Series(Library::Id::Delta4);
	Library::Read_Anim_Type(&debris, &art);
	Library::Read_Anim_Type(&dark, &art);
	Check("delta4: ExtraShadow= (yes) asked instead", Library::Delta1::Debris_Shadow(&debris)
		&& !Library::Delta1::Debris_Shadow(&dark));
	Library::Clear();
	Check("cleared: ExtraShadow= forgotten", Library::Delta4::Extra_Shadow(&dark));
}

// Wave 4b: the damage's own warhead keys.
void TestDamageKeys()
{
	LentRules lent;
	lent.Rules.MaxDamage = 10000;
	WarheadTypeClass & plain = *new WarheadTypeClass("D4DPLAIN"); // kept
	WarheadTypeClass & piercing = *new WarheadTypeClass("D4DPIERCE"); // kept
	WarheadTypeClass & curtainOnly = *new WarheadTypeClass("D4DCURT"); // kept
	WarheadTypeClass & healer = *new WarheadTypeClass("D4DHEAL"); // kept
	WarheadTypeClass & calm = *new WarheadTypeClass("D4DCALM"); // kept
	WarheadTypeClass & keep = *new WarheadTypeClass("D4DKEEP"); // kept
	for (WarheadTypeClass * warhead : {&plain, &piercing, &curtainOnly, &healer, &calm, &keep}) {
		for (double & verse : warhead->Verses) {
			verse = 1.0;
		}
	}
	healer.Verses[3] = 0.5;
	healer.CellSpread = 2.0f;
	healer.PercentAtMax = 0.5f;
	CCINIClass ini;
	ini.WriteString("D4DPIERCE", "PenetratesIronCurtain", "yes");
	ini.WriteString("D4DPIERCE", "RemoveParasite", "yes");
	ini.WriteString("D4DCURT", "PenetratesIronCurtain", "yes");
	ini.WriteString("D4DCURT", "PenetratesForceShield", "no");
	ini.WriteString("D4DHEAL", "ApplyModifiersOnNegativeDamage", "yes");
	ini.WriteString("D4DCALM", "Nonprovocative", "yes");
	ini.WriteString("D4DKEEP", "RemoveParasite", "no");
	ini.WriteString("D4DWALL", "CanC4.AllowZeroDamage", "yes");
	BuildingTypeClass & wallType = *new BuildingTypeClass("D4DWALL"); // kept
	wallType.CanC4 = false;
	BuildingTypeClass & fortType = *new BuildingTypeClass("D4DFORT"); // kept
	fortType.CanC4 = false;
	auto read = [&](Library::Id id) {
		Series(id);
		for (WarheadTypeClass * warhead : {&plain, &piercing, &curtainOnly, &healer, &calm, &keep}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
		Library::Read_Techno_Type(&wallType, &ini);
		Library::Read_Techno_Type(&fortType, &ini);
	};
	FakeUnit tank;
	FakeBuilding wall;
	wall.Type = &wallType;
	FakeBuilding fort;
	fort.Type = &fortType;

	read(Library::Id::Delta3);
	Check("delta3: no key read", !Library::Delta4::Curtain_Penetrated(&tank, &piercing)
		&& !Library::Delta4::Nonprovocative(&calm) && !Library::Delta4::Negative_Modified(&healer));
	CheckIs("delta3: a heal untouched", MapClass::GetTotalDamage(-100, &healer, 3, 0), -100);
	CheckIs("delta3: nothing past distance 8", MapClass::GetTotalDamage(-100, &healer, 3, 300), 0);
	Check("delta3: a heal is a point of damage", !Library::Delta4::C4_Spared(&fort, -10));

	read(Library::Id::Delta4);
	tank.ForceShielded = 0;
	Check("delta4: the curtain pierced", Library::Delta4::Curtain_Penetrated(&tank, &piercing)
		&& Library::Delta4::Curtain_Penetrated(&tank, &curtainOnly) && !Library::Delta4::Curtain_Penetrated(&tank, &plain));
	tank.ForceShielded = 1;
	Check("delta4: the force shield as the curtain unless set", Library::Delta4::Curtain_Penetrated(&tank, &piercing)
		&& !Library::Delta4::Curtain_Penetrated(&tank, &curtainOnly));
	tank.ForceShielded = 0;
	Check("delta4: RemoveParasite=yes on any hit", Library::Delta4::Removes_Parasite(&piercing, false));
	Check("delta4: RemoveParasite=no not even on a heal", !Library::Delta4::Removes_Parasite(&keep, true));
	Check("delta4: unset: gamemd's (a heal)", Library::Delta4::Removes_Parasite(&plain, true)
		&& !Library::Delta4::Removes_Parasite(&plain, false));
	CheckIs("delta4: a heal at the centre through Verses", MapClass::GetTotalDamage(-100, &healer, 3, 0), -50);
	CheckIs("delta4: at the edge, PercentAtMax too", MapClass::GetTotalDamage(-100, &healer, 3, 512), -25);
	CheckIs("delta4: past distance 8 still a heal", MapClass::GetTotalDamage(-100, &healer, 0, 256), -75);
	CheckIs("delta4: without the key, gamemd's", MapClass::GetTotalDamage(-100, &plain, 3, 300), 0);
	Check("delta4: Nonprovocative=", Library::Delta4::Nonprovocative(&calm) && !Library::Delta4::Nonprovocative(&plain));
	Check("delta4: a heal spared", Library::Delta4::C4_Spared(&fort, -10));
	Check("delta4: Verses down to 0: a point", !Library::Delta4::C4_Spared(&fort, 0));
	Check("delta4: CanC4.AllowZeroDamage=yes: none", Library::Delta4::C4_Spared(&wall, 0));
	wall.Type = nullptr;
	fort.Type = nullptr;
	Library::Clear();
	Check("cleared", !Library::Delta4::Nonprovocative(&calm));
}

// Wave 4b2: the detonation's keys.
struct Made
{
	AnimTypeClass * Type;
	CoordStruct At;
	bool Explosion;
};
std::vector<Made> made;
void Record_Anim(AnimTypeClass * type, CoordStruct const & at, HouseClass *, TechnoClass *, bool explosion)
{
	made.push_back(Made{type, at, explosion});
}

struct Blast
{
	WarheadTypeClass * Warhead;
	int Damage;
	bool Full;
};
std::vector<Blast> blasts;
bool Record_Full(WarheadTypeClass * warhead, int damage, AbstractClass *, CoordStruct const &, TechnoClass *, HouseClass *)
{
	blasts.push_back(Blast{warhead, damage, true});
	return true;
}
void Record_Area(WarheadTypeClass * warhead, int damage, CoordStruct const &, TechnoClass *, HouseClass *, AbstractClass *)
{
	blasts.push_back(Blast{warhead, damage, false});
}

struct Hit
{
	void const * Victim;
	int Damage;
	WarheadTypeClass * Warhead;
};
std::vector<Hit> hits;
struct Grazed : FakeUnit
{
	DamageState ReceiveDamage(int * damage, int, WarheadTypeClass * warhead, ObjectClass *, bool, bool,
		HouseClass *) override
	{
		hits.push_back(Hit{this, *damage, warhead});
		return DamageState::Unaffected;
	}
};

void TestDetonation()
{
	LentRules lent;
	lent.Rules.MaxDamage = 10000;
	AnimTypeClass & one = *new AnimTypeClass("D4WANIM1"); // kept
	AnimTypeClass & two = *new AnimTypeClass("D4WANIM2"); // kept
	AnimTypeClass & three = *new AnimTypeClass("D4WANIM3"); // kept
	WarheadTypeClass & anims = *new WarheadTypeClass("D4WALL"); // kept
	WarheadTypeClass & interval = *new WarheadTypeClass("D4WINTV"); // kept
	WarheadTypeClass & zero = *new WarheadTypeClass("D4WZERO"); // kept
	WarheadTypeClass & sea = *new WarheadTypeClass("D4WSEA"); // kept
	WarheadTypeClass & crit = *new WarheadTypeClass("D4WCRIT"); // kept
	WarheadTypeClass & debris = *new WarheadTypeClass("D4WDEBR"); // kept
	WarheadTypeClass & rock = *new WarheadTypeClass("D4WROCK"); // kept
	WarheadTypeClass & plain = *new WarheadTypeClass("D4WPLAIN"); // kept
	WarheadTypeClass & ambient = *new WarheadTypeClass("D4WAMB"); // kept
	WarheadTypeClass & extra1 = *new WarheadTypeClass("D4WX1"); // kept
	WarheadTypeClass & extra2 = *new WarheadTypeClass("D4WX2"); // kept
	WarheadTypeClass & extra3 = *new WarheadTypeClass("D4WX3"); // kept
	(void)extra2; // listed, so ExtraWarheads= finds it
	for (AnimTypeClass * type : {&one, &two, &three}) {
		anims.AnimList.AddItem(type);
	}
	interval.AnimList.AddItem(&one);
	zero.AnimList.AddItem(&one);
	plain.AnimList.AddItem(&one);
	sea.Conventional = true;
	debris.MaxDebris = 3;
	WeaponTypeClass & gun = *new WeaponTypeClass("D4WGUN"); // kept
	gun.Warhead = &plain;
	gun.Damage = 70;
	gun.AmbientDamage = 9;
	WeaponTypeClass & bare = *new WeaponTypeClass("D4WBARE"); // kept
	bare.Warhead = &plain;
	bare.AmbientDamage = 9;

	CCINIClass ini;
	ini.WriteString("D4WALL", "AnimList.CreateAll", "yes");
	ini.WriteString("D4WALL", "AnimList.ScatterMin", "1.0");
	ini.WriteString("D4WALL", "AnimList.ScatterMax", "2.0");
	ini.WriteString("D4WINTV", "AnimList.CreationInterval", "2");
	ini.WriteString("D4WZERO", "CreateAnimsOnZeroDamage", "yes");
	ini.WriteString("D4WSEA", "Conventional.IgnoreUnits", "yes");
	ini.WriteString("D4WCRIT", "Crit.AffectsHouses", "enemies");
	ini.WriteString("D4WCRIT", "Crit.AnimList.CreateAll", "yes");
	ini.WriteString("D4WCRIT", "Crit.Warhead.FullDetonation", "no");
	ini.WriteString("D4WCRIT", "Crit.ActiveChanceAnims", "D4WANIM2, D4WANIM3");
	ini.WriteString("D4WDEBR", "DebrisAnims", "D4WANIM2, D4WANIM3");
	ini.WriteString("D4WDEBR", "Debris.Conventional", "yes");
	ini.WriteString("D4WROCK", "Rocker.AmplitudeOverride", "200");
	ini.WriteString("D4WROCK", "Rocker.AmplitudeMultiplier", "0.5");
	ini.WriteString("D4WGUN", "AmbientDamage.Warhead", "D4WAMB");
	ini.WriteString("D4WGUN", "AmbientDamage.IgnoreTarget", "yes");
	ini.WriteString("D4WGUN", "ExtraWarheads", "D4WX1, D4WX2, D4WX3, D4WNOTLISTED");
	ini.WriteString("D4WGUN", "ExtraWarheads.DamageOverrides", "50");
	ini.WriteString("D4WGUN", "ExtraWarheads.DetonationChances", "100%, 0%, 1.0");
	ini.WriteString("D4WGUN", "ExtraWarheads.FullDetonation", "no, yes");
	ini.WriteString("ShieldTypes", "0", "D4WSHLD");
	ini.WriteString("D4WSHLD", "ImmuneToCrit", "yes");
	auto read = [&](Library::Id id) {
		Series(id);
		for (WarheadTypeClass * warhead : {&anims, &interval, &zero, &sea, &crit, &debris, &rock, &plain}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
		Library::Read_Weapon_Type(&gun, &ini);
		Library::Read_Weapon_Type(&bare, &ini);
		Library::Delta4::Read_Shield_Crit(&ini);
	};
	auto const realAnim = Library::Delta4::Anim_Maker;
	auto const realFull = Library::Delta4::Full_Detonator;
	auto const realArea = Library::Delta4::Area_Detonator;
	Library::Delta4::Anim_Maker = &Record_Anim;
	Library::Delta4::Full_Detonator = &Record_Full;
	Library::Delta4::Area_Detonator = &Record_Area;
	CoordStruct const where{5000, 5000, 0};
	BulletClass & shell = *new BulletClass; // kept
	shell.Health = 40;

	read(Library::Id::Delta3);
	Check("delta3: no animation for no damage", MapClass::SelectDamageAnimation(0, &zero, LandType::Clear, where) == nullptr);
	Check("delta3: a ship stays a ship", !Library::Delta4::Ignores_Units(&sea));
	shell.WH = &anims;
	Check("delta3: gamemd's one animation", !Library::Delta4::Detonation_Anims(&shell, &two, where) && made.empty());
	CheckIs("delta3: debris to MaxDebris - 1", Library::Delta4::Debris_Most(&debris), 2);
	CheckIs("delta3: the rocker by damage", static_cast<int>(Library::Delta4::Rocker_Amount(&rock, 100)), 100);
	Check("delta3: the weapon's warhead", Library::Delta4::Ambient_Warhead(&gun) == &plain);
	Check("delta3: no railgun change", !Library::Delta4::Railgun_Damage(nullptr, &gun, nullptr, 0, nullptr));

	read(Library::Id::Delta4);
	Check("delta4: CreateAnimsOnZeroDamage=", MapClass::SelectDamageAnimation(0, &zero, LandType::Clear, where) == &one);
	Check("delta4: not without it", MapClass::SelectDamageAnimation(0, &plain, LandType::Clear, where) == nullptr);
	Check("delta4: Conventional.IgnoreUnits=", Library::Delta4::Ignores_Units(&sea) && !Library::Delta4::Ignores_Units(&plain));
	sea.Conventional = false;
	Check("delta4: only for a Conventional= warhead", !Library::Delta4::Ignores_Units(&sea));
	sea.Conventional = true;

	Check("delta4: AnimList.CreateAll= made here", Library::Delta4::Detonation_Anims(&shell, &two, where));
	CheckIs("delta4: every entry", static_cast<int>(made.size()), 3);
	bool scattered = made.size() == 3;
	for (Made const & anim : made) {
		double const dx = anim.At.X - where.X;
		double const dy = anim.At.Y - where.Y;
		double const apart = std::sqrt(dx * dx + dy * dy);
		scattered = scattered && apart >= 250.0 && apart <= 520.0 && anim.Explosion;
	}
	Check("delta4: each scattered one to two cells", scattered);
	Check("delta4: in the list's order", made.size() == 3 && made[0].Type == &one && made[2].Type == &three);
	made.clear();
	AnimTypeClass & bolt = *new AnimTypeClass("D4WBOLT"); // kept
	Check("delta4: a pick from neither list is gamemd's", !Library::Delta4::Detonation_Anims(&shell, &bolt, where)
		&& made.empty());
	shell.WH = &interval;
	int created = 0;
	for (int i = 0; i < 7; ++i) {
		Check("delta4: an interval detonation is handled", Library::Delta4::Detonation_Anims(&shell, &one, where));
		created += static_cast<int>(made.size());
		made.clear();
	}
	CheckIs("delta4: CreationInterval=2: one in three", created, 3);
	shell.WH = &zero;
	Check("delta4: keys without animation keys: gamemd's", !Library::Delta4::Detonation_Anims(&shell, &one, where));

	HouseTypeClass & country = *new HouseTypeClass("D4WLAND"); // kept
	auto ours = std::make_unique<HouseClass>();
	ours->Type = &country;
	ours->ArrayIndex = 0;
	auto theirs = std::make_unique<HouseClass>();
	theirs->Type = &country;
	theirs->ArrayIndex = 1;
	FakeUnit friendly;
	friendly.Owner = ours.get();
	FakeUnit enemy;
	enemy.Owner = theirs.get();
	Check("delta4: Crit.AffectsHouses=enemies", !Library::Delta4::Crit_House_Affected(&crit, ours.get(), &friendly)
		&& Library::Delta4::Crit_House_Affected(&crit, ours.get(), &enemy));
	Check("delta4: unset: all", Library::Delta4::Crit_House_Affected(&plain, ours.get(), &friendly));
	Check("delta4: Crit.AnimList.CreateAll= set", Library::Delta4::Crit_Creates_All(&crit, false)
		&& Library::Delta4::Crit_Creates_All(&crit, true));
	Check("delta4: as AnimList.CreateAll= in its place only", Library::Delta4::Crit_Creates_All(&anims, false)
		&& !Library::Delta4::Crit_Creates_All(&anims, true));
	Check("delta4: no shield, not immune", !Library::Delta4::Crit_Immune_Shield(&enemy));
	Check("delta4: FullDetonation=no: Delta 3's", !Library::Delta4::Crit_Full_Detonation(&crit, &extra1, 10, &enemy, nullptr)
		&& blasts.empty());
	Check("delta4: by default a full one", Library::Delta4::Crit_Full_Detonation(&plain, &extra1, 10, &enemy, nullptr)
		&& blasts.size() == 1 && blasts[0].Warhead == &extra1 && blasts[0].Damage == 10 && blasts[0].Full);
	blasts.clear();
	Library::Delta4::Active_Chance_Anim(&crit, where, nullptr);
	Check("delta4: Crit.ActiveChanceAnims=", made.size() == 1 && (made[0].Type == &two || made[0].Type == &three)
		&& !made[0].Explosion);
	made.clear();
	Library::Delta4::Active_Chance_Anim(&plain, where, nullptr);
	Check("delta4: none without", made.empty());

	CheckIs("delta4: debris to MaxDebris", Library::Delta4::Debris_Most(&debris), 3);
	AnimTypeClass * metal[] = {&one};
	CheckIs("delta4: DebrisAnims=", Library::Delta4::Debris_Total(&debris, 1), 2);
	CheckIs("delta4: without, MetallicDebris=", Library::Delta4::Debris_Total(&plain, 1), 1);
	Check("delta4: entry by entry", Library::Delta4::Debris_Pick(&debris, 1, metal) == &three
		&& Library::Delta4::Debris_Pick(&plain, 0, metal) == &one);
	Check("delta4: no Debris.Conventional=: debris", !Library::Delta4::Debris_Skipped(&plain, where));
	CheckIs("delta4: Rocker.AmplitudeOverride= times the multiplier",
		static_cast<int>(Library::Delta4::Rocker_Amount(&rock, 100)), 100);
	CheckIs("delta4: unkeyed: the damage", static_cast<int>(Library::Delta4::Rocker_Amount(&plain, 70)), 70);

	Check("delta4: AmbientDamage.Warhead=", Library::Delta4::Ambient_Warhead(&gun) == &ambient
		&& Library::Delta4::Ambient_Warhead(&bare) == &plain);
	Grazed aimed;
	Grazed passed;
	Check("delta4: AmbientDamage.IgnoreTarget=", Library::Delta4::Ambient_Spares(&gun, &aimed, &aimed)
		&& !Library::Delta4::Ambient_Spares(&gun, &passed, &aimed) && !Library::Delta4::Ambient_Spares(&bare, &aimed, &aimed));
	ObjectClass * line[] = {&aimed, &passed};
	Check("delta4: the railgun's damage here", Library::Delta4::Railgun_Damage(nullptr, &gun, line, 2, &aimed));
	Check("delta4: the target spared, the other hit with the warhead", hits.size() == 1 && hits[0].Victim == &passed
		&& hits[0].Damage == 9 && hits[0].Warhead == &ambient);
	hits.clear();

	shell.WeaponType = &gun;
	shell.Owner = nullptr;
	Library::Delta4::Extra_Warheads(&shell, where);
	Check("delta4: ExtraWarheads=: a chance of 0 skips, the unlisted dropped", blasts.size() == 2);
	Check("delta4: the first not full, the last value full", blasts.size() == 2 && blasts[0].Warhead == &extra1
		&& !blasts[0].Full && blasts[1].Warhead == &extra3 && blasts[1].Full);
	Check("delta4: the damage override's last value", blasts.size() == 2 && blasts[0].Damage == 50 && blasts[1].Damage == 50);
	blasts.clear();
	shell.WeaponType = &bare;
	Library::Delta4::Extra_Warheads(&shell, where);
	Check("delta4: none without", blasts.empty());
	shell.WeaponType = nullptr;
	shell.WH = nullptr;

	Library::Delta4::Anim_Maker = realAnim;
	Library::Delta4::Full_Detonator = realFull;
	Library::Delta4::Area_Detonator = realArea;
	Library::Clear();
}

// Wave 4c1: weapon selection and firing.
void TestWeapons()
{
	WeaponTypeClass & fixed = *new WeaponTypeClass("D4FFIXED"); // kept
	WeaponTypeClass & ranged = *new WeaponTypeClass("D4FRANGE"); // kept
	WeaponTypeClass & plain = *new WeaponTypeClass("D4FPLAIN"); // kept
	WeaponTypeClass & keep = *new WeaponTypeClass("D4FKEEP"); // kept
	UnitTypeClass & carrierType = *new UnitTypeClass("D4FCARRY"); // kept
	carrierType.Weapon[0].WeaponType = &keep;
	carrierType.Weapon[1].WeaponType = &plain;
	UnitTypeClass & hunterType = *new UnitTypeClass("D4FHUNT"); // kept
	CCINIClass ini;
	ini.WriteString("D4FFIXED", "ROF.RandomDelay", "5");
	ini.WriteString("D4FRANGE", "ROF.RandomDelay", "4, 1");
	ini.WriteString("D4FKEEP", "KickOutPassengers", "no");
	ini.WriteString("CombatDamage", "ROF.RandomDelay", "7");
	ini.WriteString("D4FHUNT", "ForceWeapon.Cloaked", "1");
	ini.WriteString("D4FHUNT", "ForceWeapon.Disguised", "0");
	auto read = [&](Library::Id id) {
		Series(id);
		for (WeaponTypeClass * weapon : {&fixed, &ranged, &plain, &keep}) {
			Library::Read_Weapon_Type(weapon, &ini);
		}
		Library::Read_Techno_Type(&hunterType, &ini);
		Library::Delta4::Read_Combat(&ini);
	};
	FakeUnit carrier;
	carrier.Type = &carrierType;
	FakeUnit hunter;
	hunter.Type = &hunterType;
	FakeUnit quarry;
	quarry.Type = &carrierType;

	read(Library::Id::Delta3);
	bool stock = true;
	for (int i = 0; i < 20; ++i) {
		int const delay = Library::Delta4::ROF_Random_Delay(&fixed);
		stock = stock && delay >= 0 && delay <= 2;
	}
	Check("delta3: gamemd's 0 to 2", stock);
	Check("delta3: the passengers dropped", Library::Delta4::Kicks_Out(&carrier, 0));
	quarry.CloakState = 2;
	CheckIs("delta3: no forced weapon", Library::Delta4::Forced_Weapon(&hunter, &quarry), -1);

	read(Library::Id::Delta4);
	CheckIs("delta4: ROF.RandomDelay=5", Library::Delta4::ROF_Random_Delay(&fixed), 5);
	bool within = true;
	bool low = false;
	bool high = false;
	for (int i = 0; i < 60; ++i) {
		int const delay = Library::Delta4::ROF_Random_Delay(&ranged);
		within = within && delay >= 1 && delay <= 4;
		low = low || delay == 1;
		high = high || delay == 4;
	}
	Check("delta4: a range, in either order", within && low && high);
	CheckIs("delta4: [CombatDamage]'s for the rest", Library::Delta4::ROF_Random_Delay(&plain), 7);
	Check("delta4: KickOutPassengers=no: the shot", !Library::Delta4::Kicks_Out(&carrier, 0));
	Check("delta4: other weapons drop them", Library::Delta4::Kicks_Out(&carrier, 1));
	CheckIs("delta4: ForceWeapon.Cloaked=", Library::Delta4::Forced_Weapon(&hunter, &quarry), 1);
	quarry.CloakState = 0;
	CheckIs("delta4: uncloaked: none", Library::Delta4::Forced_Weapon(&hunter, &quarry), -1);
	CheckIs("delta4: no keys: none", Library::Delta4::Forced_Weapon(&carrier, &quarry), -1);
	carrier.Type = nullptr;
	hunter.Type = nullptr;
	quarry.Type = nullptr;
	Library::Clear();
	CheckIs("cleared: [CombatDamage]'s gone", Library::Delta4::ROF_Random_Delay(&plain) <= 2 ? 1 : 0, 1);
}

} // namespace

int main()
{
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	scenario.Random = Randomizer(4u);
	TestSeries();
	TestVerses();
	TestSpread();
	TestLaunch();
	TestJumpjet();
	TestBuildup();
	TestShadow();
	TestDamageKeys();
	TestDetonation();
	TestWeapons();
	ScenarioClass::Instance = savedScenario;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
