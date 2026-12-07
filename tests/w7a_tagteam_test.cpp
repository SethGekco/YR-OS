// VERIFIES 0x6E4F60 (TagClass::~TagClass)
// VERIFIES 0x6E58B0 (TagClass::~TagClass, the deleting form)
// VERIFIES 0x6E5570 (TagClass::DeleteAll)
// VERIFIES 0x6E2A50 (TActionClass::DeleteTag)
// VERIFIES 0x6E8DE0 (TeamClass::~TeamClass)
// VERIFIES 0x6F0450 (TeamClass::~TeamClass, the deleting form)
// VERIFIES 0x6F0A70 (TeamTypeClass::DestroyAllInstances)
// Expected values by hand, from the pseudocode. The walk indices: the tag
// has left its list before its position is asked, so the position is -1
// and the index steps back by one wherever the tag stood (2 -> 1, 5 -> 4,
// 0 -> -1), except that -1 over an empty list becomes 0. The AI trigger
// weights: 50 + 10 = 60 for a success, 50 - 7 = 43 for a failure, no
// track-record term at a first registration.
#include "fakes.h"

#include "abstract/abstractclass.h"
#include "aitrigger/aitriggertypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "layer/logicclass.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "techno/technoclass.h"
#include "trigger/destroyedobjects.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"

#include <cstdint>
#include <cstdio>
#include <initializer_list>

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

// Deleted objects are only ever compared as numbers.
std::uintptr_t Addr(void const * object)
{
	return reinterpret_cast<std::uintptr_t>(object);
}

template<class T>
bool Holds(DynamicVectorClass<T *> const & list, std::uintptr_t address)
{
	for (int i = 0; i < list.Count; ++i) {
		if (Addr(list.Items[i]) == address) {
			return true;
		}
	}
	return false;
}

// Someone registered in one of the twelve lists: records what it is told.
class Listener : public AbstractClass
{
public:
	explicit Listener(PointerExpiredNotification & list) : List(list.Array) { List.AddItem(this); }
	~Listener() override
	{
		int const index = List.FindItemIndex(this);
		if (index != -1) {
			List.RemoveItem(index);
		}
	}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		++Heard;
		Address = Addr(object);
		AllRemoved = AllRemoved && removed;
	}
	void Reset()
	{
		Heard = 0;
		Address = 0;
		AllRemoved = true;
	}
	DynamicVectorClass<AbstractClass *> & List;
	int Heard = 0;
	std::uintptr_t Address = 0;  // the last one
	bool AllRemoved = true;
};

struct Ears
{
	Listener Object{PointerExpiredNotification::NotifyInvalidObject};
	Listener Type{PointerExpiredNotification::NotifyInvalidType};
	Listener Tag{PointerExpiredNotification::NotifyInvalidTag};
	Listener Unnamed{PointerExpiredNotification::NotifyInvalid_A8E360};
	Listener ActionOrEvent{PointerExpiredNotification::NotifyInvalidActionOrEvent};
	Listener Trigger{PointerExpiredNotification::NotifyInvalidTrigger};
	Listener House{PointerExpiredNotification::NotifyInvalidHouse};
	Listener Neuron{PointerExpiredNotification::NotifyInvalidNeuron};
	Listener Anim{PointerExpiredNotification::NotifyInvalidAnim};
	Listener Factory{PointerExpiredNotification::NotifyInvalidFactory};
	Listener Team{PointerExpiredNotification::NotifyInvalidTeam};
	Listener Waypoint{PointerExpiredNotification::NotifyInvalidWaypoint};
	Listener * All[12] = {&Object, &Type, &Tag, &Unnamed, &ActionOrEvent, &Trigger, &House, &Neuron, &Anim,
		&Factory, &Team, &Waypoint};

	// Exactly `who` heard, `times` times, always as removed, and nobody
	// else heard anything. Everyone forgets afterwards.
	bool Heard(Listener * who, int times)
	{
		bool ok = true;
		for (Listener * ear : All) {
			ok = ok && (ear == who ? ear->Heard == times && ear->AllRemoved : ear->Heard == 0);
			ear->Reset();
		}
		return ok;
	}
	// The same, and the last (or only) one it heard about was `address`.
	bool Only(Listener * who, std::uintptr_t address, int times)
	{
		bool const last = who->Address == address;
		return Heard(who, times) && last;
	}
	bool Silent() { return Heard(nullptr, 0); }
};

