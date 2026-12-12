// VERIFIES 0x71E940 (TEventClass::HasOccured)
// VERIFIES 0x7264C0 (TriggerClass::RegisterEvent)
// The test of a trigger event and the trigger's bookkeeping around it.
// Expected values are worked out by hand from the pseudocode, the
// disassembly and the four jump tables of 0x71E940.
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/timer.h"
#include "scenario/scenarioclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

// The TechnoClass constructor appends to TechnoClass::Array and nothing
// takes a techno out again: the test drops its own.
struct TechnoArrayGuard
{
	int Count = TechnoClass::Array.Count;
	~TechnoArrayGuard()
	{
		while (TechnoClass::Array.Count > Count) {
			TechnoClass::Array.RemoveItem(TechnoClass::Array.Count - 1);
		}
	}
};

// Two houses: `First` of country 3 with house index 0, `Second` of country
// 5 with house index 1.
struct World
{
	World()
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
		FirstCountry.ArrayIndex = 3;
		FirstCountry.TypeIndex = 3;
		SecondCountry.ArrayIndex = 5;
		SecondCountry.TypeIndex = 5;
		First.Type = &FirstCountry;
		First.ArrayIndex = 0;
		Second.Type = &SecondCountry;
		Second.ArrayIndex = 1;
		Houses[0] = &First;
		Houses[1] = &Second;
		HouseClass::ArrayItems = Houses;
		HouseClass::ArrayCount = 2;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
	HouseTypeClass FirstCountry;
	HouseTypeClass SecondCountry;
	HouseClass First;
	HouseClass Second;
	HouseClass * Houses[2];
};

World & TheWorld()
{
	static World world;
	return world;
}

// Events never unregister: they are static, one per call site.
#define EVENT(name, kind, value) \
	static TEventClass name; \
	name.EventKind = (kind); \
	name.Value = (value); \
	name.House = nullptr

// Asks an event with a persistent flag of its own and reports both.
struct Asked
{
	bool Result;
	bool Persistent;
};

Asked Ask(TEventClass & event, int happened, HouseClass * house, ObjectClass * object = nullptr,
	CDTimerClass * timer = nullptr, TechnoClass * source = nullptr)
{
	bool persistent = false;
	bool const result = event.HasOccured(happened, house, object, timer, &persistent, source);
	return Asked{result, persistent};
}

