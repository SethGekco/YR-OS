#pragma once

#include "core/basicstructures.h"
#include "ui/loadoptionsclass.h"

// The random-map generator's dialog (YRpp MapSeedClass, a LoadOptionsClass;
// vtable 0x7ED8E4): the generator's sixteen settings, saved to and loaded
// from ".SED" files ([RandomMap], the keys named below), and the
// description shown with them.
class MapSeedClass : public LoadOptionsClass
{
public:
	// LoadOptionsClass's construction; then the settings' defaults (map
	// type 1, resources 1, time 1, two players, seed -1, the rest 0), the
	// "SED" extension (0x82BA60), Description pointing at DescriptionBuffer
	// (emptied) and, when the string table is loaded, the description text
	// copied in (LoadDescription's body, inlined).
	MapSeedClass();

	// Slot 0: LoadOptionsClass's destructor (0x558790, called), nothing of
	// its own.
	~MapSeedClass() override;

	// Slot 1 (+0x04): reads the settings back from the file `name`:
	// [RandomMap] Description into DescriptionBuffer (at most 0x80 units,
	// TXT_RANDOM_MAP_DESCRIPTION's text when missing) and each setting
	// (ReadInteger, the current value the default). False for a null name
	// or a file that does not load.
	bool LoadMission(char const * name) override;
	// Slot 2 (+0x08): writes the settings to the file `name` (an INI of the
	// one section [RandomMap]: Description, then Width, Height, NumPlayers,
	// Seed, MapType, Theater, Time, RegionSize, Ruggedness, Accessibility,
	// WaterAmount, Tiberium, TiberiumLayout, Vegetation, UrbanPresence and
	// Resources); a `description` given is copied into DescriptionBuffer
	// first. True unless the name is null; the write's own answer is not
	// looked at.
	bool SaveMission(char const * name, WideChar const * description) override;
	// Slot 3 (+0x0C): LoadOptionsClass's DeleteMission (called directly).
	bool DeleteMission(char const * name) override;
	// Slot 4 (+0x10): not converted (0x597D60 reads the description of a
	// found file; the find data's layout is LoadOptionsClass's question).
	bool GetFileEntry(FileEntryClass & entry, void const * findData) override;

	// Slots 5 to 8: the dialog's title strings from the string table:
	// GUI:LoadMapMenu, GUI:SaveMapMenu, GUI:DeleteMapMenu and
	// GUI:MapSaved (the source file and line passed along are MapGen.cpp
	// 5572, 5578, 5584, 5590). `this` is not read.
	WideChar const * GetUIString_Load() override;
	WideChar const * GetUIString_Save() override;
	WideChar const * GetUIString_Delete() override;
	WideChar const * GetUIString_GameSaved() override;

	// (?) Copies the string table's TXT_RANDOM_MAP_DESCRIPTION into
	// DescriptionBuffer (StringTable::LoadFile calls it on Instance once
	// the table is in memory). Named by behavior.
	void LoadDescription();

	static MapSeedClass Instance; // 0xABDFD8

	// The settings, named by the keys the files hold them under.
	int Theater = 0;        // +0x38
	int MapType = 0;        // +0x3C
	int Resources = 0;      // +0x40
	int Ruggedness = 0;     // +0x44
	int Time = 0;           // +0x48
	int WaterAmount = 0;    // +0x4C
	int NumPlayers = 0;     // +0x50
	int Tiberium = 0;       // +0x54
	int TiberiumLayout = 0; // +0x58
	int Vegetation = 0;     // +0x5C
	int UrbanPresence = 0;  // +0x60
	int Width = 0;          // +0x64
	int Height = 0;         // +0x68
	int Accessibility = 0;  // +0x6C
	int RegionSize = 0;     // +0x70
	int Seed = 0;           // +0x74
	WideChar DescriptionBuffer[0x80] = {}; // +0x78
};
