// Wave 27, batch 21: the vehicle's destructor (UnitClass::~UnitClass
// 0x735780) and its deleting form (0x746E80: 0x735780, then the block freed
// on bit 0). Expected values by hand from the disassembly:
//  - an ElectricBolt (+0x6DC) is let go (0x4C2C10 on it: its owner's link
//    and its owner cleared) and +0x6DC nulled;
//  - in a running game (0xA8E9A0) with a Type (+0x6C4): the owner's
//    CanBuild (0x4F7870 with 0, 0) asked (RecheckTechTree +0x1FC set only
//    on -1); a Team (+0x5D4) told (0x6EA870) and nulled; the owner's
//    RemoveTracking (0x4FF550: OwnedUnits down); outside a scenario's set-up
//    (0xA8E7AC 0) the passengers (+0x114, count +0x118) taken off one by
//    one and deleted (slot 8 with 1); FootClass::Limbo (0x4DB260) and, when
//    it answers true, the flag dropped;
//  - always: announced (0x7258D0 with 1: the object list hears it while it
//    is still in Array), Array's slot 4 finds it and the items after it
//    move down, TargetIndex (0xB0E840) loses its id (0x410220 on the
//    interface at +4), IsAlive cleared, FootClass's destructor.
// Not reached here: CanBuild answering -1 (the build limit) and a team.
// VERIFIES 0x735780
// VERIFIES 0x746E80
#include "fakes.h"
#include "w12a_typerules.h"

#include "ebolt/ebolt.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "object/pointerexpirednotification.h"
#include "target/targetindex.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <new>
#include <string>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

int deletedPassengers = 0;
int deletionOrder[4] = {};

struct Passenger : FakeUnit
{
	explicit Passenger(int tag) : Tag(tag) {}
	~Passenger() override
	{
		if (deletedPassengers < 4) {
			deletionOrder[deletedPassengers] = Tag;
		}
		++deletedPassengers;
	}
	int Tag;
};

// Hears the object list; notes whether the dying unit was still listed
// and indexed then.
class Listener : public AbstractClass
{
public:
	Listener() { PointerExpiredNotification::NotifyInvalidObject.Array.AddItem(this); }
	~Listener() override
	{
		DynamicVectorClass<AbstractClass *> & list = PointerExpiredNotification::NotifyInvalidObject.Array;
		int const index = list.FindItemIndex(this);
		if (index != -1) {
			list.RemoveItem(index);
		}
	}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		if (object != Watched) {
			return;
		}
		++Heard;
		Removed = removed;
		StillListed = UnitClass::Array.FindItemIndex(static_cast<UnitClass *>(object)) != -1;
		StillIndexed = TargetIndex.Is_Present(object->Fetch_ID());
	}
	AbstractClass * Watched = nullptr;
	int Heard = 0;
	bool Removed = false;
	bool StillListed = false;
	bool StillIndexed = false;
};

