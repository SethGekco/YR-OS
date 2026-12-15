// A click on a sidebar cameo (wave 15g): SelectClass::Action on the wave
// 10a world, read back from the events it queues (EventClass::OutList),
// the cameo, the display's placing state and the production stage. The
// button shows slot 1 of a strip scrolled down one row: cameo 3. The
// player is house 3. The house's placing of a finished building
// (0x4FB840, converted in wave 15b) is read back from the display's placing
// state and the factory's mark;
// FactoryClass::GetSpecialItem (0x4CA170) is converted since wave 15b and
// answers the line's SpecialItem. Expected values by hand from the
// disassembly.
// VERIFIES 0x6AAD00
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <vector>

using namespace W10a;

namespace {

int const Player = 3;
int const Left = 1;
int const Right = 0x10;

EventQueue<128> & Out()
{
	return EventClass::OutList;
}

void ClearOut()
{
	Out().Count = 0;
	Out().Head = 0;
	Out().Tail = 0;
}

bool Produced(int at, EventType type, int house, int rtti, int heap, int naval)
{
	if (Out().Count <= at) {
		return false;
	}
	EventClass const & event = Out()[at];
	return event.Type == type && event.HouseIndex == house && event.Produce.RTTIType == rtti
		&& event.Produce.HeapID == heap && event.Produce.IsNaval == naval;
}

// A vehicle type whose cost, build speed and factory the test sets.
class Buildable : public UnitTypeClass
{
public:
	BuildingClass * FindFactory(bool, bool, bool, HouseClass const *) const override { return Factory; }
	int GetActualCost(HouseClass *) const override { return Price; }
	int GetBuildSpeed() const override { return Speed; }
	BuildingClass * Factory = nullptr;
	int Price = 540;
	int Speed = 1000;
};

// A defense (BuildCat=Combat) whose cost, build speed and factory the test
// sets.
class Fortress : public BuildingTypeClass
{
public:
	BuildingClass * FindFactory(bool, bool, bool, HouseClass const *) const override { return Factory; }
	int GetActualCost(HouseClass *) const override { return 540; }
	int GetBuildSpeed() const override { return 1000; }
	BuildingClass * Factory = nullptr;
};

// A finished object: its factory building and its owner's index are set.
class Finished : public FakeTechno
{
public:
	explicit Finished(AbstractType kind) : FakeTechno(kind) {}
	BuildingClass * FindFactory(bool, bool) const override { return Builder; }
	int GetOwningHouseIndex() const override { return 6; }
	BuildingClass * Builder = nullptr;
};

// A finished building: its factory building, its owner's index and its
// foundation (two cells across) are set.
class FinishedBuilding : public FakeBuilding
{
public:
	BuildingClass * FindFactory(bool, bool) const override { return Builder; }
	int GetOwningHouseIndex() const override { return 6; }
	CellStruct * GetFoundationData(bool) const override { return Foundation; }
	BuildingClass * Builder = nullptr;
	static inline CellStruct Foundation[120] = {{0, 0}, {1, 0}, {0x7FFF, 0x7FFF}}; // the 120 cells the copy reads
};

// A factory building standing at the cell (5, 6).
class Yard : public FakeBuilding
{
public:
	CellStruct * GetMapCoords(CellStruct * result) const override
	{
		*result = CellStruct{5, 6};
		return result;
	}
};

struct Scene
{
	HouseTypeClass Country;
	HouseClass House;
	StripClass Strip;
	Buildable Tank;
	UnitTypeClass * Units[1] = {&Tank};
	SuperWeaponTypeClass SuperType{};
	SuperClass Super{};
	SuperClass * Supers[2] = {nullptr, &Super};
};

Scene * scene = nullptr;

SelectClass & Button()
{
	return SelectClass::Buttons[0];
}

BuildType & Cameo()
{
	return scene->Strip.Cameos[3];
}

bool Click(unsigned flags, KeyModifier modifier = KeyModifier::None)
{
	ClearOut();
	unsigned key = 0;
	return Button().Action(flags, &key, modifier);
}

void TestNothing()
{
	DisplayClass & display = DisplayClass::Instance;
	// No strip: nothing at all, not even the cursor.
	SelectClass & other = SelectClass::Buttons[1];
	other.Strip = nullptr;
	display.MouseCursorIndex = 5;
	DisplayClass::CursorShown = false;
	unsigned key = 0;
	Check("no strip: taken", other.Action(Left, &key, KeyModifier::None));
	Check("no strip: no cursor", display.MouseCursorIndex == 5);
	// Past the strip's cameos: the cursor (0x5BDC80 with 0), nothing else.
	scene->Strip.CameoCount = 3;
	Check("past the cameos: taken", Click(Left));
	Check("past the cameos: the cursor only", display.MouseCursorIndex == 0 && Out().Count == 0);
	scene->Strip.CameoCount = 4;
	// A kind that is no techno type: nothing.
	Cameo().ItemType = AbstractType::Terrain;
	Check("no type: nothing", Click(Left) && Out().Count == 0);
}

void TestSpecial()
{
	DisplayClass & display = DisplayClass::Instance;
	HouseClass & house = scene->House;
	LentArray<SuperClass *> supers(house.Supers, scene->Supers, 2);
	BuildType & cameo = Cameo();
	cameo.ItemType = AbstractType::Special;
	cameo.ItemIndex = -1;
	Check("special -1: nothing", Click(Left) && Out().Count == 0);
	cameo.ItemIndex = 1;

	// A right click drops the aimed weapon.
	display.CurrentSWTypeIndex = 4;
	Click(Right);
	Check("special, right: aiming dropped", display.CurrentSWTypeIndex == -1 && Out().Count == 0);
	// Not ready: nothing.
	scene->Super.IsReady = false;
	Click(Left);
	Check("special, not ready: nothing", Out().Count == 0 && display.CurrentSWTypeIndex == -1);
	// Ready without targeting: fired at (0, 0).
	scene->Super.IsReady = true;
	scene->SuperType.Action = 0;
	scene->SuperType.ArrayIndex = 7;
	Click(Left);
	EventClass const & fired = Out()[0];
	Check("special, at once: fired", Out().Count == 1 && fired.Type == EventType::SpecialPlace
		&& fired.HouseIndex == Player && fired.SpecialPlace.ID == 7 && fired.SpecialPlace.Location.X == 0
		&& fired.SpecialPlace.Location.Y == 0);
	// With targeting: the display aims it, the other modes off.
	scene->SuperType.Action = 0x1E;
	display.PowerToggleMode = true;
	display.PlanningMode = true;
	display.PlaceBeaconMode = true;
	display.CurrentBuildingOwnerArrayIndex = 2;
	Click(Left);
	Check("special, aimed", Out().Count == 0 && display.CurrentSWTypeIndex == 1 && !display.PowerToggleMode
		&& !display.PlanningMode && !display.PlaceBeaconMode && display.CurrentBuilding == nullptr
		&& display.CurrentBuildingType == nullptr && display.CurrentBuildingOwnerArrayIndex == -1);
	// An index past the house's weapons: nothing.
	display.CurrentSWTypeIndex = -1;
	cameo.ItemIndex = 2;
	Click(Left);
	Check("special, no such weapon: nothing", Out().Count == 0 && display.CurrentSWTypeIndex == -1);
	cameo.ItemIndex = 0;
}

void TestBuild()
{
	HouseClass & house = scene->House;
	Buildable & tank = scene->Tank;
	StripClass & strip = scene->Strip;
	BuildType & cameo = Cameo();
	cameo.ItemType = AbstractType::UnitType;
	cameo.ItemIndex = 0;
	cameo.CurrentFactory = nullptr;
	cameo.unknown_10 = 0;
	cameo.Progress.Value = 9;
	house.Balance = 1000;
	house.VehicleType_53D2 = 0;
	Game::Network::MaxAhead = 30;
	tank.Factory = reinterpret_cast<BuildingClass *>(0x1000);
	Unsorted::CurrentFrame = 200;

	// An idle item, no line: the line flagged, Produce queued, the cameo
	// marked and its stage started: 1000 / 54 = 18 frames a step (the
	// quirk: rounded against MaxAhead + 15, so not up to 19).
	strip.NeedsRedraw = false;
	Click(Left);
	Check("build: Produce", Out().Count == 1 && Produced(0, EventType::Produce, Player, 0x28, 0, 0));
	Check("build: the line flagged", house.VehicleType_53D2 != 0);
	Check("build: the cameo", cameo.unknown_10 == 1 && strip.NeedsRedraw);
	Check("build: the stage", cameo.Progress.Value == 0 && cameo.Progress.Rate == 18
		&& cameo.Progress.Timer.StartTime == 200 && cameo.Progress.Timer.TimeLeft == 18);

	// Flagged already: Produce queued, nothing else.
	cameo.unknown_10 = 0;
	cameo.Progress.Rate = 0;
	Click(Left);
	Check("build, flagged: Produce only", Out().Count == 1 && Produced(0, EventType::Produce, Player, 0x28, 0, 0)
		&& cameo.unknown_10 == 0 && cameo.Progress.Rate == 0);
	house.VehicleType_53D2 = 0;

	// A short build: MaxAhead + 15 = 45 frames at least, 45 / 54 = 0,
	// rounded up to 1.
	tank.Speed = 10;
	Click(Left);
	Check("build, short: one frame a step", cameo.Progress.Rate == 1);
	house.VehicleType_53D2 = 0;
	tank.Speed = 1000;
	// Not enough money for MaxAhead of the 54 steps (540 * 30 / 54 = 300):
	// the cameo marked, the stage left.
	house.Balance = 299;
	cameo.Progress.Rate = 0;
	cameo.Progress.Value = 9;
	Click(Left);
	Check("build, poor: no stage", Out().Count == 1 && cameo.unknown_10 == 1 && cameo.Progress.Rate == 0
		&& cameo.Progress.Value == 9);
	house.VehicleType_53D2 = 0;
	house.Balance = 1000;
	// No factory can take it: the stage left.
	tank.Factory = nullptr;
	Click(Left);
	Check("build, no factory: no stage", Out().Count == 1 && cameo.Progress.Rate == 0);
	house.VehicleType_53D2 = 0;
	tank.Factory = reinterpret_cast<BuildingClass *>(0x1000);

	// At the build limit (0 or below counts what was produced): nothing.
	tank.BuildLimit = 0;
	cameo.unknown_10 = 0;
	Click(Left);
	Check("build, at the limit: nothing", Out().Count == 0 && cameo.unknown_10 == 0 && house.VehicleType_53D2 == 0);
	tank.BuildLimit = 5;

	// A busy line: Produce queued, nothing else.
	FactoryClass busy;
	busy.Production.Rate = 3;
	house.Primary_ForVehicles = &busy;
	Click(Left);
	Check("build, busy: Produce only", Out().Count == 1 && Produced(0, EventType::Produce, Player, 0x28, 0, 0)
		&& cameo.unknown_10 == 0 && house.VehicleType_53D2 == 0);
	house.Primary_ForVehicles = nullptr;
}

// A defense goes on the defenses' line (BuildCat 5, kept whole in the
// cameo's word as the executable keeps it): a building in production
// does not stop it, a defense in production does.
void TestDefense()
{
	HouseClass & house = scene->House;
	static Fortress pillbox;
	pillbox.BuildCat = 5; // Combat
	pillbox.BuildLimit = 5;
	pillbox.ArrayIndex = 0;
	pillbox.Factory = reinterpret_cast<BuildingClass *>(0x1000);
	BuildingTypeClass * types[1] = {&pillbox};
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, types, 1);
	static StripClass listed;
	listed.CameoCount = 0;
	listed.AddCameo(AbstractType::BuildingType, 0);
	Check("defense: listed with its BuildCat", listed.CameoCount == 1
		&& listed.Cameos[0].ItemType == AbstractType::BuildingType && listed.Cameos[0].IsAlt == 5);
	BuildType & cameo = Cameo();
	cameo.ItemType = AbstractType::BuildingType;
	cameo.ItemIndex = 0;
	cameo.IsAlt = listed.Cameos[0].IsAlt;
	cameo.CurrentFactory = nullptr;
	cameo.unknown_10 = 0;
	house.Balance = 1000;
	house.BuildingType_53D4 = 0;
	house.DefenseType_53D8 = 0;

