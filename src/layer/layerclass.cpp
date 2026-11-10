#include "layer/layerclass.h"

#include "object/objectclass.h"

// gamemd 0x551A30 LayerClass::Sort()
void LayerClass::Sort()
{
	// The later object's key is fetched first.
	for (int index = 0; index < Count - 1; ++index) {
		ObjectClass * later = Items[index + 1];
		ObjectClass * earlier = Items[index];
		int const laterKey = later->GetYSort();
		int const earlierKey = earlier->GetYSort();
		if (laterKey < earlierKey) {
			Items[index + 1] = earlier;
			Items[index] = later;
		}
	}
}

// gamemd 0x551A90 LayerClass::AddSorted(ObjectClass*) (?)
bool LayerClass::AddSorted(ObjectClass * object)
{
	// The growth test of DynamicVectorClass::AddItem, inlined.
	if (Capacity <= Count) {
		if ((!IsAllocated && Capacity != 0) || CapacityIncrement < 1
			|| !SetCapacity(CapacityIncrement + Capacity, nullptr)) { // through the vtable
			return false;
		}
	}
	int index = 0;
	while (index < Count) {
		if (Items[index]->SortsAfter(object)) {
			break;
		}
		++index;
	}
	for (int i = Count - 1; i >= index; --i) {
		Items[i + 1] = Items[i];
	}
	Items[index] = object;
	++Count;
	return true;
}

// gamemd 0x5519B0 LayerClass::AddObject(ObjectClass*, bool)
bool LayerClass::AddObject(ObjectClass * object, bool sorted)
{
	if (sorted) {
		return AddSorted(object);
	}
	// DynamicVectorClass::AddItem inlined.
	if (Capacity <= Count) {
		if ((!IsAllocated && Capacity != 0) || CapacityIncrement <= 0
			|| !SetCapacity(CapacityIncrement + Capacity, nullptr)) { // through the vtable
			return false;
		}
	}
	Items[Count++] = object;
	return true;
}

// gamemd 0x40CC00 LayerClass::RemoveAll()
void LayerClass::RemoveAll()
{
	Clear(); // through the vtable (slot 3)
}

// gamemd 0x40CC10 LayerClass::vt_entry_24()
void LayerClass::vt_entry_24()
{
}