void TestStateKinds()
{
	World & world = TheWorld();
	int const frame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 1000;

	EVENT(none, 0, 0);
	Check("kind 0 never occurs", !Ask(none, 0, &world.First).Result);

	// The timer kinds: a timer never started has run out only with
	// nothing left; a started one when the frames since reach TimeLeft.
	EVENT(elapsed, 0x0D, 0);
	EVENT(delay, 0x33, 0);
	CDTimerClass timer;
	timer.StartTime = -1;
	timer.TimeLeft = 0;
	Check("timer: never started, nothing left", Ask(elapsed, 8, nullptr, nullptr, &timer).Result);
	timer.TimeLeft = 5;
	Check("timer: never started, time left", !Ask(elapsed, 8, nullptr, nullptr, &timer).Result);
	timer.StartTime = 995;
	Check("timer: five frames of five", Ask(elapsed, 8, nullptr, nullptr, &timer).Result);
	Check("timer: the random delay reads it the same", Ask(delay, 8, nullptr, nullptr, &timer).Result);
	timer.StartTime = 996;
	Check("timer: four frames of five", !Ask(elapsed, 8, nullptr, nullptr, &timer).Result);
	Check("timer: the flag is not set", !Ask(elapsed, 8, nullptr, nullptr, &timer).Persistent);

	// The mission timer: never when it was not started.
	EVENT(mission, 0x0E, 0);
	world.Scenario.MissionTimer.StartTime = -1;
	world.Scenario.MissionTimer.TimeLeft = 0;
	Check("mission timer: not started", !Ask(mission, 8, nullptr).Result);
	world.Scenario.MissionTimer.StartTime = 990;
	world.Scenario.MissionTimer.TimeLeft = 10;
	Check("mission timer: run out", Ask(mission, 8, nullptr).Result);
	world.Scenario.MissionTimer.TimeLeft = 11;
	Check("mission timer: one frame left", !Ask(mission, 8, nullptr).Result);
	world.Scenario.MissionTimer.StartTime = -1;

	// Variables.
	EVENT(globalSet, 0x1B, 3);
	EVENT(globalCleared, 0x1C, 3);
	EVENT(localSet, 0x24, 4);
	EVENT(localCleared, 0x25, 4);
	world.Scenario.GlobalVariables[3].Value = true;
	world.Scenario.LocalVariables[4].Value = false;
	Check("global 3 set", Ask(globalSet, 0, nullptr).Result && !Ask(globalCleared, 0, nullptr).Result);
	Check("local 4 cleared", !Ask(localSet, 0, nullptr).Result && Ask(localCleared, 0, nullptr).Result);
	world.Scenario.GlobalVariables[3].Value = false;
	world.Scenario.LocalVariables[4].Value = true;
	Check("global 3 cleared", !Ask(globalSet, 0, nullptr).Result && Ask(globalCleared, 0, nullptr).Result);
	Check("local 4 set", Ask(localSet, 0, nullptr).Result && !Ask(localCleared, 0, nullptr).Result);
	world.Scenario.LocalVariables[4].Value = false;
	// A variable that does not exist: the answer is the low byte of the
	// `persistent` pointer, whose stack slot the value shares.
	EVENT(noGlobal, 0x1B, 50);
	EVENT(noGlobalCleared, 0x1C, -1);
	EVENT(noLocal, 0x24, 100);
	alignas(256) static bool flags[2] = {};
	Check("no such global, pointer byte 0", !noGlobal.HasOccured(0, nullptr, nullptr, nullptr, &flags[0], nullptr));
	Check("no such global, pointer byte 1", noGlobal.HasOccured(0, nullptr, nullptr, nullptr, &flags[1], nullptr));
	Check("no such global cleared, pointer byte 0",
		noGlobalCleared.HasOccured(0, nullptr, nullptr, nullptr, &flags[0], nullptr));
	Check("no such local, pointer byte 1", noLocal.HasOccured(0, nullptr, nullptr, nullptr, &flags[1], nullptr));
	Check("the flag itself is not written", !flags[0] && !flags[1]);

	// The ambient light and the scenario's age (15 frames a second).
	EVENT(below, 0x2D, 50);
	EVENT(above, 0x2E, 50);
	world.Scenario.AmbientCurrent = 50;
	Check("ambient equal: below and above", Ask(below, 0, nullptr).Result && Ask(above, 0, nullptr).Result);
	world.Scenario.AmbientCurrent = 51;
	Check("ambient 51 against 50", !Ask(below, 0, nullptr).Result && Ask(above, 0, nullptr).Result);
	world.Scenario.AmbientCurrent = 49;
	Check("ambient 49 against 50", Ask(below, 0, nullptr).Result && !Ask(above, 0, nullptr).Result);
	EVENT(age, 0x2F, 66);
	Unsorted::CurrentFrame = 989; // 65 seconds
	Check("scenario time: 65 of 66 seconds", !Ask(age, 0, nullptr).Result);
	Unsorted::CurrentFrame = 990;
	Check("scenario time: 66 seconds", Ask(age, 0, nullptr).Result);

	// A kind the function does not know is true.
	EVENT(unknown, 0x50, -1);
	Check("an unknown kind", Ask(unknown, 0, &world.First).Result);
	Unsorted::CurrentFrame = frame;
}

void TestTechTypes()
{
	TechnoArrayGuard guard;
	static UnitTypeClass tank;
	static UnitTypeClass jeep;
	std::strcpy(tank.ID, "TANK");
	std::strcpy(jeep.ID, "JEEP");
	DynamicVectorClass<TechnoTypeClass *> & types = TechnoTypeClass::Array;
	int const typeCount = types.Count;
	types.AddItem(&tank);
	types.AddItem(&jeep);

	EVENT(exists, 0x3C, 2);
	EVENT(gone, 0x3D, 0);
	std::strcpy(exists.String, "TANK");
	std::strcpy(gone.String, "TANK");
	EVENT(nameless, 0x3C, 0);
	EVENT(namelessGone, 0x3D, 0);
	std::strcpy(nameless.String, "NOBODY");
	std::strcpy(namelessGone.String, "NOBODY");

	int const before = TechnoClass::Array.Count;
	if (before == 0) {
		Check("exists: no techno at all", !Ask(exists, 0, nullptr).Result);
		Check("gone: no techno at all", Ask(gone, 0, nullptr).Result);
	}
	static FakeTechno first;
	static FakeTechno second;
	static FakeTechno third;
	first.TypePtr = &tank;
	second.TypePtr = &jeep;
	third.TypePtr = &jeep;
	Check("exists: one tank of two wanted", !Ask(exists, 0, nullptr).Result);
	Check("gone: a tank is there", !Ask(gone, 0, nullptr).Result);
	third.TypePtr = &tank;
	Check("exists: two tanks", Ask(exists, 0, nullptr).Result);
	exists.Value = 3;
	Check("exists: three wanted", !Ask(exists, 0, nullptr).Result);
	exists.Value = 0;
	Check("exists: none wanted is true with any techno", Ask(exists, 0, nullptr).Result);
	first.TypePtr = &jeep;
	third.TypePtr = &jeep;
	Check("gone: no tank left", Ask(gone, 0, nullptr).Result);
	Check("exists: a name no type has", !Ask(nameless, 0, nullptr).Result);
	Check("gone: a name no type has is false too", !Ask(namelessGone, 0, nullptr).Result);
	// The types are searched from the end: a second type of the name wins.
	static UnitTypeClass tankAgain;
	std::strcpy(tankAgain.ID, "TANK");
	types.AddItem(&tankAgain);
	first.TypePtr = &tank;
	Check("gone: the later type of the name is the one meant", Ask(gone, 0, nullptr).Result);
	first.TypePtr = &tankAgain;
	Check("gone: and it is there", !Ask(gone, 0, nullptr).Result);

	while (types.Count > typeCount) {
		types.RemoveItem(types.Count - 1);
	}
}

