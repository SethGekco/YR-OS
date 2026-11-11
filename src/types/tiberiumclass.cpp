#include "types/tiberiumclass.h"

#include "map/mapclass.h"

#include "types/technotypeclass.h"

TiberiumClass ** TiberiumClass::ArrayItems = nullptr;
int TiberiumClass::ArrayCount = 0;

// gamemd 0x721E40 TiberiumClass::GetClassID(ClassID *) const
long TiberiumClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xC53DD373, 0x11D2151E, 0x60007581, 0xB55B0508.
	*id = ClassID{0xC53DD373, 0x151E, 0x11D2, {0x81, 0x75, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x7220A0 TiberiumClass::GetSizeMax(ULARGE_INTEGER *) const
long TiberiumClass::GetSizeMax(unsigned long long * size) const
{
	long const result = AbstractClass::GetSizeMax(size);
	// The answer is a 32-bit HRESULT: negative (E_POINTER) leaves `size`
	// alone.
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// Only the low dword is added to (add [esi], ecx): quirk kept.
	unsigned const low = static_cast<unsigned>(*size) + static_cast<unsigned>(Debris.Count) * 4u + 4u;
	*size = (*size & 0xFFFFFFFF00000000ull) | low;
	return 0;
}

// gamemd 0x722140 TiberiumClass::PointerExpired(AbstractClass *, bool)
void TiberiumClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	// From the last entry down; DynamicVectorClass::RemoveItem inlined.
	for (int i = Debris.Count - 1; i >= 0; --i) {
		if (reinterpret_cast<AbstractClass *>(Debris.Items[i]) == object) {
			Debris.RemoveItem(i);
		}
	}
	if (reinterpret_cast<AbstractClass *>(Image) == object) {
		Image = nullptr;
	}
}

// gamemd 0x722AB0 TiberiumClass::ClearSpreadCell(CellStruct const &) (?)
void TiberiumClass::ClearSpreadCell(CellStruct const & cell)
{
	int const index = ToSurfaceIndex(cell);
	// The count is read again after every store, as in the original.
	for (int i = 0; i < ArrayCount; ++i) {
		ArrayItems[i]->SpreadLogic.CellIndexesWithTiberium[index] = false;
	}
}

// The vector functions the executable holds for TiberiumClass *: byte for byte the
// template bodies of runtime/vectorclass.h (each compared with the
// instantiation the template was converted from).
// gamemd 0x7239F0 VectorClass<TiberiumClass *>::~VectorClass() (deleting)
// gamemd 0x723A40 DynamicVectorClass<TiberiumClass *>::~DynamicVectorClass() (deleting)
template VectorClass<TiberiumClass *>::~VectorClass();
// gamemd 0x723790 VectorClass<TiberiumClass *>::operator==(VectorClass<TiberiumClass *> const &) const
template bool VectorClass<TiberiumClass *>::operator==(VectorClass<TiberiumClass *> const &) const;
// gamemd 0x7237D0 VectorClass<TiberiumClass *>::SetCapacity(int, TiberiumClass * *)
template bool VectorClass<TiberiumClass *>::SetCapacity(int, TiberiumClass * *);
// gamemd 0x723910 DynamicVectorClass<TiberiumClass *>::SetCapacity(int, TiberiumClass * *)
template bool DynamicVectorClass<TiberiumClass *>::SetCapacity(int, TiberiumClass * *);
// gamemd 0x723880 VectorClass<TiberiumClass *>::Clear()
template void VectorClass<TiberiumClass *>::Clear();
// gamemd 0x723730 DynamicVectorClass<TiberiumClass *>::Clear()
template void DynamicVectorClass<TiberiumClass *>::Clear();
// gamemd 0x7238B0 VectorClass<TiberiumClass *>::FindItemIndex(TiberiumClass * const &) const
template int VectorClass<TiberiumClass *>::FindItemIndex(TiberiumClass * const &) const;
// gamemd 0x7239C0 DynamicVectorClass<TiberiumClass *>::FindItemIndex(TiberiumClass * const &) const
template int DynamicVectorClass<TiberiumClass *>::FindItemIndex(TiberiumClass * const &) const;
// gamemd 0x7238F0 VectorClass<TiberiumClass *>::GetItemIndex(TiberiumClass * const *) const
// gamemd 0x723760 VectorClass<TiberiumClass *>::GetItemIndex(TiberiumClass * const *) const (the DynamicVectorClass vtable's copy)
template int VectorClass<TiberiumClass *>::GetItemIndex(TiberiumClass * const *) const;
// gamemd 0x723780 VectorClass<TiberiumClass *>::GetItem(int) const
template TiberiumClass * VectorClass<TiberiumClass *>::GetItem(int) const;
