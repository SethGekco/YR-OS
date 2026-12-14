// Library Gamma 12 (Ares 3.0 and 3.0p1), the first batch: Culling.* lines
// and chances (Culls, Cull), DieSound.Override= and VoiceDie.Override=
// (Die_Override), RelativeDamage.Terrain= (Relative_Terrain), the stolen
// money's percentage first, the production shown alone (Production_Shown)
// and EVA.Lost= on structures (Gamma 5's Given_Lost_Eva, Structure_Lost).
// The hooks (TechnoClass::ReceiveDamage and its death sounds,
// ParasiteClass's bite, TerrainClass::ReceiveDamage,
// BuildingClass::DrawInfoTipAndSpiedSelection and Destroyed) are checked
// by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <memory>

using namespace W12n;

namespace {

struct Victim : FakeUnit
{
	int Registered = 0;
	void RegisterDestruction(TechnoClass *) override { ++Registered; }
};

void TestCulling()
{
	RulesClass & rules = *RulesClass::Instance;
	double const savedRed = rules.ConditionRed;
	double const savedYellow = rules.ConditionYellow;
	rules.ConditionRed = 0.25;
	rules.ConditionYellow = 0.5;
	UnitTypeClass & tankType = *new UnitTypeClass("G12CTANK"); // kept
	tankType.Strength = 100;
	WarheadTypeClass & squid = *new WarheadTypeClass("G12CSQUID"); // kept
	squid.Culling = true;
	WarheadTypeClass & half = *new WarheadTypeClass("G12CHALF"); // kept
	half.Culling = true;
	WarheadTypeClass & any = *new WarheadTypeClass("G12CANY"); // kept
	any.Culling = true;
	WarheadTypeClass & picky = *new WarheadTypeClass("G12CPICKY"); // kept
	picky.Culling = true;
	CCINIClass ini;
	ini.WriteString("G12CHALF", "Culling.RookieBelowHealth", "50");
	ini.WriteString("G12CANY", "Culling.RookieBelowHealth", "-2");
	ini.WriteString("G12CANY", "Culling.EliteBelowHealth", "-7");
	ini.WriteString("G12CPICKY", "Culling.Chance", "0");
	ini.WriteString("G12CPICKY", "Culling.EliteChance", "100");

	Victim victim;
	victim.Type = &tankType;
	victim.IsAlive = true;
	FakeUnit rookie;
	rookie.Type = &tankType;
	FakeUnit elite;
	elite.Type = &tankType;
	elite.Veterancy.Veterancy = 2.0f;

	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	for (WarheadTypeClass * const warhead : {&squid, &half, &any, &picky}) {
		Library::Read_Warhead_Type(warhead, &ini);
	}
	victim.Health = 20;
	int damage = 5;
	Check("gamma11: no blow", Library::Gamma12::Cull(&victim, &damage, &squid, &rookie, false, nullptr,
		DamageState::NowRed) == DamageState::NowRed && victim.Health == 20 && damage == 5);

	Library::Select(Library::Id::Gamma12);
	for (WarheadTypeClass * const warhead : {&squid, &half, &any, &picky}) {
		Library::Read_Warhead_Type(warhead, &ini);
	}
	victim.Health = 20;
	Check("the parasites' lines: a rookie culls the red", Library::Gamma12::Culls(&victim, &squid, &rookie));
	victim.Health = 40;
	Check("the parasites' lines: the yellow for the elite only", !Library::Gamma12::Culls(&victim, &squid, &rookie)
		&& Library::Gamma12::Culls(&victim, &squid, &elite) && !Library::Gamma12::Culls(&victim, &squid, nullptr));
	victim.Health = 80;
	Check("the parasites' lines: never the green", !Library::Gamma12::Culls(&victim, &squid, &elite));
	victim.Health = 49;
	Check("a percentage: below it", Library::Gamma12::Culls(&victim, &half, &rookie));
	victim.Health = 50;
	Check("a percentage: strictly below", !Library::Gamma12::Culls(&victim, &half, &rookie));
	victim.Health = 100;
	Check("-2, and below it: any health", Library::Gamma12::Culls(&victim, &any, &rookie)
		&& Library::Gamma12::Culls(&victim, &any, &elite));
	victim.Health = 10;
	Check("Culling.Chance=0, the elite's own 100", !Library::Gamma12::Culls(&victim, &picky, &rookie)
		&& Library::Gamma12::Culls(&victim, &picky, &elite));

	victim.Health = 20;
	damage = 5;
	DamageState result = Library::Gamma12::Cull(&victim, &damage, &squid, nullptr, false, nullptr, DamageState::NowRed);
	Check("the blow: dead, the rest of the health dealt", result == DamageState::NowDead && victim.Health == 0
		&& damage == 25 && victim.Registered == 1);
	victim.Health = 20;
	damage = 5;
	result = Library::Gamma12::Cull(&victim, &damage, &squid, nullptr, false, nullptr, DamageState::Unaffected);
	Check("no blow without hurt", result == DamageState::Unaffected && victim.Health == 20 && damage == 5);
	WarheadTypeClass & plain = *new WarheadTypeClass("G12CPLAIN"); // kept
	result = Library::Gamma12::Cull(&victim, &damage, &plain, nullptr, false, nullptr, DamageState::NowRed);
	Check("no blow without Culling=", result == DamageState::NowRed && victim.Health == 20);
	victim.ParasiteEatingMe = &rookie;
	result = Library::Gamma12::Cull(&victim, &damage, &squid, &rookie, false, nullptr, DamageState::NowRed);
	Check("the parasite inside decides", result == DamageState::NowRed && victim.Health == 20);
	victim.ParasiteEatingMe = nullptr;
	victim.Health = 60;
	result = Library::Gamma12::Cull(&victim, &damage, &squid, &elite, false, nullptr, DamageState::Unchanged);
	Check("above the line, no blow", result == DamageState::Unchanged && victim.Health == 60);
	BuildingTypeClass & hutType = *new BuildingTypeClass("G12CHUT"); // kept
	hutType.Strength = 100;
	FakeBuilding & hut = *new FakeBuilding; // kept
	hut.Type = &hutType;
	hut.IsAlive = true;
	hut.Health = 10;
	result = Library::Gamma12::Cull(&hut, &damage, &squid, nullptr, false, nullptr, DamageState::NowRed);
	Check("not a building", result == DamageState::NowRed && hut.Health == 10);
	Retire(hut);

	Library::Clear();
	victim.Health = 40;
	Check("cleared: the parasites' defaults", !Library::Gamma12::Culls(&victim, &squid, &rookie)
		&& Library::Gamma12::Culls(&victim, &squid, &elite));
	victim.Type = nullptr;
	rookie.Type = nullptr;
	elite.Type = nullptr;
	rules.ConditionRed = savedRed;
	rules.ConditionYellow = savedYellow;
}

void TestDieSounds()
{
	WarheadTypeClass & quiet = *new WarheadTypeClass("G12DQUIET"); // kept
	WarheadTypeClass & odd = *new WarheadTypeClass("G12DODD"); // kept
	WarheadTypeClass & plain = *new WarheadTypeClass("G12DPLAIN"); // kept
	CCINIClass ini;
	ini.WriteString("G12DQUIET", "DieSound.Override", "<none>");
	ini.WriteString("G12DQUIET", "VoiceDie.Override", "none");
	ini.WriteString("G12DODD", "DieSound.Override", "G12NoSuchSound");

	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	for (WarheadTypeClass * const warhead : {&quiet, &odd, &plain}) {
		Library::Read_Warhead_Type(warhead, &ini);
	}
	Check("gamma11: no override", Library::Gamma12::Die_Override(&quiet, false) == Library::Gamma12::NoOverride
		&& Library::Gamma12::Die_Override(&quiet, true) == Library::Gamma12::NoOverride);
	Library::Select(Library::Id::Gamma12);
	for (WarheadTypeClass * const warhead : {&quiet, &odd, &plain}) {
		Library::Read_Warhead_Type(warhead, &ini);
	}
	Check("<none> and none: silence", Library::Gamma12::Die_Override(&quiet, false) == -1
		&& Library::Gamma12::Die_Override(&quiet, true) == -1);
	Check("an unknown sound: silence; the voice not given", Library::Gamma12::Die_Override(&odd, false) == -1
		&& Library::Gamma12::Die_Override(&odd, true) == Library::Gamma12::NoOverride);
	Check("a warhead without keys", Library::Gamma12::Die_Override(&plain, false) == Library::Gamma12::NoOverride);
	Library::Clear();
	Check("cleared", Library::Gamma12::Die_Override(&quiet, false) == Library::Gamma12::NoOverride);
}

void TestTerrain()
{
	TerrainTypeClass & oak = *new TerrainTypeClass("G12TOAK"); // kept
	oak.Strength = 800;
	WarheadTypeClass & mad = *new WarheadTypeClass("G12TMAD"); // kept
	WarheadTypeClass & bald = *new WarheadTypeClass("G12TBALD"); // kept
	CCINIClass ini;
	ini.WriteString("G12TMAD", "RelativeDamage", "yes");
	ini.WriteString("G12TMAD", "RelativeDamage.Terrain", "25");
	ini.WriteString("G12TBALD", "RelativeDamage", "yes");
	ini.WriteString("G12TBALD", "RelativeDamage.Vehicles", "50");
	TerrainClass tree;
	tree.Type = &oak;
	tree.Health = 400;

	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	Library::Read_Warhead_Type(&mad, &ini);
	Library::Read_Warhead_Type(&bald, &ini);
	int damage = 10;
	Check("gamma11: the damage as it was", !Library::Gamma12::Relative_Terrain(&tree, &mad, &damage) && damage == 10);
	Library::Select(Library::Id::Gamma12);
	Library::Read_Warhead_Type(&mad, &ini);
	Library::Read_Warhead_Type(&bald, &ini);
	Check("a quarter of the strength", !Library::Gamma12::Relative_Terrain(&tree, &mad, &damage) && damage == 200);
	ini.WriteString("G12TMAD", "RelativeDamage.Terrain", "-50");
	Library::Read_Warhead_Type(&mad, &ini);
	damage = 10;
	Check("half the health left", !Library::Gamma12::Relative_Terrain(&tree, &mad, &damage) && damage == 200);
	damage = -3;
	Check("a heal stays one", !Library::Gamma12::Relative_Terrain(&tree, &mad, &damage) && damage == -200);
	damage = 10;
	Check("no terrain share: no damage", Library::Gamma12::Relative_Terrain(&tree, &bald, &damage) && damage == 0);
	WarheadTypeClass & plain = *new WarheadTypeClass("G12TPLAIN"); // kept
	damage = 10;
	Check("a plain warhead as it was", !Library::Gamma12::Relative_Terrain(&tree, &plain, &damage) && damage == 10);
	Library::Clear();
	tree.Type = nullptr;
}

void TestBuildings()
{
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 5;
	HouseTypeClass & ownerLand = *new HouseTypeClass("G12BOWNER"); // kept
	HouseTypeClass & spyLand = *new HouseTypeClass("G12BSPY"); // kept
	auto owner = std::make_unique<HouseClass>();
	owner->Type = &ownerLand;
	auto spy = std::make_unique<HouseClass>();
	spy->Type = &spyLand;
	unsigned const spyBit = 1u << (static_cast<unsigned>(spyLand.ArrayIndex) & 31u);

	// The stolen money.
	BuildingTypeClass & vault = *new BuildingTypeClass("G12BVAULT"); // kept
	CCINIClass ini;
	ini.WriteString("G12BVAULT", "SpyEffect.Custom", "yes");
	ini.WriteString("G12BVAULT", "SpyEffect.StolenMoneyAmount", "500");
	ini.WriteString("G12BVAULT", "SpyEffect.StolenMoneyPercentage", "0.25");
	FakeBuilding & bank = *new FakeBuilding; // kept
	bank.Type = &vault;
	bank.Owner = owner.get();
	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	Library::Gamma1::Read_Spy_And_Lab(&vault, &ini);
	owner->Balance = 1000;
	spy->Balance = 0;
	Library::Gamma1::Spy_Effects(&bank, spy.get(), false);
	Check("gamma11: the amount first", owner->Balance == 500 && spy->Balance == 500);
	Library::Select(Library::Id::Gamma12);
	Library::Gamma1::Read_Spy_And_Lab(&vault, &ini);
	owner->Balance = 1000;
	spy->Balance = 0;
	Library::Gamma1::Spy_Effects(&bank, spy.get(), false);
	Check("gamma12: the percentage first", owner->Balance == 750 && spy->Balance == 250);
	owner->Balance = 4000;
	spy->Balance = 0;
	Library::Gamma1::Spy_Effects(&bank, spy.get(), false);
	Check("gamma12: the amount the cap", owner->Balance == 3500 && spy->Balance == 500);

	// The production shown alone.
	UnitTypeClass & tankType = *new UnitTypeClass("G12BTANK"); // kept
	BuildingTypeClass & yard = *new BuildingTypeClass("G12BYARD"); // kept
	yard.Factory = AbstractType::UnitType;
	FakeBuilding & works = *new FakeBuilding; // kept
	works.Type = &yard;
	works.Owner = owner.get();
	works.IsSelected = true;
	works.DisplayProductionTo = spyBit;
	FactoryClass factory;
	FakeUnit tank;
	tank.Type = &tankType;
	factory.Object = &tank;
	works.Factory = &factory;
	Library::Select(Library::Id::Gamma11);
	Check("gamma11: the tip as well", !Library::Gamma12::Production_Shown(&works, spy.get()));
	Library::Select(Library::Id::Gamma12);
	Check("gamma12: the production alone", Library::Gamma12::Production_Shown(&works, spy.get()));
	Check("not to the owner's own eyes", !Library::Gamma12::Production_Shown(&works, owner.get()));
	factory.Object = nullptr;
	Check("nothing in production: the tip", !Library::Gamma12::Production_Shown(&works, spy.get()));
	factory.Object = &tank;
	works.IsSelected = false;
	Check("not selected: nothing", !Library::Gamma12::Production_Shown(&works, spy.get()));
	works.Factory = nullptr;
	factory.Object = nullptr;

	// EVA.Lost= on structures.
	BuildingTypeClass & hut = *new BuildingTypeClass("G12BHUT"); // kept
	BuildingTypeClass & shed = *new BuildingTypeClass("G12BSHED"); // kept
	CCINIClass art;
	art.WriteString("G12BHUT", "EVA.Lost", "EVA_HutLost");
	art.WriteString("G12BSHED", "EVA.Lost", "none");
	Library::Clear();
	Library::Select(Library::Id::Gamma12);
	Library::Read_Techno_Type(&hut, &art);
	Library::Read_Techno_Type(&shed, &art);
	Library::Read_Techno_Type(&yard, &art);
	char const * const line = Library::Gamma5::Given_Lost_Eva(&hut);
	Check("the given line", line != nullptr && std::strcmp(line, "EVA_HutLost") == 0);
	Check("none and nothing given: no line", Library::Gamma5::Given_Lost_Eva(&shed) == nullptr
		&& Library::Gamma5::Given_Lost_Eva(&yard) == nullptr);
	FakeBuilding & lost = *new FakeBuilding; // kept
	lost.Type = &hut;
	lost.Owner = owner.get();
	Library::Gamma12::Structure_Lost(&lost); // says the line (no voices loaded here)
	hut.DontScore = true;
	Library::Gamma12::Structure_Lost(&lost);
	Library::Clear();
	Check("cleared: no line", Library::Gamma5::Given_Lost_Eva(&hut) == nullptr);

	Retire(bank);
	Retire(works);
	Retire(lost);
	tank.Type = nullptr;
	SessionClass::Instance.GameMode = savedMode;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestCulling();
	TestDieSounds();
	TestTerrain();
	TestBuildings();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
