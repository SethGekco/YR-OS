// Library Gamma 6 (Ares 0.8): a berserk unit's reload times [TechnoType]
// Berserk.ROFMultiplier= or [CombatDamage] BerserkROFMultiplier= (0.5,
// gamemd's half); [Weapon] ApplyDamage= decides whether a weapon deals its
// Damage (no for IsSonic=yes or UseFireParticles=yes, yes otherwise). The
// hooks (TechnoClass::Fire's reload and damage) are checked by the code
// review.

#include "w12n_common.h"
#include "fakes.h"

#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestBerserk()
{
	UnitTypeClass & calm = *new UnitTypeClass("G6CALMTYPE"); // kept
	UnitTypeClass & wild = *new UnitTypeClass("G6WILDTYPE"); // kept
	FakeUnit plain;
	plain.Type = &calm;
	FakeUnit mad;
	mad.Type = &wild;
	CCINIClass ini;
	ini.WriteString("G6WILDTYPE", "Berserk.ROFMultiplier", "0.25");
	CCINIClass global;
	global.WriteString("CombatDamage", "BerserkROFMultiplier", "0.8");

	Library::Clear();
	Library::Read_Techno_Type(&wild, &ini);
	Check("gamemd: half", Library::Gamma6::Berserk_ROF(&mad, 61) == 30);
	Library::Select(Library::Id::Gamma6);
	CCINIClass empty;
	Library::Read_General(&empty);
	Library::Read_Techno_Type(&calm, &ini);
	Library::Read_Techno_Type(&wild, &ini);
	Check("gamma6: the default 0.5", Library::Gamma6::Berserk_ROF(&plain, 61) == 30);
	Check("gamma6: Berserk.ROFMultiplier=", Library::Gamma6::Berserk_ROF(&mad, 60) == 15);
	Library::Read_General(&global);
	Check("gamma6: BerserkROFMultiplier=", Library::Gamma6::Berserk_ROF(&plain, 60) == 48
		&& Library::Gamma6::Berserk_ROF(&mad, 60) == 15);
	Library::Clear();
}

void TestApplyDamage()
{
	WeaponTypeClass & sonic = *new WeaponTypeClass("G6SONIC"); // kept
	sonic.IsSonic = true;
	WeaponTypeClass & flame = *new WeaponTypeClass("G6FLAME"); // kept
	flame.UseFireParticles = true;
	WeaponTypeClass & gun = *new WeaponTypeClass("G6PLAINGUN"); // kept
	WeaponTypeClass & dud = *new WeaponTypeClass("G6DUD"); // kept
	CCINIClass ini;
	ini.WriteString("G6SONIC", "ApplyDamage", "yes");
	ini.WriteString("G6DUD", "ApplyDamage", "no");

	Library::Clear();
	Library::Read_Weapon_Type(&sonic, &ini);
	Check("gamemd: special weapons deal none", Library::Gamma6::No_Damage(&sonic) && Library::Gamma6::No_Damage(&flame)
		&& !Library::Gamma6::No_Damage(&gun));
	Library::Select(Library::Id::Gamma6);
	for (WeaponTypeClass * weapon : {&sonic, &flame, &gun, &dud}) {
		Library::Read_Weapon_Type(weapon, &ini);
	}
	Check("gamma6: ApplyDamage=yes on a sonic weapon", !Library::Gamma6::No_Damage(&sonic));
	Check("gamma6: not given, the defaults", Library::Gamma6::No_Damage(&flame) && !Library::Gamma6::No_Damage(&gun));
	Check("gamma6: ApplyDamage=no", Library::Gamma6::No_Damage(&dud));
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestBerserk();
	TestApplyDamage();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
