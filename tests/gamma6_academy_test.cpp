// Library Gamma 6 (Ares 0.8): academies. A Trainable=yes object made for
// a house owning a building with [BuildingType] Academy.*Veterancy= takes
// the best such bonus of its kind (infantry and Organic=yes vehicles,
// aircraft and ConsideredAircraft=yes vehicles, other vehicles,
// buildings), within Academy.Types= and outside Academy.Ignore=, and
// keeps a higher level of its own. The hooks (the Init promotions of
// UnitClass, InfantryClass, AircraftClass and BuildingClass) are checked
// by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestAcademy()
{
	BuildingTypeClass & school = *new BuildingTypeClass("G6SCHOOL"); // kept
	BuildingTypeClass & flight = *new BuildingTypeClass("G6FLIGHTSCHOOL"); // kept
	BuildingTypeClass & shed = *new BuildingTypeClass("G6SHED"); // kept
	UnitTypeClass & tank = *new UnitTypeClass("G6ACTANK"); // kept
	UnitTypeClass & dog = *new UnitTypeClass("G6ACBEAST"); // kept
	UnitTypeClass & hover = *new UnitTypeClass("G6ACJET"); // kept
	UnitTypeClass & mcv = *new UnitTypeClass("G6ACMCV"); // kept
	InfantryTypeClass & grunt = *new InfantryTypeClass("G6ACGRUNT"); // kept
	for (TechnoTypeClass * type : {static_cast<TechnoTypeClass *>(&tank), static_cast<TechnoTypeClass *>(&dog),
			 static_cast<TechnoTypeClass *>(&hover), static_cast<TechnoTypeClass *>(&grunt),
			 static_cast<TechnoTypeClass *>(&shed)}) {
		type->Trainable = true;
	}
	mcv.Trainable = false; // TechnoTypeClass's default is yes
	dog.Organic = true;
	hover.ConsideredAircraft = true;
	CCINIClass ini;
	ini.WriteString("G6SCHOOL", "Academy.InfantryVeterancy", "1.0");
	ini.WriteString("G6SCHOOL", "Academy.VehicleVeterancy", "0.5");
	ini.WriteString("G6SCHOOL", "Academy.BuildingVeterancy", "1.0");
	ini.WriteString("G6SCHOOL", "Academy.Ignore", "G6ACGRUNT");
	ini.WriteString("G6FLIGHTSCHOOL", "Academy.AircraftVeterancy", "2.0");
	ini.WriteString("G6FLIGHTSCHOOL", "Academy.VehicleVeterancy", "1.5");
	ini.WriteString("G6FLIGHTSCHOOL", "Academy.Types", "G6ACJET, G6ACMCV");
	HouseClass & mine = *new HouseClass; // kept
	HouseClass & theirs = *new HouseClass; // kept
	mine.ArrayIndex = 0;
	theirs.ArrayIndex = 1;
	FakeBuilding academy;
	FakeBuilding wings;
	academy.Type = &school;
	wings.Type = &flight;
	academy.Owner = &mine;
	wings.Owner = &mine;
	Place(academy, Centre(2, 2));
	Place(wings, Centre(4, 2));
	mine.Buildings.AddItem(&academy);
	mine.Buildings.AddItem(&wings);
	auto const read = [&]() {
		for (TechnoTypeClass * type : {static_cast<TechnoTypeClass *>(&school), static_cast<TechnoTypeClass *>(&flight),
				 static_cast<TechnoTypeClass *>(&shed)}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};
	FakeUnit vehicle;
	vehicle.Type = &tank;
	vehicle.Owner = &mine;
	FakeUnit beast;
	beast.Type = &dog;
	beast.Owner = &mine;
	FakeUnit jet;
	jet.Type = &hover;
	jet.Owner = &mine;
	FakeUnit base;
	base.Type = &mcv;
	base.Owner = &mine;
	FakeInfantry soldier;
	soldier.Type = &grunt;
	soldier.Owner = &mine;
	FakeBuilding hut;
	hut.Type = &shed;
	hut.Owner = &mine;
	FakeUnit foreign;
	foreign.Type = &tank;
	foreign.Owner = &theirs;

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	read();
	Check("gamma5: no academies", Library::Gamma6::Academy_Bonus(&vehicle) == 0.0);
	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: a vehicle, the best vehicle bonus that applies", Library::Gamma6::Academy_Bonus(&vehicle) == 0.5);
	Check("gamma6: Organic=yes, the infantry's", Library::Gamma6::Academy_Bonus(&beast) == 1.0);
	Check("gamma6: ConsideredAircraft=yes, the aircraft's (Academy.Types=)", Library::Gamma6::Academy_Bonus(&jet) == 2.0);
	Check("gamma6: not Trainable=, none", Library::Gamma6::Academy_Bonus(&base) == 0.0);
	Check("gamma6: Academy.Ignore=", Library::Gamma6::Academy_Bonus(&soldier) == 0.0);
	Check("gamma6: a building", Library::Gamma6::Academy_Bonus(&hut) == 1.0);
	Check("gamma6: another house's, none", Library::Gamma6::Academy_Bonus(&foreign) == 0.0);
	vehicle.Veterancy.Veterancy = 0.0f;
	Library::Gamma6::Academy(&vehicle);
	Check("gamma6: promoted when made", vehicle.Veterancy.Veterancy == 0.5f);
	jet.Veterancy.Veterancy = 0.0f;
	Library::Gamma6::Academy(&jet);
	Check("gamma6: elite", jet.Veterancy.IsElite());
	beast.Veterancy.Veterancy = 2.0f;
	Library::Gamma6::Academy(&beast);
	Check("gamma6: a higher level stays", beast.Veterancy.Veterancy == 2.0f);
	academy.InLimbo = true;
	Check("gamma6: an academy in limbo, none", Library::Gamma6::Academy_Bonus(&hut) == 0.0);
	academy.InLimbo = false;
	Library::Clear();
	mine.Buildings.Clear();
	// Their destructors ask the owner for the weapons their types grant.
	academy.Type = &shed;
	wings.Type = &shed;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestAcademy();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
