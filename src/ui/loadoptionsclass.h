#pragma once

#include "platform/systemcall.h"
#include "core/basicstructures.h"

#include <cstdint>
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
	// (?) Runs the dialog for Mode (1 load, 2 save, 3 delete; any other:
	// no dialog, false). Saving first needs SpaceRequirement free on the
	// disk (Game::Free_Disk_Space), else TXT_DISKFULL is shown: false. The
	// dialog (templates 0xB7, 0x2B4, 0x2B5 with the procedures below), its
	// title (control 0x694, slots 5 to 7), the save's description (edit
	// 0x526, Description), the version text 0x40C hidden outside the game
	// frame; Result -1, the dialog's value this object, the list filled
	// (FillList) and the action button (0x40F, 0x6C7, 0x6C8) enabled when
	// it has items; the dialog focused. Until Result is set (UI::Updated
	// gives 2; Callback each turn; the dialog frame refreshed while the
	// game is not active) and then for an action (1, 0x40F, 0x6C7, 0x6C8)
	// with a selection, the selected entry is acted on; each way that
	// fails sets Result -1 again. Load: the entry's CD asked for (its
	// campaign's), the dialog hidden and the cursor too, LoadMission;
	// failing, TXT_ERROR_LOADING_GAME. Save: a description is needed
	// (TXT_MUSTENTER_DESCRIPTION); the entry's file, or a new SAVEnnnn
	// name (the CRT's rand, until no such file exists); an existing file
	// asks TXT_CONFIRM_SAVE; SaveMission behind the hidden dialog, then
	// TXT_ERROR_SAVING_GAME or the saved text (slot 8). Delete: TXT_DELETE_
	// FILE_QUERY with the entry's name; yes deletes it (DeleteMission) and
	// its row, and the dialog stays while rows are left. Last the entries
	// are deleted, the list cleared and the dialog ended. True when Result
	// is 0x40F (a game was loaded). Named by behavior.
	bool Process();
	// (?) The file list `list` filled (a list box of the dialog): the
	// entries deleted and the list cleared; to save, an entry for a new
	// file first (TXT_EMPTY_SLOT; the current game's number, house and
	// campaign, or the session's side and handle without a player; the
	// time now; not valid); then every *.Extension file that is not
	// hidden, system, a directory or temporary and GetFileEntry accepts.
	// With entries: sorted newest first (CompareFileTime, CRT qsort), the
	// rows rebuilt (message 0x4CD, item data the entry) for the entries
	// of this version: a "*" in column 0xC8 for a multiplayer save, the
	// local date (column 0xFF) and time (0x13B) of a set LastWriteTime;
	// then to load the first valid entry of this version selected (its
	// index among all entries, quirk kept), to save or delete the first
	// row. Entries the vector cannot take are left allocated (quirk kept).
	// Named by behavior.
	void FillList(void * list);
	// (?) Whether a file of the dialog's kind can be loaded: the files
	// *.Extension ("*.%3s") searched for the first that is not hidden,
	// system, a directory or temporary (attributes & 0x116), is not
	// SAVEGAME.NET (any case) and that GetFileEntry (slot 4, through the
	// vtable) accepts as of this version. One local entry (a fresh
	// FileEntryClass with no write time) is filled again for each file.
	// FindClose is called even
	// when nothing was found (with INVALID_HANDLE_VALUE; quirk kept). The
	// skirmish and random map dialogs enable their load buttons with it.
	// Named by behavior.
	bool HasLoadableFile();
	// (?) Every entry deleted (operator delete), then the list cleared
	// (its slot 3). The destructor, FillList and Process hold the same
	// steps inline; nothing calls this copy. Wave 23b.
	void ClearEntries();

	// Opens the dialog to save (YRpp's SaveDialog): Mode 2 and
	// `description` as the description, the scenario's shown name
	// (ScenarioClass::Name, +0x1360) when null; then Process.
	bool SaveDialog(WideChar const * description);
	// Opens the dialog to delete: Mode 3, no description, then Process.
	bool DeleteDialog();

	// The three dialogs' procedures (wave 22a; templates 0xB7, 0x2B4 and
	// 0x2B5 of Process). Each answers UI::StandardWndProc's answer when it
	// has one; WM_MOVING (0x216) is Game::OnWindowMoving's answer, WM_PAINT
	// (0xF) runs the dialog's pending fade-out (OwnerDraw::RunPendingFadeOut)
	// and answers 1, 0x497 sets the list's three columns (0x4A6: (0xF9, 2),
	// (0x38, 0xFF), (0, 0x13B)); everything else answers 0. The dialog's
	// value (index 8) is the LoadOptionsClass, whose Result (+0x18) the
	// buttons set. Load: 0x40F (load) clicked, or a double click (LBN_DBLCLK)
	// on the list 0x525 that has items: 0x40F; 0x686 (cancel), any
	// notification: 2. Save: the list 0x527's columns, the edit 0x526 limited
	// to 0x4F characters (EM_LIMITTEXT) first; WM_COMMAND goes to
	// SaveDialogCommand; 0x4DA: Result 1. Delete: 0x686 clicked: 2; 0x6C8
	// clicked: 1. Named by behavior.
	static std::intptr_t OPENYR_CALLBACK LoadDialogProc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);
	static std::intptr_t OPENYR_CALLBACK SaveDialogProc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);
	static std::intptr_t OPENYR_CALLBACK DeleteDialogProc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);
	// The save dialog's WM_COMMAND (a __fastcall: `dialog` in ECX, the
	// control's `id` in EDX): a new selection (LBN_SELCHANGE) in the list
	// 0x527 that has items puts the selected entry's name into the edit
	// 0x526 when the entry is valid and of this version, else the dialog's
	// Description when there is one, then focuses the edit with all of it
	// selected (EM_SETSEL 0, -1); 0x686 clicked: Result 2; 0x6C7 clicked:
	// Result 1. Named by behavior.
	static void SaveDialogCommand(void * dialog, int id, void * control, unsigned notification);

	// (?) The load and delete dialogs' WM_COMMAND as separate __fastcall
	// functions of SaveDialogCommand's shape (`dialog` in ECX, `id` in
	// EDX); their procedures have the same code in line and nothing
	// calls these. Load: 0x40F clicked, or a double click (LBN_DBLCLK) on
	// the list 0x525 (`control`) when it has items: Result 0x40F; 0x686,
	// any notification: 2. Delete: 0x686 clicked: 2; 0x6C8 clicked: 1.
	// The dialog's value is not checked (FIX LoadCommandNullOptions, FIX
	// DeleteCommandNullOptions: nothing stored without one). Named by
	// behavior.
	static void LoadDialogCommand(void * dialog, int id, void * control, unsigned notification);
	static void DeleteDialogCommand(void * dialog, int id, void * control, unsigned notification);

	// (?) A file name SAVEnnnn.Extension (nnnn the CRT's rand in four hex
	// digits, "SAVE%04lX.%3s") that no file has (CCFileClass's Exists),
	// written to `name`, drawn again as long as one has it. The text is
	// not bounded (an Extension of any length is written whole). Process
	// has the same loop in line; nothing calls this. Named by behavior.
	void MakeNewName(char * name);

	// (?) The file list's qsort comparator: two FileEntryClass pointers,
	// their LastWriteTime compared (CompareFileTime) and the answer negated,
	// the newest first. Named by behavior.
	static int NewestFirst(void const * left, void const * right);

	unsigned Mode = 0;                          // +0x04  LoadOptionsMode
	char const * Extension = nullptr;           // +0x08  "SAV", "SED" for MapSeedClass
	WideChar const * Description = nullptr;     // +0x0C
	unsigned SpaceRequirement = 0;              // +0x10
	void (*Callback)() = nullptr;               // +0x14  (?) called each turn of Process's wait
	int Result = 0;                             // +0x18  (?) the dialog's answer: -1 while it runs
	unsigned unknown_1C = 0;                    // +0x1C
	DynamicVectorClass<FileEntryClass *> FileEntries; // +0x20
};
