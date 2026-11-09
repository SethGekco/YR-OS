#include "terraintype/terraintypeclass.h"

// gamemd 0x71DE40 TerrainTypeClass::GetFoundationData(bool) const
CellStruct * TerrainTypeClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib; // not read
	CellStruct * const data = FoundationData;
	if (data == nullptr) {
		// The fallback is a function-local static of the executable at
		// 0xB0ED78, initialized on the first call to the terminator alone.
		static CellStruct terminator[1] = {{0x7FFF, 0x7FFF}};
		return terminator;
	}
	return data;
}
