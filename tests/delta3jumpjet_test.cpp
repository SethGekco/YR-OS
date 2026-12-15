// Library Delta 3 (Phobos 0.3 and 0.3.0.1), batch b: jumpjets
// (src/library/delta3jumpjet.cpp). A flying jumpjet's sensors follow it
// from cell to cell (gamemd leaves them around the cell it took off from
// until it lands) and come off on landing where they last were; feet with
// no known cell are left alone. [JumpjetControls] TurnToTarget= and a
// type's JumpjetTurnToTarget= make a hovering jumpjet vehicle face its
// target, TurretSpins= ones excepted, infantry left to JumpJetTurn=. The
// calls in the jumpjet locomotor and FootClass::UpdatePosition are checked
// by the code review. Delta 2 keeps gamemd's ways. Library Delta 4
// (Phobos 0.4): a foot's sensors come off around the cell they went on
// around (TestSensorsKept). Expected values by hand.

#include "w12n_common.h"

#include "fakes.h"

#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

void Series(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

// The fakes record sensor calls; this jet runs FootClass's own bodies
// (0x4DE7B0, 0x4DE940) so the cells' counters move.
struct SensingJet : FakeUnit
{
	void AddSensorsAt(CellStruct cell) override { FootClass::AddSensorsAt(cell); }
	void RemoveSensorsAt(CellStruct cell) override { FootClass::RemoveSensorsAt(cell); }
};

void TestSensors(World & world)
{
	static UnitTypeClass type;
	std::strcpy(type.ID, "D3JSENSE");
	type.SensorsSight = 2; // the 3 by 3 cells around (each offset of -2 to 1 under 2 away)
	HouseClass & house = *new HouseClass; // kept
	house.ArrayIndex = 3;
	SensingJet & jet = *new SensingJet; // kept
	jet.Type = &type;
	jet.Owner = &house;
	jet.LastMapCoords = CellStruct{4, 4};
	auto const sensed = [&](int x, int y) { return static_cast<int>(world.At(x, y).SensorsOfHouses[3]); };
	auto const clear = [&]() {
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				world.At(x, y).SensorsOfHouses[3] = 0;
			}
		}
	};

	// Delta 2: gamemd's way, the sensors stay where it took off.
	Series(Library::Id::Delta2);
	clear();
	jet.AddSensorsAt(CellStruct{4, 4});
	Library::Delta3::Jumpjet_Sensors(&jet, CellStruct{10, 4});
	Check("delta2: the sensors stay", sensed(4, 4) == 1 && sensed(10, 4) == 0);
	CellStruct cell = Library::Delta3::Sensors_Cell(&jet, jet.LastMapCoords);
	Check("delta2: landing takes them off where it stood", cell.X == 4 && cell.Y == 4);

	// Delta 3: they follow it.
	Series(Library::Id::Delta3);
	clear();
	jet.AddSensorsAt(CellStruct{4, 4});
	Library::Delta3::Jumpjet_Sensors(&jet, CellStruct{10, 4});
	Check("delta3: off where it took off", sensed(4, 4) == 0 && sensed(5, 4) == 0 && sensed(4, 5) == 0);
	Check("delta3: on where it flies", sensed(10, 4) == 1 && sensed(11, 4) == 1 && sensed(10, 5) == 1 && sensed(11, 5) == 1 && sensed(12, 4) == 0);
	Library::Delta3::Jumpjet_Sensors(&jet, CellStruct{10, 4});
	Check("delta3: the same cell again: nothing more", sensed(10, 4) == 1);
	Library::Delta3::Jumpjet_Sensors(&jet, CellStruct{10, 10});
	Check("delta3: on to the next", sensed(10, 4) == 0 && sensed(10, 10) == 1 && sensed(10, 9) == 1);
	cell = Library::Delta3::Sensors_Cell(&jet, jet.LastMapCoords);
	Check("delta3: landing takes them off where they are", cell.X == 10 && cell.Y == 10);
	cell = Library::Delta3::Sensors_Cell(&jet, jet.LastMapCoords);
	Check("delta3: told once, then where it stood", cell.X == 4 && cell.Y == 4);

	// Forgotten (out of the map): back to LastMapCoords.
	clear();
	jet.AddSensorsAt(CellStruct{4, 4});
	Library::Delta3::Jumpjet_Sensors(&jet, CellStruct{10, 4});
	Library::Delta3::Forget_Sensors(&jet);
	cell = Library::Delta3::Sensors_Cell(&jet, jet.LastMapCoords);
	Check("delta3: forgotten", cell.X == 4 && cell.Y == 4);

	// No cell stood on (put into the air): left alone.
	clear();
	jet.LastMapCoords = CellStruct{0, 0};
	jet.AddSensorsAt(CellStruct{6, 6});
	Library::Delta3::Jumpjet_Sensors(&jet, CellStruct{10, 10});
	Check("delta3: no cell known: left alone", sensed(6, 6) == 1 && sensed(10, 10) == 0);

	// No SensorsSight: nothing.
	type.SensorsSight = 0;
	jet.LastMapCoords = CellStruct{4, 4};
	Library::Delta3::Jumpjet_Sensors(&jet, CellStruct{10, 10});
	cell = Library::Delta3::Sensors_Cell(&jet, jet.LastMapCoords);
	Check("delta3: no sensors, nothing kept", cell.X == 4 && cell.Y == 4 && sensed(10, 10) == 0);
	Library::Clear();
}

