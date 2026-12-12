// The map-action handlers of wave 9b's upper range.
// VERIFIES 0x6E45E0 (TActionClass::FindHouseByIndex)
// VERIFIES 0x6E1E40 (TActionClass::EnableProductionForHouse)
// VERIFIES 0x6E1EA0 (TActionClass::FireSale)
// VERIFIES 0x6E1F00 (TActionClass::EnableAutocreateForHouse)
// VERIFIES 0x6E2FA0 (TActionClass::EnableAITriggers)
// VERIFIES 0x6E3000 (TActionClass::DisableAITriggers)
// VERIFIES 0x6E3060 (TActionClass::Cheer)
// VERIFIES 0x6E30C0 (TActionClass::RestoreStartingUnitsOf)
// VERIFIES 0x6E3120 (TActionClass::RestoreStartingBuildingsOf)
// VERIFIES 0x6E31E0 (TActionClass::DestroyAllBuildingsOf)
// VERIFIES 0x6E3240 (TActionClass::DestroyAllNonNavalUnitsOf)
// VERIFIES 0x6E32A0 (TActionClass::DestroyAllNavalUnitsOf)
// VERIFIES 0x6E0AA0 (TActionClass::SwitchAttachedObjectsToHouse)
// VERIFIES 0x6E0790 (TActionClass::SmallLightFlashAt)
// VERIFIES 0x6E07F0 (TActionClass::MediumLightFlashAt)
// VERIFIES 0x6E0850 (TActionClass::LargeLightFlashAt)
// VERIFIES 0x6E0FA0 (TActionClass::GlobalSet)
// VERIFIES 0x6E0FC0 (TActionClass::GlobalClear)
// VERIFIES 0x6E2BE0 (TActionClass::LocalSet)
// VERIFIES 0x6E2C00 (TActionClass::LocalClear)
// VERIFIES 0x6E13A0 (TActionClass::MissionTimerStart)
// VERIFIES 0x6E13E0 (TActionClass::MissionTimerStop)
// VERIFIES 0x6E1440 (TActionClass::MissionTimerExtend)
// VERIFIES 0x6E14A0 (TActionClass::MissionTimerShorten)
// VERIFIES 0x6E1530 (TActionClass::MissionTimerStartWithText)
// VERIFIES 0x6E15F0 (TActionClass::MissionTimerSetText)
// VERIFIES 0x6E1760 (TActionClass::PlayAudio)
// VERIFIES 0x6E1F60 (TActionClass::CreateTeam)
// VERIFIES 0x6E4020 (TActionClass::FlashTeamFor)
// VERIFIES 0x6E2AF0 (TActionClass::EnableTrigger)
// VERIFIES 0x6E2B70 (TActionClass::DisableTrigger)
// VERIFIES 0x7268F0 (TriggerClass::Enable)
// Expected values worked out by hand from the pseudocode and the
// disassembly. Every game object that never unregisters is a static.
#include "fakes.h"
#include "w12a_typerules.h"

#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "spotlight/spotlightclass.h"
#include "tactical/tacticalclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "text/stringtable.h"
#include "audio/audiolist.h"
#include "trigger/destroyedobjects.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

CellStruct const NoCell{0, 0};

