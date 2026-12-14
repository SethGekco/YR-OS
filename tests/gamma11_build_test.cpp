// Library Gamma 11 (Ares 2.0): BuildTime.Speed=, BuildTime.Cost=,
// BuildTime.LowPowerPenalty=, BuildTime.MinLowPower=,
// BuildTime.MaxLowPower=, BuildTime.MultipleFactory= (through
// TechnoClass::TimeToBuild and TechnoTypeClass::GetBuildSpeed), and the
// animations' Damage.Delay= and Weapon=. The weapon's detonation itself
// (a projectile made through COM) and the hooks in AnimClass::Update and
// the sidebar's network check are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma11.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <vector>

using namespace W12n;

namespace {

struct Blow
{
	int Damage;
	WarheadTypeClass * Warhead;
};
std::vector<Blow> blows;

struct Struck : FakeUnit
{
	DamageState ReceiveDamage(int * damage, int, WarheadTypeClass * warhead, ObjectClass *, bool, bool,
		HouseClass *) override
	{
		blows.push_back(Blow{*damage, warhead});
		return DamageState::Unaffected;
	}
};

void Select(Library::Id id, CCINIClass & ini, std::vector<TechnoTypeClass *> const & types)
{
	Library::Clear();
	Library::Select(id);
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
}

void TestBuildTime()
{
	RulesClass & rules = *RulesClass::Instance;
	double const speed = rules.BuildSpeed;
	rules.BuildSpeed = 1.0;
	rules.LowPowerPenaltyModifier = 1.0f;
	rules.MinLowPowerProductionSpeed = 0.5f;
	rules.MaxLowPowerProductionSpeed = 0.9f;
	rules.MultipleFactory = 1.0f;
	rules.WallBuildSpeedCoefficient = 0.5;

	UnitTypeClass & plain = *new UnitTypeClass("G11BPLAIN"); // kept
	UnitTypeClass & quick = *new UnitTypeClass("G11BQUICK"); // kept
	UnitTypeClass & dear = *new UnitTypeClass("G11BDEAR"); // kept
	UnitTypeClass & both = *new UnitTypeClass("G11BBOTH"); // kept
	UnitTypeClass & hardy = *new UnitTypeClass("G11BHARDY"); // kept
	UnitTypeClass & floor = *new UnitTypeClass("G11BFLOOR"); // kept
	UnitTypeClass & ceiling = *new UnitTypeClass("G11BCEIL"); // kept
	UnitTypeClass & many = *new UnitTypeClass("G11BMANY"); // kept
	BuildingTypeClass & wall = *new BuildingTypeClass("G11BWALL"); // kept
	BuildingTypeClass & fast = *new BuildingTypeClass("G11BFAST"); // kept
	std::vector<TechnoTypeClass *> types{&plain, &quick, &dear, &both, &hardy, &floor, &ceiling, &many, &wall, &fast};
	for (TechnoTypeClass * type : types) {
		type->Cost = 1000;
		type->BuildTimeMultiplier = 1.0f;
	}
	wall.Cost = 100;
	wall.Wall = true;
	fast.Cost = 100;
	fast.Wall = true;
	CCINIClass ini;
	ini.WriteString("G11BQUICK", "BuildTime.Speed", "0.5");
	ini.WriteString("G11BDEAR", "BuildTime.Cost", "2000");
	ini.WriteString("G11BBOTH", "BuildTime.Speed", "0.5");
	ini.WriteString("G11BBOTH", "BuildTime.Cost", "2000");
	ini.WriteString("G11BHARDY", "BuildTime.LowPowerPenalty", "0.5");
	ini.WriteString("G11BFLOOR", "BuildTime.LowPowerPenalty", "0.5");
	ini.WriteString("G11BFLOOR", "BuildTime.MinLowPower", "0.8");
	ini.WriteString("G11BCEIL", "BuildTime.LowPowerPenalty", "0.25");
	ini.WriteString("G11BCEIL", "BuildTime.MaxLowPower", "0.75");
	ini.WriteString("G11BMANY", "BuildTime.MultipleFactory", "0.5");
	ini.WriteString("G11BFAST", "BuildTime.Speed", "1.0");

	HouseClass & house = *new HouseClass; // kept
	house.Type = new HouseTypeClass("G11BHOME"); // kept
	house.NumWarFactories = 1;
	house.PowerOutput = 0;
	house.PowerDrain = 0;
	auto time = [&](TechnoTypeClass & type) {
		FakeUnit unit;
		unit.Type = static_cast<UnitTypeClass *>(&type);
		unit.Owner = &house;
		return unit.TimeToBuild();
	};
	auto wallTime = [&](BuildingTypeClass & type) {
		FakeBuilding & building = *new FakeBuilding; // kept
		building.Type = &type;
		building.Owner = &house;
		return building.TimeToBuild();
	};

	Select(Library::Id::Gamma10, ini, types);
	CheckIs("gamma10: 1,000 credits, 900", time(quick), 900);
	CheckIs("gamma10: the wall halved", wallTime(fast), 45);

	Select(Library::Id::Gamma11, ini, types);
	CheckIs("plain: 900", time(plain), 900);
	CheckIs("BuildTime.Speed=0.5: 450", time(quick), 450);
	CheckIs("the build speed asked too", quick.GetBuildSpeed(), 450);
	CheckIs("BuildTime.Cost=2000: 1,800", time(dear), 1800);
	CheckIs("both: 900", time(both), 900);
	CheckIs("a wall without: halved", wallTime(wall), 45);
	CheckIs("BuildTime.Speed= is final: not halved", wallTime(fast), 90);

	// Half power: gamemd's 1 - 0.5 x penalty, held between Min and Max.
	house.PowerOutput = 50;
	house.PowerDrain = 100;
	CheckIs("half power: 1,800", time(plain), 1800);
	CheckIs("LowPowerPenalty=0.5: factor 0.75, 1,200", time(hardy), 1200);
	CheckIs("MinLowPower=0.8: held there", time(floor), static_cast<int>(900.0 / static_cast<double>(0.8f)));
	CheckIs("MaxLowPower=0.75: held there", time(ceiling), 1200);
	house.PowerOutput = 0;
	house.PowerDrain = 0;

	house.NumWarFactories = 3;
	CheckIs("three factories, rules 1.0: 900", time(plain), 900);
	CheckIs("MultipleFactory=0.5: halved twice", time(many), 225);
	house.NumWarFactories = 1;

	Library::Clear();
	rules.BuildSpeed = speed;
}

void TestAnimDamage()
{
	RulesClass & rules = *RulesClass::Instance;
	WarheadTypeClass * const flame = rules.FlameDamage2;
	WarheadTypeClass & fire = *new WarheadTypeClass("G11AFIRE"); // kept
	rules.FlameDamage2 = &fire;
	AnimTypeClass & slow = *new AnimTypeClass; // kept
	std::strcpy(slow.ID, "G11ASLOW");
	slow.Damage = 10.0;
	AnimTypeClass & quick = *new AnimTypeClass; // kept
	std::strcpy(quick.ID, "G11AQUICK");
	quick.Damage = 10.0;
	AnimTypeClass & armed = *new AnimTypeClass; // kept
	std::strcpy(armed.ID, "G11AARMED");
	armed.Damage = 10.0;
	AnimTypeClass & lost = *new AnimTypeClass; // kept
	std::strcpy(lost.ID, "G11ALOST");
	lost.Damage = 10.0;
	WeaponTypeClass & bare = *new WeaponTypeClass("G11ABARE"); // kept: no Projectile=
	(void)bare;
	CCINIClass ini;
	ini.WriteString("G11ASLOW", "Damage.Delay", "3");
	ini.WriteString("G11AARMED", "Weapon", "G11ABARE");
	ini.WriteString("G11ALOST", "Weapon", "G11ANOWHERE");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		for (AnimTypeClass * type : {&slow, &quick, &armed, &lost}) {
			Library::Read_Anim_Type(type, &ini);
		}
	};

