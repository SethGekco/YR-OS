// VERIFIES 0x7258D0 (AbstractClass::AnnounceExpiredPointer)
// VERIFIES 0x4389B0 (BombClass::Disarm)
// VERIFIES 0x473450 (PassengersClass::GetFirstPassenger)
// VERIFIES 0x707CB0 (TechnoClass::KillPassengers)
// VERIFIES 0x5F3B80 (ObjectClass::~ObjectClass)
// VERIFIES 0x5F6DC0 (ObjectClass::~ObjectClass, the deleting form)
// Expected values by hand, from the pseudocode: which list hears which kind
// is the switch of 0x7258D0; the disk lasers are walked from the last one
// made to the first, and one that names the dying techno as firer and as
// target queues itself twice; the command selection loses one entry per
// announcement, the last one that matches.
#include "fakes.h"

#include "abstract/abstractclass.h"
#include "animtype/animtypeclass.h"
#include "bomb/bombclass.h"
#include "bomb/bomblistclass.h"
#include "disklaser/disklaserclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "game/typeselecting.h"
#include "house/houseclass.h"
#include "kamikaze/kamikaze.h"
#include "layer/logicclass.h"
#include "linetrail/linetrail.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "rules/rulesclass.h"
#include "tactical/tacticalclass.h"
#include "team/teamclass.h"
#include "techno/technoclass.h"
#include "trigger/destroyedobjects.h"
#include "types/technotypeclass.h"

#include <cstdint>
#include <cstdio>
#include <memory>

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

// The TechnoClass constructor appends to TechnoClass::Array and nothing
// takes a techno out again: each test drops its own.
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

std::uintptr_t Addr(void const * object)
{
	return reinterpret_cast<std::uintptr_t>(object);
}

// Someone registered in one of the twelve lists: records what it is told.
class Listener : public AbstractClass
{
public:
	explicit Listener(PointerExpiredNotification & list) : List(list.Array) { List.AddItem(this); }
	~Listener() override { Leave(); }
	void Leave()
	{
		int const index = List.FindItemIndex(this);
		if (index != -1) {
			List.RemoveItem(index);
		}
	}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		if (Heard > 0 && (Addr(object) != Address || removed != Removed)) {
			Mixed = true;
		}
		++Heard;
		Address = Addr(object);
		Removed = removed;
	}
	void Reset()
	{
		Heard = 0;
		Address = 0;
		Removed = false;
		Mixed = false;
	}
	DynamicVectorClass<AbstractClass *> & List;
	int Heard = 0;
	std::uintptr_t Address = 0;
	bool Removed = false;
	bool Mixed = false;
};

// One that takes itself out of its list when it is told.
class Leaver : public Listener
{
public:
	using Listener::Listener;
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		Listener::PointerExpired(object, removed);
		Leave();
	}
};

// One listener in each list.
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

	// Exactly `who` heard about `address`, `times` times, and nobody else
	// heard anything. Everyone forgets afterwards.
	bool Only(Listener * who, std::uintptr_t address, bool removed, int times = 1)
	{
		bool ok = true;
		for (Listener * ear : All) {
			if (ear == who) {
				ok = ok && ear->Heard == times && ear->Address == address && ear->Removed == removed && !ear->Mixed;
			} else {
				ok = ok && ear->Heard == 0;
			}
			ear->Reset();
		}
		return ok;
	}
	bool Silent() { return Only(nullptr, 0, false, 0); }
};

// Any kind, without the object flag.
class Kinded : public AbstractClass
{
public:
	explicit Kinded(AbstractType kind) : Kind(kind) {}
	AbstractType WhatAmI() const override { return Kind; }
	AbstractType Kind;
};

// TechnoTypeClass is abstract (WhatAmI); a concrete kind for the riders and
// the killer. Its kind is none of the four, so the cost multipliers answer
// 1.0 without asking the owner's country.
class RiderType : public TechnoTypeClass
{
public:
	RiderType() = default;
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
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

// The tactical view, recording what slot 10 is told.
class RecordingTactical : public TacticalClass
{
public:
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		++Told;
		ToldRemoved = removed;
		TacticalClass::PointerExpired(object, removed);
	}
	int Told = 0;
	bool ToldRemoved = false;
};

