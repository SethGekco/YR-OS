// Library Gamma 9 (Ares 0.D): IronCurtainFlash= and IronCurtain.Flash=,
// Temporal.HealthFactor=, and the death bombs' keys (IvanBomb.DeathBomb=,
// .DeathBombOnAllies=, .CanDetonateDeathBomb=, .DetonateOnSell=). The
// hooks (TechnoClass::ReceiveDamage's flash, TemporalClass::Fire and
// Update, BombListClass::Plant, the detonate cursor, Gamma 2's Sold_Bomb)
// and Abductor.Temporal= are checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "bomb/bombclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

// A techno whose weapon at work is `Primary`.
class Armed : public FakeTechno
{
public:
	WeaponStruct Primary{};

	WeaponStruct * GetWeapon(int) override { return &Primary; }
	int SelectWeapon(AbstractClass *) const override { return 0; }
};

void TestFlash()
{
	WarheadTypeClass & dark = *new WarheadTypeClass("G9WDARK"); // kept
	WarheadTypeClass & plain = *new WarheadTypeClass("G9WPLAIN"); // kept
	CCINIClass rules;
	rules.WriteString("G9WDARK", "IronCurtain.Flash", "no");
	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Read_Warhead_Type(&dark, &rules);
	Check("gamma8: the flash", Library::Gamma9::Curtain_Flash(&dark));
	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_Warhead_Type(&dark, &rules);
	Library::Read_Warhead_Type(&plain, &rules);
	Check("gamma9: IronCurtain.Flash=no", !Library::Gamma9::Curtain_Flash(&dark));
	Check("gamma9: the default, yes", Library::Gamma9::Curtain_Flash(&plain));
	rules.WriteString("AudioVisual", "IronCurtainFlash", "no");
	rules.WriteString("G9WDARK", "IronCurtain.Flash", "yes");
	Library::Read_General(&rules);
	Library::Read_Warhead_Type(&dark, &rules);
	Check("gamma9: IronCurtainFlash=no, the default", !Library::Gamma9::Curtain_Flash(&plain));
	Check("gamma9: the warhead's own over it", Library::Gamma9::Curtain_Flash(&dark));
	Library::Clear();
	Check("cleared", Library::Gamma9::Curtain_Flash(&plain));
}

void TestWarp()
{
	WarheadTypeClass & warp = *new WarheadTypeClass("G9WWARP"); // kept
	WarheadTypeClass & over = *new WarheadTypeClass("G9WOVER"); // kept
	WeaponTypeClass & gun = *new WeaponTypeClass; // kept
	std::strcpy(gun.ID, "G9WGUN");
	gun.Warhead = &warp;
	CCINIClass rules;
	rules.WriteString("G9WWARP", "Temporal.HealthFactor", "0.5");
	rules.WriteString("G9WOVER", "Temporal.HealthFactor", "3");
	Armed owner;
	owner.Primary.WeaponType = &gun;
	UnitTypeClass & tankType = *new UnitTypeClass("G9WTANK"); // kept
	tankType.Strength = 400;
	FakeUnit tank;
	tank.Type = &tankType;
	tank.Health = 100; // a quarter

	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Read_Warhead_Type(&warp, &rules);
	Check("gamma8: Strength x 10", Library::Gamma9::Warp_Remaining(&owner, &tank, 4000) == 4000);
	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_Warhead_Type(&warp, &rules);
	Library::Read_Warhead_Type(&over, &rules);
	Check("gamma9: half of three quarters lost", Library::Gamma9::Warp_Remaining(&owner, &tank, 4000) == 2500);
	tank.Health = 400;
	Check("gamma9: full health, the full warp", Library::Gamma9::Warp_Remaining(&owner, &tank, 4000) == 4000);
	gun.Warhead = &over;
	tank.Health = 0;
	Check("gamma9: a factor above 1 read as 1", Library::Gamma9::Warp_Remaining(&owner, &tank, 4000) == 0);
	gun.Warhead = nullptr;
	Check("gamma9: no warhead, the warp", Library::Gamma9::Warp_Remaining(&owner, &tank, 4000) == 4000);
	Library::Clear();
}

void TestBombs()
{
	WeaponTypeClass & death = *new WeaponTypeClass; // kept
	std::strcpy(death.ID, "G9WDEATH");
	WeaponTypeClass & timed = *new WeaponTypeClass; // kept
	std::strcpy(timed.ID, "G9WTIMED");
	CCINIClass rules;
	rules.WriteString("G9WDEATH", "IvanBomb.DeathBomb", "yes");
	rules.WriteString("G9WDEATH", "IvanBomb.CanDetonateDeathBomb", "no");
	rules.WriteString("G9WDEATH", "IvanBomb.DetonateOnSell", "no");
	rules.WriteString("G9WTIMED", "IvanBomb.DeathBombOnAllies", "yes");
	static HouseTypeClass country;
	HouseClass & mine = *new HouseClass; // kept
	HouseClass & theirs = *new HouseClass; // kept
	mine.Type = &country;
	theirs.Type = &country;
	mine.ArrayIndex = 0;
	theirs.ArrayIndex = 1;
	mine.Allies = 0;
	theirs.Allies = 0;
	FakeUnit enemy;
	enemy.Owner = &theirs;
	FakeUnit friendly;
	friendly.Owner = &mine;

	auto plant = [&](WeaponTypeClass & weapon, ObjectClass & target) {
		BombClass * const bomb = new BombClass; // kept: forgotten below
		bomb->OwnerHouse = &mine;
		bomb->Target = &target;
		bomb->DeathBomb = 0;
		Library::Gamma1::Note_Bomb_Weapon(&weapon);
		Library::Gamma1::Arm_Bomb(bomb);
		Library::Gamma1::Note_Bomb_Weapon(nullptr);
		return bomb;
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Read_Weapon_Type(&death, &rules);
	BombClass * const before = plant(death, enemy);
	Check("gamma8: a timed bomb", before->DeathBomb == 0);
	Check("gamma8: the rules' detonation", Library::Gamma1::Bomb_Can_Detonate_Death(before, true));
	Check("gamma8: goes off when sold", Library::Gamma1::Bomb_Detonates_On_Sell(before));
	Library::Gamma1::Forget_Bombs();

	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_Weapon_Type(&death, &rules);
	Library::Read_Weapon_Type(&timed, &rules);
	BombClass * const onEnemy = plant(death, enemy);
	Check("gamma9: DeathBomb=, a death bomb on an enemy", onEnemy->DeathBomb == 1);
	Check("gamma9: not detonated at will", !Library::Gamma1::Bomb_Can_Detonate_Death(onEnemy, true));
	Check("gamma9: disarmed when sold", !Library::Gamma1::Bomb_Detonates_On_Sell(onEnemy));
	BombClass * const onFriend = plant(death, friendly);
	Check("gamma9: DeathBomb= only, timed on an ally", onFriend->DeathBomb == 0);
	BombClass * const allied = plant(timed, friendly);
	Check("gamma9: DeathBombOnAllies=, a death bomb on an ally", allied->DeathBomb == 1);
	Check("gamma9: not given, the rules'", Library::Gamma1::Bomb_Can_Detonate_Death(allied, true)
		&& Library::Gamma1::Bomb_Detonates_On_Sell(allied));
	BombClass * const timedEnemy = plant(timed, enemy);
	Check("gamma9: DeathBombOnAllies= only, timed on an enemy", timedEnemy->DeathBomb == 0);
	Library::Gamma1::Forget_Bombs();
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestFlash();
	TestWarp();
	TestBombs();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
