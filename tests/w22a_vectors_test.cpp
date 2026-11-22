// The vector instantiations owed from wave 21b (wave 22a foundation): the
// bool vectors (HouseClass's), the HWND vectors (UI::ModelessDialogs',
// the void * instantiation), the copy constructors of the TeamTypeClass,
// AircraftTypeClass, InfantryTypeClass and MPlayerScoreType pointer lists,
// AddItem of the cell, mission and building-type distribution lists, and
// the building-type distribution list's constructor. Each is a template
// body of runtime/vectorclass.h (the distribution's constructor its own,
// runtime/discretedistributionclass.cpp). Expected values by hand from
// the templates' disassembly.
// VERIFIES 0x50F9A0
// VERIFIES 0x50F9E0
// VERIFIES 0x50FB20
// VERIFIES 0x50FAC0
// VERIFIES 0x50FBD0
// VERIFIES 0x50FB00
// VERIFIES 0x50E730
// VERIFIES 0x50E750
// VERIFIES 0x50E830
// VERIFIES 0x5137D0
// VERIFIES 0x513860
// VERIFIES 0x5C4F30
// VERIFIES 0x589C50
// VERIFIES 0x5EEE40
// VERIFIES 0x50FF50
// VERIFIES 0x510970
// VERIFIES 0x5D5080
// VERIFIES 0x5D50B0
// VERIFIES 0x5D50D0
// VERIFIES 0x5D5150
// VERIFIES 0x5D5190
// VERIFIES 0x5D5240
// VERIFIES 0x5D5270
// VERIFIES 0x5D52B0
// VERIFIES 0x5D52D0
// VERIFIES 0x5D5380
// VERIFIES 0x5D56E0
// VERIFIES 0x5D5730
#include "runtime/discretedistributionclass.h"
#include "runtime/vectorclass.h"
#include "runtime/structures.h"

#include <cstdio>

class AircraftTypeClass;
class InfantryTypeClass;
class MPlayerScoreType;
class MultiMission;
class TeamTypeClass;

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestBool()
{
	DynamicVectorClass<bool> flags;
	Check("bool: grows by 10", flags.AddItem(true) && flags.Capacity == 10 && flags.Count == 1 && flags.IsAllocated);
	flags.AddItem(false);
	flags.AddItem(true);
	Check("bool: items", flags.GetItem(0) && !flags.GetItem(1) && flags.GetItem(2));
	Check("bool: dynamic FindItemIndex over Count", flags.FindItemIndex(false) == 1 && flags.FindItemIndex(true) == 0);
	// VectorClass's FindItemIndex reads the whole capacity (the rest is
	// whatever the block held: set it).
	for (int i = 3; i < flags.Capacity; ++i) {
		flags.Items[i] = true;
	}
	Check("bool: FindItemIndex over Capacity", flags.VectorClass<bool>::FindItemIndex(false) == 1);
	Check("bool: GetItemIndex", flags.GetItemIndex(&flags.Items[2]) == 2);
	flags.IsInitialized = false;
	Check("bool: not initialized, index 0", flags.GetItemIndex(&flags.Items[2]) == 0
		&& flags.VectorClass<bool>::FindItemIndex(false) == 0);
	flags.IsInitialized = true;
	// operator== compares Capacity, then each element of it.
	DynamicVectorClass<bool> other;
	other.SetCapacity(10, nullptr);
	for (int i = 0; i < 10; ++i) {
		other.Items[i] = flags.Items[i];
	}
	Check("bool: equal", flags.VectorClass<bool>::operator==(other));
	other.Items[9] = false;
	Check("bool: one differs", !flags.VectorClass<bool>::operator==(other));
	other.SetCapacity(4, nullptr);
	Check("bool: capacities differ", !flags.VectorClass<bool>::operator==(other));
	// SetCapacity: smaller keeps the first items and cuts Count; VectorClass's
	// leaves Count.
	Check("bool: dynamic SetCapacity 2", flags.SetCapacity(2, nullptr) && flags.Capacity == 2 && flags.Count == 2
		&& flags.Items[0] && !flags.Items[1]);
	Check("bool: VectorClass SetCapacity 5", flags.VectorClass<bool>::SetCapacity(5, nullptr) && flags.Capacity == 5
		&& flags.Count == 2 && flags.Items[0]);
	bool own[3] = {false, true, false};
	Check("bool: a caller's block", flags.SetCapacity(3, own) && flags.Items == own && !flags.IsAllocated
		&& own[0] && !own[1]);
	flags.Clear();
}

void TestHandles()
{
	char a = 0;
	char b = 0;
	char c = 0;
	DynamicVectorClass<void *> * const windows = new DynamicVectorClass<void *>;
	windows->AddItem(&a);
	windows->AddItem(&b);
	Check("hwnd: added", windows->Count == 2 && windows->GetItem(1) == &b);
	Check("hwnd: FindItemIndex", windows->FindItemIndex(&b) == 1 && windows->FindItemIndex(&c) == -1);
	Check("hwnd: GetItemIndex", windows->GetItemIndex(&windows->Items[1]) == 1);
	DynamicVectorClass<void *> copy(*windows);
	Check("hwnd: equal", windows->VectorClass<void *>::operator==(copy));
	copy.Items[0] = &c;
	Check("hwnd: differs", !windows->VectorClass<void *>::operator==(copy));
	Check("hwnd: SetCapacity 1", windows->SetCapacity(1, nullptr) && windows->Count == 1 && windows->Items[0] == &a);
	Check("hwnd: VectorClass FindItemIndex", windows->VectorClass<void *>::FindItemIndex(&a) == 0);
	windows->VectorClass<void *>::Clear();
	Check("hwnd: VectorClass Clear keeps Count", windows->Items == nullptr && windows->Capacity == 0
		&& windows->Count == 1);
	windows->AddItem(&c);
	windows->Clear();
	Check("hwnd: Clear", windows->Count == 0 && windows->Capacity == 0 && windows->Items == nullptr);
	windows->AddItem(&a);
	delete windows; // the deleting destructor frees the block
	VectorClass<void *> * const plain = new VectorClass<void *>(3, nullptr);
	Check("hwnd: plain vector owns its block", plain->IsAllocated && plain->Capacity == 3);
	delete plain;
}