// Everything the tests change, put back at the end of each.
struct Saved
{
	DisplayClass & Display = DisplayClass::Instance;
	bool OldActive = Game::IsActive;
	bool OldStarted = Game::ScenarioStarted;
	AbstractClass * OldSystem = Game::ScenarioParticleSystem;
	DynamicVectorClass<ObjectClass *> * OldSelection = Game::CommandSelection;
	TacticalClass * OldTactical = TacticalClass::Instance;
	ObjectClass * OldBuilding = Display.CurrentBuilding;
	ObjectTypeClass * OldBuildingType = Display.CurrentBuildingType;
	CellStruct OldOffset = Display.CurrentFoundation_TopLeftOffset;
	CellStruct * OldFoundation = Display.CurrentFoundation_Data;
	TacticalSelectableStruct OldEntry = TacticalClass::TacticalSelectables[0];
	int OldDestroyed = DestroyedObjects.Count;
	int OldLogic = LogicClass::Instance.Count;
	int OldBombs = BombListClass::Instance.Bombs.Count;
	int OldNodes = Kamikaze::Instance.Nodes.Count;
	int OldLasers = DiskLaserClass::Array.Count;
	~Saved()
	{
		Game::IsActive = OldActive;
		Game::ScenarioStarted = OldStarted;
		Game::ScenarioParticleSystem = OldSystem;
		Game::CommandSelection = OldSelection;
		TacticalClass::Instance = OldTactical;
		Display.CurrentBuilding = OldBuilding;
		Display.CurrentBuildingType = OldBuildingType;
		Display.CurrentFoundation_TopLeftOffset = OldOffset;
		Display.CurrentFoundation_Data = OldFoundation;
		TacticalClass::TacticalSelectables[0] = OldEntry;
		DestroyedObjects.Count = OldDestroyed;
		LogicClass::Instance.Count = OldLogic;
		BombListClass::Instance.Bombs.Count = OldBombs;
		Kamikaze::Instance.Nodes.Count = OldNodes;
		DiskLaserClass::Array.Count = OldLasers;
	}
};

void TestKinds()
{
	Saved saved;
	Ears ears;
	struct Row
	{
		AbstractType Kind;
		Listener * Who;
	};
	// The kinds with a list of their own, then kinds that have none: an
	// object without the object flag that is no type class reaches the
	// switch, and what is not named there is announced to nobody (the
	// class decides whether something is a type, not the kind it claims).
	Row const rows[] = {
		{AbstractType::Factory, &ears.Factory},     {AbstractType::Team, &ears.Team},
		{AbstractType::Trigger, &ears.Trigger},     {AbstractType::Tag, &ears.Tag},
		{AbstractType::Action, &ears.ActionOrEvent}, {AbstractType::Event, &ears.ActionOrEvent},
		{AbstractType::Waypoint, &ears.Waypoint},   {AbstractType::Neuron, &ears.Neuron},
		{AbstractType::House, &ears.House},         {AbstractType::Anim, &ears.Anim},
		{AbstractType::Abstract, nullptr},          {AbstractType::Bomb, nullptr},
		{AbstractType::DiskLaser, nullptr},         {AbstractType::Unit, nullptr},
		{AbstractType::TeamType, nullptr},          {AbstractType::AnimType, nullptr},
		{AbstractType::AITrigger, nullptr},
	};
	bool allRight = true;
	for (Row const & row : rows) {
		for (int pass = 0; pass < 2; ++pass) {
			bool const removed = pass == 1;
			Kinded thing(row.Kind);
			AbstractClass::AnnounceExpiredPointer(&thing, removed);
			bool const ok = row.Who != nullptr ? ears.Only(row.Who, Addr(&thing), removed) : ears.Silent();
			if (!ok) {
				std::printf("FAIL kinds: kind %d removed %d\n", static_cast<int>(row.Kind), pass);
				allRight = false;
			}
		}
	}
	Check("kinds: each kind reaches its own list only", allRight);

	// The scenario's particle system is forgotten when it is the one, and
	// the announcement goes on by the flags: nobody for a plain one.
	Kinded system(AbstractType::ParticleSystem);
	Kinded otherSystem(AbstractType::ParticleSystem);
	Game::ScenarioParticleSystem = &system;
	AbstractClass::AnnounceExpiredPointer(&otherSystem, true);
	Check("particle system: another one is not the scenario's", Game::ScenarioParticleSystem == &system
		&& ears.Silent());
	AbstractClass::AnnounceExpiredPointer(&system, true);
	Check("particle system: the scenario's is forgotten", Game::ScenarioParticleSystem == nullptr && ears.Silent());

	// One with the object flag is announced as an object.
	{
		FakeObject real(AbstractType::ParticleSystem);
		Game::ScenarioParticleSystem = &real;
		AbstractClass::AnnounceExpiredPointer(&real, false);
		Check("particle system: an object goes to the object list", Game::ScenarioParticleSystem == nullptr
			&& ears.Only(&ears.Object, Addr(&real), false));
	}
	// An anim is an object too, but only the anim list hears.
	{
		FakeObject anim(AbstractType::Anim);
		AbstractClass::AnnounceExpiredPointer(&anim, true);
		Check("anim: only the anim list", ears.Only(&ears.Anim, Addr(&anim), true));
	}
	// A house with the object flag set would still be a house.
	{
		FakeObject house(AbstractType::House);
		AbstractClass::AnnounceExpiredPointer(&house, false);
		Check("house: only the house list", ears.Only(&ears.House, Addr(&house), false));
	}
}

