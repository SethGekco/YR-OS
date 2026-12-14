// Library Gamma 7 (Ares 0.A, 0.B): ProtectedDriver.MinHealth=,
// DeathWeapon.Suppress=, .SuppressVehicles=, .SuppressInfantry= and the
// SelfHealing.* keys, as the library reads and answers them. The hooks
// (Gamma2::Kill_Driver, TechnoClass::ReceiveDamage's death weapon and
// FireDeathWeapon, ShouldSelfHealOneStep and the step in
// TechnoClass::Update) are checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	UnitTypeClass & mammoth = *new UnitTypeClass("G7UNMAMMOTH"); // kept
	UnitTypeClass & truck = *new UnitTypeClass("G7UNTRUCK");     // kept
	UnitTypeClass & demo = *new UnitTypeClass("G7UNDEMO");       // kept
	InfantryTypeClass & ivan = *new InfantryTypeClass("G7UNIVAN"); // kept
	WarheadTypeClass & quiet = *new WarheadTypeClass("G7UNQUIET");  // kept
	WarheadTypeClass & soft = *new WarheadTypeClass("G7UNSOFT");    // kept
	WarheadTypeClass & loud = *new WarheadTypeClass("G7UNLOUD");    // kept
	mammoth.Strength = 600;
	truck.Strength = 200;
	CCINIClass rules;
	rules.WriteString("G7UNMAMMOTH", "SelfHealing.Max", "50%");
	rules.WriteString("G7UNMAMMOTH", "SelfHealing.EliteMax", "75%");
	rules.WriteString("G7UNMAMMOTH", "SelfHealing.Amount", "5");
	rules.WriteString("G7UNMAMMOTH", "SelfHealing.VeteranAmount", "-3");
	rules.WriteString("G7UNMAMMOTH", "SelfHealing.Rate", "0.1");
	rules.WriteString("G7UNTRUCK", "ProtectedDriver.MinHealth", "25%");
	rules.WriteString("G7UNQUIET", "DeathWeapon.Suppress", "g7undemo");
	rules.WriteString("G7UNSOFT", "DeathWeapon.SuppressInfantry", "yes");
	auto const read = [&]() {
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&mammoth, &truck, &demo, &ivan}) {
			Library::Read_Techno_Type(type, &rules);
		}
		for (WarheadTypeClass * warhead : {&quiet, &soft, &loud}) {
			Library::Read_Warhead_Type(warhead, &rules);
		}
	};
	FakeUnit tank;
	tank.Type = &mammoth;
	FakeUnit car;
	car.Type = &demo;
	FakeInfantry man;
	man.Type = &ivan;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	tank.Health = 100;
	CheckIs("gamma6: one hit point", Library::Gamma7::Self_Healed(&tank, 101), 101);
	Check("gamma6: the rules' rate", Library::Gamma7::Self_Heal_Rate(&tank, 0.25) == 0.25);
	Check("gamma6: a protected driver", Library::Gamma7::Driver_Min_Health(&truck, true) == 0.0);
	Check("gamma6: a plain one", Library::Gamma7::Driver_Min_Health(&truck, false) == 1.0);
	Library::Gamma7::Set_Killing_Warhead(&quiet);
	Check("gamma6: the death weapon fires", !Library::Gamma7::Death_Weapon_Suppressed(&car));
	Library::Gamma7::Set_Killing_Warhead(nullptr);

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read();
	double const rate = Library::Gamma7::Self_Heal_Rate(&tank, 0.25);
	Check("gamma7: SelfHealing.Rate=", rate > 0.0999 && rate < 0.1001);
	tank.Health = 100;
	CheckIs("gamma7: SelfHealing.Amount=", Library::Gamma7::Self_Healed(&tank, 101), 105);
	tank.Health = 298;
	CheckIs("gamma7: held at SelfHealing.Max=", Library::Gamma7::Self_Healed(&tank, 299), 300);
	tank.Health = 300;
	CheckIs("gamma7: no further", Library::Gamma7::Self_Healed(&tank, 301), 300);
	tank.Veterancy.SetElite(true);
	CheckIs("gamma7: SelfHealing.EliteMax= read after the base", Library::Gamma7::Self_Healed(&tank, 301), 305);
	tank.Health = 448;
	CheckIs("gamma7: an elite held at 75%", Library::Gamma7::Self_Healed(&tank, 449), 450);
	tank.Veterancy.SetVeteran(true);
	tank.Health = 100;
	CheckIs("gamma7: a negative amount is 0", Library::Gamma7::Self_Healed(&tank, 101), 100);
	FakeUnit lorry;
	lorry.Type = &truck;
	lorry.Health = 100;
	CheckIs("gamma7: no keys: one hit point", Library::Gamma7::Self_Healed(&lorry, 101), 101);

	Check("gamma7: ProtectedDriver.MinHealth=", Library::Gamma7::Driver_Min_Health(&truck, true) == 0.25
		&& Library::Gamma7::Driver_Min_Health(&truck, false) == 0.25);
	Check("gamma7: protected by default: never", Library::Gamma7::Driver_Min_Health(&demo, true) == 0.0);
	Check("gamma7: else always", Library::Gamma7::Driver_Min_Health(&demo, false) == 1.0);

	Library::Gamma7::Set_Killing_Warhead(&quiet);
	Check("gamma7: DeathWeapon.Suppress=", Library::Gamma7::Death_Weapon_Suppressed(&car));
	Check("gamma7: not for another type", !Library::Gamma7::Death_Weapon_Suppressed(&tank)
		&& !Library::Gamma7::Death_Weapon_Suppressed(&man));
	Library::Gamma7::Set_Killing_Warhead(&soft);
	Check("gamma7: DeathWeapon.SuppressInfantry=", Library::Gamma7::Death_Weapon_Suppressed(&man)
		&& !Library::Gamma7::Death_Weapon_Suppressed(&car));
	Library::Gamma7::Set_Killing_Warhead(&loud);
	Check("gamma7: a plain warhead", !Library::Gamma7::Death_Weapon_Suppressed(&car));
	Library::Gamma7::Set_Killing_Warhead(nullptr);
	Check("gamma7: no killing blow", !Library::Gamma7::Death_Weapon_Suppressed(&car));

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