	// A building in production: the defense starts all the same.
	FactoryClass building;
	building.Production.Rate = 3;
	house.Primary_ForBuildings = &building;
	Click(Left);
	Check("defense, a building in production: Produce", Out().Count == 1
		&& Produced(0, EventType::Produce, Player, static_cast<int>(AbstractType::BuildingType), 0, 0));
	Check("defense, a building in production: the defenses' line flagged", house.DefenseType_53D8 != 0
		&& house.BuildingType_53D4 == 0 && cameo.unknown_10 == 1);
	house.Primary_ForBuildings = nullptr;
	house.DefenseType_53D8 = 0;

	// A defense in production: unable.
	cameo.unknown_10 = 0;
	FactoryClass defense;
	defense.Production.Rate = 3;
	house.Primary_ForDefenses = &defense;
	Click(Left);
	Check("defense, a defense in production: nothing", Out().Count == 0 && cameo.unknown_10 == 0
		&& house.DefenseType_53D8 == 0);
	house.Primary_ForDefenses = nullptr;

	cameo.ItemType = AbstractType::UnitType;
	cameo.ItemIndex = 0;
	cameo.IsAlt = 0;
	cameo.unknown_10 = 0;
	cameo.Progress.Rate = 0;
}

void TestHoldAndCancel()
{
	HouseClass & house = scene->House;
	BuildType & cameo = Cameo();
	DisplayClass & display = DisplayClass::Instance;
	cameo.ItemType = AbstractType::UnitType;
	cameo.ItemIndex = 0;
	cameo.CurrentFactory = nullptr;

	// Right on a cameo in production without a line of its own: on hold.
	cameo.unknown_10 = 1;
	Click(Right);
	Check("hold: Suspend", Out().Count == 1 && Produced(0, EventType::Suspend, Player, 0x28, 0, 0) && cameo.unknown_10 == 2);
	// Again: no more hold; the queued type on the line is abandoned (all
	// of it with shift).
	FactoryClass line;
	line.QueuedObjects.AddItem(&scene->Tank);
	house.Primary_ForVehicles = &line;
	Click(Right);
	Check("hold: the queue abandoned", Out().Count == 1 && Produced(0, EventType::Abandon, Player, 0x28, 0, 0));
	Click(Right, static_cast<KeyModifier>(1));
	Check("hold: all of it with shift", Out().Count == 1 && Produced(0, EventType::AbandonAll, Player, 0x28, 0, 0));
	house.Primary_ForVehicles = nullptr;

	// Right on a cameo with a running line: on hold, the tab redrawn; a
	// techno being placed is dropped.
	FactoryClass running;
	running.Production.Rate = 4;
	cameo.CurrentFactory = &running;
	FakeUnit placing;
	display.CurrentBuilding = &placing;
	display.CurrentBuildingOwnerArrayIndex = 2;
	TabClass::Instance.Tabs[1].NeedsRedraw = false;
	Click(Right);
	Check("running: Suspend", Out().Count == 1 && Produced(0, EventType::Suspend, Player, 0x28, 0, 0)
		&& TabClass::Instance.Tabs[1].NeedsRedraw);
	Check("running: the placing dropped", display.CurrentBuilding == nullptr && display.CurrentBuildingOwnerArrayIndex == -1);
	// A held line: cancelled.
	running.IsSuspended = true;
	Click(Right);
	Check("held: Abandon", Out().Count == 1 && Produced(0, EventType::Abandon, Player, 0x28, 0, 0));
	Click(Right, static_cast<KeyModifier>(1));
	Check("held: AbandonAll with shift", Out().Count == 1 && Produced(0, EventType::AbandonAll, Player, 0x28, 0, 0));
	cameo.CurrentFactory = nullptr;
}