void TestObjects()
{
	Saved saved;
	TechnoArrayGuard technos;
	Ears ears;
	DisplayClass & display = DisplayClass::Instance;

	// Every techno is told of the victim and reads its own owner's index
	// unchecked (see FIX ExpiredNoOwner), so both have a house, which
	// outlives them.
	auto house = std::make_unique<HouseClass>();
	house->ArrayIndex = 0;
	FakeTechno victim;
	FakeTechno other;
	victim.Owner = house.get();
	other.Owner = house.get();
	FakeObject bystander;
	FakeObject third;
	bystander.NextObject = &victim;
	victim.NextObject = &third;

	// Two bombs: one planted by the victim, one by somebody else.
	BombClass planted;
	planted.Owner = &victim;
	BombClass foreign;
	foreign.Owner = &other;
	DynamicVectorClass<BombClass *> & bombs = BombListClass::Instance.Bombs;
	int const bombsBefore = bombs.Count;
	bombs.AddItem(&planted);
	bombs.AddItem(&foreign);

	// Three disk lasers, in this order in the list.
	DiskLaserClass fired;
	fired.Owner = &victim;
	DiskLaserClass both;
	both.Owner = &victim;
	both.Target = &victim;
	DiskLaserClass elsewhere;
	elsewhere.Owner = &other;
	elsewhere.Target = &other;

	// The victim twice in the command selection.
	DynamicVectorClass<ObjectClass *> selection;
	selection.AddItem(&victim);
	selection.AddItem(&bystander);
	selection.AddItem(&victim);
	Game::CommandSelection = &selection;

	static RecordingTactical tactical;
	tactical.Told = 0;
	TacticalClass::Instance = &tactical;
	TacticalSelectableStruct & entry = TacticalClass::TacticalSelectables[0];
	entry = TacticalSelectableStruct{&victim, 11, 12};
	display.CurrentBuilding = &victim;
	display.CurrentBuildingType = nullptr;

	int const destroyedBefore = DestroyedObjects.Count;
	AbstractClass::AnnounceExpiredPointer(&victim, false);
	Check("object: only the object list hears", ears.Only(&ears.Object, Addr(&victim), false));
	Check("object: the building being placed is forgotten", display.CurrentBuilding == nullptr);
	Check("object: its bomb loses its planter", planted.Owner == nullptr && foreign.Owner == &other);
	Check("object: the bombs stay listed", bombs.Count == bombsBefore + 2);
	Check("object: its disk lasers are done", fired.Progress == -1 && both.Progress == -1 && elsewhere.Progress == 0);
	// Walked from the last laser down; firer and target each queue it.
	Check("object: the lasers are queued, the double one twice", DestroyedObjects.Count == destroyedBefore + 3
		&& DestroyedObjects.Items[destroyedBefore] == &both && DestroyedObjects.Items[destroyedBefore + 1] == &both
		&& DestroyedObjects.Items[destroyedBefore + 2] == &fired);
	Check("object: the last selection entry goes, one only", selection.Count == 2 && selection.Items[0] == &victim
		&& selection.Items[1] == &bystander);
	Check("object: the tactical entry is emptied in place", entry.Object == nullptr && entry.X == 11 && entry.Y == 12);
	// Quirk kept: the view is always told "removed".
	Check("object: the view is told removed", tactical.Told == 1 && tactical.ToldRemoved);
	Check("object: not removed, the chain is kept", bystander.NextObject == &victim);

	// Again as removed, without a view: nothing guards a second
	// announcement, so the lasers are queued again.
	entry = TacticalSelectableStruct{&victim, 11, 12};
	TacticalClass::Instance = nullptr;
	AbstractClass::AnnounceExpiredPointer(&victim, true);
	Check("object: removed reaches the listeners", ears.Only(&ears.Object, Addr(&victim), true));
	Check("object: removed, the chain skips it", bystander.NextObject == &third);
	Check("object: no view, the entry stays", entry.Object == &victim && tactical.Told == 1);
	Check("object: the other selection entry goes", selection.Count == 1 && selection.Items[0] == &bystander);
	Check("object: the lasers are queued again", DestroyedObjects.Count == destroyedBefore + 6);

	// Nobody selected, no list at all: nothing to do.
	Game::CommandSelection = nullptr;
	AbstractClass::AnnounceExpiredPointer(&other, true);
	Check("object: without a selection list", ears.Only(&ears.Object, Addr(&other), true)
		&& elsewhere.Progress == -1 && foreign.Owner == nullptr);

	// A diving aircraft loses its node; the other one keeps its own.
	{
		FakeAircraft plane;
		FakeAircraft wingman;
		DynamicVectorClass<Kamikaze::KamikazeControl *> & nodes = Kamikaze::Instance.Nodes;
		int const nodesBefore = nodes.Count;
		nodes.AddItem(new Kamikaze::KamikazeControl{&plane, nullptr});
		Kamikaze::KamikazeControl * const kept = new Kamikaze::KamikazeControl{&wingman, nullptr};
		nodes.AddItem(kept);
		AbstractClass::AnnounceExpiredPointer(&plane, true);
		Check("object: the dive node goes", nodes.Count == nodesBefore + 1 && nodes.Items[nodesBefore] == kept);
		Check("object: an aircraft is an object", ears.Only(&ears.Object, Addr(&plane), true));
		nodes.Count = nodesBefore;
		delete kept;
	}

	// The lasers, the bombs and the selection die with this scope: nothing
	// may name them afterwards.
	DestroyedObjects.Count = destroyedBefore;
	bombs.Count = bombsBefore;
	Game::CommandSelection = nullptr;
}