struct Spy : FakeObject
{
	Spy() : FakeObject(AbstractType::Terrain) {}
	HouseClass * GetDisguiseHouse(bool) const override
	{
		++HouseAsked;
		return ShownHouse;
	}
	ObjectTypeClass * GetDisguise(bool) const override { return ShownType; }
	HouseClass * ShownHouse = nullptr;
	ObjectTypeClass * ShownType = nullptr;
	mutable int HouseAsked = 0;
};

void TestRaisedKinds()
{
	World & world = TheWorld();
	TechnoArrayGuard guard;

	// A kind that must be raised: only for its own event, never in the
	// Armageddon mode. Value -1 names no house, so nothing more is asked.
	EVENT(attacked, 0x06, -1);
	Check("raised: its own event", Ask(attacked, 6, nullptr).Result);
	Check("raised: another event", !Ask(attacked, 7, nullptr).Result);
	Unsorted::ArmageddonMode = true;
	Check("raised: not in the Armageddon mode", !Ask(attacked, 6, nullptr).Result);
	Unsorted::ArmageddonMode = false;
	Check("raised: the flag is not set", !Ask(attacked, 6, nullptr).Persistent);

	// Entered by an object.
	static FakeTechno visitor;
	visitor.Owner = &world.Second;
	for (int kind : {0x01, 0x18, 0x19, 0x1A, 0x3B}) {
		EVENT(entered, kind, -1);
		Asked const any = Ask(entered, kind, nullptr, &visitor);
		Check("entered: by anybody", any.Result && any.Persistent);
		Check("entered: the owner is remembered", entered.House == &world.Second);
		entered.House = nullptr;
		Check("entered: another event", !Ask(entered, 8, nullptr, &visitor).Result);
		Check("entered: no object", !Ask(entered, kind, nullptr, nullptr).Result);
		entered.Value = 5; // the second house's country
		Check("entered: by the house named", Ask(entered, kind, nullptr, &visitor).Result);
		entered.Value = 3; // the first house's
		Asked const other = Ask(entered, kind, nullptr, &visitor);
		Check("entered: by another house", !other.Result && !other.Persistent);
		Check("entered: nothing remembered then", entered.House == nullptr || entered.House == &world.Second);
		entered.Value = 9; // no house of that country
		Check("entered: a country without a house", !Ask(entered, kind, nullptr, &visitor).Result);
	}

	// Disguised as a house / as an infantry type.
	static Spy spy;
	EVENT(asHouse, 0x35, 5);
	spy.ShownHouse = &world.Second;
	spy.HouseAsked = 0;
	Asked const shown = Ask(asHouse, 0x35, nullptr, &spy);
	Check("spy as house: the house shown", shown.Result && shown.Persistent);
	CheckIs("spy as house: asked twice", spy.HouseAsked, 2);
	spy.ShownHouse = &world.First;
	Check("spy as house: another house shown", !Ask(asHouse, 0x35, nullptr, &spy).Result);
	spy.ShownHouse = nullptr;
	Check("spy as house: no disguise", !Ask(asHouse, 0x35, nullptr, &spy).Result);
	spy.ShownHouse = &world.Second;
	Check("spy as house: no object", !Ask(asHouse, 0x35, nullptr, nullptr).Result);
	Check("spy as house: another event", !Ask(asHouse, 0x36, nullptr, &spy).Result);
	asHouse.Value = -1;
	Check("spy as house: no house named", !Ask(asHouse, 0x35, nullptr, &spy).Result);
	asHouse.Value = 9;
	Check("spy as house: a country without a house", !Ask(asHouse, 0x35, nullptr, &spy).Result);

	static InfantryTypeClass soldier;
	static UnitTypeClass truck;
	soldier.ArrayIndex = 4;
	truck.ArrayIndex = 4;
	EVENT(asInfantry, 0x36, 4);
	spy.ShownType = &soldier;
	Asked const dressed = Ask(asInfantry, 0x36, nullptr, &spy);
	Check("spy as infantry: the type shown", dressed.Result && dressed.Persistent);
	asInfantry.Value = 5;
	Check("spy as infantry: another type", !Ask(asInfantry, 0x36, nullptr, &spy).Result);
	asInfantry.Value = 4;
	spy.ShownType = &truck;
	Check("spy as infantry: not an infantry type", !Ask(asInfantry, 0x36, nullptr, &spy).Result);
	spy.ShownType = nullptr;
	Check("spy as infantry: no disguise", !Ask(asInfantry, 0x36, nullptr, &spy).Result);
	spy.ShownType = &soldier;
	Check("spy as infantry: no object", !Ask(asInfantry, 0x36, nullptr, nullptr).Result);
	asInfantry.Value = -1;
	soldier.ArrayIndex = -1;
	Check("spy as infantry: no type named", !Ask(asInfantry, 0x36, nullptr, &spy).Result);
	soldier.ArrayIndex = 4;

	// Attacked by a house: the attacker's owner by house index (not by
	// country). Value 1 is the second house; as a country index it names
	// no house, so nothing more is asked.
	static FakeTechno attacker;
	attacker.Owner = &world.Second;
	EVENT(byHouse, 0x2C, 1);
	Check("attacked by house: the owner's index", Ask(byHouse, 0x2C, nullptr, nullptr, nullptr, &attacker).Result);
	attacker.Owner = &world.First;
	Check("attacked by house: another owner", !Ask(byHouse, 0x2C, nullptr, nullptr, nullptr, &attacker).Result);
	Check("attacked by house: no attacker", !Ask(byHouse, 0x2C, nullptr, nullptr, nullptr, nullptr).Result);
	Check("attacked by house: another event", !Ask(byHouse, 6, nullptr, nullptr, nullptr, &attacker).Result);
}

