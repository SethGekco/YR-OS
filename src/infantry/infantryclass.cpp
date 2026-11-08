#include "infantry/infantryclass.h"

#include "infantrytype/infantrytypeclass.h"

// InfantryClass::GetType() const at 0x51FAF0: no pseudocode (vtable-only);
// mov eax, [ecx+0x6C0]; ret.
ObjectTypeClass * InfantryClass::GetType() const
{
	return Type;
}
