#pragma once

#include "core/basicstructures.h"

namespace Platform {
struct PropertySetStorage;
struct Storage;
struct StorageStream;
} // namespace Platform

// The summary of a saved game, kept in the save's property set (YRpp
// LoadOptionsClass.h, SavegameInformation; 0x3F4 bytes). The saving code
// (ScenarioClass::SaveGame 0x67CEF0) fills one and writes it (Write
// 0x6812E0); the load dialog reads one back from each file
// (ReadFromFile 0x67FD20, Read 0x681840) to list it
// (LoadOptionsClass::GetFileEntry). The accessors are named by behavior
// (YRpp names only the fields). Wave 15a.
class SavegameInformation
{
public:
	// Both versions 0, no campaign (-1), scenario 0, game type 0, every
	// text empty (its first character cleared) and every time 0.
	SavegameInformation();

	// (?) The save's version: SaveGame sets 1.
	void SetVersion(int version);
	int GetVersion() const;
	// (?) The executable's stamp the save was made with
	// (Game::Savegame_Magic when it is saved).
	void SetInternalVersion(int version);
	int GetInternalVersion() const;

	// (?) The texts are copied with wcsncpy/strncpy, at most one less than
	// the field holds; the field's last character is cleared first, so the
	// copy always ends there.
	void SetScenarioDescription(WideChar const * text);
	WideChar const * GetScenarioDescription() const;
	void SetPlayerHouse(WideChar const * text);
	WideChar const * GetPlayerHouse() const;

	void SetCampaign(int campaign);
	int GetCampaign() const;
	void SetScenarioNumber(int number);
	int GetScenarioNumber() const;

	void SetUnknown190(char const * text);
	char const * GetUnknown190() const;
	void SetPlayerName(char const * text);
	char const * GetPlayerName() const;
	void SetExecutableName(char const * text);
	char const * GetExecutableName() const;

	// (?) The times are FILETIMEs (low, high), copied in and out whole
	// (the getters fill `time`).
	void SetStartTime(unsigned const * time);
	void GetStartTime(unsigned * time) const;
	void SetPlayTime(unsigned const * time);
	void GetPlayTime(unsigned * time) const;
	void SetLastSaveTime(unsigned const * time);
	void GetLastSaveTime(unsigned * time) const;

	void SetGameType(int type);
	int GetGameType() const;

	// Reads the summary of the saved game `fileName` into `info`: false
	// when the file cannot be opened as a save or the summary cannot be
	// read. A __fastcall. The name is widened (MultiByteToWideChar into 64
	// units) and the file opened as a compound file (StgOpenStorage, read
	// and write, exclusive: Platform::Stg_Open_Storage), then read (Read)
	// and let go. A name of 64 bytes or more does not fit and goes on as
	// the unterminated units and what follows them on the stack (see FIX
	// ReadFromFileNameBound).
	static bool ReadFromFile(char const * fileName, SavegameInformation * info);

	// (?) A lone ret placed after ReadFromFile (0x67FDC0); nothing calls
	// it (wave 25b). Named by behavior.
	static void DoNothing();

	// Writes the summary into the saved game `storage`; an HRESULT (0 when
	// all went in; E_POINTER without a storage). When the storage has
	// property sets (IPropertySetStorage) every value goes into the summary
	// property set (FMTID_SummaryInformation) under its id: the scenario
	// description 2 and the player's house 3 (texts), the version 9 and
	// the internal version 16 (VT_I4), the start time 12, the last save
	// time 13 and the play time 10 (VT_FILETIME), the executable's name 18
	// and the player's name twice, 4 and 8 (texts), the scenario number
	// 100, the campaign 101 and the game type 102 (VT_I4). Then, with or
	// without property sets, the same values in the same order each go into
	// a stream of their own named after the id (StreamName): the texts
	// wide with their terminator, the numbers 4 bytes, the times 8. The
	// first failure ends it with its HRESULT. unknown_190 is not saved.
	long Write(Platform::Storage * storage);
	// Reads the summary back from `storage`; an HRESULT (E_POINTER without
	// a storage). From the summary property set when the storage has one
	// and the description (2) reads from it; then the house, the two
	// versions, the three times, the executable's name (18), the player's
	// name (4; 8 is not read), the scenario number, the campaign and the
	// game type, each left at its cleared value (empty, 0) when the set
	// lacks it. Otherwise from the streams, in the same order; a stream
	// that is missing is an error there. Any other failure ends it with its
	// HRESULT, the fields read so far kept. The texts go through 256-unit
	// buffers and are copied in with wcscpy/strcpy, which run on past a
	// field into the fields after it when the text is longer (kept: the
	// copy is made into the object's bytes, which it never leaves).
	// The buffers are not cleared, and a text cut at 128 units by wcsncpy
	// or WideCharToMultiByte is unterminated there, so the copy takes what
	// the stack held after it (see FIX SavegameReadBuffersCleared). A
	// storage that answers success without the stream or property set
	// raises a COM error (0x7DC720 with E_POINTER) nothing catches, here
	// and in every helper below (see FIX SavegameEmptyHolder).
	long Read(Platform::Storage * storage);

	// (?) The stream the value with property id `id` is kept in when the
	// storage has no property sets: the table at 0x83D658 (ids 2, 3, 9,
	// 16, 12, 13, 10, 18, 4, 8, 100, 101 and 102: "Scenario Description",
	// "Player House", "Version", "Internal Version", "Start Time", "Last
	// Save Time", "Play Time", "Executable Name", "Player Name", "Player
	// Name2", "Scenario Number", "Campaign", "GameType"); null for an id
	// it does not list. A __fastcall (the id in ECX). Named by behavior.
	static WideChar const * StreamName(int id);

