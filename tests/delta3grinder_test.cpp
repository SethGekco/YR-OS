// Library Delta 3 (Phobos 0.3), batch d-6c: grinders and building-provided
// self-healing (delta3grinder.cpp, delta3heal.cpp). Who a grinder takes
// (Grinding.AllowOwner=, .AllowAllies=, .AllowTypes=, .DisallowTypes=,
// UnitAbsorb=/InfantryAbsorb=) and the soldier's and the engineer's
// cursors; Grinding.Sound=; Grinding.Weapon='s ROF= through a recorder;
// Grinding.DisplayRefund= (.Houses=) as Gamma 7's rising texts; the
// self-heal caps, SelfHealGainType= and the Pips.SelfHeal.* sign; Delta 4's
// GainSelfHealAllowMultiplayPassive=, SelfHealGainType=noheal and
// Grinding.Weapon.RequiredCredits=
// (Phobos 0.4). The hooks
// in BuildingClass's QueryCanEnter answer, the position updates,
// TechnoClass::Update and the pip drawing are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "rules/rulesclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>
#include <vector>

using namespace W12n;

namespace Library {
namespace Delta3 {
extern void (*Grinder_Fire)(BuildingClass *, WeaponTypeClass *);
} // namespace Delta3
} // namespace Library

namespace {

void Read(std::initializer_list<Library::Id> ids, CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types)
{
	Library::Clear();
	for (Library::Id id : ids) {
		Library::Select(id);
	}
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
	Library::Read_General(&ini);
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

BuildingTypeClass & Grinder(char const * id)
{
	BuildingTypeClass & type = *new BuildingTypeClass(id); // kept
	type.Strength = 1000;
	type.Grinding = true;
	return type;
}

struct Houses
{
	HouseClass & Own = *new HouseClass;      // kept
	HouseClass & Friendly = *new HouseClass; // kept
	HouseClass & Enemy = *new HouseClass;    // kept
	Houses()
	{
		HouseTypeClass & land = *new HouseTypeClass("D3GLAND"); // kept
		Own.Type = Friendly.Type = Enemy.Type = &land;
		Own.ArrayIndex = 0;
		Friendly.ArrayIndex = 1;
		Enemy.ArrayIndex = 2;
		Own.Allies = 1u << 1;
		Friendly.Allies = 1u;
	}
};

std::vector<std::pair<BuildingClass *, WeaponTypeClass *>> fired;

void Fired(BuildingClass * building, WeaponTypeClass * weapon)
{
	fired.emplace_back(building, weapon);
}

void TestAccepts()
{
	BuildingTypeClass & plain = Grinder("D3GPLAIN");
	BuildingTypeClass & shared = Grinder("D3GSHARED");
	BuildingTypeClass & picky = Grinder("D3GPICKY");
	BuildingTypeClass & strict = Grinder("D3GSTRICT");
	BuildingTypeClass & tanks = Grinder("D3GTANKS");
	tanks.UnitAbsorb = true;
	BuildingTypeClass & shop = *new BuildingTypeClass("D3GSHOP"); // kept: no Grinding=
	shop.Strength = 1000;
	UnitTypeClass & tankType = *new UnitTypeClass("D3GTANK"); // kept
	UnitTypeClass & jeepType = *new UnitTypeClass("D3GJEEP"); // kept
	InfantryTypeClass & manType = *new InfantryTypeClass("D3GMAN"); // kept
	CCINIClass ini;
	ini.WriteString("D3GSHARED", "Grinding.AllowAllies", "yes");
	ini.WriteString("D3GSHARED", "Grinding.AllowOwner", "no");
	ini.WriteString("D3GPICKY", "Grinding.AllowTypes", "D3GTANK, D3GJEEP");
	ini.WriteString("D3GPICKY", "Grinding.DisallowTypes", "d3gjeep");
	ini.WriteString("D3GSTRICT", "Grinding.DisallowTypes", "D3GJEEP");
	auto const types = {static_cast<TechnoTypeClass *>(&plain), static_cast<TechnoTypeClass *>(&shared),
		static_cast<TechnoTypeClass *>(&picky), static_cast<TechnoTypeClass *>(&strict),
		static_cast<TechnoTypeClass *>(&tanks), static_cast<TechnoTypeClass *>(&shop)};

	Houses houses;
	FakeBuilding & mine = Building(plain, houses.Own);
	FakeBuilding & theirs = Building(plain, houses.Friendly);
	FakeBuilding & open = Building(shared, houses.Friendly);
	FakeBuilding & ownShared = Building(shared, houses.Own);
	FakeBuilding & choosy = Building(picky, houses.Own);
	FakeBuilding & firm = Building(strict, houses.Own);
	FakeBuilding & vehicles = Building(tanks, houses.Own);
	FakeBuilding & store = Building(shop, houses.Friendly);
	FakeUnit tank;
	tank.Type = &tankType;
	tank.Owner = &houses.Own;
	FakeUnit jeep;
	jeep.Type = &jeepType;
	jeep.Owner = &houses.Own;
	FakeInfantry man;
	man.Type = &manType;
	man.Owner = &houses.Own;

	Read({Library::Id::Delta2}, ini, types);
	Check("Delta2: gamemd's answer stands", Library::Delta3::Grinder_Accepts(&theirs, &man));
	CheckIs("Delta2: gamemd's cursor", Library::Delta3::Grinder_Action(&mine, &man), -1);
	Check("Delta2: the engineer at an ally's grinder (gamemd)", Library::Delta3::Engineer_Grinds(&man, &theirs));

	Read({Library::Id::Delta3}, ini, types);
	Check("its own house's grinder", Library::Delta3::Grinder_Accepts(&mine, &man));
	Check("not an ally's (AllowAllies= no)", !Library::Delta3::Grinder_Accepts(&theirs, &man));
	Check("AllowAllies=yes: an ally's", Library::Delta3::Grinder_Accepts(&open, &man));
	Check("AllowOwner=no: not its own", !Library::Delta3::Grinder_Accepts(&ownShared, &man));
	jeep.Owner = &houses.Enemy;
	Check("never an enemy's", !Library::Delta3::Grinder_Accepts(&open, &jeep));
	jeep.Owner = &houses.Own;
	Check("AllowTypes=: one listed", Library::Delta3::Grinder_Accepts(&choosy, &tank));
	Check("AllowTypes=: not one unlisted", !Library::Delta3::Grinder_Accepts(&choosy, &man));
	Check("DisallowTypes= wins (any case)", !Library::Delta3::Grinder_Accepts(&choosy, &jeep));
	Check("DisallowTypes= alone: the rest", Library::Delta3::Grinder_Accepts(&firm, &man)
		&& !Library::Delta3::Grinder_Accepts(&firm, &jeep));
	Check("UnitAbsorb= alone: vehicles only", Library::Delta3::Grinder_Accepts(&vehicles, &tank)
		&& !Library::Delta3::Grinder_Accepts(&vehicles, &man));
	Check("a building that does not grind: gamemd's answer", Library::Delta3::Grinder_Accepts(&store, &man));
	CheckIs("the cursor: enter", Library::Delta3::Grinder_Action(&mine, &man), 11);
	CheckIs("the cursor: no enter", Library::Delta3::Grinder_Action(&choosy, &man), 31);
	Check("the engineer: its own", Library::Delta3::Engineer_Grinds(&man, &mine));
	Check("the engineer: not an ally's", !Library::Delta3::Engineer_Grinds(&man, &theirs));
	Check("the engineer: an ally's with AllowAllies=", Library::Delta3::Engineer_Grinds(&man, &open));

	Library::Clear();
	for (FakeBuilding * building : {&mine, &theirs, &open, &ownShared, &choosy, &firm, &vehicles, &store}) {
		building->InLimbo = true;
	}
	houses.Own.Buildings.Clear();
	houses.Friendly.Buildings.Clear();
}

void TestGrinded()
{
	BuildingTypeClass & loud = Grinder("D3GLOUD");
	BuildingTypeClass & mute = Grinder("D3GMUTE");
	BuildingTypeClass & shown = Grinder("D3GSHOWN");
	BuildingTypeClass & hidden = Grinder("D3GHIDDEN");
	BuildingTypeClass & thrifty = Grinder("D3GTHRIFTY");
	BulletTypeClass & shell = *new BulletTypeClass("D3GSHELL"); // kept
	WarheadTypeClass & blade = *new WarheadTypeClass("D3GBLADE"); // kept
	WeaponTypeClass & saw = *new WeaponTypeClass("D3GSAW"); // kept
	saw.Projectile = &shell;
	saw.Warhead = &blade;
	saw.ROF = 30;
	CCINIClass ini;
	ini.WriteString("D3GLOUD", "Grinding.Weapon", "D3GSAW");
	ini.WriteString("D3GMUTE", "Grinding.Sound", "none");
	ini.WriteString("D3GSHOWN", "Grinding.DisplayRefund", "yes");
	ini.WriteString("D3GSHOWN", "Grinding.DisplayRefund.Offset", "4,-6");
	ini.WriteString("D3GHIDDEN", "Grinding.DisplayRefund", "yes");
	ini.WriteString("D3GHIDDEN", "Grinding.DisplayRefund.Houses", "enemies");
	ini.WriteString("D3GTHRIFTY", "Grinding.Weapon", "D3GSAW");
	ini.WriteString("D3GTHRIFTY", "Grinding.Weapon.RequiredCredits", "200");
	auto const types = {static_cast<TechnoTypeClass *>(&loud), static_cast<TechnoTypeClass *>(&mute),
		static_cast<TechnoTypeClass *>(&shown), static_cast<TechnoTypeClass *>(&hidden),
		static_cast<TechnoTypeClass *>(&thrifty)};
	Houses houses;
	FakeBuilding & saws = Building(loud, houses.Own);
	FakeBuilding & quiet = Building(mute, houses.Own);
	FakeBuilding & banner = Building(shown, houses.Own);
	FakeBuilding & secret = Building(hidden, houses.Own);
	FakeBuilding & miser = Building(thrifty, houses.Own);
	FakeInfantry man;
	man.Owner = &houses.Own;
	HouseClass * const player = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &houses.Own;
	int const frame = Unsorted::CurrentFrame;
	auto const real = Library::Delta3::Grinder_Fire;
	Library::Delta3::Grinder_Fire = &Fired;

	Read({Library::Id::Delta2}, ini, types);
	CheckIs("Delta2: EnterGrinderSound=", Library::Delta3::Grinder_Sound(&mute, 7), 7);
	Library::Delta3::Grinded(&saws, &man);
	Check("Delta2: no weapon", fired.empty());

	Read({Library::Id::Delta3}, ini, types);
	CheckIs("no Grinding.Sound=: EnterGrinderSound=", Library::Delta3::Grinder_Sound(&loud, 7), 7);
	CheckIs("Grinding.Sound=none: silent", Library::Delta3::Grinder_Sound(&mute, 7), -1);
	Unsorted::CurrentFrame = 1000;
	Library::Delta3::Grinded(&saws, &man);
	Check("Grinding.Weapon=: on the grinder", fired.size() == 1 && fired[0].first == &saws
		&& fired[0].second == &saw);
	Unsorted::CurrentFrame = 1029;
	Library::Delta3::Grinded(&saws, &man);
	CheckIs("within its ROF=: not again", static_cast<int>(fired.size()), 1);
	Unsorted::CurrentFrame = 1030;
	Library::Delta3::Grinded(&saws, &man);
	CheckIs("its ROF= passed: again", static_cast<int>(fired.size()), 2);
	Library::Delta3::Grinded(&quiet, &man);
	CheckIs("no Grinding.Weapon=: none", static_cast<int>(fired.size()), 2);

	// The credits that came in, one text per grinder while it rises.
	int const texts = Library::Gamma7::Cash_Texts();
	houses.Own.Balance = 100;
	Library::Delta3::Grind_Start(&banner);
	houses.Own.Balance += 150;
	Library::Delta3::Grinded(&banner, &man);
	CheckIs("the refund shown", Library::Gamma7::Cash_Texts(), texts + 1);
	Unsorted::CurrentFrame = 1040;
	Library::Delta3::Grind_Start(&banner);
	houses.Own.Balance += 75;
	Library::Delta3::Grinded(&banner, &man);
	CheckIs("a second soon after joins it", Library::Gamma7::Cash_Texts(), texts + 1);
	Library::Delta3::Grinded(&banner, &man);
	CheckIs("no Grind_Start: nothing", Library::Gamma7::Cash_Texts(), texts + 1);
	Library::Delta3::Grind_Start(&secret);
	houses.Own.Balance += 75;
	Library::Delta3::Grinded(&secret, &man);
	CheckIs(".Houses=enemies: not for its owner", Library::Gamma7::Cash_Texts(), texts + 1);
	Library::Delta3::Grind_Start(&quiet);
	houses.Own.Balance += 75;
	Library::Delta3::Grinded(&quiet, &man);
	CheckIs("no DisplayRefund=: nothing", Library::Gamma7::Cash_Texts(), texts + 1);
	Unsorted::CurrentFrame = 1100;
	Library::Delta3::Grind_Start(&banner);
	houses.Own.Balance += 75;
	Library::Delta3::Grinded(&banner, &man);
	CheckIs("after it has gone: a new one", Library::Gamma7::Cash_Texts(), texts + 2);

	// Delta 4 Grinding.Weapon.RequiredCredits= (Phobos 0.4): the weapon
	// waits for 200 credits ground since it last fired.
	auto grind = [&](int credits) {
		Library::Delta3::Grind_Start(&miser);
		houses.Own.Balance += credits;
		Library::Delta3::Grinded(&miser, &man);
	};
	fired.clear();
	Unsorted::CurrentFrame = 2000;
	grind(150);
	CheckIs("delta3: the key not read: fired", static_cast<int>(fired.size()), 1);
	Read({Library::Id::Delta4}, ini, types);
	fired.clear();
	Unsorted::CurrentFrame = 3000;
	grind(150);
	CheckIs("delta4: 150 of 200: not yet", static_cast<int>(fired.size()), 0);
	Unsorted::CurrentFrame = 3001;
	grind(60);
	CheckIs("delta4: 210 of 200: fired", static_cast<int>(fired.size()), 1);
	Unsorted::CurrentFrame = 3010;
	grind(150);
	CheckIs("delta4: counted again from 0", static_cast<int>(fired.size()), 1);
	Unsorted::CurrentFrame = 3020;
	grind(100);
	CheckIs("delta4: 250, but within its ROF=: not yet", static_cast<int>(fired.size()), 1);
	Unsorted::CurrentFrame = 3031;
	grind(0);
	CheckIs("delta4: then fired", static_cast<int>(fired.size()), 2);

	Library::Delta3::Grinder_Fire = real;
	fired.clear();
	HouseClass::CurrentPlayer = player;
	Unsorted::CurrentFrame = frame;
	Library::Clear();
	for (FakeBuilding * building : {&saws, &quiet, &banner, &secret, &miser}) {
		building->InLimbo = true;
		Library::Delta3::Forget_Grinder(building);
	}
	houses.Own.Buildings.Clear();
}

void TestIncome()
{
	// Library Delta 4 (Phobos 0.4) DisplayIncome=: the old
	// Grinding.DisplayRefund= is no longer read; the new keys show a
	// grinder's income, a refinery's (no grinding) by [AudioVisual]'s
	// key, a unit's sale by [AudioVisual]'s; amounts within 15 frames
	// join one text.
	BuildingTypeClass & old = Grinder("D4IOLD");
	BuildingTypeClass & grinds = Grinder("D4IGRIND");
	BuildingTypeClass & ally = Grinder("D4IALLY");
	BuildingTypeClass & refinery = *new BuildingTypeClass("D4IREFINE"); // kept
	refinery.Strength = 1000;
	BuildingTypeClass & closed = *new BuildingTypeClass("D4ICLOSED"); // kept
	closed.Strength = 1000;
	CCINIClass ini;
	ini.WriteString("D4IOLD", "Grinding.DisplayRefund", "yes");
	ini.WriteString("D4IGRIND", "DisplayIncome", "yes");
	ini.WriteString("D4IGRIND", "DisplayIncome.Offset", "3,-5");
	ini.WriteString("D4IALLY", "DisplayIncome", "yes");
	ini.WriteString("D4IALLY", "DisplayIncome.Houses", "allies");
	ini.WriteString("D4ICLOSED", "DisplayIncome", "no");
	auto const types = {static_cast<TechnoTypeClass *>(&old), static_cast<TechnoTypeClass *>(&grinds),
		static_cast<TechnoTypeClass *>(&ally), static_cast<TechnoTypeClass *>(&refinery),
		static_cast<TechnoTypeClass *>(&closed)};
	Houses houses;
	FakeBuilding & oldOne = Building(old, houses.Own);
	FakeBuilding & grinder = Building(grinds, houses.Own);
	FakeBuilding & allied = Building(ally, houses.Own);
	FakeBuilding & plant = Building(refinery, houses.Own);
	FakeBuilding & shut = Building(closed, houses.Own);
	FakeInfantry man;
	man.Owner = &houses.Own;
	man.Type = new InfantryTypeClass("D4IMAN"); // kept
	man.IsAlive = true;
	man.InLimbo = false;
	HouseClass * const player = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &houses.Own;
	int const frame = Unsorted::CurrentFrame;
	houses.Own.Balance = 1000;
	auto take = [&](BuildingClass & building, int credits) {
		Library::Delta3::Grind_Start(&building);
		houses.Own.Balance += credits;
		Library::Delta3::Grinded(&building, &man);
	};
	auto dump = [&](BuildingClass & building, int credits) {
		Library::Delta4::Income_Start(&building);
		houses.Own.Balance += credits;
		Library::Delta4::Income_Shown(&building);
	};
	int amount = 0;
	unsigned color = 0;

	Read({Library::Id::Delta3}, ini, types);
	int texts = Library::Gamma7::Cash_Texts();
	Unsorted::CurrentFrame = 5000;
	take(grinder, 40);
	dump(plant, 40);
	CheckIs("delta3: DisplayIncome= not read", Library::Gamma7::Cash_Texts(), texts);

	Read({Library::Id::Delta4}, ini, types);
	Unsorted::CurrentFrame = 6000;
	take(oldOne, 50);
	CheckIs("delta4: Grinding.DisplayRefund= no longer read", Library::Gamma7::Cash_Texts(), texts);
	take(grinder, 120);
	CheckIs("delta4 DisplayIncome=yes: the grinder's income", Library::Gamma7::Cash_Texts(), texts + 1);
	Unsorted::CurrentFrame = 6014;
	take(grinder, 30);
	Check("within 15 frames: joined", Library::Gamma7::Cash_Texts() == texts + 1
		&& Library::Gamma7::Last_Shown_Text(&amount, &color) && amount == 150);
	Unsorted::CurrentFrame = 6015;
	take(grinder, 30);
	CheckIs("15 frames on: a new text", Library::Gamma7::Cash_Texts(), texts + 2);
	take(allied, 30);
	CheckIs(".Houses=allies: not for its owner", Library::Gamma7::Cash_Texts(), texts + 2);
	dump(plant, 30);
	CheckIs("a refinery, [AudioVisual] DisplayIncome= no: nothing", Library::Gamma7::Cash_Texts(), texts + 2);
	Library::Delta4::Sale_Start(&man);
	houses.Own.Balance += 30;
	Library::Delta4::Sale_Shown(&man);
	CheckIs("a sale, [AudioVisual] no: nothing", Library::Gamma7::Cash_Texts(), texts + 2);

	// (Library::Clear, in Read, clears the texts.)
	ini.WriteString("AudioVisual", "DisplayIncome", "yes");
	Read({Library::Id::Delta4}, ini, types);
	texts = Library::Gamma7::Cash_Texts();
	Unsorted::CurrentFrame = 7000;
	dump(plant, 25);
	Check("[AudioVisual] DisplayIncome=yes: the refinery's dump", Library::Gamma7::Cash_Texts() == texts + 1
		&& Library::Gamma7::Last_Shown_Text(&amount, &color) && amount == 25);
	dump(shut, 25);
	CheckIs("its own DisplayIncome=no: nothing", Library::Gamma7::Cash_Texts(), texts + 1);
	Unsorted::CurrentFrame = 7100;
	Library::Delta4::Sale_Start(&man);
	houses.Own.Balance += 60;
	Library::Delta4::Sale_Shown(&man);
	Check("a unit sold: shown", Library::Gamma7::Cash_Texts() == texts + 2
		&& Library::Gamma7::Last_Shown_Text(&amount, &color) && amount == 60);
	Unsorted::CurrentFrame = 7200;
	dump(plant, 0);
	CheckIs("nothing came in: nothing", Library::Gamma7::Cash_Texts(), texts + 2);
	Library::Delta4::Income_Shown(&plant);
	CheckIs("no start: nothing", Library::Gamma7::Cash_Texts(), texts + 2);

	ini.WriteString("AudioVisual", "DisplayIncome.AllowAI", "no");
	Read({Library::Id::Delta4}, ini, types);
	texts = Library::Gamma7::Cash_Texts();
	Unsorted::CurrentFrame = 7300;
	dump(plant, 25);
	CheckIs("AllowAI=no: not a computer's", Library::Gamma7::Cash_Texts(), texts);
	houses.Own.IsHumanPlayer = true;
	dump(plant, 25);
	CheckIs("AllowAI=no: a human's", Library::Gamma7::Cash_Texts(), texts + 1);
	houses.Own.IsHumanPlayer = false;

	// A spy's theft: shown for the spy's house over the building entered,
	// by the building's keys (.Houses=allies: not for the spy's own).
	ini.WriteString("AudioVisual", "DisplayIncome.AllowAI", "yes");
	Read({Library::Id::Delta4}, ini, types);
	texts = Library::Gamma7::Cash_Texts();
	Unsorted::CurrentFrame = 7400;
	Library::Delta4::Spy_Income(&plant, &houses.Enemy, 333);
	CheckIs("a spy's theft: shown (.Houses= all)", Library::Gamma7::Cash_Texts(), texts + 1);
	Check("a spy's theft: its amount", Library::Gamma7::Last_Shown_Text(&amount, &color) && amount == 333);
	Library::Delta4::Spy_Income(&allied, &houses.Enemy, 50);
	CheckIs("a spy's theft, .Houses=allies: not the enemy's", Library::Gamma7::Cash_Texts(), texts + 1);
	Library::Delta4::Spy_Income(&shut, &houses.Enemy, 50);
	CheckIs("a spy's theft, DisplayIncome=no: nothing", Library::Gamma7::Cash_Texts(), texts + 1);

	// Delta 6 (Phobos 0.5) DisplayIncome.Delay=: the window (Delta 5: 15).
	ini.WriteString("AudioVisual", "DisplayIncome.Delay", "40");
	for (Library::Id id : {Library::Id::Delta5, Library::Id::Delta6}) {
		Read({id}, ini, types);
		texts = Library::Gamma7::Cash_Texts();
		Unsorted::CurrentFrame = 8000;
		dump(plant, 10);
		Unsorted::CurrentFrame = 8030;
		dump(plant, 10);
		bool const six = id == Library::Id::Delta6;
		CheckIs(six ? "delta6 DisplayIncome.Delay=40: 30 frames on, joined" : "delta5: 30 frames on, a new text",
			Library::Gamma7::Cash_Texts(), texts + (six ? 1 : 2));
		Unsorted::CurrentFrame = 8040;
		dump(plant, 10);
		CheckIs(six ? "delta6: 40 frames on, a new text" : "delta5: 10 frames after the second, joined",
			Library::Gamma7::Cash_Texts(), texts + 2);
	}

	HouseClass::CurrentPlayer = player;
	Unsorted::CurrentFrame = frame;
	Library::Clear();
	for (FakeBuilding * building : {&oldOne, &grinder, &allied, &plant, &shut}) {
		building->InLimbo = true;
		Library::Delta3::Forget_Grinder(building);
	}
	houses.Own.Buildings.Clear();
}

void TestHeal()
{
	UnitTypeClass & tankType = *new UnitTypeClass("D3GHTANK"); // kept
	tankType.Strength = 200;
	UnitTypeClass & beastType = *new UnitTypeClass("D3GHBEAST"); // kept
	beastType.Strength = 200;
	beastType.Organic = true;
	InfantryTypeClass & manType = *new InfantryTypeClass("D3GHMAN"); // kept
	manType.Strength = 200;
	InfantryTypeClass & cyborgType = *new InfantryTypeClass("D3GHBORG"); // kept
	cyborgType.Strength = 200;
	UnitTypeClass & droneType = *new UnitTypeClass("D3GHDRONE"); // kept
	droneType.Strength = 200;
	AircraftTypeClass & jetType = *new AircraftTypeClass("D3GHJET"); // kept
	jetType.Strength = 200;
	CCINIClass ini;
	ini.WriteString("General", "UnitsGainSelfHealCap", "2");
	ini.WriteString("D3GHBORG", "SelfHealGainType", "units");
	ini.WriteString("D3GHDRONE", "SelfHealGainType", " None ");
	ini.WriteString("AudioVisual", "Pips.SelfHeal.Units", "21,22");
	ini.WriteString("AudioVisual", "Pips.SelfHeal.Units.Offset", "40,-30");
	auto const types = {static_cast<TechnoTypeClass *>(&tankType), static_cast<TechnoTypeClass *>(&beastType),
		static_cast<TechnoTypeClass *>(&manType), static_cast<TechnoTypeClass *>(&cyborgType),
		static_cast<TechnoTypeClass *>(&droneType), static_cast<TechnoTypeClass *>(&jetType)};
	Houses houses;
	houses.Own.UnitsSelfHeal = 3;
	houses.Own.InfantrySelfHeal = 1;
	RulesClass & rules = *RulesClass::Instance;
	int const saved[4] = {rules.SelfHealUnitFrames, rules.SelfHealUnitAmount, rules.SelfHealInfantryFrames,
		rules.SelfHealInfantryAmount};
	rules.SelfHealUnitFrames = 10;
	rules.SelfHealUnitAmount = 5;
	rules.SelfHealInfantryFrames = 10;
	rules.SelfHealInfantryAmount = 4;
	int const frame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 500;

	FakeUnit tank;
	tank.Type = &tankType;
	FakeUnit beast;
	beast.Type = &beastType;
	FakeInfantry man;
	man.Type = &manType;
	FakeInfantry cyborg;
	cyborg.Type = &cyborgType;
	FakeUnit drone;
	drone.Type = &droneType;
	FakeAircraft jet;
	jet.Type = &jetType;
	std::vector<TechnoClass *> const all = {&tank, &beast, &man, &cyborg, &drone, &jet};
	auto hurt = [&]() {
		for (TechnoClass * techno : all) {
			techno->Owner = &houses.Own;
			techno->IsAlive = true;
			techno->Health = 100;
		}
	};

	Read({Library::Id::Delta2}, ini, types);
	hurt();
	Check("Delta2: gamemd heals", !Library::Delta3::Self_Heal(&tank) && tank.Health == 100);

	Read({Library::Id::Delta3}, ini, types);
	hurt();
	for (TechnoClass * techno : all) {
		Check("the series heals", Library::Delta3::Self_Heal(techno));
	}
	CheckIs("a vehicle: unit healing held to the cap (2 x 5)", tank.Health, 110);
	CheckIs("an Organic= vehicle: infantry healing", beast.Health, 104);
	CheckIs("a soldier: infantry healing", man.Health, 104);
	CheckIs("SelfHealGainType=units: a soldier by unit healing", cyborg.Health, 110);
	CheckIs("SelfHealGainType=none: nothing", drone.Health, 100);
	CheckIs("an aircraft: never", jet.Health, 100);
	tank.Health = 195;
	Library::Delta3::Self_Heal(&tank);
	CheckIs("held to what is missing", tank.Health, 200);
	tank.Health = 100;
	Unsorted::CurrentFrame = 503;
	Library::Delta3::Self_Heal(&tank);
	CheckIs("between periods: nothing", tank.Health, 100);
	tank.Health = 0;
	Unsorted::CurrentFrame = 500;
	Library::Delta3::Self_Heal(&tank);
	CheckIs("dead: nothing", tank.Health, 0);

	// The sign.
	bool show = false;
	bool flash = false;
	int pip = 0;
	int x = 0;
	int y = 0;
	tank.Health = 100;
	Unsorted::CurrentFrame = 503;
	Library::Delta3::Heal_Pip(&tank, &show, &flash, &pip, &x, &y);
	Check("a vehicle: shown, flashing while hurt", show && flash);
	CheckIs("Pips.SelfHeal.Units=: the unit-healing frame", pip, 22);
	Check("the offset moves it from gamemd's place", x == 38 + 7 && y == -32 + 2);
	Library::Delta3::Heal_Pip(&man, &show, &flash, &pip, &x, &y);
	Check("a soldier: the defaults", show && pip == 13 && x == 19 && y == -35);
	Library::Delta3::Heal_Pip(&cyborg, &show, &flash, &pip, &x, &y);
	CheckIs("a soldier by unit healing: its kind's second frame", pip, 20);
	Library::Delta3::Heal_Pip(&drone, &show, &flash, &pip, &x, &y);
	Check("none: no sign", !show && !flash);
	Unsorted::CurrentFrame = 507;
	tank.Health = 200;
	Library::Delta3::Heal_Pip(&tank, &show, &flash, &pip, &x, &y);
	Check("unhurt: shown, not flashing", show && !flash);

	// Delta 4 GainSelfHealAllowMultiplayPassive=no (Phobos 0.4): none for a
	// MultiplayPassive=yes house, neither the healing nor the sign.
	ini.WriteString("General", "GainSelfHealAllowMultiplayPassive", "no");
	Read({Library::Id::Delta4}, ini, types);
	Unsorted::CurrentFrame = 500;
	hurt();
	Library::Delta3::Self_Heal(&tank);
	CheckIs("delta4: not passive: healed", tank.Health, 110);
	houses.Own.Type->MultiplayPassive = true;
	hurt();
	Library::Delta3::Self_Heal(&tank);
	Library::Delta3::Self_Heal(&man);
	Check("delta4: a passive house: none", tank.Health == 100 && man.Health == 100);
	Library::Delta3::Heal_Pip(&tank, &show, &flash, &pip, &x, &y);
	Check("delta4: ... and no sign", !show);
	Read({Library::Id::Delta3}, ini, types);
	hurt();
	Library::Delta3::Self_Heal(&tank);
	CheckIs("delta3: the key not read", tank.Health, 110);
	houses.Own.Type->MultiplayPassive = false;

	// Delta 6 GainSelfHealFromAllies=yes (Phobos 0.5): an ally's healing
	// buildings count too (not an enemy's); GainSelfHealFromPlayerControl=
	// yes: in a campaign the player's other houses' as well.
	houses.Own.UnitsSelfHeal = 0;
	houses.Friendly.UnitsSelfHeal = 1;
	houses.Enemy.UnitsSelfHeal = 1;
	int const housesBefore = HouseClass::Array.Count;
	HouseClass::Array.AddItem(&houses.Own);
	HouseClass::Array.AddItem(&houses.Friendly);
	HouseClass::Array.AddItem(&houses.Enemy);
	ini.WriteString("General", "GainSelfHealFromAllies", "yes");
	Read({Library::Id::Delta5}, ini, types);
	Unsorted::CurrentFrame = 500;
	hurt();
	Library::Delta3::Self_Heal(&tank);
	CheckIs("delta5: none of its own: nothing", tank.Health, 100);
	Read({Library::Id::Delta6}, ini, types);
	hurt();
	Library::Delta3::Self_Heal(&tank);
	CheckIs("delta6 FromAllies=yes: the ally's one, not the enemy's: 5", tank.Health, 105);
	Library::Delta3::Heal_Pip(&tank, &show, &flash, &pip, &x, &y);
	Check("delta6 FromAllies=yes: the sign shown", show);
	ini.WriteString("General", "GainSelfHealFromAllies", "no");
	ini.WriteString("General", "GainSelfHealFromPlayerControl", "yes");
	houses.Own.IsInPlayerControl = true;
	houses.Enemy.IsInPlayerControl = true;
	int const mode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	Read({Library::Id::Delta6}, ini, types);
	hurt();
	Library::Delta3::Self_Heal(&tank);
	CheckIs("delta6 FromPlayerControl=yes, a campaign: the player's other house's: 5", tank.Health, 105);
	SessionClass::Instance.GameMode = 1;
	hurt();
	Library::Delta3::Self_Heal(&tank);
	CheckIs("delta6 FromPlayerControl=yes, not a campaign: nothing", tank.Health, 100);
	SessionClass::Instance.GameMode = mode;
	houses.Own.IsInPlayerControl = false;
	houses.Enemy.IsInPlayerControl = false;
	ini.WriteString("General", "GainSelfHealFromPlayerControl", "no");
	HouseClass::Array.Count = housesBefore; // the three taken off again
	houses.Own.UnitsSelfHeal = 3;
	houses.Friendly.UnitsSelfHeal = 0;
	houses.Enemy.UnitsSelfHeal = 0;

	// Delta 4 SelfHealGainType=noheal; Delta 3 does not know it.
	ini.WriteString("D3GHDRONE", "SelfHealGainType", "NoHeal");
	Read({Library::Id::Delta3}, ini, types);
	hurt();
	Library::Delta3::Self_Heal(&drone);
	CheckIs("delta3: noheal unknown: unit healing", drone.Health, 110);
	Read({Library::Id::Delta4}, ini, types);
	hurt();
	Library::Delta3::Self_Heal(&drone);
	Library::Delta3::Self_Heal(&jet);
	CheckIs("delta4: noheal: nothing", drone.Health, 100);
	CheckIs("delta4: an aircraft: never", jet.Health, 100);

	rules.SelfHealUnitFrames = saved[0];
	rules.SelfHealUnitAmount = saved[1];
	rules.SelfHealInfantryFrames = saved[2];
	rules.SelfHealInfantryAmount = saved[3];
	Unsorted::CurrentFrame = frame;
	for (TechnoClass * techno : all) {
		techno->Owner = nullptr;
	}
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestAccepts();
	TestGrinded();
	TestIncome();
	TestHeal();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
