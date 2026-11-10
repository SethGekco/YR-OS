#pragma once

#include "core/basicstructures.h"

// The random-map generator's dialog (YRpp MapSeedClass, a LoadOptionsClass).
// The four string slots of its vtable are converted (slots 5 to 8, the
// texts the load/save dialog shows) and the description text (0x595710);
// the class itself, its base and its other members are later conversions
// (MERGE: MapSeedClass).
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

	// (?) Copies the string table's TXT_RANDOM_MAP_DESCRIPTION into
	// DescriptionBuffer (StringTable::LoadFile calls it on Instance once
	// the table is in memory). Named by behavior.
	void LoadDescription();

	static MapSeedClass Instance; // 0xABDFD8

	// The fields before +0x78 (the LoadOptionsClass base and the sixteen
	// generator settings from Theater to Seed) come with the functions
	// that read them.
	WideChar DescriptionBuffer[0x80] = {}; // +0x78
};
