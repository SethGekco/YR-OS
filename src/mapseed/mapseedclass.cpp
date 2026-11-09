#include "mapseed/mapseedclass.h"

#include "text/stringtable.h"

// The four are StringTable::LoadString with no extra-data pointer; the
// label is passed in ECX and the null in EDX in the executable, the file
// name "D:\ra2mdpost\MapGen.cpp" (0x82BA48) and the line on the stack.

// gamemd 0x597F80 MapSeedClass::GetUIString_Load()
WideChar const * MapSeedClass::GetUIString_Load()
{
	return StringTable::LoadString("GUI:LoadMapMenu", nullptr, "D:\\ra2mdpost\\MapGen.cpp", 0x15C4);
}

// gamemd 0x597FA0 MapSeedClass::GetUIString_Save()
WideChar const * MapSeedClass::GetUIString_Save()
{
	return StringTable::LoadString("GUI:SaveMapMenu", nullptr, "D:\\ra2mdpost\\MapGen.cpp", 0x15CA);
}

// gamemd 0x597FC0 MapSeedClass::GetUIString_Delete()
WideChar const * MapSeedClass::GetUIString_Delete()
{
	return StringTable::LoadString("GUI:DeleteMapMenu", nullptr, "D:\\ra2mdpost\\MapGen.cpp", 0x15D0);
}

// gamemd 0x597FE0 MapSeedClass::GetUIString_GameSaved()
WideChar const * MapSeedClass::GetUIString_GameSaved()
{
	return StringTable::LoadString("GUI:MapSaved", nullptr, "D:\\ra2mdpost\\MapGen.cpp", 0x15D6);
}