void TestTypes()
{
	Saved saved;
	Ears ears;
	DisplayClass & display = DisplayClass::Instance;
	RulesClass & rules = *RulesClass::Instance;

	// A type goes to the type list and to the rules.
	static AnimTypeClass wake;
	static AnimTypeClass twinkle;
	AnimTypeClass * const oldWake = rules.Wake;
	AnimTypeClass * const oldTwinkle = rules.OreTwinkle;
	rules.Wake = &wake;
	rules.OreTwinkle = &twinkle;
	display.CurrentBuilding = nullptr;
	display.CurrentBuildingType = &wake;
	display.CurrentFoundation_Data = nullptr;
	display.CurrentFoundation_TopLeftOffset = CellStruct{3, 4};
	ears.Silent();

	AbstractClass::AnnounceExpiredPointer(&twinkle, true);
	Check("type: another type leaves the placement alone", display.CurrentBuildingType == &wake
		&& display.CurrentFoundation_TopLeftOffset.X == 3 && display.CurrentFoundation_TopLeftOffset.Y == 4);
	Check("type: the rules forget it", rules.OreTwinkle == nullptr && rules.Wake == &wake);
	Check("type: only the type list hears", ears.Only(&ears.Type, Addr(&twinkle), true));

	AbstractClass::AnnounceExpiredPointer(&wake, false);
	Check("type: only the type list hears (not removed)", ears.Only(&ears.Type, Addr(&wake), false));
	Check("type: the rules forget the wake", rules.Wake == nullptr);
	Check("type: the type being placed is forgotten", display.CurrentBuildingType == nullptr);
	Check("type: and the foundation with it", display.CurrentFoundation_Data == nullptr
		&& display.CurrentFoundation_TopLeftOffset.X == 0 && display.CurrentFoundation_TopLeftOffset.Y == 0);

	rules.Wake = oldWake;
	rules.OreTwinkle = oldTwinkle;
}

