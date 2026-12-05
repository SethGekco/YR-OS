// The in-game diplomacy dialog's procedure DiplomacyDialog::Procedure
// (w26c18, ui/specialdialog), called directly on the stage of
// tests/w23d_stage.h (GetDlgItem answers 0x10000 + id, GetDlgCtrlID gives
// the id back; SendMessageA, ShowWindow, EnableWindow and InvalidateRect
// logged). Expected values by hand from the disassembly.
//
// The houses: HouseClass::Array is {computer, human, me-not, plain, null}
// at indices 0 to 4 (count 5); the player's house (CurrentPlayer) is a
// house outside the list with ArrayIndex 2, so row 2 shows house 0 and
// RadarClass::Refresh_Diplomacy_Dialog (pinned in w18u) finds no house of
// the player's and every type MultiplayPassive: it draws nothing here.
// VERIFIES 0x657DA0
#include "w23d_stage.h"

#include "event/eventclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/dialogcontrol.h"
#include "platform/wintimer.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "ui/specialdialog.h"

#include <cstdio>
#include <vector>

namespace {

int Failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++Failures;
	}
}

using W23dStage::Item;

void * Dialog()
{
	return &W23dStage::Windows[0];
}

struct Mode : MPGameModeClass
{
	void vt_entry_94() override {}
};

int TheAnswer = 0;

void Fresh()
{
	W23dStage::Install();
	TheAnswer = 0;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&TheAnswer);
	EventClass::OutList.Count = 0;
	EventClass::OutList.Head = 0;
	EventClass::OutList.Tail = 0;
}

std::intptr_t Send(unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return DiplomacyDialog::Procedure(Dialog(), message, wParam, lParam);
}

std::intptr_t Command(int id, int code)
{
	return Send(0x111, static_cast<std::uintptr_t>(id & 0xFFFF) | (static_cast<std::uintptr_t>(code) << 16),
		reinterpret_cast<std::intptr_t>(Item(id)));
}

struct Want
{
	char Kind;
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;
};

bool Logged(std::vector<Want> const & wanted)
{
	std::vector<W23dStage::Call> const & log = W23dStage::Log;
	bool same = log.size() == wanted.size();
	for (std::size_t i = 0; same && i < log.size(); ++i) {
		W23dStage::Call const & call = log[i];
		Want const & want = wanted[i];
		same = call.Kind == want.Kind && call.Window == want.Window && call.Message == want.Message
			&& call.WParam == want.WParam && call.LParam == want.LParam;
	}
	if (!same) {
		std::printf("  logged %zu calls, wanted %zu\n", log.size(), wanted.size());
		for (std::size_t i = 0; i < log.size() || i < wanted.size(); ++i) {
			if (i < log.size()) {
				W23dStage::Call const & call = log[i];
				std::printf("    got  %c %lx %x %lx %lx\n", call.Kind, static_cast<unsigned long>(reinterpret_cast<std::uintptr_t>(call.Window)),
					call.Message, static_cast<unsigned long>(call.WParam), static_cast<unsigned long>(call.LParam));
			}
			if (i < wanted.size()) {
				Want const & want = wanted[i];
				std::printf("    want %c %lx %x %lx %lx\n", want.Kind, static_cast<unsigned long>(reinterpret_cast<std::uintptr_t>(want.Window)),
					want.Message, static_cast<unsigned long>(want.WParam), static_cast<unsigned long>(want.LParam));
			}
		}
	}
	return same;
}

struct Scene
{
	Scene()
	{
		country.Multiplay = true;
		country.MultiplayPassive = true; // Refresh_Diplomacy_Dialog skips them
		plain.Multiplay = false;
		plain.MultiplayPassive = true;
		HouseClass * const all[4] = {&computer, &human, &other, &flat};
		for (int i = 0; i < 4; ++i) {
			all[i]->ArrayIndex = i;
			all[i]->Type = &country;
			items[i] = all[i];
		}
		items[4] = nullptr;
		flat.Type = &plain;
		human.IsHumanPlayer = true;
		me.ArrayIndex = 2;
		me.Type = &country;
		me.IsHumanPlayer = true;
		// The player allied with the human; the human with the player
		// (bit 2); the computer with nobody.
		me.Allies = 1u << 1;
		human.Allies = 1u << 2;
		mode.UIName = u"Battle";
	}