// Delta 4: sensors put on around the foot's own cell come off there, not
// around the cell it has since reached (one dying before its position
// is next updated); gamemd's removal leaves them, and takes one off a
// housemate's around the new cell.
void TestSensorsKept(World & world)
{
	static UnitTypeClass type;
	std::strcpy(type.ID, "D4SENSE");
	type.SensorsSight = 2;
	HouseClass & house = *new HouseClass; // kept
	house.ArrayIndex = 3;
	SensingJet & unit = *new SensingJet; // kept
	unit.Type = &type;
	unit.Owner = &house;
	auto const sensed = [&](int x, int y) { return static_cast<int>(world.At(x, y).SensorsOfHouses[3]); };
	auto const clear = [&]() {
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				world.At(x, y).SensorsOfHouses[3] = 0;
			}
		}
	};
	CellStruct const own{0, 0};
	auto const stand = [&](int x, int y) { unit.Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0}; };

	// Delta 3: gamemd's way.
	Series(Library::Id::Delta3);
	clear();
	stand(4, 4);
	unit.AddSensorsAt(own);
	Check("delta3: on around its cell", sensed(4, 4) == 1 && sensed(3, 3) == 1);
	world.At(10, 10).SensorsOfHouses[3] = 1; // a housemate's
	stand(10, 10);
	unit.RemoveSensorsAt(own);
	Check("delta3: left behind", sensed(4, 4) == 1 && sensed(3, 3) == 1);
	Check("delta3: a housemate's taken", sensed(10, 10) == 0);

	// Delta 4: off where they went on.
	Series(Library::Id::Delta4);
	clear();
	stand(4, 4);
	unit.AddSensorsAt(own);
	world.At(10, 10).SensorsOfHouses[3] = 1;
	stand(10, 10);
	unit.RemoveSensorsAt(own);
	Check("delta4: none left behind", sensed(4, 4) == 0 && sensed(3, 3) == 0 && sensed(4, 5) == 0);
	Check("delta4: the housemate's kept", sensed(10, 10) == 1);
	// A cell given: kept as given.
	clear();
	unit.AddSensorsAt(CellStruct{6, 6});
	stand(12, 12);
	unit.RemoveSensorsAt(CellStruct{12, 12});
	Check("delta4: a given cell, off there", sensed(6, 6) == 0 && sensed(5, 5) == 0 && sensed(12, 12) == 0);
	// On twice: one set.
	clear();
	stand(4, 4);
	unit.AddSensorsAt(own);
	stand(8, 8);
	unit.AddSensorsAt(own);
	Check("delta4: on twice, one set", sensed(4, 4) == 0 && sensed(8, 8) == 1);
	unit.RemoveSensorsAt(CellStruct{1, 1});
	Check("delta4: then off", sensed(8, 8) == 0 && sensed(7, 7) == 0);
	// None kept (as after a load): the cell given.
	clear();
	world.At(5, 5).SensorsOfHouses[3] = 1;
	unit.RemoveSensorsAt(CellStruct{5, 5});
	Check("delta4: none kept: the cell given", sensed(5, 5) == 0);
	// Forgotten with the library's keys.
	clear();
	stand(4, 4);
	unit.AddSensorsAt(own);
	Series(Library::Id::Delta4);
	stand(9, 9);
	unit.RemoveSensorsAt(own);
	Check("delta4: forgotten on Clear", sensed(4, 4) == 1 && sensed(9, 9) == 0);
	Library::Clear();
}

