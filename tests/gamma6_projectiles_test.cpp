// Library Gamma 6 (Ares 0.7): the projectile keys. BallisticScatter.Min=
// and .Max= pick the scatter draw (a key not given keeps gamemd's end of
// it); a Ranged=yes projectile runs out of fuel after its weapon's
// ProjectileRange= (390 cells); PreventScatter= keeps what is hit or
// fired at from scattering. The hooks in TechnoClass::Fire,
// BulletClass::MoveTo and Update, InfantryClass::ReceiveDamage and the two
// fire-at scatters are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestScatter()
{
	RulesClass * const savedRules = RulesClass::Instance;
	static RulesClass rules;
	RulesClass::Instance = &rules;
	rules.BallisticScatter = 512;
	BulletTypeClass & both = *new BulletTypeClass("G6BOTH"); // kept: registered
	BulletTypeClass & low = *new BulletTypeClass("G6LOW"); // kept
	BulletTypeClass & flak = *new BulletTypeClass("G6FLAK"); // kept
	flak.FlakScatter = true;
	BulletTypeClass & plain = *new BulletTypeClass("G6PLAIN"); // kept
	CCINIClass ini;
	ini.WriteString("G6BOTH", "BallisticScatter.Min", "1.5");
	ini.WriteString("G6BOTH", "BallisticScatter.Max", "3");
	ini.WriteString("G6LOW", "BallisticScatter.Max", "4");
	ini.WriteString("G6FLAK", "BallisticScatter.Max", "4");
	Randomizer random(1);
	int draw = -1;

	Library::Clear();
	Library::Read_Bullet_Type(&both, &ini);
	Check("gamemd: no keys read", !Library::Gamma6::Scatter_Draw(&both, random, &draw));

	Library::Select(Library::Id::Gamma6);
	for (BulletTypeClass * type : {&both, &low, &flak, &plain}) {
		Library::Read_Bullet_Type(type, &ini);
	}
	Check("gamma6: no key, gamemd draws", !Library::Gamma6::Scatter_Draw(&plain, random, &draw));
	random.Disabled = true; // RandomRanged yields its minimum
	Check("gamma6: Min= in leptons", Library::Gamma6::Scatter_Draw(&both, random, &draw) && draw == 384);
	Check("gamma6: no Min=, half the global", Library::Gamma6::Scatter_Draw(&low, random, &draw) && draw == 256);
	Check("gamma6: no Min= for flak, 0", Library::Gamma6::Scatter_Draw(&flak, random, &draw) && draw == 0);
	flak.Inviso = true;
	Check("gamma6: flak Inviso, half the global", Library::Gamma6::Scatter_Draw(&flak, random, &draw) && draw == 256);
	random.Disabled = false;
	bool inside = true;
	for (int i = 0; i < 200; ++i) {
		Library::Gamma6::Scatter_Draw(&both, random, &draw);
		inside = inside && draw >= 384 && draw <= 768;
	}
	Check("gamma6: draws between Min= and Max=", inside);
	Library::Clear();
	RulesClass::Instance = savedRules;
}

void TestFuel(World & world)
{
	BulletTypeClass & rocket = *new BulletTypeClass("G6ROCKET"); // kept
	rocket.Ranged = true;
	BulletTypeClass & shell = *new BulletTypeClass("G6SHELL2"); // kept
	WeaponTypeClass & set = *new WeaponTypeClass("G6SET"); // kept
	WeaponTypeClass & unset = *new WeaponTypeClass("G6UNSET"); // kept
	CCINIClass ini;
	ini.WriteString("G6SET", "ProjectileRange", "2");

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Library::Read_Weapon_Type(&set, &ini);
	Library::Read_Weapon_Type(&unset, &ini);
	Check("gamma6: ProjectileRange= in leptons", Library::Gamma6::Projectile_Range(&set) == 512);
	Check("gamma6: the default, 390 cells", Library::Gamma6::Projectile_Range(&unset) == 390 * 256
		&& Library::Gamma6::Projectile_Range(nullptr) == 390 * 256);

	CoordStruct const start = Centre(5, 5);
	TypedFakeBullet bullet;
	bullet.Type = &rocket;
	bullet.WeaponType = &set;
	Place(bullet, start);
	Library::Gamma6::Fuel_Up(&bullet);
	Check("gamma6: fuelled at launch", bullet.Range == 512);
	CoordStruct step{start.X + 300, start.Y, start.Z};
	Check("gamma6: 300 leptons flown, fuel left", !Library::Gamma6::Burn_Fuel(&bullet, step) && bullet.Range == 212);
	Place(bullet, step);
	CoordStruct next{step.X, step.Y + 300, step.Z};
	Check("gamma6: out of fuel", Library::Gamma6::Burn_Fuel(&bullet, next));

	TypedFakeBullet other;
	other.Type = &shell;
	other.WeaponType = &set;
	Place(other, start);
	other.Range = 7;
	Library::Gamma6::Fuel_Up(&other);
	Check("gamma6: not Ranged, untouched", other.Range == 7 && !Library::Gamma6::Burn_Fuel(&other, next)
		&& other.Range == 7);

	Library::Clear();
	bullet.Range = 0;
	Library::Gamma6::Fuel_Up(&bullet);
	Check("gamemd: no fuel", bullet.Range == 0 && !Library::Gamma6::Burn_Fuel(&bullet, next));
	(void)world;
}

void TestPreventScatter()
{
	WarheadTypeClass & calm = *new WarheadTypeClass("G6CALM"); // kept
	WarheadTypeClass & loud = *new WarheadTypeClass("G6LOUD"); // kept
	CCINIClass ini;
	ini.WriteString("G6CALM", "PreventScatter", "yes");
	WeaponTypeClass & gun = *new WeaponTypeClass("G6CALMGUN"); // kept
	gun.Warhead = &calm;
	AircraftTypeClass & type = *new AircraftTypeClass; // kept
	type.Weapon[0].WeaponType = &gun;
	FakeAircraft plane;
	plane.Type = &type;
	UnitTypeClass & tank = *new UnitTypeClass("G6TANK"); // kept
	FakeUnit target;
	target.Type = &tank;
	plane.Target = &target;

	Library::Clear();
	Library::Read_Warhead_Type(&calm, &ini);
	Check("gamemd: scatters", !Library::Gamma6::Prevent_Scatter(&calm) && !Library::Gamma6::Holds_Scatter(&plane));
	Library::Select(Library::Id::Gamma6);
	Library::Read_Warhead_Type(&calm, &ini);
	Library::Read_Warhead_Type(&loud, &ini);
	Check("gamma6: PreventScatter=yes", Library::Gamma6::Prevent_Scatter(&calm));
	Check("gamma6: not given, scatters", !Library::Gamma6::Prevent_Scatter(&loud)
		&& !Library::Gamma6::Prevent_Scatter(nullptr));
	Check("gamma6: the aircraft's weapon holds the scatter", Library::Gamma6::Holds_Scatter(&plane));
	gun.Warhead = &loud;
	Check("gamma6: another warhead scatters", !Library::Gamma6::Holds_Scatter(&plane));
	plane.Target = nullptr;
	Check("gamma6: no target, nothing held", !Library::Gamma6::Holds_Scatter(&plane));
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestScatter();
	TestFuel(world);
	TestPreventScatter();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
