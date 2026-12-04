#include "scenario/savegameinformation.h"

#include <cstring>

namespace {

// wcsncpy (0x7CA422): at most `count` characters, the rest of the count
// filled with zeros when the text is shorter.
void WideCopyN(WideChar * dest, WideChar const * source, int count)
{
	int i = 0;
	for (; i < count && source[i] != 0; ++i) {
		dest[i] = source[i];
	}
	for (; i < count; ++i) {
		dest[i] = 0;
	}
}

} // namespace

// gamemd 0x680FF0 SavegameInformation::SavegameInformation()
SavegameInformation::SavegameInformation()
{
	InternalVersion = 0;        // +0x000
	Version = 0;                // +0x004
	Campaign = -1;              // +0x188
	ScenarioNumber = 0;         // +0x18C
	GameType = 0;               // +0x3F0
	ScenarioDescription[0] = 0; // +0x008
	PlayerHouse[0] = 0;         // +0x108
	unknown_190[0] = 0;         // +0x190
	PlayerName[0] = 0;          // +0x294
	ExecutableName[0] = 0;      // +0x2D4
	StartTime[0] = 0;           // +0x3D8
	StartTime[1] = 0;
	PlayTime[0] = 0;            // +0x3E0
	PlayTime[1] = 0;
	LastSaveTime[0] = 0;        // +0x3E8
	LastSaveTime[1] = 0;
}

// gamemd 0x681060 SavegameInformation::SetVersion(int) (?)
void SavegameInformation::SetVersion(int version)
{
	Version = version;
}

// gamemd 0x681070 SavegameInformation::GetVersion() (?)
int SavegameInformation::GetVersion() const
{
	return Version;
}

// gamemd 0x681080 SavegameInformation::SetInternalVersion(int) (?)
void SavegameInformation::SetInternalVersion(int version)
{
	InternalVersion = version;
}

// gamemd 0x681090 SavegameInformation::GetInternalVersion() (?)
int SavegameInformation::GetInternalVersion() const
{
	return InternalVersion;
}

// gamemd 0x6810A0 SavegameInformation::SetScenarioDescription(wchar_t const *) (?)
void SavegameInformation::SetScenarioDescription(WideChar const * text)
{
	ScenarioDescription[0x7F] = 0; // +0x106, cleared before the copy
	WideCopyN(ScenarioDescription, text, 0x7F);
}

// gamemd 0x6810C0 SavegameInformation::GetScenarioDescription() (?)
WideChar const * SavegameInformation::GetScenarioDescription() const
{
	return ScenarioDescription;
}

// gamemd 0x6810D0 SavegameInformation::SetPlayerHouse(wchar_t const *) (?)
void SavegameInformation::SetPlayerHouse(WideChar const * text)
{
	PlayerHouse[0x3F] = 0; // +0x186
	WideCopyN(PlayerHouse, text, 0x3F);
}

// gamemd 0x681100 SavegameInformation::GetPlayerHouse() (?)
WideChar const * SavegameInformation::GetPlayerHouse() const
{
	return PlayerHouse;
}

// gamemd 0x681110 SavegameInformation::SetCampaign(int) (?)
void SavegameInformation::SetCampaign(int campaign)
{
	Campaign = campaign;
}

// gamemd 0x681120 SavegameInformation::GetCampaign() (?)
int SavegameInformation::GetCampaign() const
{
	return Campaign;
}

// gamemd 0x681130 SavegameInformation::SetScenarioNumber(int) (?)
void SavegameInformation::SetScenarioNumber(int number)
{
	ScenarioNumber = number;
}

// gamemd 0x681140 SavegameInformation::GetScenarioNumber() (?)
int SavegameInformation::GetScenarioNumber() const
{
	return ScenarioNumber;
}

// The narrow texts: strncpy (0x7C91D0), the last character cleared first.

// gamemd 0x681150 SavegameInformation::SetUnknown190(char const *) (?)
void SavegameInformation::SetUnknown190(char const * text)
{
	unknown_190[0x103] = 0; // +0x293
	std::strncpy(unknown_190, text, 0x103);
}

// gamemd 0x681180 SavegameInformation::GetUnknown190() (?)
char const * SavegameInformation::GetUnknown190() const
{
	return unknown_190;
}

// gamemd 0x681190 SavegameInformation::SetPlayerName(char const *) (?)
void SavegameInformation::SetPlayerName(char const * text)
{
	PlayerName[0x3F] = 0; // +0x2D3
	std::strncpy(PlayerName, text, 0x3F);
}

// gamemd 0x6811B0 SavegameInformation::GetPlayerName() (?)
char const * SavegameInformation::GetPlayerName() const
{
	return PlayerName;
}

// gamemd 0x6811C0 SavegameInformation::SetExecutableName(char const *) (?)
void SavegameInformation::SetExecutableName(char const * text)
{
	ExecutableName[0x103] = 0; // +0x3D7
	std::strncpy(ExecutableName, text, 0x103);
}

// gamemd 0x6811F0 SavegameInformation::GetExecutableName() (?)
char const * SavegameInformation::GetExecutableName() const
{
	return ExecutableName;
}

// gamemd 0x681200 SavegameInformation::SetStartTime(FILETIME const *) (?)
void SavegameInformation::SetStartTime(unsigned const * time)
{
	StartTime[0] = time[0];
	StartTime[1] = time[1];
}

// gamemd 0x681220 SavegameInformation::GetStartTime(FILETIME *) (?)
void SavegameInformation::GetStartTime(unsigned * time) const
{
	time[0] = StartTime[0];
	time[1] = StartTime[1];
}

// gamemd 0x681240 SavegameInformation::SetPlayTime(FILETIME const *) (?)
void SavegameInformation::SetPlayTime(unsigned const * time)
{
	PlayTime[0] = time[0];
	PlayTime[1] = time[1];
}

// gamemd 0x681260 SavegameInformation::GetPlayTime(FILETIME *) (?)
void SavegameInformation::GetPlayTime(unsigned * time) const
{
	time[0] = PlayTime[0];
	time[1] = PlayTime[1];
}

// gamemd 0x681280 SavegameInformation::SetLastSaveTime(FILETIME const *) (?)
void SavegameInformation::SetLastSaveTime(unsigned const * time)
{
	LastSaveTime[0] = time[0];
	LastSaveTime[1] = time[1];
}

// gamemd 0x6812A0 SavegameInformation::GetLastSaveTime(FILETIME *) (?)
void SavegameInformation::GetLastSaveTime(unsigned * time) const
{
	time[0] = LastSaveTime[0];
	time[1] = LastSaveTime[1];
}

// gamemd 0x6812C0 SavegameInformation::SetGameType(GameMode) (?)
void SavegameInformation::SetGameType(int type)
{
	GameType = type;
}

// gamemd 0x6812D0 SavegameInformation::GetGameType() (?)
int SavegameInformation::GetGameType() const
{
	return GameType;
}

// SavegameInformation::ReadFromFile (0x67FD20), Write and Read are in
// scenario/savegameproperties.cpp (wave 15b).