void TestTurn()
{
	static UnitTypeClass tank;
	std::strcpy(tank.ID, "D3JTANK");
	static UnitTypeClass own;
	std::strcpy(own.ID, "D3JOWN");
	static UnitTypeClass spinner;
	std::strcpy(spinner.ID, "D3JSPIN");
	spinner.TurretSpins = true;
	FakeUnit plainJet;
	plainJet.Type = &tank;
	FakeUnit ownJet;
	ownJet.Type = &own;
	FakeUnit spinJet;
	spinJet.Type = &spinner;
	static InfantryTypeClass soldierType;
	std::strcpy(soldierType.ID, "D3JSOLD");
	FakeInfantry soldier;
	soldier.Type = &soldierType;

	Series(Library::Id::Delta3);
	Check("delta3: not by default", !Library::Delta3::Jumpjet_Turns(&plainJet));
	CCINIClass rules;
	rules.WriteString("JumpjetControls", "TurnToTarget", "yes");
	rules.WriteString("D3JOWN", "JumpjetTurnToTarget", "no");
	rules.WriteString("D3JSPIN", "JumpjetTurnToTarget", "yes");
	Library::Delta3::Read_Jumpjet_Rules(&rules);
	Library::Delta3::Read_Jumpjet_Type(&tank, &rules);
	Library::Delta3::Read_Jumpjet_Type(&own, &rules);
	Library::Delta3::Read_Jumpjet_Type(&spinner, &rules);
	Check("delta3: TurnToTarget=yes", Library::Delta3::Jumpjet_Turns(&plainJet));
	Check("delta3: the type's no over it", !Library::Delta3::Jumpjet_Turns(&ownJet));
	Check("delta3: never TurretSpins", !Library::Delta3::Jumpjet_Turns(&spinJet));
	Check("delta3: infantry keep JumpJetTurn", !Library::Delta3::Jumpjet_Turns(&soldier));

	// The type's yes without the rules'.
	Series(Library::Id::Delta3);
	CCINIClass types;
	types.WriteString("D3JTANK", "JumpjetTurnToTarget", "yes");
	Library::Delta3::Read_Jumpjet_Type(&tank, &types);
	Check("delta3: the type's yes alone", Library::Delta3::Jumpjet_Turns(&plainJet) && !Library::Delta3::Jumpjet_Turns(&ownJet));

	Series(Library::Id::Delta2);
	Library::Delta3::Read_Jumpjet_Rules(&rules);
	Check("delta2: no vehicle turns", !Library::Delta3::Jumpjet_Turns(&plainJet));
	Library::Clear();
}

} // namespace

int main()
{
	World & world = *new World; // kept
	TestSensors(world);
	TestSensorsKept(world);
	TestTurn();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