	void Install()
	{
		HouseClass::ArrayItems = items;
		HouseClass::ArrayCount = 5;
		HouseClass::CurrentPlayer = &me;
		HouseClass::Observer = nullptr;
		SessionClass & session = SessionClass::Instance;
		session.GameMode = 3;
		session.MPGameMode = &mode;
		session.MultiplayerObserver = 0;
		session.unknown_0C = 0;
		session.LANTaunts = true;
		session.WOLTaunts = false;
		for (bool & on : session.ChatRecipients) {
			on = false;
		}
		session.ChatRecipients[1] = true;
		RulesClass::Instance->AlliesAllowed = true;
		RulesClass::Instance->AllyChangeAllowed = true;
	}

	HouseTypeClass & country = *new HouseTypeClass; // kept: types live on
	HouseTypeClass & plain = *new HouseTypeClass;
	HouseClass & computer = *new HouseClass;
	HouseClass & human = *new HouseClass;
	HouseClass & other = *new HouseClass;
	HouseClass & flat = *new HouseClass;
	HouseClass & me = *new HouseClass;
	HouseClass * items[5] = {};
	Mode mode;
};

Scene * scene = nullptr;

// The calls of a hidden row: flag, name, both boxes, kills disabled and
// hidden.
void HiddenRow(std::vector<Want> & out, int row)
{
	int const flags[8] = {0x6DA, 0x6DB, 0x6DC, 0x6DD, 0x6DE, 0x6DF, 0x6E0, 0x6E1};
	int const names[8] = {0x411, 0x412, 0x413, 0x414, 0x415, 0x416, 0x417, 0x418};
	int const kills[8] = {0x419, 0x41A, 0x41B, 0x41C, 0x41D, 0x41E, 0x41F, 0x420};
	int const allies[8] = {-1, 0x6CF, 0x6D0, 0x6D1, 0x6D2, 0x6D3, 0x6D4, 0x6D5};
	int const chats[8] = {-1, 0x6D6, 0x6D7, 0x6D8, 0x6D9, 0x6E2, 0x6E3, 0x6E4};
	for (int id : {flags[row], names[row], allies[row], chats[row], kills[row]}) {
		out.push_back(Want{'E', Item(id), 0, 0, 0});
		out.push_back(Want{'W', Item(id), 0, 0, 0});
	}
}

// The calls of the start: StandardWndProc's 0x4A9 to the dialog, every
// row's texts emptied (the empty string's address read from the log).
std::vector<Want> Start(std::intptr_t empty)
{
	std::vector<Want> out;
	out.push_back(Want{'S', Dialog(), 0x4A9, reinterpret_cast<std::uintptr_t>(Dialog()), 1});
	int const names[8] = {0x411, 0x412, 0x413, 0x414, 0x415, 0x416, 0x417, 0x418};
	int const kills[8] = {0x419, 0x41A, 0x41B, 0x41C, 0x41D, 0x41E, 0x41F, 0x420};
	for (int row = 0; row < 8; ++row) {
		out.push_back(Want{'S', Item(names[row]), 0x4B2, 0, empty});
		out.push_back(Want{'S', Item(kills[row]), 0x4B2, 0, empty});
	}
	return out;
}

// The empty string the start sent (the second call's lParam), checked to
// be empty.
std::intptr_t EmptyFromLog()
{
	if (W23dStage::Log.size() < 2) {
		return 0;
	}
	std::intptr_t const text = W23dStage::Log[1].LParam;
	return text != 0 && *reinterpret_cast<char16_t const *>(text) == 0 ? text : 0;
}