// What every handler here works on: two houses of countries 5 and 7, the
// second also playing multiplayer slot 2 (0x117D), and a trigger owned by
// a third house.
struct World
{
	World()
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
		CountryA.ArrayIndex = 5;
		CountryB.ArrayIndex = 7;
		CountryC.ArrayIndex = 9;
		HouseA.Type = &CountryA;
		HouseB.Type = &CountryB;
		Owner.Type = &CountryC;
		Houses[0] = &HouseA;
		Houses[1] = &HouseB;
		Houses[2] = &Owner;
		HouseClass::ArrayItems = Houses;
		HouseClass::ArrayCount = 3;
		for (int & index : Scenario.HouseIndices) {
			index = -1;
		}
		Scenario.HouseIndices[2] = 1; // slot 2 is played by Houses[1]
		Trigger.House = &Owner;
		Tag.FirstTrigger = &Trigger;
		OtherTag.FirstTrigger = &OtherTrigger;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
	HouseTypeClass CountryA, CountryB, CountryC;
	HouseClass HouseA, HouseB, Owner;
	HouseClass * Houses[3];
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

// A 512 x 512 map with cells only where the test asks for them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(8)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass & At(int x, int y)
	{
		CellClass *& slot = Cells[static_cast<std::size_t>(y * 0x200 + x)];
		if (slot == nullptr) {
			slot = &Storage[Used++];
			slot->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		}
		return *slot;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	std::size_t Used = 0;
};

using Handler = bool (TActionClass::*)(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &);

void TestFindHouse()
{
	World & world = TheWorld();
	Check("find: no trigger, no house", TActionClass::FindHouseByIndex(nullptr, 5) == nullptr
		&& TActionClass::FindHouseByIndex(nullptr, 0x2325) == nullptr);
	Check("find: 0x2325 is the trigger's own house", TActionClass::FindHouseByIndex(&world.Trigger, 0x2325) == &world.Owner);
	Check("find: -1 is nobody", TActionClass::FindHouseByIndex(&world.Trigger, -1) == nullptr);
	Check("find: a country", TActionClass::FindHouseByIndex(&world.Trigger, 5) == &world.HouseA
		&& TActionClass::FindHouseByIndex(&world.Trigger, 7) == &world.HouseB);
	Check("find: a country nobody plays", TActionClass::FindHouseByIndex(&world.Trigger, 6) == nullptr);
	Check("find: a multiplayer slot", TActionClass::FindHouseByIndex(&world.Trigger, 0x117D) == &world.HouseB);
	Check("find: an empty multiplayer slot", TActionClass::FindHouseByIndex(&world.Trigger, 0x117B) == nullptr);
	// 0x117A and 0x1183 are no slot numbers: countries nobody plays.
	Check("find: just outside the slot numbers", TActionClass::FindHouseByIndex(&world.Trigger, 0x117A) == nullptr
		&& TActionClass::FindHouseByIndex(&world.Trigger, 0x1183) == nullptr);
}

// The refusals every house-naming handler shares.
void CheckRefusals(char const * name, Handler handler)
{
	World & world = TheWorld();
	static TActionClass action;
	action.Value = 5;
	bool ok = !(action.*handler)(&world.HouseA, nullptr, nullptr, NoCell); // no trigger
	action.Value = -1;
	ok = ok && !(action.*handler)(&world.HouseA, nullptr, &world.Trigger, NoCell);
	action.Value = 6; // a country nobody plays
	ok = ok && !(action.*handler)(&world.HouseA, nullptr, &world.Trigger, NoCell);
	if (!ok) {
		std::printf("FAIL %s: refusals\n", name);
		++failures;
	}
}

struct Cheerer : FakeTechno
{
	void Cheer(bool force) override
	{
		++Cheers;
		Forced = force;
	}
	int Cheers = 0;
	bool Forced = true;
};

// A unit type whose CreateObject makes fakes and notes for whom.
struct Garage : UnitTypeClass
{
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		LastOwner = owner;
		++Asked;
		FakeUnit * const made = new FakeUnit;
		made->ForceCreateResult = true;
		Made.push_back(made);
		return made;
	}
	std::vector<FakeUnit *> Made;
	HouseClass * LastOwner = nullptr;
	int Asked = 0;
};

