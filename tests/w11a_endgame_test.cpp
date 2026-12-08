// VERIFIES 0x4FC9E0 (HouseClass::Win)
// VERIFIES 0x4FCBD0 (HouseClass::Lose)
// VERIFIES 0x4FCDC0 (HouseClass::ForceEnd)
// Expected values by hand from the disassembly. The texts shown are asked
// of the string table again here (no table is loaded, so each label gives
// its own "missing" text).
//
// Not pinned: the announcer's lines (no sound runs in a test).
#include "fakes.h"
#include "w15a_peek.h"

#include "display/displayclass.h"
#include "game/globals.h"
#include "map/mapclass.h"
#include "platform/mouse.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "tactical/tacticalclass.h"
#include "text/stringtable.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <memory>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
};

bool Shows(TacticalClass const & tactical, char const * label, int frame)
{
	WideChar const * const text = StringTable::LoadString(label, nullptr, "", 0);
	int i = 0;
	for (; i < 63 && text[i] != 0; ++i) {
		if (tactical.ScreenText[i] != text[i]) {
			return false;
		}
	}
	return tactical.ScreenText[i] == 0 && tactical.EndGameGraphicsFrame == frame;
}

} // namespace

int main()
{
	static RulesClass rules;
	RulesClass::Instance = &rules;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	static TacticalClass tactical;
	TacticalClass::Instance = &tactical;
	Mouse mouse;
	WWMouseClass::Instance = &mouse;
	int window = 0;
	Game::hWnd = &window;
	// The input manager's DoSomething (0x54F720, converted in wave 12b)
	// runs the message pump (0x5D4D50, converted in wave 14b) twice; with
	// the window above each run peeks once (Peek_Message 0x53E770, converted in wave 15a: its
	// PeekMessageA through tests/w15a_peek.h, answered: no
	// message): `told` counts the pumps (a removing read would count 100).
	int told = 0;
	W15aPeek::Queue input([&told](Platform::Message *, void *, unsigned, unsigned, unsigned remove) {
		told += remove == 0 ? 1 : 100;
		return 0;
	});
	static InputManagerClass manager;
	InputManagerClass::Instance = &manager;
	auto house = std::make_unique<HouseClass>();
	auto const fresh = [&]() {
		house->IsWinner = false;
		house->IsLoser = false;
		house->IsGameOver = false;
		house->IsHumanPlayer = false;
		house->IsInPlayerControl = false;
		house->BorrowedTime = CDTimerClass{};
		tactical.ScreenText[0] = 0;
		tactical.EndGameGraphicsFrame = -7;
		tactical.Redrawing = false;
		scenario.UserInputLocked = false;
		told = 0;
	};
	rules.SavourDelay = 0.11; // x 900 = 99.0 exactly? 0.11 is just above: 99
	Unsorted::CurrentFrame = 1003;
	HouseClass::CurrentPlayer = nullptr;
	HouseClass::Observer = nullptr;

	// The campaign, a house the player does not control: the flag and the
	// timer, nothing shown.
	SessionClass::Instance.GameMode = 0;
	fresh();
	Check("win: answers IsWinner", house->Win(false) && house->IsWinner);
	Check("win: the grace period: SavourDelay minutes, in the campaign as it is", house->BorrowedTime.StartTime == 1003
		&& house->BorrowedTime.TimeLeft == 99);
	Check("win: a computer house in the campaign: nothing shown, no redraw", tactical.EndGameGraphicsFrame == -7
		&& !tactical.Redrawing && told == 0);
	// Already won: nothing again.
	house->BorrowedTime.TimeLeft = 5;
	Check("win: already won", house->Win(false) && house->BorrowedTime.TimeLeft == 5);
	// A house that lost, or whose game is over, does not win.
	fresh();
	house->IsLoser = true;
	Check("win: not a house that lost", !house->Win(false) && !house->IsWinner && house->BorrowedTime.StartTime == -1);
	fresh();
	house->IsGameOver = true;
	Check("win: not when its game is over", !house->Win(false) && !house->IsWinner);
	// At once: no timer.
	fresh();
	Check("win: at once leaves the timer alone", house->Win(true) && house->BorrowedTime.StartTime == -1);

	// The campaign, the player's house (either flag): the input is
	// locked, the text shown in frame 0, the sidebar redrawn.
	for (int which = 0; which < 2; ++which) {
		fresh();
		house->IsHumanPlayer = which == 0;
		house->IsInPlayerControl = which == 1;
		house->Win(false);
		Check("win: the campaign: the input locked", scenario.UserInputLocked && told == 2);
		Check("win: the campaign: TXT_SCENARIO_WON in frame 0", Shows(tactical, "TXT_SCENARIO_WON", 0));
		Check("win: the campaign: the sidebar redrawn", tactical.Redrawing);
	}

	// A multiplayer game: only for the player's own house; the timer is
	// stretched to end on a multiple of 10 frames: 1003 + 9 + 99 = 1111,
	// down to 1110, less 1003 is 107.
	SessionClass::Instance.GameMode = 3;
	fresh();
	house->IsHumanPlayer = true;
	Game::Network::MaxAhead = 20;
	house->Win(false);
	Check("win: multiplayer: the timer ends on a multiple of ten", house->BorrowedTime.StartTime == 1003
		&& house->BorrowedTime.TimeLeft == 107);
	Check("win: multiplayer: another house: nothing shown, the input left alone", tactical.EndGameGraphicsFrame == -7
		&& !scenario.UserInputLocked && !tactical.Redrawing);
	// A delay not above MaxAhead: MaxAhead instead: 1003 + 9 + 200 = 1212
	// -> 1210 - 1003 = 207.
	fresh();
	Game::Network::MaxAhead = 200;
	house->Win(false);
	Check("win: multiplayer: at least MaxAhead", house->BorrowedTime.TimeLeft == 207);
	// A skirmish (5) keeps the plain delay.
	SessionClass::Instance.GameMode = 5;
	fresh();
	house->Win(false);
	Check("win: a skirmish keeps the plain delay", house->BorrowedTime.TimeLeft == 99);
	// The player's own house: TXT_VICTORIOUS in frame 2, the input not
	// locked.
	fresh();
	HouseClass::CurrentPlayer = house.get();
	house->Win(false);
	Check("win: multiplayer, the player: TXT_VICTORIOUS in frame 2", Shows(tactical, "TXT_VICTORIOUS", 2)
		&& !scenario.UserInputLocked && tactical.Redrawing);
	HouseClass::CurrentPlayer = nullptr;

	// Lose: IsWinner is cleared whatever happens next.
	SessionClass::Instance.GameMode = 0;
	fresh();
	house->IsWinner = true;
	house->IsGameOver = true;
	Check("lose: the game is over: only IsWinner goes", !house->Lose(false) && !house->IsWinner && !house->IsLoser);
	fresh();
	house->IsLoser = true;
	Check("lose: already lost", house->Lose(false) && house->BorrowedTime.StartTime == -1);
	fresh();
	Check("lose: answers IsLoser; the timer as for Win", house->Lose(false) && house->IsLoser
		&& house->BorrowedTime.StartTime == 1003 && house->BorrowedTime.TimeLeft == 99 && tactical.EndGameGraphicsFrame == -7);
	fresh();
	Check("lose: at once", house->Lose(true) && house->BorrowedTime.StartTime == -1);
	fresh();
	house->IsInPlayerControl = true;
	house->Lose(false);
	Check("lose: the campaign: the input locked, TXT_SCENARIO_LOST in frame 1", scenario.UserInputLocked && told == 2
		&& Shows(tactical, "TXT_SCENARIO_LOST", 1) && tactical.Redrawing);
	SessionClass::Instance.GameMode = 4;
	fresh();
	house->Lose(false);
	Check("lose: multiplayer, another house: nothing shown", tactical.EndGameGraphicsFrame == -7 && !tactical.Redrawing
		&& house->BorrowedTime.TimeLeft == 207);
	fresh();
	HouseClass::CurrentPlayer = house.get();
	house->Lose(false);
	Check("lose: multiplayer, the player: TXT_LOST in frame 3", Shows(tactical, "TXT_LOST", 3) && !scenario.UserInputLocked
		&& tactical.Redrawing);
	// The observer is shown the same (only the announcer keeps quiet).
	fresh();
	HouseClass::Observer = house.get();
	house->Lose(false);
	Check("lose: the observer is shown the text too", Shows(tactical, "TXT_LOST", 3) && tactical.Redrawing);
	HouseClass::Observer = nullptr;
	HouseClass::CurrentPlayer = nullptr;

	// ForceEnd: a house that neither won nor lost wins, with the timer; a
	// timer that never ran is stamped.
	SessionClass::Instance.GameMode = 0;
	fresh();
	house->ForceEnd();
	Check("force end: the house wins with the timer", house->IsWinner && house->BorrowedTime.StartTime == 1003
		&& house->BorrowedTime.TimeLeft == 99);
	fresh();
	house->IsLoser = true;
	house->ForceEnd();
	Check("force end: a loser stays one; the timer is stamped", !house->IsWinner && house->IsLoser
		&& house->BorrowedTime.StartTime == 1003 && house->BorrowedTime.TimeLeft == 0);
	fresh();
	house->IsWinner = true;
	house->BorrowedTime.StartTime = 5;
	house->BorrowedTime.TimeLeft = 6;
	house->ForceEnd();
	Check("force end: a timer that runs is left alone", house->BorrowedTime.StartTime == 5 && house->BorrowedTime.TimeLeft == 6);
	// A game that is over for the house: Win does nothing, and ForceEnd
	// returns after it (0x4FCDDB), the timer left as it was (wave 33,
	// tools/oracle/match: this once stamped it).
	fresh();
	house->IsGameOver = true;
	int const before = house->BorrowedTime.StartTime;
	house->ForceEnd();
	Check("force end: the game over: no winner, the timer untouched", !house->IsWinner && before != 1003
		&& house->BorrowedTime.StartTime == before);

	Game::Network::MaxAhead = 0;
	InputManagerClass::Instance = nullptr;
	WWMouseClass::Instance = nullptr;
	TacticalClass::Instance = nullptr;
	Game::hWnd = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
