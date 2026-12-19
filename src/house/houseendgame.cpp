// HouseClass: winning, losing and ending the game.

#include "house/houseclass.h"

#include "audio/voxclass.h"
#include "beacon/beaconmanagerclass.h"
#include "cell/cellclass.h"
#include "color/colorscheme.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "planning/planningtokenclass.h"
#include "platform/wprintf.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "tactical/tacticalclass.h"
#include "text/stringtable.h"
#include "ui/ui.h"
#include "unit/unitclass.h"

#include <cstdarg>

HouseClass * HouseClass::Observer = nullptr; // 0xAC1198
bool HouseClass::DefeatClosedThumb = true; // 0x824410

namespace {

// The source file the two functions name to the string table.
char const HouseSource[] = "D:\\ra2mdpost\\House.CPP"; // 0x824724

// CDTimerClass::GetTimeLeft, as the two functions have it in line.
int TimeLeft(CDTimerClass const & timer)
{
	int const remain = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int const passed = Unsorted::CurrentFrame - timer.StartTime; // 0xA8ED84
		if (passed < remain) {
			return remain - passed;
		} else {
			return 0;
		}
	}
	return remain;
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

// swprintf 0x7CA564 into AcceptDefeat's 160-byte (80-character) stack
// buffer. The original is unbounded; a 20-character house name and the
// table's text could run past it there, here the line is cut at 79
// characters.
void Format_Line(WideChar (&line)[80], WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(line, 80, format, args);
	va_end(args);
}

// AcceptDefeat's message: "TXT_PLAYER_DEFEATED" (at `line` of House.CPP)
// with the house's display name, in colour scheme `color`, style 0x4046,
// shown for the rules' MessageDelay minutes (x 900 frames, chopped); then
// the announcer's `speech`.
void Announce_Defeat(HouseClass const & house, int line, int color, char const * speech)
{
	WideChar text[80];
	Format_Line(text, StringTable::LoadString("TXT_PLAYER_DEFEATED", nullptr, HouseSource, line), house.UIName); // 0x824C18; +0x1602A
	int const timeout = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0)); // +0x14C0; 0x7E27F8; 0x7C5F00
	MessageListClass::Instance.AddMessage(nullptr, 0, text, color, 0x4046, timeout, false); // 0x5D3BA0 on 0xA8BC60
	VoxClass::Play(speech, -1, -1); // 0x752700
}

// Whether `house` is alive and takes part: not defeated, its country not
// MultiplayPassive (+0x1A6).
bool Taking_Part(HouseClass const * house)
{
	return house != nullptr && !house->Defeated && !house->Type->MultiplayPassive; // +0x1F5; +0x34
}

// HouseClass::IsAlliedWith by index, as AcceptDefeat has it in line: the
// same ArrayIndex, or `other`'s bit (its index taken modulo 32 by the
// shift) in `house`'s Allies; an index of -1 is no ally.
bool Allied_In_Line(HouseClass const * house, HouseClass const * other)
{
	int const index = other->ArrayIndex; // +0x30
	if (index == house->ArrayIndex) {
		return true;
	}
	return index != -1 && (house->Allies & (1u << (index & 31))) != 0; // +0x5788
}

} // namespace

