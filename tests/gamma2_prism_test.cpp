// Library Gamma 2 (Ares 0.2): Prism forwarding ([BuildingType]
// PrismForwarding= and its keys, the support weapon, Overpowerable=).

#include "w12n_common.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <initializer_list>

using namespace W12n;

namespace {

BuildingTypeClass & Tower(char const * id)
{
	BuildingTypeClass & type = *new BuildingTypeClass(id); // kept: types outlive the arrays
	type.Powered = false;
	type.PoweredSpecial = false;
	return type;
}

void Read(CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types)
{
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
}

void TestNetwork()
{
	BuildingTypeClass & prism = Tower("G2PTOWER");
	BuildingTypeClass & forward = Tower("G2PFWD");
	BuildingTypeClass & attack = Tower("G2PATT");
	WeaponTypeClass & support = *new WeaponTypeClass("G2PSUP"); // kept
	support.Range = 10 * 256;
	support.ROF = 30;
	RulesClass::Instance->PrismType = &prism;
	RulesClass::Instance->PrismSupportMax = 4;
	RulesClass::Instance->PrismSupportModifier = 150;
	RulesClass::Instance->PrismSupportHeight = 400;
	CCINIClass ini;
	ini.WriteString("G2PTOWER", "PrismForwarding.SupportWeapon", "G2PSUP");
	ini.WriteString("G2PTOWER", "PrismForwarding.MaxChainLength", "2");
	ini.WriteString("G2PTOWER", "PrismForwarding.DamageAdd", "10");
	ini.WriteString("G2PTOWER", "PrismForwarding.Targets", "G2PTOWER,G2PATT");
	ini.WriteString("G2PFWD", "PrismForwarding", "forward");
	ini.WriteString("G2PATT", "PrismForwarding", "attack");
	ini.WriteString("G2PATT", "PrismForwarding.SupportWeapon", "G2PSUP");

	HouseClass & house = *new HouseClass; // kept
	house.Type = new HouseTypeClass("G2PHOME"); // kept: a house always has a country
	FakeBuilding master;
	FakeBuilding closeBy;
	FakeBuilding chained;
	FakeBuilding distant;
	FakeBuilding attacker;
	FakeBuilding relay;
	struct Spot
	{
		FakeBuilding * Building;
		BuildingTypeClass * Type;
		int X;
	};
	// The master at 10; one 3 cells off; one 9 cells past that (12 from the
	// master: only through it); one 30 off; an attack-only tower 2 off; a
	// forward-only one far away.
	int id = 7001; // the networks know their towers by UniqueID
	for (Spot const & spot : {Spot{&master, &prism, 10}, Spot{&closeBy, &prism, 13}, Spot{&chained, &prism, 22},
			 Spot{&distant, &prism, 40}, Spot{&attacker, &attack, 8}, Spot{&relay, &forward, 60}}) {
		spot.Building->UniqueID = id++;
		spot.Building->Type = spot.Type;
		spot.Building->Owner = &house;
		Place(*spot.Building, Centre(spot.X, 10));
		spot.Building->HasPower = true;
	}
	BuildingClass * items[6] = {&master, &closeBy, &chained, &distant, &attacker, &relay};
	LentArray<BuildingClass *> lent(BuildingClass::Array, items, 6);
	Unsorted::CurrentFrame = 1000;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Read(ini, {&prism, &forward, &attack});
	Check("gamma1: gamemd's prisms", !Library::Gamma2::Prism_Attack(&master, 0));

	Library::Select(Library::Id::Gamma2);
	Read(ini, {&prism, &forward, &attack});
	Check("forward: fires as any building", !Library::Gamma2::Prism_Attack(&relay, 0) && relay.PrismStage == 0);
	Check("the network enlisted", Library::Gamma2::Prism_Attack(&master, 0));
	Check("the farthest charges at once", chained.PrismStage == 2);
	Check("the nearer waits its turn", closeBy.PrismStage == 0);
	Check("the master waits too", master.PrismStage == 0);
	Check("out of range: not enlisted", distant.PrismStage == 0);
	Check("attack only: supports nothing", attacker.PrismStage == 0);
	Check("busy meanwhile", Library::Gamma2::Prism_Attack(&master, 0) && master.PrismStage == 0);
	Unsorted::CurrentFrame = 1001;
	Check("the next one's turn", !Library::Gamma2::Prism_Update(&closeBy) && closeBy.PrismStage == 2);
	Check("the master still waits", Library::Gamma2::Prism_Update(&master) && master.PrismStage == 0);
	Unsorted::CurrentFrame = 1002;
	Check("the master charges", !Library::Gamma2::Prism_Update(&master) && master.PrismStage == 1);

	Check("the far beam", Library::Gamma2::Prism_Support_Beam(&chained, CoordStruct{0, 0, 0}));
	Check("it rearms for the support weapon's ROF", chained.RearmTimer.TimeLeft == 30);
	Check("its power reached the nearer", closeBy.SupportingPrisms == 1);
	Check("the closeBy beam", Library::Gamma2::Prism_Support_Beam(&closeBy, CoordStruct{0, 0, 0}));
	Check("the master is supported", master.SupportingPrisms == 1 && closeBy.SupportingPrisms == 0);
	TypedFakeBullet bullet;
	bullet.Health = 100;
	bullet.DamageMultiplier = 256;
	Library::Gamma2::Prism_Fired(&master, &bullet);
	Check("both DamageAdd= first", bullet.Health == 120);
	Check("then 100% + 150% + 150%", bullet.DamageMultiplier == 1024);
	Check("the network is gone", master.SupportingPrisms == 0);

	// Again: the supporters rearm, so the master is alone and charges at
	// once.
	master.PrismStage = 0;
	Check("alone", Library::Gamma2::Prism_Attack(&master, 0) && master.PrismStage == 1);
	Library::Gamma2::Prism_Fired(&master, nullptr);

	// A supporter without power when its charge ends adds nothing.
	Unsorted::CurrentFrame = 2000;
	master.PrismStage = 0;
	closeBy.PrismStage = 0;
	chained.PrismStage = 0;
	Library::Gamma2::Prism_Attack(&master, 0);
	Unsorted::CurrentFrame = 2001;
	Library::Gamma2::Prism_Update(&closeBy);
	closeBy.HasPower = false;
	Check("the powerless one's beam", Library::Gamma2::Prism_Support_Beam(&closeBy, CoordStruct{0, 0, 0}));
	Check("adds nothing", master.SupportingPrisms == 0);
	closeBy.HasPower = true;
	Library::Gamma2::Prism_Fired(&master, nullptr);

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Check("cleared: the keys gone", !Library::Gamma2::Prism_Attack(&attacker, 0));
	Library::Clear();
	RulesClass::Instance->PrismType = nullptr;
	RulesClass::Instance->PrismSupportMax = 0;
	RulesClass::Instance->PrismSupportModifier = 0;
	RulesClass::Instance->PrismSupportHeight = 0;
}

} // namespace

int main()
{
	static World world;
	TestNetwork();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
