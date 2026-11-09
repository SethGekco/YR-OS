#include "aircraft/aircraftclass.h"

#include "aircrafttype/aircrafttypeclass.h"

// gamemd 0x41C200 AircraftClass::GetType() const
ObjectTypeClass * AircraftClass::GetType() const
{
	return Type;
}

// gamemd 0x41C1D0 AircraftClass::GetUIName() const
// The type's UIName, read without a null check.
WideChar const * AircraftClass::GetUIName() const
{
	return Type->UIName;
}
