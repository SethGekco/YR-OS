#pragma once

#include "core/basicstructures.h"

// One saved game (or saved map) as the load/save dialog lists it (YRpp
// LoadOptionsClass.h, FileEntryClass; 0x1BC bytes: the dialog allocates
// that much, 0x5596F0). Wave 14a, dialog pass: only the layout; the
// functions that fill it (LoadOptionsClass::GetFileEntry 0x559ED0) come
// later.
class FileEntryClass
{
public:
	WideChar Name[0x80] = {};      // +0x000
	char Filename[0x20] = {};      // +0x100
	int TechLevel = 0;             // +0x120
	int HouseIndex = -1;           // +0x124
	WideChar HouseName[0x40] = {}; // +0x128
	int CampaignIndex = -1;        // +0x1A8
	unsigned LastWriteTime[2] = {}; // +0x1AC  a FILETIME (low, high)
	bool IsValid = true;           // +0x1B4
	bool IsWrongVersion = false;   // +0x1B5
	int GameMode = 0;              // +0x1B8  GameMode::Campaign
};

static_assert(sizeof(FileEntryClass) == 0x1BC, "FileEntryClass is 0x1BC bytes");
