#include "aircraft/aircraftclass.h"

#include "aircrafttype/aircrafttypeclass.h"

// AircraftClass::GetType() const at 0x41C200: no pseudocode (vtable-only);
// mov eax, [ecx+0x6C4]; ret.
ObjectTypeClass * AircraftClass::GetType() const
{
	return Type;
}

// AircraftClass::GetUIName() const at 0x41C1D0: no pseudocode
// (vtable-only); mov eax, [ecx+0x6C4]; mov eax, [eax+0x60]; ret: the type's
// UIName, read without a null check.
WideChar const * AircraftClass::GetUIName() const
{
	return Type->UIName;
}
