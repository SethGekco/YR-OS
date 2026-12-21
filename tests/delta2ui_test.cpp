// Library Delta 2 (Phobos 0.2 to 0.2.2.2), batch h: the sidebar's
// harvester counter and producing progress and the two hotkeys
// (src/library/delta2ui.cpp). The counter's count and colour,
// Harvester.Counted=, the next idle harvester, the object dumped and the
// commands added, and nothing without the series. The drawing hooks
// (TabDataClass::Draw and Update, ShapeButtonClass::Draw) are checked by
// the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "command/commandclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/delta2.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "side/sideclass.h"
#include "mission/missioncontrolclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <memory>

using namespace W12n;

namespace {

void Place(FakeUnit & unit, UnitTypeClass & type, HouseClass * owner, Mission mission)
{
	unit.Type = &type;
	unit.Owner = owner;
	unit.IsAlive = true;
	unit.IsOnMap = true;
	unit.InLimbo = false;
	unit.Health = 100;
	unit.CurrentMission = mission;
	unit.Location = CoordStruct{3 * 256 + 128, 5 * 256 + 128, 0};
}

void Next_Frame()
{
	++Unsorted::CurrentFrame;
}

void TestCounter()
{
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto ours = std::make_unique<HouseClass>();
	ours->Type = &country;
	ours->ArrayIndex = 0;
	auto theirs = std::make_unique<HouseClass>();
	theirs->Type = &country;
	theirs->ArrayIndex = 1;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = ours.get();

	UnitTypeClass & miner = *new UnitTypeClass("D2HMINER");   // kept
	miner.Harvester = true;
	miner.Strength = 200;
	UnitTypeClass & tank = *new UnitTypeClass("D2HTANK");     // kept
	UnitTypeClass & cart = *new UnitTypeClass("D2HCART");     // kept
	cart.Harvester = true;
	UnitTypeClass & slaver = *new UnitTypeClass("D2HSLAVER"); // kept
	InfantryTypeClass & slave = *new InfantryTypeClass("D2HSLAVE"); // kept
	slaver.Enslaves = &slave;
	BuildingTypeClass & derrick = *new BuildingTypeClass("D2HDERRICK"); // kept
	CCINIClass rules;
	rules.WriteString("D2HTANK", "Harvester.Counted", "yes");
	rules.WriteString("D2HCART", "Harvester.Counted", "no");
	rules.WriteString("D2HDERRICK", "Harvester.Counted", "yes");
	INIClass ui;
	ui.WriteString("Sidebar", "HarvesterCounter.Show", "yes");
	ui.WriteString("Sidebar", "HarvesterCounter.ConditionYellow", "99%");
	ui.WriteString("Sidebar", "HarvesterCounter.ConditionRed", "0.5");
	ui.WriteString("Sidebar", "ProducingProgress.Show", "yes");

	FakeUnit working;
	Place(working, miner, ours.get(), Mission::Harvest);
	FakeUnit unloading;
	Place(unloading, miner, ours.get(), Mission::Unload);
	FakeUnit idle;
	Place(idle, miner, ours.get(), Mission::Guard);
	FakeUnit moving;
	Place(moving, tank, ours.get(), Mission::Move);
	FakeUnit uncounted;
	Place(uncounted, cart, ours.get(), Mission::Guard);
	FakeUnit master;
	Place(master, slaver, ours.get(), Mission::Sleep);
	FakeUnit enemy;
	Place(enemy, miner, theirs.get(), Mission::Harvest);
	FakeBuilding pump;
	pump.Type = &derrick;
	pump.Owner = ours.get();
	pump.IsAlive = true;
	pump.IsOnMap = true;
	pump.InLimbo = false;
	pump.Health = 100;

	Library::Clear();
	Library::Delta2::Read_UI_Keys(&ui);
	Library::Read_Techno_Type(&tank, &rules);
	int active = -1;
	int total = -1;
	Next_Frame();
	Check("not chosen: no counter", !Library::Delta2::Harvesters(&active, &total));
	Check("not chosen: no idle harvester", Library::Delta2::Next_Idle_Harvester(nullptr) == nullptr);
	Check("not chosen: no progress", Library::Delta2::Tab_Progress_Frame(0, 10) == -1);
	Library::Select(Library::Id::Delta2);
	Library::Read_Techno_Type(&tank, &rules);
	Library::Read_Techno_Type(&cart, &rules);
	Library::Read_Techno_Type(&derrick, &rules);
	Next_Frame();
	Check("chosen: the counter", Library::Delta2::Harvesters(&active, &total));
	// Counted: the three miners, the tank (Counted=yes), the slaver
	// (Enslaves=) and the derrick; not the cart (Counted=no) nor theirs.
	CheckIs("six counted", total, 6);
	// Active: harvesting, unloading and the working derrick.
	CheckIs("three active", active, 3);
	Check("3 of 6 (50%): red", Library::Delta2::Counter_Color(7) == Drawing::RGB_To_Int(255, 0, 0));
	idle.CurrentMission = Mission::Harvest;
	Check("not redrawn yet: changed", Library::Delta2::Counter_Changed());
	Next_Frame();
	Library::Delta2::Harvesters(&active, &total);
	CheckIs("one more at work", active, 4);
	Check("4 of 6: yellow", Library::Delta2::Counter_Color(7) == Drawing::RGB_To_Int(255, 255, 0));
	moving.CurrentMission = Mission::Harvest;
	master.CurrentMission = Mission::Harvest;
	Next_Frame();
	Check("6 of 6: the credits' colour", Library::Delta2::Counter_Color(7) == 7);
	pump.EMPLockRemaining = 100;
	Next_Frame();
	Library::Delta2::Harvesters(&active, &total);
	CheckIs("the derrick under EMP: idle", active, 5);
	pump.EMPLockRemaining = 0;
	moving.CurrentMission = Mission::Move;
	master.CurrentMission = Mission::Sleep;
	idle.CurrentMission = Mission::Guard;

	// The next idle one: the guard, then (after it) the sleeping slaver,
	// then round to the guard again.
	TechnoClass * const first = Library::Delta2::Next_Idle_Harvester(nullptr);
	Check("the first idle one: the guard", first == &idle);
	Check("after it: the sleeper", Library::Delta2::Next_Idle_Harvester(first) == &master);
	Check("after the sleeper: round to the guard", Library::Delta2::Next_Idle_Harvester(&master) == &idle);
	HouseClass::CurrentPlayer = theirs.get();
	Check("theirs: their miner harvests, none idle", Library::Delta2::Next_Idle_Harvester(nullptr) == nullptr);
	HouseClass::CurrentPlayer = ours.get();

	// No factory producing: no progress frame.
	Check("no factory: no progress", Library::Delta2::Tab_Progress_Frame(3, 10) == -1);

	// The object dumped: the hovered techno, else the last selected.
	ObjectClass::CurrentObjects.Clear();
	ObjectClass::CurrentObjects.AddItem(&working);
	ObjectClass::CurrentObjects.AddItem(&moving);
	Check("nothing hovered: the last selected", Library::Delta2::Dump_Target() == &moving);
	idle.IsMouseHovering = true;
	Check("hovered: that one", Library::Delta2::Dump_Target() == &idle);
	idle.IsMouseHovering = false;
	ObjectClass::CurrentObjects.Clear();
	char line[0x100] = {};
	Check("dumped", Library::Delta2::Dump_Object_Info(&working, line, sizeof(line)));
	Check("its line: type, health and cell", std::strcmp(line, "D2HMINER: health 100 of 200, cell 3,5") == 0);
	Check("nothing to dump", !Library::Delta2::Dump_Object_Info(nullptr, line, sizeof(line)));

	// Reset: Harvester.Counted= forgotten (the cart counts again).
	Library::Delta2::Reset_UI();
	Next_Frame();
	Library::Delta2::Harvesters(&active, &total);
	// The three miners, the cart and the slaver.
	CheckIs("reset: the cart counts, the tank and derrick not", total, 5);

	// uimd.ini off: no counter.
	INIClass off;
	off.WriteString("Sidebar", "HarvesterCounter.Show", "no");
	off.WriteString("Sidebar", "ProducingProgress.Show", "no");
	Library::Delta2::Read_UI_Keys(&off);
	Next_Frame();
	Check("Show=no: no counter", !Library::Delta2::Harvesters(&active, &total));
	Check("Show=no: no progress", Library::Delta2::Tab_Progress_Frame(0, 10) == -1);

	// Delta 4: RA2MD.INI [Phobos] ShowHarvesterCounter=no hides it.
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Library::Delta2::Read_UI_Keys(&ui);
	Next_Frame();
	Check("delta4: the counter", Library::Delta2::Harvesters(&active, &total));
	CCINIClass::INI_RA2MD.WriteBool("Phobos", "ShowHarvesterCounter", false);
	Library::Delta4::Read_User_Toggles();
	Check("delta4 ShowHarvesterCounter=no: no counter", !Library::Delta2::Harvesters(&active, &total));
	CCINIClass::INI_RA2MD.Clear("Phobos", "ShowHarvesterCounter");
	Library::Delta4::Read_User_Toggles();

	// Delta 6 (Phobos 0.5): the side's ColorGreen=, HideMaxValue= and
	// OnlyMaxValue=; Delta 5 reads none of them.
	SideClass & d6side = *new SideClass("D2HSIDE6"); // kept
	country.SideIndex = SideClass::Array.FindItemIndex(&d6side);
	CCINIClass sides;
	sides.WriteString("D2HSIDE6", "Sidebar.HarvesterCounter.ColorGreen", "0,200,10");
	sides.WriteString("D2HSIDE6", "Sidebar.HarvesterCounter.OnlyMaxValue", "yes");
	moving.CurrentMission = Mission::Harvest;
	master.CurrentMission = Mission::Harvest;
	idle.CurrentMission = Mission::Harvest;
	uncounted.CurrentMission = Mission::Harvest;
	for (Library::Id const id : {Library::Id::Delta5, Library::Id::Delta6}) {
		bool const six = id == Library::Id::Delta6;
		Library::Clear();
		Library::Select(id);
		Library::Delta2::Read_UI_Keys(&ui);
		Library::Delta2::Read_UI_Rules(&sides);
		Next_Frame();
		Library::Delta2::Harvesters(&active, &total);
		Check(six ? "delta6: all at work" : "delta5: all at work", active == total && total > 0);
		Check(six ? "delta6 ColorGreen: above yellow" : "delta5: the text's own above yellow",
			Library::Delta2::Counter_Color(7) == (six ? Drawing::RGB_To_Int(0, 200, 10) : 7u));
		Check(six ? "delta6 OnlyMaxValue: the total only" : "delta5: active/total",
			Library::Delta2::Counter_Numbers() == (six ? 2 : 0));
	}
	sides.WriteString("D2HSIDE6", "Sidebar.HarvesterCounter.HideMaxValue", "yes");
	Library::Delta2::Read_UI_Rules(&sides);
	Check("delta6 HideMaxValue: the working count only", Library::Delta2::Counter_Numbers() == 1);
	CCINIClass plain;
	plain.WriteString("D2HSIDE6", "Sidebar.HarvesterCounter.ColorGreen", "");
	plain.WriteString("D2HSIDE6", "Sidebar.HarvesterCounter.ColorYellow", "1,2,3");
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	Library::Delta2::Read_UI_Keys(&ui);
	Library::Delta2::Read_UI_Rules(&plain);
	Next_Frame();
	Check("delta6 empty ColorGreen=: the text's own", Library::Delta2::Counter_Color(7) == 7);
	Check("delta6 no max keys: active/total", Library::Delta2::Counter_Numbers() == 0);
	country.SideIndex = -1;

	HouseClass::CurrentPlayer = savedPlayer;
	Library::Clear();
}

CommandClass const * Find(char const * name)
{
	for (int i = 0; i < CommandClass::Array.Count; ++i) {
		if (std::strcmp(CommandClass::Array.Items[i]->GetName(), name) == 0) {
			return CommandClass::Array.Items[i];
		}
	}
	return nullptr;
}

void TestCommands()
{
	int const before = CommandClass::Array.Count;
	Library::Clear();
	Library::Delta2::Add_UI_Commands();
	CheckIs("not chosen: no commands", CommandClass::Array.Count, before);
	Library::Select(Library::Id::Delta2);
	Library::Delta2::Add_UI_Commands();
	CheckIs("chosen: two commands", CommandClass::Array.Count, before + 2);
	Check("NextIdleHarvester", Find("NextIdleHarvester") != nullptr);
	Check("DumpObjectInfo", Find("DumpObjectInfo") != nullptr);
	while (CommandClass::Array.Count > before) {
		CommandClass * const made = CommandClass::Array.Items[CommandClass::Array.Count - 1];
		CommandClass::Array.RemoveItem(CommandClass::Array.Count - 1);
		delete made;
	}
	Library::Clear();
}

// LIBRARY Delta6 Deselect Object and Deselect 5 Objects (Phobos 0.5).
void TestDeselect()
{
	int const before = CommandClass::Array.Count;
	Library::Clear();
	Library::Select(Library::Id::Delta5);
	Library::Delta6::Add_Commands();
	CheckIs("delta5: no deselect commands", CommandClass::Array.Count, before);
	Library::Select(Library::Id::Delta6);
	Library::Delta6::Add_Commands();
	CheckIs("delta6: two commands", CommandClass::Array.Count, before + 2);
	CommandClass const * const one = Find("DeselectObject");
	CommandClass const * const five = Find("DeselectObject5");
	Check("delta6: DeselectObject and DeselectObject5", one != nullptr && five != nullptr);
	DynamicVectorClass<ObjectClass *> & selected = ObjectClass::CurrentObjects;
	selected.Clear();
	FakeObject objects[7];
	for (FakeObject & object : objects) {
		object.IsSelected = true;
		selected.AddItem(&object);
	}
	if (one != nullptr && five != nullptr) {
		one->Execute(0);
		Check("Deselect Object: the last selected out", selected.Count == 6 && !objects[6].IsSelected
			&& objects[5].IsSelected && selected.Items[5] == &objects[5]);
		five->Execute(0);
		Check("Deselect 5 Objects: the last five out", selected.Count == 1 && selected.Items[0] == &objects[0]
			&& objects[0].IsSelected && !objects[1].IsSelected);
		five->Execute(0);
		Check("fewer than five: all out", selected.Count == 0 && !objects[0].IsSelected);
		one->Execute(0);
		CheckIs("none selected: nothing", selected.Count, 0);
	}
	objects[0].IsSelected = false; // listed but not knowing it
	selected.AddItem(&objects[0]);
	CheckIs("a selection that does not know it: still taken out", Library::Delta6::Deselect_Last(1), 1);
	CheckIs("... the list empty", selected.Count, 0);
	selected.Clear();
	while (CommandClass::Array.Count > before) {
		CommandClass * const made = CommandClass::Array.Items[CommandClass::Array.Count - 1];
		CommandClass::Array.RemoveItem(CommandClass::Array.Count - 1);
		delete made;
	}
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestCounter();
	TestCommands();
	TestDeselect();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
