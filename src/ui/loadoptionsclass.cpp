#include "ui/loadoptionsclass.h"

#include "game/globals.h"
#include "pending/seams_foundation.h"
#include "runtime/pending.h"
#include "platform/file.h"
#include "platform/stricmp.h"
#include "scenario/savegameinformation.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"

#include <cstring>

namespace {

// wcscpy (0x7CA489).
void WideCopy(WideChar * dest, WideChar const * source)
{
	int i = 0;
	for (; source[i] != 0; ++i) {
		dest[i] = source[i];
	}
	dest[i] = 0;
}

// The cursor's hide count put back to `count` (GetRefCount, slot 10): shown
// while it is below, hidden while it is above.
void RestoreCursorCount(int count)
{
	while (WWMouseClass::Instance->GetRefCount() < count) {
		WWMouseClass::Instance->ShowCursor(); // slot 4
	}
	while (WWMouseClass::Instance->GetRefCount() > count) {
		WWMouseClass::Instance->HideCursor(); // slot 3
	}
}

} // namespace

// gamemd 0x558740 LoadOptionsClass::LoadOptionsClass()
LoadOptionsClass::LoadOptionsClass()
{
	Mode = 0;                  // +0x04
	Description = nullptr;     // +0x0C
	unknown_14 = 0;            // +0x14
	Extension = "SAV";         // 0x829EA0
	SpaceRequirement = 0x800;
	FileEntries.Clear();       // slot 3 of 0x7ED30C
}

// The executable holds the body twice: the destructor proper (0x558790,
// which MapSeedClass's runs) and the deleting one of the vtable (0x55A0D0).
// gamemd 0x558790 LoadOptionsClass::~LoadOptionsClass()
// gamemd 0x55A0D0 LoadOptionsClass::~LoadOptionsClass() (deleting)
LoadOptionsClass::~LoadOptionsClass()
{
	for (int index = 0; index < FileEntries.Count; ++index) {
		delete FileEntries.Items[index]; // 0x7C8B3D
	}
	FileEntries.Clear(); // slot 3; the vector's own destructor follows in line
}

// gamemd 0x559D60 LoadOptionsClass::LoadMission(char const *)
bool LoadOptionsClass::LoadMission(char const * name)
{
	int const count = WWMouseClass::Instance->GetRefCount(); // 0x887640; slot 10
	WideChar const * const text = StringTable::LoadString("TXT_LOADING", nullptr, "D:\\ra2mdpost\\LoadDlg.CPP", 0x41C);
	void * const dialog = UI::BeginStatusDialog(text, nullptr, nullptr); // 0x623230
	WWMouseClass::Instance->HideCursor(); // slot 3
	if (dialog != nullptr) {
		UI::FocusOnWindow(dialog); // 0x622800
	}
	Game::ScenarioStarted = false;      // 0xA8ED5C
	Unsorted::TacticalActive = false;   // 0xA8E378
	SessionClass::Instance.Pause();     // 0x69BB40
	bool const loaded = ScenarioClass::LoadGame(name); // 0x67E440
	RestoreCursorCount(count);
	if (dialog != nullptr) {
		UI::EndDialog(dialog); // 0x622720
	}
	return loaded;
}

// The ledger lists 0x559E7B, the call of SaveGame after the dialog, as an
// entry of its own; it is this body's tail.
// gamemd 0x559E40 LoadOptionsClass::SaveMission(char const *, WideChar const *)
// gamemd 0x559E7B LoadOptionsClass::SaveMission(char const *, WideChar const *)
bool LoadOptionsClass::SaveMission(char const * name, WideChar const * description)
{
	WideChar const * const text = StringTable::LoadString("TXT_SAVING_GAME", nullptr, "D:\\ra2mdpost\\LoadDlg.CPP", 0x453);
	void * const dialog = UI::BeginStatusDialog(text, nullptr, nullptr); // 0x623230
	WWMouseClass::Instance->HideCursor(); // slot 3
	if (dialog != nullptr) {
		UI::FocusOnWindow(dialog); // 0x622800
	}
	bool const saved = ScenarioClass::SaveGame(name, description, false); // 0x67CEF0
	// Shown once again; the hide count is not compared, as LoadMission does.
	WWMouseClass::Instance->ShowCursor(); // slot 4
	if (dialog != nullptr) {
		UI::EndDialog(dialog); // 0x622720
	}
	return saved;
}

