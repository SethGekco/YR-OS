// The house's constructor (0x4F54A0) and the house's and the light
// source's class objects (wave 19a, foundation pass): the factories have
// all six members now (their constructors are converted), run through the
// script of w18u_classfactories_test. Expected values by hand from the
// disassembly; the attack delay's product by hand from the chopped
// multiplication (Rules' AttackDelay 0.7 is just below 0.7, so a draw d
// gives (7d - 1) / 10; DamageDelay 1.3 times 900 gives 1170), the draws
// themselves from a copy of the scenario's generator (Randomizer::
// RandomRanged, pinned by its own tests).
//
// VERIFIES 0x4F54A0
// VERIFIES 0x6C3DC0
// VERIFIES 0x6C3DD0
// VERIFIES 0x6C3E40
// VERIFIES 0x6C3E60
// VERIFIES 0x6C3E90
// VERIFIES 0x6C3F10
// VERIFIES 0x6BFBC0
// VERIFIES 0x6BFBD0
// VERIFIES 0x6BFC40
// VERIFIES 0x6BFC60
// VERIFIES 0x6BFC90
// VERIFIES 0x6BFD10
#include "w12a_typerules.h"

#include "runtime/classfactories.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/connectionpointclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "lighting/lightsourceclass.h"
#include "locomotion/locomotionclass.h"
#include "object/pointerexpirednotification.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * name, char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s: %s\n", name, what);
		++failures;
	}
}

constexpr long Ok = 0;
constexpr long Pointer = static_cast<long>(0x80004003u);
constexpr long NoInterface = static_cast<long>(0x80004002u);
constexpr long InvalidArg = static_cast<long>(0x80070057u);
constexpr long NoAggregation = static_cast<long>(0x80040110u);

