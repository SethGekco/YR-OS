// The map-action handlers of wave 7b's upper range, the action's destructor
// and the small text helpers next to them.
// VERIFIES 0x6E01C0 (TActionClass::WakeupAttachedObjects)
// VERIFIES 0x6E0330 (TActionClass::WakeupAllHarmless)
// VERIFIES 0x6E03B0 (TActionClass::WakeupGroup)
// VERIFIES 0x6E08B0 (TActionClass::SellAttachedBuildings)
// VERIFIES 0x6E0930 (TActionClass::BerserkAttachedInfantry)
// VERIFIES 0x6E0ED0 (TActionClass::SetTargetCell)
// VERIFIES 0x6E1F90 (TActionClass::DestroyAllInstancesOfTeam)
// VERIFIES 0x6E2640 (TActionClass::LightningStormStop)
// VERIFIES 0x6E2E20 (TActionClass::SetAmbientChangeStep)
// VERIFIES 0x6E2E40 (TActionClass::SetAmbientChangeRate)
// VERIFIES 0x6E2F4F (TActionClass::SetAmbientLevel)
// VERIFIES 0x6E3380 (TActionClass::IonBlastAtWP)
// VERIFIES 0x6E37F0 (TActionClass::SetTechLevelOfTechnoType)
// VERIFIES 0x6E42D0 (TActionClass::SetSWChargeLevel)
// VERIFIES 0x6E4320 (TActionClass::SetSWRechargeTime)
// VERIFIES 0x6E4360 (TActionClass::ResetSWRechargeTime)
// VERIFIES 0x6E43E0 (TActionClass::SetPreferredTargetCell)
// VERIFIES 0x6E4440 (TActionClass::ResetTargetCell)
// VERIFIES 0x6E4460 (TActionClass::SetDefenseCell)
// VERIFIES 0x6E44C0 (TActionClass::ResetDefenseCell)
// VERIFIES 0x6E44E0 (TActionClass::SetBaseCenter)
// VERIFIES 0x6E4540 (TActionClass::ResetBaseCenter)
// VERIFIES 0x6E4560 (TActionClass::FlashBuildingsOfType)
// VERIFIES 0x6E1830 (TActionClass::FindBuildingOrTerrainAt)
// VERIFIES 0x6E4790 (ActionText::Set)
// VERIFIES 0x6E47C0 (ActionText::Assign)
// VERIFIES 0x6E4660 (TActionClass::~TActionClass, deleting)
// VERIFIES 0x6DD1B0 (TActionClass::~TActionClass, the complete form: the same body)
// VERIFIES 0x6E47F0 (DynamicVectorClass<TActionClass *>::Clear)
// Expected values worked out by hand from the pseudocode and the
// disassembly. Every game object is a static that never unregisters.
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "runtime/fixes.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "ionblast/ionblastclass.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "super/lightningstorm.h"
#include "super/superclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/triggerclass.h"

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

CellStruct const NoCell{0, 0};

// What every handler here works on.
struct World
{
	World()
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
		Tag.FirstTrigger = &Trigger;
		OtherTag.FirstTrigger = &OtherTrigger;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
	HouseClass House;
	HouseClass Other;
	TriggerClass Trigger;
	TriggerClass OtherTrigger;
	TagClass Tag;       // holds Trigger
	TagClass OtherTag;  // holds OtherTrigger
};

World & TheWorld()
{
	static World world;
	return world;
}

// A placed, healthy object on the given mission.
template<class T>
T & Placed(T & object, Mission mission)
{
	object.CurrentMission = mission;
	object.QueuedMission = Mission::None;
	object.Health = 10;
	object.IsAlive = true;
	object.IsOnMap = true;
	object.InLimbo = false;
	return object;
}

// A vector standing in for one of the game's lists while a test runs.
template<class T>
struct Borrowed
{
	Borrowed(DynamicVectorClass<T> & vector, T * items, int count)
		: Vector(vector), Items(vector.Items), Count(vector.Count)
	{
		vector.Items = items;
		vector.Count = count;
	}
	~Borrowed()
	{
		Vector.Items = Items;
		Vector.Count = Count;
	}
	DynamicVectorClass<T> & Vector;
	T * Items;
	int Count;
};

