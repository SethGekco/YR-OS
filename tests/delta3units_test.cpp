// Library Delta 3 (Phobos 0.3 and 0.3.0.1), batch b, fourth part: 0.3's
// fixes of how units behave (src/library/delta3units.cpp). Grinders taking
// only what UnitAbsorb= and InfantryAbsorb= say (FootClass::EnterGrinder's
// choice, the engineer's and the vehicle's cursors); a vehicle's speed with
// the country's and the crate's multipliers through the fly locomotor
// (FlyLocomotionClass::Apparent_Speed); a simple deployer's sound once, at
// the end; the naval building's test. The placement itself is checked in
// w6l_cell_test, the vehicle's death events by a house in
// w16u_technoscore_test. Delta 2 keeps gamemd's ways. Expected values by
// hand, the distances whole as in w12a_decls_test.
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "locomotion/flylocomotionclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, int got, int want)
{
	if (got != want) {
		std::printf("FAIL %s: %d, not %d\n", what, got, want);
		++failures;
	}
}

// A building standing at its Location (no foundation looked at) that
// answers every radio question as told.
class Plant : public FakeBuilding
{
public:
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		*result = Location;
		return result;
	}
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data) override
	{
		(void)from;
		(void)command;
		(void)data;
		return Answer;
	}
	RadioCommand Answer = RadioCommand::AnswerNegative;
};

CoordStruct const Here{1000, 1000, 0};