// A foot object that says so (the FootClass constructor is not converted).
class Rider : public FakeFoot
{
public:
	Rider() : FakeFoot(AbstractType::Infantry)
	{
		AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Foot);
	}
};

// The types and houses of the tests. One static instance: events, actions
// and trigger types never leave the lists they register in, and the
// triggers a tag makes outlive it, naming their types.
struct World
{
	// A tag type of two plain triggers.
	TriggerTypeClass PlainA;
	TriggerTypeClass PlainB;
	TagTypeClass Plain;
	TagTypeClass Other;  // no triggers at all
	// Event 0x0D attaches to the logic walk (flag 0x10).
	TEventClass Timed;
	TriggerTypeClass LogicTrigger;
	TagTypeClass Logic;
	// Event 0x18 attaches to objects and the map walk (flags 1 | 4).
	TEventClass Mapped;
	TriggerTypeClass MapTrigger;
	TagTypeClass Map;
	// An allow-win action under a trigger of a country.
	TActionClass Allow;
	TriggerTypeClass WinTrigger;
	TriggerTypeClass Houseless;
	TagTypeClass Win;
	HouseTypeClass Country;
	HouseTypeClass OtherCountry;
	HouseTypeClass Stranger;  // no house is of it
	HouseClass First;
	HouseClass Winner;
	HouseClass * Houses[2] = {&First, &Winner};
	// Tags that only fill the walk lists (registered nowhere).
	TagClass FillerA;
	TagClass FillerB;
	TActionClass Deleter;
	// Teams.
	TeamTypeClass TeamType;
	TeamTypeClass OtherTeamType;
	TagTypeClass TeamTag;
	HouseClass Owner;

	World()
	{
		Plain.FirstTrigger = &PlainA;
		PlainA.NextTrigger = &PlainB;
		Timed.EventKind = 0x0D;
		Timed.Value = 2;
		LogicTrigger.FirstEvent = &Timed;
		Logic.FirstTrigger = &LogicTrigger;
		Mapped.EventKind = 0x18;
		MapTrigger.FirstEvent = &Mapped;
		Map.FirstTrigger = &MapTrigger;
		Allow.ActionKind = TActionClass::AllowWin;
		WinTrigger.FirstAction = &Allow;
		WinTrigger.House = &Country;
		Win.FirstTrigger = &WinTrigger;
		Country.ArrayIndex = 7;
		OtherCountry.ArrayIndex = 3;
		Stranger.ArrayIndex = 9;
		First.Type = &OtherCountry;
		Winner.Type = &Country;
		// No waypoint: the team constructor asks no scenario for a cell.
		TeamType.Waypoint = -1;
		OtherTeamType.Waypoint = -1;
	}

	// The type destructors (wave 12t) delete their chains: the members
	// are unlinked first.
	~World()
	{
		Plain.FirstTrigger = nullptr;
		Logic.FirstTrigger = nullptr;
		Map.FirstTrigger = nullptr;
		Win.FirstTrigger = nullptr;
		LogicTrigger.FirstEvent = nullptr;
		MapTrigger.FirstEvent = nullptr;
		WinTrigger.FirstAction = nullptr;
	}
};

// What the tests change, put back at the end of each.
struct Saved
{
	bool OldActive = Game::IsActive;
	bool OldStarted = Game::ScenarioStarted;
	int OldFrame = Unsorted::CurrentFrame;
	int OldLogicIndex = LogicClass::LogicTagIndex;
	int OldMapIndex = MapClass::MapTagIndex;
	HouseClass ** OldHouses = HouseClass::ArrayItems;
	int OldHouseCount = HouseClass::ArrayCount;
	int OldDestroyed = DestroyedObjects.Count;
	int OldLogicTags = LogicClass::LogicTags.Count;
	int OldMapTags = MapClass::MapTags.Count;
	int OldAITriggers = AITriggerTypeClass::Array.Count;
	~Saved()
	{
		Game::IsActive = OldActive;
		Game::ScenarioStarted = OldStarted;
		Unsorted::CurrentFrame = OldFrame;
		LogicClass::LogicTagIndex = OldLogicIndex;
		MapClass::MapTagIndex = OldMapIndex;
		HouseClass::ArrayItems = OldHouses;
		HouseClass::ArrayCount = OldHouseCount;
		DestroyedObjects.Count = OldDestroyed;
		LogicClass::LogicTags.Count = OldLogicTags;
		MapClass::MapTags.Count = OldMapTags;
		AITriggerTypeClass::Array.Count = OldAITriggers;
	}
};

