// The house's destructor and its deleting form, the house array's
// RemoveItem and the unit tracker's empty destructor (wave 17a,
// foundation pass). Expected values by hand from the disassembly: the
// fakes log their deaths in order, the lists are looked at afterwards.
//
// VERIFIES 0x4F7140
// VERIFIES 0x50E380
// VERIFIES 0x510820
// VERIFIES 0x749010
#include "game/globals.h"
#include "house/houseclass.h"
#include "house/unittrackerclass.h"
#include "map/waypointpathclass.h"
#include "object/pointerexpirednotification.h"
#include "platform/com.h"
#include "runtime/fixes.h"
#include "super/superclass.h"
#include "trigger/tagclass.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::string Order; // one letter per death or release
HouseClass const * Dying = nullptr;

// A planning path that notes whether the house's type was already cleared.
struct Path : WaypointPathClass
{
	~Path() override
	{
		Order += 'p';
		TypeCleared = Dying->Type == nullptr;
	}
	static bool TypeCleared;
};
bool Path::TypeCleared = false;

struct Super : SuperClass
{
	~Super() override
	{
		Order += 's';
		ListKept = Dying->Supers.Count == 3; // the list is cleared after the loop
	}
	static bool ListKept;
};
bool Super::ListKept = false;

struct Tag : TagClass
{
	~Tag() override { Order += 't'; }
};

struct OutsideAI : IAIHouse
{
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const &, void ** out) override
	{
		*out = nullptr;
		return static_cast<long>(0x80004002u);
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return 2; }
	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		Order += 'a';
		++Releases;
		return 0;
	}
	void OPENYR_SYSTEM_CALL Link_House(void *) const override {}
	void OPENYR_SYSTEM_CALL AI(int *) override {}
	int Releases = 0;
};

// A connection point holding `References` references.
struct Point : IConnectionPoint
{
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const &, void ** out) override
	{
		*out = nullptr;
		return static_cast<long>(0x80004002u);
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return ++References; }
	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		Order += 'c';
		++Releases;
		return References > 0 ? --References : 0;
	}
	long OPENYR_SYSTEM_CALL GetConnectionInterface(ClassID *) override { return 0; }
	unsigned long References = 1;
	int Releases = 0;
};

// Something to fill the lists around the house.
struct Other : AbstractClass
{
	AbstractType WhatAmI() const override { return AbstractType::None; }
	int GetArrayIndex() const override { return 0; }
};

DynamicVectorClass<AbstractClass *> & List(PointerExpiredNotification & list)
{
	return list.Array;
}

bool Holds(PointerExpiredNotification & list, void const * object)
{
	for (int i = 0; i < list.Array.Count; ++i) {
		if (static_cast<void const *>(list.Array.Items[i]) == object) {
			return true;
		}
	}
	return false;
}

void TestDestructor()
{
	bool const savedActive = Game::IsActive;
	Game::IsActive = true;
	Order.clear();

	HouseClass * const house = new HouseClass();
	Dying = house;
	house->Type = reinterpret_cast<HouseTypeClass *>(0x1234); // only compared
	house->PlanningPaths[3] = new Path;
	house->PlanningPaths[7] = new Path;
	int const paths = WaypointPathClass::Array.Count;
	house->Supers.AddItem(new Super);
	house->Supers.AddItem(nullptr);
	house->Supers.AddItem(new Super);
	OutsideAI ai;
	house->AIGeneral = &ai;
	// Two tags, the house listed for tags: each dying tag takes itself out.
	house->RelatedTags.AddItem(new Tag);
	house->RelatedTags.AddItem(new Tag);
	house->StartingUnits.AddItem(new StartingTechnoStruct{nullptr, CellStruct{1, 2}});
	house->StartingUnits.AddItem(new StartingTechnoStruct{nullptr, CellStruct{3, 4}});
	Point three;
	three.References = 3;
	Point one;
	house->WaypointPath.AddItem(&three);
	if constexpr (Fixes::Enabled) {
		house->WaypointPath.AddItem(nullptr); // passed over (HouseReleaseNullPoint; the executable faults)
	}
	house->WaypointPath.AddItem(&one);
	house->unknown_1607C = &one;

	// The five lists the house leaves, with others around it; the team
	// list (not one of them) keeps it.
	Other before;
	Other after;
	PointerExpiredNotification * const lists[] = {&PointerExpiredNotification::NotifyInvalidType,
		&PointerExpiredNotification::NotifyInvalidFactory, &PointerExpiredNotification::NotifyInvalidWaypoint,
		&PointerExpiredNotification::NotifyInvalidTag, &PointerExpiredNotification::NotifyInvalidObject};
	int counts[5] = {};
	for (int i = 0; i < 5; ++i) {
		List(*lists[i]).AddItem(&before);
		List(*lists[i]).AddItem(house);
		List(*lists[i]).AddItem(&after);
		counts[i] = lists[i]->Array.Count;
	}
	List(PointerExpiredNotification::NotifyInvalidTeam).AddItem(house);

	HouseClass::Unknown_89C374 = house;
	HouseClass * array[4] = {reinterpret_cast<HouseClass *>(0x10), house, reinterpret_cast<HouseClass *>(0x30),
		reinterpret_cast<HouseClass *>(0x40)};
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = array;
	HouseClass::ArrayCount = 4;

	delete static_cast<AbstractClass *>(house); // slot 8: the deleting form

	Check("the order: paths, superweapons, the AI, tags, connection points", Order == "ppssattcccc");
	Check("Type cleared before the paths", Path::TypeCleared);
	Check("the paths gone from their array", WaypointPathClass::Array.Count == paths - 2);
	Check("the superweapons deleted before the list is cleared", Super::ListKept);
	Check("the AI released once", ai.Releases == 1);
	Check("each connection point released until it lets go", three.Releases == 3 && three.References == 0
		&& one.Releases == 1 && one.References == 0);
	bool left = true;
	for (int i = 0; i < 5; ++i) {
		left = left && !Holds(*lists[i], house) && lists[i]->Array.Count == counts[i] - 1
			&& lists[i]->Array.Items[0] == &before && lists[i]->Array.Items[1] == &after;
	}
	Check("out of the type, factory, waypoint, tag and object lists", left);
	Check("still in the team list", Holds(PointerExpiredNotification::NotifyInvalidTeam, house));
	Check("0x89C374 cleared", HouseClass::Unknown_89C374 == nullptr);
	Check("out of the house array (0x510820)", HouseClass::ArrayCount == 3
		&& array[0] == reinterpret_cast<HouseClass *>(0x10) && array[1] == reinterpret_cast<HouseClass *>(0x30)
		&& array[2] == reinterpret_cast<HouseClass *>(0x40) && array[3] == reinterpret_cast<HouseClass *>(0x40));

	// Tidy up: the team list's stale entry, the other lists' fillers.
	PointerExpiredNotification::NotifyInvalidTeam.Array.RemoveItem(
		PointerExpiredNotification::NotifyInvalidTeam.Array.Count - 1);
	for (PointerExpiredNotification * list : lists) {
		list->Array.RemoveItem(list->Array.Count - 1);
		list->Array.RemoveItem(list->Array.Count - 1);
	}
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	Game::IsActive = savedActive;
}

