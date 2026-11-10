#include "types/tiberiumclass.h"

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