	// (?) The property writers and readers, members called with the
	// summary in ECX, which they never read (static here). Each opens the
	// summary property set (read and write, exclusive); a writer that
	// cannot open it creates it (STGM_CREATE, no class id, default flags);
	// a reader that cannot open it fails with that HRESULT. The value is
	// written (WriteMultiple, one property by id) or read (ReadMultiple);
	// the set is let go and the HRESULT answered. A reader first clears
	// its result and takes a value only of its type. The narrow texts are
	// kept as wide texts: the writer widens into 128 units
	// (MultiByteToWideChar), the reader narrows into 128 bytes
	// (WideCharToMultiByte); the wide reader copies 128 units (wcsncpy).
	// A narrow text of 128 bytes or more does not fit the writer's 128
	// units, which go on unterminated (see FIX SavegameWidenedTextEnd).
	// Named by behavior.
	static long WriteWideProperty(Platform::PropertySetStorage * sets, int id, WideChar const * text);
	static long WriteTextProperty(Platform::PropertySetStorage * sets, int id, char const * text);
	static long WriteLongProperty(Platform::PropertySetStorage * sets, int id, int value);
	static long WriteTimeProperty(Platform::PropertySetStorage * sets, int id, unsigned const * time);
	static long ReadWideProperty(Platform::PropertySetStorage * sets, int id, WideChar * text);
	static long ReadTextProperty(Platform::PropertySetStorage * sets, int id, char * text);
	static long ReadLongProperty(Platform::PropertySetStorage * sets, int id, int * value);
	static long ReadTimeProperty(Platform::PropertySetStorage * sets, int id, unsigned * time);

	// (?) The stream writers and readers, members called with the summary
	// in ECX, which they never read (static here). A writer creates the
	// stream named after `id` (read and write, exclusive; no STGM_CREATE,
	// so a stream of that name already there is an error), writes the
	// value (a text wide, with its terminator), commits and lets it go; a
	// reader clears its result, opens the stream (read, exclusive) and
	// reads it: a text one unit at a time up to its terminator, the
	// narrow text then narrowed into 127 bytes (WideCharToMultiByte; one
	// less than the property reader's). A text is read until a zero unit,
	// past its buffer when there is none (the caller's 256 units for the
	// wide one, its own uncleared 128 for the narrow one: see FIX
	// SavegameStreamTextBound and SavegameTextStreamCleared). The narrow
	// writer's text is cut at 128 units as the property writer's.
	// Named by behavior.
	static long WriteWideStream(Platform::Storage * storage, int id, WideChar const * text);
	static long WriteTextStream(Platform::Storage * storage, int id, char const * text);
	static long WriteLongStream(Platform::Storage * storage, int id, int value);
	static long WriteTimeStream(Platform::Storage * storage, int id, unsigned const * time);
	static long ReadWideStream(Platform::Storage * storage, int id, WideChar * text);
	static long ReadTextStream(Platform::Storage * storage, int id, char * text);
	static long ReadLongStream(Platform::Storage * storage, int id, int * value);
	// The time's reader (0x682C70, nothing calls it: Read has it in
	// line): the time cleared, the stream opened into a held pointer
	// (_com_ptr_t), 8 bytes read, the pointer let go.
	static long ReadTimeStream(Platform::Storage * storage, int id, unsigned * time);

	// (?) An interface pointer held across a call (the executable's
	// _com_ptr_t of the COM support templates, kept as functions of their
	// own). Named by behavior.
	struct HeldStream
	{
		// The stream; raises a COM error (0x7DC720 with E_POINTER) for
		// none (see FIX SavegameEmptyHolder).
		Platform::StorageStream * Get() const;
		// Lets the stream go when there is one (the pointer is kept).
		void Release();
		Platform::StorageStream * Pointer = nullptr;
	};
	struct HeldSets
	{
		// Lets the property sets go when there are any (the pointer is
		// kept); the same body as HeldStream::Release.
		void Release();
		Platform::PropertySetStorage * Pointer = nullptr;
	};

	int InternalVersion;                 // +0x000  PIDSI_CHARCOUNT
	int Version;                         // +0x004  PIDSI_REVNUMBER
	WideChar ScenarioDescription[0x80];  // +0x008  PIDSI_TITLE
	WideChar PlayerHouse[0x40];          // +0x108  PIDSI_SUBJECT
	int Campaign;                        // +0x188  property 101
	int ScenarioNumber;                  // +0x18C  property 100
	char unknown_190[260];               // +0x190
	char PlayerName[0x40];               // +0x294  PIDSI_AUTHOR, PIDSI_LASTAUTHOR
	char ExecutableName[260];            // +0x2D4  PIDSI_APPNAME
	unsigned StartTime[2];               // +0x3D8  a FILETIME; PIDSI_CREATE_DTM
	unsigned PlayTime[2];                // +0x3E0  PIDSI_EDITTIME
	unsigned LastSaveTime[2];            // +0x3E8  PIDSI_LASTSAVE_DTM
	int GameType;                        // +0x3F0  a GameMode; property 102
};

static_assert(sizeof(SavegameInformation) == 0x3F4, "SavegameInformation is 0x3F4 bytes");