void TestWaypoint()
{
	World & world = TheWorld();
	std::vector<CellClass *> cells(0x40000, nullptr);
	static CellClass cell;
	cell.MapCoords = CellStruct{10, 10};
	cell.IsoTileTypeIndex = 0xFFFF;
	cells[10 * 0x200 + 10] = &cell;
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	world.Scenario.Waypoints[7] = CellStruct{10, 10};

	// The waypoint's cell centre is (2688, 2688, 0); 0x500 = 1280 leptons.
	// The distance goes through the game's own square root (0x4CAC40, an
	// approximation), so the cases keep clear of the boundary by more
	// than its error.
	EVENT(near, 0x22, 7);
	static FakeObject walker(AbstractType::Terrain);
	walker.Location = CoordStruct{2688 + 1280, 2688, 0};
	Check("waypoint: 1280 leptons away", Ask(near, 0x22, nullptr, &walker).Result);
	walker.Location = CoordStruct{2688 + 1300, 2688, 0};
	Check("waypoint: 1300 leptons away", !Ask(near, 0x22, nullptr, &walker).Result);
	// 768, 1024 and 0 make 1280; the height counts.
	walker.Location = CoordStruct{2688 - 768, 2688 + 1024, 0};
	Check("waypoint: 768 and 1024", Ask(near, 0x22, nullptr, &walker).Result);
	// 300 up makes 1314.
	walker.Location = CoordStruct{2688 - 768, 2688 + 1024, 300};
	Check("waypoint: and 300 up", !Ask(near, 0x22, nullptr, &walker).Result);
	walker.Location = CoordStruct{2688, 2688, -1200};
	Check("waypoint: 1200 below", Ask(near, 0x22, nullptr, &walker).Result);
	Check("waypoint: another event", !Ask(near, 8, nullptr, &walker).Result);
	Check("waypoint: the flag is not set", !Ask(near, 0x22, nullptr, &walker).Persistent);

	MapClass::Instance.Cells.Items = nullptr;
	MapClass::Instance.Cells.Capacity = 0;
}

