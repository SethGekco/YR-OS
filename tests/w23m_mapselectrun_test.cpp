// Wave 23b (middle range): the campaign's map selection screen as Do_Win
// runs it (shell/mapselectrun.cpp): the next mission named (Next_Mission,
// Choose_Next), the screen run (Map_Selection, Run, Init, Shutdown), the
// pending sound's name (Set_Pending, not in the ledger) and the text
// wrapping (Wrap_Text). MAPSELMD.INI is written into the test's own
// directory (w23m_mapselectrun.d); the player's side is a SideClass of
// the test's ("TestSide"); the font is made while another counts, so it
// loads nothing; the hidden surface is a BSurface of 800 x 600. The
// failure box (WWMessageBox) is not reached. Expected values by hand from
// the disassembly (Wrap_Text's lines traced by hand, each character 10
// wide, the font's Width 4).
// VERIFIES 0x5ADD10
// VERIFIES 0x5ADE20
// VERIFIES 0x5ADF20
// VERIFIES 0x5AE100
// VERIFIES 0x5AE220
// VERIFIES 0x5AE460
// VERIFIES 0x5CD850
#include "shell/mapselect.h"

#include "graphics/surface.h"
#include "housetype/housetypeclass.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "scenario/scenarioclass.h"
#include "shell/msfont.h"
#include "side/sideclass.h"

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
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

void WriteFile(char const * name, char const * text)
{
	std::FILE * const file = std::fopen(name, "wb");
	std::fputs(text, file);
	std::fclose(file);
}

char const Ini[] = "[TestSide]\r\n"
	"1=Stage1\r\n"
	"2=Stage2\r\n"
	"3=Stage3\r\n"
	"Anims=AnimList\r\n"
	"\r\n"
	"[Stage1]\r\n"
	"Scenario=ALL01SMD.MAP\r\n"
	"MapVQ=MAP1.VQA\r\n"
	"0=Stage2\r\n"
	"1=Stage3\r\n"
	"\r\n"
	"[Stage2]\r\n"
	"Scenario=all02smd.map\r\n"
	"\r\n"
	"[Stage3]\r\n"
	"Scenario=ALL03SMD.MAP\r\n"
	"\r\n"
	"[AnimList]\r\n"
	"TextRect=10,20,300\r\n";

// Each character 10 wide, the font's Width 4.
struct TenFont : MSFont
{
	TenFont() : MSFont(false) { Width = 4; }
	int GetCharWidth(WideChar) override { return 10; }
};

std::u16string Text(WideWstring const & text)
{
	return std::u16string(text.PeekBuffer());
}

void Test_Wrap_Text()
{
	int const saved = MSFont::InstanceCount;
	MSFont::InstanceCount = 1;
	{
		TenFont font;

		// Three words of three on lines of 50: each line backs up to its space.
		WideWstring words(u"aaa bbb ccc");
		Check("wrap: words", MapSelect::Wrap_Text(words, &font, 54) == 30 && Text(words) == u"aaa\nbbb\nccc");
		// A word longer than the line: cut after five, the widest 50 less the
		// next character's 10 (quirk kept).
		WideWstring longWord(u"abcdefgh");
		Check("wrap: a long word", MapSelect::Wrap_Text(longWord, &font, 54) == 40 && Text(longWord) == u"abcde\nfgh");
		// '@' ends a line and becomes a line break.
		WideWstring at(u"ab@cd");
		Check("wrap: @", MapSelect::Wrap_Text(at, &font, 54) == 20 && Text(at) == u"ab\ncd");
		// A hyphen: broken after it.
		WideWstring hyphen(u"abc-defgh");
		Check("wrap: a hyphen", MapSelect::Wrap_Text(hyphen, &font, 54) == 50 && Text(hyphen) == u"abc-\ndefgh");
		// Too narrow, no font, an empty text: 0, unchanged.
		WideWstring narrow(u"aaa bbb");
		Check("wrap: too narrow", MapSelect::Wrap_Text(narrow, &font, 4) == 0 && Text(narrow) == u"aaa bbb");
		Check("wrap: no font", MapSelect::Wrap_Text(narrow, nullptr, 54) == 0);
		WideWstring empty(u"");
		Check("wrap: empty", MapSelect::Wrap_Text(empty, &font, 54) == 0 && Text(empty) == u"");
	}
	MSFont::InstanceCount = saved;
}

} // namespace

