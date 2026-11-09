#pragma once

#include "core/basicstructures.h"

// The random-map generator's dialog (YRpp MapSeedClass, a LoadOptionsClass).
// Only the four string slots of its vtable are converted (slots 5 to 8,
// the texts the load/save dialog shows); the class itself, its base and
// its other members are later conversions (MERGE: MapSeedClass).
class MapSeedClass
{
public:
	// The dialog's title strings from the string table: GUI:LoadMapMenu,
	// GUI:SaveMapMenu, GUI:DeleteMapMenu and GUI:MapSaved (the source
	// file and line passed along are MapGen.cpp 5572, 5578, 5584, 5590).
	static WideChar const * GetUIString_Load();
	static WideChar const * GetUIString_Save();
	static WideChar const * GetUIString_Delete();
	static WideChar const * GetUIString_GameSaved();
};