void TestHouseHandlers()
{
	World & world = TheWorld();
	static TActionClass action;
	HouseClass & a = world.HouseA;
	HouseClass & b = world.HouseB;

	CheckRefusals("production", &TActionClass::EnableProductionForHouse);
	CheckRefusals("fire sale", &TActionClass::FireSale);
	CheckRefusals("autocreate", &TActionClass::EnableAutocreateForHouse);
	CheckRefusals("AI triggers on", &TActionClass::EnableAITriggers);
	CheckRefusals("AI triggers off", &TActionClass::DisableAITriggers);
	CheckRefusals("cheer", &TActionClass::Cheer);
	CheckRefusals("restore units", &TActionClass::RestoreStartingUnitsOf);
	CheckRefusals("restore buildings", &TActionClass::RestoreStartingBuildingsOf);
	CheckRefusals("destroy buildings", &TActionClass::DestroyAllBuildingsOf);
	CheckRefusals("destroy land units", &TActionClass::DestroyAllNonNavalUnitsOf);
	CheckRefusals("destroy naval units", &TActionClass::DestroyAllNavalUnitsOf);
	CheckRefusals("switch attached", &TActionClass::SwitchAttachedObjectsToHouse);
	Check("refusals changed nothing", !a.Production && !a.AutocreateAllowed && !a.AITriggersActive && a.AIMode == 0
		&& !b.Production && !world.Owner.Production);

	// The house parameter is never the one acted on: Value names it.
	action.Value = 5;
	Check("production: country 5", action.EnableProductionForHouse(&b, nullptr, &world.Trigger, NoCell)
		&& a.Production && !b.Production);
	action.Value = 0x117D;
	Check("autocreate: slot 2", action.EnableAutocreateForHouse(&a, nullptr, &world.Trigger, NoCell)
		&& b.AutocreateAllowed && !a.AutocreateAllowed && !b.Production);
	action.Value = 0x2325;
	Check("AI triggers: the trigger's house", action.EnableAITriggers(&a, nullptr, &world.Trigger, NoCell)
		&& world.Owner.AITriggersActive && !a.AITriggersActive);
	Check("AI triggers: off again", action.DisableAITriggers(&a, nullptr, &world.Trigger, NoCell)
		&& !world.Owner.AITriggersActive);
	action.Value = 7;
	Check("fire sale: AI mode 4", action.FireSale(nullptr, nullptr, &world.Trigger, NoCell) && b.AIMode == 4 && a.AIMode == 0);
	a.Production = false;
	b.AutocreateAllowed = false;
	b.AIMode = 0;

	// Cheer: the named house's technos, not forced.
	{
		world.Rules.CheerSound = -1;
		Cheerer mine, theirs;
		mine.Owner = &a;
		theirs.Owner = &b;
		action.Value = 5;
		Check("cheer: true", action.Cheer(&b, nullptr, &world.Trigger, NoCell));
		Check("cheer: the named house's technos", mine.Cheers == 1 && !mine.Forced && theirs.Cheers == 0);
	}

	// The three sweeps: each matching object of the named house takes its
	// health as damage (HouseClass's own tests pin the details).
	{
		static UnitTypeClass land, sea;
		sea.Naval = true;
		static BuildingTypeClass buildingType;
		static WarheadTypeClass c4;
		world.Rules.C4Warhead = &c4;
		FakeBuilding building;
		FakeUnit tank, boat, foreign;
		building.Type = &buildingType;
		tank.Type = &land;
		boat.Type = &sea;
		foreign.Type = &land;
		for (TechnoClass * one : {static_cast<TechnoClass *>(&building), static_cast<TechnoClass *>(&tank),
				static_cast<TechnoClass *>(&boat), static_cast<TechnoClass *>(&foreign)}) {
			one->Owner = &a;
			one->InLimbo = false;
			one->Health = 40;
		}
		foreign.Owner = &b;
		action.Value = 5;
		Check("destroy buildings: true", action.DestroyAllBuildingsOf(&b, nullptr, &world.Trigger, NoCell));
		Check("destroy buildings: only the building", building.DamagesReceived == 1 && building.LastDamage == 40
			&& tank.DamagesReceived == 0 && boat.DamagesReceived == 0 && foreign.DamagesReceived == 0);
		Check("destroy land units: true", action.DestroyAllNonNavalUnitsOf(&b, nullptr, &world.Trigger, NoCell));
		Check("destroy land units: only the tank", tank.DamagesReceived == 1 && boat.DamagesReceived == 0
			&& building.DamagesReceived == 1 && foreign.DamagesReceived == 0);
		Check("destroy naval units: true", action.DestroyAllNavalUnitsOf(&b, nullptr, &world.Trigger, NoCell));
		Check("destroy naval units: only the boat", boat.DamagesReceived == 1 && tank.DamagesReceived == 1
			&& foreign.DamagesReceived == 0);
		world.Rules.C4Warhead = nullptr;
		Retire(building); // the destructor is real (tests/fakes.h)
	}

	// The two restores walk the named house's starting list.
	{
		Board board;
		board.At(4, 6);
		static Garage garage;
		static StartingTechnoStruct entry;
		entry.Unit = &garage;
		entry.Cell = CellStruct{4, 6};
		StartingTechnoStruct * entries[1] = {&entry};
		Borrowed<StartingTechnoStruct *> list(b.StartingUnits, entries, 1);
		action.Value = 7;
		Check("restore units: true", action.RestoreStartingUnitsOf(&a, nullptr, &world.Trigger, NoCell));
		Check("restore units: made for the named house", garage.Asked == 1 && garage.LastOwner == &b
			&& garage.Made.size() == 1 && garage.Made[0]->ForceCreates == 1);
		// A unit type is no building: the building restore makes nothing.
		Check("restore buildings: true", action.RestoreStartingBuildingsOf(&a, nullptr, &world.Trigger, NoCell));
		Check("restore buildings: skips what is no building type", garage.Asked == 1);
		for (FakeUnit * made : garage.Made) {
			delete made;
		}
		garage.Made.clear();
	}

	// SwitchAttachedObjectsToHouse: placed technos whose tag holds the
	// trigger.
	{
		FakeTechno attached, otherTag, noTag, dead, offMap, limbo;
		for (FakeTechno * one : {&attached, &otherTag, &noTag, &dead, &offMap, &limbo}) {
			one->IsAlive = true;
			one->IsOnMap = true;
			one->InLimbo = false;
			one->AttachedTag = &world.Tag;
		}
		otherTag.AttachedTag = &world.OtherTag;
		noTag.AttachedTag = nullptr;
		dead.IsAlive = false;
		offMap.IsOnMap = false;
		limbo.InLimbo = true;
		action.Value = 7;
		Check("switch: true when one was switched", action.SwitchAttachedObjectsToHouse(&a, nullptr, &world.Trigger, NoCell));
		Check("switch: the attached one, to the named house, unannounced", attached.OwningHousesSet == 1
			&& attached.LastOwningHouseSet == &b && !attached.LastOwningHouseAnnounce);
		Check("switch: nobody else", otherTag.OwningHousesSet == 0 && noTag.OwningHousesSet == 0
			&& dead.OwningHousesSet == 0 && offMap.OwningHousesSet == 0 && limbo.OwningHousesSet == 0);
		// A trigger no tag holds (0x2325 would name its house: none).
		static TriggerClass loose;
		Check("switch: false when nothing is attached", !action.SwitchAttachedObjectsToHouse(&a, nullptr, &loose, NoCell)
			&& otherTag.OwningHousesSet == 0 && attached.OwningHousesSet == 1);
		for (FakeTechno * one : {&attached, &otherTag, &noTag, &dead, &offMap, &limbo}) {
			one->AttachedTag = nullptr;
		}
	}
}

