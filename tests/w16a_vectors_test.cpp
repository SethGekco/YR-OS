// Wave 16a: the vector members left to claim. VectorClass<double> and
// DynamicVectorClass<double>::SetCapacity, VectorClass<Point2D>,
// <AcceleratorTracker> and <SwizzlePointerClass>::GetItem are the template
// bodies of runtime/vectorclass.h again (tools/vectors.py matched them);
// the vectors of DiscreteDistributionClass<T>::DistributionObject<T *> for
// cells, building types and AI trigger types are the executable's own
// bodies for an element with a constructor (weight zeroed, value left) and
// a destructor (an array with its count in front: new[] / delete[]), read
// in the pseudocode of 0x4E0840, 0x4E0B10, 0x4E0950, 0x4E0AB0, 0x4E07E0,
// 0x4E0990, 0x4E0250, 0x4E0D80 and 0x4E0E20. Expected values by hand from
// those bodies.
// VERIFIES 0x5AD130 (VectorClass<double>::SetCapacity(int, double *))
// VERIFIES 0x5AD290 (DynamicVectorClass<double>::SetCapacity(int, double *))
// VERIFIES 0x5D05F0 (VectorClass<Point2D>::GetItem(int) const)
// VERIFIES 0x5D5130 (VectorClass<AcceleratorTracker>::GetItem(int) const)
// VERIFIES 0x6CF540 (VectorClass<SwizzlePointerClass>::GetItem(int) const)
// VERIFIES 0x4E0D80 (VectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::~VectorClass(), deleting)
// VERIFIES 0x4E0E20 (DynamicVectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::~DynamicVectorClass(), deleting)
// VERIFIES 0x4E07E0 (VectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::operator==)
// VERIFIES 0x4E0840 (VectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::SetCapacity)
// VERIFIES 0x4E0B10 (DynamicVectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::SetCapacity)
// VERIFIES 0x4E0950 (VectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::Clear)
// VERIFIES 0x4E0AB0 (DynamicVectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::Clear)
// VERIFIES 0x4E0990 (VectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::FindItemIndex)
// VERIFIES 0x4E0CA0 (DynamicVectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::FindItemIndex)
// VERIFIES 0x4E09E0 (VectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::GetItemIndex)
// VERIFIES 0x4E0AF0 (VectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::GetItemIndex, the DynamicVectorClass vtable copy)
// VERIFIES 0x4E0250 (VectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::GetItem)
// VERIFIES 0x510400 (VectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::~VectorClass(), deleting)
// VERIFIES 0x5104A0 (DynamicVectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::~DynamicVectorClass(), deleting)
// VERIFIES 0x50FC00 (VectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::operator==)
// VERIFIES 0x50FC60 (VectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::SetCapacity)
// VERIFIES 0x50FE20 (DynamicVectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::SetCapacity)
// VERIFIES 0x50FD70 (VectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::Clear)
// VERIFIES 0x50E760 (DynamicVectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::Clear)
// VERIFIES 0x50FDB0 (VectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::FindItemIndex)
// VERIFIES 0x50FFB0 (DynamicVectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::FindItemIndex)
// VERIFIES 0x50FE00 (VectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::GetItemIndex)
// VERIFIES 0x50E7A0 (VectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::GetItemIndex, the DynamicVectorClass vtable copy)
// VERIFIES 0x50E7C0 (VectorClass<DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>>::GetItem)
// VERIFIES 0x6F2680 (VectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::~VectorClass(), deleting)
// VERIFIES 0x6F2720 (DynamicVectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::~DynamicVectorClass(), deleting)
// VERIFIES 0x6F2290 (VectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::operator==)
// VERIFIES 0x6F22F0 (VectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::SetCapacity)
// VERIFIES 0x6F24B0 (DynamicVectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::SetCapacity)
// VERIFIES 0x6F2400 (VectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::Clear)
// VERIFIES 0x6F21B0 (DynamicVectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::Clear)
// VERIFIES 0x6F2440 (VectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::FindItemIndex)
// VERIFIES 0x6F2640 (DynamicVectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::FindItemIndex)
// VERIFIES 0x6F2490 (VectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::GetItemIndex)
// VERIFIES 0x6F21F0 (VectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::GetItemIndex, the DynamicVectorClass vtable copy)
// VERIFIES 0x6F2210 (VectorClass<DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>>::GetItem)
#include "w9v_vectors.h"

#include "core/basicstructures.h"
#include "runtime/discretedistributionclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "ui/inputmanagerclass.h"

#include <cstdint>

