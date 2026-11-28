// Wave 22b (middle range): the cooperative campaign's score screens as the
// game mode shows them: slot 41 (0x5C44E0, the campaign's closing score)
// and slot 42 (0x5C42D0, a mission's score).
//
// Expected values by hand from the disassembly. The tallies come from
// CoopCampaignClass::GetScores (0x49BCE0, verified elsewhere): with no
// houses two zeroed records, the first given the campaign's first player's
// Kills / Built / Lost / Score (Scores[0], [2], [4], [6]), the second the
// other's, both the map index (in Winner); the time is Unknown68. Slot 42's
// screen is the mode's ScoreScreen, here a recorder put in its place (the
// screen's slot 1 is called through its vtable). Slot 41 makes its own
// CampaignEndScoreClass, so its real slot 1 (0x471420) runs: with no
// dialog template its dialog does not open; what it keeps (the count, the
// three values, the text) is read back. The
// environment for it (the frame's rectangles, the hidden surface, the
// score art's palettes in a folder of the test's own) is
// w19n_scoreshow_test's.
// VERIFIES 0x5C44E0
// VERIFIES 0x5C42D0
#include "coopcamp/campscore.h"
#include "coopcamp/coopcampaignclass.h"
#include "coopcamp/coopcampaignini.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"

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

struct Coop : MPCooperativeClass
{
	bool vt_entry_60() override { return false; }
	void vt_entry_A0(unsigned) override {}
	void vt_entry_AC() override {}
};

// What slot 1 of the score screen is given.
struct Shown
{
	int Count = -1;
	std::vector<CampaignScoreType> Lines;
	std::vector<CampaignScoreType *> Pointers;
	int Time = 0;
	bool More = false;
	int Group = 0;
	std::u16string Text;
};

struct RecordingScore : CampaignScoreClass
{
	explicit RecordingScore(std::vector<Shown> * log, bool outcome) : Log(log), Outcome(outcome) {}
	void Show(DynamicVectorClass<CampaignScoreType *> list, int unknown7, bool unknown8, int unknown9,
		WideChar const * text) override
	{
		Shown shown;
		shown.Count = list.Count;
		for (int i = 0; i < list.Count; ++i) {
			shown.Lines.push_back(*list.Items[i]);
			shown.Pointers.push_back(list.Items[i]);
		}
		shown.Time = unknown7;
		shown.More = unknown8;
		shown.Group = unknown9;
		shown.Text = text;
		Log->push_back(shown);
		CampaignScoreClass::unknown_89E04C = Outcome;
	}
	std::vector<Shown> * Log;
	bool Outcome;
};

WideChar NameA[] = u"Alpha Camp";
WideChar NameB[] = u"Bravo Camp";

// Five campaigns of COOPCAMPMD.INI (only the names are read).
struct Book
{
	Book()
	{
		for (int i = 0; i < 5; ++i) {
			Entries[i].Index = i;
			Entries[i].Name = i == 4 ? NameB : NameA;
		}
		CoopCampaignINIClass & list = CoopCampaignINIClass::Instance;
		list.Entries = Entries;
		list.Count = 5;
		list.Loaded = true;
	}
	~Book()
	{
		CoopCampaignINIClass & list = CoopCampaignINIClass::Instance;
		list.Entries = nullptr;
		list.Count = 0;
		list.Loaded = false;
	}
	CoopCampaignINIClass::Entry Entries[5];
};

// A campaign set at `index`, `map` of `maps` played.
CoopCampaignClass * Campaign(int index, int map, int maps)
{
	CoopCampaignClass * const campaign = new CoopCampaignClass();
	campaign->IsSet = true;
	campaign->CampaignIndex = index;
	campaign->MapIndex = map;
	campaign->MapCount = maps;
	for (int i = 0; i < 8; ++i) {
		campaign->Scores[i] = 10 * (i + 1);
	}
	campaign->Unknown68 = 4321;
	return campaign;
}

