// Library Gamma 6 (Ares 0.6): the fixes of bugfixes/type1 and type2. The
// hooks (CanBeOccupiedBy, the infantry's MouseOverObject, the vehicle's
// ReceiveDamage, PlayAnim, IsAtBuildLimit, PointerExpired and the bomb
// list, the building's retaliation) are checked by the code review; this
// checks what each answers, in the series and before it.

#include "w12n_common.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/gamma5.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

void TestFixes(World & world)
{
	world.Reset();
	LentRules lent;
	lent.Rules.ConditionRed = 0.25;

	static HouseTypeClass country;
	HouseClass & mine = *new HouseClass; // kept
	mine.ArrayIndex = 3;
	mine.Type = &country;
	HouseClass & theirs = *new HouseClass; // kept
	theirs.ArrayIndex = 4;
	theirs.Type = &country;

	// A Battle Bunker (buildable) and a neutral garrison, both at red.
	static BuildingTypeClass bunkerType;
	static BuildingTypeClass neutralType;
	bunkerType.Strength = 100;
	bunkerType.TechLevel = 2;
	neutralType.Strength = 100;
	neutralType.TechLevel = -1;
	FakeBuilding & bunker = *new FakeBuilding; // kept
	bunker.Type = &bunkerType;
	bunker.Owner = &mine;
	bunker.Health = 10;
	FakeBuilding & neutral = *new FakeBuilding; // kept
	neutral.Type = &neutralType;
	neutral.Owner = &mine;
	neutral.Health = 10;

	static BuildingTypeClass grinderType;
	grinderType.Grinding = true;
	grinderType.Strength = 100;
	FakeBuilding & grinder = *new FakeBuilding; // kept
	grinder.Type = &grinderType;
	grinder.Owner = &mine;
	grinder.Health = 100;
	static InfantryTypeClass ivanType;
	FakeInfantry & ivan = *new FakeInfantry; // kept
	ivan.Type = &ivanType;
	ivan.Owner = &mine;

	static BuildingTypeClass yardType;
	yardType.UnitRepair = true;
	yardType.WeaponsFactory = true;
	FakeBuilding & yard = *new FakeBuilding; // kept
	yard.Type = &yardType;
	yard.Owner = &mine;
	yard.CurrentMission = Mission::Repair;
	static BuildingTypeClass plantType;
	plantType.WeaponsFactory = true;
	FakeBuilding & plant = *new FakeBuilding; // kept
	plant.Type = &plantType;
	plant.Owner = &mine;
	plant.CurrentMission = Mission::Repair;

	static BuildingTypeClass derrickType;
	derrickType.NeedsEngineer = true;
	derrickType.BuildingAnim[1].Powered = true;
	FakeBuilding & derrick = *new FakeBuilding; // kept
	derrick.Type = &derrickType;
	derrick.Owner = &mine;

	static UnitTypeClass tankType;
	tankType.BuildLimit = 2;
	static InfantryTypeClass soldierType;
	soldierType.BuildLimit = 3;
	static UnitTypeClass otherType;
	otherType.BuildLimit = 2;
	FakeUnit & tank = *new FakeUnit; // kept
	tank.Type = &tankType;
	tank.Owner = &mine;
	tank.CountedAsOwned = true;
	FactoryClass & factory = *new FactoryClass; // kept
	factory.Object = &tank;

	FakeUnit & carrier = *new FakeUnit; // kept
	carrier.Type = &tankType;
	FakeUnit & other = *new FakeUnit; // kept
	other.Type = &tankType;

	FakeUnit & fortress = *new FakeUnit; // kept
	fortress.Type = &tankType;
	FakeInfantry & gunner = *new FakeInfantry; // kept
	gunner.Type = &ivanType;
	gunner.Transporter = &fortress;
	gunner.InOpenToppedTransport = true;
	FakeInfantry & walker = *new FakeInfantry; // kept
	walker.Type = &ivanType;

	auto const asGamemd = [&](char const * series) {
		char name[64];
		std::snprintf(name, sizeof(name), "%s: red refuses", series);
		Check(name, Library::Gamma6::Red_Refuses(&bunker) && Library::Gamma6::Red_Refuses(&neutral));
		std::snprintf(name, sizeof(name), "%s: the bomb at a Grinder", series);
		Check(name, Library::Gamma6::Ivan_Grinder_Action(&ivan, &grinder, 53, false) == 53);
		std::snprintf(name, sizeof(name), "%s: a shipyard shelters", series);
		Check(name, Library::Gamma6::Factory_Shelters(&yard));
		std::snprintf(name, sizeof(name), "%s: the animation plays", series);
		Check(name, !Library::Gamma6::Engineer_Anim_Down(&derrick, 1));
		std::snprintf(name, sizeof(name), "%s: counted twice", series);
		Check(name, Library::Gamma6::Counted_Twice(&factory, &tankType) == 0);
		Library::Gamma5::Cloak_Disappearing(&carrier);
		std::snprintf(name, sizeof(name), "%s: a cloak forgets", series);
		Check(name, !Library::Gamma6::Only_Cloaking(&carrier, false));
		Library::Gamma5::Cloak_Disappearing(nullptr);
		std::snprintf(name, sizeof(name), "%s: the passenger", series);
		Check(name, Library::Gamma6::Retaliation_Target(&gunner) == &gunner);
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	asGamemd("gamma5");

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Check("bunker: a Battle Bunker at red takes infantry", !Library::Gamma6::Red_Refuses(&bunker));
	Check("bunker: a neutral one at red does not", Library::Gamma6::Red_Refuses(&neutral));
	bunker.Health = 60;
	neutral.Health = 60;
	Check("bunker: above red both take", !Library::Gamma6::Red_Refuses(&bunker) && !Library::Gamma6::Red_Refuses(&neutral));

	Check("grinder: an Ivan at the player's own", Library::Gamma6::Ivan_Grinder_Action(&ivan, &grinder, 53, false) == 7);
	Check("grinder: force fire plants", Library::Gamma6::Ivan_Grinder_Action(&ivan, &grinder, 53, true) == 53);
	Check("grinder: other actions kept", Library::Gamma6::Ivan_Grinder_Action(&ivan, &grinder, 5, false) == 5);
	Check("grinder: not at another building", Library::Gamma6::Ivan_Grinder_Action(&ivan, &bunker, 53, false) == 53);
	grinder.Owner = &theirs;
	Check("grinder: an enemy's keeps the bomb", Library::Gamma6::Ivan_Grinder_Action(&ivan, &grinder, 53, false) == 53);

	Check("shipyard: repairing, no shelter", !Library::Gamma6::Factory_Shelters(&yard));
	yard.CurrentMission = Mission::Unload;
	Check("shipyard: its own ship leaving", Library::Gamma6::Factory_Shelters(&yard));
	Check("shipyard: a war factory as before", Library::Gamma6::Factory_Shelters(&plant));

	Check("engineer: the slot stays stopped", Library::Gamma6::Engineer_Anim_Down(&derrick, 1));
	Check("engineer: a slot not Powered plays", !Library::Gamma6::Engineer_Anim_Down(&derrick, 2));
	derrick.HasEngineer = true;
	Check("engineer: captured, it plays", !Library::Gamma6::Engineer_Anim_Down(&derrick, 1));
	derrick.HasEngineer = false;
	derrickType.Powered = true;
	Check("engineer: Powered=yes stops it already", !Library::Gamma6::Engineer_Anim_Down(&derrick, 1));

	Check("limit: the vehicle in production once", Library::Gamma6::Counted_Twice(&factory, &tankType) == 1);
	Check("limit: another type", Library::Gamma6::Counted_Twice(&factory, &otherType) == 0);
	tank.CountedAsOwned = false;
	Check("limit: not counted as owned", Library::Gamma6::Counted_Twice(&factory, &tankType) == 0);
	tank.CountedAsOwned = true;
	tankType.BuildLimit = -2;
	Check("limit: a limit below zero counts what was produced", Library::Gamma6::Counted_Twice(&factory, &tankType) == 0);
	tankType.BuildLimit = 2;
	tankType.DontScore = true;
	Check("limit: DontScore is not counted", Library::Gamma6::Counted_Twice(&factory, &tankType) == 0);
	tankType.DontScore = false;
	FakeInfantry & recruit = *new FakeInfantry; // kept
	recruit.Type = &soldierType;
	recruit.CountedAsOwned = true;
	factory.Object = &recruit;
	Check("limit: the soldier in production once", Library::Gamma6::Counted_Twice(&factory, &soldierType) == 1);
	factory.Object = nullptr;
	Check("limit: an idle factory", Library::Gamma6::Counted_Twice(&factory, &soldierType) == 0);

	Library::Gamma5::Cloak_Disappearing(&carrier);
	Check("cloak: the carrier that cloaks", Library::Gamma6::Only_Cloaking(&carrier, false));
	Check("cloak: removed is gone", !Library::Gamma6::Only_Cloaking(&carrier, true));
	Check("cloak: another object", !Library::Gamma6::Only_Cloaking(&other, false));
	Library::Gamma5::Cloak_Disappearing(nullptr);
	Check("cloak: after the cloak", !Library::Gamma6::Only_Cloaking(&carrier, false));

	Check("open-topped: the transport", Library::Gamma6::Retaliation_Target(&gunner) == &fortress);
	Check("open-topped: a soldier on foot", Library::Gamma6::Retaliation_Target(&walker) == &walker);
	Check("open-topped: no attacker", Library::Gamma6::Retaliation_Target(nullptr) == nullptr);
	gunner.InOpenToppedTransport = false;
	Check("open-topped: a closed transport", Library::Gamma6::Retaliation_Target(&gunner) == &gunner);

	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	grinder.Owner = &mine;
	bunker.Health = 10;
	neutral.Health = 10;
	yard.CurrentMission = Mission::Repair;
	derrickType.Powered = false;
	factory.Object = &tank;
	gunner.InOpenToppedTransport = true;
	asGamemd("gamma4");

	Library::Clear();
}

} // namespace

int main()
{
	World & world = *new World; // kept
	TestFixes(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
