// ScenarioClass's defaults (wave 16b, upper range): every field the reset
// writes, the ones it leaves alone, the timers on both clocks, the three
// lists, the skirmish name written into the Instance (not the object), and
// the new fields through the save image. Expected values by hand from the
// disassembly of 0x683610. The scenario's CRC share (0x68B940): the
// expected value is the same engine fed by hand, value by value, in the
// order read off the disassembly (the engine's own operators are verified
// elsewhere).
// VERIFIES 0x683610
// VERIFIES 0x68B940
#include "scenario/scenarioclass.h"

#include "game/globals.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"

#include <cstdio>
#include <cstring>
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

bool WideEquals(WideChar const * a, WideChar const * b)
{
	std::size_t i = 0;
	for (; a[i] != 0 && b[i] != 0; ++i) {
		if (a[i] != b[i]) {
			return false;
		}
	}
	return a[i] == b[i];
}

std::size_t WideLength(WideChar const * text)
{
	std::size_t n = 0;
	while (text[n] != 0) {
		++n;
	}
	return n;
}

WideChar * WideCopy(char16_t const * text)
{
	std::size_t const n = WideLength(text);
	WideChar * copy = new WideChar[n + 1];
	for (std::size_t i = 0; i <= n; ++i) {
		copy[i] = text[i];
	}
	return copy;
}

// A table of one label, "GUI:SkirmishGame", whose value is `value`.
void Load_Table(char16_t const * value)
{
	CSFLabel * const labels = new CSFLabel[1];
	std::memset(labels, 0, sizeof(CSFLabel));
	std::strcpy(labels[0].Name, "GUI:SkirmishGame");
	labels[0].NumValues = 1;
	labels[0].FirstValueIndex = 0;
	WideChar ** const values = new WideChar *[1];
	values[0] = WideCopy(value);
	char ** const extras = new char *[1];
	extras[0] = nullptr;
	StringTable::Labels = labels;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;
	StringTable::LabelCount = 1;
	StringTable::ValueCount = 1;
	StringTable::MaxLabelLen = 16;
	StringTable::IsLoaded = true;
}

void Dirty_Timer(CDTimerClass & timer)
{
	timer.StartTime = 123;
	timer.Clock = 77;
	timer.TimeLeft = 456;
}

