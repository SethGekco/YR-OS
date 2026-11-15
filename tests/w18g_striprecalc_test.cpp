// A strip's cameo buttons, a cameo added once, the cameo list rechecked
// against what the player can build, and the sidebar's calls of these
// (wave 18g), on the wave 10a world. Expected values by hand from the
// disassembly. The strips show 4 rows (8 slots): (400 - 0x1A - 167 - 7) /
// 50. The speech AddUnique asks for is not seen (no EVA stream).
// VERIFIES 0x6AC870
// VERIFIES 0x6A8330
// VERIFIES 0x6A93F0
// VERIFIES 0x6A94B0
// VERIFIES 0x6A87F0
// VERIFIES 0x6AA600
// VERIFIES 0x6A7D20
// VERIFIES 0x6A5ED0
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "tactical/tacticalclass.h"
#include "ui/shapebuttonclass.h"
#include "unittype/unittypeclass.h"

#include <vector>

using namespace W10a;

namespace {

World * world = nullptr;
HouseClass * player = nullptr;

int const Frame = 77;

// Types whose FindFactory (slot 37) answers the test's factory and records
// how it was asked.
template<class Base>
struct Asked : Base
{
	BuildingClass * FindFactory(bool allowOccupied, bool requirePower, bool requireCanBuild,
		HouseClass const * house) const override
	{
		++Calls;
		Occupied = allowOccupied;
		Power = requirePower;
		CanBuild = requireCanBuild;
		House = house;
		return Factory;
	}
	BuildingClass * Factory = nullptr;
	mutable int Calls = 0;
	mutable bool Occupied = false;
	mutable bool Power = true;
	mutable bool CanBuild = true;
	mutable HouseClass const * House = nullptr;
};

using Vehicle = Asked<UnitTypeClass>;
using Structure = Asked<BuildingTypeClass>;

void ClearOut()
{
	EventClass::OutList.Count = 0;
	EventClass::OutList.Head = 0;
	EventClass::OutList.Tail = 0;
}

EventClass const & Out(int index)
{
	return EventClass::OutList[index];
}

bool Listed(GadgetClass const * gadget)
{
	for (GadgetClass * at = DisplayClass::Buttons; at != nullptr; at = at->GetNext()) {
		if (at == gadget) {
			return true;
		}
	}
	return false;
}

// Every strip empty and quiet, tab `active` showing, the flags down.
void Calm(int active = 0)
{
	TabClass & tab = TabClass::Instance;
	for (int k = 0; k < 4; ++k) {
		StripClass & strip = tab.Tabs[k];
		strip.Index = k;
		strip.AllowedToDraw = false;
		strip.NeedsRedraw = false;
		strip.TopRowIndex = 0;
		strip.CameoCount = 0;
		for (BuildType & cameo : strip.Cameos) {
			cameo.ItemIndex = 0;
			cameo.ItemType = AbstractType::None;
			cameo.CurrentFactory = nullptr;
			cameo.unknown_10 = 0;
			cameo.Progress = StageClass{};
			cameo.FlashEndFrame = 0;
		}
		SidebarClass::TabButtons[k].IsOn = false;
		SidebarClass::TabButtons[k].GadgetClass::Enable();
	}
	tab.ActiveTabIndex = active;
	tab.unknown_5394 = 0;
	tab.unknown_5398 = 0;
	tab.unknown_53A0 = 0;
	tab.SidebarNeedsRedraw = false;
	SidebarClass::CameosChanged = false;
	TacticalClass::Instance->Redrawing = false;
	for (int i = 0; i < 240; ++i) {
		DisplayClass::Instance.RemoveButton(&SelectClass::Buttons[i]);
	}
	ClearOut();
}

void List(StripClass & strip, AbstractType kind, std::vector<int> const & indices)
{
	for (int index : indices) {
		BuildType & cameo = strip.Cameos[strip.CameoCount++];
		cameo.ItemType = kind;
		cameo.ItemIndex = index;
	}
}

bool Holds(StripClass const & strip, AbstractType kind, std::vector<int> const & indices)
{
	if (strip.CameoCount != static_cast<int>(indices.size())) {
		return false;
	}
	for (int i = 0; i < strip.CameoCount; ++i) {
		if (strip.Cameos[i].ItemType != kind || strip.Cameos[i].ItemIndex != indices[static_cast<std::size_t>(i)]) {
			return false;
		}
	}
	return true;
}

void TestStage()
{
	StageClass stage;
	stage.Value = 9;
	stage.HasChanged = true;
	stage.Timer.StartTime = 5;
	stage.Timer.Clock = 44;
	stage.Timer.TimeLeft = 6;
	stage.Rate = 7;
	stage.Step = 8;
	ConstructStage(stage);
	Check("stage: built", stage.Value == 0 && !stage.HasChanged && stage.Timer.StartTime == Frame
		&& stage.Timer.Clock == 44 && stage.Timer.TimeLeft == 0 && stage.Rate == 0 && stage.Step == 1);
}

void TestButtons()
{
	Calm();
	StripClass & strip = TabClass::Instance.Tabs[1];
	strip.AddButtons();
	bool all = true;
	for (int i = 0; i < 8; ++i) {
		all = all && Listed(&SelectClass::Buttons[60 + i]);
	}
	Check("buttons: tab 1's first 8 listed", all && !Listed(&SelectClass::Buttons[68]) && !Listed(&SelectClass::Buttons[0])
		&& SidebarClass::CameosChanged && !strip.AllowedToDraw);

	strip.Deactivate();
	bool none = true;
	for (int i = 0; i < 60; ++i) {
		none = none && !Listed(&SelectClass::Buttons[60 + i]);
	}
	Check("deactivate: hidden, all 60 off the list", none && !strip.AllowedToDraw);

	SidebarClass::CameosChanged = false;
	strip.Activate();
	all = true;
	for (int i = 0; i < 8; ++i) {
		all = all && Listed(&SelectClass::Buttons[60 + i]);
	}
	Check("activate: shown, the 8 listed", all && strip.AllowedToDraw && SidebarClass::CameosChanged
		&& !Listed(&SelectClass::Buttons[68]));
	strip.Deactivate();
}

void TestAddUnique()
{
	Calm();
	StripClass & strip = TabClass::Instance.Tabs[0];
	// The first cameo goes before the empty slot past the list.
	Check("add: a new cameo", strip.AddUnique(AbstractType::Special, 0) && strip.CameoCount == 1
		&& strip.Cameos[0].ItemType == AbstractType::Special && strip.Cameos[0].ItemIndex == 0 && strip.NeedsRedraw
		&& SidebarClass::CameosChanged);
	strip.NeedsRedraw = false;
	SidebarClass::CameosChanged = false;
	Check("add: listed already", !strip.AddUnique(AbstractType::Special, 0) && strip.CameoCount == 1
		&& !strip.NeedsRedraw && !SidebarClass::CameosChanged);
	strip.CameoCount = 76;
	Check("add: more than 75 listed", !strip.AddUnique(AbstractType::Special, 3) && strip.CameoCount == 76
		&& !strip.NeedsRedraw);
	strip.CameoCount = 1;
}

// The player's superweapons 0 .. 19, present unless named.
struct Supers
{
	explicit Supers(std::vector<int> const & absent)
	{
		for (int i = 0; i < 20; ++i) {
			Items[i] = &Storage[i];
			Storage[i].IsPresent = true;
		}
		for (int i : absent) {
			Storage[i].IsPresent = false;
		}
	}
	SuperClass Storage[20];
	SuperClass * Items[20];
};

void TestSupers()
{
	TabClass & tab = TabClass::Instance;
	StripClass & strip = tab.Tabs[3];

	// Quirk: the first cameo that showed (slot 0 of the view, Special 6)
	// is found at list slot 6, and the row moves by (6 - 0) / 2: 3 + 3 = 6,
	// held to (19 - 8) / 2 = 5.
	{
		Calm(3);
		Supers supers({19});
		LentArray<SuperClass *> lent(player->Supers, supers.Items, 20);
		std::vector<int> all;
		for (int i = 0; i < 20; ++i) {
			all.push_back(i);
		}
		List(strip, AbstractType::Special, all);
		strip.TopRowIndex = 3;
		BuildType & last = strip.Cameos[19];
		last.Progress.HasChanged = true;
		last.Progress.Step = 4;
		last.Progress.Timer.Clock = 55;
		bool const removed = strip.Recalc();
		all.pop_back();
		Check("supers: the absent one dropped", removed && Holds(strip, AbstractType::Special, all) && strip.NeedsRedraw);
		Check("supers: the row from the first that showed, held to the end", strip.TopRowIndex == 5
			&& SidebarClass::CameosChanged);
		BuildType const & freed = strip.Cameos[19];
		Check("supers: the freed slot emptied, HasChanged and Step kept", freed.ItemIndex == 0
			&& freed.ItemType == AbstractType::None && freed.CurrentFactory == nullptr && freed.Progress.Value == 0
			&& freed.Progress.HasChanged && freed.Progress.Step == 4 && freed.Progress.Timer.StartTime == Frame
			&& freed.Progress.Timer.Clock == 55 && freed.Progress.Timer.TimeLeft == 0 && freed.Progress.Rate == 0);
		Check("supers: no events", EventClass::OutList.Count == 0);
	}

	// Nothing dropped: false, the row and the flags left.
	{
		Calm(3);
		Supers supers({});
		LentArray<SuperClass *> lent(player->Supers, supers.Items, 20);
		List(strip, AbstractType::Special, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9});
		strip.TopRowIndex = 1;
		Check("supers, all present: kept", !strip.Recalc() && strip.CameoCount == 10 && strip.TopRowIndex == 1
			&& !strip.NeedsRedraw && !SidebarClass::CameosChanged);
	}

