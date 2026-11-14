#pragma once

#include "core/basicstructures.h"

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
	// when the file cannot be opened as a save. A __fastcall. The file is
	// a COM structured storage (StgOpenStorage, its property set read by
	// Read 0x681840), which nothing here provides yet.
	static bool ReadFromFile(char const * fileName, SavegameInformation * info);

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
