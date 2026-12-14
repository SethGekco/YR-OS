#include "layer/layerclass.h"

#include "library/gamma9.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "runtime/fixes.h"

// gamemd 0x551A30 LayerClass::Sort()
void LayerClass::Sort()
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma9 layer sorting (Ares 0.D): a full sort, each key
		// asked once.
		if (Library::Gamma9::Sort_Layer(Items, Count)) {
			return;
		}
	}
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

#include "platform/com.h"
#include "swizzle/swizzlemanagerclass.h"

#include <cstdint>

// gamemd 0x551B20 LayerClass::Save(IStream*)
long LayerClass::Save(IStream * stream)
{
	if (stream == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	int const count = Count; // +0x10
	long result = stream->Write(&count, 4, nullptr); // slot +0x10
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		// The pointer as the four bytes a saved game holds (the low 32
		// bits of the address).
		std::uint32_t const id = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(Items[i])); // +0x04
		result = stream->Write(&id, 4, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
	}
	return 0;
}

// gamemd 0x551B90 LayerClass::Load(IStream*)
long LayerClass::Load(IStream * stream)
{
	if (stream == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	int count = 0;
	long result = stream->Read(&count, 4, nullptr); // slot +0x0C
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The executable keeps one word for every read and does not clear it
	// between them; a short read repeats the previous pointer here as
	// there (the first one starts as an uninitialised word, 0 here).
	std::uint32_t id = 0;
	for (int i = 0; i < count; ++i) {
		result = stream->Read(&id, 4, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		AddItem(reinterpret_cast<ObjectClass *>(static_cast<std::uintptr_t>(id))); // inline AddItem
	}
	// Quirk kept: the first `count` entries are swizzled, which are the
	// ones read only when the layer was empty before.
	// FIX LayerLoadSwizzleBound: the executable goes on past the storage
	// when an entry could not be added (out of the array); this hands over
	// only entries within the capacity.
	for (int i = 0; i < count && (!Fixes::Enabled || i < Capacity); ++i) {
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Items[i])); // 0x6CF240 on 0xB0C110
	}
	return 0;
}

// gamemd 0x4AEB50 LayerClass::~LayerClass() (deleting)
LayerClass::~LayerClass()
{
	// The executable puts back the vector's vtable (0x7E192C), frees Items
	// when IsAllocated, clears IsAllocated and Capacity, and frees the
	// object for the deleting call: VectorClass's destructor here.
}
