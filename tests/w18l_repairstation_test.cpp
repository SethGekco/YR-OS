// BuildingClass::FindRepairStation (wave 18, lower range): the nearest of a
// house's repair stations a unit may enter, within 20 cell diagonals.
//
// Expected values by hand from the disassembly: the range is the cell
// diagonal (0x89C820, the game's sqrt of 131,072: 362.03867) times 20
// chopped, 7,240 leptons; a distance is the 3D length by the game's sqrt
// (Math::sqrt, a single-precision table method), chopped: 7,240 is 7,239.92
// there, 7,241 is 7,240.77, 2,000 and 500 are exact. The unit
// answers QueryCanEnter per station as the test scripts it (any answer but
// AnswerInvalid lets the station count); the stations are fakes.h buildings
// at set locations.
// VERIFIES 0x455DD0
#include "w12n_common.h"

#include "building/buildingclass.h"
#include "house/houseclass.h"

#include <cstdio>
#include <map>
#include <vector>

using namespace W12n;

namespace {

struct Asker : FakeUnit
{
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		Asked.push_back(target);
		LastCommand = command;
		auto const found = Answers.find(target);
		return found != Answers.end() ? found->second : RadioCommand::AnswerPositive;
	}
	std::map<TechnoClass *, RadioCommand> Answers;
	std::vector<TechnoClass *> Asked;
	RadioCommand LastCommand = RadioCommand::AnswerInvalid;
};

CoordStruct const Here{1408, 1408, 0};

void At(FakeBuilding & station, int dx, int dy, int dz)
{
	station.Location = CoordStruct{Here.X + dx, Here.Y + dy, Here.Z + dz};
}

void TestFind()
{
	HouseClass house;
	Asker unit;
	unit.Location = Here;
	FakeBuilding a;
	FakeBuilding b;
	FakeBuilding c;

	Check("none listed: null", BuildingClass::FindRepairStation(&house, &unit) == nullptr);

	// A 3,000 away; B 1,000 away but refuses; C 2,000 away: C, every
	// station asked QueryCanEnter in order.
	At(a, 3000, 0, 0);
	At(b, 0, 1000, 0);
	At(c, 2000, 0, 0);
	unit.Answers[&b] = RadioCommand::AnswerInvalid;
	{
		BuildingClass * items[3] = {&a, &b, &c};
		LentArray<BuildingClass *> lent(house.UnitRepairStations, items, 3);
		Check("nearest that answers: C", BuildingClass::FindRepairStation(&house, &unit) == &c);
		Check("each asked, in order", unit.Asked.size() == 3 && unit.Asked[0] == &a && unit.Asked[1] == &b
			&& unit.Asked[2] == &c && unit.LastCommand == RadioCommand::QueryCanEnter);
	}
	// Any answer but AnswerInvalid counts, a refusal (AnswerNegative)
	// too.
	unit.Answers[&b] = RadioCommand::AnswerNegative;
	{
		BuildingClass * items[3] = {&a, &b, &c};
		LentArray<BuildingClass *> lent(house.UnitRepairStations, items, 3);
		Check("AnswerNegative counts: B", BuildingClass::FindRepairStation(&house, &unit) == &b);
	}
	unit.Answers.clear();
	// The range: 7,241 away is a length of 7,240, out; 7,240 away is
	// 7,239, in.
	At(a, 7241, 0, 0);
	At(b, 0, -7240, 0);
	{
		BuildingClass * items[1] = {&a};
		LentArray<BuildingClass *> lent(house.UnitRepairStations, items, 1);
		Check("7,241 away (length 7,240): out of range", BuildingClass::FindRepairStation(&house, &unit) == nullptr);
	}
	{
		BuildingClass * items[2] = {&a, &b};
		LentArray<BuildingClass *> lent(house.UnitRepairStations, items, 2);
		Check("7,240 away (length 7,239): in range", BuildingClass::FindRepairStation(&house, &unit) == &b);
	}
	// Height counts: 400 across and 300 up is 500, behind 450 flat (it
	// would be 400 without the height) and ahead of 600 flat.
	At(a, 450, 0, 0);
	At(b, 400, 0, 300);
	{
		BuildingClass * items[2] = {&a, &b};
		LentArray<BuildingClass *> lent(house.UnitRepairStations, items, 2);
		Check("height counts: 450 flat beats 400 across, 300 up", BuildingClass::FindRepairStation(&house, &unit) == &a);
	}
	At(a, 600, 0, 0);
	{
		BuildingClass * items[2] = {&a, &b};
		LentArray<BuildingClass *> lent(house.UnitRepairStations, items, 2);
		Check("height counts: 500 beats 600 flat", BuildingClass::FindRepairStation(&house, &unit) == &b);
	}
	// A tie keeps the first: 2,000 east and 2,000 north.
	At(a, 2000, 0, 0);
	At(b, 0, -2000, 0);
	At(c, -2100, 0, 0);
	{
		BuildingClass * items[3] = {&c, &a, &b};
		LentArray<BuildingClass *> lent(house.UnitRepairStations, items, 3);
		Check("a tie: the first of the two", BuildingClass::FindRepairStation(&house, &unit) == &a);
	}
	Retire(a);
	Retire(b);
	Retire(c);
}

} // namespace

int main()
{
	World world;
	TestFind();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_repairstation: all passed\n");
	return 0;
}