// A 0x40000-entry map with cells only where the test puts them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(16)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass & Put(short x, short y)
	{
		CellClass & cell = Storage[static_cast<std::size_t>(Used++)];
		cell.MapCoords = CellStruct{x, y};
		Cells[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
		return cell;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
};

struct SoldBuilding : FakeBuilding
{
	void Sell(int control) override
	{
		++Sold;
		LastControl = control;
	}
	int Sold = 0;
	int LastControl = -1;
};

struct MadInfantry : FakeInfantry
{
	void GoBerzerk() override { ++Berserks; }
	int Berserks = 0;
};

void TestWakeupAttachedObjects()
{
	World & w = TheWorld();
	static TActionClass action;
	static FakeFoot sleeper;
	static FakeFoot harmless;
	static FakeFoot mover;
	static FakeFoot building(AbstractType::Building);
	static FakeFoot untagged;
	static FakeFoot otherTag;
	static FakeFoot dead;
	static FakeFoot offMap;
	// The handler does not ask about limbo: the sleeper stays there.
	Placed(sleeper, Mission::Sleep).AttachedTag = &w.Tag;
	sleeper.InLimbo = true;
	Placed(harmless, Mission::Harmless).AttachedTag = &w.Tag;
	Placed(mover, Mission::Move).AttachedTag = &w.Tag;
	Placed(building, Mission::Sleep).AttachedTag = &w.Tag;
	Placed(untagged, Mission::Sleep).AttachedTag = nullptr;
	Placed(otherTag, Mission::Sleep).AttachedTag = &w.OtherTag;
	Placed(dead, Mission::Sleep).AttachedTag = &w.Tag;
	dead.IsAlive = false;
	Placed(offMap, Mission::Sleep).AttachedTag = &w.Tag;
	offMap.IsOnMap = false;
	// The list is FootClass::Array (0x8B3DC0).
	FootClass * feet[8] = {&sleeper, &harmless, &mover, &building, &untagged, &otherTag, &dead, &offMap};
	{
		Borrowed<FootClass *> list(FootClass::Array, feet, 8);
		Check("WakeupAttachedObjects answers true", action.WakeupAttachedObjects(nullptr, nullptr, &w.Trigger, NoCell));
	}
	Check("the tagged sleeper and the tagged harmless one go to guard",
		sleeper.QueuedMission == Mission::Guard && harmless.QueuedMission == Mission::Guard);
	Check("a moving one, a building, an untagged one, another tag's: left alone",
		mover.QueuedMission == Mission::None && building.QueuedMission == Mission::None
		&& untagged.QueuedMission == Mission::None && otherTag.QueuedMission == Mission::None);
	Check("the dead and the one off the map: left alone",
		dead.QueuedMission == Mission::None && offMap.QueuedMission == Mission::None);
}

void TestWakeupAllHarmless()
{
	World & w = TheWorld();
	static TActionClass action;
	static FakeFoot own;
	static FakeFoot foreign;
	static FakeFoot sleeper;
	static FakeFoot hurt;
	static FakeFoot limbo;
	static FakeFoot offMap;
	static FakeFoot dead;
	FakeFoot * all[7] = {&own, &foreign, &sleeper, &hurt, &limbo, &offMap, &dead};
	for (FakeFoot * foot : all) {
		Placed(*foot, Mission::Harmless).Owner = &w.House;
	}
	foreign.Owner = &w.Other;
	sleeper.CurrentMission = Mission::Sleep;
	hurt.Health = 0;
	limbo.InLimbo = true;
	offMap.IsOnMap = false;
	dead.IsAlive = false;
	FootClass * feet[7] = {&own, &foreign, &sleeper, &hurt, &limbo, &offMap, &dead};
	{
		Borrowed<FootClass *> list(FootClass::Array, feet, 7);
		Check("WakeupAllHarmless answers true", action.WakeupAllHarmless(&w.House, nullptr, nullptr, NoCell));
	}
	Check("the house's harmless one goes to guard", own.QueuedMission == Mission::Guard);
	Check("another house's and a sleeping one: left alone",
		foreign.QueuedMission == Mission::None && sleeper.QueuedMission == Mission::None);
	Check("without health, in limbo, off the map, dead: left alone",
		hurt.QueuedMission == Mission::None && limbo.QueuedMission == Mission::None
		&& offMap.QueuedMission == Mission::None && dead.QueuedMission == Mission::None);
}

void TestWakeupGroup()
{
	static TActionClass action;
	static FakeFoot sleeper;
	static FakeFoot harmless;
	static FakeFoot otherGroup;
	static FakeFoot mover;
	static FakeFoot limbo;
	static FakeFoot hurt;
	FakeFoot * all[6] = {&sleeper, &harmless, &otherGroup, &mover, &limbo, &hurt};
	for (FakeFoot * techno : all) {
		Placed(*techno, Mission::Sleep).Group = 3;
	}
	harmless.CurrentMission = Mission::Harmless;
	otherGroup.Group = 4;
	mover.CurrentMission = Mission::Move;
	limbo.InLimbo = true;
	hurt.Health = 0;
	FootClass * feet[6] = {&sleeper, &harmless, &otherGroup, &mover, &limbo, &hurt};
	action.Value = 3;
	{
		Borrowed<FootClass *> list(FootClass::Array, feet, 6);
		Check("WakeupGroup answers true", action.WakeupGroup(nullptr, nullptr, nullptr, NoCell));
	}
	Check("the group's sleeper and harmless one go to guard",
		sleeper.QueuedMission == Mission::Guard && harmless.QueuedMission == Mission::Guard);
	Check("another group, a mover, one in limbo, one without health: left alone",
		otherGroup.QueuedMission == Mission::None && mover.QueuedMission == Mission::None
		&& limbo.QueuedMission == Mission::None && hurt.QueuedMission == Mission::None);
}

void TestSellAndBerserk()
{
	World & w = TheWorld();
	static TActionClass action;
	static SoldBuilding tagged;
	static SoldBuilding limbo;
	static SoldBuilding untagged;
	static SoldBuilding otherTag;
	Placed(tagged, Mission::Guard).AttachedTag = &w.Tag;
	Placed(limbo, Mission::Guard).AttachedTag = &w.Tag;
	limbo.InLimbo = true;
	Placed(untagged, Mission::Guard).AttachedTag = nullptr;
	Placed(otherTag, Mission::Guard).AttachedTag = &w.OtherTag;
	BuildingClass * buildings[4] = {&limbo, &tagged, &untagged, &otherTag};
	{
		Borrowed<BuildingClass *> list(BuildingClass::Array, buildings, 4);
		Check("SellAttachedBuildings: one was sold", action.SellAttachedBuildings(nullptr, nullptr, &w.Trigger, NoCell));
		Check("the tagged building is sold with 1", tagged.Sold == 1 && tagged.LastControl == 1);
		Check("in limbo, untagged, another tag's: kept", limbo.Sold == 0 && untagged.Sold == 0 && otherTag.Sold == 0);
	}
	{
		Borrowed<BuildingClass *> list(BuildingClass::Array, buildings + 2, 2);
		Check("SellAttachedBuildings: none to sell", !action.SellAttachedBuildings(nullptr, nullptr, &w.Trigger, NoCell));
		Check("nothing more sold", tagged.Sold == 1 && untagged.Sold == 0 && otherTag.Sold == 0);
	}

	static MadInfantry soldier;
	static MadInfantry second;
	static MadInfantry offMap;
	static MadInfantry free;
	Placed(soldier, Mission::Guard).AttachedTag = &w.Tag;
	Placed(second, Mission::Guard).AttachedTag = &w.Tag;
	Placed(offMap, Mission::Guard).AttachedTag = &w.Tag;
	offMap.IsOnMap = false;
	Placed(free, Mission::Guard).AttachedTag = nullptr;
	InfantryClass * infantry[4] = {&soldier, &offMap, &free, &second};
	{
		Borrowed<InfantryClass *> list(InitialValues::InfantryClass_Array, infantry, 4);
		Check("BerserkAttachedInfantry: some went berserk",
			action.BerserkAttachedInfantry(nullptr, nullptr, &w.Trigger, NoCell));
		Check("both tagged soldiers once", soldier.Berserks == 1 && second.Berserks == 1);
		Check("off the map and untagged: not", offMap.Berserks == 0 && free.Berserks == 0);
	}
	{
		Borrowed<InfantryClass *> list(InitialValues::InfantryClass_Array, infantry + 1, 2);
		Check("BerserkAttachedInfantry: nobody", !action.BerserkAttachedInfantry(nullptr, nullptr, &w.Trigger, NoCell));
	}
}

void TestHouseSettings()
{
	World & w = TheWorld();
	static TActionClass action;
	HouseClass & house = w.House;

	// SetTargetCell writes the kind of target the house prefers.
	action.Value = 6;
	house.PreferredTargetType = 0;
	Check("SetTargetCell", action.SetTargetCell(&house, nullptr, nullptr, NoCell) && house.PreferredTargetType == 6);
	Check("SetTargetCell without a house is still true", action.SetTargetCell(nullptr, nullptr, nullptr, NoCell));

	// The three cells: waypoint 3 is cell (20, 30), waypoint 4 is unset.
	w.Scenario.Waypoints[3] = CellStruct{20, 30};
	w.Scenario.Waypoints[4] = CellStruct{0, 0};
	Unsorted::CurrentFrame = 77;
	action.Waypoint = 3;
	house.PreferredTargetCell = CellStruct{1, 1};
	Check("SetPreferredTargetCell", action.SetPreferredTargetCell(&house, nullptr, nullptr, NoCell)
		&& house.PreferredTargetCell.X == 20 && house.PreferredTargetCell.Y == 30);
	Check("SetDefenseCell", action.SetDefenseCell(&house, nullptr, nullptr, NoCell)
		&& house.PreferredDefensiveCell.X == 20 && house.PreferredDefensiveCell.Y == 30
		&& house.PreferredDefensiveCellStartTime == 77);
	Check("SetBaseCenter", action.SetBaseCenter(&house, nullptr, nullptr, NoCell)
		&& house.BaseCenter.X == 20 && house.BaseCenter.Y == 30);
	action.Waypoint = 4;
	Check("a waypoint at cell (0, 0) sets nothing",
		!action.SetPreferredTargetCell(&house, nullptr, nullptr, NoCell)
		&& !action.SetDefenseCell(&house, nullptr, nullptr, NoCell)
		&& !action.SetBaseCenter(&house, nullptr, nullptr, NoCell)
		&& house.PreferredTargetCell.X == 20 && house.PreferredDefensiveCell.Y == 30 && house.BaseCenter.X == 20);
	action.Waypoint = 3;
	Check("no house, no cell", !action.SetPreferredTargetCell(nullptr, nullptr, nullptr, NoCell)
		&& !action.SetDefenseCell(nullptr, nullptr, nullptr, NoCell)
		&& !action.SetBaseCenter(nullptr, nullptr, nullptr, NoCell));
	Check("ResetTargetCell", action.ResetTargetCell(&house, nullptr, nullptr, NoCell)
		&& house.PreferredTargetCell.X == 0 && house.PreferredTargetCell.Y == 0);
	house.PreferredDefensiveCell2 = CellStruct{5, 5};
	Check("ResetDefenseCell", action.ResetDefenseCell(&house, nullptr, nullptr, NoCell)
		&& house.PreferredDefensiveCell.X == 0 && house.PreferredDefensiveCell.Y == 0
		&& house.PreferredDefensiveCell2.X == 0 && house.PreferredDefensiveCellStartTime == -100);
	Check("ResetBaseCenter", action.ResetBaseCenter(&house, nullptr, nullptr, NoCell)
		&& house.BaseCenter.X == 0 && house.BaseCenter.Y == 0);
	Check("the resets without a house", !action.ResetTargetCell(nullptr, nullptr, nullptr, NoCell)
		&& !action.ResetDefenseCell(nullptr, nullptr, nullptr, NoCell)
		&& !action.ResetBaseCenter(nullptr, nullptr, nullptr, NoCell));
}

void TestSuperweapons()
{
	World & w = TheWorld();
	static TActionClass action;
	static SuperWeaponTypeClass type;
	static SuperClass present;
	static SuperClass absent;
	type.RechargeTime = 1000;
	present.Type = &type;
	present.CustomChargeTime = -1;
	present.IsPresent = true;
	present.IsReady = false;
	present.RechargeTimer.StartTime = -1;
	present.RechargeTimer.TimeLeft = 0;
	absent.Type = &type;
	absent.CustomChargeTime = -1;
	absent.IsPresent = false;
	absent.RechargeTimer.StartTime = -1;
	SuperClass * supers[2] = {&present, &absent};
	Borrowed<SuperClass *> list(w.House.Supers, supers, 2);
	Unsorted::CurrentFrame = 77;

	// 50 * 0.01f * 1000 = 499.99998 -> 499 elapsed, 501 left.
	action.Value = 0;
	action.Value2 = 50;
	Check("SetSWChargeLevel", action.SetSWChargeLevel(&w.House, nullptr, nullptr, NoCell)
		&& present.RechargeTimer.StartTime == 77 && present.RechargeTimer.TimeLeft == 501);
	action.Value2 = 101;
	Check("a charge above 100 is refused", !action.SetSWChargeLevel(&w.House, nullptr, nullptr, NoCell));
	action.Value2 = -1;
	Check("a charge below 0 is refused", !action.SetSWChargeLevel(&w.House, nullptr, nullptr, NoCell)
		&& present.RechargeTimer.TimeLeft == 501);
	action.Value2 = 50;
	action.Value = 1;
	Check("a superweapon the house lacks is refused", !action.SetSWChargeLevel(&w.House, nullptr, nullptr, NoCell)
		&& absent.RechargeTimer.StartTime == -1);
	if constexpr (Fixes::Enabled) {
		// FIX SWTriggerIndexBound (the executable reads the pointer one
		// past the last superweapon).
		action.Value = 2;
		Check("index == Count is out of range (FIX)",
			!action.SetSWChargeLevel(&w.House, nullptr, nullptr, NoCell)
			&& !action.SetSWRechargeTime(&w.House, nullptr, nullptr, NoCell)
			&& !action.ResetSWRechargeTime(&w.House, nullptr, nullptr, NoCell));
	}
	action.Value = -1;
	Check("a negative index is out of range", !action.SetSWChargeLevel(&w.House, nullptr, nullptr, NoCell)
		&& !action.SetSWRechargeTime(&w.House, nullptr, nullptr, NoCell)
		&& !action.ResetSWRechargeTime(&w.House, nullptr, nullptr, NoCell));
	action.Value = 0;
	Check("no house, no superweapon", !action.SetSWChargeLevel(nullptr, nullptr, nullptr, NoCell)
		&& !action.SetSWRechargeTime(nullptr, nullptr, nullptr, NoCell)
		&& !action.ResetSWRechargeTime(nullptr, nullptr, nullptr, NoCell));

	// The recharge time is set on a superweapon the house lacks as well.
	action.Value = 1;
	action.Value2 = 450;
	Check("SetSWRechargeTime", action.SetSWRechargeTime(&w.House, nullptr, nullptr, NoCell)
		&& absent.CustomChargeTime == 450 && present.CustomChargeTime == -1);
	Check("ResetSWRechargeTime", action.ResetSWRechargeTime(&w.House, nullptr, nullptr, NoCell)
		&& absent.CustomChargeTime == -1);
}

void TestFlashBuildings()
{
	World & w = TheWorld();
	static TActionClass action;
	static BuildingTypeClass power;
	static BuildingTypeClass reactor;
	static FakeBuilding first;
	static FakeBuilding second;
	static FakeBuilding third;
	std::strcpy(power.ID, "GAPOWR");
	std::strcpy(reactor.ID, "NAPOWR");
	first.Type = &power;
	second.Type = &reactor;
	third.Type = &power;
	BuildingClass * buildings[3] = {&first, &second, &third};
	Borrowed<BuildingClass *> list(w.House.Buildings, buildings, 3);
	std::strcpy(action.TechnoID, "GAPOWR");
	action.Value = 45;
	Check("FlashBuildingsOfType", action.FlashBuildingsOfType(&w.House, nullptr, nullptr, NoCell)
		&& first.Flashing.DurationRemaining == 45 && third.Flashing.DurationRemaining == 45
		&& second.Flashing.DurationRemaining == 0);
	// The comparison is case-sensitive.
	std::strcpy(action.TechnoID, "napowr");
	action.Value = 9;
	Check("another case matches nothing", action.FlashBuildingsOfType(&w.House, nullptr, nullptr, NoCell)
		&& second.Flashing.DurationRemaining == 0 && first.Flashing.DurationRemaining == 45);
	Check("FlashBuildingsOfType without a house", !action.FlashBuildingsOfType(nullptr, nullptr, nullptr, NoCell));
}

void TestTechLevel()
{
	World & w = TheWorld();
	static TActionClass action;
	static BuildingTypeClass early;
	static BuildingTypeClass lower;
	static BuildingTypeClass late;
	std::strcpy(early.ID, "E1");
	std::strcpy(lower.ID, "e1");
	std::strcpy(late.ID, "E1");
	early.TechLevel = 1;
	lower.TechLevel = 2;
	late.TechLevel = 3;
	TechnoTypeClass * types[3] = {&early, &lower, &late};
	HouseClass * houses[2] = {&w.House, &w.Other};
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	w.House.RecheckTechTree = false;
	w.Other.RecheckTechTree = false;
	{
		Borrowed<TechnoTypeClass *> list(TechnoTypeClass::Array, types, 3);
		std::strcpy(action.TechnoID, "E1");
		action.Value = 7;
		Check("SetTechLevelOfTechnoType answers true", action.SetTechLevelOfTechnoType(nullptr, nullptr, nullptr, NoCell));
		// The search runs from the last type and stops at the first match.
		Check("only the last type of that ID changes",
			late.TechLevel == 7 && early.TechLevel == 1 && lower.TechLevel == 2);
		Check("every house rechecks its tech tree", w.House.RecheckTechTree && w.Other.RecheckTechTree);
		w.House.RecheckTechTree = false;
		w.Other.RecheckTechTree = false;
		std::strcpy(action.TechnoID, "NOBODY");
		action.Value = 9;
		Check("an unknown ID changes no type but still flags the houses",
			action.SetTechLevelOfTechnoType(nullptr, nullptr, nullptr, NoCell)
			&& late.TechLevel == 7 && early.TechLevel == 1 && lower.TechLevel == 2
			&& w.House.RecheckTechTree && w.Other.RecheckTechTree);
	}
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
}

void TestStormAndAmbient()
{
	World & w = TheWorld();
	static TActionClass action;
	bool const active = LightningStorm::Active;
	bool const ending = LightningStorm::TimeToEnd;

	LightningStorm::Active = false;
	LightningStorm::TimeToEnd = false;
	Check("LightningStormStop without a storm",
		!action.LightningStormStop(nullptr, nullptr, nullptr, NoCell) && !LightningStorm::TimeToEnd);
	// 0x3E800000 is 0.25f, 0x3FC00000 is 1.5f.
	action.Value = 0x3E800000;
	Check("SetAmbientChangeStep reads Value as a float",
		action.SetAmbientChangeStep(nullptr, nullptr, nullptr, NoCell) && w.Rules.AmbientChangeStep == 0.25);
	action.Value = 0x3FC00000;
	Check("SetAmbientChangeRate reads Value as a float",
		action.SetAmbientChangeRate(nullptr, nullptr, nullptr, NoCell) && w.Rules.AmbientChangeRate == 1.5
		&& w.Rules.AmbientChangeStep == 0.25);
	action.Value = 80;
	w.Scenario.AmbientOriginal = 100;
	w.Scenario.AmbientTarget = 100;
	Check("SetAmbientLevel", action.SetAmbientLevel(nullptr, nullptr, nullptr, NoCell)
		&& w.Scenario.AmbientOriginal == 80 && w.Scenario.AmbientTarget == 80);

	LightningStorm::Active = true;
	action.Value = 60;
	Check("SetAmbientLevel under a storm keeps the target", action.SetAmbientLevel(nullptr, nullptr, nullptr, NoCell)
		&& w.Scenario.AmbientOriginal == 60 && w.Scenario.AmbientTarget == 80);
	Check("LightningStormStop asks the storm to end",
		action.LightningStormStop(nullptr, nullptr, nullptr, NoCell) && LightningStorm::TimeToEnd);

	LightningStorm::Active = active;
	LightningStorm::TimeToEnd = ending;
}

void TestMapHandlers()
{
	World & w = TheWorld();
	static TActionClass action;
	int const levelHeight = Unsorted::LevelHeight;
	bool const gameActive = Game::IsActive;
	Unsorted::LevelHeight = 104;
	Game::IsActive = true;
	{
		Board board;
		CellClass & target = board.Put(10, 12);
		target.Level = 3;

		// The centre of cell (10, 12) on the ground: 10 * 256 + 128,
		// 12 * 256 + 128, 3 * 104.
		w.Scenario.Waypoints[5] = CellStruct{10, 12};
		action.Waypoint = 5;
		int const blasts = IonBlastClass::Array.Count;
		Check("IonBlastAtWP answers true", action.IonBlastAtWP(nullptr, nullptr, nullptr, NoCell));
		Check("one blast more", IonBlastClass::Array.Count == blasts + 1);
		if (IonBlastClass::Array.Count == blasts + 1) {
			IonBlastClass * const blast = IonBlastClass::Array.Items[blasts];
			Check("the blast stands on the cell's centre", blast->Location.X == 2688 && blast->Location.Y == 3200
				&& blast->Location.Z == 312);
			delete blast;
		}
		Check("the blast is gone again", IonBlastClass::Array.Count == blasts);

		// FindBuildingOrTerrainAt: a tree and a building on (10, 12), a
		// tree alone on (0, 1), nothing on (11, 12).
		static FakeTerrain tree;
		static FakeBuilding building;
		static FakeTerrain lone;
		tree.NextObject = &building;
		building.NextObject = nullptr;
		lone.NextObject = nullptr;
		target.FirstObject = &tree;
		CellClass & edge = board.Put(0, 1);
		edge.FirstObject = &lone;
		board.Put(11, 12);
		board.Put(0, 0).FirstObject = &lone;
		Check("the building wins over the tree",
			TActionClass::FindBuildingOrTerrainAt(CoordStruct{2610, 3142, 0}) == &building);
		target.FirstObject = &tree;
		tree.NextObject = nullptr;
		Check("the tree without a building",
			TActionClass::FindBuildingOrTerrainAt(CoordStruct{2815, 3327, 99}) == &tree);
		Check("an empty cell", TActionClass::FindBuildingOrTerrainAt(CoordStruct{2816, 3072, 0}) == nullptr);
		// -100 / 256 rounds toward zero: cell (0, 1), not (-1, 1).
		Check("negative leptons round toward zero",
			TActionClass::FindBuildingOrTerrainAt(CoordStruct{-100, 300, 0}) == &lone);
		Check("cell (0, 0) is nobody's", TActionClass::FindBuildingOrTerrainAt(CoordStruct{200, 255, 0}) == nullptr);
		target.FirstObject = nullptr;
		edge.FirstObject = nullptr;
	}
	Unsorted::LevelHeight = levelHeight;
	Game::IsActive = gameActive;
}

void TestTeams()
{
	static TActionClass action;
	static TeamTypeClass type;
	static TeamTypeClass otherType;
	bool const gameActive = Game::IsActive;
	Game::IsActive = true;

	Check("DestroyAllInstancesOfTeam without a team type", action.TeamType == nullptr
		&& action.DestroyAllInstancesOfTeam(nullptr, nullptr, nullptr, NoCell));

	TeamClass * const doomed = new TeamClass;
	TeamClass * const kept = new TeamClass;
	doomed->Type = &type;
	kept->Type = &otherType;
	type.cntInstances = 1;
	otherType.cntInstances = 1;
	int const before = TeamClass::Array.Count;
	TeamClass::Array.AddItem(doomed);
	TeamClass::Array.AddItem(kept);
	action.TeamType = &type;
	Check("DestroyAllInstancesOfTeam answers true", action.DestroyAllInstancesOfTeam(nullptr, nullptr, nullptr, NoCell));
	Check("the type's team is gone, the other stays", TeamClass::Array.Count == before + 1
		&& TeamClass::Array.Items[before] == kept && type.cntInstances == 0 && otherType.cntInstances == 1);
	action.TeamType = nullptr;
	delete kept;
	Check("the other team removed by the test", TeamClass::Array.Count == before);
	Game::IsActive = gameActive;
}

void TestText()
{
	ActionText text;
	std::memset(text.Text, 'x', sizeof(text.Text));
	text.Set("Hello");
	bool padded = std::strcmp(text.Text, "Hello") == 0;
	for (int i = 5; i < 0x20; ++i) {
		padded = padded && text.Text[i] == '\0';
	}
	Check("Set copies and zero-fills", padded);

	// 40 characters: the first 31 are kept.
	std::memset(text.Text, 'x', sizeof(text.Text));
	text.Set("0123456789012345678901234567890123456789");
	Check("Set cuts at 31 characters", std::strcmp(text.Text, "0123456789012345678901234567890") == 0
		&& text.Text[0x1F] == '\0');

	text.Set(nullptr);
	Check("Set(null) empties the text, writing one byte", text.Text[0] == '\0' && text.Text[1] == '1');

	ActionText source;
	std::memset(source.Text, 0, sizeof(source.Text));
	std::strcpy(source.Text, "theme");
	ActionText result;
	std::memset(result.Text, 'r', sizeof(result.Text));
	Check("Assign hands back the result", text.Assign(&result, &source) == &result);
	Check("Assign copies all 32 bytes into both", std::memcmp(text.Text, source.Text, 0x20) == 0
		&& std::memcmp(result.Text, source.Text, 0x20) == 0);
	std::memset(result.Text, 'r', sizeof(result.Text));
	text.Text[6] = 'q'; // past the terminator: the copy is by bytes
	Check("Assign from itself", text.Assign(&result, &text) == &result
		&& std::memcmp(result.Text, text.Text, 0x20) == 0 && result.Text[6] == 'q'
		&& std::strcmp(text.Text, "theme") == 0);
}

void TestDestructorAndClear()
{
	static TActionClass watcher;
	int const types = PointerExpiredNotification::NotifyInvalidType.Array.Count;
	int const actions = PointerExpiredNotification::NotifyInvalidActionOrEvent.Array.Count;
	int const all = TActionClass::Array.Count;

	TActionClass * const next = new TActionClass;
	TActionClass * const doomed = new TActionClass;
	doomed->NextAction = next;
	watcher.NextAction = doomed;
	std::strcpy(doomed->Text, "text");
	Check("two actions joined the three lists",
		PointerExpiredNotification::NotifyInvalidType.Array.Count == types + 2
		&& PointerExpiredNotification::NotifyInvalidActionOrEvent.Array.Count == actions + 2
		&& TActionClass::Array.Count == all + 2);

	delete doomed; // slot 8
	Check("the action left the three lists",
		PointerExpiredNotification::NotifyInvalidType.Array.Count == types + 1
		&& PointerExpiredNotification::NotifyInvalidActionOrEvent.Array.Count == actions + 1
		&& TActionClass::Array.Count == all + 1);
	AbstractClass * const gone = doomed;
	TActionClass * const goneAction = doomed;
	Check("and is in none of them",
		PointerExpiredNotification::NotifyInvalidType.Array.FindItemIndex(gone) == -1
		&& PointerExpiredNotification::NotifyInvalidActionOrEvent.Array.FindItemIndex(gone) == -1
		&& TActionClass::Array.FindItemIndex(goneAction) == -1);
	Check("the survivor is where the gone one was", TActionClass::Array.Items[all] == next);
	// The other actions were told: the watcher's chain closes over it.
	Check("the watcher's chain closes over the destroyed action", watcher.NextAction == next);

	delete next;
	Check("the second one too", TActionClass::Array.Count == all && watcher.NextAction == nullptr
		&& PointerExpiredNotification::NotifyInvalidActionOrEvent.Array.Count == actions);

	// DynamicVectorClass<TActionClass *>::Clear.
	DynamicVectorClass<TActionClass *> list;
	TActionClass * const one = &watcher;
	list.AddItem(one);
	list.AddItem(one);
	Check("two in the list", list.Count == 2 && list.Items != nullptr && list.Capacity >= 2 && list.IsAllocated);
	list.Clear();
	Check("Clear empties and frees", list.Count == 0 && list.Items == nullptr && list.Capacity == 0
		&& !list.IsAllocated);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	TheWorld();
	TestWakeupAttachedObjects();
	TestWakeupAllHarmless();
	TestWakeupGroup();
	TestSellAndBerserk();
	TestHouseSettings();
	TestSuperweapons();
	TestFlashBuildings();
	TestTechLevel();
	TestStormAndAmbient();
	TestMapHandlers();
	TestTeams();
	TestText();
	TestDestructorAndClear();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
