// The community libraries' selection (library/library.h) and library
// Alpha 1's [General] keys (library/alpha1.h). Not game functions:
// expected values from docs/LIBRARIES.md and RockPatch's help (the
// LoadSpecialYuriUI page).
#include "ini/cciniclass.h"
#include "library/alpha1.h"
#include "library/library.h"
#include "runtime/debuglog.h"
#include "runtime/straw.h"
#include "ui/gdlgsupp.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// An INI's text, as a straw (the last line ends with a newline: the game
// drops an unterminated one).
class TextStraw : public Straw
{
public:
	explicit TextStraw(char const * text) : Text(text) {}
	int Get(void * buffer, int length) override
	{
		int const left = static_cast<int>(Text.size()) - Position;
		int const count = length < left ? length : left;
		std::memcpy(buffer, Text.data() + Position, static_cast<std::size_t>(count));
		Position += count;
		return count;
	}
	std::string Text;
	int Position = 0;
};

void WriteText(char const * path, char const * text)
{
	std::FILE * const file = std::fopen(path, "w");
	if (file != nullptr) {
		std::fputs(text, file);
		std::fclose(file);
	}
}

void TestSelection()
{
	Library::Clear();
	Check("none chosen at first", !Library::Any() && !Library::Active(Library::Id::Alpha1));
	Check("find: any letter case", Library::Find("alpha1") == Library::Id::Alpha1
		&& Library::Find("ALPHA1") == Library::Id::Alpha1);
	Check("find: unknown", Library::Find("Omega9") == Library::Id::Count && Library::Find("") == Library::Id::Count);
	Check("name", std::strcmp(Library::Name(Library::Id::Alpha1), "Alpha1") == 0);

	char const * const args[] = {"gamemd.exe", "-SPEEDCONTROL", "-library=Omega9", "-LIBRARY=alpha1", "-LIBRARY"};
	Library::Select_From_Command_Line(5, args);
	Check("command line: Alpha1 chosen", Library::Active(Library::Id::Alpha1) && Library::Any());
	Library::Clear();
	char const * const none[] = {"gamemd.exe", "-LOG"};
	Library::Select_From_Command_Line(2, none);
	Check("command line: none named, none chosen", !Library::Any());

	char const * const path = "library_test_manifest.ini";
	WriteText(path, "; the mod's libraries\n[Other]\n1=Alpha1\n[Libraries]\n 2 = Omega9 \n1=alpha1 ; RP-1\n");
	Check("manifest: read", Library::Select_From_Manifest(path));
	Check("manifest: Alpha1 from [Libraries]", Library::Active(Library::Id::Alpha1));
	Library::Clear();
	WriteText(path, "[Other]\n1=Alpha1\n");
	Check("manifest: another section, none chosen", Library::Select_From_Manifest(path) && !Library::Any());
	std::remove(path);
	Check("manifest: no file", !Library::Select_From_Manifest(path) && !Library::Any());

	// One series per family: Alpha2 replaces Alpha1 and back.
	Check("no series", Library::Alpha_Series() == 0);
	Library::Select(Library::Id::Alpha1);
	Check("series 1", Library::Alpha_Series() == 1);
	Library::Select(Library::Id::Alpha2);
	Check("Alpha2 replaces Alpha1: series 2", Library::Alpha_Series() == 2 && !Library::Active(Library::Id::Alpha1)
		&& Library::Active(Library::Id::Alpha2));
	Library::Select(Library::Id::Alpha1);
	Check("Alpha1 again: series 1", Library::Alpha_Series() == 1 && !Library::Active(Library::Id::Alpha2));
	Check("name and find Alpha2", std::strcmp(Library::Name(Library::Id::Alpha2), "Alpha2") == 0
		&& Library::Find("alpha2") == Library::Id::Alpha2);
	Library::Select(Library::Id::Alpha3);
	Check("Alpha3 replaces Alpha1: series 3", Library::Alpha_Series() == 3 && !Library::Active(Library::Id::Alpha1)
		&& Library::Active(Library::Id::Alpha3));
	Library::Select(Library::Id::Alpha2);
	Check("Alpha2 replaces Alpha3: series 2", Library::Alpha_Series() == 2 && !Library::Active(Library::Id::Alpha3));
	Check("name and find Alpha3", std::strcmp(Library::Name(Library::Id::Alpha3), "Alpha3") == 0
		&& Library::Find("ALPHA3") == Library::Id::Alpha3);
	Library::Select(Library::Id::Alpha4);
	Check("Alpha4 replaces Alpha2: series 4", Library::Alpha_Series() == 4 && !Library::Active(Library::Id::Alpha2)
		&& Library::Active(Library::Id::Alpha4));
	Library::Select(Library::Id::Alpha3);
	Check("Alpha3 replaces Alpha4: series 3", Library::Alpha_Series() == 3 && !Library::Active(Library::Id::Alpha4));
	Check("name and find Alpha4", std::strcmp(Library::Name(Library::Id::Alpha4), "Alpha4") == 0
		&& Library::Find("alpha4") == Library::Id::Alpha4);
	Library::Clear();
}