void TestOrder()
{
	Saved saved;
	// The list's count is read again at every step: a listener that leaves
	// when told makes the next one be skipped, and nobody is told twice.
	Listener first(PointerExpiredNotification::NotifyInvalidWaypoint);
	Leaver leaver(PointerExpiredNotification::NotifyInvalidWaypoint);
	Listener next(PointerExpiredNotification::NotifyInvalidWaypoint);
	Listener last(PointerExpiredNotification::NotifyInvalidWaypoint);
	Kinded waypoint(AbstractType::Waypoint);
	int const before = PointerExpiredNotification::NotifyInvalidWaypoint.Array.Count;
	AbstractClass::AnnounceExpiredPointer(&waypoint, true);
	Check("order: the first and the leaver hear", first.Heard == 1 && leaver.Heard == 1);
	Check("order: the one behind the leaver is skipped", next.Heard == 0);
	Check("order: the last hears once", last.Heard == 1);
	Check("order: the leaver left", PointerExpiredNotification::NotifyInvalidWaypoint.Array.Count == before - 1);
	// The next announcement reaches the three that stayed.
	AbstractClass::AnnounceExpiredPointer(&waypoint, false);
	Check("order: afterwards everyone left hears", first.Heard == 2 && leaver.Heard == 1 && next.Heard == 1
		&& last.Heard == 2 && !next.Removed && last.Mixed);
}

void TestDisarm()
{
	TechnoArrayGuard technos;
	HouseClass * const house = reinterpret_cast<HouseClass *>(static_cast<std::uintptr_t>(0x1000));
	FakeTechno planter;
	FakeObject target;
	BombClass bomb;
	BombClass otherBomb;

	bomb.Owner = &planter;
	bomb.OwnerHouse = house;
	bomb.Target = &target;
	bomb.ShouldPlayTickingSound = 1;
	target.AttachedBomb = &bomb;
	target.BombVisible = true;
	bomb.Disarm();
	Check("disarm: the target carries no bomb", target.AttachedBomb == nullptr && !target.BombVisible);
	Check("disarm: the bomb is harmless and names nobody", bomb.Harmless && bomb.Owner == nullptr
		&& bomb.Target == nullptr && bomb.OwnerHouse == nullptr);
	Check("disarm: no ticking", bomb.ShouldPlayTickingSound == 0);

	// Without a target: the same end, nothing else touched.
	bomb.Harmless = false;
	bomb.Owner = &planter;
	bomb.OwnerHouse = house;
	bomb.ShouldPlayTickingSound = 7;
	target.BombVisible = true;
	bomb.Disarm();
	Check("disarm: without a target", bomb.Harmless && bomb.Owner == nullptr && bomb.OwnerHouse == nullptr
		&& bomb.ShouldPlayTickingSound == 0);
	Check("disarm: nobody else is touched", target.BombVisible);

	// The target's pointer is cleared without asking whose bomb it holds.
	bomb.Harmless = false;
	bomb.Target = &target;
	target.AttachedBomb = &otherBomb;
	bomb.Disarm();
	Check("disarm: the target's bomb pointer goes, whichever", target.AttachedBomb == nullptr
		&& !target.BombVisible && bomb.Harmless && !otherBomb.Harmless);
}

