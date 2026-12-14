// Library Gamma 2 (Ares 0.2): vehicle thieves (VehicleThief= alone,
// VehicleThief.* keys, VehicleThief.Allowed=).

#include "w10a_world.h"
#include "fakes.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>

using namespace W10a;

namespace {

void Read(CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types)
{
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
}

void TestThieves()
{
	InfantryTypeClass & hijacker = *new InfantryTypeClass("G2THIJACK"); // kept: types outlive the arrays
	hijacker.VehicleThief = true;
	InfantryTypeClass & gentle = *new InfantryTypeClass("G2TGENTLE");
	gentle.VehicleThief = true;
	UnitTypeClass & tank = *new UnitTypeClass("G2TTANK");
	UnitTypeClass & locked = *new UnitTypeClass("G2TLOCKED");
	CCINIClass ini;
	ini.WriteString("G2THIJACK", "VehicleThief.OneTime", "yes");
	ini.WriteString("G2THIJACK", "VehicleThief.KillPilots", "1");
	ini.WriteString("G2THIJACK", "VehicleThief.EnterSound", "G2TNOSUCHSOUND");
	ini.WriteString("G2TGENTLE", "VehicleThief.BreakMindControl", "no");
	ini.WriteString("G2TGENTLE", "VehicleThief.KillPilots", "-1");
	ini.WriteString("G2TLOCKED", "VehicleThief.Allowed", "no");
	HouseClass & home = *new HouseClass; // kept
	home.Type = new HouseTypeClass("G2THOME");
	home.ArrayIndex = 1;
	HouseClass & foe = *new HouseClass;
	foe.Type = new HouseTypeClass("G2TFOE");
	foe.ArrayIndex = 2;
	FakeInfantry thief;
	thief.Type = &hijacker;
	thief.Owner = &home;
	FakeInfantry other;
	other.Type = &gentle;
	other.Owner = &home;
	FakeUnit car;
	car.Type = &tank;
	car.Owner = &foe;
	car.UniqueID = 4101;
	FakeUnit safe;
	safe.Type = &locked;
	safe.Owner = &foe;
	safe.UniqueID = 4102;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Read(ini, {&hijacker, &gentle, &tank, &locked});
	Check("gamma1: no test of its own", !Library::Gamma2::Hijackable(&thief, &car)
		&& !Library::Gamma2::Hijack_Refused(&thief, &safe));
	Check("gamma1: the thief's house", Library::Gamma2::Begin_Hijack(&thief, &car) == &home);

	Library::Select(Library::Id::Gamma2);
	Read(ini, {&hijacker, &gentle, &tank, &locked});
	Check("an enemy's vehicle: hijackable", Library::Gamma2::Hijackable(&thief, &car));
	Check("VehicleThief.Allowed=no: refused", Library::Gamma2::Hijack_Refused(&thief, &safe));
	car.Owner = &home;
	Check("a friendly vehicle: refused", Library::Gamma2::Hijack_Refused(&thief, &car));
	car.Owner = &foe;
	Check("a soldier is no vehicle", !Library::Gamma2::Hijackable(&thief, &other));

	// Mind control: BreakMindControl=no refuses; yes drops the link.
	FakeUnit master;
	car.MindControlledBy = &master;
	Check("held, BreakMindControl=no: refused", Library::Gamma2::Hijack_Refused(&other, &car));
	Check("held, BreakMindControl=yes: hijackable", Library::Gamma2::Hijackable(&thief, &car));
	Check("the thief's house", Library::Gamma2::Begin_Hijack(&thief, &car) == &home);
	Check("the vehicle's link dropped", car.MindControlledBy == nullptr);

	Library::Gamma2::Hijacked(&thief, &car);
	Check("OneTime: used up", Library::Gamma2::Thief_Consumed(&car));
	Check("KillPilots=1", Library::Gamma2::Pilots_Killed(&car) == 1);
	Library::Gamma2::Hijacked(&thief, &car);
	Check("two thieves: two killed", Library::Gamma2::Pilots_Killed(&car) == 2);
	Library::Gamma2::Hijacked(&other, &car);
	Check("KillPilots=-1: all", Library::Gamma2::Pilots_Killed(&car) == -1);
	Check("not OneTime: the thief comes out again", !Library::Gamma2::Thief_Consumed(&car));
	Check("another vehicle: none", Library::Gamma2::Pilots_Killed(&safe) == 0 && !Library::Gamma2::Thief_Consumed(&safe));
	Library::Gamma2::Forget_Hijack(&car);
	Check("forgotten at its death", Library::Gamma2::Pilots_Killed(&car) == 0);
	Library::Gamma2::Hijacked(&thief, &car);
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Check("cleared: none", Library::Gamma2::Pilots_Killed(&car) == 0 && !Library::Gamma2::Thief_Consumed(&car));
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestThieves();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