void TestPrepare()
{
	Scene & s = *scene;
	Fresh();
	s.Install();
	int const sets = Platform::Timer_Sets;
	Check("prepare: 0", Send(0x497, 0, 0) == 0);
	std::intptr_t const empty = EmptyFromLog();
	Check("prepare: the texts emptied with the empty string", empty != 0);
	std::vector<Want> want = Start(empty);
	// Row 1: the human: alliance box marked, checked (allied), 4E6 1;
	// the chat box checked from ChatRecipients[1].
	want.push_back(Want{'S', Item(0x6CF), 0x4E5, 0, 1});
	want.push_back(Want{'S', Item(0x6CF), 0xF1, 1, 0});
	want.push_back(Want{'S', Item(0x6CF), 0x4E6, 0, 1});
	want.push_back(Want{'S', Item(0x6D6), 0xF1, 1, 0});
	// Row 2: the player's number: house 0, the computer: not allied,
	// the box disabled, the chat box hidden.
	want.push_back(Want{'S', Item(0x6D0), 0x4E5, 0, 1});
	want.push_back(Want{'S', Item(0x6D0), 0xF1, 0, 0});
	want.push_back(Want{'S', Item(0x6D0), 0x4E6, 0, 0});
	want.push_back(Want{'E', Item(0x6D0), 0, 0, 0});
	want.push_back(Want{'W', Item(0x6D7), 0, 0, 0});
	// Rows 3 (not Multiplay), 4 (null), 5 to 7 (past the count): hidden.
	for (int row = 3; row < 8; ++row) {
		HiddenRow(want, row);
	}
	// The taunts box shown with LANTaunts; the mode's name; the map's
	// description.
	want.push_back(Want{'W', Item(0x730), 0, 5, 0});
	want.push_back(Want{'S', Item(0x730), 0xF1, 1, 0});
	want.push_back(Want{'S', Item(0x426), 0x4B2, 0, reinterpret_cast<std::intptr_t>(s.mode.UIName.PeekBuffer())});
	want.push_back(Want{'S', Item(0x71B), 0x4B2, 0, reinterpret_cast<std::intptr_t>(SessionClass::Instance.Config.MapDescription)});
	Check("prepare: the rows, the taunts, the names", Logged(want));
	Check("prepare: timer 0 at 250", Platform::Timer_Sets == sets + 1 && Platform::Timer_Window == Dialog()
		&& Platform::Timer_ID == 0 && Platform::Timer_Delay == 250);
}