// Out of a game the AI is kept; a house listed nowhere. With the fixes it
// holds a null tag and a tag: the guard (HouseTagsFrontStays) takes each
// front entry out itself (the executable goes round forever on them).
void TestQuietHouse()
{
	bool const savedActive = Game::IsActive;
	Game::IsActive = false;
	Order.clear();

	HouseClass * const house = new HouseClass();
	Dying = house;
	OutsideAI ai;
	house->AIGeneral = &ai;
	if constexpr (Fixes::Enabled) {
		house->RelatedTags.AddItem(nullptr);
		house->RelatedTags.AddItem(new Tag);
	}
	HouseClass * const other = reinterpret_cast<HouseClass *>(0x50);
	HouseClass::Unknown_89C374 = other;
	HouseClass * array[2] = {other, other};
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = array;
	HouseClass::ArrayCount = 2;
	int const types = PointerExpiredNotification::NotifyInvalidType.Array.Count;

	house->~HouseClass(); // 0x4F7140 alone
	::operator delete(static_cast<void *>(house));

	Check("quiet: the AI not released out of a game", ai.Releases == 0);
	Check("quiet: the tag deleted though nobody took it out", Order == (Fixes::Enabled ? "t" : ""));
	Check("quiet: another house in 0x89C374 kept", HouseClass::Unknown_89C374 == other);
	Check("quiet: the array as it was", HouseClass::ArrayCount == 2 && array[0] == other && array[1] == other);
	Check("quiet: the lists as they were", PointerExpiredNotification::NotifyInvalidType.Array.Count == types);
	HouseClass::Unknown_89C374 = nullptr;
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	Game::IsActive = savedActive;
}

// 0x510820 as the template: only the upper bound is tested.
void TestRemoveItem()
{
	DynamicVectorClass<HouseClass *> houses;
	HouseClass * const a = reinterpret_cast<HouseClass *>(0x10);
	HouseClass * const b = reinterpret_cast<HouseClass *>(0x20);
	HouseClass * const c = reinterpret_cast<HouseClass *>(0x30);
	houses.AddItem(a);
	houses.AddItem(b);
	houses.AddItem(c);
	Check("remove: the count is too far", !houses.RemoveItem(3) && houses.Count == 3);
	Check("remove: the first", houses.RemoveItem(0) && houses.Count == 2 && houses.Items[0] == b
		&& houses.Items[1] == c && houses.Items[2] == c);
	Check("remove: the last", houses.RemoveItem(1) && houses.Count == 1 && houses.Items[0] == b);
}

// 0x749010 is a lone ret: the tracker's words stay.
void TestTrackerDestructor()
{
	alignas(UnitTrackerClass) unsigned char block[sizeof(UnitTrackerClass)];
	UnitTrackerClass * const tracker = new (block) UnitTrackerClass;
	tracker->IncrementUnitCount(5);
	unsigned char before[sizeof block];
	std::memcpy(before, block, sizeof block);
	tracker->~UnitTrackerClass();
	Check("the tracker's destructor writes nothing", std::memcmp(before, block, sizeof block) == 0);
}

} // namespace

int main()
{
	TestDestructor();
	TestQuietHouse();
	TestRemoveItem();
	TestTrackerDestructor();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w17a_housedestroy: all passed\n");
	return 0;
}
