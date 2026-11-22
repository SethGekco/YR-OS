#include "spotlight/spotlightclass.h"

#include "graphics/surface.h"
#include "runtime/pending.h"

#include <new>

// gamemd 0x5FF1D0 SpotlightClass::Array initializer (?)
DynamicVectorClass<SpotlightClass *> SpotlightClass::Array; // 0xAC1678
Surface * SpotlightClass::SurfaceCache[74] = {};
bool SpotlightClass::CacheBuilt = false;
void * SpotlightClass::DrawBuffer = nullptr;

// gamemd 0x5FF250 SpotlightClass::SpotlightClass(CoordStruct, int)
SpotlightClass::SpotlightClass(CoordStruct coords, int size)
{
	Coords = coords;
	MovementRadius = 0;
	DisableFlags = 0;
	Size = size;
	Array.AddItem(this); // inlined in the original
}

// gamemd 0x5FF2D0 SpotlightClass::~SpotlightClass()
SpotlightClass::~SpotlightClass()
{
	// The removal is inlined (FindItemIndex through the vtable).
	int const index = Array.FindItemIndex(this);
	if (index != -1 && index < Array.Count) {
		--Array.Count;
		for (int k = index; k < Array.Count; ++k) {
			Array.Items[k] = Array.Items[k + 1];
		}
	}
}

// gamemd 0x5FF320 SpotlightClass::Update()
void SpotlightClass::Update()
{
	MovementRadius += 8;
	if (MovementRadius >= 80) {
		// The destructor is inlined in the original, followed by the
		// release of the storage.
		delete this;
	}
}

// gamemd 0x5FF390 SpotlightClass::UpdateAll() (?)
void SpotlightClass::UpdateAll()
{
	for (int i = Array.Count - 1; i >= 0; --i) { // 0xAC1688, read once
		SpotlightClass * const spotlight = Array.Items[i]; // 0xAC167C
		if (spotlight != nullptr) {
			spotlight->Update();
		}
	}
}

// pending 0x5FF420 SpotlightClass::Build_Cache() (?)
void SpotlightClass::Build_Cache()
{
	return Pending::Call<void>(0x5FF420);
}

// gamemd 0x5FF800 SpotlightClass::FreeCache() (?)
void SpotlightClass::FreeCache()
{
	if (DrawBuffer != nullptr) {
		::operator delete(DrawBuffer); // 0x7C8B3D
		DrawBuffer = nullptr;
	}
	for (Surface *& surface : SurfaceCache) { // 0xAC1698 up to 0xAC17C0
		if (surface != nullptr) {
			delete surface; // slot 0 with 1
		}
		surface = nullptr;
	}
}

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to SpotlightClass; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
// gamemd 0x5FFFC0 DynamicVectorClass<SpotlightClass *>::Clear()
template void DynamicVectorClass<SpotlightClass *>::Clear();

#include "runtime/vectorclass.h"

// The vector functions the executable holds for SpotlightClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x600280 VectorClass<SpotlightClass *>::~VectorClass() (deleting)
// gamemd 0x6002D0 DynamicVectorClass<SpotlightClass *>::~DynamicVectorClass() (deleting)
template VectorClass<SpotlightClass *>::~VectorClass();
// gamemd 0x600020 VectorClass<SpotlightClass *>::operator==(VectorClass<SpotlightClass *> const &) const
template bool VectorClass<SpotlightClass *>::operator==(VectorClass<SpotlightClass *> const &) const;
// gamemd 0x600060 VectorClass<SpotlightClass *>::SetCapacity(int, SpotlightClass * *)
template bool VectorClass<SpotlightClass *>::SetCapacity(int, SpotlightClass * *);
// gamemd 0x6001A0 DynamicVectorClass<SpotlightClass *>::SetCapacity(int, SpotlightClass * *)
template bool DynamicVectorClass<SpotlightClass *>::SetCapacity(int, SpotlightClass * *);
// gamemd 0x600110 VectorClass<SpotlightClass *>::Clear()
template void VectorClass<SpotlightClass *>::Clear();
// gamemd 0x600140 VectorClass<SpotlightClass *>::FindItemIndex(SpotlightClass * const &) const
template int VectorClass<SpotlightClass *>::FindItemIndex(SpotlightClass * const &) const;
// gamemd 0x600250 DynamicVectorClass<SpotlightClass *>::FindItemIndex(SpotlightClass * const &) const
template int DynamicVectorClass<SpotlightClass *>::FindItemIndex(SpotlightClass * const &) const;
// gamemd 0x600180 VectorClass<SpotlightClass *>::GetItemIndex(SpotlightClass * const *) const
// gamemd 0x5FFFF0 VectorClass<SpotlightClass *>::GetItemIndex(SpotlightClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<SpotlightClass *>::GetItemIndex(SpotlightClass * const *) const;
// gamemd 0x600010 VectorClass<SpotlightClass *>::GetItem(int) const
template SpotlightClass * VectorClass<SpotlightClass *>::GetItem(int) const;