void TestTagDestructor(World & w)
{
	Saved saved;
	Ears ears;
	auto & logicTags = LogicClass::LogicTags;
	auto & mapTags = MapClass::MapTags;
	DynamicVectorClass<AbstractClass *> & types = PointerExpiredNotification::NotifyInvalidType.Array;
	DynamicVectorClass<AbstractClass *> & triggers = PointerExpiredNotification::NotifyInvalidTrigger.Array;
	int const destroyedBefore = DestroyedObjects.Count;
	Check("tags: nothing listed at the start", TagClass::Array.Count == 0 && logicTags.Count == 0
		&& mapTags.Count == 0);

	// Deletes a tag and forgets what its end queued and announced.
	auto kill = [&](TagClass * tag) {
		delete tag;
		DestroyedObjects.Count = destroyedBefore;
		ears.Silent();
	};

	// A game that is not active: the announcements, the lists, the
	// triggers; no walk index moves.
	Game::IsActive = false;
	Game::ScenarioStarted = true;
	LogicClass::LogicTagIndex = 5;
	MapClass::MapTagIndex = 6;
	{
		int const typesBefore = types.Count;
		int const triggersBefore = triggers.Count;
		TagClass * const tag = new TagClass(&w.Plain);
		std::uintptr_t const address = Addr(static_cast<AbstractClass *>(tag));
		// The tag and its two triggers are in both lists.
		Check("tag: made and listed", TagClass::Array.Count == 1 && types.Count == typesBefore + 3
			&& triggers.Count == triggersBefore + 3 && Holds(types, address) && Holds(triggers, address));
		TriggerClass * const head = tag->FirstTrigger;
		TriggerClass * const tail = head != nullptr ? head->NextTrigger : nullptr;
		// The tag's chain is its type's chain reversed.
		Check("tag: its chain", head != nullptr && tail != nullptr && head->Type == &w.PlainB
			&& tail->Type == &w.PlainA && tail->NextTrigger == nullptr);
		logicTags.AddItem(tag);
		mapTags.AddItem(tag);
		ears.Silent();
		delete tag;
		Check("tag: announced twice, as removed, to the tag list only", ears.Only(&ears.Tag, address, 2));
		Check("tag: out of its lists, the triggers stay", TagClass::Array.Count == 0
			&& types.Count == typesBefore + 2 && triggers.Count == triggersBefore + 2 && !Holds(types, address)
			&& !Holds(triggers, address));
		Check("tag: out of the walk lists", logicTags.Count == 0 && mapTags.Count == 0);
		Check("tag: an inactive game moves no index", LogicClass::LogicTagIndex == 5 && MapClass::MapTagIndex == 6);
		Check("tag: its triggers are queued in chain order", DestroyedObjects.Count == destroyedBefore + 2
			&& DestroyedObjects.Items[destroyedBefore] == head && DestroyedObjects.Items[destroyedBefore + 1] == tail);
		DestroyedObjects.Count = destroyedBefore;
	}

	// An active, started game: the walk indices.
	Game::IsActive = true;
	Game::ScenarioStarted = true;
	{
		TagClass * const tag = new TagClass(&w.Logic);
		logicTags.AddItem(&w.FillerA);
		logicTags.AddItem(tag);
		logicTags.AddItem(&w.FillerB);
		LogicClass::LogicTagIndex = 2;
		MapClass::MapTagIndex = 6;
		kill(tag);
		Check("walk: a logic tag steps the logic index back", LogicClass::LogicTagIndex == 1);
		Check("walk: and leaves the list", logicTags.Count == 2 && logicTags.Items[0] == &w.FillerA
			&& logicTags.Items[1] == &w.FillerB);
		Check("walk: the map index is not its business", MapClass::MapTagIndex == 6);
		logicTags.Count = 0;
	}
	{
		// The only tag, the index on it: -1 over an empty list becomes 0.
		TagClass * const tag = new TagClass(&w.Logic);
		logicTags.AddItem(tag);
		LogicClass::LogicTagIndex = 0;
		kill(tag);
		Check("walk: the last tag leaves index 0", LogicClass::LogicTagIndex == 0 && logicTags.Count == 0);
	}
	{
		// Others remain: the index goes to -1 and stays there.
		TagClass * const tag = new TagClass(&w.Logic);
		logicTags.AddItem(&w.FillerA);
		logicTags.AddItem(tag);
		LogicClass::LogicTagIndex = 0;
		kill(tag);
		Check("walk: index 0 becomes -1 over a list that is not empty", LogicClass::LogicTagIndex == -1
			&& logicTags.Count == 1);
		logicTags.Count = 0;
	}
	{
		// Quirk kept: a tag that was never in the list steps the index too.
		TagClass * const tag = new TagClass(&w.Logic);
		logicTags.AddItem(&w.FillerA);
		LogicClass::LogicTagIndex = 5;
		kill(tag);
		Check("walk: an unlisted logic tag steps the index", LogicClass::LogicTagIndex == 4 && logicTags.Count == 1);
		logicTags.Count = 0;
	}
	{
		TagClass * const tag = new TagClass(&w.Map);
		mapTags.AddItem(tag);
		mapTags.AddItem(&w.FillerA);
		MapClass::MapTagIndex = 3;
		LogicClass::LogicTagIndex = 7;
		kill(tag);
		Check("walk: a map tag steps the map index back", MapClass::MapTagIndex == 2 && mapTags.Count == 1
			&& mapTags.Items[0] == &w.FillerA);
		Check("walk: the logic index is not its business", LogicClass::LogicTagIndex == 7);
		mapTags.Count = 0;
	}
	{
		// Not started: nothing steps.
		Game::ScenarioStarted = false;
		LogicClass::LogicTagIndex = 5;
		MapClass::MapTagIndex = 6;
		kill(new TagClass(&w.Logic));
		kill(new TagClass(&w.Map));
		Check("walk: a scenario that has not started", LogicClass::LogicTagIndex == 5 && MapClass::MapTagIndex == 6);
		Game::ScenarioStarted = true;
		// A type without the flags, and no type at all.
		kill(new TagClass(&w.Plain));
		kill(new TagClass(nullptr));
		Check("walk: a plain tag and a typeless one", LogicClass::LogicTagIndex == 5 && MapClass::MapTagIndex == 6);
	}

	// The allow-win step: the house of the first trigger's country gets one
	// block less and a minute.
	HouseClass::ArrayItems = w.Houses;
	HouseClass::ArrayCount = 2;
	auto reset = [&](int blocks) {
		w.Winner.AllowWinBlocks = blocks;
		w.Winner.BorrowedTime.StartTime = 1;
		w.Winner.BorrowedTime.TimeLeft = 2;
		w.First.AllowWinBlocks = 4;
		w.First.BorrowedTime.StartTime = 1;
		w.First.BorrowedTime.TimeLeft = 2;
	};
	auto untouched = [&](HouseClass const & house, int blocks) {
		return house.AllowWinBlocks == blocks && house.BorrowedTime.StartTime == 1 && house.BorrowedTime.TimeLeft == 2;
	};
	reset(2);
	Unsorted::CurrentFrame = 900;
	kill(new TagClass(&w.Win));
	Check("allow win: one block less and sixty frames", w.Winner.AllowWinBlocks == 1
		&& w.Winner.BorrowedTime.StartTime == 900 && w.Winner.BorrowedTime.TimeLeft == 60);
	Check("allow win: the other house is left alone", untouched(w.First, 4));

	reset(0);
	Unsorted::CurrentFrame = 950;
	kill(new TagClass(&w.Win));
	Check("allow win: no block to take, the timer still starts", w.Winner.AllowWinBlocks == 0
		&& w.Winner.BorrowedTime.StartTime == 950 && w.Winner.BorrowedTime.TimeLeft == 60);

	// A country no house is of (the executable writes through the null
	// house it finds, a fault).
	reset(2);
	if constexpr (Fixes::Enabled) {
		w.WinTrigger.House = &w.Stranger;
		kill(new TagClass(&w.Win));
		Check("allow win: no house of that country (fix)", untouched(w.Winner, 2) && untouched(w.First, 4));
		w.WinTrigger.House = &w.Country;
	}

	Game::ScenarioStarted = false;
	kill(new TagClass(&w.Win));
	Check("allow win: not started", untouched(w.Winner, 2));
	Game::ScenarioStarted = true;
	Game::IsActive = false;
	kill(new TagClass(&w.Win));
	Check("allow win: not active", untouched(w.Winner, 2));
	Game::IsActive = true;

	// Quirk kept: only the first trigger of the tag's chain is asked for a
	// house, and that is the last one of the type's chain.
	w.WinTrigger.NextTrigger = &w.Houseless;
	kill(new TagClass(&w.Win));
	Check("allow win: the first chain trigger has no house", untouched(w.Winner, 2));
	w.WinTrigger.NextTrigger = nullptr;

	// A house but no allow-win action anywhere in the type.
	w.PlainB.House = &w.Country;
	kill(new TagClass(&w.Plain));
	Check("allow win: no such action", untouched(w.Winner, 2));
	w.PlainB.House = nullptr;

	Check("tags: nothing listed at the end", TagClass::Array.Count == 0 && logicTags.Count == 0
		&& mapTags.Count == 0);
}

