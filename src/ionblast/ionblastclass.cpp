#include "ionblast/ionblastclass.h"

DynamicVectorClass<IonBlastClass *> IonBlastClass::Array;

// gamemd 0x53CB10 IonBlastClass::IonBlastClass(CoordStruct)
IonBlastClass::IonBlastClass(CoordStruct location)
{
	Location = location;
	Lifetime = 0;
	DisableIonBeam = 0;
	Array.AddItem(this); // inlined in the original
}

// gamemd 0x53CB90 IonBlastClass::~IonBlastClass()
IonBlastClass::~IonBlastClass()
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

// gamemd 0x53D8E0 IonBlastClass::RingOffset(Point2D *, int) (?)
Point2D * IonBlastClass::RingOffset(Point2D * result, int index)
{
	int n = index - 1;
	int ring = 1;
	if (n >= 8) {
		int size = 8;
		do {
			n -= size;
			size += 8;
			++ring;
		} while (n >= size);
	}
	if (n < ring * 2 + 1) {
		result->X = ring;
		result->Y = n - ring;
	} else if (n < ring * 4 + 1) {
		result->X = ring * 3 - n;
		result->Y = ring;
	} else if (n < ring * 6 + 1) {
		result->X = -ring;
		result->Y = ring * 5 - n;
	} else {
		result->X = n - ring * 7;
		result->Y = -ring;
	}
	return result;
}

// gamemd 0x53D960 IonBlastClass::RingIndex(int, int) (?)
int IonBlastClass::RingIndex(int x, int y)
{
	if (x == 0 && y == 0) {
		return 0;
	}
	// cdq / xor / sub: the absolute values (INT_MIN stays itself).
	auto const magnitude = [](int value) {
		return static_cast<int>(value < 0 ? 0u - static_cast<unsigned>(value) : static_cast<unsigned>(value));
	};
	int ring = magnitude(y);
	if (magnitude(x) > ring) {
		ring = magnitude(x);
	}
	// The sums wrap in 32 bits, as the original's lea and add do.
	unsigned base = 1;
	for (int k = 1; k < ring; ++k) {
		base += static_cast<unsigned>(k) * 8u;
	}
	unsigned const r = static_cast<unsigned>(ring);
	if (x == ring) {
		return static_cast<int>(base + static_cast<unsigned>(y) + r);
	}
	if (y == ring) {
		return static_cast<int>(base + (r * 3u - static_cast<unsigned>(x)));
	}
	if (x == static_cast<int>(0u - r)) { // neg
		return static_cast<int>(base + (r * 5u - static_cast<unsigned>(y)));
	}
	return static_cast<int>(base + r * 7u + static_cast<unsigned>(x));
}

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to IonBlastClass; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
// gamemd 0x53DAE0 VectorClass<IonBlastClass *>::SetCapacity(int, IonBlastClass * *)
template bool VectorClass<IonBlastClass *>::SetCapacity(int, IonBlastClass * *);
// gamemd 0x53DB90 VectorClass<IonBlastClass *>::Clear()
template void VectorClass<IonBlastClass *>::Clear();
// gamemd 0x53DC20 DynamicVectorClass<IonBlastClass *>::SetCapacity(int, IonBlastClass * *)
template bool DynamicVectorClass<IonBlastClass *>::SetCapacity(int, IonBlastClass * *);
// gamemd 0x53DA40 DynamicVectorClass<IonBlastClass *>::Clear()
template void DynamicVectorClass<IonBlastClass *>::Clear();
// gamemd 0x53DCD0 DynamicVectorClass<IonBlastClass *>::FindItemIndex(IonBlastClass * const &) const
template int DynamicVectorClass<IonBlastClass *>::FindItemIndex(IonBlastClass * const &) const;

#include "runtime/vectorclass.h"

// The vector functions the executable holds for IonBlastClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x53DD00 VectorClass<IonBlastClass *>::~VectorClass() (deleting)
// gamemd 0x53DD50 DynamicVectorClass<IonBlastClass *>::~DynamicVectorClass() (deleting)
template VectorClass<IonBlastClass *>::~VectorClass();
// gamemd 0x53DAA0 VectorClass<IonBlastClass *>::operator==(VectorClass<IonBlastClass *> const &) const
template bool VectorClass<IonBlastClass *>::operator==(VectorClass<IonBlastClass *> const &) const;
// gamemd 0x53DBC0 VectorClass<IonBlastClass *>::FindItemIndex(IonBlastClass * const &) const
template int VectorClass<IonBlastClass *>::FindItemIndex(IonBlastClass * const &) const;
// gamemd 0x53DC00 VectorClass<IonBlastClass *>::GetItemIndex(IonBlastClass * const *) const
// gamemd 0x53DA70 VectorClass<IonBlastClass *>::GetItemIndex(IonBlastClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<IonBlastClass *>::GetItemIndex(IonBlastClass * const *) const;
// gamemd 0x53DA90 VectorClass<IonBlastClass *>::GetItem(int) const
template IonBlastClass * VectorClass<IonBlastClass *>::GetItem(int) const;