void TestHouseKinds()
{
	World & world = TheWorld();
	HouseClass & house = world.First;

	// Credits: the house's money against Value (which names no country).
	house.Balance = 100;
	EVENT(exceed, 0x0C, 100);
	EVENT(under, 0x34, 100);
	Check("credits 100 against 100", Ask(exceed, 0, &house).Result && Ask(under, 0, &house).Result);
	exceed.Value = 101;
	under.Value = 99;
	Check("credits 100 against 101 and 99", !Ask(exceed, 0, &house).Result && !Ask(under, 0, &house).Result);
	Check("credits: skipped without a house", Ask(exceed, 0, nullptr).Result && Ask(under, 0, nullptr).Result);
	house.Balance = 0;

	house.TotalKilledBuildings = 7;
	house.TotalKilledUnits = 9;
	EVENT(buildings, 0x0F, 7);
	EVENT(units, 0x10, 9);
	Check("destroyed numbers reached", Ask(buildings, 0, &house).Result && Ask(units, 0, &house).Result);
	buildings.Value = 8;
	units.Value = 10;
	Check("destroyed numbers not reached", !Ask(buildings, 0, &house).Result && !Ask(units, 0, &house).Result);
	house.TotalKilledBuildings = 0;
	house.TotalKilledUnits = 0;

	// No factories left: a placed building that produces something.
	{
		static BuildingTypeClass factoryType;
		static BuildingTypeClass plainType;
		factoryType.Factory = AbstractType::UnitType;
		static FakeBuilding factory;
		static FakeBuilding plain;
		factory.Type = &factoryType;
		plain.Type = &plainType;
		factory.InLimbo = false;
		plain.InLimbo = false;
		house.Buildings.AddItem(&plain);
		house.Buildings.AddItem(nullptr);
		house.Buildings.AddItem(&factory);
		house.OwnedBuildings = 2;
		EVENT(noFactories, 0x11, -1);
		Check("factories: one left", !Ask(noFactories, 0, &house).Result);
		factory.InLimbo = true;
		Check("factories: one in limbo does not count", Ask(noFactories, 0, &house).Result);
		factory.InLimbo = false;
		house.OwnedBuildings = 0;
		Check("factories: the list is not read without owned buildings", Ask(noFactories, 0, &house).Result);
		factoryType.Factory = AbstractType::None;
		house.OwnedBuildings = 2;
		Check("factories: none produces", Ask(noFactories, 0, &house).Result);
		house.OwnedBuildings = 0;
		house.Buildings.Clear();
		factory.InLimbo = true;
		plain.InLimbo = true;
	}

	// Civilians evacuated must be raised.
	EVENT(evacuated, 0x12, -1);
	Check("evacuated: not yet", !Ask(evacuated, 0x12, &house).Result);
	house.CiviliansEvacuated = true;
	Check("evacuated", Ask(evacuated, 0x12, &house).Result);
	Check("evacuated: another event", !Ask(evacuated, 8, &house).Result);
	house.CiviliansEvacuated = false;

	// The four "built a type" kinds need no event of their own. The unit
	// kind reads the slot at +0x274 and the aircraft kind the one at
	// +0x278.
	house.LastBuiltBuildingType = 11;
	house.LastBuiltInfantryType = 12;
	house.LastBuiltAircraftType = 13;
	house.LastBuiltVehicleType = 14;
	struct Built { int kind; int value; };
	Built const built[] = {{0x13, 11}, {0x15, 12}, {0x14, 13}, {0x16, 14}};
	for (Built const & b : built) {
		EVENT(event, b.kind, b.value);
		Asked const yes = Ask(event, 8, &house);
		Check("built: the type", yes.Result && yes.Persistent);
		event.Value = b.value + 20;
		Asked const no = Ask(event, 8, &house);
		Check("built: another type", !no.Result && !no.Persistent);
		Unsorted::ArmageddonMode = true;
		event.Value = b.value;
		Check("built: also in the Armageddon mode", Ask(event, 8, &house).Result);
		Unsorted::ArmageddonMode = false;
	}
	house.LastBuiltBuildingType = -1;
	house.LastBuiltInfantryType = -1;
	house.LastBuiltAircraftType = -1;
	house.LastBuiltVehicleType = -1;

	// A team of the event's type that is empty and leaving the map. (The
	// teams are never destroyed: the destructor is not this test's.)
	{
		static TeamTypeClass wanted;
		static TeamTypeClass otherType;
		TeamClass * const full = new TeamClass;
		TeamClass * const staying = new TeamClass;
		TeamClass * const stranger = new TeamClass;
		TeamClass * const leaving = new TeamClass;
		static FakeFoot member;
		full->Type = &wanted;
		full->FirstUnit = &member;
		full->IsLeavingMap = true;
		staying->Type = &wanted;
		stranger->Type = &otherType;
		stranger->IsLeavingMap = true;
		leaving->Type = &wanted;
		leaving->IsLeavingMap = true;
		TeamClass * teams[4] = {full, staying, stranger, leaving};
		TeamClass ** const savedItems = TeamClass::ArrayItems;
		int const savedCount = TeamClass::ArrayCount;
		TeamClass::ArrayItems = teams;
		EVENT(left, 0x17, -1);
		left.TeamType = &wanted;
		TeamClass::ArrayCount = 3;
		Check("team leaves: none of three", !Ask(left, 0x17, &house).Result);
		TeamClass::ArrayCount = 4;
		Asked const gone = Ask(left, 0x17, &house);
		Check("team leaves: the fourth", gone.Result && gone.Persistent);
		Check("team leaves: another event", !Ask(left, 8, &house).Result);
		TeamClass::ArrayCount = 0;
		Check("team leaves: no teams", !Ask(left, 0x17, &house).Result);
		left.TeamType = nullptr;
		TeamClass::ArrayItems = savedItems;
		TeamClass::ArrayCount = savedCount;
	}

	// A building of type Value among the house's active ones.
	EVENT(exists, 0x20, 6);
	EVENT(missing, 0x39, 6);
	house.ActiveBuildingTypes.GetItemCount(6);
	Asked const none = Ask(exists, 0, &house);
	Asked const noneMissing = Ask(missing, 0, &house);
	Check("building exists: none", !none.Result && !none.Persistent);
	Check("building does not exist: none", noneMissing.Result && noneMissing.Persistent);
	house.ActiveBuildingTypes.Items[6] = 1;
	Asked const one = Ask(exists, 0, &house);
	Asked const oneMissing = Ask(missing, 0, &house);
	Check("building exists: one", one.Result && one.Persistent);
	Check("building does not exist: one", !oneMissing.Result && !oneMissing.Persistent);
	house.ActiveBuildingTypes.Items[6] = 0;
}