	// Past the player's superweapons: dropped. The first two that showed
	// gone, the third (slot 2 of the view) is at list slot 0: the row
	// 0 - (2 - 0) / 2 = -1, held at 0.
	{
		Calm(3);
		Supers supers({0, 1});
		LentArray<SuperClass *> lent(player->Supers, supers.Items, 12);
		List(strip, AbstractType::Special, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12});
		strip.TopRowIndex = 0;
		Check("supers: absent and past the list dropped", strip.Recalc()
			&& Holds(strip, AbstractType::Special, {2, 3, 4, 5, 6, 7, 8, 9, 10, 11}) && strip.TopRowIndex == 0);
	}

	// None of those that showed is left: the top.
	{
		Calm(3);
		Supers supers({2, 3, 4, 5, 6, 7, 8, 9});
		LentArray<SuperClass *> lent(player->Supers, supers.Items, 20);
		List(strip, AbstractType::Special, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13});
		strip.TopRowIndex = 1;
		Check("supers: none of the shown left, the top", strip.Recalc()
			&& Holds(strip, AbstractType::Special, {0, 1, 10, 11, 12, 13}) && strip.TopRowIndex == 0);
	}

	// Armageddon mode and an empty strip: nothing.
	{
		Calm(3);
		Supers supers({0});
		LentArray<SuperClass *> lent(player->Supers, supers.Items, 20);
		List(strip, AbstractType::Special, {0});
		Unsorted::ArmageddonMode = true;
		bool const armageddon = strip.Recalc();
		Unsorted::ArmageddonMode = false;
		Check("Armageddon mode: nothing", !armageddon && strip.CameoCount == 1);
		strip.CameoCount = 0;
		Check("empty: nothing", !strip.Recalc() && SidebarClass::TabButtons[3].GadgetClass::IsEnabled());
	}
}

