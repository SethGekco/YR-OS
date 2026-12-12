// VERIFIES 0x534FA0 (Game::Prepare_Side_Mixfiles)
//
// The side's archives, wave 17b (middle range). Expected values by hand
// from the disassembly. The archives are small enciphered ones the test
// writes into its own directory (the format and the key of
// w12m_mixneutral_test: the key 2^64 + 1 with the exponent 1 hands the key
// block back as it is); UIMD.INI is a one-section file. The command bar's
// art (TabClass::Load_Command_Bar, 0x6D02B0) is real since wave 18g: it is
// seen by the tab data's last value it sets to 0 (99 before); it remakes
// the sidebar's drawers from the side art's palettes, which are written
// too, over the screen surfaces lent (W18aSideArt::WritePalettes,
// W18aSideArt::Surfaces). The side art's
// loader and colour (OwnerDraw::Load_Side_Art 0x72F350, Set_Side_Color
// 0x72F440) are real since wave 18a: the shapes are written into the
// directory (w18a_sideart.h, 10 by 10 each; the scenario's side 0), the
// art is seen loaded (TabClass::IsArtLoaded, the shapes from the files)
// and the side the colour was set for by the colour. The command
// bar's reader (RulesClass::Read_AdvancedCommandBar, 0x674650) is real
// since wave 18a: it is seen by the button slots it empties (the slots set
// to 7 first), [AdvancedCommandBar] being the file's one section, so only
// the single-player bar is read.
#include "audio/voxclass.h"
#include "file/rawfileclass.h"
#include "game/globals.h"
#include "game/sidemixfiles.h"
#include "graphics/shpstruct.h"
#include "ini/cciniclass.h"
#include "library/alpha1.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mix/mixfileclass.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "runtime/pkey.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/ownerdraw.h"
#include "ui/shapebuttonclass.h"
#include "w18a_sideart.h"
#include "w24l_passcipher.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void WriteArchive(char const * name)
{
	unsigned char bytes[4 + 64 + 8] = {};
	bytes[2] = 0x02;
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(bytes, sizeof(bytes));
	file.Close();
}

void WriteText(char const * name, char const * text)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(text, static_cast<int>(std::strlen(text)));
	file.Close();
}

void Remove(char const * name)
{
	RawFileClass file(name);
	file.DeleteFile();
}

char const * NameOf(MixFileClass const * archive)
{
	return archive != nullptr && archive->FileName != nullptr ? archive->FileName : "";
}

int Listed()
{
	int count = 0;
	for (GenericNode * node = MixFileClass::MIXes.First(); IsLinked(node); node = node->Next()) {
		++count;
	}
	return count;
}

void CloseAll()
{
	MixFileClass ** const all[4] = {&MixFileClass::SideUnused, &MixFileClass::SideC, &MixFileClass::SideCMD,
		&MixFileClass::SideNC};
	for (MixFileClass ** archive : all) {
		delete *archive;
		*archive = nullptr;
	}
}

// The command bar's art read (TabClass::Load_Command_Bar sets the tab
// data's last value to 0) since MarkBar.
void MarkBar()
{
	TabClass::Instance.TabData.LastValue = 99; // +0x5520
}

bool BarLoaded()
{
	return TabClass::Instance.TabData.LastValue == 0;
}