void TestFlashes()
{
	World & world = TheWorld();
	Board board;
	board.At(9, 3);
	world.Scenario.Waypoints[12] = CellStruct{9, 3};
	static WarheadTypeClass c4;
	c4.Bright = true;
	c4.CombatLightSize = 0.0f;
	world.Rules.C4Warhead = &c4;
	int const savedDetail = GameOptionsClass::Instance.DetailLevel;
	unsigned const savedRate = FPSCounter::CurrentFrameRate;
	unsigned const savedMin = Detail::MinFrameRate;
	unsigned const savedZone = Detail::BufferZoneWidth;
	bool const savedReduced = FPSCounter::ReducedEffects;
	Detail::MinFrameRate = 20;
	Detail::BufferZoneWidth = 0;
	FPSCounter::ReducedEffects = false;
	FPSCounter::CurrentFrameRate = 30;
	GameOptionsClass::Instance.DetailLevel = 2;
	int const before = SpotlightClass::Array.Count;
	static TActionClass action;
	action.Value = 12;

	// The size is the damage * 64 / 256 held to 21..63: 50 gives 21 (12
	// raised), 100 gives 25, 300 gives 63 (75 cut).
	struct Case { Handler handler; int size; char const * name; };
	Case const cases[] = {{&TActionClass::SmallLightFlashAt, 21, "small"}, {&TActionClass::MediumLightFlashAt, 25, "medium"},
		{&TActionClass::LargeLightFlashAt, 63, "large"}};
	for (Case const & c : cases) {
		bool const answer = (action.*c.handler)(nullptr, nullptr, nullptr, NoCell);
		bool ok = answer && SpotlightClass::Array.Count == before + 1;
		if (ok) {
			SpotlightClass * const spot = SpotlightClass::Array.Items[SpotlightClass::Array.Count - 1];
			// The middle of cell (9, 3) on the ground.
			ok = spot->Size == c.size && spot->Coords.X == 9 * 256 + 128 && spot->Coords.Y == 3 * 256 + 128
				&& spot->Coords.Z == 0 && spot->DisableFlags == 0;
		}
		if (!ok) {
			std::printf("FAIL flash: %s\n", c.name);
			++failures;
		}
		while (SpotlightClass::Array.Count > before) {
			delete SpotlightClass::Array.Items[SpotlightClass::Array.Count - 1];
		}
	}
	// Not forced: a warhead that is not bright flashes nothing.
	c4.Bright = false;
	Check("flash: a dull warhead flashes nothing", action.LargeLightFlashAt(nullptr, nullptr, nullptr, NoCell)
		&& SpotlightClass::Array.Count == before);

	world.Rules.C4Warhead = nullptr;
	GameOptionsClass::Instance.DetailLevel = savedDetail;
	FPSCounter::CurrentFrameRate = savedRate;
	Detail::MinFrameRate = savedMin;
	Detail::BufferZoneWidth = savedZone;
	FPSCounter::ReducedEffects = savedReduced;
}