void TestDeleteAll(World & w)
{
	Saved saved;
	Ears ears;
	int const destroyedBefore = DestroyedObjects.Count;

	TagClass::DeleteAll();
	Check("delete all: nothing to delete", TagClass::Array.Count == 0 && ears.Silent());

	new TagClass(nullptr);
	new TagClass(&w.Plain);
	new TagClass(nullptr);
	Check("delete all: three tags", TagClass::Array.Count == 3);
	TagClass::DeleteAll();
	Check("delete all: none left", TagClass::Array.Count == 0);
	// Two announcements each.
	Check("delete all: six announcements", ears.Heard(&ears.Tag, 6));
	Check("delete all: the typed tag's two triggers are queued", DestroyedObjects.Count == destroyedBefore + 2);
	DestroyedObjects.Count = destroyedBefore;

	// A null first entry ends the walk with the fixes (the executable never
	// returns: FIX TagDeleteAllNullEntry).
	if constexpr (Fixes::Enabled) {
		TagClass::Array.AddItem(nullptr);
		TagClass * const live = new TagClass(nullptr);
		TagClass::DeleteAll();
		Check("delete all: stops at a null first entry", TagClass::Array.Count == 2 && TagClass::Array.Items[0] == nullptr
			&& TagClass::Array.Items[1] == live && ears.Silent());
		TagClass::Array.RemoveItem(0);
		delete live;
		Check("delete all: cleaned up", TagClass::Array.Count == 0 && ears.Heard(&ears.Tag, 2));
	}
}

