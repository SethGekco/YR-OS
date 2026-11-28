#include "scenario/scenarioclass.h"

#include "game/globals.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"

#include <cstring>

namespace {

// The empty wide string at 0x887734 (the mission timer's caption).
WideChar const EmptyCaption[1] = {0};

// A countdown started now with nothing left: the start time and 0 left
// written as one struct copy (the clock word between them is the
// uninitialized local's in the original and is left alone here).
void Start_Empty(CDTimerClass & timer, int now)
{
	timer.StartTime = now;
	timer.TimeLeft = 0;
}

// A countdown's Stop, inlined: the time used since its start comes off
// what is left, 0 when that used it all up.
void Stop_Countdown(CDTimerClass & timer, int now)
{
	if (timer.StartTime != -1) {
		int const left = timer.TimeLeft;
		int const passed = now - timer.StartTime;
		timer.TimeLeft = passed < left ? left - passed : 0;
		timer.StartTime = -1;
	}
}

} // namespace

// gamemd 0x683610 ScenarioClass::Set_Defaults() (?)
void ScenarioClass::Set_Defaults()
{
	HomeCell = 699;           // +0x20C
	AltHomeCell = 699;        // +0x210
	UniqueID = 1000000;       // +0x214
	Difficulty1 = 1;          // +0x60C
	Difficulty2 = 1;          // +0x610

	// The elapsed time, counting up on the system clock: started, then
	// stopped with the ticks since its start gathered.
	Start_Empty(ElapsedTimer, static_cast<int>(SystemTimer::GetTime())); // 0x6C8C40; +0x614
	if (ElapsedTimer.StartTime != -1) {
		int const now = static_cast<int>(SystemTimer::GetTime());
		int const started = ElapsedTimer.StartTime;
		ElapsedTimer.StartTime = -1;
		ElapsedTimer.TimeLeft += now - started; // +0x61C
	}
	// The pause countdown, on the same clock: started and stopped.
	Start_Empty(PauseTimer, static_cast<int>(SystemTimer::GetTime())); // +0x620
	if (PauseTimer.StartTime != -1) {
		Stop_Countdown(PauseTimer, static_cast<int>(SystemTimer::GetTime()));
	}
	PauseCount = 0;           // +0x62C
	IsGamePaused = false;     // +0x630

	// The mission timer, on the frame clock: started and stopped.
	Start_Empty(MissionTimer, Unsorted::CurrentFrame); // 0xA8ED84; +0x11E8
	Stop_Countdown(MissionTimer, Unsorted::CurrentFrame);
	MissionTimerTextCSF = EmptyCaption; // +0x11F4; 0x887734
	// strncpy of the empty string (0x889F64) into a 32-byte local, its
	// last byte 0, then all 32 bytes over the label.
	std::memset(MissionTimerText, 0, sizeof MissionTimerText); // +0x11F8

	Start_Empty(ShroudRegrowTimer, Unsorted::CurrentFrame);  // +0x1218
	Start_Empty(FogTimer, Unsorted::CurrentFrame);           // +0x1224
	Start_Empty(IceTimer, Unsorted::CurrentFrame);           // +0x1230
	Start_Empty(unknown_timer_123c, Unsorted::CurrentFrame); // +0x123C
	Start_Empty(AmbientTimer, Unsorted::CurrentFrame);       // +0x1248
	Theater = -1;             // +0x1258
	IntroMovie = -1;          // +0x1434
	BriefMovie = -1;          // +0x1438
	WinMovie = -1;            // +0x143C
	LoseMovie = -1;           // +0x1440
	ActionMovie = -1;         // +0x1444
	PostScoreMovie = -1;      // +0x1448
	PreMapSelectMovie = -1;   // +0x144C
	ThemeIndex = -1;          // +0x1C70
	HumanPlayerHouseTypeIndex = 0; // +0x1C74
	CarryOverMoney = 0.0;     // +0x1C78 (two zero words)
	CarryOverCap = 0;         // +0x1C80
	Percent = 0;              // +0x1C84

	unknown_34A0 = 0;
	FreeRadar = false;              // +0x34A4
	TrainCrate = false;             // +0x34A5
	TiberiumGrowthEnabled = true;   // +0x34A6
	VeinGrowthEnabled = true;       // +0x34A7
	IceGrowthEnabled = true;        // +0x34A8
	BridgeDestroyed = false;        // +0x34A9
	VariablesChanged = false;       // +0x34AA
	AmbientChanged = false;         // +0x34AB
	EndOfGame = false;              // +0x34AC
	TimerInherit = false;           // +0x34AD
	SkipScore = false;              // +0x34AE
	OneTimeOnly = false;            // +0x34AF
	SkipMapSelect = false;          // +0x34B0
	TruckCrate = false;             // +0x34B1
	FillSilos = false;              // +0x34B2
	IgnoreGlobalAITriggers = false; // +0x34B4
	PlayerSideIndex = 0;            // +0x34B8
	MultiplayerOnly = false;        // +0x34BC
	PickedUpAnyCrate = false;       // +0x34BE
	Start_Empty(unknown_timer_34C0, Unsorted::CurrentFrame); // +0x34C0
	StartingDropships = 0;          // +0x34D0

	AmbientOriginal = 100;          // +0x3528
	AmbientCurrent = 100;           // +0x352C
	AmbientTarget = 100;            // +0x3530
	NormalLighting.Tint = {100, 100, 100}; // +0x3534
	NormalLighting.Ground = 50;     // +0x3540
	NormalLighting.Level = 8;       // +0x3544
	IonAmbient = 87;                // +0x3548
	IonLighting.Tint = {30, 40, 75}; // +0x354C
	IonLighting.Ground = 0;         // +0x3558
	IonLighting.Level = 0;          // +0x355C
	NukeAmbient = 200;              // +0x3560
	NukeLighting.Tint = {175, 150, 125}; // +0x3564
	NukeLighting.Ground = 100;      // +0x3570
	NukeLighting.Level = 100;       // +0x3574
	NukeAmbientChangeRate = 1;      // +0x3578
	TiberiumDeathToVisceroid = true; // +0x34B3 (stored here, with the 1 in hand)
	DominatorAmbient = 150;         // +0x357C
	DominatorLighting.Tint = {85, 20, 30}; // +0x3580
	DominatorLighting.Ground = 0;   // +0x358C
	DominatorLighting.Level = 0;    // +0x3590
	DominatorAmbientChangeRate = 1; // +0x3594
	InitTime = 10000;               // +0x359C
	Stage = 0;                      // +0x35A0
	UserInputLocked = false;        // +0x35A2
	ParTimeEasy = 3600;             // +0x35A4
	ParTimeMedium = 3600;           // +0x35A8
	ParTimeDifficult = 3600;        // +0x35AC
	UnderParTitle[0] = '\0';        // +0x35B0
	UnderParMessage[0] = '\0';      // +0x35CF
	OverParTitle[0] = '\0';         // +0x35EE
	OverParMessage[0] = '\0';       // +0x360D
	LSLoadMessage[0] = '\0';        // +0x362C
	LSBrief[0] = '\0';              // +0x364B
	LS640BriefLocX = 0;             // +0x366C
	LS640BriefLocY = 0;             // +0x3670
	LS800BriefLocX = 0;             // +0x3674
	LS800BriefLocY = 0;             // +0x3678
	LS640BkgdName[0] = '\0';        // +0x367C
	LS800BkgdName[0] = '\0';        // +0x36BC
	LS800BkgdPal[0] = '\0';         // +0x36FC
	TeamsPresent = false;           // +0x11E0
	NumCoopHumanStartSpots = 4;     // +0x11E4

	AllowableUnits.Clear();         // +0x34D4, slot 3
	AllowableUnitMaximums.Clear();  // +0x34F0
	DropshipUnitCounts.Clear();     // +0x350C

	if (SessionClass::Instance.GameMode == static_cast<int>(GameMode::Skirmish)) { // 0xA8B238
		WideChar const * const name = StringTable::LoadString("GUI:SkirmishGame", nullptr,
			"D:\\ra2mdpost\\Scenario.CPP", 0x20A); // 0x734E60; 0x83D854, 0x83D838
		ScenarioClass * const scenario = Instance; // 0xA8B230, not this
		// FIX ScenarioDefaultsSkirmishName: the executable copies the name
		// (wcscpy 0x7CA489) into the Instance's Name unbounded and through
		// the Instance unchecked (a fault without one); this copies nothing
		// without an Instance and cuts the name at the array's end.
		if (!Fixes::Enabled || scenario != nullptr) {
			std::size_t const capacity = sizeof scenario->Name / sizeof scenario->Name[0]; // +0x1360
			std::size_t n = 0;
			while ((!Fixes::Enabled || n + 1 < capacity) && name[n] != 0) {
				scenario->Name[n] = name[n];
				++n;
			}
			scenario->Name[n] = 0;
		}
	}
}