void TestCountryKinds()
{
	World & world = TheWorld();
	HouseClass & subject = world.Second; // country 5

	// After the kind's own test the house of country Value is asked.
	EVENT(thieved, 0x03, 5);
	Check("thieved: not yet", !Ask(thieved, 3, nullptr).Result);
	subject.HasBeenThieved = true;
	Check("thieved", Ask(thieved, 3, nullptr).Result);
	Check("thieved: another event", !Ask(thieved, 8, nullptr).Result);
	thieved.Value = 9;
	subject.HasBeenThieved = false;
	Check("thieved: a country without a house is true", Ask(thieved, 3, nullptr).Result);

	EVENT(discovered, 0x05, 5);
	Check("discovered: not yet", !Ask(discovered, 0, nullptr).Result);
	subject.DiscoveredByPlayer = true;
	Check("discovered", Ask(discovered, 0, nullptr).Result);
	subject.DiscoveredByPlayer = false;

	// Destroyed: units (active vehicle and infantry types), buildings, all.
	EVENT(unitsAll, 0x09, 5);
	EVENT(buildingsAll, 0x0A, 5);
	EVENT(all, 0x0B, 5);
	Check("destroyed: nothing left",
		Ask(unitsAll, 0, nullptr).Result && Ask(buildingsAll, 0, nullptr).Result && Ask(all, 0, nullptr).Result);
	subject.ActiveUnitTypes.Total = 1;
	Check("destroyed: a vehicle left",
		!Ask(unitsAll, 0, nullptr).Result && Ask(buildingsAll, 0, nullptr).Result && !Ask(all, 0, nullptr).Result);
	subject.ActiveUnitTypes.Total = 0;
	subject.ActiveInfantryTypes.Total = 1;
	Check("destroyed: a soldier left",
		!Ask(unitsAll, 0, nullptr).Result && Ask(buildingsAll, 0, nullptr).Result && !Ask(all, 0, nullptr).Result);
	subject.ActiveInfantryTypes.Total = 0;
	subject.OwnedBuildings = 1;
	Check("destroyed: a building left",
		Ask(unitsAll, 0, nullptr).Result && !Ask(buildingsAll, 0, nullptr).Result && !Ask(all, 0, nullptr).Result);
	subject.OwnedBuildings = 0;

	// Power: low below 1.0, full from 1.0.
	EVENT(low, 0x1E, 5);
	EVENT(full, 0x3A, 5);
	subject.PowerOutput = 99;
	subject.PowerDrain = 100;
	Check("power 99 of 100", Ask(low, 0, nullptr).Result && !Ask(full, 0, nullptr).Result);
	subject.PowerOutput = 100;
	Check("power 100 of 100", !Ask(low, 0, nullptr).Result && Ask(full, 0, nullptr).Result);
	subject.PowerOutput = 0;
	subject.PowerDrain = 0;

	// Naval and land units.
	EVENT(naval, 0x37, 5);
	EVENT(land, 0x38, 5);
	subject.OwnedUnits = 3;
	subject.OwnedNavy = 3;
	Check("units: only ships", !Ask(naval, 0, nullptr).Result && Ask(land, 0, nullptr).Result);
	subject.OwnedNavy = 2;
	Check("units: a land unit", !Ask(naval, 0, nullptr).Result && !Ask(land, 0, nullptr).Result);
	subject.OwnedUnits = 0;
	subject.OwnedNavy = 0;
	Check("units: none", Ask(naval, 0, nullptr).Result && Ask(land, 0, nullptr).Result);
	subject.OwnedInfantry = 1;
	Check("units: a soldier counts as land", Ask(naval, 0, nullptr).Result && !Ask(land, 0, nullptr).Result);
	subject.OwnedInfantry = 0;

	// A house kind is asked both: credits of the trigger's house against
	// Value, then Value as a country. Country 5's house is asked nothing
	// for that kind, so the answer stays true.
	EVENT(exceed, 0x0C, 5);
	world.First.Balance = 5;
	Check("credits then country", Ask(exceed, 0, &world.First).Result);
	world.First.Balance = 0;
}