void TestDeleteTag(World & w)
{
	Saved saved;
	Ears ears;
	int const destroyedBefore = DestroyedObjects.Count;
	TActionClass & action = w.Deleter;
	CellStruct const cell{0, 0};

	new TagClass(&w.Plain);
	TagClass * const kept = new TagClass(&w.Other);
	new TagClass(&w.Plain);
	new TagClass(nullptr);

	// No tag type: nothing, not even the typeless tag.
	action.TagType = nullptr;
	Check("delete tag: without a type", action.DeleteTag(nullptr, nullptr, nullptr, cell)
		&& TagClass::Array.Count == 4 && ears.Silent());

	action.TagType = &w.Plain;
	Check("delete tag: always true", action.DeleteTag(nullptr, nullptr, nullptr, cell));
	Check("delete tag: both tags of the type are gone", TagClass::Array.Count == 2
		&& TagClass::Array.Items[0] == kept && TagClass::Array.Items[1] != nullptr
		&& TagClass::Array.Items[1]->Type == nullptr);
	Check("delete tag: four announcements", ears.Heard(&ears.Tag, 4));
	Check("delete tag: four triggers queued", DestroyedObjects.Count == destroyedBefore + 4);
	DestroyedObjects.Count = destroyedBefore;

	// Nothing of that type left.
	Check("delete tag: none left of the type", action.DeleteTag(nullptr, nullptr, nullptr, cell)
		&& TagClass::Array.Count == 2 && ears.Silent());

	action.TagType = &w.Other;
	Check("delete tag: the other type", action.DeleteTag(nullptr, nullptr, nullptr, cell)
		&& TagClass::Array.Count == 1 && ears.Heard(&ears.Tag, 2));
	TagClass::DeleteAll();
	Check("delete tag: cleaned up", TagClass::Array.Count == 0 && ears.Heard(&ears.Tag, 2));
	action.TagType = nullptr;
}