void TestMissionScore()
{
	Book book;
	std::vector<Shown> log;
	ScenarioClass & scenario = *ScenarioClass::Instance;

	// No campaign: the screen made, nothing shown, false.
	{
		Coop mode;
		CampaignScoreClass::unknown_89E04C = true;
		Check("mission: no campaign is false", !mode.vt_entry_A8());
		Check("mission: the screen made first", mode.ScoreScreen != nullptr);
		Check("mission: the outcome left", CampaignScoreClass::unknown_89E04C);
	}

	// A running timer: the ticks gathered and those since it started.
	{
		Coop mode;
		mode.ScoreScreen = new RecordingScore(&log, true);
		mode.Campaign = Campaign(3, 1, 4);
		scenario.ElapsedTimer.TimeLeft = 500;
		unsigned const start = SystemTimer::GetTime();
		scenario.ElapsedTimer.StartTime = static_cast<int>(start) - 100;
		bool const answer = mode.vt_entry_A8();
		unsigned const after = SystemTimer::GetTime();
		Check("mission: the outcome answered", answer);
		Check("mission: the outcome cleared", !CampaignScoreClass::unknown_89E04C);
		Check("mission: shown once", log.size() == 1);
		if (log.size() == 1) {
			Shown const & shown = log[0];
			Check("mission: two lines", shown.Count == 2);
			Check("mission: first player's tally", shown.Count == 2 && shown.Lines[0].Kills[0] == 10
				&& shown.Lines[0].Built[0] == 30 && shown.Lines[0].Lost[0] == 50 && shown.Lines[0].Score[0] == 70);
			Check("mission: second player's tally", shown.Count == 2 && shown.Lines[1].Kills[0] == 20
				&& shown.Lines[1].Built[0] == 40 && shown.Lines[1].Lost[0] == 60 && shown.Lines[1].Score[0] == 80);
			Check("mission: the map number in Survived", shown.Count == 2 && shown.Lines[0].Survived == 1
				&& shown.Lines[1].Survived == 1);
			int const low = 500 + 100;
			int const high = 500 + 100 + static_cast<int>(after - start);
			Check("mission: the elapsed time, not GetScores' time", shown.Time >= low && shown.Time <= high);
			Check("mission: maps left (1 < 4)", shown.More);
			Check("mission: campaign 3 is group 1", shown.Group == 1);
			Check("mission: the campaign's name", shown.Text == u"Alpha Camp");
		}
	}

	// A stopped timer: its ticks only; the last map; each campaign's group.
	int const groups[6] = {0, 0, 1, 1, 2, -1};
	for (int index = 0; index < 6; ++index) {
		log.clear();
		Coop mode;
		mode.ScoreScreen = new RecordingScore(&log, false);
		mode.Campaign = Campaign(index, 4, 4);
		scenario.ElapsedTimer.TimeLeft = 777;
		scenario.ElapsedTimer.StartTime = -1;
		bool const answer = mode.vt_entry_A8();
		bool const ok = log.size() == 1 && log[0].Time == 777 && !log[0].More && log[0].Group == groups[index];
		std::string const what = "mission: campaign " + std::to_string(index) + " group, time, no maps left";
		Check(what.c_str(), ok && !answer);
		if (index == 4) {
			Check("mission: the fifth's name", log.size() == 1 && log[0].Text == u"Bravo Camp");
		}
		if (index == 5) {
			Check("mission: no entry, an empty name", log.size() == 1 && log[0].Text.empty());
		}
	}

	// A cleared campaign: no index (group -1), no tallies.
	{
		log.clear();
		Coop mode;
		mode.ScoreScreen = new RecordingScore(&log, true);
		mode.Campaign = new CoopCampaignClass();
		Check("mission: cleared campaign answers", mode.vt_entry_A8());
		Check("mission: cleared campaign shown empty", log.size() == 1 && log[0].Count == 0 && log[0].Group == -1
			&& log[0].Text.empty());
	}
}

void ResetEnd()
{
	CampaignEndScoreClass::ListCount = -1;
	CampaignEndScoreClass::unknown_89DFD4 = -1;
	CampaignEndScoreClass::unknown_89E008 = -1;
	CampaignEndScoreClass::unknown_89DFC0 = -1;
	CampaignEndScoreClass::Text[0] = u'?';
	CampaignEndScoreClass::Text[1] = 0;
}