void TestPrepareVariants()
{
	Scene & s = *scene;
	// The player the Observer: no alliance box anywhere (hidden), 0x597
	// hidden; an observer session: the chat boxes checked and disabled;
	// an internet game: WOLTaunts.
	Fresh();
	s.Install();
	HouseClass::Observer = &s.me;
	SessionClass::Instance.MultiplayerObserver = 1;
	SessionClass::Instance.GameMode = 4;
	SessionClass::Instance.WOLTaunts = true;
	SessionClass::Instance.LANTaunts = false;
	Send(0x497, 0, 0);
	std::intptr_t const empty = EmptyFromLog();
	std::vector<Want> want = Start(empty);
	want.push_back(Want{'W', Item(0x6CF), 0, 0, 0});
	want.push_back(Want{'S', Item(0x6D6), 0xF1, 1, 0});
	want.push_back(Want{'E', Item(0x6D6), 0, 0, 0});
	want.push_back(Want{'W', Item(0x6D0), 0, 0, 0});
	want.push_back(Want{'W', Item(0x6D7), 0, 0, 0});
	for (int row = 3; row < 8; ++row) {
		HiddenRow(want, row);
	}
	want.push_back(Want{'W', Item(0x597), 0, 0, 0});
	want.push_back(Want{'W', Item(0x730), 0, 5, 0});
	want.push_back(Want{'S', Item(0x730), 0xF1, 1, 0});
	want.push_back(Want{'S', Item(0x426), 0x4B2, 0, reinterpret_cast<std::intptr_t>(s.mode.UIName.PeekBuffer())});
	want.push_back(Want{'S', Item(0x71B), 0x4B2, 0, reinterpret_cast<std::intptr_t>(SessionClass::Instance.Config.MapDescription)});
	Check("prepare, observer: no alliances, chats fixed, WOL taunts", Logged(want));

	// No alliances allowed by the rules, and the session's unknown_0C 2:
	// each alone hides the alliance boxes. An observer session with
	// alliances: the human's box disabled too. A skirmish (mode 0): the
	// taunts box hidden, no mode name. No human: 0x425 hidden.
	Fresh();
	s.Install();
	RulesClass::Instance->AlliesAllowed = false;
	s.human.IsHumanPlayer = false;
	SessionClass::Instance.GameMode = 5;
	Send(0x497, 0, 0);
	want = Start(EmptyFromLog());
	want.push_back(Want{'W', Item(0x6CF), 0, 0, 0});
	want.push_back(Want{'W', Item(0x6D6), 0, 0, 0});
	want.push_back(Want{'W', Item(0x6D0), 0, 0, 0});
	want.push_back(Want{'W', Item(0x6D7), 0, 0, 0});
	for (int row = 3; row < 8; ++row) {
		HiddenRow(want, row);
	}
	want.push_back(Want{'W', Item(0x597), 0, 0, 0});
	want.push_back(Want{'W', Item(0x425), 0, 0, 0});
	want.push_back(Want{'W', Item(0x730), 0, 0, 0});
	want.push_back(Want{'S', Item(0x71B), 0x4B2, 0, reinterpret_cast<std::intptr_t>(SessionClass::Instance.Config.MapDescription)});
	Check("prepare, no alliances, no human, mode 5", Logged(want));
	s.human.IsHumanPlayer = true;

	Fresh();
	s.Install();
	SessionClass::Instance.unknown_0C = 2;
	Send(0x497, 0, 0);
	bool hidden = false;
	for (W23dStage::Call const & call : W23dStage::Log) {
		hidden = hidden || (call.Kind == 'W' && call.Window == Item(0x6CF) && call.WParam == 0);
	}
	Check("prepare, unknown_0C 2: the alliance box hidden", hidden);

	Fresh();
	s.Install();
	SessionClass::Instance.MultiplayerObserver = 1;
	Send(0x497, 0, 0);
	std::vector<W23dStage::Call> const shown = W23dStage::Calls('E');
	Check("prepare, observer with alliances: the human's box disabled, then the chat box",
		shown.size() >= 3 && shown[0].Window == Item(0x6CF) && shown[1].Window == Item(0x6D6)
			&& shown[2].Window == Item(0x6D0));
}

void TestTimer()
{
	Scene & s = *scene;
	Fresh();
	s.Install();
	Check("timer: 0", Send(0x113, 7, 0) == 0);
	Check("timer: the dialog redrawn with erasing", Logged({Want{'I', Dialog(), 0, 1, 0}}));
}