template<class T>
bool Copied(DynamicVectorClass<T *> const & copy, DynamicVectorClass<T *> const & from)
{
	if (copy.Capacity != from.Capacity || copy.Count != from.Count || copy.CapacityIncrement != from.CapacityIncrement
		|| copy.Items == from.Items || !copy.IsAllocated) {
		return false;
	}
	for (int i = 0; i < from.Capacity; ++i) {
		if (copy.Items[i] != from.Items[i]) {
			return false;
		}
	}
	return true;
}

template<class T>
bool CopyCase()
{
	DynamicVectorClass<T *> from;
	from.CapacityIncrement = 3;
	from.AddItem(reinterpret_cast<T *>(0x10));
	from.AddItem(reinterpret_cast<T *>(0x20));
	DynamicVectorClass<T *> const copy(from);
	DynamicVectorClass<T *> empty;
	DynamicVectorClass<T *> const none(empty);
	bool const ok = Copied(copy, from) && none.Items == nullptr && none.Capacity == 0 && !none.IsAllocated;
	return ok;
}

void TestCopies()
{
	Check("copy: TeamTypeClass const *", CopyCase<TeamTypeClass const>());
	Check("copy: AircraftTypeClass const *", CopyCase<AircraftTypeClass const>());
	Check("copy: InfantryTypeClass const *", CopyCase<InfantryTypeClass const>());
	Check("copy: MPlayerScoreType *", CopyCase<MPlayerScoreType>());
}

void TestAdds()
{
	DynamicVectorClass<CellStruct> cells;
	Check("cells: added", cells.AddItem(CellStruct{3, 4}) && cells.Count == 1 && cells.Items[0].X == 3
		&& cells.Items[0].Y == 4 && cells.Capacity == 10);
	// A caller's full block: no growth.
	CellStruct block[1];
	DynamicVectorClass<CellStruct> fixed(1, block);
	fixed.AddItem(CellStruct{1, 1});
	Check("cells: a full caller's block, false", !fixed.AddItem(CellStruct{2, 2}) && fixed.Count == 1);
	// No increment: no growth.
	DynamicVectorClass<MultiMission const *> missions;
	missions.CapacityIncrement = 0;
	Check("missions: no increment, false", !missions.AddItem(reinterpret_cast<MultiMission const *>(0x40))
		&& missions.Count == 0);
	missions.CapacityIncrement = 2;
	missions.AddItem(reinterpret_cast<MultiMission const *>(0x40));
	missions.AddItem(reinterpret_cast<MultiMission const *>(0x50));
	missions.AddItem(reinterpret_cast<MultiMission const *>(0x60));
	Check("missions: grows by 2", missions.Count == 3 && missions.Capacity == 4
		&& missions.Items[2] == reinterpret_cast<MultiMission const *>(0x60));

	DynamicVectorClass<BuildingTypeDistributionObject> choices;
	BuildingTypeDistributionObject item;
	item.Value = reinterpret_cast<BuildingTypeClass *>(0x70);
	item.Weight = 5;
	Check("choices: added, value and weight", choices.AddItem(item) && choices.Count == 1 && choices.Capacity == 10
		&& choices.Items[0].Value == item.Value && choices.Items[0].Weight == 5 && choices.IsAllocated);
}

void TestDistributionConstructor()
{
	// Capacity 0 (PlanBaseDefense's): nothing.
	VectorClass<BuildingTypeDistributionObject> none(0, nullptr);
	Check("distribution: capacity 0", none.Items == nullptr && none.Capacity == 0 && !none.IsAllocated
		&& none.IsInitialized);
	// Its own block: the weights zero, owned.
	VectorClass<BuildingTypeDistributionObject> owned(3, nullptr);
	Check("distribution: own block", owned.Items != nullptr && owned.Capacity == 3 && owned.IsAllocated
		&& owned.Items[0].Weight == 0 && owned.Items[2].Weight == 0);
	// A caller's block: the weights zeroed, the values left, not owned.
	BuildingTypeDistributionObject block[2];
	block[0].Value = reinterpret_cast<BuildingTypeClass *>(0x80);
	block[0].Weight = 9;
	block[1].Weight = 7;
	VectorClass<BuildingTypeDistributionObject> lent(2, block);
	Check("distribution: a caller's block", lent.Items == block && !lent.IsAllocated && block[0].Weight == 0
		&& block[1].Weight == 0 && block[0].Value == reinterpret_cast<BuildingTypeClass *>(0x80));
	lent.Clear();
}

} // namespace

int main()
{
	TestBool();
	TestHandles();
	TestCopies();
	TestAdds();
	TestDistributionConstructor();
	if (failures == 0) {
		std::printf("w22a vectors: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
