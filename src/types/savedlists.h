#pragma once

#include "platform/com.h"
#include "runtime/fixes.h"
#include "runtime/vectorclass.h"
#include "trigger/triggerimage.h"

// Not game functions: the list loops the type classes' Save and Load slots
// write inline (TechnoTypeClass, InfantryTypeClass, WarheadTypeClass,
// WeaponTypeClass). A list goes out as its count and 4 bytes per entry; a
// pointer entry as its 32-bit id (the executable writes the address
// itself), which the loader hands to the swizzle manager.
namespace SavedLists {

inline void WriteEntry(IStream * stream, int value)
{
	stream->Write(&value, 4, nullptr); // slot +0x10
}

inline void WriteEntry(IStream * stream, void const * pointer)
{
	unsigned char bytes[4];
	TriggerImage::Put32(bytes, 0, TriggerImage::IdOf(pointer));
	stream->Write(bytes, 4, nullptr);
}

// The count (kept in a local, so the loop runs to the count written), then
// each entry; no write's answer is looked at.
template<class T>
void Write(IStream * stream, DynamicVectorClass<T> const & list)
{
	int const count = list.Count; // +0x10
	stream->Write(&count, 4, nullptr);
	for (int i = 0; i < count; ++i) {
		WriteEntry(stream, list.Items[i]); // +0x04
	}
}

// A list made again over the loaded image (TypeList's default constructor,
// or DynamicVectorClass's with 0 and null and then TypeList's vtable): no
// storage, initialized, growth 10. The executable writes over the words the
// list holds, so storage it had before the load is lost (see FIX
// SavedListLoadLeak). The TypeList default constructors the loaders run so
// are each the same 34 bytes with their own vtable (on a fresh list,
// DynamicVectorClass's default member initializers):
// gamemd 0x67A390 TypeList<VoxelAnimTypeClass const *>::TypeList()
// gamemd 0x67A470 TypeList<AnimTypeClass const *>::TypeList()
// gamemd 0x67A4F0 TypeList<int>::TypeList()
// gamemd 0x717AF0 TypeList<ParticleSystemTypeClass const *>::TypeList()
// gamemd 0x512960 TypeList<AircraftTypeClass const *>::TypeList()
// gamemd 0x67A600 TypeList<SmudgeTypeClass const *>::TypeList()
// gamemd 0x67A740 TypeList<UnitTypeClass const *>::TypeList()
// gamemd 0x67A820 TypeList<InfantryTypeClass const *>::TypeList()
// gamemd 0x67A8B0 TypeList<TerrainTypeClass const *>::TypeList()
template<class T>
void Reset(DynamicVectorClass<T> & list)
{
	if constexpr (Fixes::Enabled) {
		// FIX SavedListLoadLeak: the executable constructs the list over
		// the words it holds, so the storage it had before the load is
		// never freed (lost on each load); this frees it first.
		list.Clear();
	}
	list.Items = nullptr;
	list.Capacity = 0;
	list.IsInitialized = true;
	list.IsAllocated = false;
	list.Count = 0;
	list.CapacityIncrement = 10;
}

// A list's no-init constructor over the loaded image (TypeList(NoInit),
// WarheadTypeClass::Load's two debris lists): only the vtable word is
// written and the image is kept, so nothing is done here (the C++ list's
// vtable is its own). Each is 11 bytes with its own vtable:
// gamemd 0x75E690 TypeList<VoxelAnimTypeClass const *>::TypeList(NoInit)
// gamemd 0x75E6A0 TypeList<int>::TypeList(NoInit)
template<class T>
void Keep(DynamicVectorClass<T> & list)
{
	(void)list;
}

// A list made again over a list the same Load has already read back
// (TechnoTypeClass's no-init constructor on its two particle system
// lists): the entries are dropped, not freed, as in the executable, since
// the swizzle manager still holds their addresses.
template<class T>
void Drop(DynamicVectorClass<T> & list)
{
	list.Items = nullptr;
	list.Capacity = 0;
	list.IsInitialized = true;
	list.IsAllocated = false;
	list.Count = 0;
	list.CapacityIncrement = 10;
}

// The reads of one Load: the count and each entry go through two stack
// words the executable reuses from list to list (two locals, or the slots
// of its own arguments), and no read's answer is looked at, so a read that
// fails leaves the word as it was. The words start as the stack has them
// (what it held, or the object's and the stream's addresses, so a failed
// first count read runs the loop that far): left uninitialized here (see
// FIX SavedListReadZeroed in TechnoTypeClass::Load, which zeroes them).
struct Reader
{
	explicit Reader(IStream * stream) : Stream(stream)
	{
		if constexpr (Fixes::Enabled) {
			std::memset(Count, 0, sizeof(Count)); // FIX SavedListReadZeroed
			std::memset(Item, 0, sizeof(Item));
		}
	}

	int ReadCount()
	{
		Stream->Read(Count, 4, nullptr); // slot +0x0C
		return static_cast<int>(TriggerImage::Get32(Count, 0));
	}

	void Read(DynamicVectorClass<int> & list)
	{
		int const count = ReadCount();
		for (int i = 0; i < count; ++i) {
			Stream->Read(Item, 4, nullptr);
			list.AddItem(static_cast<int>(TriggerImage::Get32(Item, 0)));
		}
	}

	template<class T>
	void Read(DynamicVectorClass<T *> & list)
	{
		int const count = ReadCount();
		for (int i = 0; i < count; ++i) {
			Stream->Read(Item, 4, nullptr);
			list.AddItem(TriggerImage::FromId<T>(TriggerImage::Get32(Item, 0)));
		}
	}

	IStream * Stream;
	unsigned char Count[4]; // not initialized
	unsigned char Item[4];
};

} // namespace SavedLists
