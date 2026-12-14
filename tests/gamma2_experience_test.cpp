// Library Gamma 2 (Ares 0.2): customizable veterancy (Experience.* keys).

#include "w10a_world.h"
#include "fakes.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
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

bool Near(float value, double expected)
{
	return std::fabs(value - expected) < 1e-4;
}

void TestExperience()
{
	double const ratio = RulesClass::Instance->VeteranRatio;
	double const cap = RulesClass::Instance->VeteranCap;
	RulesClass::Instance->VeteranRatio = 2.0;
	RulesClass::Instance->VeteranCap = 2.0;
	UnitTypeClass & tank = *new UnitTypeClass("G2XTANK"); // kept: types outlive the arrays
	tank.Cost = 1000;
	tank.Trainable = true;
	UnitTypeClass & carrier = *new UnitTypeClass("G2XOPEN");
	carrier.Cost = 1000;
	carrier.Trainable = true;
	carrier.OpenTopped = true;
	UnitTypeClass & psychic = *new UnitTypeClass("G2XMIND");
	psychic.Cost = 1000;
	psychic.Trainable = true;
	InfantryTypeClass & soldier = *new InfantryTypeClass("G2XGI");
	soldier.Cost = 1000;
	soldier.Trainable = true;
	CCINIClass ini;
	ini.WriteString("G2XOPEN", "Experience.PassengerModifier", "50%");
	ini.WriteString("G2XOPEN", "Experience.PromotePassengers", "yes");
	ini.WriteString("G2XTANK", "Experience.MindControlVictimModifier", "25%");
	ini.WriteString("G2XMIND", "Experience.MindControlSelfModifier", "50%");
	HouseClass & home = *new HouseClass; // kept
	home.Type = new HouseTypeClass("G2XHOME");
	HouseClass & foe = *new HouseClass;
	foe.Type = new HouseTypeClass("G2XFOE");
	FakeUnit victim;
	victim.Type = &tank;
	victim.Owner = &foe;
	FakeUnit killer;
	killer.Type = &tank;
	killer.Owner = &home;
	FakeUnit transport;
	transport.Type = &carrier;
	transport.Owner = &home;
	FakeInfantry rider;
	rider.Type = &soldier;
	rider.Owner = &home;
	FakeUnit master;
	master.Type = &psychic;
	master.Owner = &home;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Read(ini, {&tank, &carrier, &psychic, &soldier});
	Check("gamma1: gamemd's", !Library::Gamma2::Share_Experience(&victim, &killer, 1000));

	Library::Select(Library::Id::Gamma2);
	Read(ini, {&tank, &carrier, &psychic, &soldier});
	Check("a plain kill: the killer's", Library::Gamma2::Share_Experience(&victim, &killer, 1000)
		&& Near(killer.Veterancy.Veterancy, 0.5));
	killer.Veterancy.Veterancy = 0.0f;
	tank.Trainable = false;
	Library::Gamma2::Share_Experience(&victim, &killer, 1000);
	Check("Trainable=no: nothing", killer.Veterancy.Veterancy == 0.0f);
	tank.Trainable = true;

	// From an open-topped transport: the transport, halved.
	rider.InOpenToppedTransport = true;
	rider.Transporter = &transport;
	Library::Gamma2::Share_Experience(&victim, &rider, 1000);
	Check("the transport's, times PassengerModifier=", Near(transport.Veterancy.Veterancy, 0.25)
		&& rider.Veterancy.Veterancy == 0.0f);
	transport.Veterancy.Veterancy = 2.0f;
	Library::Gamma2::Share_Experience(&victim, &rider, 1000);
	Check("an elite one with PromotePassengers=: the passenger's", Near(rider.Veterancy.Veterancy, 0.25));
	rider.InOpenToppedTransport = false;
	rider.Transporter = nullptr;

	// Mind control: the victim modifier on the killer, the self modifier
	// on the controller.
	killer.MindControlledBy = &master;
	Library::Gamma2::Share_Experience(&victim, &killer, 1000);
	Check("the controlled killer: 25%", Near(killer.Veterancy.Veterancy, 0.125));
	Check("its controller: 50%", Near(master.Veterancy.Veterancy, 0.25));
	killer.MindControlledBy = nullptr;

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	killer.Veterancy.Veterancy = 0.0f;
	master.Veterancy.Veterancy = 0.0f;
	killer.MindControlledBy = &master;
	Library::Gamma2::Share_Experience(&victim, &killer, 1000);
	Check("cleared: the defaults", Near(killer.Veterancy.Veterancy, 0.5) && master.Veterancy.Veterancy == 0.0f);
	killer.MindControlledBy = nullptr;
	Library::Clear();
	RulesClass::Instance->VeteranRatio = ratio;
	RulesClass::Instance->VeteranCap = cap;
}

} // namespace

int main()
{
	static World world;
	TestExperience();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
