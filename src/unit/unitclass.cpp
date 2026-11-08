#include "unit/unitclass.h"

#include "unittype/unittypeclass.h"

// UnitClass::GetType() const at 0x741490: no pseudocode (vtable-only);
// mov eax, [ecx+0x6C4]; ret.
ObjectTypeClass * UnitClass::GetType() const
{
	return Type;
}