int main()
{
	mkdir("w23m_mapselectrun.d", 0755);
	if (chdir("w23m_mapselectrun.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	WriteFile("MAPSELMD.INI", Ini);

	new SideClass("TestSide");
	int const sideIndex = SideClass::Array.Count - 1;
	new SideClass("NoSuchSide");
	int const lostIndex = SideClass::Array.Count - 1;
	HouseTypeClass * const house = new HouseTypeClass("TestHouse");
	house->SideIndex = sideIndex;
	static ScenarioClass scenario;
	scenario.HumanPlayerHouseTypeIndex = house->ArrayIndex;
	BSurface hidden(800, 600);
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;

	// The next mission: from stage 0's choices, the one whose scenario is
	// the name (either case).
	{
		MapSelect screen;
		scenario.Stage = 0;
		scenario.SetFileName("OLD.MAP");
		Check("next: found", screen.Choose_Next(&scenario, Wstring("ALL02SMD.MAP"))
			&& std::strcmp(scenario.FileName, "all02smd.map") == 0 && scenario.Stage == 1);
		Check("next: the data let go", screen.Data.Stages.Count == 0);
		scenario.Stage = 0;
		Check("next: not a choice, the name emptied", !screen.Choose_Next(&scenario, Wstring("ALL09SMD.MAP"))
			&& scenario.FileName[0] == 0 && scenario.Stage == 0);
		scenario.SetFileName("KEPT.MAP");
		scenario.Stage = 7;
		Check("next: no such stage, the name kept", !screen.Choose_Next(&scenario, Wstring("ALL02SMD.MAP"))
			&& std::strcmp(scenario.FileName, "KEPT.MAP") == 0 && screen.Data.Stages.Count == 0);
		Check("next: no scenario, no name", !screen.Choose_Next(nullptr, Wstring("X"))
			&& !screen.Choose_Next(&scenario, Wstring()));
		house->SideIndex = lostIndex;
		scenario.Stage = 0;
		Check("next: a side without a section", !screen.Choose_Next(&scenario, Wstring("ALL02SMD.MAP"))
			&& std::strcmp(scenario.FileName, "KEPT.MAP") == 0);
		house->SideIndex = sideIndex;
	}
	scenario.Stage = 0;
	char const * const name = "ALL03SMD.MAP";
	Check("next mission: the name back", MapSelect::Next_Mission(&scenario, name) == name
		&& std::strcmp(scenario.FileName, "ALL03SMD.MAP") == 0 && scenario.Stage == 2);

	// The screen's set-up and its end.
	{
		int const saved = MSFont::InstanceCount;
		MSFont::InstanceCount = 1;
		MapSelect screen;
		scenario.SetFileName("all01smd.map");
		Check("init: made", screen.Init(&scenario));
		Check("init: centred on 800 x 600, the text box moved", screen.OffsetX == 80 && screen.OffsetY == 100
			&& screen.TextRect.X == screen.Data.TextRect.X + 80 && screen.TextRect.Y == screen.Data.TextRect.Y + 100
			&& screen.TextRect.Width == screen.Data.TextRect.Width);
		Check("init: the font", screen.Font != nullptr);
		// PendingName emptied: assigning null (0x7B48D0) leaves "", not null.
		Check("init: no name pending", screen.Unknown_D8 == -1 && screen.PendingName == ""
			&& screen.PendingTimer.TimeLeft == 0);
		Check("init: the stages", screen.Data.Stages.Count == 3);
		screen.Shutdown();
		Check("shutdown: the font and the data gone", screen.Font == nullptr && screen.Data.Stages.Count == 0);
		scenario.SetFileName("NOWHERE.MAP");
		Check("init: no stage of the file", !screen.Init(&scenario) && screen.Font == nullptr
			&& screen.Data.Stages.Count == 0);
		Check("init: no scenario", !screen.Init(nullptr));

		screen.Set_Pending(Wstring("VOICE"), 30);
		Check("pending: the name and the time", screen.PendingName == "VOICE" && screen.PendingTimer.TimeLeft == 30);
		MSFont::InstanceCount = saved;
	}

	// The screen run: a stage with a movie takes its first choice.
	int const saved = MSFont::InstanceCount;
	MSFont::InstanceCount = 1;
	scenario.SetFileName("ALL01SMD.MAP");
	scenario.Stage = 0;
	ScenarioClass::WasGameSaved = true;
	char const * const chosen = MapSelect::Map_Selection(&scenario);
	Check("selection: the first choice", chosen == scenario.FileName
		&& std::strcmp(scenario.FileName, "all02smd.map") == 0 && scenario.Stage == 1 && !ScenarioClass::WasGameSaved);
	// A stage without a movie (MapVQ "", which counts as one) and without
	// choices: the executable reads Items[0] of the empty vector; FIX
	// MapSelectRunNoChoice chooses nothing and the file stays.
	if constexpr (Fixes::Enabled) {
		scenario.SetFileName("ALL03SMD.MAP");
		scenario.Stage = 2;
		Check("selection: no choices, kept (fix)", MapSelect::Map_Selection(&scenario) == scenario.FileName
			&& std::strcmp(scenario.FileName, "ALL03SMD.MAP") == 0 && scenario.Stage == 2);
	}
	MSFont::InstanceCount = saved;

	Test_Wrap_Text();

	DSurface::Hidden = savedHidden;
	unlink("MAPSELMD.INI");
	if (chdir("..") != 0) {
		std::printf("FAIL no way back\n");
		return 1;
	}
	if (failures == 0) {
		std::printf("w23m_mapselectrun: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