void TestAlpha1General()
{
	Library::Clear();
	CCINIClass ini;
	TextStraw straw("[General]\nLoadSpecialYuriUI=yes\n");
	Check("the INI loads", ini.Load(straw, false));

	// Not chosen: nothing read, the switch off.
	Library::Read_General(&ini);
	Check("alpha1 not chosen: the key not read", !Library::Alpha1::General.LoadSpecialYuriUI
		&& !Library::Alpha1::Special_Yuri_UI());

	Library::Select(Library::Id::Alpha1);
	Library::Read_General(&ini);
	Check("alpha1: LoadSpecialYuriUI=yes read", Library::Alpha1::General.LoadSpecialYuriUI
		&& Library::Alpha1::Special_Yuri_UI());

	Library::Clear();
	Check("cleared: the default again, not chosen", !Library::Alpha1::General.LoadSpecialYuriUI
		&& !Library::Alpha1::Special_Yuri_UI());

	// Spyplane= and SpyplanesNum=, this series' spelling: the 1.05 one
	// (SpyPlane=) is another key.
	Check("no library: Random's last country 9", Library::Alpha1::Last_Random_Country() == 9
		&& !Library::Alpha1::More_Countries());
	Check("spy plane defaults", std::strcmp(Library::Alpha1::General.Spyplane, "SPYP") == 0
		&& Library::Alpha1::General.SpyplanesNum == -1);
	CCINIClass later;
	TextStraw laterText("[General]\nSpyPlane=BPLN\nSpyPlanesNum=4\n");
	Check("the 1.05 INI loads", later.Load(laterText, false));
	Library::Select(Library::Id::Alpha1);
	Library::Read_General(&later);
	Check("the 1.05 spelling: not read", std::strcmp(Library::Alpha1::General.Spyplane, "SPYP") == 0
		&& Library::Alpha1::General.SpyplanesNum == -1);
	CCINIClass spy;
	TextStraw spyText("[General]\nSpyplane=BPLN\nSpyplanesNum=2\nNewPlayableCountries=3\n");
	Check("the spy plane INI loads", spy.Load(spyText, false));
	Library::Read_General(&spy);
	Check("NewPlayableCountries read: Random's last 12", Library::Alpha1::General.NewPlayableCountries == 3
		&& Library::Alpha1::Last_Random_Country() == 12 && Library::Alpha1::More_Countries());
	Check("Spyplane= and SpyplanesNum= read", std::strcmp(Library::Alpha1::General.Spyplane, "BPLN") == 0
		&& Library::Alpha1::General.SpyplanesNum == 2);
	// [MenuColors]: the colours set, the others kept; cleared, the
	// executable's again.
	CCINIClass menu;
	TextStraw menuText("[MenuColors]\n1=10,20,30\n5=255,0,128\n");
	Check("the menu colour INI loads", menu.Load(menuText, false));
	Library::Read_General(&menu);
	Check("MenuColors 1 and 5 set", GDlgSupp::ColorValues[0] == (10 | 20 << 8 | 30 << 16)
		&& GDlgSupp::ColorValues[4] == (255 | 0 << 8 | 128 << 16));
	Check("MenuColors: the others kept", GDlgSupp::ColorValues[1] == 0x1919FF && GDlgSupp::ColorValues[7] == 0xEB9AFF
		&& GDlgSupp::ColorValues[8] == 0x606060);
	Library::Read_General(&spy);
	Check("MenuColors: a rules file without the section keeps them", GDlgSupp::ColorValues[0] == (10 | 20 << 8 | 30 << 16));
	Library::Clear();
	Check("MenuColors cleared: gold and orange again", GDlgSupp::ColorValues[0] == 0x0DE2DD
		&& GDlgSupp::ColorValues[4] == 0x19A0FF);
	Library::Read_General(&menu);
	Check("MenuColors not chosen: not read", GDlgSupp::ColorValues[0] == 0x0DE2DD);
	Library::Select(Library::Id::Alpha1);
	Library::Clear();
	Check("spy plane cleared", std::strcmp(Library::Alpha1::General.Spyplane, "SPYP") == 0
		&& Library::Alpha1::General.SpyplanesNum == -1);

	// Alpha 2 (RockPatch 1.05): SpyPlane= and SpyPlanesNum=; the old
	// spelling is another key. RP-1's changes stay.
	Library::Select(Library::Id::Alpha2);
	Library::Read_General(&spy);
	Check("alpha2: the 1.04 spelling not read", std::strcmp(Library::Alpha1::General.Spyplane, "SPYP") == 0
		&& Library::Alpha1::General.SpyplanesNum == -1 && Library::Alpha1::General.NewPlayableCountries == 3
		&& Library::Alpha1::More_Countries());
	Library::Read_General(&later);
	Check("alpha2: SpyPlane= and SpyPlanesNum= read", std::strcmp(Library::Alpha1::General.Spyplane, "BPLN") == 0
		&& Library::Alpha1::General.SpyplanesNum == 4);
	Library::Clear();
}

