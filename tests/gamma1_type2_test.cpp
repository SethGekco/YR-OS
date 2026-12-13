// Library Gamma 1 (Ares 0.1): its Type 2 fixes (AresManual.html, "Type 2
// Fixes"): animations' warheads, overpowering vehicles, decloaking
// transports, beams' and waves' weapons, Ivan bombs from any unit,
// upgrades as prerequisites, riding amphibious infantry and buildable
// Secret Labs.

#include "w10a_world.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <memory>

using namespace W10a;

namespace {

void TestAnimWarhead()
{
	WarheadTypeClass & flame = *new WarheadTypeClass; // kept: types outlive the arrays
	WarheadTypeClass & own = *new WarheadTypeClass;
	AnimTypeClass & plain = *new AnimTypeClass;
	AnimTypeClass & armed = *new AnimTypeClass;
	armed.Warhead = &own;
	Library::Clear();
	Check("gamemd: FlameDamage2 or C4Warhead", Library::Gamma1::Anim_Warhead(&armed, &flame) == &flame);
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: its own Warhead=", Library::Gamma1::Anim_Warhead(&armed, &flame) == &own);
	Check("gamma1, none given: the default", Library::Gamma1::Anim_Warhead(&plain, &flame) == &flame);
	Library::Clear();
}

void TestKinds()
{
	FakeInfantry trooper;
	FakeUnit tank;
	FakeAircraft plane;
	Library::Clear();
	Check("gamemd: infantry overpower", Library::Gamma1::Overpowers(&trooper));
	Check("gamemd: a vehicle does not", !Library::Gamma1::Overpowers(&tank));
	Check("gamemd: infantry plant bombs", Library::Gamma1::Plants_Bombs(&trooper));
	Check("gamemd: a vehicle does not", !Library::Gamma1::Plants_Bombs(&tank));
	Check("no planter", !Library::Gamma1::Plants_Bombs(nullptr));
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: a vehicle overpowers", Library::Gamma1::Overpowers(&tank) && Library::Gamma1::Overpowers(&trooper));
	Check("gamma1: an aircraft does not", !Library::Gamma1::Overpowers(&plane));
	Check("gamma1: any planter", Library::Gamma1::Plants_Bombs(&tank) && Library::Gamma1::Plants_Bombs(&plane));
	Library::Clear();
}

void TestDecloak()
{
	UnitTypeClass & fortress = *new UnitTypeClass;
	fortress.CloakingSpeed = 7;
	FakeUnit transport;
	transport.Type = &fortress;
	FakeInfantry rider;
	rider.InOpenToppedTransport = true;
	rider.Transporter = &transport;
	WeaponTypeClass & loud = *new WeaponTypeClass;
	loud.DecloakToFire = true;
	WeaponTypeClass & quiet = *new WeaponTypeClass;

	// The fake records Uncloak (slot 279; tests/fakes.h).
	Library::Clear();
	transport.CloakState = 2;
	Library::Gamma1::Decloak_Transport(&rider, &loud);
	Check("gamemd: the transport stays cloaked", transport.Uncloaks == 0);
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Decloak_Transport(&rider, &quiet);
	Check("gamma1, no DecloakToFire: cloaked", transport.Uncloaks == 0);
	Library::Gamma1::Decloak_Transport(&rider, &loud);
	Check("gamma1: the transport uncloaks", transport.Uncloaks == 1);
	transport.CloakState = 1;
	Library::Gamma1::Decloak_Transport(&rider, &loud);
	Check("gamma1: a cloaking one too", transport.Uncloaks == 2);
	transport.CloakState = 2;
	rider.InOpenToppedTransport = false;
	Library::Gamma1::Decloak_Transport(&rider, &loud);
	Check("gamma1, not open-topped: cloaked", transport.Uncloaks == 2);
	rider.InOpenToppedTransport = true;
	transport.CloakState = 0;
	Library::Gamma1::Decloak_Transport(&rider, &loud);
	Check("gamma1, uncloaked: left alone", transport.Uncloaks == 2);

	Check("gamma1: a rider plays no water sound", Library::Gamma1::Riding(&rider));
	rider.InOpenToppedTransport = false;
	Check("gamma1: on foot it does", !Library::Gamma1::Riding(&rider));
	rider.InOpenToppedTransport = true;
	Library::Clear();
	Check("gamemd: a rider plays it", !Library::Gamma1::Riding(&rider));
	rider.Transporter = nullptr;
}

void TestBeamsAndWaves()
{
	FakeUnit prism;
	FakeUnit other;
	static int waves[2];
	WaveClass const * const first = reinterpret_cast<WaveClass const *>(&waves[0]);
	WaveClass const * const second = reinterpret_cast<WaveClass const *>(&waves[1]);

	Library::Clear();
	Library::Gamma1::Note_Beam(&prism, 1);
	Library::Gamma1::Note_Wave(first, 1);
	Check("gamemd: weapon 0 for the beam", Library::Gamma1::Beam_Weapon(&prism) == 0);
	Check("gamemd: weapon 0 for the wave", Library::Gamma1::Wave_Weapon(first) == 0);
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Note_Beam(&prism, 1);
	Check("gamma1: the beam's weapon", Library::Gamma1::Beam_Weapon(&prism) == 1);
	Check("gamma1: another firer's beam 0", Library::Gamma1::Beam_Weapon(&other) == 0);
	Library::Gamma1::Note_Wave(first, 1);
	Library::Gamma1::Note_Wave(second, 0);
	Check("gamma1: each wave its weapon", Library::Gamma1::Wave_Weapon(first) == 1
		&& Library::Gamma1::Wave_Weapon(second) == 0);
	Library::Gamma1::Forget_Wave(first);
	Check("gamma1: a wave gone forgotten", Library::Gamma1::Wave_Weapon(first) == 0);
	Library::Gamma1::Note_Wave(first, 1);
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Check("cleared: nothing kept", Library::Gamma1::Wave_Weapon(first) == 0 && Library::Gamma1::Beam_Weapon(&prism) == 0);
	Library::Clear();
}

void TestUpgrades()
{
	HouseTypeClass country;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	house->TechLevel = 10;
	house->IsHumanPlayer = true; // a computer house skips the prerequisites
	BuildingTypeClass * const plain = new BuildingTypeClass("G1BPLAIN");  // kept: registered
	BuildingTypeClass * const upgrade = new BuildingTypeClass("G1BUPGR");
	std::strcpy(upgrade->PowersUpBuilding, "G1BPLAIN");
	FakeBuilding host;
	host.Type = plain;
	host.Owner = house.get();
	host.InLimbo = false;
	host.HasPower = true;
	host.Upgrades[2] = upgrade;
	FakeBuilding last;
	last.Type = plain;
	last.Owner = house.get();
	last.InLimbo = false;
	last.HasPower = true;
	house->Buildings.AddItem(&host);
	house->Buildings.AddItem(&last);

	UnitTypeClass & needs = *new UnitTypeClass("G1BNEEDS"); // registered: CanBuild counts by index
	needs.RequiredHouses = 0xFFFFFFFFu;
	needs.BuildLimit = 0x7FFFFFFF;
	needs.TechLevel = 1;
	needs.Prerequisite.AddItem(upgrade->ArrayIndex);
	UnitTypeClass & generic = *new UnitTypeClass("G1BGENER");
	generic.RequiredHouses = 0xFFFFFFFFu;
	generic.BuildLimit = 0x7FFFFFFF;
	generic.TechLevel = 1;
	generic.Prerequisite.AddItem(-1); // POWER
	TypeList<int> & power = RulesClass::Instance->PrerequisitePower;
	int const powerCount = power.Count;
	power.AddItem(upgrade->ArrayIndex);
	DynamicVectorClass<int> listed;
	listed.AddItem(plain->ArrayIndex);

	Library::Clear();
	Check("gamemd: Has_Upgrade answers no", !Library::Gamma1::Has_Upgrade(house.get(), upgrade));
	Check("gamemd: only the last building asked",
		house->CanBuild(&needs, false, false) == CanBuildResult::Unbuildable);
	Check("gamemd: a generic list ignores upgrades",
		house->CanBuild(&generic, false, false) == CanBuildResult::Unbuildable);
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: the upgrade found", Library::Gamma1::Has_Upgrade(house.get(), upgrade));
	Check("gamma1: a plain type is no upgrade", !Library::Gamma1::Has_Upgrade(house.get(), plain));
	Check("gamma1: any building asked", house->CanBuild(&needs, false, false) == CanBuildResult::Buildable);
	Check("gamma1: an upgrade in a generic list", house->CanBuild(&generic, false, false) == CanBuildResult::Buildable);
	Check("gamma1: a list without one", !Library::Gamma1::Upgrade_Listed(house.get(), listed));
	host.HasPower = false;
	Check("gamma1: an unpowered host does not count", !Library::Gamma1::Has_Upgrade(house.get(), upgrade)
		&& house->CanBuild(&needs, false, false) == CanBuildResult::Unbuildable);
	host.HasPower = true;
	host.InLimbo = true;
	Check("gamma1: nor one in limbo", !Library::Gamma1::Has_Upgrade(house.get(), upgrade));
	Library::Clear();

	power.Count = powerCount;
	house->Buildings.Clear();
	Retire(host);
	Retire(last);
}

void TestLabs()
{
	HouseTypeClass country;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	BuildingTypeClass * const labType = new BuildingTypeClass("G1BLAB"); // kept: registered
	UnitTypeClass & tank = *new UnitTypeClass("G1BTANK"); // registered: CanBuild counts by index
	tank.RequiredHouses = 0xFFFFFFFFu;
	tank.BuildLimit = 0x7FFFFFFF;
	InfantryTypeClass & spy = *new InfantryTypeClass;
	spy.Unbuildable = true;

	// The house's own lab offers the tank, so the house can build it.
	FakeBuilding offering;
	offering.Type = labType;
	offering.Owner = house.get();
	offering.SecretProduction = &tank;
	house->SecretLabs.AddItem(&offering);
	Check("the tank buildable (the house's lab)", house->CanBuild(&tank, false, false) == CanBuildResult::Buildable);
	Check("the spy not", house->CanBuild(&spy, false, false) == CanBuildResult::Unbuildable);

	RulesClass & rules = *RulesClass::Instance;
	Check("the world's boon lists empty", rules.SecretInfantry.Count == 0 && rules.SecretUnits.Count == 0
		&& rules.SecretBuildings.Count == 0);
	rules.SecretUnits.AddItem(&tank);
	rules.SecretInfantry.AddItem(&spy);

	FakeBuilding fresh;
	fresh.Type = labType;
	fresh.Owner = house.get();
	Library::Clear();
	Library::Gamma1::New_Secret_Lab(&fresh);
	Check("gamemd: a built lab draws nothing", fresh.SecretProduction == nullptr);
	Library::Select(Library::Id::Gamma1);
	++Unsorted::ScenarioInit;
	Library::Gamma1::New_Secret_Lab(&fresh);
	--Unsorted::ScenarioInit;
	Check("gamma1, the map loading: drawn with the others", fresh.SecretProduction == nullptr);
	bool spyOnly = true;
	for (int i = 0; i < 24; ++i) {
		fresh.SecretProduction = nullptr;
		Library::Gamma1::New_Secret_Lab(&fresh);
		spyOnly = spyOnly && fresh.SecretProduction == &spy;
	}
	Check("gamma1: only what the owner cannot build", spyOnly);
	fresh.SecretProduction = &tank;
	Library::Gamma1::New_Secret_Lab(&fresh);
	Check("gamma1: a lab with a boon keeps it", fresh.SecretProduction == &tank);

	bool both = false;
	bool seenTank = false;
	bool seenSpy = false;
	fresh.Owner = nullptr;
	for (int i = 0; i < 64; ++i) {
		Library::Gamma1::Draw_Boon(&fresh);
		seenTank = seenTank || fresh.SecretProduction == &tank;
		seenSpy = seenSpy || fresh.SecretProduction == &spy;
	}
	both = seenTank && seenSpy;
	Check("gamma1, no owner: any boon", both);
	fresh.Owner = house.get();

	BuildingClass::SecretLabs.AddItem(&fresh);
	fresh.SecretProduction = nullptr;
	Check("gamma1: the map's labs drawn the same way", Library::Gamma1::Assign_Secret_Labs()
		&& fresh.SecretProduction == &spy);
	BuildingClass::SecretLabs.RemoveItem(BuildingClass::SecretLabs.FindItemIndex(&fresh));

	rules.SecretInfantry.Count = 0;
	fresh.SecretProduction = &tank;
	Check("gamma1: nothing open, nothing drawn", !Library::Gamma1::Draw_Boon(&fresh)
		&& fresh.SecretProduction == &tank);
	Library::Clear();

	rules.SecretInfantry.Count = 0;
	rules.SecretUnits.Count = 0;
	house->SecretLabs.Clear();
	fresh.SecretProduction = nullptr;
	offering.SecretProduction = nullptr;
	Retire(offering);
	Retire(fresh);
}

} // namespace

int main()
{
	static World world;
	TestAnimWarhead();
	TestKinds();
	TestDecloak();
	TestBeamsAndWaves();
	TestUpgrades();
	TestLabs();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
