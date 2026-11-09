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
