#pragma once
// Not a test: what the tests of earlier waves need now that four of their
// seams are real (wave 17b, converted by the middle range, closed in the
// upper range's callers).
//
// Game::Prepare_Side_Mixfiles (0x534FA0): the files it opens, in a
// directory of the test's own entered for the object's life. SIDEC01.MIX
// and SIDEC02.MIX are small enciphered archives of w17m_sidemix_test's
// format and key (the key 2^64 + 1 with the exponent 1 hands the key block
// back as it is); UIMD.INI has one section. The command bar's art
// (TabClass::Load_Command_Bar, 0x6D02B0) is real since wave 18g: it goes
// down the sidebar's, power's and radar's art (SidebarClass::
// Init_For_House), which remakes the sidebar's and the observer's drawers
// from the side art's palettes over the screen surfaces, so the two
// palettes are written too and both surfaces lent (W18aSideArt::
// WritePalettes, W18aSideArt::Surfaces). The side art's loader and
// colour (0x72F350, 0x72F440) are real since wave 18a: the shapes it
// reads are written into
// the directory too (w18a_sideart.h, 10 by 10 each), and the side the
// colour is set for (after side 2 became 1) is told by the colour
// (ColorSide(), -1 before). (The command bar's reader, 0x674650, is real
// since wave 18a: UIMD.INI has no ButtonList, so it only empties the
// button slots.)
//
// Game::Init_Campaigns (0x52CB90): its search for "BATTLEMD*.INI"
// (FindFirstFileA) is counted and answered with no match, so that only
// BATTLEMD.INI is read, which no test directory holds: no campaign.
//
// (The map's Init_Clear, 0x5BDF50, needs no file: its first call, the
// sidebar's Init_Clear 0x6A5030, real since wave 18g, goes down the
// layers to the map's, whose idle work, Game::CallBack 0x48D080 (real
// since wave 19a), calls the audio service 0x406F70, real since wave 19b:
// nothing without a sound device.)
//
// Game::Clear_All_Objects (0x534450): every object and type deleted. The
// tests see it begin themselves, at the probe it deletes first
// (w18a_clearprobe.h; its last pending callee, the SHP references' clear
// 0x69E210, is real since wave 18a): the clear counted there, with the
// "scenario is being set up" counter it raises. A house
// type made for it (DoomedType, after the save, so not read back) shows
// the types deleted: Clear_Scenario's own steps delete no house type.
#include "file/rawfileclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "map/mapclass.h"
#include "mix/mixfileclass.h"
#include "platform/findfile.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "runtime/pkey.h"
#include "w18a_sideart.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstring>

namespace W17uClosed {

// The side the side art's colour was set for, -1 before (since
// MarkColors).
inline int ColorSide()
{
	return W18aSideArt::ColorSide();
}

inline void MarkColors()
{
	W18aSideArt::MarkColors();
}

inline int & CampaignSearches()
{
	static int count = 0;
	return count;
}

inline void WriteFile(char const * name, void const * bytes, int length)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(bytes, length);
	file.Close();
}

inline void RemoveFile(char const * name)
{
	RawFileClass file(name);
	file.DeleteFile();
}

struct SideFiles
{
	explicit SideFiles(char const * directory)
		: Directory(directory), SavedKey(MixFileClass::ArchiveKey)
	{
		MixFileClass::ArchiveKey.BitPrecision = 64;
		unsigned int const modulus[3] = {1, 0, 1};
		unsigned int const exponent = 1;
		std::memcpy(MixFileClass::ArchiveKey.Modulus, modulus, sizeof(modulus));
		std::memcpy(MixFileClass::ArchiveKey.Exponent, &exponent, sizeof(exponent));
		mkdir(directory, 0755);
		Entered = chdir(directory) == 0;
		unsigned char archive[4 + 64 + 8] = {};
		archive[2] = 0x02; // enciphered, no entries
		WriteFile("SIDEC01.MIX", archive, sizeof(archive));
		WriteFile("SIDEC02.MIX", archive, sizeof(archive));
		char const text[] = "[AdvancedCommandBar]\r\nButton0=x\r\n";
		WriteFile("UIMD.INI", text, sizeof(text) - 1);
		W18aSideArt::WriteAll(10, 10);
		W18aSideArt::WritePalettes();
		MarkColors();
	}

	~SideFiles()
	{
		MixFileClass ** const all[4] = {&MixFileClass::SideUnused, &MixFileClass::SideC, &MixFileClass::SideCMD,
			&MixFileClass::SideNC};
		for (MixFileClass ** archive : all) {
			delete *archive;
			*archive = nullptr;
		}
		char const * const files[3] = {"SIDEC01.MIX", "SIDEC02.MIX", "UIMD.INI"};
		for (char const * file : files) {
			RemoveFile(file);
		}
		W18aSideArt::RemoveAll();
		if (Entered && chdir("..") == 0) {
			rmdir(Directory);
		}
		MixFileClass::ArchiveKey = SavedKey;
	}

	SideFiles(SideFiles const &) = delete;
	SideFiles & operator=(SideFiles const &) = delete;

	char const * Directory;
	PKey SavedKey;
	bool Entered = false;
	W18aSideArt::Surfaces Screens;
};

struct DoomedType : HouseTypeClass
{
	DoomedType() : HouseTypeClass("W17UDOOM") {}
	~DoomedType() override { ++Deaths(); }

	static int & Deaths()
	{
		static int count = 0;
		return count;
	}
};

struct CampaignSearch
{
	CampaignSearch() : Saved(Platform::FindFirstHandler)
	{
		CampaignSearches() = 0;
		Platform::FindFirstHandler = [](char const * pattern, Platform::FindData *) {
			if (std::strcmp(pattern, "BATTLEMD*.INI") == 0) {
				++CampaignSearches();
			}
			return Platform::Find_Invalid();
		};
	}

	~CampaignSearch() { Platform::FindFirstHandler = Saved; }

	CampaignSearch(CampaignSearch const &) = delete;
	CampaignSearch & operator=(CampaignSearch const &) = delete;

	void * (*Saved)(char const * pattern, Platform::FindData * data);
};

} // namespace W17uClosed