void TestVariables()
{
	World & world = TheWorld();
	static TActionClass action;
	action.Value = 7;
	Check("global set", action.GlobalSet(nullptr, nullptr, nullptr, NoCell) && world.Scenario.GlobalVariables[7].Value
		&& !world.Scenario.LocalVariables[7].Value);
	Check("global clear", action.GlobalClear(nullptr, nullptr, nullptr, NoCell) && !world.Scenario.GlobalVariables[7].Value);
	action.Value = 99;
	Check("local set", action.LocalSet(nullptr, nullptr, nullptr, NoCell) && world.Scenario.LocalVariables[99].Value);
	Check("local clear", action.LocalClear(nullptr, nullptr, nullptr, NoCell) && !world.Scenario.LocalVariables[99].Value);
	// An index past the variables changes nothing and is still true.
	action.Value = 50;
	Check("global set: past the last", action.GlobalSet(nullptr, nullptr, nullptr, NoCell));
	action.Value = 100;
	Check("local set: past the last", action.LocalSet(nullptr, nullptr, nullptr, NoCell));
	action.Value = -1;
	Check("set: a negative index", action.GlobalSet(nullptr, nullptr, nullptr, NoCell)
		&& action.LocalClear(nullptr, nullptr, nullptr, NoCell));
}

