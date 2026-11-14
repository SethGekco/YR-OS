// VERIFIES 0x6EC5A0
// VERIFIES 0x726790
// VERIFIES 0x71F820
// VERIFIES 0x6E3E50
// VERIFIES 0x6B7DE0
// VERIFIES 0x71CF50
// The checksum slots of TeamClass, TriggerClass, TEventClass, TActionClass,
// SpawnManagerClass and TerrainClass. Each is compared with an engine fed
// the same values by hand, in the order the pseudocode feeds them; the
// timer values are worked out by hand (frames left at frame 1000).
#include "fakes.h"
#include "w12a_typerules.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "runtime/crc.h"
#include "spawn/spawnmanagerclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "rules/rulesclass.h"

#include <cstdio>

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

template<class T>
unsigned Sum(T const & object)
{
	CRCEngine crc;
	object.ComputeCRC(crc);
	return crc();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 1000;

	// 0x6EC5A0.
	{
		static TeamTypeClass type;
		static HouseClass owner;
		static TagClass tag;
		FakeFoot closest(AbstractType::Infantry);
		FakeFoot first(AbstractType::Unit);
		TeamClass team;
		team.UniqueID = 0x606;
		type.UniqueID = 0x101;
		owner.UniqueID = 0x202;
		closest.UniqueID = 0x303;
		first.UniqueID = 0x404;
		tag.UniqueID = 0x505;
		team.Type = &type;
		team.Owner = &owner;
		team.ClosestMember = &closest;
		team.TotalObjects = 7;
		team.TotalThreatValue = 1234;
		team.FirstUnit = &first;
		team.GuardAreaTimer.StartTime = 990;  // 10 of 25 frames gone: 15 left
		team.GuardAreaTimer.TimeLeft = 25;
		team.SuspendTimer.StartTime = -1;     // stopped: the stored 40
		team.SuspendTimer.TimeLeft = 40;
		team.Tag = &tag;
		team.IsForcedActive = true;
		team.IsHasBeen = false;
		team.IsFullStrength = true;
		team.IsUnderStrength = true;
		team.IsReforming = false;
		team.IsLagging = true;
		team.NeedsToDisappear = false;
		team.JustDisappeared = false;
		team.IsMoving = true;
		team.StepCompleted = false;
		team.IsLeavingMap = true;
		team.IsSuspended = false;
		int const counts[6] = {1, 2, 3, 4, 5, 6};
		for (int i = 0; i < 6; ++i) {
			team.CountObjects[i] = counts[i];
		}

		CRCEngine model;
		team.AbstractClass::ComputeCRC(model);
		model(0x101);
		model(0x202);
		model(0x303);
		model(7);
		model(1234);
		model(0x404);
		model(15);
		model(40);
		model(0x505);
		model(true);
		model(false);
		model(true);
		model(true);
		model(false);
		model(true);
		model(false);
		model(false);
		model(true);
		model(false);
		model(true);
		model(false);
		model(counts, 0x18);
		unsigned const full = model();
		Check("TeamClass checksum", Sum(team) == full);

		// What is not part of it.
		team.IsTransient = true;
		team.NeedsReGrouping = true;
		team.GuardSlowerIsNotUnderStrength = true;
		team.TargetNotAssigned = true;
		team.AchievedGreatSuccess = true;
		team.CreationFrame = 55;
		team.unknown_44 = 9;
		Check("TeamClass: the flags outside +0x77..+0x83 and +0x81 do not count", Sum(team) == full);

		// Each of the twelve flags counts.
		bool * const flags[12] = {&team.IsForcedActive, &team.IsHasBeen, &team.IsFullStrength, &team.IsUnderStrength,
			&team.IsReforming, &team.IsLagging, &team.NeedsToDisappear, &team.JustDisappeared, &team.IsMoving,
			&team.StepCompleted, &team.IsLeavingMap, &team.IsSuspended};
		bool allCount = true;
		for (bool * flag : flags) {
			*flag = !*flag;
			allCount = allCount && Sum(team) != full;
			*flag = !*flag;
		}
		Check("TeamClass: each of the twelve flags counts", allCount && Sum(team) == full);

		// A timer that has run out counts as nothing left; no closest
		// member, first member or tag: their ids are left out.
		team.GuardAreaTimer.StartTime = 900;
		team.ClosestMember = nullptr;
		team.FirstUnit = nullptr;
		team.Tag = nullptr;
		CRCEngine bare;
		team.AbstractClass::ComputeCRC(bare);
		bare(0x101);
		bare(0x202);
		bare(7);
		bare(1234);
		bare(0);
		bare(40);
		bare(true);
		bare(false);
		bare(true);
		bare(true);
		bare(false);
		bare(true);
		bare(false);
		bare(false);
		bare(true);
		bare(false);
		bare(true);
		bare(false);
		bare(counts, 0x18);
		Check("TeamClass checksum without the optional ids", Sum(team) == bare());

		// The frame exactly at the end: elapsed 25 is not below 25.
		team.GuardAreaTimer.StartTime = 975;
		Check("TeamClass: a timer on its last frame has nothing left", Sum(team) == bare());
		team.GuardAreaTimer.StartTime = 976;  // 24 gone: 1 left
		Check("TeamClass: one frame left counts", Sum(team) != bare());
		// A transient team deletes its type when it goes; this one's is
		// a static.
		team.IsTransient = false;
	}

	// 0x726790.
	{
		static TriggerTypeClass type;
		static TriggerClass trigger;
		static TriggerClass next;
		trigger.UniqueID = 0x11;
		type.UniqueID = 0x22;
		next.UniqueID = 0x33;
		trigger.Type = &type;
		trigger.NextTrigger = &next;
		trigger.Destroyed = true;
		trigger.Enabled = false;
		trigger.Timer.StartTime = 995;  // 5 of 30 gone: 25 left
		trigger.Timer.TimeLeft = 30;
		trigger.OccuredEvents = 0x80000005u;

		CRCEngine model;
		trigger.AbstractClass::ComputeCRC(model);
		model(0x22);
		model(0x33);
		model(true);
		model(false);
		model(25);
		model(static_cast<int>(0x80000005u));
		unsigned const full = model();
		Check("TriggerClass checksum", Sum(trigger) == full);

		static HouseClass house;
		trigger.House = &house;
		Check("TriggerClass: the house does not count", Sum(trigger) == full);
		trigger.House = nullptr;

		trigger.NextTrigger = nullptr;
		trigger.Timer.StartTime = -1;
		trigger.Enabled = true;
		CRCEngine last;
		trigger.AbstractClass::ComputeCRC(last);
		last(0x22);
		last(true);
		last(true);
		last(30);
		last(static_cast<int>(0x80000005u));
		Check("TriggerClass checksum, last of its chain, timer stopped", Sum(trigger) == last());
	}

	// 0x71F820. The events and actions are static: their constructors
	// register them and the destructors are not converted.
	{
		static TEventClass event;
		static TEventClass nextEvent;
		static TeamTypeClass teamType;
		event.UniqueID = 0x41;
		nextEvent.UniqueID = 0x42;
		teamType.UniqueID = 0x43;
		event.NextEvent = &nextEvent;
		event.EventKind = TEventClass::RandomDelay;
		event.TeamType = &teamType;
		event.Value = 600;

		CRCEngine model;
		event.AbstractClass::ComputeCRC(model);
		model(0x42);
		model(0x33);
		model(0x43);
		model(600);
		unsigned const full = model();
		Check("TEventClass checksum", Sum(event) == full);
		event.String[0] = 'x';
		Check("TEventClass: the string does not count", Sum(event) == full);
		event.String[0] = '\0';

		event.NextEvent = nullptr;
		event.TeamType = nullptr;
		CRCEngine bare;
		event.AbstractClass::ComputeCRC(bare);
		bare(0x33);
		bare(600);
		Check("TEventClass checksum without the optional ids", Sum(event) == bare());
	}

	// 0x6E3E50.
	{
		static TActionClass action;
		static TActionClass nextAction;
		static TeamTypeClass teamType;
		static TagTypeClass tagType;
		static TriggerTypeClass triggerType;
		action.UniqueID = 0x51;
		nextAction.UniqueID = 0x52;
		teamType.UniqueID = 0x53;
		tagType.UniqueID = 0x54;
		triggerType.UniqueID = 0x55;
		action.NextAction = &nextAction;
		action.ActionKind = 0x0F;
		action.TeamType = &teamType;
		action.TagType = &tagType;
		action.TriggerType = &triggerType;
		action.Value = -3;

		CRCEngine model;
		action.AbstractClass::ComputeCRC(model);
		model(0x52);
		model(0x0F);
		model(0x53);
		model(0x54);
		model(0x55);
		model(-3);
		unsigned const full = model();
		Check("TActionClass checksum", Sum(action) == full);
		action.Param3 = 1;
		action.Waypoint = 2;
		action.Value2 = 3;
		Check("TActionClass: the other arguments do not count", Sum(action) == full);

		action.NextAction = nullptr;
		action.TagType = nullptr;
		CRCEngine partial;
		action.AbstractClass::ComputeCRC(partial);
		partial(0x0F);
		partial(0x53);
		partial(0x55);
		partial(-3);
		Check("TActionClass checksum without a next action and a tag type", Sum(action) == partial());

		action.TeamType = nullptr;
		action.TriggerType = nullptr;
		CRCEngine bare;
		action.AbstractClass::ComputeCRC(bare);
		bare(0x0F);
		bare(-3);
		Check("TActionClass checksum without any id", Sum(action) == bare());
	}

	// 0x6B7DE0.
	{
		static SpawnManagerClass manager{};
		static AircraftTypeClass spawnType;
		FakeTechno carrier(AbstractType::Unit);
		FakeTechno queued(AbstractType::Building);
		FakeTechno current(AbstractType::Infantry);
		manager.UniqueID = 0x61;
		spawnType.UniqueID = 0x62;
		carrier.UniqueID = 0x63;
		queued.UniqueID = 0x64;
		current.UniqueID = 0x65;
		manager.Status = 3;
		manager.NewTarget = &queued;
		manager.Target = &current;
		manager.SpawnTimer.StartTime = 990;  // 10 of 100 gone: 90 left
		manager.SpawnTimer.TimeLeft = 100;
		manager.UpdateTimer.StartTime = -1;  // stopped: the stored 7
		manager.UpdateTimer.TimeLeft = 7;
		manager.SpawnedNodes.Count = 4;      // the nodes themselves are not read
		manager.SpawnCount = 5;
		manager.SpawnType = &spawnType;
		manager.Owner = &carrier;

		CRCEngine model;
		manager.AbstractClass::ComputeCRC(model);
		model(3);
		model(0x64);
		model(0x65);
		model(90);
		model(7);
		model(4);
		model(5);
		model(0x62);
		model(0x63);
		Check("SpawnManagerClass checksum", Sum(manager) == model());

		manager.NewTarget = nullptr;
		manager.Target = nullptr;
		manager.SpawnType = nullptr;
		manager.Owner = nullptr;
		manager.SpawnTimer.StartTime = 800;  // run out
		manager.UpdateTimer.StartTime = 999; // 1 of 7 gone: 6 left
		CRCEngine bare;
		manager.AbstractClass::ComputeCRC(bare);
		bare(3);
		bare(0);
		bare(6);
		bare(4);
		bare(5);
		Check("SpawnManagerClass checksum without the optional ids", Sum(manager) == bare());
		manager.SpawnedNodes.Count = 0;
	}

	// 0x71CF50.
	{
		static TerrainTypeClass type;
		FakeTerrain tree;
		tree.UniqueID = 0x71;
		type.UniqueID = 0x72;
		tree.Type = &type;
		tree.Health = 50;
		tree.IsBurning = true;
		tree.IsCrumbling = false;
		tree.unknown_rect_D0 = RectangleStruct(11, 22, 33, 44);

		CRCEngine model;
		tree.ObjectClass::ComputeCRC(model);
		model(static_cast<int>(AbstractType::TerrainType));
		model(0x72);
		model(true);
		model(false);
		model(11);
		model(22);
		unsigned const full = model();
		Check("TerrainClass checksum", Sum(tree) == full);

		tree.unknown_rect_D0.Width = 1;
		tree.unknown_rect_D0.Height = 2;
		Check("TerrainClass: the rectangle's size does not count", Sum(tree) == full);
		tree.unknown_rect_D0.Y = 23;
		Check("TerrainClass: its position does", Sum(tree) != full);
		tree.unknown_rect_D0.Y = 22;
		tree.IsCrumbling = true;
		tree.IsBurning = false;
		CRCEngine swapped;
		tree.ObjectClass::ComputeCRC(swapped);
		swapped(static_cast<int>(AbstractType::TerrainType));
		swapped(0x72);
		swapped(false);
		swapped(true);
		swapped(11);
		swapped(22);
		Check("TerrainClass checksum, crumbling", Sum(tree) == swapped() && swapped() != full);
	}

	Unsorted::CurrentFrame = savedFrame;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
