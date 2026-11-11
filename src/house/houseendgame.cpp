// HouseClass: winning, losing and ending the game.

#include "house/houseclass.h"

#include "audio/voxclass.h"
#include "game/globals.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "text/stringtable.h"

HouseClass * HouseClass::Observer = nullptr; // 0xAC1198

namespace {

// The source file the two functions name to the string table.
char const HouseSource[] = "D:\\ra2mdpost\\House.CPP"; // 0x824724

// CDTimerClass::GetTimeLeft, as the two functions have it in line.
int TimeLeft(CDTimerClass const & timer)
{
	int left = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int const elapsed = Unsorted::CurrentFrame - timer.StartTime; // 0xA8ED84
		left = elapsed < left ? left - elapsed : 0;
	}
	return left;
}

// The grace period both Win and Lose start: SavourDelay minutes (x 900,
// truncated); in a multiplayer game that is not a skirmish the time left -
// or MaxAhead, when that is not more - is stretched to end on a frame that
// is a multiple of 10. (The timer's clock word takes an uninitialized
// stack word in the original, left alone here. The debug print of the
// frame and the time is the compiled-out 0x4068E0.)
void Start_Borrowed_Time(CDTimerClass & timer)
{
	timer.StartTime = Unsorted::CurrentFrame;
	timer.TimeLeft = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->SavourDelay, 900.0)); // +0x14C8; 0x7E27F8
	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	if (mode != 0 && mode != 5) {
		int left = TimeLeft(timer);
		if (left <= Game::Network::MaxAhead) { // 0xA8B550
			// A timer of MaxAhead frames started now.
			left = 0 < Game::Network::MaxAhead ? Game::Network::MaxAhead : 0;
		}
		timer.TimeLeft = ((Unsorted::CurrentFrame + 9 + left) / 10) * 10 - Unsorted::CurrentFrame;
		timer.StartTime = Unsorted::CurrentFrame;
	}
}

} // namespace

// gamemd 0x4FC9E0 HouseClass::Win(bool)
bool HouseClass::Win(bool atOnce)
{
	if (IsWinner || IsGameOver || IsLoser) { // +0x1F7, +0x1F6, +0x1F8
		return IsWinner;
	}
	IsWinner = true;
	if (!atOnce) {
		Start_Borrowed_Time(BorrowedTime); // +0x298
	}
	if (SessionClass::Instance.GameMode == 0) {
		if (!IsHumanPlayer && !IsInPlayerControl) { // +0x1EC, +0x1ED
			return IsWinner;
		}
		ScenarioClass::LockUserInput(); // 0x684240
		TacticalClass::Instance->SetScreenText(
			StringTable::LoadString("TXT_SCENARIO_WON", nullptr, HouseSource, 0x1607), 0); // 0x887324
		VoxClass::Play("EVA_MissionAccomplished", -1, -1);
	} else {
		if (this != CurrentPlayer) { // 0xA83D4C
			return IsWinner;
		}
		TacticalClass::Instance->SetScreenText(StringTable::LoadString("TXT_VICTORIOUS", nullptr, HouseSource, 0x160A), 2);
		VoxClass::Play("EVA_YouAreVictorious", -1, -1);
	}
	MapClass::Instance.RedrawSidebar(0); // the Map object 0x87F7E8
	return IsWinner;
}

// gamemd 0x4FCBD0 HouseClass::Lose(bool)
bool HouseClass::Lose(bool atOnce)
{
	IsWinner = false;
	if (IsGameOver || IsLoser) {
		return IsLoser;
	}
	IsLoser = true;
	if (!atOnce) {
		Start_Borrowed_Time(BorrowedTime);
	}
	if (SessionClass::Instance.GameMode == 0) {
		if (!IsHumanPlayer && !IsInPlayerControl) {
			return IsLoser;
		}
		ScenarioClass::LockUserInput();
		TacticalClass::Instance->SetScreenText(StringTable::LoadString("TXT_SCENARIO_LOST", nullptr, HouseSource, 0x163E), 1);
		VoxClass::Play("EVA_MissionFailed", -1, -1);
	} else {
		if (this != CurrentPlayer) {
			return IsLoser;
		}
		TacticalClass::Instance->SetScreenText(StringTable::LoadString("TXT_LOST", nullptr, HouseSource, 0x1641), 3);
		// An observer is not told.
		if (CurrentPlayer != Observer) { // 0xAC1198
			VoxClass::Play("EVA_YouHaveLost", -1, -1);
		}
	}
	MapClass::Instance.RedrawSidebar(0);
	return IsLoser;
}

// gamemd 0x4FCDC0 HouseClass::ForceEnd()
void HouseClass::ForceEnd()
{
	if (!IsLoser && !IsWinner) {
		Win(false);
	}
	if (BorrowedTime.StartTime == -1) {
		BorrowedTime.StartTime = Unsorted::CurrentFrame;
	}
}
