// Library Gamma 2 (Ares 0.2): paradrops and parachutes per country and
// side: [Country] ParaDrop.Types=, ParaDrop.Num=, ParaDrop.Aircraft=,
// Parachute.Anim=; [Side] ParaDrop.Aircraft=, Parachute.Anim=.

#include "w10a_world.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "side/sideclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

void TestDrops()
{
	SideClass sides[2];
	char const * const names[2] = {"GDI", "Nod"};
	SideClass * sideItems[2];
	for (int index = 0; index < 2; ++index) {
		std::strcpy(sides[index].ID, names[index]);
		sideItems[index] = &sides[index];
	}
	LentArray<SideClass *> lentSides(SideClass::Array, sideItems, 2);
	HouseTypeClass * countries[2];
	for (int i = 0; i < 2; ++i) {
		countries[i] = new HouseTypeClass; // kept: types outlive the arrays they are lent to
		std::snprintf(countries[i]->ID, sizeof(countries[i]->ID), "G2DLand%d", i);
	}
	LentArray<HouseTypeClass *> lentCountries(HouseTypeClass::Array, countries, 2);
	AircraftTypeClass & plane = *new AircraftTypeClass("G2DPLANE"); // kept: registered
	AircraftTypeClass & sidePlane = *new AircraftTypeClass("G2DSPLANE");
	AnimTypeClass & chute = *new AnimTypeClass("G2DCHUTE");
	AnimTypeClass & sideChute = *new AnimTypeClass("G2DSCHUTE");
	AnimTypeClass & standard = *new AnimTypeClass("G2DPARACH");
	CCINIClass ini;
	ini.WriteString("G2DLand0", "ParaDrop.Types", "G2DGI");
	ini.WriteString("G2DLand0", "ParaDrop.Aircraft", "G2DPLANE");
	ini.WriteString("G2DLand0", "Parachute.Anim", "G2DCHUTE");
	ini.WriteString("Nod", "ParaDrop.Aircraft", "G2DSPLANE");
	ini.WriteString("Nod", "Parachute.Anim", "G2DSCHUTE");
	ini.WriteString("Nod", "ParaDrop.Num", "3");
	static HouseClass house;
	house.Type = countries[0];
	house.SideIndex = 0;
	FakeInfantry trooper;
	trooper.Owner = &house;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_General(&ini);
	Check("gamma1: no country lists", !Library::Gamma1::Para_Drop(&house, -1, nullptr));
	Check("gamma1: the plane given", Library::Gamma1::Drop_Plane(&house, 7) == 7);
	Check("gamma1: the rules' parachute", Library::Gamma1::Parachute_Anim(&trooper, &standard) == &standard);

	Library::Select(Library::Id::Gamma2);
	Library::Read_General(&ini);
	Check("the country's lists: taken", Library::Gamma1::Para_Drop(&house, -1, nullptr));
	Check("the country's aircraft", Library::Gamma1::Drop_Plane(&house, 7) == plane.ArrayIndex);
	Check("the country's parachute", Library::Gamma1::Parachute_Anim(&trooper, &standard) == &chute);
	house.Type = countries[1];
	house.SideIndex = 1;
	Check("no country keys: the side's aircraft", Library::Gamma1::Drop_Plane(&house, 7) == sidePlane.ArrayIndex);
	Check("and the side's parachute", Library::Gamma1::Parachute_Anim(&trooper, &standard) == &sideChute);
	house.SideIndex = 0;
	Check("neither: the plane given", Library::Gamma1::Drop_Plane(&house, 7) == 7);
	Check("and the rules' parachute", Library::Gamma1::Parachute_Anim(&trooper, &standard) == &standard);
	Check("and gamemd's paradrop", !Library::Gamma1::Para_Drop(&house, -1, nullptr));

	Library::Clear();
	house.Type = countries[0];
	Check("cleared: the plane given", Library::Gamma1::Drop_Plane(&house, 7) == 7);
	Check("cleared: the rules' parachute", Library::Gamma1::Parachute_Anim(&trooper, &standard) == &standard);
	trooper.Owner = nullptr;
	house.Type = nullptr;
}

} // namespace

int main()
{
	static World world;
	TestDrops();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