void TestClosingScore()
{
	Book book;
	GameOptionsClass::Instance.CampDifficulty = 2;

	// Nothing without a campaign, with the flag's low byte clear, or with
	// maps left.
	ResetEnd();
	{
		Coop mode;
		mode.vt_entry_A4(1);
	}
	Check("closing: no campaign, nothing", CampaignEndScoreClass::ListCount == -1);
	{
		Coop mode;
		mode.Campaign = Campaign(1, 3, 3);
		mode.vt_entry_A4(0x100); // the low byte only
	}
	Check("closing: flag clear, nothing", CampaignEndScoreClass::ListCount == -1);
	{
		Coop mode;
		mode.Campaign = Campaign(1, 2, 3);
		mode.vt_entry_A4(1);
	}
	Check("closing: maps left, nothing", CampaignEndScoreClass::ListCount == -1);

	// The last map played: the closing screen run.
	{
		Coop mode;
		mode.Campaign = Campaign(1, 3, 3);
		mode.vt_entry_A4(1);
	}
	// (The lines it kept point at the tallies, freed since.)
	Check("closing: two lines", CampaignEndScoreClass::ListCount == 2);
	Check("closing: GetScores' time", CampaignEndScoreClass::unknown_89DFD4 == 4321);
	Check("closing: the campaign difficulty", CampaignEndScoreClass::unknown_89E008 == 2);
	Check("closing: the campaign's index plus one", CampaignEndScoreClass::unknown_89DFC0 == 2);
	Check("closing: the campaign's name", std::u16string(CampaignEndScoreClass::Text) == u"Alpha Camp");

	// Past the map count too.
	ResetEnd();
	{
		Coop mode;
		mode.Campaign = Campaign(4, 5, 3);
		mode.vt_entry_A4(0xFF);
	}
	Check("closing: past the count, shown", CampaignEndScoreClass::ListCount == 2);
	Check("closing: index 4 plus one", CampaignEndScoreClass::unknown_89DFC0 == 5);
	Check("closing: the fifth's name", std::u16string(CampaignEndScoreClass::Text) == u"Bravo Camp");
	// A campaign without an entry: the executable reads the name through
	// null; with the fix no name.
	if constexpr (Fixes::Enabled) {
		ResetEnd();
		{
			Coop mode;
			mode.Campaign = Campaign(7, 5, 3);
			mode.vt_entry_A4(0xFF);
		}
		Check("closing: no entry, shown (fix)", CampaignEndScoreClass::ListCount == 2);
		Check("closing: index 7 plus one (fix)", CampaignEndScoreClass::unknown_89DFC0 == 8);
		Check("closing: no entry, an empty name (fix)", CampaignEndScoreClass::Text[0] == 0);
	}
}

// The score art's environment (see w19n_scoreshow_test).
struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	static char gameWindow = 0;
	Game::hWnd = &gameWindow;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	Target hidden;
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	mkdir("w22m_coop_score.d", 0755);
	if (chdir("w22m_coop_score.d") != 0) {
		std::printf("FAIL cannot enter w22m_coop_score.d\n");
		return 1;
	}
	char const * const palettes[6] = {"ASCORE.PAL", "SSCORE.PAL", "YSCORE.PAL", "MPASCRN.PAL", "MPSSCRN.PAL",
		"MPYSCRN.PAL"};
	for (char const * palette : palettes) {
		unsigned char data[768] = {};
		std::FILE * const out = std::fopen(palette, "wb");
		Check("a palette written", out != nullptr && std::fwrite(data, 1, sizeof(data), out) == sizeof(data));
		if (out != nullptr) {
			std::fclose(out);
		}
	}
	BSurface alternate(8, 8);
	Surface * const savedAlternate = ScreenSurface::Alternate;
	ScreenSurface::Alternate = &alternate;

	TestMissionScore();
	TestClosingScore();

	ScenarioClass::Instance = nullptr;
	DSurface::Hidden = savedHidden;
	ScreenSurface::Alternate = savedAlternate;
	for (char const * palette : palettes) {
		std::remove(palette);
	}
	if (chdir("..") == 0) {
		rmdir("w22m_coop_score.d");
	}
	Game::hWnd = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
