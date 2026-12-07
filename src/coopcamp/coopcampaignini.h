#pragma once

#include "core/basicstructures.h"
#include "ini/cciniclass.h"
#include "runtime/vectorclass.h"
#include "runtime/wstring.h"

// (?) The cooperative campaigns of CoopCampMD.ini: the file's INI itself
// (a CCINIClass at +0, the vtable 0x7E1AF4) with the campaigns read from
// it, one global at 0x89F518 (the executable's source file was
// coopcamp.cpp). YRpp has no declaration: every name here is chosen by
// behavior. Each reader loads the file first when it has not been loaded.
//
// Not converted: its users that choose and save a campaign (0x49CAF0,
// 0x49CCF0, 0x49D680) and the dialog code (0x5C1470 and its neighbours).
class CoopCampaignINIClass : public CCINIClass
{
public:
	// The three names of one map line ("Map%d=a,b,c"), 0x104 bytes each.
	using MapNames = char[3][0x104];

	// One campaign, 0x4C bytes. The executable's array constructor builds
	// only the lists and the strings; the other fields stay as the
	// allocator left them. Decision: zero here.
	struct Entry
	{
		int Index = 0;                    // +0x00  the key's index in [Campaigns]
		WideChar * Name = nullptr;        // +0x04  CampaignName's string-table text, 0x102 bytes
		char MapCount = 0;                // +0x08  NumberOfCampaignMaps, cut to a byte
		MapNames * Maps = nullptr;        // +0x0C  one entry a map
		DynamicVectorClass<DynamicVectorClass<char *> *> Players; // +0x10  a list a map: CampaignPlayer%d's names
		DynamicVectorClass<DynamicVectorClass<char *> *> Enemies; // +0x28  a list a map: CampaignEnemy%d's names
		char * AI = nullptr;              // +0x40  CampaignAI ("Easy" when missing)
		Wstring LoadScreen;               // +0x44  CampaignLoadScreen
		Wstring LoadScreenPalette;        // +0x48  CampaignLoadScreenPallet

		// The members' destructors (the Wstrings, then the two lists).
		// The executable's vector deleting form (0x49E7C0) is what
		// `delete[] Entries` runs here.
		~Entry();
	};

	// The CCINIClass, nothing loaded (0x49DA60; the initializer 0x49B390
	// builds the same in line): only Loaded is written, Entries and Count
	// keep what the memory held (zero for the global; FIX
	// CoopIniCtorZeroed in the body clears them).
	CoopCampaignINIClass();

	// With a list: for each of the Count campaigns, when it has a map
	// block its Name, AI and map block are freed (quirk kept: without one
	// they are not); every name of every enemy and player list freed, each
	// list emptied (slot 3) and deleted, then both outer lists emptied;
	// the array deleted, the pointer cleared and Loaded cleared (Count is
	// left). Then INIClass's destructor (0x49E510, which the global's
	// exit routine 0x49B420 calls).
	~CoopCampaignINIClass() override;

	CoopCampaignINIClass(CoopCampaignINIClass const &) = delete;
	CoopCampaignINIClass & operator=(CoopCampaignINIClass const &) = delete;

	// Reads CoopCampMD.ini (a CCFileClass, no digest) into this INI. When
	// that fails: no list, a Count of 0, not loaded (an earlier list is not
	// freed). Else Count is the number of keys of [Campaigns] (0 and no
	// list when below 1) and a list of that many campaigns is made; for
	// each key that has a name, its value names the campaign's section:
	// NumberOfCampaignMaps (0 when missing), CampaignName looked up in the
	// string table (only when the key is there; the executable's wcscpy
	// into its 0x102-byte block is unbounded, FIX CoopCampaignNameBound
	// cuts it at 0x80 characters),
	// CampaignLoadScreen and CampaignLoadScreenPallet (empty when missing),
	// CampaignAI (default "Easy"), the key's index; a block of that many
	// maps (none for a negative count), and for each map k from 1:
	// "Map<k>" split at commas into its three names (as many as there are),
	// a new player list with the names of "CampaignPlayer<k>" and a new
	// enemy list with those of "CampaignEnemy<k>" (each a copy). Then
	// loaded. The values pass through Buffer.
	void Load();

	// The campaign `index` into `*result` and true; null and false for an
	// index outside 0 .. Count - 1.
	bool GetEntry(int index, Entry ** result);

	// The first campaign with a map name that `name` starts with
	// (case-insensitively, _strnicmp over the map name's length) into
	// `*result`, and true; false (`*result` untouched) when none has. The
	// names are tried by position: the first name of every map, then the
	// second, then the third. Quirk kept: an empty name matches any.
	bool FindEntry(char const * name, Entry ** result);

	// Count into `*result`; answers Loaded.
	bool GetCount(int * result);

	// Every campaign's Name copied into `names` (its capacity set to Count
	// through slot 2, each copy 0x102 bytes in Items; the count is not
	// touched). False, and nothing done, when the file does not load.
	// The executable's wcscpy reads through a campaign's null Name (no
	// CampaignName) and faults; FIX CoopIniNamesNullName in the body gives
	// an empty copy.
	bool GetNames(VectorClass<WideChar *> & names);

	static CoopCampaignINIClass Instance; // 0x89F518
	static char Buffer[0x80];             // 0x89F5D8  the values read

	Entry * Entries;      // +0x58  not written by the constructor
	int Count;            // +0x5C  not written by the constructor
	bool Loaded = false;  // +0x60
};