void TestRegisterEvent()
{
	World & world = TheWorld();
	TechnoArrayGuard guard;
	int const frame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 3000;

	// A type of country 3 with three events: scenario time (true from 10
	// seconds: frame 150), attacked by anybody (must be raised; its second
	// state flag is clear) and entered by anybody (raised, both flags).
	static TriggerTypeClass type;
	static TEventClass age;
	static TEventClass attacked;
	static TEventClass entered;
	age.EventKind = 0x2F;
	age.Value = 10;
	attacked.EventKind = 0x06;
	attacked.Value = -1;
	entered.EventKind = 0x18;
	entered.Value = -1;
	age.NextEvent = &attacked;
	attacked.NextEvent = &entered;
	entered.NextEvent = nullptr;
	type.FirstEvent = &age;
	type.House = &world.FirstCountry;
	static TriggerClass trigger;
	trigger.Type = &type;
	trigger.Enabled = true;
	trigger.Destroyed = false;
	trigger.OccuredEvents = 0;
	trigger.House = nullptr;
	static FakeTechno visitor;
	visitor.Owner = &world.Second;

	trigger.Enabled = false;
	Check("register: a disabled trigger", !trigger.RegisterEvent(8, nullptr, true, false, nullptr));
	trigger.Enabled = true;
	trigger.Destroyed = true;
	Check("register: a destroyed trigger", !trigger.RegisterEvent(8, nullptr, true, false, nullptr));
	trigger.Destroyed = false;

	// Any event: only the first occurs. Nothing is kept: the scenario
	// time's first state flag is clear.
	Check("register: one of three", !trigger.RegisterEvent(8, nullptr, false, true, nullptr));
	CheckIs("register: no bit kept", trigger.OccuredEvents, 0);
	// Attacked: the first two occur; the second's bit is not kept either
	// (its second flag is clear), so it has to be raised again.
	Check("register: two of three", !trigger.RegisterEvent(6, nullptr, false, true, nullptr));
	CheckIs("register: still no bit", trigger.OccuredEvents, 0);
	// Entered: first and third; the third sets `persistent` itself and its
	// bit is kept, and its house goes to the trigger.
	Check("register: entered, not attacked", !trigger.RegisterEvent(0x18, &visitor, false, false, nullptr));
	CheckIs("register: the third bit", trigger.OccuredEvents, 4);
	Check("register: the event's house is the trigger's", trigger.House == &world.Second);
	// Attacked again: now all three have occurred (the third by its bit).
	Check("register: all three", trigger.RegisterEvent(6, nullptr, false, false, nullptr));
	CheckIs("register: bits unchanged without `persistent`", trigger.OccuredEvents, 4);
	// With the bit set the event is not asked again: a different event
	// kind still passes for the third.
	entered.House = &world.First;
	Check("register: all three again", trigger.RegisterEvent(6, nullptr, false, false, nullptr));
	Check("register: a kept event still hands on its house", trigger.House == &world.First);
	entered.House = nullptr;

	// Forced: no event is asked.
	trigger.OccuredEvents = 0;
	Check("register: forced", trigger.RegisterEvent(8, nullptr, true, false, nullptr));
	CheckIs("register: forced keeps no bit", trigger.OccuredEvents, 0);

	// `persistent` resets the timers when the trigger fires: a type with
	// an elapsed-time event (12 seconds) gets its timer restarted and that
	// event's bit cleared.
	static TriggerTypeClass timed;
	static TEventClass elapsed;
	static TEventClass timedAttack;
	elapsed.EventKind = 0x0D;
	elapsed.Value = 12;
	elapsed.NextEvent = &timedAttack;
	timedAttack.EventKind = 0x07;
	timedAttack.Value = -1;
	timedAttack.NextEvent = nullptr;
	timed.FirstEvent = &elapsed;
	timed.House = &world.FirstCountry;
	static TriggerClass timedTrigger;
	timedTrigger.Type = &timed;
	timedTrigger.Enabled = true;
	timedTrigger.Timer.StartTime = 2990;
	timedTrigger.Timer.TimeLeft = 10;
	timedTrigger.OccuredEvents = 0;
	// The timer has run out (10 frames of 10) and the kind is raised:
	// fires; without `persistent` the timer is left alone.
	Check("register: timed, fires", timedTrigger.RegisterEvent(7, nullptr, false, false, nullptr));
	CheckIs("register: timer untouched", timedTrigger.Timer.StartTime, 2990);
	Check("register: timed, fires and resets", timedTrigger.RegisterEvent(7, nullptr, false, true, nullptr));
	CheckIs("register: timer restarted", timedTrigger.Timer.StartTime, 3000);
	CheckIs("register: for 12 seconds", timedTrigger.Timer.TimeLeft, 180);
	// The second event's bit was kept (raised kind, both flags, with
	// `persistent`); the elapsed time's never is.
	CheckIs("register: the raised event's bit", timedTrigger.OccuredEvents, 2);
	Check("register: not until the timer runs out again", !timedTrigger.RegisterEvent(8, nullptr, false, true, nullptr));
	// A failed pass does not reset anything.
	CheckIs("register: timer kept on failure", timedTrigger.Timer.StartTime, 3000);
	Unsorted::CurrentFrame = 3180;
	Check("register: after 12 seconds", timedTrigger.RegisterEvent(8, nullptr, false, false, nullptr));
	// Forced with `persistent` resets too.
	Check("register: forced and persistent", timedTrigger.RegisterEvent(8, nullptr, true, true, nullptr));
	CheckIs("register: forced restart", timedTrigger.Timer.StartTime, 3180);

	// The house handed to the events is the one of the type's country:
	// credits of country 3's house.
	static TriggerTypeClass rich;
	static TEventClass credits;
	credits.EventKind = 0x0C;
	credits.Value = 500;
	credits.NextEvent = nullptr;
	rich.FirstEvent = &credits;
	rich.House = &world.FirstCountry;
	static TriggerClass richTrigger;
	richTrigger.Type = &rich;
	richTrigger.Enabled = true;
	world.First.Balance = 499;
	world.Second.Balance = 9999;
	Check("register: the country's house is poor", !richTrigger.RegisterEvent(8, nullptr, false, false, nullptr));
	world.First.Balance = 500;
	Check("register: the country's house is rich", richTrigger.RegisterEvent(8, nullptr, false, false, nullptr));
	// A country without a house: the house kinds are skipped.
	static HouseTypeClass nowhere;
	nowhere.TypeIndex = 9;
	nowhere.ArrayIndex = 9;
	rich.House = &nowhere;
	world.First.Balance = 0;
	Check("register: no house of the country", richTrigger.RegisterEvent(8, nullptr, false, false, nullptr));
	world.Second.Balance = 0;

	// A type without events fires at once.
	static TriggerTypeClass empty;
	static TriggerClass emptyTrigger;
	emptyTrigger.Type = &empty;
	emptyTrigger.Enabled = true;
	Check("register: no events", emptyTrigger.RegisterEvent(8, nullptr, false, false, nullptr));

	Unsorted::CurrentFrame = frame;
	// The type destructors (wave 12t) delete their chains: the static
	// events are unlinked first.
	type.FirstEvent = nullptr;
	timed.FirstEvent = nullptr;
	rich.FirstEvent = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	TheWorld();
	TestStateKinds();
	TestTechTypes();
	TestRaisedKinds();
	TestWaypoint();
	TestHouseKinds();
	TestCountryKinds();
	TestRegisterEvent();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