void Series(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

void TestNaval()
{
	BuildingTypeClass & naval = *new BuildingTypeClass; // kept
	naval.Naval = true;
	naval.SpeedType = -1; // WaterBound=no
	BuildingTypeClass & plain = *new BuildingTypeClass; // kept
	plain.SpeedType = -1;
	Series(Library::Id::Delta3);
	Check("delta3: a naval building without WaterBound as a land one", Library::Delta3::Naval_On_Land(&naval));
	Check("delta3: not a plain one", !Library::Delta3::Naval_On_Land(&plain));
	naval.SpeedType = 5;
	Check("delta3: WaterBound=yes stays a water building", !Library::Delta3::Naval_On_Land(&naval));
	naval.SpeedType = -1;
	Series(Library::Id::Delta2);
	Check("delta2: every naval building on water", !Library::Delta3::Naval_On_Land(&naval));
	Library::Clear();
}

void TestGrinders()
{
	HouseTypeClass & country = *new HouseTypeClass; // kept: one dying at exit announces itself to the rules
	static HouseClass house;
	static HouseClass other;
	house.Type = &country;
	other.Type = &country;
	house.ArrayIndex = 0;
	other.ArrayIndex = 1;
	BuildingTypeClass & soldiers = *new BuildingTypeClass; // kept; InfantryAbsorb only
	soldiers.Grinding = true;
	soldiers.InfantryAbsorb = true;
	BuildingTypeClass & anything = *new BuildingTypeClass; // kept; neither key
	anything.Grinding = true;
	UnitTypeClass & tankType = *new UnitTypeClass("D3UTANK"); // kept
	InfantryTypeClass & engineerType = *new InfantryTypeClass("D3UENGI"); // kept
	engineerType.Engineer = true;

	FakeUnit tank;
	tank.Type = &tankType;
	tank.Owner = &house;
	tank.Location = Here;
	FakeInfantry engineer;
	engineer.Type = &engineerType;
	engineer.Owner = &house;
	engineer.Location = Here;
	Plant near; // 300 away, soldiers only
	near.Type = &soldiers;
	near.Owner = &house;
	near.Location = CoordStruct{Here.X + 300, Here.Y, 0};
	Plant far; // 500 away, anything
	far.Type = &anything;
	far.Owner = &house;
	far.Location = CoordStruct{Here.X + 300, Here.Y + 400, 0};
	house.Grinders.AddItem(&far);
	house.Grinders.AddItem(&near);

	Series(Library::Id::Delta3);
	Check("delta3: a soldiers' grinder takes no vehicle", !Library::Delta3::Grinder_Takes(&soldiers, &tank));
	Check("delta3: but soldiers", Library::Delta3::Grinder_Takes(&soldiers, &engineer));
	Check("delta3: one with neither key takes both", Library::Delta3::Grinder_Takes(&anything, &tank)
		&& Library::Delta3::Grinder_Takes(&anything, &engineer));
	Check("delta3 EnterGrinder: the vehicle off to the farther grinder that takes it",
		tank.FootClass::EnterGrinder() && tank.LastDestinationSet == &far && tank.QueuedMission == Mission::Eaten);
	far.Type = &soldiers;
	int const set = tank.DestinationsSet;
	Check("delta3 EnterGrinder: none takes a vehicle", !tank.FootClass::EnterGrinder() && tank.DestinationsSet == set);
	far.Type = &anything;
	Check("delta3 engineer: its own grinder that takes soldiers", Library::Delta3::Engineer_Grinds(&engineer, &near));
	near.Owner = &other;
	Check("delta3 engineer: not another house's", !Library::Delta3::Engineer_Grinds(&engineer, &near));
	near.Owner = &house;
	near.Type = &soldiers;
	far.Owner = &house;
	Check("delta3 engineer: not one taking vehicles only", [&] {
		BuildingTypeClass & vehicles = *new BuildingTypeClass; // kept
		vehicles.Grinding = true;
		vehicles.UnitAbsorb = true;
		far.Type = &vehicles;
		bool const grinds = Library::Delta3::Engineer_Grinds(&engineer, &far);
		far.Type = &anything;
		return !grinds;
	}());
	// The cursor: an allied grinder that does not answer positively.
	far.Answer = RadioCommand::AnswerNegative;
	Check("delta3: NoEnter at a grinder refusing it", Library::Delta3::Grinder_Refuses(&tank, &far));
	far.Answer = RadioCommand::AnswerPositive;
	Check("delta3: not at one taking it", !Library::Delta3::Grinder_Refuses(&tank, &far));
	far.Answer = RadioCommand::AnswerNegative;
	Check("delta3: not at a vehicle", !Library::Delta3::Grinder_Refuses(&tank, &tank));

	Series(Library::Id::Delta2);
	tank.LastDestinationSet = nullptr;
	Check("delta2 EnterGrinder: the nearest grinder whatever it takes",
		tank.FootClass::EnterGrinder() && tank.LastDestinationSet == &near);
	near.Owner = &other;
	Check("delta2 engineer: any Grinding building", Library::Delta3::Engineer_Grinds(&engineer, &near));
	near.Owner = &house;
	Check("delta2: no NoEnter", !Library::Delta3::Grinder_Refuses(&tank, &far));
	Library::Clear();

	house.Grinders.Clear();
	tank.Owner = nullptr;
	engineer.Owner = nullptr;
	near.Owner = nullptr;
	far.Owner = nullptr;
}

void TestSpeed()
{
	HouseTypeClass & country = *new HouseTypeClass; // kept: one dying at exit announces itself to the rules
	country.SpeedUnitsMult = 2.0f;
	static HouseClass house;
	house.Type = &country;
	UnitTypeClass & type = *new UnitTypeClass("D3USPEED"); // kept
	type.Speed = 10;
	FakeUnit unit;
	unit.Type = &type;
	unit.Owner = &house;
	unit.SpeedMultiplier = 1.5;
	FlyLocomotionClass loco;
	loco.Link_To_Object(&unit);
	loco.CurrentSpeed = 0.5;
	Series(Library::Id::Delta3);
	CheckIs("delta3: 10 x 2 (country) x 1.5 (crate)", Library::Delta3::Modified_Speed(&unit, 10), 30);
	CheckIs("delta3 fly: half of 30", loco.Apparent_Speed(), 15);
	Series(Library::Id::Delta2);
	CheckIs("delta2: the speed as it is", Library::Delta3::Modified_Speed(&unit, 10), 10);
	CheckIs("delta2 fly: half of the type's 10", loco.Apparent_Speed(), 5);
	Library::Clear();
	unit.Owner = nullptr;
}

void TestDeploySound()
{
	Series(Library::Id::Delta3);
	Check("delta3: no sound while deploying, one when deployed",
		!Library::Delta3::Deploy_Sound(false) && Library::Delta3::Deploy_Sound(true));
	Series(Library::Id::Delta2);
	Check("delta2: every frame", Library::Delta3::Deploy_Sound(false) && Library::Delta3::Deploy_Sound(true));
	Library::Clear();
}

} // namespace

int main()
{
	TestNaval();
	TestGrinders();
	TestSpeed();
	TestDeploySound();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
