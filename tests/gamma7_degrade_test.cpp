// Library Gamma 7 (Ares 0.A): Trivial Structure Damage. The global and
// per-building keys; which houses degrade ([Country] Degrades, the map's
// [House] Degrades in a mission, MultiplayPassive); Degrade_Update under
// low power when the damage-delay timer runs out. The hook
// (HouseClass::Update) is checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <memory>

using namespace W12n;

namespace {

void TestDegrade()
{
	CCINIClass ini;
	ini.WriteString("General", "Degrade.Enabled", "yes");
	ini.WriteString("General", "Degrade.AmountConsumer", "5");
	ini.WriteString("G7DGFORT", "Degrade.Amount", "7");
	ini.WriteString("G7DGFORT", "Degrade.Percentage", "25%");
	ini.WriteString("G7DGNOPE", "Degrades", "no");
	BuildingTypeClass & plant = *new BuildingTypeClass("G7DGPLANT"); // kept
	plant.Power = 100;
	plant.Strength = 100;
	BuildingTypeClass & radar = *new BuildingTypeClass("G7DGRADAR"); // kept
	radar.Drain = 50;
	radar.Strength = 100;
	BuildingTypeClass & fort = *new BuildingTypeClass("G7DGFORT"); // kept
	fort.Strength = 100;

	HouseTypeClass land("G7DGLAND");
	HouseTypeClass passive("G7DGPASSIVE");
	passive.MultiplayPassive = true;
	HouseTypeClass nope("G7DGNOPE");
	land.ArrayIndex = 0;
	passive.ArrayIndex = 1;
	nope.ArrayIndex = 2;
	HouseTypeClass * countries[3] = {&land, &passive, &nope};
	LentArray<HouseTypeClass *> lent(HouseTypeClass::Array, countries, 3);

	auto house = std::make_unique<HouseClass>();
	house->Type = &land;
	house->ArrayIndex = 0;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Library::Read_General(&ini);
	Check("gamma6: no house degrades", !Library::Gamma7::Degrades(house.get()));

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Library::Read_General(&ini);
	for (BuildingTypeClass * type : {&plant, &radar, &fort}) {
		Library::Read_Techno_Type(type, &ini);
	}
	for (HouseTypeClass * country : countries) {
		Library::Gamma7::Read_Degrade_Country(country, &ini);
	}
	CheckIs("gamma7: a producer's amount (AmountNormal 0)", Library::Gamma7::Degrade_Amount(&plant), 0);
	CheckIs("gamma7: a consumer's (AmountConsumer)", Library::Gamma7::Degrade_Amount(&radar), 5);
	CheckIs("gamma7: Degrade.Amount", Library::Gamma7::Degrade_Amount(&fort), 7);
	Check("gamma7: ConditionYellow by default",
		Library::Gamma7::Degrade_Percentage(&radar) == RulesClass::Instance->ConditionYellow);
	Check("gamma7: Degrade.Percentage", Library::Gamma7::Degrade_Percentage(&fort) == 0.25);
	Check("gamma7: a country degrades", Library::Gamma7::Degrades(house.get()));
	house->Type = &passive;
	Check("gamma7: not a passive one", !Library::Gamma7::Degrades(house.get()));
	house->Type = &nope;
	Check("gamma7: not with Degrades=no", !Library::Gamma7::Degrades(house.get()));
	house->Type = &land;

	CCINIClass map;
	map.WriteString("G7DGLAND", "Degrades", "no");
	Library::Gamma7::Read_Map_Degrades(&map);
	int const mode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	Check("gamma7: the map's house in a mission", !Library::Gamma7::Degrades(house.get()));
	SessionClass::Instance.GameMode = 1;
	Check("gamma7: the country's in a match", Library::Gamma7::Degrades(house.get()));
	SessionClass::Instance.GameMode = 0;
	Library::Gamma7::Read_Map_Degrades(nullptr);

	// The update.
	FakeBuilding first;
	first.Type = &radar;
	first.Owner = house.get();
	Place(first, Centre(3, 3));
	FakeBuilding second;
	second.Type = &fort;
	second.Owner = house.get();
	Place(second, Centre(5, 5));
	second.Health = 20;
	FakeBuilding third;
	third.Type = &plant;
	third.Owner = house.get();
	Place(third, Centre(7, 7));
	BuildingClass * buildings[3] = {&first, &second, &third};
	LentArray<BuildingClass *> lentBuildings(BuildingClass::Array, buildings, 3);
	house->PowerOutput = 100;
	house->PowerDrain = 50;
	house->DamageDelayTimer.StartTime = Unsorted::CurrentFrame;
	house->DamageDelayTimer.TimeLeft = 0;
	Library::Gamma7::Degrade_Update(house.get());
	Check("gamma7: full power, none", first.DamagesReceived == 0 && house->DamageDelayTimer.GetTimeLeft() > 0);
	house->PowerDrain = 150;
	Library::Gamma7::Degrade_Update(house.get());
	Check("gamma7: the timer not run out, none", first.DamagesReceived == 0);
	house->DamageDelayTimer.TimeLeft = 0;
	Library::Gamma7::Degrade_Update(house.get());
	Check("gamma7: a consumer above yellow takes 5", first.DamagesReceived == 1 && first.LastDamage == 5);
	Check("gamma7: one at its 25% does not", second.DamagesReceived == 0);
	Check("gamma7: a producer's 0 does not", third.DamagesReceived == 0);
	second.Health = 30;
	house->DamageDelayTimer.TimeLeft = 0;
	Library::Gamma7::Degrade_Update(house.get());
	Check("gamma7: above it, 7", second.DamagesReceived == 1 && second.LastDamage == 7 && first.DamagesReceived == 2);
	Library::Clear();
	house->DamageDelayTimer.TimeLeft = 0;
	Library::Gamma7::Degrade_Update(house.get());
	Check("not chosen: none", first.DamagesReceived == 2);
	SessionClass::Instance.GameMode = mode;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestDegrade();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
