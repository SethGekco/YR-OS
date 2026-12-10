#include "map/gamemapface.h"

#include "display/displayclass.h"
#include "map/mapclass.h"

// Not a game function (see map/gamemapface.h).

GameMapFace GameMapFace::Instance;

long OPENYR_SYSTEM_CALL GameMapFace::QueryInterface(ClassID const & interfaceId, void ** out)
{
	MapClass & map = DisplayClass::Instance; // 0x87F7E8
	long const result = map.QueryInterface(interfaceId, out); // 0x4F4240
	if (result == 0 && *out == &map) {
		*out = this;
	}
	return result;
}

unsigned long OPENYR_SYSTEM_CALL GameMapFace::AddRef()
{
	MapClass & map = DisplayClass::Instance;
	return map.AddRef(); // 0x40D230
}

unsigned long OPENYR_SYSTEM_CALL GameMapFace::Release()
{
	MapClass & map = DisplayClass::Instance;
	return map.Release();
}

unsigned GameMapFace::Is_Visible(CellStruct cell)
{
	MapClass const & map = DisplayClass::Instance;
	return map.IsCellMapped(cell) ? 1u : 0u; // 0x5656D0
}
