// The CD check (CD::ForceAvailable 0x4790E0, real) made to answer true
// and counted, for tests of its callers. The drive in use is C:, its
// label handler counts each ask and answers YR1, the marker file
// "C:\YR1.dsk" is there and disc 2 is current: each check for a disc (any
// but -2) asks C: once (CDDriveManagerClass::GetCDNumber) and answers true
// without a swap. GetCurrentCDNumber asks C: once too. Natively the marker
// is a plain file in the test's own directory, removed at the end; under
// Wine it is on the test prefix's drive C:, shared by tests running side
// by side, so it is left there. The destructor puts back what it changed.
#pragma once

#include "cddrive/cd.h"
#include "cddrive/cddrivemanagerclass.h"
#include "file/cdfileclass.h"
#include "pending/seams_media.h"
#include "platform/cd.h"

#include <cstdio>
#include <cstring>

class W27CDProbe
{
public:
	// The label asks since the probe was made (C: and any other drive).
	static inline int Asks = 0;

	W27CDProbe()
	{
		SavedHandler = Platform::VolumeLabelHandler;
		SavedNoCD = Seam::Media_NoCD;
		SavedCurrentDrive = CDFileClass::CurrentDrive;
		SavedLastDrive = CDFileClass::LastDrive;
		SavedDisc = CD::CurrentDisc;
		Asks = 0;
		Platform::VolumeLabelHandler = &Label;
		Seam::Media_NoCD = false;
		CDFileClass::CurrentDrive = 'C' - 'A';
		CDFileClass::LastDrive = 0;
		CD::CurrentDisc = 2;
		if (std::FILE * const marker = std::fopen("C:\\YR1.dsk", "wb")) {
			std::fclose(marker);
		}
	}

	W27CDProbe(W27CDProbe const &) = delete;
	W27CDProbe & operator=(W27CDProbe const &) = delete;

	~W27CDProbe()
	{
#ifndef _WIN32
		std::remove("C:\\YR1.dsk");
#endif
		Platform::VolumeLabelHandler = SavedHandler;
		Seam::Media_NoCD = SavedNoCD;
		CDFileClass::CurrentDrive = SavedCurrentDrive;
		CDFileClass::LastDrive = SavedLastDrive;
		CD::CurrentDisc = SavedDisc;
	}

private:
	static bool Label(char const * root, char * label, unsigned size, unsigned * lastError)
	{
		++Asks;
		if (std::strcmp(root, "C:\\") == 0) {
			std::snprintf(label, size, "YR1");
			return true;
		}
		*lastError = 3; // ERROR_PATH_NOT_FOUND
		return false;
	}

	bool (*SavedHandler)(char const *, char *, unsigned, unsigned *) = nullptr;
	bool SavedNoCD = false;
	int SavedCurrentDrive = 0;
	int SavedLastDrive = 0;
	int SavedDisc = -1;
};
