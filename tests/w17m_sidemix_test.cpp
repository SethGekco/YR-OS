// VERIFIES 0x534FA0 (Game::Prepare_Side_Mixfiles)
//
// The side's archives, wave 17b (middle range). Expected values by hand
// from the disassembly. The archives are small enciphered ones the test
// writes into its own directory (the format and the key of
// w12m_mixneutral_test: the key 2^64 + 1 with the exponent 1 hands the key
// block back as it is); UIMD.INI is a one-section file. The four callees of
// the upper range are seams; their handlers log the calls.
#include "audio/voxclass.h"
#include "file/rawfileclass.h"
#include "game/sidemixfiles.h"
#include "ini/cciniclass.h"
#include "map/mapclass.h"
#include "mix/mixfileclass.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "runtime/pkey.h"
#include "session/sessionclass.h"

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

std::vector<std::string> Log;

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

std::string Joined()
{
	std::string text;
	for (std::string const & line : Log) {
		text += line + ";";
	}
	return text;
}

void TestSides()
{
	Pending::Handler art{0x72F350, []() { Log.push_back("art"); }};
	Pending::Handler color{0x72F440, [](int side) { Log.push_back("color " + std::to_string(side)); }};
	Pending::Handler bar{0x674650, [](RulesClass * rules, CCINIClass * ini, bool multiplayer) {
		Log.push_back(std::string("bar") + (rules == RulesClass::Instance ? " rules" : " ?")
			+ (ini == &CCINIClass::INI_UIMD ? " uimd" : " ?") + (multiplayer ? " mp" : " sp"));
		return true;
	}};
	Pending::Handler buttons{0x6D02B0, [](MapClass * map) {
		Log.push_back(map == &MapClass::Instance ? "buttons map" : "buttons ?");
	}};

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
	Log.clear();
	Check("side 2: true", Game::Prepare_Side_Mixfiles(2));
	Check("side 2: the EVA", VoxClass::EVAIndex == 2);
	Check("side 2: the unused slot closed", MixFileClass::SideUnused == nullptr);
	Check("side 2: the three archives", std::strcmp(NameOf(MixFileClass::SideCMD), "SIDEC02MD.MIX") == 0
		&& std::strcmp(NameOf(MixFileClass::SideC), "SIDEC02.MIX") == 0
		&& std::strcmp(NameOf(MixFileClass::SideNC), "SIDENC02.MIX") == 0 && Listed() == 3);
	Check("side 2: with the key", MixFileClass::SideC != nullptr && MixFileClass::SideC->Encryption);
	Check("side 2: the calls", Joined() == "art;color 1;bar rules uimd mp;buttons map;");
	Check("side 2: UIMD.INI read", CCINIClass::INI_UIMD.GetSection("AdvancedCommandBar") != nullptr);

	// Side 0 in a campaign: only SIDEC01.MIX is there; the old archives
	// are closed all the same.
	session.GameMode = 0;
	Log.clear();
	Check("side 0: true", Game::Prepare_Side_Mixfiles(0));
	Check("side 0: the EVA", VoxClass::EVAIndex == 0);
	Check("side 0: one archive", MixFileClass::SideCMD == nullptr && MixFileClass::SideNC == nullptr
		&& std::strcmp(NameOf(MixFileClass::SideC), "SIDEC01.MIX") == 0 && Listed() == 1);
	Check("side 0: the single-player bar", Joined() == "art;color 0;bar rules uimd sp;buttons map;");

	// A skirmish also reads the single-player bar.
	session.GameMode = 5;
	Log.clear();
	Check("skirmish: true", Game::Prepare_Side_Mixfiles(0));
	Check("skirmish: the single-player bar", Joined() == "art;color 0;bar rules uimd sp;buttons map;");

	// Without SIDEC02.MIX: false, SIDENC02.MIX not opened, nothing called;
	// the first archive is open.
	session.GameMode = 3;
	Remove("SIDEC02.MIX");
	Log.clear();
	Check("no SIDEC02.MIX: false", !Game::Prepare_Side_Mixfiles(1));
	Check("no SIDEC02.MIX: what is open", MixFileClass::SideC == nullptr && MixFileClass::SideNC == nullptr
		&& std::strcmp(NameOf(MixFileClass::SideCMD), "SIDEC02MD.MIX") == 0 && Listed() == 1);
	Check("no SIDEC02.MIX: nothing called", Log.empty());
	WriteArchive("SIDEC02.MIX");

	// Without UIMD.INI: false after the owner-draw art.
	Remove("UIMD.INI");
	Log.clear();
	Check("no UIMD.INI: false", !Game::Prepare_Side_Mixfiles(1));
	Check("no UIMD.INI: the archives open", MixFileClass::SideC != nullptr && MixFileClass::SideNC != nullptr
		&& MixFileClass::SideCMD != nullptr && Listed() == 3);
	Check("no UIMD.INI: only the art", Joined() == "art;color 1;");

	// Side -1 asks the disc: GetCDNumber answers -1 or 2, never 0 or 1, so
	// the answer is false before anything is closed.
	Log.clear();
	Check("side -1: false", !Game::Prepare_Side_Mixfiles(-1));
	Check("side -1: the EVA", VoxClass::EVAIndex == 0);
	Check("side -1: the archives stay", MixFileClass::SideC != nullptr && Listed() == 3 && Log.empty());

	CloseAll();
	Check("all closed", Listed() == 0);
	char const * const files[] = {"SIDEC02MD.MIX", "SIDEC02.MIX", "SIDENC02.MIX", "SIDEC01.MIX"};
	for (char const * file : files) {
		Remove(file);
	}
	session.GameMode = 0;
}

} // namespace

int main()
{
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