FakeUnit * Listed(int id)
{
	FakeUnit * const unit = new FakeUnit;
	unit->UniqueID = id;
	UnitClass::Array.AddItem(unit);
	TargetIndex.Add_Index(unit->Fetch_ID(), unit);
	return unit;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static HouseTypeClass country;
	static HouseClass owner;
	owner.Type = &country;
	static UnitTypeClass type;
	type.ArrayIndex = 0;
	Listener listener;
	int const before = UnitClass::Array.Count;

	FakeUnit * const u1 = Listed(0x7001);
	FakeUnit * const u2 = Listed(0x7002);
	FakeUnit * const u3 = Listed(0x7003);

	// Not in a game: the bolt let go, announced, out of both lists; the
	// owner not asked, the passengers kept.
	Game::IsActive = false;
	EBolt bolt;
	bolt.Owner = u2;
	u2->ElectricBolt = &bolt;
	u2->Type = &type;
	u2->Owner = &owner;
	owner.OwnedUnits = 5;
	Passenger * const kept = new Passenger(9);
	u2->Passengers.AddPassenger(kept);
	listener.Watched = u2;
	delete u2;
	Check("no game: the bolt let go", bolt.Owner == nullptr);
	Check("no game: announced as removed while listed and indexed", listener.Heard == 1 && listener.Removed
		&& listener.StillListed && listener.StillIndexed);
	Check("no game: the others move down", UnitClass::Array.Count == before + 2 && UnitClass::Array.Items[before] == u1
		&& UnitClass::Array.Items[before + 1] == u3);
	Check("no game: the id gone, the others kept", !TargetIndex.Is_Present(0x7002) && TargetIndex.Is_Present(0x7001)
		&& TargetIndex.Is_Present(0x7003));
	Check("no game: the owner not told, the passenger kept", owner.OwnedUnits == 5 && deletedPassengers == 0);
	kept->Transporter = nullptr;
	delete kept;
	deletedPassengers = 0;

	// In a game, outside the set-up: the owner counts it down, the
	// passengers deleted first to last; no tech tree recheck (CanBuild did
	// not answer -1).
	Game::IsActive = true;
	Unsorted::ScenarioInit = 0;
	u3->Type = &type;
	u3->Owner = &owner;
	u3->InLimbo = true; // FootClass::Limbo answers false: no flag
	u3->Passengers.AddPassenger(new Passenger(1));
	u3->Passengers.AddPassenger(new Passenger(2));
	int const order0 = u3->Passengers.FirstPassenger != nullptr ? static_cast<Passenger *>(u3->Passengers.FirstPassenger)->Tag : 0;
	// The list (+0x118) is followed, not the count (+0x114), which is
	// left wrong here (12-09: the conversion had followed the count).
	u3->Passengers.NumPassengers = 0;
	owner.RecheckTechTree = false;
	listener.Watched = u3;
	listener.Heard = 0;
	delete u3;
	Check("game: the owner counts it down", owner.OwnedUnits == 4 && !owner.RecheckTechTree);
	Check("game: both passengers deleted, first first, the count aside", deletedPassengers == 2 && deletionOrder[0] == order0
		&& deletionOrder[1] == 3 - order0);
	Check("game: announced and gone", listener.Heard == 1 && UnitClass::Array.Count == before + 1
		&& !TargetIndex.Is_Present(0x7003));

	// In a game during the set-up: the passengers kept.
	deletedPassengers = 0;
	Unsorted::ScenarioInit = 1;
	u1->Type = &type;
	u1->Owner = &owner;
	u1->InLimbo = true;
	Passenger * const setUp = new Passenger(5);
	u1->Passengers.AddPassenger(setUp);
	delete u1;
	Check("set-up: the owner counts it down, the passenger kept", owner.OwnedUnits == 3 && deletedPassengers == 0);
	Check("set-up: gone", UnitClass::Array.Count == before && !TargetIndex.Is_Present(0x7001));
	Game::IsActive = false;
	Unsorted::ScenarioInit = 0;
	setUp->Transporter = nullptr;
	delete setUp;

	// The non-deleting destructor in place, in a game without a type: the
	// owner (null) is not read.
	Game::IsActive = true;
	alignas(FakeUnit) static unsigned char storage[sizeof(FakeUnit)];
	FakeUnit * const placed = new (storage) FakeUnit;
	placed->UniqueID = 0x7004;
	UnitClass::Array.AddItem(placed);
	TargetIndex.Add_Index(placed->Fetch_ID(), placed);
	listener.Watched = placed;
	listener.Heard = 0;
	placed->~FakeUnit();
	Game::IsActive = false;
	Check("in place, no type: announced and gone", listener.Heard == 1 && UnitClass::Array.Count == before
		&& !TargetIndex.Is_Present(0x7004));

	if (failures == 0) {
		std::printf("w27b21 unit destructor: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
