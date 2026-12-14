// Library Gamma 6 (Ares 0.8): Toggle Power. [General] TogglePowerAllowed=
// (no: the command does nothing, gamemd's cursors), TogglePowerCursor= and
// TogglePowerNoCursor= (gamemd's cannot cursor by default; one line or
// separate keys; no minimap form), the power-off image for the owner and
// observers only (beside the wrench when both show), and the AI's
// toggling ([IQ] TogglePower=, [General] TogglePowerDelay=: super weapon
// buildings off first, base defences last; back on in the reverse order
// while the power lasts; not while drained or blacked out). The command
// itself, the cursor hook (DisplayClass) and the drawing (TechnoClass::
// DrawExtras) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/gamma6cursor.h"
#include "library/library.h"

#include <cstdio>

using namespace W12n;

int main()
{
	static World world;
	world.Reset();
	CCINIClass rules;
	rules.WriteString("General", "TogglePowerAllowed", "yes");
	rules.WriteString("General", "TogglePowerCursor", "100,5,3,40,2,Left,Top");
	rules.WriteString("General", "TogglePowerDelay", "10");
	rules.WriteString("IQ", "TogglePower", "2");

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	Library::Read_General(&rules);
	Check("gamma5: not allowed", !Library::Gamma6::Toggle_Allowed() && Library::Gamma6::Toggle_Cursor(0x21) == -1);

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	CCINIClass none;
	Library::Read_General(&none);
	Check("gamma6: not allowed by default", !Library::Gamma6::Toggle_Allowed()
		&& Library::Gamma6::Toggle_Cursor_Data(Library::Gamma6::TogglePowerCursorId) == nullptr);
	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Library::Read_General(&rules);
	Check("gamma6: TogglePowerAllowed=", Library::Gamma6::Toggle_Allowed());
	Check("gamma6: the two actions' cursors", Library::Gamma6::Toggle_Cursor(0x21) == Library::Gamma6::TogglePowerCursorId
		&& Library::Gamma6::Toggle_Cursor(0x22) == Library::Gamma6::TogglePowerNoCursorId
		&& Library::Gamma6::Toggle_Cursor(0x0C) == -1);
	DisplayClass::MouseCursor const * const may = Library::Gamma6::Toggle_Cursor_Data(Library::Gamma6::TogglePowerCursorId);
	DisplayClass::MouseCursor const * const mayNot = Library::Gamma6::Toggle_Cursor_Data(Library::Gamma6::TogglePowerNoCursorId);
	Check("gamma6: TogglePowerCursor=, no minimap form", may != nullptr && may->Frame == 100 && may->Count == 5
		&& may->Interval == 3 && may->MiniFrame == -1 && may->HotX == 0 && may->HotY == 0);
	Check("gamma6: TogglePowerNoCursor= by default gamemd's", mayNot != nullptr
		&& mayNot->Frame == DisplayClass::Cursors[60].Frame && mayNot->MiniFrame == -1);

	BuildingTypeClass & silo = *new BuildingTypeClass("G6TPSILO"); // kept
	BuildingTypeClass & lab = *new BuildingTypeClass("G6TPLAB"); // kept
	BuildingTypeClass & gun = *new BuildingTypeClass("G6TPGUN"); // kept
	BuildingTypeClass & plant = *new BuildingTypeClass("G6TPPLANT"); // kept
	for (BuildingTypeClass * type : {&silo, &lab, &gun}) {
		type->TogglePower = true;
		type->Drain = 50;
	}
	silo.SuperWeapon = 0;
	gun.IsBaseDefense = true;
	plant.Power = 200;
	HouseClass & ai = *new HouseClass; // kept
	HouseClass & player = *new HouseClass; // kept
	ai.IQLevel2 = 3;
	FakeBuilding superSilo;
	FakeBuilding research;
	FakeBuilding tower;
	superSilo.Type = &silo;
	research.Type = &lab;
	tower.Type = &gun;
	int x = 5;
	for (FakeBuilding * building : {&superSilo, &research, &tower}) {
		building->Owner = &ai;
		building->HasPower = true;
		Place(*building, Centre(x++, 5));
		ai.Buildings.AddItem(building);
	}
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	research.HasPower = false;
	Check("gamma6: no power-off image for another house", !Library::Gamma6::Shows_Power_Off(&research));
	HouseClass::CurrentPlayer = &ai;
	Check("gamma6: the owner's", Library::Gamma6::Shows_Power_Off(&research));
	research.IsBeingRepaired = true;
	Check("gamma6: wrench and image apart", Library::Gamma6::Marker_Shift(&research, true) <= 0
		&& Library::Gamma6::Marker_Shift(&research, false) >= 0);
	research.IsBeingRepaired = false;
	research.HasPower = true;
	HouseClass::CurrentPlayer = &player;

	Unsorted::CurrentFrame = 1000;
	ai.PowerOutput = 100;
	ai.PowerDrain = 150;
	Check("gamma6: one off, the super weapon's first", Library::Gamma6::Power_Update(&ai) == 1 && !superSilo.HasPower
		&& research.HasPower && tower.HasPower);
	ai.PowerDrain = 150; // still 50 short
	Check("gamma6: not before TogglePowerDelay=", Library::Gamma6::Power_Update(&ai) == 0);
	Unsorted::CurrentFrame = 1010;
	Check("gamma6: then the next, the defence last", Library::Gamma6::Power_Update(&ai) == 1 && !research.HasPower
		&& tower.HasPower);
	ai.PowerOutput = 200;
	ai.PowerDrain = 50;
	Unsorted::CurrentFrame = 1020;
	ai.PowerBlackoutTimer.Start(100);
	Check("gamma6: not while blacked out", Library::Gamma6::Power_Update(&ai) == 0);
	ai.PowerBlackoutTimer = CDTimerClass{};
	Unsorted::CurrentFrame = 1030;
	Check("gamma6: both on again while the power lasts", Library::Gamma6::Power_Update(&ai) == 2 && superSilo.HasPower
		&& research.HasPower);
	ai.IQLevel2 = 1;
	ai.PowerDrain = 400;
	Unsorted::CurrentFrame = 1040;
	Check("gamma6: below [IQ] TogglePower=, nothing", Library::Gamma6::Power_Update(&ai) == 0);

	HouseClass::CurrentPlayer = savedPlayer;
	ai.Buildings.Clear();
	silo.SuperWeapon = -1; // no super weapons in this world
	Library::Clear();
	Check("cleared: not allowed", !Library::Gamma6::Toggle_Allowed());
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