namespace {

using w9v::Check;

template<class Object>
Object Make(int value, unsigned int weight)
{
	Object made;
	using Value = decltype(made.Value);
	made.Value = reinterpret_cast<Value>(static_cast<std::uintptr_t>(0x3000 + value * 0x10));
	made.Weight = weight;
	return made;
}

template<class Object>
void TestDistribution(char const * type)
{
	using w9v::blocksAlive;
	std::string const what = std::string(type) + ": ";
	auto const item = [](int value, unsigned int weight) { return Make<Object>(value, weight); };

	// VectorClass SetCapacity: a new block, every weight zero.
	VectorClass<Object> vector;
	Check(what + "SetCapacity(3) owns three", vector.SetCapacity(3) && vector.Capacity == 3 && vector.IsAllocated
		&& vector.IsInitialized && vector.Items != nullptr);
	Check(what + "the new weights are zero", vector.Items[0].Weight == 0 && vector.Items[1].Weight == 0
		&& vector.Items[2].Weight == 0);
	for (int i = 0; i < 3; ++i) {
		vector.Items[i] = item(i, static_cast<unsigned int>(10 + i));
	}
	int const one = blocksAlive;
	Check(what + "SetCapacity(5) keeps the three, both words", vector.SetCapacity(5) && vector.Capacity == 5
		&& vector.Items[0] == item(0, 10) && vector.Items[2] == item(2, 12));
	Check(what + "the grown block's new weights are zero", vector.Items[3].Weight == 0 && vector.Items[4].Weight == 0);
	Check(what + "the old block was freed", blocksAlive == one);
	vector.Items[3] = item(1, 99);
	vector.Items[4] = item(4, 14);

	// Comparisons: both words.
	Check(what + "FindItemIndex: value and weight", vector.FindItemIndex(item(1, 11)) == 1
		&& vector.FindItemIndex(item(1, 99)) == 3 && vector.FindItemIndex(item(4, 14)) == 4);
	Check(what + "FindItemIndex: the same value with another weight is not equal",
		vector.FindItemIndex(item(0, 11)) == -1 && vector.FindItemIndex(item(7, 10)) == -1);
	vector.IsInitialized = false;
	Check(what + "FindItemIndex of an uninitialized vector", vector.FindItemIndex(item(7, 7)) == 0);
	vector.IsInitialized = true;
	Object const got = vector.GetItem(4);
	Check(what + "GetItem copies both words", got == item(4, 14));
	Check(what + "GetItemIndex", vector.GetItemIndex(&vector.Items[3]) == 3);
	vector.IsInitialized = false;
	Check(what + "GetItemIndex of an uninitialized vector", vector.GetItemIndex(&vector.Items[3]) == 0);
	vector.IsInitialized = true;

	VectorClass<Object> other;
	other.SetCapacity(5);
	for (int i = 0; i < 5; ++i) {
		other.Items[i] = vector.Items[i];
	}
	Check(what + "operator== of equal vectors", vector == other);
	other.Items[2].Weight = 13;
	Check(what + "operator== sees the weight", !(vector == other));
	other.Items[2] = vector.Items[2];
	other.Items[2].Value = item(9, 0).Value;
	Check(what + "operator== sees the value", !(vector == other));
	other.Items[2] = vector.Items[2];
	other.SetCapacity(4);
	Check(what + "operator== with different capacities", !(vector == other));

	// A caller's buffer: the elements are built over it (weight zero, value
	// left as it was) before the old items are copied in.
	Object buffer[7];
	for (int i = 0; i < 7; ++i) {
		buffer[i] = item(20 + i, 50);
	}
	int const before = blocksAlive;
	Check(what + "SetCapacity(7, buffer)", vector.SetCapacity(7, buffer) && vector.Items == buffer
		&& !vector.IsAllocated && vector.Capacity == 7);
	Check(what + "the old items copied into the buffer", buffer[0] == item(0, 10) && buffer[3] == item(1, 99)
		&& buffer[4] == item(4, 14));
	Check(what + "the rest of the buffer: weight zero, value kept", buffer[5].Weight == 0 && buffer[6].Weight == 0
		&& buffer[5].Value == item(25, 0).Value && buffer[6].Value == item(26, 0).Value);
	Check(what + "the owned block was freed", blocksAlive == before - 1);

	// A negative capacity is an allocation that failed: false, nothing kept.
	Check(what + "SetCapacity(-1) fails", !vector.SetCapacity(-1) && vector.Items == buffer && vector.Capacity == 7
		&& vector.IsInitialized);

	// Clear: a caller's block stays in Items; an owned one goes.
	vector.Clear();
	Check(what + "Clear keeps pointing at a caller's block", vector.Items == buffer && vector.Capacity == 0
		&& !vector.IsAllocated);
	Check(what + "SetCapacity(0) clears", vector.SetCapacity(2) && vector.SetCapacity(0) && vector.Capacity == 0
		&& vector.Items == nullptr && !vector.IsAllocated);
	Check(what + "an owned block freed by Clear", vector.SetCapacity(4) && (vector.Clear(), vector.Items == nullptr)
		&& blocksAlive == before - 1);

	// The deleting destructors.
	{
		int const start = blocksAlive;
		VectorClass<Object> * const heap = new VectorClass<Object>;
		heap->SetCapacity(3);
		bool const both = blocksAlive == start + 2;
		delete heap;
		Check(what + "VectorClass deleting destructor frees both", both && blocksAlive == start);
		Object lent[2];
		VectorClass<Object> * const onBlock = new VectorClass<Object>;
		onBlock->SetCapacity(2, lent);
		delete onBlock;
		Check(what + "and leaves a caller's block", blocksAlive == start);
	}

	// DynamicVectorClass.
	DynamicVectorClass<Object> list;
	bool added = true;
	for (int i = 0; i < 11; ++i) {
		added = list.AddItem(item(i, static_cast<unsigned int>(i))) && added;
	}
	Check(what + "AddItem grows through SetCapacity", added && list.Count == 11 && list.Capacity == 20
		&& list.IsAllocated && list.Items[10] == item(10, 10) && list.Items[0] == item(0, 0));
	Check(what + "the slots past Count have weight zero", list.Items[11].Weight == 0 && list.Items[19].Weight == 0);
	list.Items[12] = item(3, 3);
	Check(what + "DynamicVectorClass FindItemIndex: the first Count, both words", list.FindItemIndex(item(3, 3)) == 3
		&& list.FindItemIndex(item(3, 4)) == -1 && list.FindItemIndex(item(12, 12)) == -1);
	list.IsInitialized = false;
	Check(what + "DynamicVectorClass FindItemIndex ignores the flag", list.FindItemIndex(item(0, 0)) == 0);
	list.IsInitialized = true;
	VectorClass<Object> const & base = list;
	Check(what + "GetItemIndex through the DynamicVectorClass vtable", base.GetItemIndex(&list.Items[7]) == 7);
	Check(what + "SetCapacity(5) cuts the count", list.SetCapacity(5) && list.Count == 5 && list.Capacity == 5
		&& list.Items[4] == item(4, 4));
	Object small[3];
	small[2] = item(40, 40);
	Check(what + "SetCapacity(3, buffer) cuts the count again", list.SetCapacity(3, small) && list.Count == 3
		&& list.Items == small && !list.IsAllocated && small[2] == item(2, 2));
	Check(what + "SetCapacity(-1) fails and keeps the count", !list.SetCapacity(-1) && list.Count == 3);
	list.Clear();
	Check(what + "DynamicVectorClass Clear", list.Count == 0 && list.Capacity == 0 && list.Items == small
		&& !list.IsAllocated && list.CapacityIncrement == 10);
	list.AddItem(item(1, 1));
	Check(what + "DynamicVectorClass SetCapacity(0)", list.SetCapacity(0) && list.Count == 0 && list.Items == nullptr);
	{
		int const start = blocksAlive;
		DynamicVectorClass<Object> * const heap = new DynamicVectorClass<Object>;
		heap->SetCapacity(4);
		bool const both = blocksAlive == start + 2;
		VectorClass<Object> * const asBase = heap;
		delete asBase;
		Check(what + "DynamicVectorClass deleting destructor frees both", both && blocksAlive == start);
	}
}

} // namespace

