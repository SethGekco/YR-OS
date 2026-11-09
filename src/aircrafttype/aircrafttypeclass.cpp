#include "aircrafttype/aircrafttypeclass.h"

#include "types/technotypeclass.h"  // ClassID

DynamicVectorClass<AircraftTypeClass *> AircraftTypeClass::Array;

// gamemd 0x41CB70 AircraftTypeClass::GetFoundationData(bool) const
CellStruct * AircraftTypeClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib;
	static CellStruct data[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	return data;
}

// gamemd 0x41CEB0 AircraftTypeClass::GetClassID(ClassID *) const
long AircraftTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xAE8B33D9, 0x11D2061C, 0x6000A4AC, 0xB55B0508.
	*id = ClassID{0xAE8B33D9, 0x061C, 0x11D2, {0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}
