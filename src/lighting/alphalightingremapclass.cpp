#include "lighting/alphalightingremapclass.h"

#include "runtime/fixes.h"

#include <new>

// gamemd 0x420080 AlphaLightingRemapClass::Array initializer (?)
// gamemd 0x4200C0 AlphaLightingRemapClass::Array exit routine (?)
DynamicVectorClass<AlphaLightingRemapClass *> AlphaLightingRemapClass::Array;

// gamemd 0x420120 AlphaLightingRemapClass::Allocator::Allocator() (?)
AlphaLightingRemapClass::Allocator::Allocator()
{
	// Nothing: the constructor only answers `this`.
}

// gamemd 0x420130 AlphaLightingRemapClass::Allocator::~Allocator() (?)
AlphaLightingRemapClass::Allocator::~Allocator()
{
	// A bare `ret`: the exit routine 0x40AD80 jumps here with ECX 0x87E8A8.
}

// gamemd 0x40AD60 AlphaLightingRemapClass::TheAllocator initializer (?)
// gamemd 0x40AD80 AlphaLightingRemapClass::TheAllocator exit routine (?)
AlphaLightingRemapClass::Allocator AlphaLightingRemapClass::TheAllocator; // 0x87E8A8

// gamemd 0x4202F0 AlphaLightingRemapClass::AlphaLightingRemapClass(int)
AlphaLightingRemapClass::AlphaLightingRemapClass(int intensityCount)
	: IntensityCount(intensityCount)
	, RefCount(0)
{
	int const top = intensityCount - 1;
	for (int index = 0; index < 0x10000; ++index) {
		// The product is formed unsigned and divided signed (32258 is
		// 254 * 127); the values stay far below the sign bit.
		int level = static_cast<int>((index & 0xFF) * static_cast<unsigned>(index >> 8) * static_cast<unsigned>(top)) / 0x7E02;
		if (top < level) {
			level = top;
		}
		Table[index >> 8][index & 0xFF] = static_cast<unsigned short>(static_cast<unsigned char>(level)) << 8;
	}
}

// gamemd 0x420140 AlphaLightingRemapClass::FindOrAllocate(int)
AlphaLightingRemapClass * AlphaLightingRemapClass::FindOrAllocate(int intensityCount)
{
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i]->IntensityCount == intensityCount) {
			++Array.Items[i]->RefCount;
			return Array.Items[i];
		}
	}

	// The constructor, inlined: raw storage of 0x20008 bytes, the count,
	// a reference count of 0 and the table (only for a block: the
	// executable checks the allocation there).
	AlphaLightingRemapClass * remap = static_cast<AlphaLightingRemapClass *>(::operator new(sizeof(AlphaLightingRemapClass), std::nothrow));
	if constexpr (Fixes::Enabled) {
		// FIX AlphaRemapNoMemory: the executable adds the null answer of a
		// failed allocation to Array and counts a reference through it (a
		// fault); this answers null.
		if (remap == nullptr) {
			return nullptr;
		}
	}
	if (remap != nullptr) {
		remap->IntensityCount = intensityCount;
		remap->RefCount = 0;
		int const top = intensityCount - 1;
		for (int index = 0; index < 0x10000; ++index) {
			// Entry [intensity][alpha] = alpha * intensity * top / 32258
			// (which is 254 * 127), capped at top; only the low byte is
			// kept, in the high byte of the word. The product is a signed
			// 32-bit int.
			int level = ((index & 0xFF) * (index >> 8) * top) / 0x7E02;
			if (top < level) {
				level = top;
			}
			remap->Table[index >> 8][index & 0xFF] = static_cast<unsigned short>(static_cast<unsigned char>(level)) << 8;
		}
	}

	Array.AddItem(remap); // inlined in the original; a failure to grow is ignored
	++remap->RefCount;
	return remap;
}

// gamemd 0x420270 AlphaLightingRemapClass::Release(AlphaLightingRemapClass *)
void AlphaLightingRemapClass::Release(AlphaLightingRemapClass * remap)
{
	if (remap == nullptr) {
		return;
	}
	--remap->RefCount;
	if (remap->RefCount == 0) {
		// FindItemIndex through the vtable, then RemoveItem inlined.
		int const index = Array.FindItemIndex(remap);
		if (index != -1 && index < Array.Count) {
			Array.RemoveItem(index);
		}
		::operator delete(remap);
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for AlphaLightingRemapClass *:
// each is a template body of runtime/vectorclass.h again (tools/vectors.py
// compared its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x420630 VectorClass<AlphaLightingRemapClass *>::~VectorClass() (deleting)
// gamemd 0x420680 DynamicVectorClass<AlphaLightingRemapClass *>::~DynamicVectorClass() (deleting)
template VectorClass<AlphaLightingRemapClass *>::~VectorClass();
// gamemd 0x4203D0 VectorClass<AlphaLightingRemapClass *>::operator==(VectorClass<AlphaLightingRemapClass *> const &) const
template bool VectorClass<AlphaLightingRemapClass *>::operator==(VectorClass<AlphaLightingRemapClass *> const &) const;
// gamemd 0x420410 VectorClass<AlphaLightingRemapClass *>::SetCapacity(int, AlphaLightingRemapClass * *)
template bool VectorClass<AlphaLightingRemapClass *>::SetCapacity(int, AlphaLightingRemapClass * *);
// gamemd 0x420550 DynamicVectorClass<AlphaLightingRemapClass *>::SetCapacity(int, AlphaLightingRemapClass * *)
template bool DynamicVectorClass<AlphaLightingRemapClass *>::SetCapacity(int, AlphaLightingRemapClass * *);
// gamemd 0x4204C0 VectorClass<AlphaLightingRemapClass *>::Clear()
template void VectorClass<AlphaLightingRemapClass *>::Clear();
// gamemd 0x420370 DynamicVectorClass<AlphaLightingRemapClass *>::Clear()
template void DynamicVectorClass<AlphaLightingRemapClass *>::Clear();
// gamemd 0x4204F0 VectorClass<AlphaLightingRemapClass *>::FindItemIndex(AlphaLightingRemapClass * const &) const
template int VectorClass<AlphaLightingRemapClass *>::FindItemIndex(AlphaLightingRemapClass * const &) const;
// gamemd 0x420600 DynamicVectorClass<AlphaLightingRemapClass *>::FindItemIndex(AlphaLightingRemapClass * const &) const
template int DynamicVectorClass<AlphaLightingRemapClass *>::FindItemIndex(AlphaLightingRemapClass * const &) const;
// gamemd 0x420530 VectorClass<AlphaLightingRemapClass *>::GetItemIndex(AlphaLightingRemapClass * const *) const
// gamemd 0x4203A0 VectorClass<AlphaLightingRemapClass *>::GetItemIndex(AlphaLightingRemapClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AlphaLightingRemapClass *>::GetItemIndex(AlphaLightingRemapClass * const *) const;
// gamemd 0x4203C0 VectorClass<AlphaLightingRemapClass *>::GetItem(int) const
template AlphaLightingRemapClass * VectorClass<AlphaLightingRemapClass *>::GetItem(int) const;