void TestResume()
{
	HouseClass & house = scene->House;
	BuildType & cameo = Cameo();
	DisplayClass & display = DisplayClass::Instance;
	cameo.ItemType = AbstractType::UnitType;
	cameo.ItemIndex = 0;
	FactoryClass held;
	held.Production.Rate = 0;
	held.Production.Value = 10;
	cameo.CurrentFactory = &held;
	cameo.Progress.Value = 30;
	house.VehicleType_53D2 = 0;
	Unsorted::CurrentFrame = 300;

	// Held and not done: resumed; the stage ahead of the line is averaged
	// ((10 + 30) / 2), two frames a step (no object: 1, plus 1).
	Click(Left);
	Check("resume: Produce", Out().Count == 1 && Produced(0, EventType::Produce, Player, 0x28, 0, 0)
		&& house.VehicleType_53D2 != 0);
	Check("resume: the stage", cameo.unknown_10 == 1 && cameo.Progress.Value == 20 && cameo.Progress.Rate == 2
		&& cameo.Progress.Timer.StartTime == 300 && cameo.Progress.Timer.TimeLeft == 2);
	// A stage behind the line takes the line's.
	held.Production.Value = 40;
	cameo.Progress.Value = 30;
	Click(Left);
	Check("resume: the line's stage", cameo.Progress.Value == 40);

	// Done with a special item and no object: the display's word set to
	// 1 (the quirk), nothing queued. (FactoryClass::GetSpecialItem,
	// 0x4CA170, is converted since wave 15b: it answers the line's
	// SpecialItem, so a finished line without an object always has one -
	// IsDone asks the same - and the "-1, nothing" branch is not reached
	// from here.)
	held.Production.Value = FactoryClass::StepCount;
	held.SpecialItem = 2;
	display.CurrentSWTypeIndex = -1;
	Click(Left);
	Check("done, special: the word set to 1", display.CurrentSWTypeIndex == 1 && Out().Count == 0);
	held.SpecialItem = -1;

	// Done with an object: without a factory building it is abandoned by
	// its owner's index.
	Finished tank(AbstractType::Unit);
	held.Object = &tank;
	Click(Left);
	Check("done, no factory: Abandon", Out().Count == 1 && Produced(0, EventType::Abandon, 6, 0x28, 0, 0));
	// A unit with one: placed at (0, 0).
	tank.Builder = reinterpret_cast<BuildingClass *>(0x2000);
	Click(Left);
	EventClass const & place = Out()[0];
	Check("done, unit: Place", Out().Count == 1 && place.Type == EventType::Place && place.HouseIndex == 6
		&& place.Place.RTTIType == 0x28 && place.Place.HeapID == -1 && place.Place.IsNaval == 0
		&& place.Place.Location.X == 0 && place.Place.Location.Y == 0);
	// A building: the house places it (0x4FB840): the display holds it,
	// its type and the player's index, its foundation centred on the
	// factory's cell; the factory is marked changed (in limbo: no
	// redraw). (Armageddon mode keeps the placement cell as asked.)
	BuildingTypeClass placedType;
	FinishedBuilding building;
	building.Type = &placedType;
	Yard yard;
	building.Builder = &yard;
	held.Object = &building;
	bool const savedArmageddon = Unsorted::ArmageddonMode;
	Unsorted::ArmageddonMode = true;
	Click(Left);
	Check("done, building: placed by the house", Out().Count == 0 && display.CurrentBuilding == &building
		&& display.CurrentBuildingType == &placedType && display.CurrentBuildingOwnerArrayIndex == Player
		&& display.CurrentFoundation_Data != nullptr && display.CurrentFoundation_CenterCell.X == 5
		&& display.CurrentFoundation_CenterCell.Y == 6 && yard.Marks == 1 && yard.LastMark == MarkType::Change);
	display.SetActiveFoundation(nullptr);
	display.CurrentFoundation_CenterCell = CellStruct{0, 0};
	display.CurrentBuilding = nullptr;
	display.CurrentBuildingType = nullptr;
	display.CurrentBuildingOwnerArrayIndex = -1;
	Unsorted::ArmageddonMode = savedArmageddon;
	Retire(building);
	Retire(yard);
	held.Object = nullptr;
	cameo.CurrentFactory = nullptr;
}

} // namespace

int main()
{
	static World world;
	RulesToTheEnd();
	VocClass::VoicesEnabled = false;
	static Scene theScene;
	scene = &theScene;
	HouseClass & house = theScene.House;
	house.Type = &theScene.Country;
	house.ArrayIndex = Player;
	theScene.Tank.BuildLimit = 5;
	theScene.Tank.ArrayIndex = 0;
	theScene.Super.Type = &theScene.SuperType;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &house;
	LentArray<UnitTypeClass *> units(UnitTypeClass::Array, theScene.Units, 1);
	StripClass & strip = theScene.Strip;
	strip.Index = 1;
	strip.TopRowIndex = 1;
	strip.CameoCount = 4;
	Button().Strip = &strip;
	Button().Slot = 1;

	TestNothing();
	TestSpecial();
	TestBuild();
	TestDefense();
	TestHoldAndCancel();
	TestResume();

	Button().Strip = nullptr;
	ClearOut();
	HouseClass::CurrentPlayer = savedPlayer;
	house.Type = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
