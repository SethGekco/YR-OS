#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"
#include "ui/fileentryclass.h"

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

	// Slot 1 (+0x04): loads the saved game `name` (behind a "loading"
	// dialog, the cursor's hide count restored).
	virtual bool LoadMission(char const * name);
	// Slot 2 (+0x08): saves the game as `name` with `description`.
	virtual bool SaveMission(char const * name, WideChar const * description);
	// Slot 3 (+0x0C): deletes the file `name` (DeleteFileA answering 1).
	virtual bool DeleteMission(char const * name);
	// Slot 4 (+0x10): fills `entry` from a found file (`findData` is a
	// WIN32_FIND_DATAA const & in the original).
	virtual bool GetFileEntry(FileEntryClass & entry, void const * findData);
	// Slots 5 to 8 (+0x14 to +0x20): the dialog's texts from the string
	// table: GUI:LoadMissionMenu, GUI:SaveMissionMenu,
	// GUI:DeleteMissionMenu and TXT_GAME_WAS_SAVED.
	virtual WideChar const * GetUIString_Load();
	virtual WideChar const * GetUIString_Save();
	virtual WideChar const * GetUIString_Delete();
	virtual WideChar const * GetUIString_GameSaved();

	unsigned Mode = 0;                          // +0x04  LoadOptionsMode
	char const * Extension = nullptr;           // +0x08  "SAV", "SED" for MapSeedClass
	WideChar const * Description = nullptr;     // +0x0C
	unsigned SpaceRequirement = 0;              // +0x10
	unsigned unknown_14 = 0;                    // +0x14
	unsigned unknown_18 = 0;                    // +0x18
	unsigned unknown_1C = 0;                    // +0x1C
	DynamicVectorClass<FileEntryClass *> FileEntries; // +0x20
};
