// Library Gamma 9 (Ares 0.D): mechanics and ambulances. May_Heal,
// Heal_Kind and Fire_Kind (any techno the healer's warhead's Verses
// reach), Guards, Healer_Threat and Force_Move. The hooks (the healers'
// GetFireError, MouseOverObject and the threat bits) are checked by the
// code review.

#include "w10a_world.h"
#include "fakes.h"

#include "infantrytype/infantrytypeclass.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

class Armed : public FakeTechno
{
public:
	WeaponStruct Primary{};

	WeaponStruct * GetWeapon(int) override { return &Primary; }
	int SelectWeapon(AbstractClass *) const override { return 0; }
};

void TestHealers()
{
	WarheadTypeClass & mend = *new WarheadTypeClass("G9MMEND"); // kept
	for (double & verse : mend.Verses) {
		verse = 1.0;
	}
	mend.Verses[3] = 0.0; // armor 3: out of reach
	WeaponTypeClass & wrench = *new WeaponTypeClass; // kept
	wrench.Warhead = &mend;
	Armed healer;
	healer.Primary.WeaponType = &wrench;

	UnitTypeClass & tankType = *new UnitTypeClass("G9MTANK"); // kept
	tankType.Armor = 5;
	FakeUnit tank;
	tank.Type = &tankType;
	InfantryTypeClass & robotType = *new InfantryTypeClass("G9MROBOT"); // kept
	robotType.Armor = 3;
	FakeInfantry robot;
	robot.Type = &robotType;

	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Check("gamma8: gamemd's rule", Library::Gamma9::May_Heal(&healer, &tank) == -1);
	Check("gamma8: the stock kind", !Library::Gamma9::Heal_Kind(&healer, &tank, false)
		&& Library::Gamma9::Heal_Kind(&healer, &robot, true));
	Check("gamma8: the stock fire", !Library::Gamma9::Fire_Kind(&healer, &tank, false));
	Check("gamma8: no guard kept", !Library::Gamma9::Guards(0x1A));
	Check("gamma8: the threat as it was", Library::Gamma9::Healer_Threat(0x4008u) == 0x4008u);

	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Check("gamma9: a vehicle the Verses reach", Library::Gamma9::May_Heal(&healer, &tank) == 1);
	Check("gamma9: a soldier out of reach", Library::Gamma9::May_Heal(&healer, &robot) == 0);
	Check("gamma9: nothing to heal", Library::Gamma9::May_Heal(&healer, nullptr) == 0);
	Check("gamma9: the kind by Verses", Library::Gamma9::Heal_Kind(&healer, &tank, false)
		&& !Library::Gamma9::Heal_Kind(&healer, &robot, true));
	Check("gamma9: itself, its kind", Library::Gamma9::Heal_Kind(&healer, &healer, false));
	Check("gamma9: fire by Verses", Library::Gamma9::Fire_Kind(&healer, &tank, false)
		&& !Library::Gamma9::Fire_Kind(&healer, &robot, true));
	healer.Primary.WeaponType = nullptr;
	Check("gamma9: no weapon, no heal", Library::Gamma9::May_Heal(&healer, &tank) == 0);
	Check("gamma9: Guard Area kept", Library::Gamma9::Guards(0x1A) && !Library::Gamma9::Guards(7));
	Check("gamma9: both kinds sought", Library::Gamma9::Healer_Threat(0x4008u) == 0x4018u
		&& Library::Gamma9::Healer_Threat(0x4011u) == 0x4019u);
	Check("gamma9: a non-healer's threat", Library::Gamma9::Healer_Threat(0x108u) == 0x108u);
	Check("gamma9: ignored keys, no force move", !Library::Gamma9::Force_Move(true));
	Library::Clear();
	tank.Type = nullptr;
	robot.Type = nullptr;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestHealers();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