// Every field the reset touches, and a few it leaves alone, set to values
// it never writes.
void Dirty(ScenarioClass & s)
{
	s.HomeCell = s.AltHomeCell = 5;
	s.UniqueID = 7;
	s.Difficulty1 = s.Difficulty2 = 2;
	Dirty_Timer(s.ElapsedTimer);
	Dirty_Timer(s.PauseTimer);
	s.PauseCount = 3;
	s.IsGamePaused = true;
	Dirty_Timer(s.MissionTimer);
	s.MissionTimerTextCSF = nullptr;
	std::memset(s.MissionTimerText, 'x', sizeof s.MissionTimerText);
	Dirty_Timer(s.ShroudRegrowTimer);
	Dirty_Timer(s.FogTimer);
	Dirty_Timer(s.IceTimer);
	Dirty_Timer(s.unknown_timer_123c);
	Dirty_Timer(s.AmbientTimer);
	Dirty_Timer(s.unknown_timer_34C0);
	s.Theater = 2;
	s.IntroMovie = s.BriefMovie = s.WinMovie = s.LoseMovie = 4;
	s.ActionMovie = s.PostScoreMovie = s.PreMapSelectMovie = 4;
	s.ThemeIndex = 9;
	s.HumanPlayerHouseTypeIndex = 6;
	s.CarryOverMoney = 0.5;
	s.CarryOverCap = 100;
	s.Percent = 50;
	s.unknown_34A0 = 1;
	s.FreeRadar = s.TrainCrate = s.BridgeDestroyed = s.VariablesChanged = true;
	s.AmbientChanged = s.EndOfGame = s.TimerInherit = s.SkipScore = s.OneTimeOnly = true;
	s.SkipMapSelect = s.TruckCrate = s.FillSilos = s.IgnoreGlobalAITriggers = true;
	s.MultiplayerOnly = s.PickedUpAnyCrate = true;
	s.TiberiumGrowthEnabled = s.VeinGrowthEnabled = s.IceGrowthEnabled = false;
	s.TiberiumDeathToVisceroid = false;
	s.PlayerSideIndex = 2;
	s.StartingDropships = 3;
	s.CampaignIndex = 11; // not reset
	s.TechLevel = 12;     // not reset
	s.AmbientOriginal = s.AmbientCurrent = s.AmbientTarget = 1;
	s.NormalLighting = LightingStruct{{1, 2, 3}, 4, 5};
	s.IonAmbient = 1;
	s.IonLighting = LightingStruct{{1, 2, 3}, 4, 5};
	s.NukeAmbient = 1;
	s.NukeLighting = LightingStruct{{1, 2, 3}, 4, 5};
	s.NukeAmbientChangeRate = 9;
	s.DominatorAmbient = 1;
	s.DominatorLighting = LightingStruct{{1, 2, 3}, 4, 5};
	s.DominatorAmbientChangeRate = 9;
	s.InitTime = 1;
	s.Stage = 4;
	s.UserInputLocked = true;
	s.ParTimeEasy = s.ParTimeMedium = s.ParTimeDifficult = 1;
	std::memset(s.UnderParTitle, 'a', sizeof s.UnderParTitle);
	std::memset(s.UnderParMessage, 'a', sizeof s.UnderParMessage);
	std::memset(s.OverParTitle, 'a', sizeof s.OverParTitle);
	std::memset(s.OverParMessage, 'a', sizeof s.OverParMessage);
	std::memset(s.LSLoadMessage, 'a', sizeof s.LSLoadMessage);
	std::memset(s.LSBrief, 'a', sizeof s.LSBrief);
	s.LS640BriefLocX = s.LS640BriefLocY = s.LS800BriefLocX = s.LS800BriefLocY = 8;
	std::memset(s.LS640BkgdName, 'b', sizeof s.LS640BkgdName);
	std::memset(s.LS800BkgdName, 'b', sizeof s.LS800BkgdName);
	std::memset(s.LS800BkgdPal, 'b', sizeof s.LS800BkgdPal);
	s.TeamsPresent = true;
	s.NumCoopHumanStartSpots = 8;
	s.AllowableUnits.AddItem(nullptr);
	s.AllowableUnitMaximums.AddItem(3);
	s.DropshipUnitCounts.AddItem(4);
	s.Name[0] = u'Z';
	s.Name[1] = 0;
}

bool Lit(LightingStruct const & l, int r, int g, int b, int ground, int level)
{
	return l.Tint.Red == r && l.Tint.Green == g && l.Tint.Blue == b && l.Ground == ground && l.Level == level;
}

bool Running_Empty(CDTimerClass const & t, int frame)
{
	return t.StartTime == frame && t.TimeLeft == 0 && t.Clock == 77;
}

} // namespace

