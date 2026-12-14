// Library Gamma 6 (Ares 0.6): the small tags AirRate=, CrashSpin=,
// KillDriver.KillBelowPercent=, ForceShield.Modifier= (with the Iron
// Curtain super weapon's IronCurtain.Modifier=), CellSpread.MaxAffect=,
// the CellSpread table past 11 and Drain.Local= / Drain.Amount=. The
// hooks (FootClass::Update and Crash, Gamma2::Kill_Driver and Protect,
// MapClass::DamageArea, HouseClass::UpdatePower) are checked by the code
// review.

#include "w12n_common.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "map/cellspread.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

using namespace W12n;

namespace {

int Ring_Of(int x, int y)
{
	int const ax = x < 0 ? -x : x;
	int const ay = y < 0 ? -y : y;
	int const longer = ax > ay ? ax : ay;
	int const shorter = ax > ay ? ay : ax;
	return (2 * longer + shorter) / 2;
}

// Every cell of rings 0 to `ring` once, and nothing else, in the first
// `count` cells.
bool Covers(CellStruct const * cells, int count, int ring)
{
	static unsigned char seen[61][61];
	if (ring > 30) {
		return false;
	}
	for (auto & row : seen) {
		for (auto & cell : row) {
			cell = 0;
		}
	}
	for (int i = 0; i < count; ++i) {
		int const x = cells[i].X;
		int const y = cells[i].Y;
		if (x < -30 || x > 30 || y < -30 || y > 30 || Ring_Of(x, y) > ring || seen[y + 30][x + 30] != 0) {
			return false;
		}
		seen[y + 30][x + 30] = 1;
	}
	for (int y = -30; y <= 30; ++y) {
		for (int x = -30; x <= 30; ++x) {
			if (Ring_Of(x, y) <= ring && seen[y + 30][x + 30] == 0) {
				return false;
			}
		}
	}
	return true;
}

// A vehicle the test puts in the air.
class Flier : public FakeUnit
{
public:
	bool IsInAir() const override { return Flying; }
	bool Flying = true;
};

void TestTags(World & world)
{
	world.Reset();
	LentRules lent;
	CCINIClass * const savedIni = CCINIClass::INI_Rules;
	CCINIClass rulesmd;
	CCINIClass::INI_Rules = &rulesmd;

	static UnitTypeClass heli;
	static UnitTypeClass tank;
	std::strcpy(heli.ID, "G6HELI");
	std::strcpy(tank.ID, "G6TANK");
	tank.Strength = 100;
	static AircraftTypeClass glider;
	static AircraftTypeClass spinner;
	std::strcpy(glider.ID, "G6GLIDER");
	std::strcpy(spinner.ID, "G6SPINNER");
	static BuildingTypeClass half;
	static BuildingTypeClass none;
	static BuildingTypeClass plain;
	std::strcpy(half.ID, "G6HALF");
	std::strcpy(none.ID, "G6NONE");
	std::strcpy(plain.ID, "G6PLAIN");
	static UnitTypeClass disk0;
	static UnitTypeClass disk200;
	static UnitTypeClass disk1000;
	std::strcpy(disk0.ID, "G6DISK0");
	std::strcpy(disk200.ID, "G6DISK200");
	std::strcpy(disk1000.ID, "G6DISK1000");
	static BuildingTypeClass plant;
	static BuildingTypeClass plantMin;
	static BuildingTypeClass plantMax;
	std::strcpy(plant.ID, "G6PLANT");
	std::strcpy(plantMin.ID, "G6PLANTMIN");
	std::strcpy(plantMax.ID, "G6PLANTMAX");
	for (BuildingTypeClass * type : {&plant, &plantMin, &plantMax}) {
		type->Power = 500;
		type->Strength = 100;
	}
	static WarheadTypeClass jarmen;
	static WarheadTypeClass sniper;
	std::strcpy(jarmen.ID, "G6JARMEN");
	std::strcpy(sniper.ID, "G6SNIPER");

	rulesmd.WriteString("G6HELI", "AirRate", "3");
	rulesmd.WriteString("G6TANK", "AirRate", "4");
	rulesmd.WriteString("G6TANK", "IronCurtain.Modifier", "200%");
	rulesmd.WriteString("G6GLIDER", "CrashSpin", "no");
	rulesmd.WriteString("G6HALF", "ForceShield.Modifier", "50%");
	rulesmd.WriteString("G6NONE", "ForceShield.Modifier", "0%");
	rulesmd.WriteString("G6JARMEN", "KillDriver.KillBelowPercent", "50%");
	rulesmd.WriteString("G6JARMEN", "CellSpread.MaxAffect", "1");
	rulesmd.WriteString("G6DISK0", "Drain.Local", "yes");
	rulesmd.WriteString("G6DISK200", "Drain.Local", "yes");
	rulesmd.WriteString("G6DISK200", "Drain.Amount", "200");
	rulesmd.WriteString("G6DISK1000", "Drain.Local", "yes");
	rulesmd.WriteString("G6DISK1000", "Drain.Amount", "-1000");
	rulesmd.WriteString("G6PLANTMIN", "Drain.Amount", "-600");
	rulesmd.WriteString("G6PLANTMAX", "Drain.Local", "yes");
	rulesmd.WriteString("G6PLANTMAX", "Drain.Amount", "800");
	auto const readAll = [&]() {
		Library::Read_Techno_Type(&heli, &rulesmd);
		Library::Read_Techno_Type(&tank, &rulesmd);
		Library::Read_Techno_Type(&glider, &rulesmd);
		Library::Read_Techno_Type(&spinner, &rulesmd);
		Library::Read_Techno_Type(&half, &rulesmd);
		Library::Read_Techno_Type(&none, &rulesmd);
		Library::Read_Techno_Type(&plain, &rulesmd);
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&disk0, &disk200, &disk1000, &plant, &plantMin, &plantMax}) {
			Library::Read_Techno_Type(type, &rulesmd);
		}
		Library::Read_Warhead_Type(&jarmen, &rulesmd);
		Library::Read_Warhead_Type(&sniper, &rulesmd);
		Library::Read_General(&rulesmd);
	};

	Flier & rotor = *new Flier; // kept
	rotor.Type = &heli;
	FakeAircraft & falling = *new FakeAircraft; // kept
	falling.Type = &glider;
	FakeAircraft & tumbling = *new FakeAircraft; // kept
	tumbling.Type = &spinner;
	FakeUnit & vehicle = *new FakeUnit; // kept
	vehicle.Type = &tank;
	vehicle.Health = 60;
	FakeBuilding & halfShield = *new FakeBuilding; // kept
	halfShield.Type = &half;
	FakeBuilding & noShield = *new FakeBuilding; // kept
	noShield.Type = &none;
	FakeBuilding & plainShield = *new FakeBuilding; // kept
	plainShield.Type = &plain;
	FakeUnit & drainer = *new FakeUnit; // kept
	FakeBuilding & station = *new FakeBuilding; // kept
	station.Type = &plant;
	station.Health = 100;
	station.HasPower = true;
	station.DrainingMe = &drainer;
	// The drain a drainer of `by` takes from a plant of `of`.
	auto const drain = [&](TechnoTypeClass * by, BuildingTypeClass * of) {
		drainer.Type = static_cast<UnitTypeClass *>(by);
		station.Type = of;
		return Library::Gamma6::Local_Drain(&station);
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	readAll();
	Check("gamma5: no AirRate", Library::Gamma6::Air_Rate(&rotor) == 0);
	Check("gamma5: every aircraft tumbles", !Library::Gamma6::No_Crash_Spin(&falling));
	Check("gamma5: the driver dies at any health", !Library::Gamma6::Driver_Spared(&vehicle, &jarmen));
	int count = 0;
	CellStruct const * cells = nullptr;
	Check("gamma5: no MaxAffect", Library::Gamma6::Max_Affect(&jarmen) == -1);
	Check("gamma5: every drain takes the house", drain(&disk0, &plant) == -1);
	Check("gamma5: gamemd's table", !Library::Gamma6::Spread_Cells(12, &count, &cells));
	Check("gamma5: the protection as given", Library::Gamma6::Protect_Duration(&halfShield, 300, true) == 300
		&& Library::Gamma6::Protect_Duration(&vehicle, 300, false) == 300);

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	readAll();
	Check("air: AirRate= in the air", Library::Gamma6::Air_Rate(&rotor) == 3);
	rotor.Flying = false;
	Check("air: on the ground, none", Library::Gamma6::Air_Rate(&rotor) == 0);
	Check("air: a type without it", Library::Gamma6::Air_Rate(&vehicle) == 0);

	Check("crash: CrashSpin=no glides", Library::Gamma6::No_Crash_Spin(&falling));
	Check("crash: the default tumbles", !Library::Gamma6::No_Crash_Spin(&tumbling));
	Check("crash: not for vehicles", !Library::Gamma6::No_Crash_Spin(&vehicle));

	Check("driver: above the level only damage", Library::Gamma6::Driver_Spared(&vehicle, &jarmen));
	vehicle.Health = 50;
	Check("driver: at the level it dies", !Library::Gamma6::Driver_Spared(&vehicle, &jarmen));
	vehicle.Health = 100;
	Check("driver: the 100% default", !Library::Gamma6::Driver_Spared(&vehicle, &sniper));

	Check("shield: ForceShield.Modifier=50%", Library::Gamma6::Protect_Duration(&halfShield, 300, true) == 150);
	Check("shield: 0% forbids", Library::Gamma6::Protect_Duration(&noShield, 300, true) == 0);
	Check("shield: the default", Library::Gamma6::Protect_Duration(&plainShield, 300, true) == 300);
	Check("curtain: IronCurtain.Modifier=200%", Library::Gamma6::Protect_Duration(&vehicle, 300, false) == 600);
	Check("curtain: a duration of none stays", Library::Gamma6::Protect_Duration(&vehicle, -1, false) == -1);

	Check("affect: CellSpread.MaxAffect=1", Library::Gamma6::Max_Affect(&jarmen) == 1);
	Check("affect: no limit by default", Library::Gamma6::Max_Affect(&sniper) == -1);

	Check("spread: gamemd's through ring 10", !Library::Gamma6::Spread_Cells(10, &count, &cells));
	Check("spread: ring 11 by the rule", Library::Gamma6::Spread_Cells(11, &count, &cells) && Covers(cells, count, 11));
	bool same = true;
	for (int i = 0; i < CellSpread::NumCells[10]; ++i) {
		same = same && cells[i].X == Unsorted::CellSpreadTable[i].X && cells[i].Y == Unsorted::CellSpreadTable[i].Y;
	}
	Check("spread: gamemd's cells first", same);
	Check("spread: ring 30", Library::Gamma6::Spread_Cells(30, &count, &cells) && Covers(cells, count, 30));
	int widest = 0;
	Library::Gamma6::Spread_Cells(Library::Gamma6::Widest_Ring(), &widest, &cells);
	Check("spread: past the widest ring", Library::Gamma6::Spread_Cells(1000, &count, &cells) && count == widest
		&& widest > 2 * 255 * 255 && widest < 3 * 256 * 256);

	Check("drain: neither local, the house", drain(&tank, &plant) == -1);
	Check("drain: Drain.Amount=0, the output", drain(&disk0, &plant) == 500);
	Check("drain: Drain.Amount=200 at most", drain(&disk200, &plant) == 200);
	Check("drain: Drain.Amount=-1000 at least", drain(&disk1000, &plant) == 1000);
	Check("drain: the building's -600 after", drain(&disk200, &plantMin) == 600);
	Check("drain: the building's own Drain.Local", drain(&tank, &plantMax) == 500);
	Check("drain: the building's 800 last", drain(&disk1000, &plantMax) == 800);
	station.Health = 50;
	Check("drain: the output as it stands", drain(&disk0, &plant) == 250);
	station.DrainingMe = nullptr;
	Check("drain: not drained", drain(&disk0, &plant) == -1);

	// A map's keys over the rules': only what it gives changes.
	CCINIClass map;
	map.WriteString("G6HELI", "AirRate", "7");
	Library::Read_Techno_Type(&heli, &map);
	rotor.Flying = true;
	Check("map: AirRate= replaced", Library::Gamma6::Air_Rate(&rotor) == 7);

	Library::Clear();
	Check("clear: forgotten", Library::Gamma6::Air_Rate(&rotor) == 0);
	CCINIClass::INI_Rules = savedIni;
}

} // namespace

int main()
{
	World & world = *new World; // kept
	TestTags(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
