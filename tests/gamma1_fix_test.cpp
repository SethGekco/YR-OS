// Library Gamma 1 (Ares 0.1): the choice of the library and its Type 1
// fixes (AresManual.html, "Type 1 Fixes"), with the veteran cameos of
// "Initial Veteran Cameos" (Type 2).

#include "w10a_world.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <memory>

using namespace W10a;

namespace {

World * worldPointer = nullptr;

SHPStruct * Shape(int index)
{
	static char shapes[4];
	return reinterpret_cast<SHPStruct *>(&shapes[index]);
}

void TestChoice()
{
	Library::Clear();
	Check("none: no series", Library::Gamma_Series() == 0 && !Library::Gamma1::In_Series());
	Library::Select(Library::Find("gamma1"));
	Check("gamma1 by name (any case)", Library::Active(Library::Id::Gamma1) && Library::Gamma_Series() == 1
		&& Library::Gamma1::In_Series());
	Check("no RockPatch or NPatch with it", Library::Alpha_Series() == 0 && Library::Beta_Series() == 0);
	Check("its name", std::strcmp(Library::Name(Library::Id::Gamma1), "Gamma1") == 0);
	Library::Select(Library::Id::Beta3);
	Check("another family beside it", Library::Gamma_Series() == 1 && Library::Beta_Series() == 3);
	Library::Clear();
	Check("cleared", Library::Gamma_Series() == 0);
}

void TestPrism()
{
	Library::Clear();
	Check("gamemd: the read stands", Library::Gamma1::Prism_Support_Modifier(15000, false) == 15000);
	Library::Select(Library::Id::Gamma1);
	Check("gamma1, no key: the field back", Library::Gamma1::Prism_Support_Modifier(15000, false) == 150);
	Check("gamma1, the key: as read", Library::Gamma1::Prism_Support_Modifier(200, true) == 200);
	Library::Clear();
}

void TestCameos()
{
	InfantryTypeClass & gi = *new InfantryTypeClass; // kept: types outlive the arrays
	gi.Trainable = true;
	gi.Cameo = Shape(0);
	gi.AltCameo = Shape(1);
	UnitTypeClass & tank = *new UnitTypeClass;
	tank.Trainable = true;
	tank.Cameo = Shape(0);
	tank.AltCameo = Shape(1);
	UnitTypeClass & boat = *new UnitTypeClass;
	boat.Trainable = true;
	boat.Naval = true;
	boat.Cameo = Shape(2);
	boat.AltCameo = Shape(3);
	UnitTypeClass & elite = *new UnitTypeClass;
	elite.Cameo = Shape(2);
	elite.AltCameo = Shape(3);

	HouseTypeClass country;
	country.VeteranUnits.AddItem(&elite);
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	HouseClass * const oldPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = house.get();

	Library::Clear();
	house->WarFactoryInfiltrated = true;
	Check("gamemd: a naval vehicle's veteran cameo", boat.GetCameo() == Shape(3) && tank.GetCameo() == Shape(1));
	Check("gamemd: no country veteran cameo", elite.GetCameo() == Shape(2));
	Check("gamemd: no library cameo", Library::Gamma1::Cameo(&tank) == nullptr);

	Library::Select(Library::Id::Gamma1);
	Check("gamma1: no naval veteran cameo", boat.GetCameo() == Shape(2));
	Check("gamma1: the war factory's vehicles still", tank.GetCameo() == Shape(1));
	Check("gamma1: the country's veterans", elite.GetCameo() == Shape(3));
	Check("gamma1: infantry before a barracks is spied", gi.GetCameo() == Shape(0));
	house->BarracksInfiltrated = true;
	Check("gamma1: infantry after", gi.GetCameo() == Shape(1));
	house->WarFactoryInfiltrated = false;
	Check("gamma1: no spy, no veteran vehicle", tank.GetCameo() == Shape(0));
	tank.AltCameo = nullptr;
	country.VeteranUnits.AddItem(&tank);
	Check("gamma1: no AltCameo, the cameo", tank.GetCameo() == Shape(0));

	HouseClass::CurrentPlayer = oldPlayer;
	Library::Clear();
}

void TestHouses()
{
	HouseTypeClass country;
	auto mine = std::make_unique<HouseClass>();
	mine->Type = &country;
	mine->ArrayIndex = 0;
	auto theirs = std::make_unique<HouseClass>();
	theirs->Type = &country;
	theirs->ArrayIndex = 1;
	UnitTypeClass tank;
	FakeUnit chrono;
	chrono.Type = &tank;
	chrono.Owner = mine.get();
	FakeUnit friendly;
	friendly.Type = &tank;
	friendly.Owner = mine.get();
	FakeUnit enemy;
	enemy.Type = &tank;
	enemy.Owner = theirs.get();
	HouseClass * const oldPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = mine.get();

	Library::Clear();
	Check("gamemd: experience for a friend", Library::Gamma1::Temporal_Gains(&chrono, &friendly));
	Check("gamemd: guard for an enemy harvester", Library::Gamma1::May_Guard(&enemy));
	Check("gamemd: the move sound under a magnetron", (chrono.IsBeingManipulated = true, !Library::Gamma1::Hush_Move_Sound(&chrono)));
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: none for a friend", !Library::Gamma1::Temporal_Gains(&chrono, &friendly));
	Check("gamma1: an enemy's", Library::Gamma1::Temporal_Gains(&chrono, &enemy));
	Check("gamma1: no guard for an enemy's", !Library::Gamma1::May_Guard(&enemy));
	Check("gamma1: the player's own", Library::Gamma1::May_Guard(&friendly));
	Check("gamma1: no move sound under a magnetron", Library::Gamma1::Hush_Move_Sound(&chrono));
	chrono.IsBeingManipulated = false;
	Check("gamma1: the move sound otherwise", !Library::Gamma1::Hush_Move_Sound(&chrono));
	Check("gamma1: the other fixes on", Library::Gamma1::Delete_Stuck_Mutation() && Library::Gamma1::Skip_Cloaked_Targets());

	HouseClass::CurrentPlayer = oldPlayer;
	Library::Clear();
	Check("cleared: off", !Library::Gamma1::Delete_Stuck_Mutation() && !Library::Gamma1::Skip_Cloaked_Targets());
}

void TestVerses()
{
	WarheadTypeClass & warhead = *new WarheadTypeClass;
	warhead.Verses[1] = 0.01;
	warhead.Verses[2] = 0.02;
	warhead.Verses[3] = 0.03;
	Check("1%: no retaliation", !Library::Gamma1::Retaliates(&warhead, 1) && !Library::Gamma1::Acquires(&warhead, 1));
	Check("2%: retaliation, no acquisition", Library::Gamma1::Retaliates(&warhead, 2) && !Library::Gamma1::Acquires(&warhead, 2));
	Check("3%: both", Library::Gamma1::Retaliates(&warhead, 3) && Library::Gamma1::Acquires(&warhead, 3));
	Check("the executable's float tests let 1% and 2% through",
		warhead.Verses[1] > static_cast<double>(0.01f) && warhead.Verses[2] > static_cast<double>(0.02f));
}

} // namespace

int main()
{
	static World world;
	worldPointer = &world;
	TestChoice();
	TestPrism();
	TestCameos();
	TestHouses();
	TestVerses();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