int typeDeaths = 0;

// A team type that says when it dies.
class CountedTeamType : public TeamTypeClass
{
public:
	CountedTeamType() { Waypoint = -1; }
	~CountedTeamType() override { ++typeDeaths; }
};

void TestTeamDestructor(World & w)
{
	Saved saved;
	TechnoArrayGuard technos;
	Ears ears;
	RulesClass & rules = *RulesClass::Instance;
	rules.AITriggerSuccessWeightDelta = 10.0;
	rules.AITriggerFailureWeightDelta = -7.0;
	rules.AITriggerTrackRecordCoefficient = 0.0;

	// Three AI triggers: of the team type, of no team type, of another.
	AITriggerTypeClass scored;
	AITriggerTypeClass orphan;
	AITriggerTypeClass foreign;
	scored.Team1 = &w.TeamType;
	foreign.Team1 = &w.OtherTeamType;
	int const aiBefore = AITriggerTypeClass::Array.Count;
	AITriggerTypeClass::Array.AddItem(&scored);
	AITriggerTypeClass::Array.AddItem(&orphan);
	AITriggerTypeClass::Array.AddItem(&foreign);
	auto reset = [&] {
		for (AITriggerTypeClass * each : {&scored, &orphan, &foreign}) {
			each->Weight_Current = 50.0;
			each->Weight_Minimum = 0.0;
			each->Weight_Maximum = 100.0;
			each->TimesExecuted = 0;
			each->TimesCompleted = 0;
		}
	};
	auto fresh = [](AITriggerTypeClass const & each) {
		return each.Weight_Current == 50.0 && each.TimesExecuted == 0 && each.TimesCompleted == 0;
	};

	DynamicVectorClass<AbstractClass *> & neurons = PointerExpiredNotification::NotifyInvalidNeuron.Array;
	DynamicVectorClass<AbstractClass *> & objects = PointerExpiredNotification::NotifyInvalidObject.Array;
	DynamicVectorClass<AbstractClass *> & types = PointerExpiredNotification::NotifyInvalidType.Array;
	DynamicVectorClass<AbstractClass *> & tags = PointerExpiredNotification::NotifyInvalidTag.Array;
	Rider member;
	int const neuronsBefore = neurons.Count;
	int const objectsBefore = objects.Count;
	int const typesBefore = types.Count;
	int const tagsBefore = tags.Count;
	int const destroyedBefore = DestroyedObjects.Count;
	auto unlisted = [&](std::uintptr_t address) {
		return TeamClass::Array.Count == 0 && neurons.Count == neuronsBefore && objects.Count == objectsBefore
			&& types.Count == typesBefore && tags.Count == tagsBefore && !Holds(neurons, address)
			&& !Holds(objects, address) && !Holds(types, address) && !Holds(tags, address);
	};
	Check("teams: nothing listed at the start", TeamClass::Array.Count == 0 && w.TeamType.cntInstances == 0);

	// An active game, a plain team with one member.
	Game::IsActive = true;
	{
		reset();
		TeamClass * const team = new TeamClass(&w.TeamType, &w.Owner, 0);
		std::uintptr_t const address = Addr(static_cast<AbstractClass *>(team));
		Check("team: made and listed", TeamClass::Array.Count == 1 && w.TeamType.cntInstances == 1
			&& neurons.Count == neuronsBefore + 1 && objects.Count == objectsBefore + 1
			&& types.Count == typesBefore + 1 && tags.Count == tagsBefore + 1 && Holds(neurons, address)
			&& Holds(objects, address) && Holds(types, address) && Holds(tags, address));
		member.Team = team;
		team->FirstUnit = &member;
		team->TotalObjects = 1;
		ears.Silent();
		delete team;
		Check("team: announced once, as removed, to the team list only", ears.Only(&ears.Team, address, 1));
		Check("team: its member is free", member.Team == nullptr && member.unknown_bool_6B8);
		Check("team: one instance less", w.TeamType.cntInstances == 0);
		Check("team: out of its five lists", unlisted(address));
		// 50 - 7, no penalty at a first registration.
		Check("team: a failure for its AI trigger", scored.Weight_Current == 43.0 && scored.TimesCompleted == 1
			&& scored.TimesExecuted == 0);
		Check("team: the other AI triggers are left alone", fresh(orphan) && fresh(foreign));
	}

	// A successful base defense team with a tag nobody else uses.
	w.TeamType.IsBaseDefense = true;
	w.TeamType.Tag = &w.TeamTag;
	{
		reset();
		w.Owner.BaseDefenseTeamCount = 4;
		TeamClass * const team = new TeamClass(&w.TeamType, &w.Owner, 0);
		std::uintptr_t const address = Addr(static_cast<AbstractClass *>(team));
		Check("base defense: counted by the house", w.Owner.BaseDefenseTeamCount == 5);
		TagClass * const tag = team->Tag;
		Check("base defense: a tag of the type's tag type", tag != nullptr && tag->Type == &w.TeamTag
			&& TagClass::Array.Count == 1);
		tag->InstanceCount = 0;
		team->AchievedGreatSuccess = true;
		ears.Silent();
		delete team;
		Check("base defense: one less for the house", w.Owner.BaseDefenseTeamCount == 4);
		// 50 + 10.
		Check("base defense: a success for its AI trigger", scored.Weight_Current == 60.0
			&& scored.TimesExecuted == 1 && scored.TimesCompleted == 1 && fresh(orphan) && fresh(foreign));
		// The tag is queued, not deleted.
		Check("base defense: the unused tag is destroyed", tag->Destroyed && TagClass::Array.Count == 1
			&& DestroyedObjects.Count == destroyedBefore + 1 && DestroyedObjects.Items[destroyedBefore] == tag);
		Check("base defense: announced and unlisted", ears.Only(&ears.Team, address, 1) && w.TeamType.cntInstances == 0);
		DestroyedObjects.Count = destroyedBefore;
		delete tag;
		Check("base defense: the tag's own end", ears.Heard(&ears.Tag, 2) && unlisted(address));
	}
	{
		// A tag something is still attached to stays as it is.
		reset();
		TeamClass * const team = new TeamClass(&w.TeamType, &w.Owner, 0);
		TagClass * const tag = team->Tag;
		tag->InstanceCount = 1;
		delete team;
		Check("base defense: a tag in use is left alone", !tag->Destroyed && DestroyedObjects.Count == destroyedBefore
			&& w.Owner.BaseDefenseTeamCount == 4);
		ears.Silent();
		delete tag;
		ears.Silent();
	}

	// A game that is not active: no member is freed, the type keeps its
	// count and the tag is not looked at; the rest happens all the same.
	Game::IsActive = false;
	{
		reset();
		TeamClass * const team = new TeamClass(&w.TeamType, &w.Owner, 0);
		std::uintptr_t const address = Addr(static_cast<AbstractClass *>(team));
		TagClass * const tag = team->Tag;
		tag->InstanceCount = 0;
		member.Team = team;
		member.unknown_bool_6B8 = false;
		team->FirstUnit = &member;
		team->TotalObjects = 1;
		Check("inactive: counted", w.Owner.BaseDefenseTeamCount == 5 && w.TeamType.cntInstances == 1);
		ears.Silent();
		delete team;
		// LiberateMember is not called (its flag stays down). The member
		// is on the team notification list (FootClass's constructor), so
		// the announcement still reaches FootClass::PointerExpired
		// (0x4D9960, converted in wave 16b), which lets go of the team.
		Check("inactive: the member is not freed", member.Team == nullptr && !member.unknown_bool_6B8);
		Check("inactive: the type keeps its count", w.TeamType.cntInstances == 1);
		Check("inactive: the tag is not looked at", !tag->Destroyed && DestroyedObjects.Count == destroyedBefore);
		Check("inactive: the house still counts down", w.Owner.BaseDefenseTeamCount == 4);
		Check("inactive: the AI trigger still scores", scored.Weight_Current == 43.0 && scored.TimesCompleted == 1);
		Check("inactive: announced and unlisted all the same", ears.Only(&ears.Team, address, 1));
		member.Team = nullptr;
		w.TeamType.cntInstances = 0;
		delete tag;
		ears.Silent();
		Check("inactive: unlisted", unlisted(address));
	}
	Game::IsActive = true;
	w.TeamType.IsBaseDefense = false;
	w.TeamType.Tag = nullptr;

	// Quirk kept: a team without a type scores on the AI trigger that has
	// no first team type. Nothing else of a typeless team is touched, and
	// "transient" has no type to delete.
	{
		reset();
		w.Owner.BaseDefenseTeamCount = 4;
		TeamClass * const team = new TeamClass(nullptr, &w.Owner, 0);
		std::uintptr_t const address = Addr(static_cast<AbstractClass *>(team));
		team->IsTransient = true;
		Check("typeless: listed", TeamClass::Array.Count == 1 && Holds(neurons, address));
		delete team;
		Check("typeless: the typeless AI trigger fails", orphan.Weight_Current == 43.0 && orphan.TimesCompleted == 1
			&& fresh(scored) && fresh(foreign));
		Check("typeless: the house is left alone", w.Owner.BaseDefenseTeamCount == 4);
		Check("typeless: announced and unlisted", ears.Only(&ears.Team, address, 1) && unlisted(address));
	}

	// A transient team takes its type with it.
	{
		reset();
		typeDeaths = 0;
		CountedTeamType * const type = new CountedTeamType();
		TeamClass * const team = new TeamClass(type, nullptr, 0);
		team->IsTransient = true;
		delete team;
		Check("transient: the type dies with the team", typeDeaths == 1);
		// The type's destructor announces its death too (wave 12t).
		bool const typeHeard = ears.Type.Heard == 1 && ears.Type.AllRemoved;
		ears.Type.Reset();
		Check("transient: the team and its type are announced", typeHeard && ears.Heard(&ears.Team, 1));

		CountedTeamType * const kept = new CountedTeamType();
		TeamClass * const plain = new TeamClass(kept, nullptr, 0);
		delete plain;
		Check("transient: any other team leaves its type", typeDeaths == 1 && kept->cntInstances == 0);
		delete kept;
		bool const keptHeard = ears.Type.Heard == 1;
		ears.Type.Reset();
		Check("transient: cleaned up", typeDeaths == 2 && keptHeard && ears.Heard(&ears.Team, 1) && fresh(scored)
			&& fresh(orphan));
	}

	AITriggerTypeClass::Array.Count = aiBefore;
}