int main()
{
	static ScenarioClass scenario;
	static ScenarioClass other;
	ScenarioClass::Instance = &other;
	Unsorted::CurrentFrame = 500;
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Campaign);

	Dirty(scenario);
	scenario.Set_Defaults();
	ScenarioClass const & s = scenario;
	Check("home cells 699", s.HomeCell == 699 && s.AltHomeCell == 699);
	Check("UniqueID 1,000,000", s.UniqueID == 1000000);
	Check("difficulties 1", s.Difficulty1 == 1 && s.Difficulty2 == 1);
	// The elapsed timer: started and stopped, the ticks between the two
	// clock reads gathered (0, or 1 when a 16 ms tick fell between).
	Check("elapsed timer stopped, nothing much gathered", s.ElapsedTimer.StartTime == -1
		&& s.ElapsedTimer.TimeLeft >= 0 && s.ElapsedTimer.TimeLeft <= 1 && s.ElapsedTimer.Clock == 77);
	Check("pause timer stopped at 0", s.PauseTimer.StartTime == -1 && s.PauseTimer.TimeLeft == 0);
	Check("not paused", s.PauseCount == 0 && !s.IsGamePaused);
	Check("mission timer stopped at 0", s.MissionTimer.StartTime == -1 && s.MissionTimer.TimeLeft == 0
		&& s.MissionTimer.Clock == 77);
	Check("timer caption empty", s.MissionTimerTextCSF != nullptr && s.MissionTimerTextCSF[0] == 0);
	bool labelZero = true;
	for (char c : s.MissionTimerText) {
		labelZero = labelZero && c == 0;
	}
	Check("timer label all zero", labelZero);
	Check("frame timers running with 0 left", Running_Empty(s.ShroudRegrowTimer, 500) && Running_Empty(s.FogTimer, 500)
		&& Running_Empty(s.IceTimer, 500) && Running_Empty(s.unknown_timer_123c, 500)
		&& Running_Empty(s.AmbientTimer, 500) && Running_Empty(s.unknown_timer_34C0, 500));
	Check("theater -1", s.Theater == -1);
	Check("movies -1", s.IntroMovie == -1 && s.BriefMovie == -1 && s.WinMovie == -1 && s.LoseMovie == -1
		&& s.ActionMovie == -1 && s.PostScoreMovie == -1 && s.PreMapSelectMovie == -1);
	Check("theme -1", s.ThemeIndex == -1);
	Check("carry-over and percent 0", s.HumanPlayerHouseTypeIndex == 0 && s.CarryOverMoney == 0.0
		&& s.CarryOverCap == 0 && s.Percent == 0);
	Check("flags false", s.unknown_34A0 == 0 && !s.FreeRadar && !s.TrainCrate && !s.BridgeDestroyed
		&& !s.VariablesChanged && !s.AmbientChanged && !s.EndOfGame && !s.TimerInherit && !s.SkipScore
		&& !s.OneTimeOnly && !s.SkipMapSelect && !s.TruckCrate && !s.FillSilos && !s.IgnoreGlobalAITriggers
		&& !s.MultiplayerOnly && !s.PickedUpAnyCrate);
	Check("growths and visceroids true", s.TiberiumGrowthEnabled && s.VeinGrowthEnabled && s.IceGrowthEnabled
		&& s.TiberiumDeathToVisceroid);
	Check("side and dropships 0", s.PlayerSideIndex == 0 && s.StartingDropships == 0);
	Check("campaign index and tech level left alone", s.CampaignIndex == 11 && s.TechLevel == 12);
	Check("ambient 100", s.AmbientOriginal == 100 && s.AmbientCurrent == 100 && s.AmbientTarget == 100);
	Check("normal lighting", Lit(s.NormalLighting, 100, 100, 100, 50, 8));
	Check("ion lighting", s.IonAmbient == 87 && Lit(s.IonLighting, 30, 40, 75, 0, 0));
	Check("nuke lighting", s.NukeAmbient == 200 && Lit(s.NukeLighting, 175, 150, 125, 100, 100)
		&& s.NukeAmbientChangeRate == 1);
	Check("dominator lighting", s.DominatorAmbient == 150 && Lit(s.DominatorLighting, 85, 20, 30, 0, 0)
		&& s.DominatorAmbientChangeRate == 1);
	Check("InitTime 10000", s.InitTime == 10000);
	Check("stage 0, input unlocked", s.Stage == 0 && !s.UserInputLocked);
	Check("par times 3600", s.ParTimeEasy == 3600 && s.ParTimeMedium == 3600 && s.ParTimeDifficult == 3600);
	Check("texts empty, only the first byte", s.UnderParTitle[0] == 0 && s.UnderParTitle[1] == 'a'
		&& s.UnderParMessage[0] == 0 && s.OverParTitle[0] == 0 && s.OverParMessage[0] == 0
		&& s.LSLoadMessage[0] == 0 && s.LSBrief[0] == 0 && s.LSBrief[1] == 'a');
	Check("briefing positions 0", s.LS640BriefLocX == 0 && s.LS640BriefLocY == 0 && s.LS800BriefLocX == 0
		&& s.LS800BriefLocY == 0);
	Check("background names empty", s.LS640BkgdName[0] == 0 && s.LS800BkgdName[0] == 0 && s.LS800BkgdPal[0] == 0
		&& s.LS800BkgdPal[1] == 'b');
	Check("teams and coop spots", !s.TeamsPresent && s.NumCoopHumanStartSpots == 4);
	Check("lists cleared", s.AllowableUnits.Count == 0 && s.AllowableUnitMaximums.Count == 0
		&& s.DropshipUnitCounts.Count == 0);
	Check("campaign: the name left alone", s.Name[0] == u'Z' && other.Name[0] == 0);

	// A skirmish: the Instance's name, not this one's, from the table.
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
	Load_Table(u"Skirmish Game");
	Dirty(scenario);
	scenario.Set_Defaults();
	Check("skirmish: the Instance's name", WideEquals(other.Name, u"Skirmish Game"));
	Check("skirmish: this one's left alone", scenario.Name[0] == u'Z' && scenario.Name[1] == 0);
	other.Set_Defaults();
	Check("skirmish: the Instance itself", WideEquals(other.Name, u"Skirmish Game"));
	StringTable::Unload();
	if constexpr (Fixes::Enabled) {
		// A value longer than the name: cut at 44 units (FIX
		// ScenarioDefaultsSkirmishName: the executable's wcscpy runs on).
		Load_Table(u"0123456789012345678901234567890123456789012345678901234567890");
		scenario.Set_Defaults();
		Check("long name cut at 44 units", WideLength(other.Name) == 44 && other.Name[43] == u'3');
		StringTable::Unload();
	}
	// No table: the fatal text, as LoadString answers.
	other.Name[0] = 0;
	scenario.Set_Defaults();
	Check("no table: the fatal text", other.Name[0] != 0 && other.Name[0] == StringTable::FatalText[0]);
	// No Instance: nothing written (FIX ScenarioDefaultsSkirmishName: the
	// executable writes through null, so only the fixed build is asked).
	ScenarioClass::Instance = nullptr;
	scenario.Name[0] = u'Q';
	if constexpr (Fixes::Enabled) {
		scenario.Set_Defaults();
	}
	Check("no Instance: nothing", scenario.Name[0] == u'Q');
	ScenarioClass::Instance = &other;
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Campaign);

	// The new fields through the save image.
	scenario.Set_Defaults();
	scenario.Name[0] = u'N';
	scenario.Name[1] = 0;
	std::strcpy(scenario.LSBrief, "brief");
	scenario.FreeRadar = true;
	std::vector<unsigned char> image(ScenarioClass::ImageSize, 0);
	scenario.Pack_Image(image.data());
	auto word = [&](int at) {
		return static_cast<unsigned>(image[at]) | static_cast<unsigned>(image[at + 1]) << 8
			| static_cast<unsigned>(image[at + 2]) << 16 | static_cast<unsigned>(image[at + 3]) << 24;
	};
	Check("image: home cells", word(0x20C) == 699 && word(0x210) == 699 && word(0x610) == 1);
	Check("image: movies and theme", word(0x1434) == 0xFFFFFFFFu && word(0x144C) == 0xFFFFFFFFu
		&& word(0x1C70) == 0xFFFFFFFFu);
	Check("image: fog timer", word(0x1224) == 500 && word(0x122C) == 0);
	Check("image: name", image[0x1360] == 'N' && image[0x1361] == 0 && image[0x1362] == 0);
	Check("image: flags", image[0x34A4] == 1 && image[0x34B3] == 1 && image[0x34BC] == 0);
	Check("image: init and par times", word(0x359C) == 10000 && word(0x35A4) == 3600 && word(0x35AC) == 3600);
	Check("image: brief", std::memcmp(image.data() + 0x364B, "brief", 6) == 0);
	static ScenarioClass back;
	back.Unpack_Image(image.data());
	Check("unpacked: the new fields back", back.HomeCell == 699 && back.Difficulty2 == 1 && back.IntroMovie == -1
		&& back.ThemeIndex == -1 && back.FreeRadar && back.TiberiumDeathToVisceroid && back.InitTime == 10000
		&& back.ParTimeMedium == 3600 && std::strcmp(back.LSBrief, "brief") == 0 && back.Name[0] == u'N'
		&& back.FogTimer.StartTime == 500 && back.unknown_timer_34C0.StartTime == 500);

	// The CRC share: every field distinct, the elapsed timer stopped (no
	// clock), the mission timer running.
	static ScenarioClass c;
	std::strcpy(c.UIName, "Name:A01");
	c.IntroMovie = 1; c.BriefMovie = 2; c.WinMovie = 3; c.LoseMovie = 4;
	c.ActionMovie = 5; c.PostScoreMovie = 6; c.PreMapSelectMovie = 7;
	c.HumanPlayerHouseTypeIndex = 8; c.Percent = 9; c.ThemeIndex = 10;
	c.CarryOverMoney = 0.25;
	c.MultiplayerOnly = true; c.TimerInherit = false;
	c.CarryOverCap = -250; // -2, truncated toward zero
	c.unknown_34A0 = 11; c.EndOfGame = true; c.CampaignIndex = 12;
	c.SkipScore = false; c.OneTimeOnly = true; c.SkipMapSelect = true; c.FillSilos = false;
	c.IgnoreGlobalAITriggers = true; c.TruckCrate = false;
	c.StartingDropships = 13;
	Unsorted::CurrentFrame = 1000;
	c.MissionTimer.StartTime = 990; c.MissionTimer.TimeLeft = 25;  // 15 left
	c.ShroudRegrowTimer.StartTime = 900; c.ShroudRegrowTimer.TimeLeft = 25; // used up: 0
	c.FogTimer.StartTime = -1; c.FogTimer.TimeLeft = 14;            // stopped: 14
	c.IceTimer.StartTime = -1; c.IceTimer.TimeLeft = -3;            // as it is
	c.unknown_timer_123c.StartTime = 999; c.unknown_timer_123c.TimeLeft = 2; // 1 left
	c.ElapsedTimer.StartTime = -1; c.ElapsedTimer.TimeLeft = 1234;
	c.Difficulty1 = 2; c.Difficulty2 = 0; c.Theater = 3;
	c.NormalLighting = LightingStruct{{100, 101, 102}, 16, 17};
	c.FreeRadar = true;
	c.IonAmbient = 18;
	c.IonLighting = LightingStruct{{19, 20, 21}, 22, 23};
	c.AmbientOriginal = 24; c.AmbientCurrent = 25; c.AmbientTarget = 26;
	auto expected = [&](bool swapFirstBools, int elapsed = 1234) {
		CRCEngine e;
		e("Name:A01");
		for (int v : {1, 2, 3, 4, 5, 6, 7, 8, 9, 10}) {
			e(v);
		}
		e(0.25);
		e(!swapFirstBools); // MultiplayerOnly
		e(swapFirstBools);  // TimerInherit
		e(-2);
		e(11);
		e(true);
		e(12);
		e(false); e(true); e(true); e(false); e(true); e(false);
		e(9);
		e(13);
		for (int v : {15, 0, 14, -3, 1}) {
			e(v);
		}
		e(elapsed);
		for (int v : {2, 0, 3, 16, 17}) {
			e(v);
		}
		e(true);
		for (int v : {18, 19, 20, 21, 22, 23, 24, 25, 26}) {
			e(v);
		}
		return e();
	};
	CRCEngine got;
	c.Compute_CRC(got);
	Check("CRC: the fields in the disassembly's order", got() == expected(false));
	Check("CRC: order matters (two bools swapped differ)", expected(false) != expected(true));
	// A running elapsed timer adds the clock's ticks since its start: with
	// StartTime set to the clock now, the value is TimeLeft (or one more
	// when a 16 ms tick falls between the two reads).
	c.ElapsedTimer.StartTime = static_cast<int>(SystemTimer::GetTime());
	CRCEngine running;
	c.Compute_CRC(running);
	Check("CRC: a running elapsed timer counts from its start", (running() == expected(false) || running() == expected(false, 1235)));

	ScenarioClass::Instance = nullptr;
	if (failures == 0) {
		std::printf("w16u_scenariodefaults_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
