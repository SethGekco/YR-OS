// CoopCampaignClass::ClearSavedProgress (?) (0x49BE40; wave 27b, batch 08):
// the two players' section dropped from coopsave.ini. Expected values by
// hand from the disassembly: with either name empty (+0x00, +0x1C) true
// and nothing done; else coopsave.ini read into a CCINIClass (0x4739F0,
// ReadCCFile 0x4741F0 with no digest, its answer not looked at) and closed
// (0x473CE0); the section name made in line: each name encoded (a byte
// isalnum (0x7C9A31) rejects as '=' and two hex digits, HexDigit 0x49B430),
// the first strcpy'd, the second strcat'd; a new CCFileClass (0x473A80)
// named coopsave.ini (slot 2) and opened for writing (slot 7 with 2); the
// section cleared (0x5257C0, no entry), the INI written (0x474430, no
// digest), the file closed; true. The file is written in this test's own
// directory (w27b08_coopsave.d).
// VERIFIES 0x49BE40
#include "coopcamp/coopcampaignclass.h"
#include "file/ccfileclass.h"
#include "ini/cciniclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

char const SaveFile[] = "coopsave.ini";

void WriteText(char const * text)
{
	std::FILE * const file = std::fopen(SaveFile, "wb");
	if (file == nullptr) {
		std::printf("FAIL cannot write %s\n", SaveFile);
		++failures;
		return;
	}
	std::fputs(text, file);
	std::fclose(file);
}

// The file's bytes, or "<none>" when there is no file.
std::string ReadText()
{
	std::FILE * const file = std::fopen(SaveFile, "rb");
	if (file == nullptr) {
		return "<none>";
	}
	std::string text;
	char buffer[256];
	std::size_t got = 0;
	while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0) {
		text.append(buffer, got);
	}
	std::fclose(file);
	return text;
}

// The saved file read back: whether `section` is in it, and a value.
struct Saved
{
	Saved()
	{
		CCFileClass file(SaveFile);
		Ini.ReadCCFile(&file, false, false);
	}
	bool Has(char const * section) { return Ini.GetSection(section) != nullptr; }
	int Value(char const * section, char const * key) { return Ini.ReadInteger(section, key, -1); }
	CCINIClass Ini;
};

void SetNames(CoopCampaignClass & campaign, char const * one, char const * two)
{
	std::strcpy(campaign.Player1Name, one);
	std::strcpy(campaign.Player2Name, two);
}

char const Three[] = "[Bob=20SmithAnn]\nCurrentMap=1\nScore=5\n[Other]\nCurrentMap=7\n[AnnBob=20Smith]\nCurrentMap=3\n";

void TestNoNames()
{
	WriteText(Three);
	CoopCampaignClass campaign;
	Check("no names: true", campaign.ClearSavedProgress());
	Check("no names: the file untouched", ReadText() == Three);
	SetNames(campaign, "", "Ann");
	Check("no first name: true", campaign.ClearSavedProgress());
	Check("no first name: the file untouched", ReadText() == Three);
	SetNames(campaign, "Bob Smith", "");
	Check("no second name: true", campaign.ClearSavedProgress());
	Check("no second name: the file untouched", ReadText() == Three);
}

void TestCleared()
{
	WriteText(Three);
	CoopCampaignClass campaign;
	SetNames(campaign, "Bob Smith", "Ann");
	Check("cleared: true", campaign.ClearSavedProgress());
	Saved saved;
	Check("cleared: the pair's section gone", !saved.Has("Bob=20SmithAnn"));
	Check("cleared: the others kept with their values", saved.Has("Other") && saved.Has("AnnBob=20Smith")
		&& saved.Value("Other", "CurrentMap") == 7 && saved.Value("AnnBob=20Smith", "CurrentMap") == 3);

	// The names the other way round: the other section.
	SetNames(campaign, "Ann", "Bob Smith");
	Check("other order: true", campaign.ClearSavedProgress());
	Saved after;
	Check("other order: its section gone, Other kept", !after.Has("AnnBob=20Smith") && after.Has("Other")
		&& after.Value("Other", "CurrentMap") == 7);

	// Punctuation in both names (each byte isalnum rejects as =XX).
	WriteText("[a=2Db=5Fx=2Ey]\nCurrentMap=2\n[Other]\nCurrentMap=7\n");
	SetNames(campaign, "a-b_", "x.y");
	Check("punctuation: true", campaign.ClearSavedProgress());
	Saved punct;
	Check("punctuation: the encoded section gone", !punct.Has("a=2Db=5Fx=2Ey") && punct.Has("Other"));
}

void TestNoSection()
{
	WriteText("[Other]\nCurrentMap=7\n");
	CoopCampaignClass campaign;
	SetNames(campaign, "Zed", "Ann");
	Check("no section: true", campaign.ClearSavedProgress());
	Saved saved;
	Check("no section: the file written again with what it had", saved.Has("Other") && saved.Value("Other", "CurrentMap") == 7);
}

void TestNoFile()
{
	std::remove(SaveFile);
	CoopCampaignClass campaign;
	SetNames(campaign, "Bob", "Ann");
	Check("no file: true", campaign.ClearSavedProgress());
	Check("no file: an empty file made", ReadText().empty());
}

} // namespace

int main()
{
	mkdir("w27b08_coopsave.d", 0755);
	if (chdir("w27b08_coopsave.d") != 0) {
		std::printf("FAIL cannot enter w27b08_coopsave.d\n");
		return 1;
	}
	TestNoNames();
	TestCleared();
	TestNoSection();
	TestNoFile();
	std::remove(SaveFile);
	if (chdir("..") != 0) {
		std::printf("FAIL cannot leave w27b08_coopsave.d\n");
		return 1;
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
