// Wave 27, batch 21: the terrain type's loading constructor and its
// destructor. Expected values by hand from the disassembly:
//  - TerrainTypeClass(noinit_t) (0x71DBD0): ObjectTypeClass's loading
//    constructor (0x5F7320: Image cleared, the charger voxels cleared),
//    then the four vtable words; nothing of the terrain type's own fields
//    (+0x294 on) is written;
//  - ~TerrainTypeClass (0x71DC00): an Image (+0xA4) freed (0x7C8B3D,
//    whatever ImageAllocated says) and +0xA4 nulled; the type announced
//    (0x7258D0 with DL 1: NotifyInvalidType hears it while it is still in
//    Array); Array's slot 4 finds it and, when found below Count, the
//    items after it move down; ObjectTypeClass's destructor (0x5F7400)
//    last, which frees an image of the type's own only when +0xA4 is
//    still set: the block is freed once. The frees are counted by this
//    test's own operator delete.
// VERIFIES 0x71DBD0
// VERIFIES 0x71DC00
#include "fakes.h"

#include "object/pointerexpirednotification.h"
#include "runtime/fixes.h"
#include "terraintype/terraintypeclass.h"
#include "w12a_typerules.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string>

namespace {

void * Watched = nullptr;
int WatchedFrees = 0;

void Forget(void * block) noexcept
{
	if (block != nullptr && block == Watched) {
		++WatchedFrees;
		if (WatchedFrees > 1) {
			return; // a second free of the watched block is counted, not done
		}
	}
	std::free(block);
}

} // namespace

void operator delete(void * block) noexcept
{
	Forget(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	Forget(block);
}

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

template<class T>
T * Fake(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

// Hears NotifyInvalidType and notes whether the dying type was still
// listed at that moment.
class Listener : public AbstractClass
{
public:
	Listener() { PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this); }
	~Listener() override
	{
		DynamicVectorClass<AbstractClass *> & list = PointerExpiredNotification::NotifyInvalidType.Array;
		int const index = list.FindItemIndex(this);
		if (index != -1) {
			list.RemoveItem(index);
		}
	}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		++Heard;
		Last = object;
		LastRemoved = removed;
		auto * const type = static_cast<TerrainTypeClass *>(object);
		StillListed = TerrainTypeClass::Array.FindItemIndex(type) != -1;
	}
	int Heard = 0;
	AbstractClass * Last = nullptr;
	bool LastRemoved = false;
	bool StillListed = false;
};

void TestConstructNoInit()
{
	TerrainTypeClass * const type = new TerrainTypeClass("W27B21NI"); // never freed, as the game's types
	type->Image = Fake<SHPStruct>(0x6100);
	type->ChargerTurrets[4].VXL = Fake<VoxLib>(0x6200);
	type->ChargerBarrels[17].VXL = Fake<VoxLib>(0x6300);
	type->ArrayIndex = 41;
	type->Foundation = 3;
	type->AnimationRate = 77;
	type->SnowOccupationBits = 0x18;
	type->ConstructNoInit();
	Check("noinit: ObjectTypeClass's part ran", type->Image == nullptr && type->ChargerTurrets[4].VXL == nullptr
		&& type->ChargerBarrels[17].VXL == nullptr);
	Check("noinit: the terrain type's fields kept", type->ArrayIndex == 41 && type->Foundation == 3
		&& type->AnimationRate == 77 && type->SnowOccupationBits == 0x18);
}

// The non-deleting destructor run in place on a type made in `storage`.
void Destroy(TerrainTypeClass * type)
{
	type->~TerrainTypeClass();
}

void TestDestructor()
{
	Listener listener;
	alignas(TerrainTypeClass) static unsigned char storage[3][sizeof(TerrainTypeClass)];
	int const before = TerrainTypeClass::Array.Count;
	TerrainTypeClass * const first = new (storage[0]) TerrainTypeClass("W27B21T1");
	TerrainTypeClass * const second = new (storage[1]) TerrainTypeClass("W27B21T2");
	TerrainTypeClass * const third = new (storage[2]) TerrainTypeClass("W27B21T3");
	Check("dtor: listed", TerrainTypeClass::Array.Count == before + 3);

	// An image of the type's own: freed once (the terrain part frees it and
	// nulls the pointer; ObjectTypeClass's part then sees none).
	void * const block = ::operator new(16);
	if constexpr (Fixes::Enabled) {
		// FIX TerrainImageNotFreed: forgotten, not freed at all.
		Watched = block;
		second->Image = static_cast<SHPStruct *>(block);
		second->ImageAllocated = true;
		Destroy(second);
		Check("dtor (fixes): the image forgotten", WatchedFrees == 0);
		Watched = nullptr;
		::operator delete(block);
	} else {
		Watched = block;
		WatchedFrees = 0;
		second->Image = static_cast<SHPStruct *>(block);
		second->ImageAllocated = true;
		Destroy(second);
		Check("dtor: the type's own image freed once", WatchedFrees == 1);
		Watched = nullptr;
	}
	Check("dtor: announced, removed, still listed then", listener.Heard == 1 && listener.Last == second
		&& listener.LastRemoved && listener.StillListed);
	Check("dtor: the others move down in order", TerrainTypeClass::Array.Count == before + 2
		&& TerrainTypeClass::Array.Items[before] == first && TerrainTypeClass::Array.Items[before + 1] == third);

	// An image that is not the type's own is freed too (the executable's
	// quirk; under Fixes only forgotten).
	void * const shared = ::operator new(16);
	Watched = shared;
	WatchedFrees = 0;
	third->Image = static_cast<SHPStruct *>(shared);
	third->ImageAllocated = false;
	Destroy(third);
	if constexpr (Fixes::Enabled) {
		Check("dtor (fixes): a shared image forgotten", WatchedFrees == 0);
		Watched = nullptr;
		::operator delete(shared);
	} else {
		Check("dtor: a shared image freed", WatchedFrees == 1);
		Watched = nullptr;
	}
	Check("dtor: the last one leaves", TerrainTypeClass::Array.Count == before + 1
		&& TerrainTypeClass::Array.Items[before] == first && listener.Heard == 2 && listener.Last == third);

	// A type no longer listed: announced, the array as it was.
	int const index = TerrainTypeClass::Array.FindItemIndex(first);
	TerrainTypeClass::Array.RemoveItem(index);
	int const count = TerrainTypeClass::Array.Count;
	Destroy(first);
	Check("dtor: unlisted, announced, nothing removed", listener.Heard == 3 && listener.Last == first
		&& !listener.StillListed && TerrainTypeClass::Array.Count == count);
}

} // namespace

int main()
{
	RulesToTheEnd(); // the terrain types die announcing themselves to the rules
	TestConstructNoInit();
	TestDestructor();
	if (failures == 0) {
		std::printf("w27b21 terrain type: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