ClassID const EventsId{0x56272740u, 0x89BB, 0x11D1, {0xB7, 0x07, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

bool Holds(PointerExpiredNotification & list, void const * object)
{
	for (int i = 0; i < list.Array.Count; ++i) {
		if (static_cast<void const *>(list.Array.Items[i]) == object) {
			return true;
		}
	}
	return false;
}

void Unlist(PointerExpiredNotification & list, void const * object)
{
	for (int i = 0; i < list.Array.Count; ++i) {
		if (static_cast<void const *>(list.Array.Items[i]) == object) {
			list.Array.RemoveItem(i);
			return;
		}
	}
}

bool InFiveLists(HouseClass const * house)
{
	return Holds(PointerExpiredNotification::NotifyInvalidType, house)
		&& Holds(PointerExpiredNotification::NotifyInvalidFactory, house)
		&& Holds(PointerExpiredNotification::NotifyInvalidWaypoint, house)
		&& Holds(PointerExpiredNotification::NotifyInvalidTag, house)
		&& Holds(PointerExpiredNotification::NotifyInvalidObject, house);
}

bool Started(CDTimerClass const & timer, int start, int left)
{
	return timer.StartTime == start && timer.TimeLeft == left;
}

bool Text(WideChar const * text, char const * expected)
{
	int i = 0;
	for (; expected[i] != 0; ++i) {
		if (text[i] != static_cast<WideChar>(expected[i])) {
			return false;
		}
	}
	return text[i] == 0;
}

// The superweapons' destructor (0x6CE220) is not converted: a house's
// superweapons are taken out of their lists before the house goes.
void UnlistSupers(HouseClass * house)
{
	for (int i = 0; i < house->Supers.Count; ++i) {
		SuperClass * const weapon = house->Supers.Items[i];
		SuperClass::Array.RemoveItem(SuperClass::Array.FindItemIndex(weapon));
		Unlist(PointerExpiredNotification::NotifyInvalidType, weapon);
		Unlist(PointerExpiredNotification::NotifyInvalidHouse, weapon);
	}
}

// Every field of a house the constructor sets whatever its type.
void CheckCommon(char const * name, HouseClass const * house, int now)
{
	Check(name, "the scenario's second difficulty", house->AIDifficulty == 2);
	Check(name, "the multipliers 1.0, the delays 0.0", house->FirepowerMultiplier == 1.0
		&& house->GroundspeedMultiplier == 1.0 && house->AirspeedMultiplier == 1.0 && house->ArmorMultiplier == 1.0
		&& house->ROFMultiplier == 1.0 && house->CostMultiplier == 1.0 && house->BuildTimeMultiplier == 1.0
		&& house->RepairDelay == 0.0 && house->BuildDelay == 0.0);
	Check(name, "IQ 0 twice, tech level 1, no edge (-1)", house->IQLevel == 0 && house->IQLevel2 == 0
		&& house->TechLevel == 1 && house->StartingEdge == -1 && house->StartingCredits == 0 && house->AIMode == 0);
	Check(name, "the flags: NodeLogic, RecheckTechTree, IsToLook set", house->NodeLogic_1F0
		&& house->RecheckTechTree && house->IsToLook && !house->IsHumanPlayer && !house->IsInPlayerControl
		&& !house->Defeated && !house->IsGiverUpper && !house->FirestormActive);
	Check(name, "no path picked, none made", house->SelectedPathIndex == -1 && house->PlanningPaths[0] == nullptr
		&& house->PlanningPaths[11] == nullptr);
	Check(name, "nothing built last (-1)", house->LastBuiltBuildingType == -1 && house->LastBuiltInfantryType == -1
		&& house->LastBuiltAircraftType == -1 && house->LastBuiltVehicleType == -1);
	Check(name, "five timers started now with nothing left", Started(house->RepairTimer, now, 0)
		&& Started(house->AlertTimer, now, 0) && Started(house->BorrowedTime, now, 0)
		&& Started(house->PowerBlackoutTimer, now, 0) && Started(house->RadarBlackoutTimer, now, 0));
	Check(name, "the AI timers", Started(house->AITimer, now, 0) && Started(house->Unknown_Timer_5640, now, 0));
	Check(name, "the damage delay: 1.3 * 900", Started(house->DamageDelayTimer, now, 1170));
	Check(name, "the team, speech and trigger delays", Started(house->TeamDelayTimer, now, 1)
		&& Started(house->TriggerDelayTimer, now, 0) && Started(house->SpeakAttackDelayTimer, now, 1)
		&& Started(house->SpeakPowerDelayTimer, now, 1) && Started(house->SpeakMoneyDelayTimer, now, 1)
		&& Started(house->SpeakMaxedDelayTimer, now, 1));
	Check(name, "the factory-plant multipliers 1.0f", house->CostInfantryMult == 1.0f && house->CostUnitsMult == 1.0f
		&& house->CostAircraftMult == 1.0f && house->CostBuildingsMult == 1.0f && house->CostDefensesMult == 1.0f);
	Check(name, "nobody hurt it (-1), no enemy, nothing in production", house->WhoLastHurtMe == -1
		&& house->LAEnemy == -1 && house->EnemyHouseIndex == -1 && house->ProducingBuildingTypeIndex == -1
		&& house->ProducingUnitTypeIndex == -1 && house->ProducingInfantryTypeIndex == -1
		&& house->ProducingAircraftTypeIndex == -1);
	Check(name, "the AI ratios 100, 75, 75, 75", house->RatioAITriggerTeam == 100 && house->RatioTeamAircraft == 75
		&& house->RatioTeamInfantry == 75 && house->RatioTeamBuildings == 75);
	Check(name, "the preferred target 1, the defensive cell's time -100", house->PreferredTargetType == 1
		&& house->PreferredDefensiveCellStartTime == -100);
	Check(name, "a white laser, no colour", house->LaserColor.R == 255 && house->LaserColor.G == 255
		&& house->LaserColor.B == 255 && house->Color.R == 0);
	Check(name, "power and radar to be checked", house->RecheckPower && house->RecheckRadar && !house->SpySatActive);
	Check(name, "the predictions 0.33f, the two doubles 1.0", house->PredictionEnemyArmor == 0.33f
		&& house->PredictionEnemyAir == 0.33f && house->PredictionEnemyInfantry == 0.33f
		&& house->unused_16088 == 1.0 && house->unused_16090 == 1.0);
	Check(name, "UINameString's first 32 bytes zero", [&] {
		for (int i = 0; i < 32; ++i) {
			if (house->UINameString[i] != 0) {
				return false;
			}
		}
		return true;
	}());
	Check(name, "the trackers sized 3, 4, 5, 6 (twice), 6, 19", house->BuiltAircraftTypes.UnitCount == 3
		&& house->BuiltInfantryTypes.UnitCount == 4 && house->BuiltUnitTypes.UnitCount == 5
		&& house->BuiltBuildingTypes.UnitCount == 6 && house->KilledAircraftTypes.UnitCount == 3
		&& house->KilledInfantryTypes.UnitCount == 4 && house->KilledUnitTypes.UnitCount == 5
		&& house->KilledBuildingTypes.UnitCount == 6 && house->CapturedBuildings.UnitCount == 6
		&& house->CollectedCrates.UnitCount == 19);
	Check(name, "in the five notification lists", InFiveLists(house));
	// The connection point.
	auto * const point = static_cast<ConnectionPointClass *>(house->unknown_1607C);
	Check(name, "a connection point, listed", point != nullptr && house->WaypointPath.Count == 1
		&& house->WaypointPath.Items[0] == house->unknown_1607C);
	if (point != nullptr) {
		Check(name, "the point: one reference, the house's interface, no sinks", point->RefCount == 1
			&& Platform_SameId(point->InterfaceId, EventsId) && point->Container == house && point->Sinks.Count == 0);
	}
}

void TestConstructor(ScenarioClass & scenario)
{
	RulesClass::Instance->AttackDelay = 0.7;
	RulesClass::Instance->DamageDelay = 1.3;
	Unsorted::CurrentFrame = 345;
	scenario.Difficulty2 = 2;
	scenario.UniqueID = 1000;
	for (int i = 0; i < 3; ++i) {
		AircraftTypeClass::Array.AddItem(nullptr);
	}
	for (int i = 0; i < 4; ++i) {
		InfantryTypeClass::Array.AddItem(nullptr);
	}
	for (int i = 0; i < 5; ++i) {
		UnitTypeClass::Array.AddItem(nullptr);
	}
	for (int i = 0; i < 6; ++i) {
		BuildingTypeClass::Array.AddItem(nullptr);
	}
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	HouseClass::ArrayCapacity = 0;
	HouseClass::ArrayAllocated = false;
	Randomizer oracle = scenario.Random;
	int const objects = LocomotionClass::LocomotorCount;

	// Without a type.
	int const drawA = oracle.RandomRanged(450, 1800);
	HouseClass * const a = new HouseClass(nullptr);
	CheckCommon("no type", a, 345);
	Check("no type", "the first: index 0, an array of its own grown by 10", a->ArrayIndex == 0
		&& HouseClass::ArrayCount == 1 && HouseClass::ArrayItems[0] == a && HouseClass::ArrayCapacity == 10
		&& HouseClass::ArrayAllocated);
	Check("no type", "its own alt-ally bit", a->AltAllies == 1u);
	Check("no type", "no type, no side (-1), no threat node, colour scheme 0", a->Type == nullptr
		&& a->SideIndex == -1 && !a->HasThreatNode && a->ColorSchemeIndex == 0);
	Check("no type", "no names", a->PlainName[0] == 0 && a->UIName[0] == 0);
	Check("no type", "no superweapons (no types), no nodes", a->Supers.Count == 0 && a->AngerNodes.Count == 0
		&& a->ScoutNodes.Count == 0);
	Check("no type", "the attack delay: (7d - 1) / 10, the clock word 0", Started(a->AttackTimer, 345, (7 * drawA - 1) / 10)
		&& a->InitialAttackDelay == (7 * drawA - 1) / 10 && a->AttackTimer.Clock == 0);
	Check("no type", "an id", a->UniqueID == 1001);
	Check("no type", "the point counted", LocomotionClass::LocomotorCount == objects + 1);

	// With a type, two superweapon types, one house before it.
	SuperWeaponTypeClass * const weapons[2] = {reinterpret_cast<SuperWeaponTypeClass *>(0x5001),
		reinterpret_cast<SuperWeaponTypeClass *>(0x5002)};
	SuperWeaponTypeClass::Array.AddItem(weapons[0]);
	SuperWeaponTypeClass::Array.AddItem(weapons[1]);
	HouseTypeClass russians("Russians");
	static WideChar const soviet[] = u"Soviet Union";
	russians.UIName = soviet;
	russians.ColorSchemeIndex = 7;
	russians.SideIndex = 1;
	Unsorted::CurrentFrame = 400;
	int const supers = SuperClass::Array.Count;
	int const drawB = oracle.RandomRanged(450, 1800);
	int const id = scenario.UniqueID; // the types took ids of their own
	HouseClass * const b = new HouseClass(&russians);
	CheckCommon("a type", b, 400);
	Check("a type", "the second: index 1", b->ArrayIndex == 1 && HouseClass::ArrayCount == 2
		&& HouseClass::ArrayItems[1] == b && b->AltAllies == 2u);
	Check("a type", "the type's side, colour scheme and threat node", b->Type == &russians && b->SideIndex == 1
		&& b->ColorSchemeIndex == 7 && b->HasThreatNode);
	Check("a type", "the names", std::strcmp(b->PlainName, "Russians") == 0 && Text(b->UIName, "Soviet Union"));
	Check("a type", "an anger node of 0 each way", b->AngerNodes.Count == 1 && b->AngerNodes.Items[0].House == a
		&& b->AngerNodes.Items[0].AngerLevel == 0 && a->AngerNodes.Count == 1 && a->AngerNodes.Items[0].House == b
		&& a->AngerNodes.Items[0].AngerLevel == 0);
	Check("a type", "a scout node, not preferred, each way", b->ScoutNodes.Count == 1
		&& b->ScoutNodes.Items[0].House == a && !b->ScoutNodes.Items[0].IsPreferred && a->ScoutNodes.Count == 1
		&& a->ScoutNodes.Items[0].House == b && !a->ScoutNodes.Items[0].IsPreferred);
	Check("a type", "one superweapon per type, its own", b->Supers.Count == 2 && b->Supers.Items[0] != nullptr
		&& b->Supers.Items[0]->Type == weapons[0] && b->Supers.Items[0]->Owner == b
		&& b->Supers.Items[1]->Type == weapons[1] && SuperClass::Array.Count == supers + 2);
	Check("a type", "the ids: the house's before its weapons'", b->UniqueID == id + 1
		&& b->Supers.Items[0]->UniqueID == id + 2 && b->Supers.Items[1]->UniqueID == id + 3);
	// "ians": the name buffer's bytes 4..7.
	Check("a type", "the attack delay, the clock word from the ID", Started(b->AttackTimer, 400, (7 * drawB - 1) / 10)
		&& b->InitialAttackDelay == (7 * drawB - 1) / 10 && b->AttackTimer.Clock == 0x736E6169);

	// A side past 2, a UIName of 25 characters (cut at 20 with the fixes,
	// HouseUINameUnbounded; the executable copies on into ColorSchemeIndex,
	// so the default build is given 20).
	HouseTypeClass confederation("Confederation");
	static WideChar const longName[] = u"ABCDEFGHIJKLMNOPQRSTUVWXY";
	static WideChar const fitting[] = u"ABCDEFGHIJKLMNOPQRST";
	confederation.UIName = Fixes::Enabled ? longName : fitting;
	confederation.ColorSchemeIndex = 3;
	confederation.SideIndex = 5;
	SuperWeaponTypeClass::Array.Count = 0;
	int const drawC = oracle.RandomRanged(450, 1800);
	HouseClass * const c = new HouseClass(&confederation);
	Check("long name", "the third: index 2, nodes with both", c->ArrayIndex == 2 && HouseClass::ArrayCount == 3
		&& c->AltAllies == 4u && c->AngerNodes.Count == 2 && c->AngerNodes.Items[0].House == a
		&& c->AngerNodes.Items[1].House == b && a->AngerNodes.Count == 2 && b->AngerNodes.Count == 2
		&& b->AngerNodes.Items[1].House == c && c->ScoutNodes.Count == 2);
	Check("long name", "side 5: no side (-1)", c->SideIndex == -1 && c->HasThreatNode);
	Check("long name", "UIName cut at 20 characters, the colour scheme kept",
		Text(c->UIName, "ABCDEFGHIJKLMNOPQRST") && c->ColorSchemeIndex == 3);
	Check("long name", "the clock word: \"eder\"", c->AttackTimer.Clock == 0x72656465
		&& c->AttackTimer.TimeLeft == (7 * drawC - 1) / 10);

	// A lent array that is full: the house is left out of it.
	HouseClass ** const own = HouseClass::ArrayItems;
	int const ownCapacity = HouseClass::ArrayCapacity;
	HouseClass * lent[3] = {a, b, c};
	HouseClass::ArrayItems = lent;
	HouseClass::ArrayCapacity = 3;
	HouseClass::ArrayAllocated = false;
	HouseClass * const d = new HouseClass(nullptr);
	Check("lent array", "full: left out, the index all the same", d->ArrayIndex == 3 && HouseClass::ArrayCount == 3
		&& HouseClass::ArrayItems == lent && d->AltAllies == 8u);
	Check("lent array", "listed for notifications all the same", InFiveLists(d));
	HouseClass::ArrayItems = own;
	HouseClass::ArrayCapacity = ownCapacity;
	HouseClass::ArrayAllocated = true;
	Check("all four", "four points counted", LocomotionClass::LocomotorCount == objects + 4);

	// The destructor lets go of each house's point (released until it goes).
	AircraftTypeClass::Array.Count = 0;
	InfantryTypeClass::Array.Count = 0;
	UnitTypeClass::Array.Count = 0;
	BuildingTypeClass::Array.Count = 0;
	UnlistSupers(b);
	delete d;
	delete c;
	delete b;
	delete a;
	Check("all four", "gone: the array empty, the points gone", HouseClass::ArrayCount == 0
		&& LocomotionClass::LocomotorCount == objects);
	Check("all four", "out of the notification lists", !Holds(PointerExpiredNotification::NotifyInvalidObject, a)
		&& !Holds(PointerExpiredNotification::NotifyInvalidObject, d));
	delete[] HouseClass::ArrayItems;
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCapacity = 0;
	HouseClass::ArrayAllocated = false;
	SuperWeaponTypeClass::Array.Clear();
	Unsorted::CurrentFrame = 0;
}

// The class object's own part, as in w18u_classfactories_test.
template<class T>
void Own(char const * name, TClassFactory<T> * factory)
{
	using Factory = TClassFactory<T>;
	void * out = &out;
	Check(name, "QI: no buffer", factory->QueryInterface(LocomotionClass::IID_IUnknown, nullptr) == Pointer);
	Check(name, "QI: IUnknown", factory->QueryInterface(LocomotionClass::IID_IUnknown, &out) == Ok && out == factory
		&& factory->RefCount == 1);
	out = &out;
	Check(name, "QI: IClassFactory", factory->QueryInterface(Factory::IID_IClassFactory, &out) == Ok && out == factory
		&& factory->RefCount == 2);
	out = &out;
	Check(name, "QI: anything else", factory->QueryInterface(LocomotionClass::IID_IPersistStream, &out) == NoInterface
		&& out == nullptr && factory->RefCount == 2);
	Check(name, "AddRef", factory->AddRef() == 3 && factory->RefCount == 3);
	Check(name, "Release", factory->Release() == 2 && factory->RefCount == 2);
	Check(name, "LockServer: lock", factory->LockServer(1) == Ok && factory->RefCount == 3);
	Check(name, "LockServer: unlock", factory->LockServer(0) == Ok && factory->RefCount == 2);
}

template<class T>
void Finish(char const * name, TClassFactory<T> * factory)
{
	Check(name, "Release: one left", factory->Release() == 1);
	Check(name, "Release: the last (freed)", factory->Release() == 0);
}

template<class T>
void Refusals(char const * name, TClassFactory<T> * factory)
{
	void * out = &out;
	Check(name, "create: no buffer", factory->CreateInstance(nullptr, LocomotionClass::IID_IUnknown, nullptr)
		== InvalidArg);
	int outer = 0;
	Check(name, "create: no aggregation", factory->CreateInstance(&outer, LocomotionClass::IID_IUnknown, &out)
		== NoAggregation && out == nullptr);
}

void TestHouseFactory()
{
	auto * const factory = new TClassFactory<HouseClass>();
	Check("House", "ctor: no references", factory->RefCount == 0);
	Own("House", factory);
	Refusals("House", factory);
	int const objects = LocomotionClass::LocomotorCount;
	void * out = &out;
	Check("House", "create: made", factory->CreateInstance(nullptr, LocomotionClass::IID_IUnknown, &out) == Ok
		&& out != nullptr);
	auto * const house = static_cast<HouseClass *>(static_cast<AbstractClass *>(out));
	if (house != nullptr) {
		Check("House", "a typeless house, listed", house->Type == nullptr && HouseClass::ArrayCount == 1
			&& HouseClass::ArrayItems[0] == house && house->ArrayIndex == 0 && house->unknown_1607C != nullptr);
		delete house;
		Check("House", "gone again", HouseClass::ArrayCount == 0 && LocomotionClass::LocomotorCount == objects);
	}
	out = &out;
	Check("House", "create: an interface it lacks (deleted again)",
		factory->CreateInstance(nullptr, TClassFactory<HouseClass>::IID_IClassFactory, &out) == NoInterface
		&& out == nullptr && HouseClass::ArrayCount == 0 && LocomotionClass::LocomotorCount == objects);
	Finish("House", factory);
	delete[] HouseClass::ArrayItems;
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCapacity = 0;
	HouseClass::ArrayAllocated = false;
}

void TestLightSourceFactory()
{
	auto * const factory = new TClassFactory<LightSourceClass>();
	Check("LightSource", "ctor: no references", factory->RefCount == 0);
	Own("LightSource", factory);
	Refusals("LightSource", factory);
	int const before = LightSourceClass::Array.Count;
	void * out = &out;
	Check("LightSource", "create: made", factory->CreateInstance(nullptr, LocomotionClass::IID_IUnknown, &out) == Ok
		&& out != nullptr);
	auto * const light = static_cast<LightSourceClass *>(static_cast<AbstractClass *>(out));
	if (light != nullptr) {
		Check("LightSource", "listed, switched off, no intensity", LightSourceClass::Array.Count == before + 1
			&& LightSourceClass::Array.Items[before] == light && !light->Activated && light->LightIntensity == 0);
		delete light;
		Check("LightSource", "gone again", LightSourceClass::Array.Count == before);
	}
	out = &out;
	Check("LightSource", "create: an interface it lacks (deleted again)",
		factory->CreateInstance(nullptr, TClassFactory<LightSourceClass>::IID_IClassFactory, &out) == NoInterface
		&& out == nullptr && LightSourceClass::Array.Count == before);
	Finish("LightSource", factory);
}

} // namespace

int main()
{
	RulesToTheEnd();
	ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	TestConstructor(scenario);
	TestHouseFactory();
	TestLightSourceFactory();
	ScenarioClass::Instance = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w19a_housefactory: all passed\n");
	return 0;
}
