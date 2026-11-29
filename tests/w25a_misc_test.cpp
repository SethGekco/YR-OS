// The small wave 25a conversions: the scheme entries' != (reached only
// under Fixes: the == it negates is `jmp $` in the executable), the house's
// Get_Application, the selection walks, the sidebar tab getters, the
// vector instantiations of the team types, the AI trigger distribution and
// the wave's cells, the no-init constructors that keep the loaded words,
// the surfaces' and the preview's deleting destructors, the score object's
// constructor, the INI section list's deleting destructor and the
// warheads' FindOrAllocateIndex. Expected values by hand from the
// disassembly.
// VERIFIES 0x4F4D90
// VERIFIES 0x4F6930
// VERIFIES 0x732110
// VERIFIES 0x732190
// VERIFIES 0x7321D0
// VERIFIES 0x7342A0
// VERIFIES 0x7342B0
// VERIFIES 0x6F2230
// VERIFIES 0x6F2780
// VERIFIES 0x6F25E0
// VERIFIES 0x6F27F0
// VERIFIES 0x7632D0
// VERIFIES 0x717BC0
// VERIFIES 0x717BD0
// VERIFIES 0x717BE0
// VERIFIES 0x717BF0
// VERIFIES 0x426620
// VERIFIES 0x65A7E0
// VERIFIES 0x771F00
// VERIFIES 0x4115A0
// VERIFIES 0x4115D0
// VERIFIES 0x5BB560
// VERIFIES 0x6C8E70
// VERIFIES 0x40E4C0
// VERIFIES 0x40F510
#include "fakes.h"

#include "convert/colorscheme.h"
#include "game/applicationclass.h"
#include "game/globals.h"
#include "game/selectionwalk.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "runtime/discretedistributionclass.h"
#include "runtime/fixes.h"
#include "runtime/hashstring.h"
#include "runtime/hashtable.h"
#include "runtime/list.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "scenario/previewclass.h"
#include "score/scoreclass.h"
#include "techno/technoclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

