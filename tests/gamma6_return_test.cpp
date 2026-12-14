// Library Gamma 6 (Ares 0.6): tech structures that return to neutral,
// [General] ReturnStructures= and [BuildingType] Returnable=. The hooks
// (BuildingClass::SetOwningHouse, HouseClass::DestroyAll, ~TechnoClass) are
// checked by the code review; the building's slot 245 is the fake's
// recorder.

#include "w12n_common.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

void TestReturn(World & world)
{
	world.Reset();
	LentRules lent;
	CCINIClass * const savedIni = CCINIClass::INI_Rules;
	CCINIClass rulesmd;
	CCINIClass::INI_Rules = &rulesmd;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 5; // a skirmish

	static HouseTypeClass passiveCountry;
	passiveCountry.MultiplayPassive = true;
	static HouseTypeClass playerCountry;
	HouseClass & neutral = *new HouseClass; // kept
	neutral.ArrayIndex = 2;
	neutral.Type = &passiveCountry;
	HouseClass & loser = *new HouseClass; // kept
	loser.ArrayIndex = 3;
	loser.Type = &playerCountry;
	HouseClass & winner = *new HouseClass; // kept
	winner.ArrayIndex = 4;
	winner.Type = &playerCountry;

	static BuildingTypeClass derrick;
	static BuildingTypeClass hospital;
	static BuildingTypeClass barracks;
	std::strcpy(derrick.ID, "G6DERRICK");
	std::strcpy(hospital.ID, "G6HOSPITAL");
	std::strcpy(barracks.ID, "G6BARRACKS");
	rulesmd.WriteString("General", "ReturnStructures", "yes");
	rulesmd.WriteString("G6HOSPITAL", "Returnable", "no");
	auto const readAll = [&]() {
		Library::Read_Techno_Type(&derrick, &rulesmd);
		Library::Read_Techno_Type(&hospital, &rulesmd);
		Library::Read_Techno_Type(&barracks, &rulesmd);
		Library::Read_General(&rulesmd);
	};

	FakeBuilding & oil = *new FakeBuilding; // kept
	oil.Type = &derrick;
	oil.Owner = &loser;
	FakeBuilding & clinic = *new FakeBuilding; // kept
	clinic.Type = &hospital;
	clinic.Owner = &loser;
	FakeBuilding & own = *new FakeBuilding; // kept
	own.Type = &barracks;
	own.Owner = &loser;

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	readAll();
	Library::Gamma6::Note_Owner(&oil, &neutral);
	Check("gamma5: destroyed as before", !Library::Gamma6::Return_Building(&oil, &loser) && oil.OwningHousesSet == 0);

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	readAll();
	// Taken from the neutral house, then passed on between players.
	Library::Gamma6::Note_Owner(&oil, &neutral);
	Library::Gamma6::Note_Owner(&oil, &winner);
	Library::Gamma6::Note_Owner(&clinic, &neutral);
	Library::Gamma6::Note_Owner(&own, &winner);
	Check("return: back to the neutral house", Library::Gamma6::Return_Building(&oil, &loser)
		&& oil.OwningHousesSet == 1 && oil.LastOwningHouseSet == &neutral && !oil.LastOwningHouseAnnounce);
	Check("return: Returnable=no is destroyed", !Library::Gamma6::Return_Building(&clinic, &loser) && clinic.OwningHousesSet == 0);
	Check("return: never neutral's, destroyed", !Library::Gamma6::Return_Building(&own, &loser) && own.OwningHousesSet == 0);

	SessionClass::Instance.GameMode = 0;
	Check("return: not in a campaign", !Library::Gamma6::Return_Building(&oil, &loser) && oil.OwningHousesSet == 1);
	SessionClass::Instance.GameMode = 5;

	Library::Gamma6::Forget_Techno(&oil);
	Check("return: forgotten with the building", !Library::Gamma6::Return_Building(&oil, &loser) && oil.OwningHousesSet == 1);

	// ReturnStructures=no: only a building that says Returnable=yes.
	CCINIClass map;
	map.WriteString("General", "ReturnStructures", "no");
	map.WriteString("G6BARRACKS", "Returnable", "yes");
	Library::Read_Techno_Type(&barracks, &map);
	Library::Read_General(&map);
	Library::Gamma6::Note_Owner(&oil, &neutral);
	FakeBuilding & hut = *new FakeBuilding; // kept
	hut.Type = &barracks;
	hut.Owner = &loser;
	Library::Gamma6::Note_Owner(&hut, &neutral);
	Check("map: ReturnStructures=no", !Library::Gamma6::Return_Building(&oil, &loser));
	Check("map: Returnable=yes", Library::Gamma6::Return_Building(&hut, &loser) && hut.LastOwningHouseSet == &neutral);

	Library::Clear();
	SessionClass::Instance.GameMode = savedMode;
	CCINIClass::INI_Rules = savedIni;
}

} // namespace

int main()
{
	World & world = *new World; // kept
	TestReturn(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
