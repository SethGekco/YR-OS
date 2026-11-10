// VERIFIES 0x48DC90 (MapClass::UnselectAll)
// VERIFIES 0x5F4520 (ObjectClass::Select)
// Expected values by hand, from the pseudocode and the disassembly: which
// checks refuse a selection and in what order (CanBeSelected is not asked
// of an object in limbo or already flagged, nor in Armageddon mode), where
// the object lands in ObjectClass::CurrentObjects (front for a techno whose
// type has HasPrimary, end otherwise), when the old selection is dropped
// first (unless both the first selected object's house and this one's are
// the current player's), and what a full list that cannot grow does.
#include "fakes.h"

#include "abstract/abstractclass.h"
#include "beacon/beaconclass.h"
#include "beacon/beaconmanagerclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "game/typeselecting.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cstdio>
#include <initializer_list>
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

// What the tests change, put back at the end. The selection list is given
// back empty of the test's objects (they die with the test).
struct Globals
{
	bool OldArmageddon = Unsorted::ArmageddonMode;
	int OldMode = SessionClass::Instance.GameMode;
	HouseClass * OldPlayer = HouseClass::CurrentPlayer;
	ObjectTypeClass * OldPlacing = DisplayClass::Instance.CurrentBuildingType;
	ObjectClass * OldFollowed = DisplayClass::Instance.ObjectToFollow;
	bool OldFollow = DisplayClass::Instance.FollowObject;
	int OldSelected = ObjectClass::CurrentObjects.Count;
	int OldCommand = Game::LastSelectionCommand;
	bool OldCommandFlag = Game::SelectionCommandFlag;
	BeaconClass * OldBeacon = BeaconManagerClass::Instance.Beacons[0][0];
	int OldBeacons = BeaconManagerClass::Instance.AllocatedCount;
	~Globals()
	{
		Unsorted::ArmageddonMode = OldArmageddon;
		SessionClass::Instance.GameMode = OldMode;
		HouseClass::CurrentPlayer = OldPlayer;
		DisplayClass::Instance.CurrentBuildingType = OldPlacing;
		DisplayClass::Instance.ObjectToFollow = OldFollowed;
		DisplayClass::Instance.FollowObject = OldFollow;
		ObjectClass::CurrentObjects.Count = OldSelected;
		Game::LastSelectionCommand = OldCommand;
		Game::SelectionCommandFlag = OldCommandFlag;
		BeaconManagerClass::Instance.Beacons[0][0] = OldBeacon;
		BeaconManagerClass::Instance.AllocatedCount = OldBeacons;
	}
};