void TestMissionTimer()
{
	World & world = TheWorld();
	int const savedFrame = Unsorted::CurrentFrame;
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = nullptr;
	TabClass & tab = TabClass::Instance;
	bool const savedPinged = tab.MissionTimerPinged;
	CDTimerClass & timer = world.Scenario.MissionTimer;
	static TActionClass action;
	auto Pinged = [&tab]() {
		bool const was = tab.MissionTimerPinged;
		tab.MissionTimerPinged = false;
		return was;
	};
	tab.MissionTimerPinged = false;

	// Start: only a stopped timer.
	Unsorted::CurrentFrame = 1000;
	timer.StartTime = -1;
	timer.TimeLeft = 300;
	Check("start: a stopped timer runs from this frame", action.MissionTimerStart(nullptr, nullptr, nullptr, NoCell)
		&& timer.StartTime == 1000 && timer.TimeLeft == 300 && Pinged());
	Unsorted::CurrentFrame = 1040;
	Check("start: a running timer is left alone, nothing told", action.MissionTimerStart(nullptr, nullptr, nullptr, NoCell)
		&& timer.StartTime == 1000 && timer.TimeLeft == 300 && !Pinged());

	// Stop: what is left is kept (300 - 40).
	Check("stop: keeps what is left", action.MissionTimerStop(nullptr, nullptr, nullptr, NoCell)
		&& timer.StartTime == -1 && timer.TimeLeft == 260 && Pinged());
	Check("stop: a stopped timer is left alone, nothing told", action.MissionTimerStop(nullptr, nullptr, nullptr, NoCell)
		&& timer.StartTime == -1 && timer.TimeLeft == 260 && !Pinged());
	// A timer that ran out stops at 0.
	timer.StartTime = 100;
	timer.TimeLeft = 50;
	Check("stop: a timer that ran out", action.MissionTimerStop(nullptr, nullptr, nullptr, NoCell)
		&& timer.StartTime == -1 && timer.TimeLeft == 0 && Pinged());

	// Extend: Value * 15 frames more, from this frame.
	timer.StartTime = 1000;
	timer.TimeLeft = 300;
	action.Value = 4;
	Check("extend: what is left plus 60", action.MissionTimerExtend(nullptr, nullptr, nullptr, NoCell)
		&& timer.StartTime == 1040 && timer.TimeLeft == 320 && Pinged());
	timer.StartTime = -1;
	timer.TimeLeft = 10;
	Check("extend: a stopped timer starts", action.MissionTimerExtend(nullptr, nullptr, nullptr, NoCell)
		&& timer.StartTime == 1040 && timer.TimeLeft == 70 && Pinged());
	timer.StartTime = 0;
	timer.TimeLeft = 10; // ran out long ago
	action.Value = -2;
	Check("extend: a negative value from nothing", action.MissionTimerExtend(nullptr, nullptr, nullptr, NoCell)
		&& timer.TimeLeft == -30 && Pinged());

	// Shorten: Value * 15 frames less; nothing when not more is left.
	timer.StartTime = 1000;
	timer.TimeLeft = 300; // 260 left
	action.Value = 4;
	Check("shorten: what is left less 60", action.MissionTimerShorten(nullptr, nullptr, nullptr, NoCell)
		&& timer.StartTime == 1040 && timer.TimeLeft == 200 && Pinged());
	timer.StartTime = 1000;
	timer.TimeLeft = 100; // exactly 60 left
	Check("shorten: exactly that much left gives 0", action.MissionTimerShorten(nullptr, nullptr, nullptr, NoCell)
		&& timer.StartTime == 1040 && timer.TimeLeft == 0 && Pinged());
	timer.StartTime = 1000;
	timer.TimeLeft = 101; // 61 left
	Check("shorten: one frame more is kept", action.MissionTimerShorten(nullptr, nullptr, nullptr, NoCell)
		&& timer.TimeLeft == 1 && Pinged());
	timer.StartTime = -1;
	timer.TimeLeft = 90;
	Check("shorten: a stopped timer starts", action.MissionTimerShorten(nullptr, nullptr, nullptr, NoCell)
		&& timer.StartTime == 1040 && timer.TimeLeft == 30 && Pinged());

	// Start with text: Value units from now, the caption emptied.
	static WideChar const caption[] = u"old";
	world.Scenario.MissionTimerTextCSF = caption;
	std::strcpy(world.Scenario.MissionTimerText, "OldLabel");
	world.Scenario.MissionTimerText[31] = 'x';
	timer.StartTime = -1;
	timer.TimeLeft = 5;
	action.Value = 20;
	Check("start with text: the time", action.MissionTimerStartWithText(nullptr, nullptr, nullptr, NoCell)
		&& timer.StartTime == 1040 && timer.TimeLeft == 300 && Pinged());
	bool emptied = world.Scenario.MissionTimerTextCSF != nullptr && world.Scenario.MissionTimerTextCSF[0] == 0;
	for (char c : world.Scenario.MissionTimerText) {
		emptied = emptied && c == '\0';
	}
	Check("start with text: the caption and all 32 bytes of the label emptied", emptied);

	// Set text: the label copied (31 characters at most), the caption from
	// the string table (not loaded here: its fixed error text or a
	// "MISSING:" string, either way not empty).
	std::strcpy(action.Text, "TXT_W9U_TIMER");
	Check("set text: true", action.MissionTimerSetText(nullptr, nullptr, nullptr, NoCell) && Pinged());
	Check("set text: the label", std::strcmp(world.Scenario.MissionTimerText, "TXT_W9U_TIMER") == 0
		&& world.Scenario.MissionTimerText[31] == '\0');
	Check("set text: the caption comes from the string table", world.Scenario.MissionTimerTextCSF != nullptr
		&& world.Scenario.MissionTimerTextCSF[0] != 0);
	Check("set text: the timer is left alone", timer.StartTime == 1040 && timer.TimeLeft == 300);
	// A label filling all 31 characters (the field's last byte is always
	// the terminator).
	std::memset(action.Text, 'Z', 31);
	action.Text[31] = '\0';
	action.MissionTimerSetText(nullptr, nullptr, nullptr, NoCell);
	Check("set text: 31 characters", std::strlen(world.Scenario.MissionTimerText) == 31
		&& world.Scenario.MissionTimerText[30] == 'Z');
	// An empty text empties both.
	action.Text[0] = '\0';
	Check("set text: empty", action.MissionTimerSetText(nullptr, nullptr, nullptr, NoCell) && Pinged());
	emptied = world.Scenario.MissionTimerTextCSF != nullptr && world.Scenario.MissionTimerTextCSF[0] == 0;
	for (char c : world.Scenario.MissionTimerText) {
		emptied = emptied && c == '\0';
	}
	Check("set text: empty text empties caption and label", emptied);

	StringTable::Unload();
	timer.StartTime = -1;
	timer.TimeLeft = 0;
	tab.MissionTimerPinged = savedPinged;
	TacticalClass::Instance = savedTactical;
	Unsorted::CurrentFrame = savedFrame;
}