void TestDestroyAllInstances(World & w)
{
	Saved saved;
	Ears ears;
	Game::IsActive = true;
	Check("instances: nothing listed at the start", TeamClass::Array.Count == 0 && w.TeamType.cntInstances == 0
		&& w.OtherTeamType.cntInstances == 0);

	// Nothing to destroy.
	w.TeamType.DestroyAllInstances();
	Check("instances: none", TeamClass::Array.Count == 0 && ears.Silent());

	new TeamClass(&w.TeamType, nullptr, 0);
	TeamClass * const other = new TeamClass(&w.OtherTeamType, nullptr, 0);
	new TeamClass(&w.TeamType, nullptr, 0);
	new TeamClass(nullptr, nullptr, 0);
	Check("instances: four teams", TeamClass::Array.Count == 4 && w.TeamType.cntInstances == 2
		&& w.OtherTeamType.cntInstances == 1);

	w.TeamType.DestroyAllInstances();
	Check("instances: both teams of the type are gone", TeamClass::Array.Count == 2
		&& TeamClass::Array.Items[0] == other && TeamClass::Array.Items[1]->Type == nullptr);
	Check("instances: the type has none left", w.TeamType.cntInstances == 0 && w.OtherTeamType.cntInstances == 1);
	Check("instances: two announcements", ears.Heard(&ears.Team, 2));

	w.TeamType.DestroyAllInstances();
	Check("instances: a second call finds nothing", TeamClass::Array.Count == 2 && ears.Silent());

	w.OtherTeamType.DestroyAllInstances();
	Check("instances: the other type's team", TeamClass::Array.Count == 1 && w.OtherTeamType.cntInstances == 0
		&& ears.Heard(&ears.Team, 1));
	delete TeamClass::Array.Items[0];
	Check("instances: cleaned up", TeamClass::Array.Count == 0 && ears.Heard(&ears.Team, 1));
}

} // namespace

int main()
{
	// Statics: zeroed before their constructors run.
	static RulesClass rules;
	RulesClass * const oldRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	static ScenarioClass scenario;
	ScenarioClass * const oldScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	static World world;

	TestTagDestructor(world);
	TestDeleteAll(world);
	TestDeleteTag(world);
	TestTeamDestructor(world);
	TestDestroyAllInstances(world);

	ScenarioClass::Instance = oldScenario;
	// The rules stay installed: the static world's type destructors
	// announce through them at exit (wave 12t).
	(void)oldRules;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
