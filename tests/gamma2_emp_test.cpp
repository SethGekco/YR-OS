// Library Gamma 2 (Ares 0.2): the EMP's changes. EMP.Modifier=,
// EMP.Threshold=, a 0% Verses, power plants and factories under EMP.

#include "w10a_world.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

// A vehicle the test puts in the air.
class Flier : public FakeUnit
{
public:
	bool IsInAir() const override { return Flying; }
	bool Flying = true;
};

void Ready(FakeUnit & unit, UnitTypeClass & type, int x, int y)
{
	unit.Type = &type;
	unit.Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
	unit.IsAlive = true;
	unit.InLimbo = false;
	unit.Health = 100;
}

void TestKeys()
{
	UnitTypeClass & half = *new UnitTypeClass("G2EHALF"); // kept: types outlive the arrays
	UnitTypeClass & yes = *new UnitTypeClass("G2EYES");
	UnitTypeClass & no = *new UnitTypeClass("G2ENO");
	UnitTypeClass & frames = *new UnitTypeClass("G2EFRAMES");
	UnitTypeClass & air = *new UnitTypeClass("G2EAIR");
	UnitTypeClass & plain = *new UnitTypeClass("G2EPLAIN");
	CCINIClass ini;
	ini.WriteString("G2EHALF", "EMP.Modifier", "50%");
	ini.WriteString("G2EYES", "EMP.Threshold", "yes");
	ini.WriteString("G2ENO", "EMP.Threshold", "No");
	ini.WriteString("G2EFRAMES", "EMP.Threshold", "200");
	ini.WriteString("G2EAIR", "EMP.Threshold", "-100");
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	for (UnitTypeClass * type : {&half, &yes, &no, &frames, &air, &plain}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Check("gamma1: no threshold", Library::Gamma2::Emp_Threshold(&plain) == 0
		&& Library::Gamma2::Emp_Modifier(&half) == 1.0);
	Library::Select(Library::Id::Gamma2);
	for (UnitTypeClass * type : {&half, &yes, &no, &frames, &air, &plain}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Check("EMP.Modifier=50%", Library::Gamma2::Emp_Modifier(&half) == 0.5 && Library::Gamma2::Emp_Modifier(&plain) == 1.0);
	Check("EMP.Threshold= yes, no, frames", Library::Gamma2::Emp_Threshold(&yes) == 1
		&& Library::Gamma2::Emp_Threshold(&no) == 0 && Library::Gamma2::Emp_Threshold(&frames) == 200
		&& Library::Gamma2::Emp_Threshold(&air) == -100);
	Check("EMP.Threshold: inair by default", Library::Gamma2::Emp_Threshold(&plain) == -1);
	Library::Clear();
}

void TestPulse()
{
	WarheadTypeClass & pulse = *new WarheadTypeClass("G2EPULSE");
	pulse.CellSpread = 3.0f;
	pulse.AffectsAllies = true;
	UnitTypeClass & half = *new UnitTypeClass("G2EHALF2");
	UnitTypeClass & plain = *new UnitTypeClass("G2EPLAIN2");
	UnitTypeClass & armored = *new UnitTypeClass("G2EARMOR");
	UnitTypeClass & yes = *new UnitTypeClass("G2EYES2");
	UnitTypeClass & no = *new UnitTypeClass("G2ENO2");
	UnitTypeClass & air = *new UnitTypeClass("G2EAIR2");
	armored.Armor = 3;
	pulse.Verses[3] = 0.0;
	CCINIClass ini;
	ini.WriteString("G2EPULSE", "EMP.Duration", "100");
	ini.WriteString("G2EHALF2", "EMP.Modifier", "50%");
	ini.WriteString("G2EYES2", "EMP.Threshold", "yes");
	ini.WriteString("G2ENO2", "EMP.Threshold", "no");
	ini.WriteString("G2EAIR2", "EMP.Threshold", "-50");

	FakeUnit halved;
	FakeUnit ground;
	FakeUnit hard;
	FakeUnit doomed;
	Flier grounded;
	Flier flying;
	Flier chute;
	Flier steady;
	Flier high;
	Ready(halved, half, 3, 3);
	Ready(ground, plain, 3, 4);
	Ready(hard, armored, 4, 3);
	Ready(doomed, yes, 4, 4);
	Ready(grounded, plain, 2, 3);
	grounded.Flying = false;
	Ready(flying, plain, 2, 4);
	Ready(chute, plain, 3, 2);
	chute.HasParachute = true;
	Ready(steady, no, 4, 2);
	Ready(high, air, 2, 2);
	CoordStruct const hit{3 * 256 + 128, 3 * 256 + 128, 0};

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Library::Read_Warhead_Type(&pulse, &ini);
	for (UnitTypeClass * type : {&half, &plain, &armored, &yes, &no, &air}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Library::Gamma1::Apply_EMP(&pulse, hit, nullptr);
	Check("EMP.Modifier=50%: half the lock", halved.EMPLockRemaining == 50);
	Check("a plain vehicle on the ground: locked", ground.EMPLockRemaining == 100 && ground.DamagesReceived == 0);
	Check("Verses 0%: no EMP", hard.EMPLockRemaining == 0);
	Check("EMP.Threshold=yes: destroyed, defences ignored", doomed.DamagesReceived == 1 && doomed.LastDamage == 100
		&& doomed.LastDamageIgnoredDefenses && doomed.LastDamageWarhead == &pulse);
	Check("inair: on the ground, locked", grounded.EMPLockRemaining == 100 && grounded.DamagesReceived == 0);
	Check("inair: in the air, a crash tried, then destroyed", flying.Crashes == 1 && flying.DamagesReceived == 1);
	Check("inair: parachuting is not in the air", chute.DamagesReceived == 0 && chute.EMPLockRemaining == 100);
	Check("EMP.Threshold=no: never", steady.DamagesReceived == 0 && steady.EMPLockRemaining == 100);
	Check("EMP.Threshold=-50: in the air above 50", high.DamagesReceived == 1);

	// A lock that already ran stacks under cap -1 to the duration only:
	// the threshold is asked of the lock as it stands.
	high.DamagesReceived = 0;
	high.EMPLockRemaining = 0;
	CCINIClass small;
	small.WriteString("G2EPULSE", "EMP.Duration", "40");
	Library::Read_Warhead_Type(&pulse, &small);
	Library::Gamma1::Apply_EMP(&pulse, hit, nullptr);
	Check("EMP.Threshold=-50: 40 frames spare it", high.DamagesReceived == 0 && high.EMPLockRemaining == 40);

	Library::Clear();
	for (FakeUnit * unit : {&halved, &ground, &hard, &doomed, static_cast<FakeUnit *>(&grounded),
			 static_cast<FakeUnit *>(&flying), static_cast<FakeUnit *>(&chute), static_cast<FakeUnit *>(&steady),
			 static_cast<FakeUnit *>(&high)}) {
		unit->EMPLockRemaining = 0;
	}
}

void TestBuildings()
{
	BuildingTypeClass & yard = *new BuildingTypeClass("G2EYARD"); // kept
	yard.Factory = AbstractType::UnitType;
	BuildingTypeClass & dock = *new BuildingTypeClass("G2EDOCK");
	dock.Factory = AbstractType::UnitType;
	dock.Naval = true;
	UnitTypeClass & tank = *new UnitTypeClass("G2ETANK");
	HouseClass & house = *new HouseClass; // kept
	FakeBuilding one;
	FakeBuilding two;
	FakeBuilding naval;
	one.Type = &yard;
	two.Type = &yard;
	naval.Type = &dock;
	for (FakeBuilding * building : {&one, &two, &naval}) {
		building->Owner = &house;
		building->InLimbo = false;
	}
	BuildingClass * items[3] = {&one, &two, &naval};
	LentArray<BuildingClass *> lent(house.Buildings, items, 3);
	FakeUnit made;
	made.Type = &tank;
	FactoryClass * const factory = new FactoryClass;
	factory->Owner = &house;
	factory->Object = &made;

	one.EMPLockRemaining = 10;
	two.EMPLockRemaining = 10;
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: the plant still powers", !Library::Gamma2::Emp_Unpowered(&one));
	Check("gamma1: the factory works", !Library::Gamma2::Factory_Stopped(factory));
	Library::Select(Library::Id::Gamma2);
	Check("gamma2: a plant under EMP gives no power", Library::Gamma2::Emp_Unpowered(&one)
		&& !Library::Gamma2::Emp_Unpowered(&naval));
	Check("every war factory under EMP: stopped", Library::Gamma2::Factory_Stopped(factory));
	two.EMPLockRemaining = 0;
	Check("one at work: not stopped", !Library::Gamma2::Factory_Stopped(factory));
	two.EMPLockRemaining = 10;
	tank.Naval = true;
	Check("a naval unit: the naval yard decides", !Library::Gamma2::Factory_Stopped(factory));
	tank.Naval = false;
	house.RecheckPower = false;
	Library::Gamma2::Emp_Changed(&one);
	Check("the power counted again", house.RecheckPower);
	Library::Clear();

	factory->Object = nullptr;
	factory->Owner = nullptr;
	delete factory;
	for (FakeBuilding * building : {&one, &two, &naval}) {
		building->EMPLockRemaining = 0;
		building->InLimbo = true;
		building->IsOnMap = false;
	}
}

} // namespace

int main()
{
	static World world;
	TestKeys();
	TestPulse();
	TestBuildings();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
