#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"
#include "ui/fileentryclass.h"

// The fields of a found file that GetFileEntry reads, in the layout of
// Win32's WIN32_FIND_DATAA (0x140 bytes): what `findData` points at.
struct FindFileData
{
	unsigned FileAttributes = 0;        // +0x000
	unsigned CreationTime[2] = {};      // +0x004  a FILETIME (low, high)
	unsigned LastAccessTime[2] = {};    // +0x00C
	unsigned LastWriteTime[2] = {};     // +0x014
	unsigned FileSizeHigh = 0;          // +0x01C
	unsigned FileSizeLow = 0;           // +0x020
	unsigned Reserved[2] = {};          // +0x024
	char FileName[260] = {};            // +0x02C
	char AlternateFileName[14] = {};    // +0x130
};

static_assert(sizeof(FindFileData) == 0x140, "FindFileData is WIN32_FIND_DATAA's 0x140 bytes");

// The load/save/delete dialog of saved games (YRpp LoadOptionsClass.h;
// vtable 0x7ED2E4, 9 slots; 0x38 bytes). MapSeedClass, the random map
// dialog, is one with its own extension and strings. YRpp lists the
// mission functions as static; in the executable they are the vtable's
// slots 1 to 4 (thiscall, `this` unused). Wave 14a, dialog pass.
class LoadOptionsClass
{
public:
	// The "SAV" extension (0x829EA0), 0x800 of space needed, no entries
	// (the list cleared through its slot 3).
	LoadOptionsClass();
	// Slot 0: every entry deleted, the list cleared.
	virtual ~LoadOptionsClass();

	// Slot 1 (+0x04): loads the saved game `name` behind a status dialog
	// (TXT_LOADING; UI::BeginStatusDialog, focused): the cursor hidden,
	// the scenario marked as not started, the battlefield inactive and the
	// session paused (SessionClass::Pause) before ScenarioClass::LoadGame;
	// then the cursor's hide count put back to what it was and the dialog
	// ended. Answers what LoadGame answered.
	virtual bool LoadMission(char const * name);
	// Slot 2 (+0x08): saves the game as `name` with `description` behind a
	// status dialog (TXT_SAVING_GAME): the cursor hidden, ScenarioClass::
	// SaveGame (with false), the cursor shown once and the dialog ended.
	virtual bool SaveMission(char const * name, WideChar const * description);
	// Slot 3 (+0x0C): deletes the file `name` (DeleteFileA answering 1).
	virtual bool DeleteMission(char const * name);
	// Slot 4 (+0x10): fills `entry` from a found file (`findData` is a
	// WIN32_FIND_DATAA const & in the original). False for SAVEGAME.NET
	// (any case) and for a file whose summary cannot be read
	// (SavegameInformation::ReadFromFile); otherwise the entry takes the
	// summary's description, scenario number (TechLevel), campaign, game
	// type and house, is marked valid and, unless its internal version is
	// Game::Savegame_Magic, of the wrong version; Filename is the file's
	// name (its short name when the name is empty) and LastWriteTime the
	// file's. HouseIndex is left alone.
	virtual bool GetFileEntry(FileEntryClass & entry, void const * findData);
	// Slots 5 to 8 (+0x14 to +0x20): the dialog's texts from the string
	// table: GUI:LoadMissionMenu, GUI:SaveMissionMenu,
	// GUI:DeleteMissionMenu and TXT_GAME_WAS_SAVED.
	virtual WideChar const * GetUIString_Load();
	virtual WideChar const * GetUIString_Save();
	virtual WideChar const * GetUIString_Delete();
	virtual WideChar const * GetUIString_GameSaved();

	// Opens the dialog to load (YRpp's LoadDialog): Mode 1 (load) and no
	// description, then the dialog run (Process); answers what it answered.
	bool LoadDialog();
	// (?) Runs the dialog for Mode (1 load, 2 save, 3 delete): pending
	// (0x558DD0, 2080 bytes, the Win32 dialog and its file list). Named by
	// behavior.
	bool Process();

	unsigned Mode = 0;                          // +0x04  LoadOptionsMode
	char const * Extension = nullptr;           // +0x08  "SAV", "SED" for MapSeedClass
	WideChar const * Description = nullptr;     // +0x0C
	unsigned SpaceRequirement = 0;              // +0x10
	unsigned unknown_14 = 0;                    // +0x14
	unsigned unknown_18 = 0;                    // +0x18
	unsigned unknown_1C = 0;                    // +0x1C
	DynamicVectorClass<FileEntryClass *> FileEntries; // +0x20
};