void TestAudio()
{
	// The sound system with room for eight events and one sound.
	AudioController::SystemStarted = 1;
	AudioEventTag::Enabled = 1;
	AudioEventTag::Ready = 1;
	AudioEventTag::List.InitHead();
	AudioEventTag::Pool = AudioPoolTag::Create(8, sizeof(AudioEventTag));
	AudioEventTag::Count = 0;
	AudioEventTag::Peak = 0;
	AudioEventTag::NextStamp = 1;
	AudioEventClassTag::List.InitHead();
	bool const savedVoices = VocClass::VoicesEnabled;
	VocClass::VoicesEnabled = true;
	int const index = VocClass::Array.Count;
	static VocClass bang("W9uBang");
	static TActionClass action;

	action.Value = index;
	Check("audio: true", action.PlayAudio(nullptr, nullptr, nullptr, NoCell));
	CheckIs("audio: the sound plays", AudioEventTag::Count, 1);
	action.Value = index + 1;
	Check("audio: no such sound is still true", action.PlayAudio(nullptr, nullptr, nullptr, NoCell));
	CheckIs("audio: and plays nothing", AudioEventTag::Count, 1);
	action.Value = -1;
	action.PlayAudio(nullptr, nullptr, nullptr, NoCell);
	CheckIs("audio: nor does -1", AudioEventTag::Count, 1);

	VocClass::VoicesEnabled = savedVoices;
	AudioPoolTag::Destroy(AudioEventTag::Pool);
	AudioEventTag::Pool = nullptr;
	AudioEventTag::List.InitHead();
	AudioEventTag::Count = 0;
	AudioEventTag::Ready = 0;
	AudioController::SystemStarted = 0;
}

void TestTeams()
{
	World & world = TheWorld();
	int const savedInit = Unsorted::ScenarioInit;
	int const savedMode = SessionClass::Instance.GameMode;
	static TActionClass action;
	static TeamTypeClass type;
	type.Waypoint = -1;

	// CreateTeam: no team type does nothing; the counter is put back.
	Unsorted::ScenarioInit = 3;
	action.TeamType = nullptr;
	int const before = TeamClass::Array.Count;
	Check("create: no team type", action.CreateTeam(nullptr, nullptr, nullptr, NoCell)
		&& TeamClass::Array.Count == before && Unsorted::ScenarioInit == 3);
	// The team is made as during scenario set-up: a maximum that would
	// refuse it in play (0 in the campaign) does not count.
	Unsorted::ScenarioInit = 0;
	SessionClass::Instance.GameMode = 0;
	type.Owner = &world.HouseA;
	type.Max = 0;
	type.cntInstances = 0;
	Check("create: refused in play", type.CreateTeam(nullptr) == nullptr);
	action.TeamType = &type;
	Check("create: true", action.CreateTeam(&world.HouseB, nullptr, nullptr, NoCell));
	Check("create: made despite the maximum, for the type's owner", TeamClass::Array.Count == before + 1
		&& TeamClass::Array.Items[before]->Type == &type && TeamClass::Array.Items[before]->Owner == &world.HouseA);
	Check("create: the set-up counter is back", Unsorted::ScenarioInit == 0);
	if (TeamClass::Array.Count == before + 1) {
		TeamClass * const made = TeamClass::Array.Items[before];

		// FlashTeamFor: every member of the type's teams.
		FakeFoot member;
		made->FirstUnit = &member;
		action.Value = 33;
		Check("flash team: true", action.FlashTeamFor(nullptr, nullptr, nullptr, NoCell));
		CheckIs("flash team: the members flash for Value frames", member.Flashing.DurationRemaining, 33);
		action.TeamType = nullptr;
		action.Value = 5;
		Check("flash team: no team type", action.FlashTeamFor(nullptr, nullptr, nullptr, NoCell)
			&& member.Flashing.DurationRemaining == 33);
		made->FirstUnit = nullptr;
		delete made;
	}
	type.Owner = nullptr;
	type.Max = -1;
	action.TeamType = nullptr;
	SessionClass::Instance.GameMode = savedMode;
	Unsorted::ScenarioInit = savedInit;
}

