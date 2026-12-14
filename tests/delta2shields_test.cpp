// Library Delta 2 (Phobos 0.2 to 0.2.2.2), batch d: shields. The types
// read ([ShieldTypes], ShieldType=, the warhead keys), a blow absorbed,
// a break with what passes it (and AbsorbOverDamage=), PenetratesShield=
// and BreaksShield=, healing, an offline shield, the armor aimed at,
// self-healing and the respawn, a conversion's share, and none without
// the series. The hooks (TechnoClass::ReceiveDamage, Update, the
// destructor, DrawHealthBar, the armor sites, the deploy and undeploy)
// are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "ini/cciniclass.h"
#include "library/delta2.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void Place(FakeUnit & unit, UnitTypeClass & type)
{
	unit.Type = &type;
	unit.IsAlive = true;
	unit.IsOnMap = true;
	unit.InLimbo = false;
	unit.Health = 100;
}

void TestShields()
{
	UnitTypeClass & tank = *new UnitTypeClass("D2STANK");   // kept
	UnitTypeClass & spare = *new UnitTypeClass("D2SSPARE"); // kept
	UnitTypeClass & big = *new UnitTypeClass("D2SBIG");     // kept
	UnitTypeClass & bare = *new UnitTypeClass("D2SBARE");   // kept
	WarheadTypeClass & gun = *new WarheadTypeClass("D2SGUN");       // kept
	WarheadTypeClass & pierce = *new WarheadTypeClass("D2SPIERCE"); // kept
	WarheadTypeClass & smash = *new WarheadTypeClass("D2SSMASH");   // kept
	CCINIClass ini;
	ini.WriteString("ShieldTypes", "0", "D2SHIELD");
	ini.WriteString("ShieldTypes", "1", "D2SPONGE");
	ini.WriteString("D2SHIELD", "Strength", "100");
	ini.WriteString("D2SHIELD", "Armor", "heavy");
	ini.WriteString("D2SHIELD", "Powered", "yes");
	ini.WriteString("D2SHIELD", "Respawn", "0.5");
	ini.WriteString("D2SPONGE", "Strength", "100");
	ini.WriteString("D2SPONGE", "AbsorbOverDamage", "yes");
	ini.WriteString("D2SPONGE", "SelfHealing", "10");
	ini.WriteString("D2SBIGS", "Strength", "200");
	ini.WriteString("D2STANK", "ShieldType", "D2SHIELD");
	ini.WriteString("D2SSPARE", "ShieldType", "D2SPONGE");
	ini.WriteString("D2SBIG", "ShieldType", "D2SBIGS");
	ini.WriteString("D2SPIERCE", "PenetratesShield", "yes");
	ini.WriteString("D2SSMASH", "BreaksShield", "yes");

	auto read = [&]() {
		Library::Delta2::Read_Shield_Types(&ini);
		for (UnitTypeClass * type : {&tank, &spare, &big, &bare}) {
			Library::Read_Techno_Type(type, &ini);
		}
		for (WarheadTypeClass * warhead : {&gun, &pierce, &smash}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
	};

	FakeUnit unit;
	Place(unit, tank);
	Library::Clear();
	read();
	int damage = 30;
	Check("not chosen: no shield", !Library::Delta2::Shield_Takes(&unit, &damage, 0, &gun, false) && damage == 30
		&& Library::Delta2::Shield_Strength(&unit) == -1);

	Library::Select(Library::Id::Delta2);
	read();
	int const heavy = ini.ReadArmorType("D2SHIELD", "Armor", 0);
	int const taken = MapClass::GetTotalDamage(30, &gun, Library::Delta2::Armor_Of(&unit, tank.Armor, &gun), 0);
	damage = 30;
	Check("absorbed", Library::Delta2::Shield_Takes(&unit, &damage, 0, &gun, false) && damage == 0
		&& Library::Delta2::Shield_Strength(&unit) == 100 - taken);
	Check("the shield's armor aimed at", Library::Delta2::Armor_Of(&unit, tank.Armor, &gun) == heavy && heavy != tank.Armor);
	Check("piercing aims at the techno", Library::Delta2::Armor_Of(&unit, tank.Armor, &pierce) == tank.Armor);
	damage = 30;
	Check("PenetratesShield: the techno's", !Library::Delta2::Shield_Takes(&unit, &damage, 0, &pierce, false) && damage == 30);
	damage = -10;
	int const before = Library::Delta2::Shield_Strength(&unit);
	Check("healing the shield", Library::Delta2::Shield_Takes(&unit, &damage, 0, &gun, false) && damage == 0
		&& Library::Delta2::Shield_Strength(&unit) > before);
	damage = 30;
	Check("ignoring defenses: the techno's", !Library::Delta2::Shield_Takes(&unit, &damage, 0, &gun, true) && damage == 30);

	// A break: what passes goes on.
	int const left = Library::Delta2::Shield_Strength(&unit);
	int const blow = 1000;
	int const dealt = MapClass::GetTotalDamage(blow, &gun, Library::Delta2::Armor_Of(&unit, tank.Armor, &gun), 0);
	damage = blow;
	bool const absorbed = Library::Delta2::Shield_Takes(&unit, &damage, 0, &gun, false);
	Check("broken: the rest goes on", !absorbed && Library::Delta2::Shield_Strength(&unit) == 0
		&& damage == static_cast<int>(static_cast<long long>(blow) * (dealt - left) / dealt));
	damage = 30;
	Check("broken: no shield", !Library::Delta2::Shield_Takes(&unit, &damage, 0, &gun, false) && damage == 30);
	Check("broken: the type's armor", Library::Delta2::Armor_Of(&unit, tank.Armor, &gun) == tank.Armor);
	Library::Delta2::Update_Shield(&unit);
	Check("respawned at half", Library::Delta2::Shield_Strength(&unit) == 50);

	// EMP: offline (Powered=).
	unit.EMPLockRemaining = 10;
	Library::Delta2::Update_Shield(&unit);
	damage = 30;
	Check("offline: the techno's", !Library::Delta2::Shield_Takes(&unit, &damage, 0, &gun, false) && damage == 30);
	unit.EMPLockRemaining = 0;
	Library::Delta2::Update_Shield(&unit);

	// BreaksShield=.
	damage = 1;
	Library::Delta2::Shield_Takes(&unit, &damage, 0, &smash, false);
	Check("BreaksShield: broken", Library::Delta2::Shield_Strength(&unit) == 0);

	// AbsorbOverDamage=, SelfHealing= of 10 at once.
	FakeUnit sponge;
	Place(sponge, spare);
	damage = 1000;
	Check("absorbs what passes", Library::Delta2::Shield_Takes(&sponge, &damage, 0, &gun, false) && damage == 0
		&& Library::Delta2::Shield_Strength(&sponge) == 0);
	FakeUnit healer;
	Place(healer, spare);
	damage = 50;
	Library::Delta2::Shield_Takes(&healer, &damage, 0, &gun, false);
	int const hurt = Library::Delta2::Shield_Strength(&healer);
	Library::Delta2::Update_Shield(&healer);
	Check("self-healing 10", Library::Delta2::Shield_Strength(&healer) == (hurt + 10 < 100 ? hurt + 10 : 100));

	// A conversion keeps the share.
	FakeUnit from;
	Place(from, spare);
	damage = 50;
	Library::Delta2::Shield_Takes(&from, &damage, 0, &gun, false);
	double const share = Library::Delta2::Shield_Strength(&from) / 100.0;
	FakeUnit into;
	Place(into, big);
	Library::Delta2::Convert_Shield(&from, &into);
	Library::Delta2::Update_Shield(&into);
	Check("the share converted", Library::Delta2::Shield_Strength(&into) == static_cast<int>(share * 200));
	FakeUnit plain;
	Place(plain, bare);
	Check("no shield type: none", Library::Delta2::Shield_Strength(&plain) == -1);

	Library::Delta2::Forget_Shield(&unit);
	Check("forgotten", Library::Delta2::Shield_Strength(&unit) == -1);
	for (FakeUnit * each : {&unit, &sponge, &healer, &from, &into, &plain}) {
		Library::Delta2::Forget_Shield(each);
	}
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestShields();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