void TestPassengers()
{
	Saved saved;
	TechnoArrayGuard technos;
	Ears ears;
	FakeTechno carrier;
	FakeTechno killer;

	Check("passengers: nobody aboard", carrier.Passengers.GetFirstPassenger() == nullptr);
	carrier.KillPassengers(&killer);
	Check("passengers: an empty carrier", carrier.Passengers.NumPassengers == 0 && ears.Silent());

	// Two aboard, the first a team member carrying a passenger itself.
	// Each death is registered (0x702D40) against its killer (the nested
	// one's is the first rider): the victim's type is asked for the cost
	// and the owners read unchecked (see FIX RegisterDestructionNoType and
	// FIX VictimNoOwner), so all have them. The riders' type does not
	// score (DontScore): the scoring reads the victim's own Type field by
	// its kind (an InfantryClass's), which these stand-ins do not have.
	static RiderType riderType;
	riderType.DontScore = true;
	auto riders = std::make_unique<HouseClass>();
	auto killers = std::make_unique<HouseClass>();
	riders->ArrayIndex = 0;
	killers->ArrayIndex = 1;
	killer.TypePtr = &riderType;
	killer.Owner = killers.get();
	Rider first;
	Rider second;
	Rider nested;
	for (Rider * rider : {&first, &second, &nested}) {
		rider->TypePtr = &riderType;
		rider->Owner = riders.get();
	}
	first.NextObject = &second;
	carrier.Passengers.FirstPassenger = &first;
	carrier.Passengers.NumPassengers = 2;
	first.Passengers.FirstPassenger = &nested;
	first.Passengers.NumPassengers = 1;
	Check("passengers: the first one aboard", carrier.Passengers.GetFirstPassenger() == &first
		&& first.Passengers.GetFirstPassenger() == &nested && nested.Passengers.GetFirstPassenger() == nullptr);

	std::uintptr_t teamAddress = 0;
	{
		TeamClass team;
		teamAddress = Addr(static_cast<AbstractClass *>(&team));
		team.FirstUnit = &first;
		team.TotalObjects = 1;
		first.Team = &team;
		carrier.KillPassengers(&killer);
		Check("passengers: each one is uninitialized once", first.UnInits == 1 && second.UnInits == 1
			&& nested.UnInits == 1);
		Check("passengers: the carrier is empty", carrier.Passengers.FirstPassenger == nullptr
			&& carrier.Passengers.NumPassengers == 0);
		Check("passengers: and so is its passenger", first.Passengers.FirstPassenger == nullptr
			&& first.Passengers.NumPassengers == 0);
		Check("passengers: the chain is cut", first.NextObject == nullptr && second.NextObject == nullptr);
		Check("passengers: the member leaves its team", first.Team == nullptr && first.unknown_bool_6B8
			&& team.FirstUnit == nullptr && team.TotalObjects == 0);
		Check("passengers: only a member is liberated", !second.unknown_bool_6B8 && !nested.unknown_bool_6B8);
		Check("passengers: the killer and the carrier stay", killer.UnInits == 0 && carrier.UnInits == 0);
		Check("passengers: nobody is announced", ears.Silent());
	}
	killer.Owner = nullptr;
	killer.TypePtr = nullptr;
	// The team itself announces its end.
	Check("passengers: the team's end is its own", ears.Only(&ears.Team, teamAddress, true));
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

void TestObjectDestructor()
{
	Saved saved;
	Ears ears;
	DynamicVectorClass<AbstractClass *> & objects = PointerExpiredNotification::NotifyInvalidObject.Array;
	DynamicVectorClass<AbstractClass *> & types = PointerExpiredNotification::NotifyInvalidType.Array;
	DynamicVectorClass<AbstractClass *> & tags = PointerExpiredNotification::NotifyInvalidTag.Array;
	DynamicVectorClass<AbstractClass *> & unnamed = PointerExpiredNotification::NotifyInvalid_A8E360.Array;
	int const objectsBefore = objects.Count;
	int const typesBefore = types.Count;
	int const tagsBefore = tags.Count;
	int const unnamedBefore = unnamed.Count;
	int const destroyedBefore = DestroyedObjects.Count;
	int const logicBefore = LogicClass::Instance.Count;

	BombClass bomb;
	LineTrail trail;
	std::uintptr_t address = 0;
	{
		FakeObject object;
		address = Addr(static_cast<AbstractClass *>(&object));
		Check("destructor: a live object is in four lists", objects.Count == objectsBefore + 1
			&& types.Count == typesBefore + 1 && tags.Count == tagsBefore + 1 && unnamed.Count == unnamedBefore + 1
			&& Holds(objects, address) && Holds(types, address) && Holds(tags, address) && Holds(unnamed, address));
		DestroyedObjects.AddItem(&object);
		bomb.Target = &object;
		object.AttachedBomb = &bomb;
		object.BombVisible = true;
		trail.Owner = &object;
		object.LineTrailer = &trail;
		LogicClass::Instance.AddObject(&object, false);
		Check("destructor: in the logic list", object.IsInLogic && LogicClass::Instance.Count == logicBefore + 1);
	}
	Check("destructor: out of the four lists", objects.Count == objectsBefore && types.Count == typesBefore
		&& tags.Count == tagsBefore && unnamed.Count == unnamedBefore && !Holds(objects, address)
		&& !Holds(types, address) && !Holds(tags, address) && !Holds(unnamed, address));
	Check("destructor: out of the destroyed queue", DestroyedObjects.Count == destroyedBefore);
	Check("destructor: its bomb is disarmed", bomb.Harmless && bomb.Target == nullptr);
	Check("destructor: its trail is ownerless", trail.Owner == nullptr);
	Check("destructor: out of the logic list", LogicClass::Instance.Count == logicBefore);
	// The destructor itself announces nothing.
	Check("destructor: nobody is told", ears.Silent());

	// Queued twice: only the first entry goes (the other is left behind).
	{
		FakeObject object;
		address = Addr(static_cast<AbstractClass *>(&object));
		DestroyedObjects.AddItem(&object);
		DestroyedObjects.AddItem(&object);
	}
	Check("destructor: one queue entry goes", DestroyedObjects.Count == destroyedBefore + 1
		&& Addr(DestroyedObjects.Items[destroyedBefore]) == address);
	DestroyedObjects.Count = destroyedBefore;

	// A trail that names another owner: that owner loses it too.
	{
		FakeObject owner;
		{
			FakeObject object;
			trail.Owner = &owner;
			owner.LineTrailer = &trail;
			object.LineTrailer = &trail;
		}
		Check("destructor: a trail of another owner", owner.LineTrailer == nullptr && trail.Owner == nullptr);
	}

	// The deleting form, through the base.
	ObjectClass * const heap = new FakeObject();
	address = Addr(static_cast<AbstractClass *>(heap));
	Check("destructor: a heap object is listed", objects.Count == objectsBefore + 1 && Holds(unnamed, address));
	delete heap;
	Check("destructor: deleted through the base", objects.Count == objectsBefore && types.Count == typesBefore
		&& tags.Count == tagsBefore && unnamed.Count == unnamedBefore && !Holds(objects, address)
		&& !Holds(unnamed, address));
	Check("destructor: still nobody is told", ears.Silent());
}

} // namespace

int main()
{
	// Statics: zeroed before their constructors run.
	static RulesClass rules;
	RulesClass * const oldRules = RulesClass::Instance;
	RulesClass::Instance = &rules;

	TestKinds();
	TestObjects();
	TestTypes();
	TestOrder();
	TestDisarm();
	TestPassengers();
	TestObjectDestructor();

	RulesClass::Instance = oldRules;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