void TestCommands()
{
	Scene & s = *scene;
	// Done: 0x423 with notification 0.
	Fresh();
	s.Install();
	int const kills = Platform::Timer_Kills;
	Check("done, notification 1: 0", Command(0x423, 1) == 0);
	Check("done, notification 1: nothing", TheAnswer == 0 && Platform::Timer_Kills == kills);
	Check("done: 0", Command(0x423, 0) == 0);
	Check("done: the timer killed and 0x423 stored", TheAnswer == 0x423 && Platform::Timer_Kills == kills + 1);

	// An alliance box: row 1, notification 0: checked, house 1 asked.
	Fresh();
	s.Install();
	Check("ally row 1: 0", Command(0x6CF, 0) == 0);
	Check("ally row 1: checked", Logged({Want{'S', Item(0x6CF), 0xF1, 1, 0}}));
	Check("ally row 1: an Ally event for house 1", EventClass::OutList.Count == 1
		&& EventClass::OutList[0].Type == EventType::Ally && EventClass::OutList[0].HouseIndex == 2
		&& EventClass::OutList[0].Ally.HouseID == 1);
	// Row 2 (the player's number), notification 1: cleared, house 0.
	Fresh();
	s.Install();
	Command(0x6D0, 1);
	Check("ally row 2: cleared, house 0", Logged({Want{'S', Item(0x6D0), 0xF1, 0, 0}})
		&& EventClass::OutList.Count == 1 && EventClass::OutList[0].Ally.HouseID == 0);
	// Row 0's -1 is among the ids (a control whose id reads -1): house 0.
	Fresh();
	s.Install();
	Platform::DialogControlIdHandler = [](void *) { return -1; };
	Command(-1, 0);
	W23dStage::Install();
	Check("ally row 0 (-1): house 0", EventClass::OutList.Count == 1 && EventClass::OutList[0].Ally.HouseID == 0);
	// Another notification: nothing.
	Fresh();
	s.Install();
	Check("ally, notification 2: 0", Command(0x6D1, 2) == 0);
	Check("ally, notification 2: nothing", W23dStage::Log.empty() && EventClass::OutList.Count == 0);

	// A chat box: row 3, notification 1 on, 0 off; row 2 is house 0.
	Fresh();
	s.Install();
	Check("chat: 0", Command(0x6D8, 1) == 0);
	Check("chat row 3 on", SessionClass::Instance.ChatRecipients[3]);
	Command(0x6D8, 0);
	Check("chat row 3 off", !SessionClass::Instance.ChatRecipients[3]);
	Command(0x6D7, 1);
	Check("chat row 2: house 0 on", SessionClass::Instance.ChatRecipients[0] && !SessionClass::Instance.ChatRecipients[2]);
	Command(0x6D9, 2);
	Check("chat, notification 2: nothing", !SessionClass::Instance.ChatRecipients[4]);
	Check("chat: nothing sent", W23dStage::Log.empty());

	// The taunts box.
	Fresh();
	s.Install();
	SessionClass::Instance.LANTaunts = false;
	Command(0x730, 1);
	Check("taunts LAN: on", SessionClass::Instance.LANTaunts && !SessionClass::Instance.WOLTaunts);
	Command(0x730, 0);
	Check("taunts LAN: off", !SessionClass::Instance.LANTaunts);
	SessionClass::Instance.GameMode = 4;
	Command(0x730, 1);
	Check("taunts WOL: on", SessionClass::Instance.WOLTaunts && !SessionClass::Instance.LANTaunts);
	SessionClass::Instance.GameMode = 0;
	Command(0x730, 0);
	Check("taunts, mode 0: nothing", SessionClass::Instance.WOLTaunts);
	SessionClass::Instance.GameMode = 3;
	Command(0x730, 3);
	Check("taunts, notification 3: nothing", !SessionClass::Instance.LANTaunts);

	// Any other control or message: 0, nothing.
	Check("other control: 0", Command(0x500, 0) == 0);
	Check("other message: 0", Send(0x200, 0, 0) == 0 && W23dStage::Log.empty());
	// StandardWndProc's own answer comes back: WM_ERASEBKGND gives 1.
	Check("erase background: StandardWndProc's 1", Send(0x14, 0, 0) == 1);
}

// FIX DiplomacyAnswerNull: no value: nothing stored.
void TestAnswerNull()
{
	if constexpr (Fixes::Enabled) {
		Scene & s = *scene;
		Fresh();
		s.Install();
		W23dStage::Values[0] = 0;
		Check("fix: done without a value: 0", Command(0x423, 0) == 0);
	}
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	scene = new Scene;
	TestPrepare();
	TestPrepareVariants();
	TestTimer();
	TestCommands();
	TestAnswerNull();

	W23dStage::Remove();
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	HouseClass::CurrentPlayer = nullptr;
	HouseClass::Observer = nullptr;
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.MPGameMode = nullptr;
	ScenarioClass::Instance = savedScenario;
	if (Failures != 0) {
		std::printf("%d failure(s)\n", Failures);
		return 1;
	}
	std::printf("w26c18_diplomacy: all passed\n");
	return 0;
}