int main()
{
	using namespace w9v;

	// 0x5AD130, 0x5AD290 (and the rest of the slots again).
	TestVector<double>("double");
	TestDynamic<double>("double");

	// 0x5D05F0
	{
		VectorClass<Point2D> points;
		points.SetCapacity(3);
		points.Items[2] = Point2D{7, -9};
		Point2D const got = points.GetItem(2);
		Check("Point2D GetItem", got.X == 7 && got.Y == -9);
	}
	// 0x5D5130
	{
		VectorClass<AcceleratorTracker> trackers;
		trackers.SetCapacity(2);
		trackers.Items[1].Accelerator = reinterpret_cast<void *>(0x4400);
		trackers.Items[1].Window = reinterpret_cast<void *>(0x4410);
		AcceleratorTracker const got = trackers.GetItem(1);
		Check("AcceleratorTracker GetItem", got.Accelerator == reinterpret_cast<void *>(0x4400)
			&& got.Window == reinterpret_cast<void *>(0x4410));
	}
	// 0x6CF540
	{
		VectorClass<SwizzlePointerClass> swizzles;
		swizzles.SetCapacity(2);
		swizzles.Items[0].ID = 0x5150;
		swizzles.Items[0].Pointer = reinterpret_cast<void *>(0x5160);
		SwizzlePointerClass const got = swizzles.GetItem(0);
		Check("SwizzlePointerClass GetItem", got.ID == 0x5150 && got.Pointer == reinterpret_cast<void *>(0x5160));
	}

	TestDistribution<CellDistributionObject>("cells");
	TestDistribution<BuildingTypeDistributionObject>("building types");
	TestDistribution<AITriggerTypeDistributionObject>("AI trigger types");
	return Finish();
}