void TestTriggers()
{
	World & world = TheWorld();
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 500;
	static TriggerTypeClass type, otherType;
	static TEventClass timed;
	static TriggerClass first, second, foreign;
	static TActionClass action;
	// One elapsed-time event (kind 13) of 6 units: ResetTimers gives the
	// trigger 90 frames from this frame.
	timed.EventKind = 13;
	timed.Value = 6;
	type.FirstEvent = &timed;
	first.Type = &type;
	second.Type = &type;
	foreign.Type = &otherType;
	TriggerClass * triggers[3] = {&first, &foreign, &second};
	Borrowed<TriggerClass *> list(TriggerClass::Array, triggers, 3);
	auto Reset = []() {
		for (TriggerClass * one : {&first, &second, &foreign}) {
			one->Enabled = false;
			one->Timer.StartTime = -1;
			one->Timer.TimeLeft = 0;
		}
	};

	// TriggerClass::Enable itself.
	Reset();
	first.Enable();
	Check("enable: on, timers reset", first.Enabled && first.Timer.StartTime == 500 && first.Timer.TimeLeft == 90);

	// No trigger type: nothing.
	Reset();
	action.TriggerType = nullptr;
	Check("enable trigger: no type", action.EnableTrigger(nullptr, nullptr, nullptr, NoCell) && !first.Enabled && !second.Enabled);
	Check("disable trigger: no type", action.DisableTrigger(nullptr, nullptr, nullptr, NoCell));

	// The type's triggers, where the type exists at the difficulty.
	action.TriggerType = &type;
	struct Case { int difficulty; bool easy, normal, hard; bool enabled; };
	Case const cases[] = {
		{0, true, false, false, true}, {0, false, true, true, false},
		{1, false, true, false, true}, {1, true, false, true, false},
		{2, false, false, true, true}, {2, true, true, false, false},
		{3, false, false, false, true}, {-1, false, false, false, true}, // outside 0..2 nothing is asked
	};
	for (Case const & c : cases) {
		Reset();
		world.Scenario.Difficulty1 = c.difficulty;
		type.Difficulty[0] = c.easy;
		type.Difficulty[1] = c.normal;
		type.Difficulty[2] = c.hard;
		bool const answer = action.EnableTrigger(nullptr, nullptr, nullptr, NoCell);
		if (!answer || first.Enabled != c.enabled || second.Enabled != c.enabled || foreign.Enabled
			|| (c.enabled && (first.Timer.StartTime != 500 || first.Timer.TimeLeft != 90))
			|| (!c.enabled && first.Timer.StartTime != -1)) {
			std::printf("FAIL enable trigger: difficulty %d (%d%d%d)\n", c.difficulty, c.easy, c.normal, c.hard);
			++failures;
		}
	}
	world.Scenario.Difficulty1 = 0;

	// Disable: every trigger of the type, whatever the difficulty.
	for (TriggerClass * one : {&first, &second, &foreign}) {
		one->Enabled = true;
	}
	type.Difficulty[0] = false;
	Check("disable trigger: the type's triggers", action.DisableTrigger(nullptr, nullptr, nullptr, NoCell)
		&& !first.Enabled && !second.Enabled && foreign.Enabled);
	foreign.Enabled = false;
	type.FirstEvent = nullptr;
	Unsorted::CurrentFrame = savedFrame;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	int const savedDestroyed = DestroyedObjects.Count;
	TestFindHouse();
	TestHouseHandlers();
	TestFlashes();
	TestVariables();
	TestMissionTimer();
	TestAudio();
	TestTeams();
	TestTriggers();
	DestroyedObjects.Count = savedDestroyed;
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
