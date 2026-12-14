// Library Gamma 6 (Ares 0.6): spawners in the air (a spawn starts from a
// carrier in the air and finds its way back to it) and the spawn shares of
// experience, Experience.SpawnOwnerModifier= and Experience.SpawnModifier=
// (Gamma 2's Share_Experience). The hooks (AircraftClass::Unlimbo, the
// spawn manager's send home) are checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
#include <cstdio>
#include <initializer_list>

using namespace W10a;

namespace {

// A carrier the test puts in the air.
class Hover : public FakeUnit
{
public:
	bool IsInAir() const override { return Flying; }
	bool Flying = true;
};

bool Near(float value, double expected)
{
	return std::fabs(value - expected) < 1e-4;
}

void Read(CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types)
{
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
}

void TestAir()
{
	AircraftTypeClass & hornet = *new AircraftTypeClass("G6HORNET"); // kept
	AircraftTypeClass & rocket = *new AircraftTypeClass("G6ROCKET"); // kept
	rocket.MissileSpawn = true;
	UnitTypeClass & balloon = *new UnitTypeClass("G6BALLOON"); // kept
	Hover carrier;
	carrier.Type = &balloon;
	carrier.Location = CoordStruct{5 * 256 + 128, 6 * 256 + 128, 800};
	FakeAircraft spawn;
	spawn.Type = &hornet;
	spawn.SpawnOwner = &carrier;

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	Check("gamma5: on the ground first", !Library::Gamma6::Launch_From_Carrier(&spawn));
	Check("gamma5: home is the carrier", Library::Gamma6::Home_Cell(&carrier) == nullptr);

	Library::Select(Library::Id::Gamma6);
	Check("air: from the carrier", Library::Gamma6::Launch_From_Carrier(&spawn));
	Check("air: home through its cell", Library::Gamma6::Home_Cell(&carrier) == MapClass::Instance.GetCellAt(CellStruct{5, 6}));
	spawn.Type = &rocket;
	Check("air: not a missile", !Library::Gamma6::Launch_From_Carrier(&spawn));
	spawn.Type = &hornet;
	carrier.Flying = false;
	Check("ground: gamemd's launch", !Library::Gamma6::Launch_From_Carrier(&spawn));
	Check("ground: home is the carrier", Library::Gamma6::Home_Cell(&carrier) == nullptr);
	spawn.SpawnOwner = nullptr;
	Check("no carrier: gamemd's", !Library::Gamma6::Launch_From_Carrier(&spawn));
	Library::Clear();
}

void TestExperience()
{
	double const ratio = RulesClass::Instance->VeteranRatio;
	double const cap = RulesClass::Instance->VeteranCap;
	RulesClass::Instance->VeteranRatio = 2.0;
	RulesClass::Instance->VeteranCap = 2.0;
	UnitTypeClass & tank = *new UnitTypeClass("G6XTANK"); // kept
	tank.Cost = 1000;
	tank.Trainable = true;
	UnitTypeClass & ship = *new UnitTypeClass("G6XSHIP"); // kept
	ship.Cost = 1000;
	ship.Trainable = true;
	UnitTypeClass & psychic = *new UnitTypeClass("G6XMIND"); // kept
	psychic.Cost = 1000;
	psychic.Trainable = true;
	AircraftTypeClass & plane = *new AircraftTypeClass("G6XPLANE"); // kept
	plane.Cost = 1000;
	plane.Trainable = true;
	CCINIClass ini;
	ini.WriteString("G6XSHIP", "Experience.SpawnOwnerModifier", "40%");
	ini.WriteString("G6XSHIP", "Experience.SpawnModifier", "60%");
	ini.WriteString("G6XSHIP", "Experience.MindControlVictimModifier", "50%");
	HouseClass & home = *new HouseClass; // kept
	home.Type = new HouseTypeClass("G6XHOME");
	HouseClass & foe = *new HouseClass; // kept
	foe.Type = new HouseTypeClass("G6XFOE");
	FakeUnit victim;
	victim.Type = &tank;
	victim.Owner = &foe;
	FakeUnit carrier;
	carrier.Type = &ship;
	carrier.Owner = &home;
	FakeUnit master;
	master.Type = &psychic;
	master.Owner = &home;
	FakeAircraft spawn;
	spawn.Type = &plane;
	spawn.Owner = &home;
	spawn.SpawnOwner = &carrier;
	auto const reset = [&]() {
		spawn.Veterancy.Veterancy = 0.0f;
		carrier.Veterancy.Veterancy = 0.0f;
		master.Veterancy.Veterancy = 0.0f;
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	Read(ini, {&tank, &ship, &psychic, &plane});
	Library::Gamma2::Share_Experience(&victim, &spawn, 1000);
	Check("gamma5: all the spawn's", Near(spawn.Veterancy.Veterancy, 0.5) && carrier.Veterancy.Veterancy == 0.0f);
	reset();

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Read(ini, {&tank, &ship, &psychic, &plane});
	Check("share: handled", Library::Gamma2::Share_Experience(&victim, &spawn, 1000));
	Check("share: the spawn 60%", Near(spawn.Veterancy.Veterancy, 0.3));
	Check("share: the carrier 40%", Near(carrier.Veterancy.Veterancy, 0.2));
	reset();

	carrier.MindControlledBy = &master;
	Library::Gamma2::Share_Experience(&victim, &spawn, 1000);
	Check("controlled: the spawn 60% of 50%", Near(spawn.Veterancy.Veterancy, 0.15));
	Check("controlled: the carrier 40% of 50%", Near(carrier.Veterancy.Veterancy, 0.1));
	Check("controlled: the controller's 0% default", master.Veterancy.Veterancy == 0.0f);
	carrier.MindControlledBy = nullptr;
	reset();

	ship.Trainable = false;
	Library::Gamma2::Share_Experience(&victim, &spawn, 1000);
	Check("untrained carrier: all the spawn's", Near(spawn.Veterancy.Veterancy, 0.5) && carrier.Veterancy.Veterancy == 0.0f);
	ship.Trainable = true;
	reset();

	// The defaults: all the spawn's.
	UnitTypeClass & plainShip = *new UnitTypeClass("G6XPLAIN"); // kept
	plainShip.Cost = 1000;
	plainShip.Trainable = true;
	carrier.Type = &plainShip;
	Library::Gamma2::Share_Experience(&victim, &spawn, 1000);
	Check("defaults: all the spawn's", Near(spawn.Veterancy.Veterancy, 0.5) && carrier.Veterancy.Veterancy == 0.0f);

	Library::Clear();
	RulesClass::Instance->VeteranRatio = ratio;
	RulesClass::Instance->VeteranCap = cap;
}

} // namespace

int main()
{
	static World world;
	TestAir();
	TestExperience();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