void TestTechnos(Vehicle & kept, Vehicle & lost, Vehicle & unbuildable, Structure & structure, HouseClass & owner,
	BuildingClass & factory)
{
	TabClass & tab = TabClass::Instance;
	StripClass & strip = tab.Tabs[2];
	Calm(2);
	FactoryClass * const vehicles = new FactoryClass; // left: no object for the destructor
	player->Primary_ForVehicles = vehicles;
	player->Primary_ForShips = nullptr;
	player->Primary_ForBuildings = nullptr;
	FactoryClass * const working = new FactoryClass;
	List(strip, AbstractType::UnitType, {0, 1, 2});
	strip.Cameos[1].CurrentFactory = working;
	strip.Cameos[2].CurrentFactory = nullptr;
	DisplayClass & display = DisplayClass::Instance;
	display.CurrentBuilding = &factory;
	display.CurrentBuildingType = &structure;
	display.CurrentBuildingOwnerArrayIndex = 4;
	display.CurrentFoundation_Data = nullptr;
	display.CurrentFoundation_TopLeftOffset = CellStruct{3, 4};

	Check("technos: dropped", strip.Recalc() && Holds(strip, AbstractType::UnitType, {0}));
	Check("technos: FindFactory asked for the player, occupied allowed, no power needed, no CanBuild",
		kept.Calls == 1 && kept.Occupied && !kept.Power && !kept.CanBuild && kept.House == player && lost.Calls == 1
		&& unbuildable.Calls == 1);
	// The kept type's factory belongs to a computer house (tech level 10)
	// that can build it; the player (tech level 0) could not.
	Check("technos: CanBuild asked of the factory's owner", owner.TechLevel == 10 && player->TechLevel == 0);
	Check("technos: Abandon for the one with a factory, then AbandonAll for the vehicles' primary",
		EventClass::OutList.Count == 2 && Out(0).Type == EventType::Abandon && Out(0).HouseIndex == 2
		&& Out(0).Produce.RTTIType == static_cast<int>(AbstractType::UnitType) && Out(0).Produce.HeapID == 1
		&& Out(0).Produce.IsNaval == 0 && Out(1).Type == EventType::AbandonAll && Out(1).HouseIndex == 2
		&& Out(1).Produce.RTTIType == static_cast<int>(AbstractType::UnitType) && Out(1).Produce.HeapID == 1
		&& Out(1).Produce.IsNaval == 0);
	Check("technos: a unit leaves the placement alone", display.CurrentBuilding == &factory
		&& display.CurrentBuildingOwnerArrayIndex == 4);

	// A naval type with a factory and a primary for ships: AbandonAll
	// naval; a building type with a factory: Abandon and the placement
	// cleared.
	Calm(2);
	FactoryClass * const ships = new FactoryClass;
	player->Primary_ForShips = ships;
	List(strip, AbstractType::UnitType, {2});
	strip.Cameos[0].CurrentFactory = working;
	List(strip, AbstractType::BuildingType, {0});
	strip.Cameos[1].CurrentFactory = working;
	List(strip, AbstractType::UnitType, {0});
	Check("naval and building: dropped, the vehicle kept", strip.Recalc() && strip.CameoCount == 1
		&& strip.Cameos[0].ItemType == AbstractType::UnitType && strip.Cameos[0].ItemIndex == 0);
	Check("naval: Abandon and AbandonAll, naval", EventClass::OutList.Count == 3 && Out(0).Type == EventType::Abandon
		&& Out(0).Produce.HeapID == 2 && Out(0).Produce.IsNaval == 1 && Out(1).Type == EventType::AbandonAll
		&& Out(1).Produce.IsNaval == 1);
	Check("building: Abandon only (no primary for buildings)", Out(2).Type == EventType::Abandon
		&& Out(2).Produce.RTTIType == static_cast<int>(AbstractType::BuildingType) && Out(2).Produce.HeapID == 0
		&& Out(2).Produce.IsNaval == 0);
	Check("building: the placement cleared", display.CurrentBuilding == nullptr && display.CurrentBuildingType == nullptr
		&& display.CurrentBuildingOwnerArrayIndex == -1 && display.CurrentFoundation_Data == nullptr
		&& display.CurrentFoundation_TopLeftOffset.X == 0 && display.CurrentFoundation_TopLeftOffset.Y == 0);
	player->Primary_ForVehicles = nullptr;
	player->Primary_ForShips = nullptr;
}

