#include "types/warheadtypeclass.h"

#include "types/technotypeclass.h"

WarheadTypeClass ** WarheadTypeClass::ArrayItems = nullptr;
int WarheadTypeClass::ArrayCount = 0;

// gamemd 0x75E080 WarheadTypeClass::GetClassID(ClassID *) const
long WarheadTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xA8C54DA4, 0x11D20F7B, 0x60007281, 0xB55B0508.
	*id = ClassID{0xA8C54DA4, 0x0F7B, 0x11D2, {0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}
