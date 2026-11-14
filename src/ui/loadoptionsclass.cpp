#include "ui/loadoptionsclass.h"

#include "platform/file.h"
#include "runtime/pending.h"
#include "text/stringtable.h"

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

// gamemd 0x55A0D0 LoadOptionsClass::~LoadOptionsClass()
LoadOptionsClass::~LoadOptionsClass()
{
	for (int index = 0; index < FileEntries.Count; ++index) {
		delete FileEntries.Items[index]; // 0x7C8B3D
	}
	FileEntries.Clear(); // slot 3; the vector's own destructor follows in line
}

// pending 0x559D60 LoadOptionsClass::LoadMission(char const *)
bool LoadOptionsClass::LoadMission(char const * name)
{
	return Pending::Call<bool>(0x559D60, this, name);
}

// pending 0x559E40 LoadOptionsClass::SaveMission(char const *, WideChar const *)
bool LoadOptionsClass::SaveMission(char const * name, WideChar const * description)
{
	return Pending::Call<bool>(0x559E40, this, name, description);
}

// gamemd 0x559EB0 LoadOptionsClass::DeleteMission(char const *)
bool LoadOptionsClass::DeleteMission(char const * name)
{
	return Platform::File_Delete(name); // DeleteFileA(name) == 1
}

// pending 0x559ED0 LoadOptionsClass::GetFileEntry(FileEntryClass &, void const *)
bool LoadOptionsClass::GetFileEntry(FileEntryClass & entry, void const * findData)
{
	return Pending::Call<bool>(0x559ED0, this, &entry, findData);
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
