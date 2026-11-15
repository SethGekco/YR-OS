// The vector constructors of 0x401000-0x4FFFFF (wave 17b, lower range).
// Expected fields by hand from the pseudocode: Capacity the count asked
// for, IsInitialized set, the given storage kept unowned or a new block
// recorded as owned, nothing for a capacity of 0; the DynamicVectorClass
// one adds Count 0 and CapacityIncrement 10.
// VERIFIES 0x42DC50
// VERIFIES 0x473140
// VERIFIES 0x488080
// VERIFIES 0x49F090
// VERIFIES 0x49ECD0
// VERIFIES 0x4A4E30
// VERIFIES 0x4BA2F0
// VERIFIES 0x4BA340
// VERIFIES 0x4CABF0
// VERIFIES 0x4F2C00
// VERIFIES 0x42D830
// VERIFIES 0x4A7FE0
// VERIFIES 0x4E0C40
//
// AddItem: a full vector grows by CapacityIncrement only when its storage
// is its own (or it has none) and the increment is above 0; the item is
// stored at Count and counted.
#include "runtime/vectorclass.h"

#include "platform/ddraw.h"
#include "runtime/discretedistributionclass.h"

#include <cstdio>

struct ControlNode;
class FoggedObjectClass;
class TechnoTypeClass;
class ButtonFadeEffect;
class CrossDissolveEffect;
class GraphicMenuItem;
class DiskLaserClass;
using Platform::DDSurfaceDesc;

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

template<class T>
void Three(char const * name)
{
	char what[160];
	T given[3] = {};
	{
		VectorClass<T> vector(3, given);
		std::snprintf(what, sizeof what, "%s: given storage kept, not owned", name);
		Check(what, vector.Items == given && vector.Capacity == 3 && vector.IsInitialized && !vector.IsAllocated);
		vector.Items = nullptr; // not the vector's to free
		vector.Capacity = 0;
	}
	{
		VectorClass<T> vector(5, nullptr);
		std::snprintf(what, sizeof what, "%s: a new block, owned", name);
		Check(what, vector.Items != nullptr && vector.Capacity == 5 && vector.IsInitialized && vector.IsAllocated);
	}
	{
		VectorClass<T> vector(0, given);
		std::snprintf(what, sizeof what, "%s: capacity 0, no storage", name);
		Check(what, vector.Items == nullptr && vector.Capacity == 0 && vector.IsInitialized && !vector.IsAllocated);
	}
}

} // namespace

int main()
{
	Three<unsigned int>("unsigned int");
	Three<ControlNode *>("ControlNode *");
	Three<FoggedObjectClass *>("FoggedObjectClass *");
	Three<DynamicVectorClass<char *> *>("DynamicVectorClass<char *> *");
	Three<DDSurfaceDesc *>("DDSurfaceDesc *");
	Three<ButtonFadeEffect *>("ButtonFadeEffect *");
	Three<CrossDissolveEffect *>("CrossDissolveEffect *");
	Three<TechnoTypeClass const *>("TechnoTypeClass const *");
	Three<GraphicMenuItem *>("GraphicMenuItem *");

	DynamicVectorClass<char *> * given[4] = {};
	{
		DynamicVectorClass<DynamicVectorClass<char *> *> vector(4, given);
		Check("dynamic: given storage", vector.Items == given && vector.Capacity == 4 && !vector.IsAllocated);
		Check("dynamic: Count 0, CapacityIncrement 10", vector.Count == 0 && vector.CapacityIncrement == 10);
		vector.Items = nullptr;
		vector.Capacity = 0;
	}
	{
		DynamicVectorClass<DynamicVectorClass<char *> *> vector(2, nullptr);
		Check("dynamic: a new block", vector.Items != nullptr && vector.IsAllocated && vector.Count == 0
			&& vector.CapacityIncrement == 10);
	}

	// AddItem over unsigned int.
	{
		DynamicVectorClass<unsigned int> vector(0, nullptr);
		unsigned int const first = 7;
		Check("add: an empty vector grows by 10", vector.AddItem(first) && vector.Count == 1 && vector.Capacity == 10
			&& vector.Items[0] == 7 && vector.IsAllocated);
		for (unsigned int i = 1; i < 10; ++i) {
			vector.AddItem(i);
		}
		unsigned int const eleventh = 99;
		Check("add: a full owned vector grows again", vector.AddItem(eleventh) && vector.Count == 11
			&& vector.Capacity == 20 && vector.Items[10] == 99 && vector.Items[0] == 7);
		vector.CapacityIncrement = 0;
		for (unsigned int i = 0; i < 9; ++i) {
			vector.AddItem(i);
		}
		Check("add: no increment, no growth", vector.Count == 20 && !vector.AddItem(eleventh) && vector.Count == 20);
	}
	{
		unsigned int storage[2] = {};
		DynamicVectorClass<unsigned int> vector(2, storage);
		unsigned int const a = 1;
		unsigned int const b = 2;
		Check("add: into the caller's storage", vector.AddItem(a) && vector.AddItem(b) && storage[0] == 1 && storage[1] == 2);
		Check("add: the caller's full storage does not grow", !vector.AddItem(a) && vector.Count == 2
			&& vector.Items == storage);
		vector.Items = nullptr;
		vector.Capacity = 0;
	}
	// DiskLaserClass * (the same body).
	{
		DynamicVectorClass<DiskLaserClass *> vector(0, nullptr);
		DiskLaserClass * const laser = reinterpret_cast<DiskLaserClass *>(&failures);
		Check("add laser: stored", vector.AddItem(laser) && vector.Count == 1 && vector.Items[0] == laser);
	}
	// The cell distribution element: both words copied; growing builds the
	// elements through the element's own SetCapacity.
	{
		DynamicVectorClass<CellDistributionObject> vector(0, nullptr);
		CellDistributionObject item;
		item.Value = reinterpret_cast<CellClass *>(&failures);
		item.Weight = 33;
		Check("add cell: grown and stored", vector.AddItem(item) && vector.Count == 1 && vector.Capacity == 10
			&& vector.Items[0].Value == item.Value && vector.Items[0].Weight == 33 && vector.Items[1].Weight == 0);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