	Struck victim;
	Place(victim, Centre(5, 5));
	CellClass * const cell = MapClass::Instance.GetCellAt(CellStruct{5, 5});
	ObjectClass * const first = cell->FirstObject;
	victim.NextObject = nullptr;
	cell->FirstObject = &victim;
	AnimClass * const anim = new AnimClass(&slow, Centre(5, 5), 0, 1, 0x600u, 0, false); // kept
	AnimClass * const plain = new AnimClass(&quick, Centre(5, 5), 0, 1, 0x600u, 0, false); // kept
	anim->Location = Centre(5, 5);
	plain->Location = Centre(5, 5);

	read(Library::Id::Gamma10);
	Check("gamma10: gamemd's", !Library::Gamma11::Delayed_Damage(anim) && blows.empty());

	read(Library::Id::Gamma11);
	Check("no delay: gamemd's", !Library::Gamma11::Delayed_Damage(plain) && blows.empty());
	int dealt = 0;
	for (int frame = 0; frame < 7; ++frame) {
		Check("Damage.Delay=3: taken over", Library::Gamma11::Delayed_Damage(anim));
		dealt = static_cast<int>(blows.size());
		if (frame == 0) {
			Check("the first frame deals at once", dealt == 1 && blows[0].Damage == 10 && blows[0].Warhead == &fire);
		}
	}
	CheckIs("frames 0, 3 and 6", dealt, 3);
	blows.clear();
	slow.Damage = 0.5;
	Check("Damage below 1: gamemd's", !Library::Gamma11::Delayed_Damage(anim) && blows.empty());
	slow.Damage = 10.0;

	AnimClass * const shooter = new AnimClass(&armed, Centre(5, 5), 0, 1, 0x600u, 0, false); // kept
	AnimClass * const stray = new AnimClass(&lost, Centre(5, 5), 0, 1, 0x600u, 0, false); // kept
	Check("a weapon without Projectile=: the warhead's way", !Library::Gamma11::Anim_Weapon(shooter, 10, Centre(5, 5)));
	Check("an unknown weapon: the warhead's way", !Library::Gamma11::Anim_Weapon(stray, 10, Centre(5, 5)));
	Check("no Weapon=: the warhead's way", !Library::Gamma11::Anim_Weapon(plain, 10, Centre(5, 5)));

	Library::Clear();
	cell->FirstObject = first;
	rules.FlameDamage2 = flame;
	blows.clear();
}

} // namespace

int main()
{
	static World world;
	TestBuildTime();
	TestAnimDamage();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