namespace {

bool Watching = false;
void * Freed[16];
int FreedCount = 0;

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (Watching && block != nullptr && FreedCount < 16) {
		Freed[FreedCount++] = block;
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void Watch()
{
	FreedCount = 0;
	Watching = true;
}

bool FreedOnly(void const * block)
{
	Watching = false;
	return FreedCount == 1 && Freed[0] == block;
}

void TestSchemeEntries()
{
	using Entry = HashObject<HashString, SchemeNode *>;
	if constexpr (Fixes::Enabled) {
		// Only under Fixes does the entries' == return; != negates it.
		Entry left[1];
		Entry right[1];
		VectorClass<Entry> a(1, left); // the keys emptied
		VectorClass<Entry> b(1, right);
		std::strcpy(left[0].Key.Text, "Gold");
		std::strcpy(right[0].Key.Text, "Gold");
		Check("scheme !=: the same keys", a == b);
		std::strcpy(right[0].Key.Text, "Blue");
		Check("scheme !=: other keys", !(a == b));
	}
}

void TestApplication()
{
	HouseClass & house = *new HouseClass;
	Check("house: the application", house.Get_Application() == &Game::Application);
}

int Seen[4];
int SeenCount = 0;

void Record(ObjectClass * object, std::intptr_t argument)
{
	if (SeenCount < 4) {
		Seen[SeenCount++] = *reinterpret_cast<int *>(object) + static_cast<int>(argument);
	}
}

bool Above(ObjectClass * object, std::intptr_t argument)
{
	++SeenCount;
	return *reinterpret_cast<int *>(object) > argument;
}

void TestWalks()
{
	// The objects are only handed to the callbacks: plain ints stand in.
	int values[3] = {5, 7, 9};
	ObjectClass * items[3];
	for (int i = 0; i < 3; ++i) {
		items[i] = reinterpret_cast<ObjectClass *>(&values[i]);
	}
	DynamicVectorClass<ObjectClass *> list(3, items);
	list.Count = 3;

	Game::For_Each_Object(list, &Record, 100);
	Check("for each: every object in order", SeenCount == 3 && Seen[0] == 105 && Seen[1] == 107 && Seen[2] == 109);

	SeenCount = 0;
	Check("all: every one above 4", Game::All_Objects(list, &Above, 4) && SeenCount == 3);
	SeenCount = 0;
	Check("all: stops at the first not above 5", !Game::All_Objects(list, &Above, 5) && SeenCount == 1);
	SeenCount = 0;
	Check("any: stops at the first above 6", Game::Any_Object(list, &Above, 6) && SeenCount == 2);
	SeenCount = 0;
	Check("any: none above 9", !Game::Any_Object(list, &Above, 9) && SeenCount == 3);
	list.Count = 0;
	SeenCount = 0;
	Check("empty: all true, any false", Game::All_Objects(list, &Above, 0) && !Game::Any_Object(list, &Above, 0)
		&& SeenCount == 0);
}

void TestTabObjects()
{
	TechnoClass * const first = reinterpret_cast<TechnoClass *>(0x1000);
	TechnoClass * const second = reinterpret_cast<TechnoClass *>(0x2000);
	TechnoClass::SidebarTabObjects[0] = first;
	TechnoClass::SidebarTabObjects[1] = second;
	Check("tab objects: the structure tab's", TechnoClass::GetStructureTabObject() == first);
	Check("tab objects: the defense tab's", TechnoClass::GetDefenseTabObject() == second);
	TechnoClass::SidebarTabObjects[0] = nullptr;
	TechnoClass::SidebarTabObjects[1] = nullptr;
}

void TestVectors()
{
	// The team types' constructor: a block of its own, or the caller's.
	DynamicVectorClass<TeamTypeClass const *> owned(3, nullptr);
	Check("team types: a block of its own", owned.Items != nullptr && owned.Capacity == 3 && owned.IsAllocated
		&& owned.IsInitialized && owned.Count == 0 && owned.CapacityIncrement == 10);
	TeamTypeClass const * block[2] = {reinterpret_cast<TeamTypeClass const *>(0x10),
		reinterpret_cast<TeamTypeClass const *>(0x20)};
	DynamicVectorClass<TeamTypeClass const *> given(2, block);
	Check("team types: the caller's block", given.Items == block && given.Capacity == 2 && !given.IsAllocated
		&& given.Count == 0 && given.CapacityIncrement == 10);

	// The assignment: the other's capacity and a copy of its items in a
	// block of its own.
	VectorClass<TeamTypeClass const *> & target = owned;
	target = given;
	Check("team types: assigned", target.Capacity == 2 && target.Items != block && target.IsAllocated
		&& target.Items[0] == block[0] && target.Items[1] == block[1]);

	// The AI trigger distribution: a new block of elements counts as owned;
	// AddItem grows by the increment.
	VectorClass<AITriggerTypeDistributionObject> weights(2, nullptr);
	Check("distribution: a block of its own", weights.Items != nullptr && weights.Capacity == 2 && weights.IsAllocated
		&& weights.Items[0].Weight == 0 && weights.Items[1].Weight == 0);
	DynamicVectorClass<AITriggerTypeDistributionObject> list;
	AITriggerTypeDistributionObject item;
	item.Value = reinterpret_cast<AITriggerTypeClass *>(0x30);
	item.Weight = 7;
	Check("distribution: added", list.AddItem(item) && list.Count == 1 && list.Capacity == 10
		&& list.Items[0].Value == item.Value && list.Items[0].Weight == 7);

	// The wave's cells: 0 and null, no storage.
	DynamicVectorClass<CellClass *> cells(0, nullptr);
	Check("wave cells: empty", cells.Items == nullptr && cells.Capacity == 0 && cells.IsInitialized
		&& !cells.IsAllocated && cells.Count == 0 && cells.CapacityIncrement == 10);
}

template<class T>
bool KeptAfterNoInit(T value)
{
	T items[2] = {value, value};
	DynamicVectorClass<T> list(2, items);
	list.Count = 1;
	list.CapacityIncrement = 7;
	list.ConstructNoInit();
	return list.Items == items && list.Capacity == 2 && list.Count == 1 && list.CapacityIncrement == 7
		&& list.Items[0] == value;
}

void TestNoInit()
{
	Check("no-init: the voxel animation types' list",
		KeptAfterNoInit(reinterpret_cast<VoxelAnimTypeClass const *>(0x40)));
	Check("no-init: the ints' list", KeptAfterNoInit(41));
	Check("no-init: the building types' list", KeptAfterNoInit(reinterpret_cast<BuildingTypeClass const *>(0x50)));
	Check("no-init: the animation types' list", KeptAfterNoInit(reinterpret_cast<AnimTypeClass const *>(0x60)));

	CDTimerClass timer;
	timer.StartTime = 3;
	timer.Clock = 4;
	timer.TimeLeft = 5;
	timer.ConstructNoInit();
	Check("no-init: the timer's words kept", timer.StartTime == 3 && timer.Clock == 4 && timer.TimeLeft == 5);

	static FakeRadio radio;
	TechnoClass * const link = reinterpret_cast<TechnoClass *>(0x70);
	TechnoClass ** const links = radio.RadioLinks.Items;
	int const capacity = radio.RadioLinks.Capacity;
	if (capacity > 0) {
		links[0] = link;
	}
	radio.RadioClass::ConstructNoInit();
	Check("no-init: the radio's links kept", radio.RadioLinks.Items == links && radio.RadioLinks.Capacity == capacity
		&& (capacity == 0 || links[0] == link));
	if (capacity > 0) {
		links[0] = nullptr;
	}

	WeaponTypeClass & weapon = *new WeaponTypeClass;
	weapon.Damage = 77;
	weapon.UIName = nullptr;
	weapon.WeaponTypeClass::ConstructNoInit();
	Check("no-init: the weapon's UI name resolved (no label: empty)", weapon.UIName != nullptr && weapon.UIName[0] == 0);
	Check("no-init: the weapon's words kept", weapon.Damage == 77);
}

struct TestSurface final : XSurface
{
	TestSurface() : XSurface(2, 2) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
};

void TestDeletes()
{
	Surface * const surface = new TestSurface;
	Watch();
	delete surface;
	Check("surface: the block freed", FreedOnly(surface));

	PreviewClass * const preview = new PreviewClass;
	Watch();
	delete preview;
	Check("preview: the block freed, no picture", FreedOnly(preview));

	alignas(ScoreClass) unsigned char storage[sizeof(ScoreClass)];
	std::memset(storage, 0xAB, sizeof(storage));
	ScoreClass * const score = new (storage) ScoreClass();
	Check("score: nothing set", score == reinterpret_cast<ScoreClass *>(storage) && storage[0] == 0xAB);

	// The section list: every node still in it is taken out (not
	// deleted), then the block freed.
	auto * const sections = new List<INIClass::INISection>;
	GenericNode first;
	GenericNode second;
	sections->AddTail(&first);
	sections->AddTail(&second);
	Check("sections: two linked", sections->FirstLink() == &first && first.Next() == &second);
	Watch();
	delete sections;
	Check("sections: the block freed", FreedOnly(sections));
	Check("sections: the nodes taken out", first.NextNode == nullptr && first.PrevNode == nullptr
		&& second.NextNode == nullptr && second.PrevNode == nullptr);
}

void TestWarheadIndex()
{
	WarheadTypeClass & ap = *new WarheadTypeClass;
	WarheadTypeClass & he = *new WarheadTypeClass;
	std::strcpy(ap.ID, "AP");
	std::strcpy(he.ID, "HE");
	WarheadTypeClass::Array.AddItem(&ap);
	WarheadTypeClass::Array.AddItem(&he);
	Check("warhead index: <none>", WarheadTypeClass::FindOrAllocateIndex("<NONE>") == -1);
	Check("warhead index: none", WarheadTypeClass::FindOrAllocateIndex("None") == -1);
	Check("warhead index: found, any case", WarheadTypeClass::FindOrAllocateIndex("ap") == 0
		&& WarheadTypeClass::FindOrAllocateIndex("He") == 1 && WarheadTypeClass::Array.Count == 2);
	int const made = WarheadTypeClass::FindOrAllocateIndex("Fresh");
	Check("warhead index: made and found", made == 2 && WarheadTypeClass::Array.Count == 3
		&& std::strcmp(WarheadTypeClass::Array.Items[2]->ID, "Fresh") == 0);
	Check("warhead index: found again", WarheadTypeClass::FindOrAllocateIndex("FRESH") == 2
		&& WarheadTypeClass::Array.Count == 3);
}

} // namespace

int main()
{
	TestSchemeEntries();
	TestApplication();
	TestWalks();
	TestTabObjects();
	TestVectors();
	TestNoInit();
	TestDeletes();
	TestWarheadIndex();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