void TestTabs()
{
	TabClass & tab = TabClass::Instance;
	StripClass & strip = tab.Tabs[2];

	// Still cameos on the strip: the scroll buttons follow the tab
	// showing (tab 2, 9 left: more than 8).
	{
		Calm(2);
		Supers supers({0});
		LentArray<SuperClass *> lent(player->Supers, supers.Items, 20);
		List(strip, AbstractType::Special, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9});
		InitialValues::g_b0b328.GadgetClass::Disable();
		InitialValues::g_b0b408.GadgetClass::Disable();
		Check("left: the scroll buttons on", strip.Recalc() && strip.CameoCount == 9
			&& InitialValues::g_b0b328.GadgetClass::IsEnabled() && InitialValues::g_b0b408.GadgetClass::IsEnabled()
			&& SidebarClass::TabButtons[2].GadgetClass::IsEnabled());
	}

	// The strip emptied while showing; tab 3 has cameos: shown instead.
	{
		Calm(2);
		Supers supers({0});
		LentArray<SuperClass *> lent(player->Supers, supers.Items, 20);
		List(strip, AbstractType::Special, {0});
		List(tab.Tabs[3], AbstractType::Special, {1, 2});
		strip.AllowedToDraw = true;
		strip.AddButtons();
		SidebarClass::TabButtons[2].IsOn = true;
		SidebarClass::CameosChanged = false;
		InitialValues::g_b0b328.GadgetClass::Enable();
		Check("emptied: dropped", strip.Recalc() && strip.CameoCount == 0);
		Check("emptied: its tab button disabled and off, its strip hidden, its buttons off the list",
			!SidebarClass::TabButtons[2].GadgetClass::IsEnabled() && !SidebarClass::TabButtons[2].IsOn
			&& !strip.AllowedToDraw && !Listed(&SelectClass::Buttons[120]));
		Check("emptied: tab 3 shown, its buttons listed, the scroll buttons off", tab.ActiveTabIndex == 3
			&& SidebarClass::TabButtons[3].IsOn && tab.Tabs[3].AllowedToDraw && Listed(&SelectClass::Buttons[180])
			&& Listed(&SelectClass::Buttons[187]) && !Listed(&SelectClass::Buttons[188])
			&& !InitialValues::g_b0b328.GadgetClass::IsEnabled() && SidebarClass::CameosChanged);
		for (int i = 0; i < 8; ++i) {
			DisplayClass::Instance.RemoveButton(&SelectClass::Buttons[180 + i]);
		}
	}

	// Emptied while another tab shows that has cameos: only the button
	// disabled.
	{
		Calm(0);
		Supers supers({0});
		LentArray<SuperClass *> lent(player->Supers, supers.Items, 20);
		List(strip, AbstractType::Special, {0});
		List(tab.Tabs[0], AbstractType::Special, {1});
		Check("emptied, another showing: stays", strip.Recalc() && tab.ActiveTabIndex == 0
			&& !SidebarClass::TabButtons[2].GadgetClass::IsEnabled() && !SidebarClass::TabButtons[0].IsOn
			&& !Listed(&SelectClass::Buttons[0]));
	}

	// No tab left: the animation runs backwards from its frame count.
	{
		Calm(2);
		Supers supers({0});
		LentArray<SuperClass *> lent(player->Supers, supers.Items, 20);
		List(strip, AbstractType::Special, {0});
		SHPStruct shape{0, 10, 10, 6};
		void * const saved = SidebarClass::unknown_B0B478;
		SidebarClass::unknown_B0B478 = &shape;
		Check("none left: the animation backwards", strip.Recalc() && tab.ActiveTabIndex == 2
			&& tab.unknown_5398 == -1 && tab.unknown_5394 == 6);
		Calm(2);
		List(strip, AbstractType::Special, {0});
		SidebarClass::unknown_B0B478 = nullptr;
		Check("none left, no shape: no animation", strip.Recalc() && tab.unknown_5398 == 0 && tab.unknown_5394 == 0);
		SidebarClass::unknown_B0B478 = saved;
	}
}