// gamemd 0x559EB0 LoadOptionsClass::DeleteMission(char const *)
bool LoadOptionsClass::DeleteMission(char const * name)
{
	return Platform::File_Delete(name); // DeleteFileA(name) == 1
}

// gamemd 0x559ED0 LoadOptionsClass::GetFileEntry(FileEntryClass &, void const *)
bool LoadOptionsClass::GetFileEntry(FileEntryClass & entry, void const * findData)
{
	// The executable gives up only when both pointers are null and reads
	// the found file whenever the entry is not; a null `findData` is
	// answered with false here instead of read.
	if (findData == nullptr) {
		return false;
	}
	FindFileData const & found = *static_cast<FindFileData const *>(findData);
	// The network game's save is not listed.
	if (Platform_Stricmp(found.FileName, "SAVEGAME.NET") == 0) { // +0x2C; 0x7C8D20, 0x820DAC
		return false;
	}
	SavegameInformation info;
	bool const read = SavegameInformation::ReadFromFile(found.FileName, &info); // 0x67FD20
	if (!read) {
		return false;
	}
	WideCopy(entry.Name, info.GetScenarioDescription()); // +0x000
	entry.IsWrongVersion = static_cast<unsigned>(info.GetInternalVersion()) != Game::Savegame_Magic; // +0x1B5; 0x83D560
	entry.IsValid = read;                                  // +0x1B4
	entry.TechLevel = info.GetScenarioNumber();            // +0x120
	entry.CampaignIndex = info.GetCampaign();              // +0x1A8
	entry.GameMode = info.GetGameType();                   // +0x1B8
	// The executable copies the whole name (strcpy) into the 0x20 bytes
	// of Filename, a longer one running over TechLevel and HouseIndex into
	// HouseName; the copy is cut at 31 characters here.
	std::strncpy(entry.Filename, found.FileName, sizeof(entry.Filename) - 1); // +0x100
	entry.Filename[sizeof(entry.Filename) - 1] = 0;
	WideCopy(entry.HouseName, info.GetPlayerHouse());      // +0x128
	if (entry.Filename[0] == 0) {
		std::strcpy(entry.Filename, found.AlternateFileName); // +0x130, at most 14 bytes
	}
	entry.LastWriteTime[0] = found.LastWriteTime[0];       // +0x1AC from +0x14
	entry.LastWriteTime[1] = found.LastWriteTime[1];
	return true;
}

// The four are StringTable::LoadString with the label in ECX, no
// extra-data pointer (EDX 0), the file "D:\ra2mdpost\LoadDlg.CPP"
// (0x829F5C) and the line on the stack.

// gamemd 0x55A050 LoadOptionsClass::GetUIString_Load()
WideChar const * LoadOptionsClass::GetUIString_Load()
{
	return StringTable::LoadString("GUI:LoadMissionMenu", nullptr, "D:\\ra2mdpost\\LoadDlg.CPP", 0x4C0);
}

// gamemd 0x55A070 LoadOptionsClass::GetUIString_Save()
WideChar const * LoadOptionsClass::GetUIString_Save()
{
	return StringTable::LoadString("GUI:SaveMissionMenu", nullptr, "D:\\ra2mdpost\\LoadDlg.CPP", 0x4C6);
}

// gamemd 0x55A090 LoadOptionsClass::GetUIString_Delete()
WideChar const * LoadOptionsClass::GetUIString_Delete()
{
	return StringTable::LoadString("GUI:DeleteMissionMenu", nullptr, "D:\\ra2mdpost\\LoadDlg.CPP", 0x4CC);
}

// gamemd 0x55A0B0 LoadOptionsClass::GetUIString_GameSaved()
WideChar const * LoadOptionsClass::GetUIString_GameSaved()
{
	return StringTable::LoadString("TXT_GAME_WAS_SAVED", nullptr, "D:\\ra2mdpost\\LoadDlg.CPP", 0x4D2);
}

// gamemd 0x5587F0 LoadOptionsClass::LoadDialog()
bool LoadOptionsClass::LoadDialog()
{
	Mode = 1;               // +0x04  load
	Description = nullptr;  // +0x0C
	return Process();       // a jump to 0x558DD0
}

// pending 0x558DD0 LoadOptionsClass::Process() (?)
bool LoadOptionsClass::Process()
{
	return Pending::Call<bool>(0x558DD0, this);
}