// gamemd 0x4FC0B0 HouseClass::AcceptDefeat()
void HouseClass::AcceptDefeat()
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	Defeated = true; // +0x1F5
	if (IQLevel2 == rules->MaxIQLevels) { // +0x24C; +0x1434
		if (!IsControlledByHuman() && rules->Paranoid && session.GameMode != 0) { // +0x17E0
			AllyAIHouses(); // 0x501640
		}
	}

	unsigned const flags = ScenarioClass::Instance->SpecialFlags; // 0xA8B230; +0x00
	if ((flags & static_cast<unsigned>(ScenarioFlag::CTFMode)) != 0) { // 0x10
		// The flag comes off the unit holding it, else off its home cell
		// when that is set (compared with the zero cell 0xA8EF98).
		AbstractClass * holder = OurFlagCarrier; // +0x53DC
		if (holder == nullptr && (OurFlagCoords.X != 0 || OurFlagCoords.Y != 0)) { // +0x53E0
			holder = MapClass::Instance.GetCellAt(OurFlagCoords); // 0x5657A0 on 0x87F7E8
		}
		if (holder != nullptr) {
			UpdateFlagCoords(holder, true); // 0x4FBE40
		}
	}
	// The bit YRpp names HarvesterImmune (0x800): every living vehicle of
	// the house goes. The list's Items and Count are read again each step.
	if (session.GameMode != 0 && (flags & static_cast<unsigned>(ScenarioFlag::HarvesterImmune)) != 0) {
		for (int i = 0; i < UnitClass::Array.Count; ++i) { // 0x8B4118
			UnitClass * const unit = UnitClass::Array.Items[i]; // 0x8B410C
			if (unit->Owner == this && unit->IsAlive) { // +0x21C; +0x90
				unit->UnInit(); // slot 62 (+0xF8)
			}
		}
	}

	if (this == CurrentPlayer) { // 0xA83D4C
		BeaconManagerClass::Instance.DeleteAllBeacons(CurrentPlayer->ArrayIndex); // 0x89C3B0; 0x431410
		DefeatClosedThumb = TabClass::Instance.ThumbActive; // 0x824410; +0x5544 of 0x87F7E8
		if (DefeatClosedThumb) {
			TabClass::Instance.CloseThumb(); // 0x6D1660
		}
		Planning::End_Mode(); // 0x637A10
		DisplayClass::Instance.SetPlaceBeaconMode(0); // 0x4AC960
		session.MultiplayerObserver = 1; // 0xA8B538 (HouseClass::MuteSWLaunches)
		MapClass::Instance.ClearShroud(this); // 0x577F30
		RadarClass::Instance.SetAvailable(true); // 0x656DF0
		DSurface::Hidden->Fill(0); // 0x88730C; slot 6 (+0x18)
		MapClass::Instance.RedrawSidebar(2); // 0x4F42F0
		// The chat goes to everyone (eight bytes set to 1 as two dwords).
		for (bool & recipient : session.ChatRecipients) { // 0xA8D108 .. 0xA8D10F
			recipient = true;
		}
		if (UI::GetTopDialogValue() == 0x73) { // 0x775B20
			RadarClass::Instance.Refresh_Diplomacy_Dialog(UI::GetTopDialog()); // 0x658640 on 0x87F7E8; 0x775B10
		}
		if (Observer != CurrentPlayer) { // 0xAC1198
			Announce_Defeat(*this, 0x1383, PlayerColorToColorScheme(session.PlayerColor), "EVA_YouHaveLost"); // +0x15C; 0x69A310; 0x824C08
		}
		MapClass::Instance.RedrawSidebar(0);
		Debug::Log("MPlayer_Defeated() - Player %s has been defeated (OBIWAN MODE)\n", PlainName); // +0x15FF4
	} else {
		if (!Type->MultiplayPassive) { // +0x34; +0x1A6
			// Written through HouseClass::Array at this house's ArrayIndex
			// (this house).
			MapIsClear = true; // +0x241
			Debug::Log("MPlayer_Defeated: frame %d, house id %d, MapIsClear set to true\n", Unsorted::CurrentFrame, ArrayIndex);
			if (this != Observer) {
				Announce_Defeat(*this, 0x1399, ColorSchemeIndex, "EVA_PlayerDefeated"); // +0x16054; 0x824B70
			}
			MapClass::Instance.RedrawSidebar(0);
		}
		Debug::Log("MPlayer_Defeated() - Opponent %s has been defeated\n", PlainName);
	}

	// The living houses that take part, and the humans among them.
	int alive = 0;
	int humans = 0;
	for (int i = 0; i < ArrayCount; ++i) { // 0xA80238
		HouseClass const * const house = ArrayItems[i]; // 0xA8022C
		if (Taking_Part(house)) {
			if (house->IsControlledByHuman()) { // in line: +0x1EC, +0x1ED in a campaign
				++humans;
			}
			++alive;
		}
	}
	Debug::Log("MPlayer_Defeated() - Alive = %d, Humans = %d\n", alive, humans);

	// Two of them not allied (either way): the game goes on unless only
	// one is alive or no human is (neither can hold with such a pair).
	bool enemies = false;
	for (int i = 0; i < ArrayCount && !enemies; ++i) {
		HouseClass const * const house = ArrayItems[i];
		if (!Taking_Part(house)) {
			continue;
		}
		for (int j = 0; j < ArrayCount; ++j) {
			HouseClass const * const other = ArrayItems[j];
			if (!Taking_Part(other) || other == house) {
				continue;
			}
			if (!Allied_In_Line(house, other) || !Allied_In_Line(other, house)) {
				enemies = true;
				break;
			}
		}
	}
	if (enemies) {
		if (alive != 1 && humans != 0) {
			return;
		}
	} else {
		session.SawCompletion = true; // 0xA8B8C1
		Debug::Log("Saw game completion due to player defeat\n");
		// Quirk: from here the count of the living is taken as 1.
		alive = 1;
		Debug::Log("MPlayer_Defeated() - All remaining players are allied\n");
	}

	if (DefeatClosedThumb) { // 0x824410, possibly from an earlier call
		TabClass::Instance.OpenThumb(); // 0x6D1610
	}
	HouseClass * const player = CurrentPlayer;
	if (!player->Defeated) {
		Debug::Log("MPlayer_Defeated() - Flag_To_Win\n");
		player->Win(false); // 0x4FC9E0
		return;
	}
	// A cooperative mode: slots 1 and 2 of the game mode (0xA8B23C) in
	// game mode 3 or 4.
	MPGameModeClass * const mode = session.MPGameMode;
	bool const cooperative = (session.GameMode == 3 || session.GameMode == 4) && mode != nullptr
		&& mode->vt_entry_04() && mode->vt_entry_08();
	if (alive == 1 && cooperative) {
		// A human house left (the passive countries count here).
		bool human = false;
		for (int i = 0; i < ArrayCount; ++i) {
			HouseClass const * const house = ArrayItems[i];
			if (house != nullptr && !house->Defeated && house->IsControlledByHuman()) {
				human = true;
			}
		}
		if (human) {
			Debug::Log("MPlayer_Defeated() - Allies win, Flag_To_Win\n");
			player->Win(false);
			return;
		}
		Debug::Log("MPlayer_Defeated() - Allies lost, Flag_To_Lose\n");
	} else {
		Debug::Log("MPlayer_Defeated() - Flag_To_Lose\n");
	}
	player->Lose(false); // 0x4FCBD0
}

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
		return; // the borrowed time is left to Win
	}
	if (BorrowedTime.StartTime == -1) {
		BorrowedTime.StartTime = Unsorted::CurrentFrame;
	}
}