void TestSidebar()
{
	TabClass & tab = TabClass::Instance;
	Supers supers({0});
	LentArray<SuperClass *> lent(player->Supers, supers.Items, 20);

	// The active strip drops one: it and the sidebar flagged, a redraw.
	Calm(1);
	List(tab.Tabs[1], AbstractType::Special, {0, 1});
	List(tab.Tabs[2], AbstractType::Special, {3});
	tab.Recalc();
	Check("sidebar: the active strip flagged, a redraw", tab.Tabs[1].NeedsRedraw && tab.SidebarNeedsRedraw
		&& TacticalClass::Instance->Redrawing && tab.Tabs[1].CameoCount == 1);

	// Another strip drops one: no redraw asked here.
	Calm(1);
	List(tab.Tabs[1], AbstractType::Special, {1});
	List(tab.Tabs[2], AbstractType::Special, {0, 3});
	tab.Recalc();
	Check("sidebar: another strip, no redraw", tab.Tabs[2].CameoCount == 1 && tab.Tabs[2].NeedsRedraw
		&& !tab.Tabs[1].NeedsRedraw && !tab.SidebarNeedsRedraw && !TacticalClass::Instance->Redrawing);

	// The repaint of the tab showing.
	Calm(2);
	tab.unknown_53A0 = Frame;
	tab.RepaintActiveSoon();
	Check("repaint: flagged, two frames on", tab.SidebarNeedsRedraw && tab.Tabs[2].NeedsRedraw
		&& TacticalClass::Instance->Redrawing && tab.unknown_53A0 == Frame + 2);
	tab.unknown_53A0 = Frame + 5;
	tab.RepaintActiveSoon();
	Check("repaint: a later frame kept", tab.unknown_53A0 == Frame + 5);
	Calm();
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	RulesToTheEnd();
	Unsorted::CurrentFrame = Frame;
	world->Scenario.PlayerSideIndex = 0;
	SessionClass::Instance.GameMode = 0;

	RectangleStruct const savedSidebar = DSurface::SidebarBounds;
	DSurface::SidebarBounds = RectangleStruct{640, 0, 168, 400};
	int const savedTop = SidebarClass::StripTop;
	SidebarClass::StripTop = 167;

	// The player (tech level 0, in the player's control) and a computer
	// house (tech level 10) whose factory builds the kept type.
	auto * const country = new HouseTypeClass;
	player = new HouseClass;
	player->Type = country;
	player->ArrayIndex = 2;
	player->TechLevel = 0;
	player->IsInPlayerControl = true;
	HouseClass::CurrentPlayer = player;
	HouseClass::Observer = nullptr;
	auto * const owner = new HouseClass;
	owner->Type = country;
	owner->ArrayIndex = 5;
	owner->TechLevel = 10;
	auto * const factory = new FakeBuilding;
	factory->Owner = owner;

	// Vehicles 0 (kept), 1 (no factory) and 2 (unbuildable, naval); the
	// building type 0 (no factory). Left alive with the world.
	auto * const kept = new Vehicle;
	auto * const lost = new Vehicle;
	auto * const unbuildable = new Vehicle;
	for (Vehicle * type : {kept, lost, unbuildable}) {
		type->TechLevel = 1;
		type->RequiredHouses = 0xFFFFFFFFu;
		type->ForbiddenHouses = 0;
		type->Factory = factory;
	}
	lost->Factory = nullptr;
	unbuildable->Unbuildable = true;
	unbuildable->Naval = true;
	auto * const structure = new Structure;
	UnitTypeClass * vehicles[3] = {kept, lost, unbuildable};
	BuildingTypeClass * buildings[1] = {structure};
	LentArray<UnitTypeClass *> lentVehicles(UnitTypeClass::Array, vehicles, 3);
	LentArray<BuildingTypeClass *> lentBuildings(BuildingTypeClass::Array, buildings, 1);

	TestStage();
	TestButtons();
	TestAddUnique();
	TestSupers();
	TestTechnos(*kept, *lost, *unbuildable, *structure, *owner, *factory);
	TestTabs();
	TestSidebar();

	DSurface::SidebarBounds = savedSidebar;
	SidebarClass::StripTop = savedTop;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
