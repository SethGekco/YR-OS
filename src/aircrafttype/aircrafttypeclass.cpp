#include "aircrafttype/aircrafttypeclass.h"

DynamicVectorClass<AircraftTypeClass *> AircraftTypeClass::Array;

// gamemd 0x41CB70 AircraftTypeClass::GetFoundationData(bool) const
CellStruct * AircraftTypeClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib;
	static CellStruct data[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	return data;
}