void TestSides()
{
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	W18aSideArt::WriteAll(10, 10);
	W18aSideArt::WritePalettes();
	W18aSideArt::Surfaces screens;
	auto const artLoaded = [] {
		bool const loaded = TabClass::IsArtLoaded() && OwnerDraw::Side1Shape != nullptr
			&& OwnerDraw::Side1Shape->Width == 10 && OwnerDraw::InGameButtonSlotRect != nullptr;
		TabClass::unknown_B0FC0C = false;
		return loaded;
	};
	RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	auto const markSlots = [] {
		for (int & slot : ShapeButtonClass::ButtonSlots) {
			slot = 7;
		}
	};
	auto const slotsAre = [](int value) {
		for (int const slot : ShapeButtonClass::ButtonSlots) {
			if (slot != value) {
				return false;
			}
		}
		return true;
	};

	SessionClass & session = SessionClass::Instance;
	WriteArchive("SIDEC02MD.MIX");
	WriteArchive("SIDEC02.MIX");
	WriteArchive("SIDENC02.MIX");
	WriteArchive("SIDEC01.MIX");
	WriteText("UIMD.INI", "[AdvancedCommandBar]\r\nButton0=x\r\n");

	// Side 2 counts as 1 (the archives numbered 02); the EVA speaks for
	// side 2; an archive open in the unused slot is closed.
	session.GameMode = 3;
	MixFileClass::SideUnused = new MixFileClass;
	MixFileClass::MIXes.AddTail(MixFileClass::SideUnused);
	MarkBar();
	markSlots();
	W18aSideArt::MarkColors();
	Check("side 2: true", Game::Prepare_Side_Mixfiles(2));
	Check("side 2: the EVA", VoxClass::EVAIndex == 2);
	Check("side 2: the unused slot closed", MixFileClass::SideUnused == nullptr);
	Check("side 2: the three archives", std::strcmp(NameOf(MixFileClass::SideCMD), "SIDEC02MD.MIX") == 0
		&& std::strcmp(NameOf(MixFileClass::SideC), "SIDEC02.MIX") == 0
		&& std::strcmp(NameOf(MixFileClass::SideNC), "SIDENC02.MIX") == 0 && Listed() == 3);
	Check("side 2: with the key", MixFileClass::SideC != nullptr && MixFileClass::SideC->Encryption);
	Check("side 2: the art loaded, the colour of side 1, the bar", artLoaded() && W18aSideArt::ColorSide() == 1
		&& BarLoaded());
	Check("side 2: the multiplayer bar, not in the file: the slots kept", slotsAre(7));
	Check("side 2: UIMD.INI read", CCINIClass::INI_UIMD.GetSection("AdvancedCommandBar") != nullptr);

	// Side 0 in a campaign: only SIDEC01.MIX is there; the old archives
	// are closed all the same.
	session.GameMode = 0;
	MarkBar();
	markSlots();
	W18aSideArt::MarkColors();
	Check("side 0: true", Game::Prepare_Side_Mixfiles(0));
	Check("side 0: the EVA", VoxClass::EVAIndex == 0);
	Check("side 0: one archive", MixFileClass::SideCMD == nullptr && MixFileClass::SideNC == nullptr
		&& std::strcmp(NameOf(MixFileClass::SideC), "SIDEC01.MIX") == 0 && Listed() == 1);
	Check("side 0: the art, the colour of side 0, the bar", artLoaded() && W18aSideArt::ColorSide() == 0
		&& BarLoaded());
	Check("side 0: the single-player bar read, the slots emptied", slotsAre(-1));

	// A skirmish also reads the single-player bar.
	session.GameMode = 5;
	MarkBar();
	markSlots();
	W18aSideArt::MarkColors();
	Check("skirmish: true", Game::Prepare_Side_Mixfiles(0));
	Check("skirmish: the single-player bar", artLoaded() && W18aSideArt::ColorSide() == 0
		&& BarLoaded() && slotsAre(-1));

	// Without SIDEC02.MIX: false, SIDENC02.MIX not opened, nothing called;
	// the first archive is open.
	session.GameMode = 3;
	Remove("SIDEC02.MIX");
	MarkBar();
	W18aSideArt::MarkColors();
	Check("no SIDEC02.MIX: false", !Game::Prepare_Side_Mixfiles(1));
	Check("no SIDEC02.MIX: what is open", MixFileClass::SideC == nullptr && MixFileClass::SideNC == nullptr
		&& std::strcmp(NameOf(MixFileClass::SideCMD), "SIDEC02MD.MIX") == 0 && Listed() == 1);
	Check("no SIDEC02.MIX: nothing called", !BarLoaded() && !TabClass::IsArtLoaded() && W18aSideArt::ColorSide() == -1);
	WriteArchive("SIDEC02.MIX");

	// Without UIMD.INI: false after the owner-draw art.
	Remove("UIMD.INI");
	MarkBar();
	Check("no UIMD.INI: false", !Game::Prepare_Side_Mixfiles(1));
	Check("no UIMD.INI: the archives open", MixFileClass::SideC != nullptr && MixFileClass::SideNC != nullptr
		&& MixFileClass::SideCMD != nullptr && Listed() == 3);
	Check("no UIMD.INI: only the art", artLoaded() && W18aSideArt::ColorSide() == 1 && !BarLoaded() && slotsAre(-1));

	// Side -1 asks the disc: GetCDNumber answers -1 or 2, never 0 or 1, so
	// the answer is false before anything is closed.
	MarkBar();
	Check("side -1: false", !Game::Prepare_Side_Mixfiles(-1));
	Check("side -1: the EVA", VoxClass::EVAIndex == 0);
	Check("side -1: the archives stay", MixFileClass::SideC != nullptr && Listed() == 3 && !BarLoaded());

	// Library Alpha 1 (RockPatch 1.00 to 1.04c, docs/LIBRARIES.md) with
	// [General] LoadSpecialYuriUI=yes: Yuri's side keeps its number, its
	// archive SIDEC03.MIX and its own colour (UIMD.INI is gone here: false
	// after the art). Chosen with the key off, or not chosen: the
	// executable's, the Soviets' archive.
	WriteArchive("SIDEC03.MIX");
	Library::Select(Library::Id::Alpha1);
	Library::Alpha1::General.LoadSpecialYuriUI = true;
	MarkBar();
	Check("alpha1: false without UIMD.INI", !Game::Prepare_Side_Mixfiles(2));
	Check("alpha1: Yuri's own archive", MixFileClass::SideC != nullptr
		&& std::strcmp(NameOf(MixFileClass::SideC), "SIDEC03.MIX") == 0 && MixFileClass::SideCMD == nullptr
		&& MixFileClass::SideNC == nullptr);
	Check("alpha1: Yuri's colour, the EVA as before", W18aSideArt::ColorSide() == 2 && VoxClass::EVAIndex == 2);
	Library::Alpha1::General.LoadSpecialYuriUI = false;
	MarkBar();
	Check("alpha1, the key off: the Soviets' archive", !Game::Prepare_Side_Mixfiles(2)
		&& std::strcmp(NameOf(MixFileClass::SideC), "SIDEC02.MIX") == 0 && W18aSideArt::ColorSide() == 1);
	Library::Clear();
	Library::Alpha1::General.LoadSpecialYuriUI = true;
	MarkBar();
	Check("no library, the key set: the Soviets' archive", !Game::Prepare_Side_Mixfiles(2)
		&& std::strcmp(NameOf(MixFileClass::SideC), "SIDEC02.MIX") == 0);
	Library::Clear();
	Remove("SIDEC03.MIX");

	CloseAll();
	Check("all closed", Listed() == 0);
	W18aSideArt::RemoveAll();
	ScenarioClass::Instance = savedScenario;
	char const * const files[] = {"SIDEC02MD.MIX", "SIDEC02.MIX", "SIDENC02.MIX", "SIDEC01.MIX"};
	for (char const * file : files) {
		Remove(file);
	}
	session.GameMode = 0;
	RulesClass::Instance = savedRules;
}

} // namespace

int main()
{
	// The archives' CD check (CD::ForceAvailable) asks for no disc, as
	// Bootstrap has it for the game's own archives.
	Game::RequiredCD = -2;
	// The archives are read through the Blowfish straw: a cipher class must
	// be registered (the executable raises without one, 0x437F50).
	W24lPassCipher::Register();
	MixFileClass::ArchiveKey.BitPrecision = 64;
	unsigned int const modulus[3] = {1, 0, 1};
	unsigned int const exponent = 1;
	std::memcpy(MixFileClass::ArchiveKey.Modulus, modulus, sizeof(modulus));
	std::memcpy(MixFileClass::ArchiveKey.Exponent, &exponent, sizeof(exponent));

	mkdir("w17m_sidemix.d", 0755);
	if (chdir("w17m_sidemix.d") != 0) {
		std::printf("FAIL cannot enter w17m_sidemix.d\n");
		return 1;
	}
	TestSides();
	if (chdir("..") == 0) {
		rmdir("w17m_sidemix.d");
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17m_sidemix: all passed\n");
	return 0;
}