// TechnoTypeClass is abstract (WhatAmI); a concrete kind for the test.
class PlainTechnoType : public TechnoTypeClass
{
public:
	PlainTechnoType() = default;
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

// An object that is no techno (an animation's kind, so AsTechno answers
// null), with the answers of slots 78 and 40 set by the test.
class Thing : public FakeObject
{
public:
	explicit Thing(HouseClass * owner = nullptr) : FakeObject(AbstractType::Anim, owner) { InLimbo = false; }
	bool CanBeSelected() const override
	{
		++Asked;
		return Selectable;
	}
	bool IsControllable() const override { return Controllable; }
	bool Selectable = true;
	bool Controllable = false;
	mutable int Asked = 0;
};

// A techno (a unit's kind, so AsTechno answers it), the same.
class Tank : public FakeTechno
{
public:
	Tank(HouseClass * owner, ObjectTypeClass * type)
	{
		Owner = owner;
		TypePtr = type;
		InLimbo = false;
	}
	bool CanBeSelected() const override { return Selectable; }
	bool IsControllable() const override { return Controllable; }
	bool Selectable = true;
	bool Controllable = false;
};

bool ListIs(std::initializer_list<ObjectClass *> expected)
{
	DynamicVectorClass<ObjectClass *> const & selected = ObjectClass::CurrentObjects;
	if (selected.Count != static_cast<int>(expected.size())) {
		return false;
	}
	int index = 0;
	for (ObjectClass * object : expected) {
		if (selected.Items[index++] != object) {
			return false;
		}
	}
	return true;
}

// A multiplayer game (any GameMode but 0): a house is the current player's
// exactly when it is HouseClass::CurrentPlayer.
struct Players
{
	Players()
	{
		SessionClass::Instance.GameMode = 3;
		HouseClass::CurrentPlayer = Mine.get();
	}
	std::unique_ptr<HouseClass> Mine = std::make_unique<HouseClass>();
	std::unique_ptr<HouseClass> Enemy = std::make_unique<HouseClass>();
};

PlainTechnoType & PlainType()
{
	static PlainTechnoType type; // never unregistered
	return type;
}

PlainTechnoType & PrimaryType()
{
	static PlainTechnoType type; // never unregistered
	type.HasPrimary = true;
	return type;
}

void TestUnselectAll()
{
	Globals globals;
	Players players;
	DynamicVectorClass<ObjectClass *> & selected = ObjectClass::CurrentObjects;
	BeaconManagerClass & beacons = BeaconManagerClass::Instance;
	selected.Count = 0;

	BeaconClass beacon;
	beacon.Bitfield = 0x3;
	beacons.Beacons[0][0] = &beacon;
	beacons.AllocatedCount = 1;

	// Nothing selected: the command and the beacons are reset all the same.
	Game::LastSelectionCommand = 7;
	Game::SelectionCommandFlag = true;
	MapClass::UnselectAll();
	Check("unselect: empty list stays empty", selected.Count == 0);
	Check("unselect: empty list, the command", Game::LastSelectionCommand == 0 && !Game::SelectionCommandFlag);
	Check("unselect: empty list, the beacon", beacon.Bitfield == 0x1);

	// Three selected objects: each through its Deselect.
	Thing a(players.Mine.get());
	Thing b(players.Enemy.get());
	Thing c;
	for (Thing * thing : {&a, &b, &c}) {
		selected.AddItem(thing);
		thing->IsSelected = true;
	}
	DisplayClass::Instance.SetObjectToFollow(&b);
	beacon.Bitfield = 0xFF;
	Game::LastSelectionCommand = 3;
	Game::SelectionCommandFlag = true;
	MapClass::UnselectAll();
	Check("unselect: the list is empty", selected.Count == 0);
	Check("unselect: the flags", !a.IsSelected && !b.IsSelected && !c.IsSelected);
	Check("unselect: the view lets go (Deselect ran)", DisplayClass::Instance.GetObjectToFollow() == nullptr);
	Check("unselect: the command", Game::LastSelectionCommand == 0 && !Game::SelectionCommandFlag);
	Check("unselect: the beacon loses bit 0x2 only", beacon.Bitfield == 0xFD);

	// No beacons counted: the beacon is left alone.
	beacon.Bitfield = 0x3;
	beacons.AllocatedCount = 0;
	MapClass::UnselectAll();
	Check("unselect: no beacons counted", beacon.Bitfield == 0x3);
}

void TestSelectRefusals()
{
	Globals globals;
	TechnoArrayGuard technos;
	Players players;
	DynamicVectorClass<ObjectClass *> & selected = ObjectClass::CurrentObjects;
	selected.Count = 0;
	HouseClass * const mine = players.Mine.get();
	Game::LastSelectionCommand = 5;
	Game::SelectionCommandFlag = true;

	// In limbo: refused before CanBeSelected is asked.
	Thing thing(mine);
	ObjectClass & slot = thing;
	thing.InLimbo = true;
	Check("select: in limbo", !slot.Select() && selected.Count == 0 && !thing.IsSelected && thing.Asked == 0);

	// Already flagged (listed or not): the same.
	thing.InLimbo = false;
	thing.IsSelected = true;
	Check("select: already selected", !slot.Select() && selected.Count == 0 && thing.Asked == 0);

	// Not selectable.
	thing.IsSelected = false;
	thing.Selectable = false;
	Check("select: CanBeSelected says no", !slot.Select() && selected.Count == 0 && !thing.IsSelected
		&& thing.Asked == 1);
	Check("select: a refusal leaves the command", Game::LastSelectionCommand == 5 && Game::SelectionCommandFlag);

	// Armageddon mode: none of the three counts, CanBeSelected is not asked.
	Unsorted::ArmageddonMode = true;
	thing.InLimbo = true;
	thing.IsSelected = true;
	thing.Asked = 0;
	Check("select: Armageddon mode takes it anyway", slot.Select() && ListIs({&thing}) && thing.IsSelected
		&& thing.Asked == 0);
	Check("select: and resets the command", Game::LastSelectionCommand == 0 && !Game::SelectionCommandFlag);
	Unsorted::ArmageddonMode = false;
	selected.Count = 0;

	// A controllable object that is no techno is taken.
	Thing remote(mine);
	remote.Controllable = true;
	Check("select: controllable non-techno", static_cast<ObjectClass &>(remote).Select() && ListIs({&remote}));
	selected.Count = 0;

	// A spawned techno: refused when controllable, not in Armageddon mode.
	Tank spawned(mine, &PlainType());
	ObjectClass & spawnedSlot = spawned;
	spawned.Spawned = true;
	spawned.Controllable = true;
	Check("select: controllable spawned techno", !spawnedSlot.Select() && selected.Count == 0
		&& !spawned.IsSelected);
	Unsorted::ArmageddonMode = true;
	Check("select: the same in Armageddon mode", spawnedSlot.Select() && ListIs({&spawned}));
	Unsorted::ArmageddonMode = false;
	selected.Count = 0;
	spawned.IsSelected = false;
	spawned.Controllable = false;
	Check("select: spawned but not controllable", spawnedSlot.Select() && ListIs({&spawned}));
	selected.Count = 0;

	// A techno being warped out: refused in either mode.
	Tank warped(mine, &PlainType());
	ObjectClass & warpedSlot = warped;
	warped.BeingWarpedOut = true;
	Check("select: warped out", !warpedSlot.Select() && selected.Count == 0 && !warped.IsSelected);
	Unsorted::ArmageddonMode = true;
	Check("select: warped out, Armageddon mode", !warpedSlot.Select() && selected.Count == 0);
	Unsorted::ArmageddonMode = false;
	warped.BeingWarpedOut = false;

	// A building being placed: refused in either mode.
	DisplayClass::Instance.CurrentBuildingType = &PlainType();
	Thing plain(mine);
	Check("select: while placing a building", !static_cast<ObjectClass &>(plain).Select() && selected.Count == 0);
	Check("select: while placing, a techno", !warpedSlot.Select() && selected.Count == 0);
	Unsorted::ArmageddonMode = true;
	Check("select: while placing, Armageddon mode", !static_cast<ObjectClass &>(plain).Select()
		&& selected.Count == 0 && !plain.IsSelected);
	Unsorted::ArmageddonMode = false;
	DisplayClass::Instance.CurrentBuildingType = nullptr;
	Check("select: placing over", warpedSlot.Select() && ListIs({&warped}) && warped.IsSelected);
	selected.Count = 0;
}

void TestSelectOrder()
{
	Globals globals;
	TechnoArrayGuard technos;
	Players players;
	DynamicVectorClass<ObjectClass *> & selected = ObjectClass::CurrentObjects;
	selected.Count = 0;
	HouseClass * const mine = players.Mine.get();

	Thing a(mine);
	Thing b(mine);
	Tank first(mine, &PrimaryType());
	Tank second(mine, &PrimaryType());
	Tank plain(mine, &PlainType());

	Game::LastSelectionCommand = 2;
	Game::SelectionCommandFlag = true;
	Check("order: the first object", static_cast<ObjectClass &>(a).Select() && ListIs({&a}) && a.IsSelected);
	Check("order: the command is reset", Game::LastSelectionCommand == 0 && !Game::SelectionCommandFlag);
	Check("order: appended", static_cast<ObjectClass &>(b).Select() && ListIs({&a, &b}));
	Check("order: HasPrimary goes to the front", static_cast<ObjectClass &>(first).Select()
		&& ListIs({&first, &a, &b}) && first.IsSelected);
	Check("order: and the next one before it", static_cast<ObjectClass &>(second).Select()
		&& ListIs({&second, &first, &a, &b}));
	Check("order: a techno without HasPrimary is appended", static_cast<ObjectClass &>(plain).Select()
		&& ListIs({&second, &first, &a, &b, &plain}));
	Check("order: nobody was deselected", a.IsSelected && b.IsSelected && first.IsSelected && second.IsSelected
		&& plain.IsSelected);

	// HasPrimary into an empty list (nothing to move up).
	MapClass::UnselectAll();
	Check("order: HasPrimary into an empty list", static_cast<ObjectClass &>(first).Select() && ListIs({&first}));
	MapClass::UnselectAll();
}

void TestSelectHouses()
{
	Globals globals;
	TechnoArrayGuard technos;
	Players players;
	DynamicVectorClass<ObjectClass *> & selected = ObjectClass::CurrentObjects;
	BeaconManagerClass & beacons = BeaconManagerClass::Instance;
	selected.Count = 0;
	HouseClass * const mine = players.Mine.get();
	HouseClass * const enemy = players.Enemy.get();

	BeaconClass beacon;
	beacon.Bitfield = 0x3;
	beacons.Beacons[0][0] = &beacon;
	beacons.AllocatedCount = 1;

	Thing a(mine);
	Thing b(mine);
	Thing x(enemy);
	Tank y(enemy, &PrimaryType());

	// Mine, then mine: the selection grows and the beacons keep their bit.
	Check("houses: mine", static_cast<ObjectClass &>(a).Select() && ListIs({&a}));
	Check("houses: mine joins mine", static_cast<ObjectClass &>(b).Select() && ListIs({&a, &b}));
	Check("houses: no deselecting, the beacon stays", beacon.Bitfield == 0x3);

	// The enemy's after mine: the old selection is dropped first.
	Check("houses: the enemy's replaces mine", static_cast<ObjectClass &>(x).Select() && ListIs({&x})
		&& !a.IsSelected && !b.IsSelected && x.IsSelected);
	Check("houses: the beacons were deselected", beacon.Bitfield == 0x1);

	// The enemy's after the enemy's: the answers agree, but the first is
	// not the player's.
	Check("houses: the enemy's replaces the enemy's", static_cast<ObjectClass &>(y).Select() && ListIs({&y})
		&& !x.IsSelected && y.IsSelected);

	// Mine after the enemy's.
	Check("houses: mine replaces the enemy's", static_cast<ObjectClass &>(a).Select() && ListIs({&a})
		&& !y.IsSelected && a.IsSelected);

	// Only the FIRST selected object's house is looked at: a stale enemy
	// entry further down does not drop the selection.
	selected.AddItem(&x);
	x.IsSelected = true;
	Check("houses: only the first entry counts", static_cast<ObjectClass &>(b).Select() && ListIs({&a, &x, &b}));
	MapClass::UnselectAll();
}

void TestSelectFullList()
{
	Globals globals;
	TechnoArrayGuard technos;
	Players players;
	DynamicVectorClass<ObjectClass *> & selected = ObjectClass::CurrentObjects;
	HouseClass * const mine = players.Mine.get();

	// The list on a two-entry block of the test's: it cannot grow (not its
	// own storage, capacity not zero).
	ObjectClass ** const oldItems = selected.Items;
	int const oldCapacity = selected.Capacity;
	bool const oldAllocated = selected.IsAllocated;
	int const oldIncrement = selected.CapacityIncrement;
	ObjectClass * block[2] = {nullptr, nullptr};
	selected.Items = block;
	selected.Capacity = 2;
	selected.IsAllocated = false;
	selected.Count = 0;

	Thing a(mine);
	Thing b(mine);
	Thing c(mine);
	Tank primary(mine, &PrimaryType());
	Check("full: two fit", static_cast<ObjectClass &>(a).Select() && static_cast<ObjectClass &>(b).Select()
		&& ListIs({&a, &b}));
	Game::LastSelectionCommand = 4;
	// Quirk: flagged selected and answered true without being listed.
	Check("full: the third is not listed", static_cast<ObjectClass &>(c).Select() && ListIs({&a, &b}));
	Check("full: but flagged", c.IsSelected && Game::LastSelectionCommand == 0);
	Check("full: the same at the front", static_cast<ObjectClass &>(primary).Select() && ListIs({&a, &b})
		&& primary.IsSelected && block[0] == &a && block[1] == &b);

	// Owned storage with an increment of zero cannot grow either.
	selected.IsAllocated = true;
	selected.CapacityIncrement = 0;
	primary.IsSelected = false;
	Check("full: no increment", static_cast<ObjectClass &>(primary).Select() && ListIs({&a, &b})
		&& primary.IsSelected);

	// No storage at all: the list gets a block of CapacityIncrement entries
	// (through SetCapacity) and the techno goes in front.
	selected.Items = nullptr;
	selected.Capacity = 0;
	selected.IsAllocated = false;
	selected.Count = 0;
	selected.CapacityIncrement = 3;
	primary.IsSelected = false;
	a.IsSelected = false;
	Check("full: grown from nothing", static_cast<ObjectClass &>(primary).Select() && ListIs({&primary})
		&& selected.Capacity == 3 && selected.IsAllocated);
	Check("full: the next behind it", static_cast<ObjectClass &>(a).Select() && ListIs({&primary, &a}));
	selected.Clear(); // frees the block the list made

	selected.Items = oldItems;
	selected.Capacity = oldCapacity;
	selected.IsAllocated = oldAllocated;
	selected.CapacityIncrement = oldIncrement;
	selected.Count = 0;
}

} // namespace

int main()
{
	TestUnselectAll();
	TestSelectRefusals();
	TestSelectOrder();
	TestSelectHouses();
	TestSelectFullList();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