// Alpha 1's -LOG: DEBUG.txt with the game's debug prints, only with the
// library chosen and the switch given.
void TestAlpha1Log()
{
	auto const read = []() {
		std::string text;
		if (std::FILE * const file = std::fopen("DEBUG.txt", "r")) {
			char line[256];
			while (std::fgets(line, sizeof(line), file) != nullptr) {
				text += line;
			}
			std::fclose(file);
		}
		return text;
	};
	std::remove("DEBUG.txt");
	Library::Clear();
	char const * const args[] = {"gamemd.exe", "-SPEEDCONTROL", "-log"};
	Library::Start_Up(3, args);
	Check("log: no library, no log", !Library::Alpha1::Logging() && Debug::LogSink == nullptr);

	Library::Select(Library::Id::Alpha1);
	char const * const quiet[] = {"gamemd.exe", "-SPEEDCONTROL"};
	Library::Start_Up(2, quiet);
	Check("log: no switch, no log", !Library::Alpha1::Logging() && Debug::LogSink == nullptr);

	Library::Start_Up(3, args);
	Check("log: -log opens DEBUG.txt", Library::Alpha1::Logging() && Debug::LogSink != nullptr);
	Debug::Log("Theme::Queue_Song(%d)\n", 7);
	Debug::Log("Dropping off cargo\n");
	Library::Clear();
	Check("log: closed with the library", !Library::Alpha1::Logging() && Debug::LogSink == nullptr);
	Check("log: the lines written", read() == "Theme::Queue_Song(7)\nDropping off cargo\n");

	// A sink a tool installed stays.
	auto const tool = [](char const *) {};
	Debug::LogSink = tool;
	Library::Select(Library::Id::Alpha1);
	Library::Start_Up(3, args);
	Check("log: a tool's sink kept", !Library::Alpha1::Logging() && Debug::LogSink == tool);
	Library::Clear();
	Check("log: a tool's sink kept after", Debug::LogSink == tool);
	Debug::LogSink = nullptr;
	std::remove("DEBUG.txt");
}

} // namespace

int main()
{
	TestSelection();
	TestAlpha1General();
	TestAlpha1Log();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
