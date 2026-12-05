// The in-game dialogs (wave 23a, dialog pass): Game::ShowSpecialDialog and
// the dialogs it runs that this pass converted (the options dialog's run,
// the briefing restated, the sound controls', diplomacy's and chat's runs,
// the keyboard dialog's run), on the stage of tests/w23d_stage.h. Each
// dialog is answered from the message pump of the wait round (UI::Updated):
// its answer stored through its value, or a button pressed through its
// procedure where that is converted (the message box's, the restate
// dialog's, the leave dialog's). The diplomacy, chat, keyboard and
// options procedures are calls the stage never makes (the sound one is
// pinned by tests/w26c14_soundcontrols_test.cpp). The world of
// tests/w14u_pausegame_test.cpp carries the pause and the resume (the
// announcer's pause count shows Audio::Pause and Resume), that of
// tests/w18a_messagebox_test.cpp the message box's frame. The string table
// is loaded without labels ("MISSING:'label'"). The test runs in its own
// w23d_specialdialog.d (it writes MISSIONMD.INI there). Expected values by
// hand from the disassembly.
// VERIFIES 0x48C8B0
// VERIFIES 0x4F10E0
// VERIFIES 0x65F520
// VERIFIES 0x65F710
// VERIFIES 0x6B6230
// VERIFIES 0x6586D0
// VERIFIES 0x77D840
// VERIFIES 0x5FBEF0
// VERIFIES 0x77D820
#include "w24u_b_standins.h"
#include "w23d_stage.h"

#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "audio/vocclass.h"
#include "audio/volumestruct.h"
#include "audio/voxclass.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "event/eventclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "super/chronoscreeneffect.h"
#include "tactical/tacticalclass.h"
#include "text/stringtable.h"
#include "ui/abortdialog.h"
#include "ui/gamecontrolsdialog.h"
#include "ui/gameoptionsdialog.h"
#include "ui/ownerdraw.h"
#include "ui/specialdialog.h"
#include "ui/tooltipmanager.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <map>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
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

std::vector<std::string> MouseLog;

// The cursor's count as WWMouseClass keeps it (hidden below 0), the calls
// logged; the capture notes the count.
struct Mouse : WWMouseClass
{
	int Count = 0;
	int CountAtCapture = 99;
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override
	{
		--Count;
		MouseLog.push_back("hide");
	}
	void ShowCursor() override
	{
		++Count;
		MouseLog.push_back("show");
	}
	void ReleaseMouse() override { MouseLog.push_back("release"); }
	void CaptureMouse() override
	{
		CountAtCapture = Count;
		MouseLog.push_back("capture");
	}
	bool IsCaptured() const override { return false; }
	int GetRefCount() const override { return Count; }
	void func_3C(Surface *, bool) override {}
	void func_40(Surface *, bool) override {}
};

Mouse * mouse = nullptr;

// The hidden surface of the message box's frame.
struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

// The answers by template: stored through the dialog's value, or the
// button pressed for the message box (0x120) and the leave dialog (0xB6).
// The restate dialog (0x10C) presses 0x423, chat (0xCF) is ended. Before
// answering, OnDialog (when set) sees the template.
std::map<unsigned, int> Answers;
std::function<void(unsigned)> OnDialog;
std::vector<unsigned> Answered;

// The input manager lent by w24u_b_standins.h (the executable always has
// one: FIX UIFocusNoInputManager) pumps twice whenever a dialog is brought
// to the front and twice in EndDialog. So a dialog (its count in Opened)
// is answered from its third pump on, and once only: again only when the
// word its answer went to was cleared since (a runner that zeroes the
// word after bringing the dialog to the front), never from its own
// EndDialog or from inside its answer.
std::size_t PumpedDialog = 0;
int DialogPumps = 0;
std::size_t AnsweredDialog = 0;
int * AnsweredWord = nullptr;
int AnsweredValue = 0;

void Pump(int)
{
	using namespace W23dStage;
	if (Opened.empty() || UI::TopDialog != Top()) {
		return;
	}
	if (Opened.size() != PumpedDialog) {
		PumpedDialog = Opened.size();
		DialogPumps = 0;
	}
	if (++DialogPumps <= 2) {
		return;
	}
	if (Opened.size() == AnsweredDialog) {
		int * const word = Answer_Of();
		if (word == nullptr || word != AnsweredWord || *word == AnsweredValue) {
			return;
		}
	}
	AnsweredDialog = Opened.size();
	AnsweredWord = nullptr;
	unsigned const id = Opened.back().Template;
	Answered.push_back(id);
	if (OnDialog) {
		OnDialog(id);
	}
	int const answer = Answers.count(id) != 0 ? Answers[id] : 1;
	switch (id) {
	case 0x10C:
		Press(0x423);
		break;
	case 0x120:
	case 0xB6:
		Press(answer);
		break;
	case 0xCF:
		UI::EndDialog(Top());
		break;
	default:
		if (int * const value = Answer_Of()) {
			*value = answer;
		}
		break;
	}
	// The word as the answer left it (a button's procedure writes it too;
	// an ended dialog's is not looked at).
	int * const word = id != 0xCF ? Answer_Of() : nullptr;
	if (word != nullptr) {
		AnsweredWord = word;
		AnsweredValue = *word;
	}
}

std::vector<unsigned> Templates()
{
	std::vector<unsigned> found;
	for (W23dStage::Made const & made : W23dStage::Opened) {
		found.push_back(made.Template);
	}
	return found;
}

HouseClass * player = nullptr;

// A fresh round: the stage installed, nothing queued, the house alive, a
// campaign outside a game.
void Fresh()
{
	W23dStage::Install(&Pump);
	PumpedDialog = 0;
	DialogPumps = 0;
	AnsweredDialog = 0;
	AnsweredWord = nullptr;
	Answers.clear();
	OnDialog = nullptr;
	Answered.clear();
	MouseLog.clear();
	mouse->Count = 0;
	mouse->CountAtCapture = 99;
	EventClass::OutList.Count = 0;
	EventClass::OutList.Head = 0;
	EventClass::OutList.Tail = 0;
	player->Defeated = false;
	player->IsGameOver = false;
	player->IsWinner = false;
	player->IsLoser = false;
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.MultiplayerObserver = 0;
	Game::ObserverMode = 0;
	Game::IsActive = false;
	Game::SpecialDialogsAllowed = true;
	Game::RestartRequested = false;
	GameOptionsClass::Instance.DetailLevel = 0;
	ScenarioClass::Instance->UserInputLocked = false;
	Unsorted::UserInputLocked = false;
	VoxClass::PauseCount = 0;
}

int Pauses()
{
	return VoxClass::PauseCount;
}

bool Seen(char const * what)
{
	for (std::string const & each : MouseLog) {
		if (each == what) {
			return true;
		}
	}
	return false;
}

// The kinds and houses of the events queued, in order.
std::vector<std::pair<EventType, int>> Queued()
{
	std::vector<std::pair<EventType, int>> found;
	for (int i = 0; i < EventClass::OutList.Count; ++i) {
		EventClass const & event = EventClass::OutList[(EventClass::OutList.Head + i) & 127];
		found.emplace_back(event.Type, event.HouseIndex);
	}
	return found;
}

using Events = std::vector<std::pair<EventType, int>>;

void TestNothing()
{
	Fresh();
	Game::SpecialDialog = 0;
	Game::ShowSpecialDialog();
	Check("none: nothing opened, nothing paused", W23dStage::Opened.empty() && MouseLog.empty() && Pauses() == 0);

	// A network game the player has lost: cleared, nothing more.
	Fresh();
	SessionClass::Instance.GameMode = 3;
	player->IsLoser = true;
	Game::SpecialDialog = 1;
	Game::ShowSpecialDialog();
	Check("lost: cleared, nothing opened or paused", Game::SpecialDialog == 0 && W23dStage::Opened.empty()
		&& MouseLog.empty());
	for (int which = 0; which < 2; ++which) {
		Fresh();
		SessionClass::Instance.GameMode = 4;
		(which == 0 ? player->IsWinner : player->IsGameOver) = true;
		Game::SpecialDialog = 1;
		Game::ShowSpecialDialog();
		Check("won or out: cleared, nothing", Game::SpecialDialog == 0 && MouseLog.empty());
	}

	// Surrendered and not yet defeated: cleared, nothing.
	Fresh();
	SessionClass::Instance.GameMode = 3;
	Game::SpecialDialogsAllowed = false;
	Game::SpecialDialog = 1;
	Game::ShowSpecialDialog();
	Check("surrendered: cleared, still not allowed", Game::SpecialDialog == 0 && !Game::SpecialDialogsAllowed
		&& MouseLog.empty());
	W23dStage::Remove();
}

void TestLeave()
{
	// Defeated after the surrender: allowed again; an observer leaves at
	// once. Paused and resumed around it.
	Fresh();
	SessionClass::Instance.GameMode = 3;
	Game::SpecialDialogsAllowed = false;
	player->Defeated = true;
	Game::ObserverMode = 1;
	mouse->Count = -2;
	ScenarioClass::Instance->UserInputLocked = true;
	Game::SpecialDialog = 2;
	Game::ShowSpecialDialog();
	Check("observer: allowed again, cleared", Game::SpecialDialogsAllowed && Game::SpecialDialog == 0);
	Check("observer: the leaving queued", Queued() == Events{{EventType::Exit, 2}});
	Check("observer: paused and resumed", Pauses() == 0 && Seen("release") && Seen("capture"));
	Check("observer: shown to 0, hidden once more for the lock, then captured", mouse->CountAtCapture == -1
		&& MouseLog.back() == "capture");
	std::vector<W23dStage::Call> const updated = W23dStage::Calls('U');
	Check("observer: the game window updated", updated.size() == 1 && updated[0].Window == &W23dStage::GameWindow);
	Check("observer: the input lock is the scenario's", Unsorted::UserInputLocked == false);
	W23dStage::Remove();

	// The surrender box: OK queues the Destruct event and the leaving.
	Fresh();
	Answers[0x120] = 0x5AE;
	Game::SpecialDialog = 2;
	Game::ShowSpecialDialog();
	Check("surrender OK: the box", Templates() == std::vector<unsigned>{0x120});
	Check("surrender OK: Destruct then Exit", Queued() == Events{{EventType::Destruct, 2}, {EventType::Exit, 2}});
	Check("surrender OK: not allowed, cleared", !Game::SpecialDialogsAllowed && Game::SpecialDialog == 0);
	bool text = false;
	for (W23dStage::Call const & call : W23dStage::Calls('S')) {
		if (call.Window == W23dStage::Item(0x5B0) && call.Message == 0x4B2) {
			text = std::u16string(reinterpret_cast<char16_t const *>(call.LParam)) == u"MISSING:'TXT_SURRENDER'";
		}
	}
	Check("surrender OK: TXT_SURRENDER asked", text);
	W23dStage::Remove();

	// Cancel: nothing queued.
	Fresh();
	Answers[0x120] = 2;
	Game::SpecialDialog = 2;
	Game::ShowSpecialDialog();
	Check("surrender cancel: nothing queued, still allowed", Templates() == std::vector<unsigned>{0x120}
		&& EventClass::OutList.Count == 0 && Game::SpecialDialogsAllowed && Game::SpecialDialog == 0);
	W23dStage::Remove();

	// A defeated house is not asked.
	Fresh();
	player->Defeated = true;
	Game::SpecialDialog = 2;
	Game::ShowSpecialDialog();
	Check("surrender defeated: no box", W23dStage::Opened.empty() && EventClass::OutList.Count == 0
		&& Game::SpecialDialog == 0);
	W23dStage::Remove();
}

void TestAbort()
{
	struct Case
	{
		int Button;
		int Leave;
		int Other;
		Events Want;
		bool Allowed;
		bool Restart;
	};
	std::vector<Case> const cases{
		{0x6C9, 2, 5, {{EventType::Exit, 2}}, true, false},
		{0x6C9, 3, 4, {{EventType::Destruct, 2}, {EventType::Exit, 2}}, false, false},
		{0x712, 3, 4, {{EventType::Destruct, 2}}, false, false},
		{0x712, 2, 5, {}, true, true},
		{1, 2, 5, {}, true, false},
	};
	for (Case const & each : cases) {
		Fresh();
		AbortDialog::LeaveAnswer = each.Leave;
		AbortDialog::OtherAnswer = each.Other;
		Answers[0xB6] = each.Button;
		Game::SpecialDialog = 3;
		Game::ShowSpecialDialog();
		Check("abort: the leave dialog", Templates() == std::vector<unsigned>{0xB6} && Game::SpecialDialog == 0);
		Check("abort: the events", Queued() == each.Want);
		Check("abort: allowed", Game::SpecialDialogsAllowed == each.Allowed);
		Check("abort: restart", Game::RestartRequested == each.Restart);
		W23dStage::Remove();
	}
	Game::RestartRequested = false;
}

void TestChains()
{
	using T = std::vector<unsigned>;
	// The keyboard, then the controls (answered 2: not applied), then back
	// to the options.
	Fresh();
	Answers[0xF5] = 2;
	Game::SpecialDialog = 4;
	Game::ShowSpecialDialog();
	Check("chain 4: keyboard, controls, options", Templates() == T{0xA3, 0xF5, 0xB5} && Game::SpecialDialog == 0);
	Check("chain 4: the keyboard's procedure", W23dStage::Opened.size() == 3
		&& W23dStage::Opened[0].Proc == &GameOptionsClass::Keyboard_Dialog_Procedure
		&& W23dStage::Opened[2].Proc == &GameOptionsDialog::Procedure);
	Check("chain 4: paused once, resumed", Pauses() == 0 && Seen("capture"));
	W23dStage::Remove();

	// The sound controls, then the controls, then the options.
	Fresh();
	Answers[0xF5] = 2;
	Game::SpecialDialog = 6;
	Game::ShowSpecialDialog();
	Check("chain 6: sound, controls, options", Templates() == T{0xD6, 0xF5, 0xB5} && Game::SpecialDialog == 0
		&& W23dStage::Opened[0].Proc == &SoundControlsDialog::Procedure);
	W23dStage::Remove();

	// Diplomacy: done.
	Fresh();
	Game::SpecialDialog = 8;
	Game::ShowSpecialDialog();
	Check("chain 8: diplomacy", Templates() == T{0x73} && Game::SpecialDialog == 0
		&& W23dStage::Opened[0].Proc == &DiplomacyDialog::Procedure);
	W23dStage::Remove();

	// Chat: done; the dialog shown.
	Fresh();
	Game::SpecialDialog = 7;
	Game::ShowSpecialDialog();
	Check("chain 7: chat", Templates() == T{0xCF} && Game::SpecialDialog == 0
		&& W23dStage::Opened[0].Proc == &ChatDialog::Procedure);
	W23dStage::Remove();

	// The briefing without MISSIONMD.INI: no dialog, done.
	unlink("MISSIONMD.INI");
	Fresh();
	Game::SpecialDialog = 9;
	Game::ShowSpecialDialog();
	Check("chain 9: no briefing file, nothing", W23dStage::Opened.empty() && Game::SpecialDialog == 0
		&& Pauses() == 0 && Seen("capture"));
	W23dStage::Remove();

	// The options asking for diplomacy (as its button would): the loop goes
	// on to it.
	Fresh();
	OnDialog = [](unsigned id) {
		if (id == 0xB5) {
			Game::SpecialDialog = 8;
		}
	};
	Game::SpecialDialog = 1;
	Game::ShowSpecialDialog();
	Check("chain 1: options then diplomacy", Templates() == T{0xB5, 0x73} && Game::SpecialDialog == 0);
	W23dStage::Remove();

	// The controls set it to 0: the loop ends there.
	Fresh();
	OnDialog = [](unsigned id) {
		if (id == 0xF5) {
			Game::SpecialDialog = 0;
		}
	};
	Answers[0xF5] = 2;
	Game::SpecialDialog = 5;
	Game::ShowSpecialDialog();
	Check("chain 5: the controls end it", Templates() == T{0xF5} && Game::SpecialDialog == 0);
	W23dStage::Remove();

	if constexpr (Fixes::Enabled) {
		// FIX SpecialDialogUnknownValue: the executable loops forever on a
		// value above 9.
		Fresh();
		Game::SpecialDialog = 10;
		Game::ShowSpecialDialog();
		Check("above 9: nothing opened, left, paused and resumed", W23dStage::Opened.empty()
			&& Game::SpecialDialog == 10 && Seen("release") && Seen("capture") && Pauses() == 0);
		Game::SpecialDialog = 0;
		W23dStage::Remove();
	}
}

void TestOptionsRun()
{
	struct Case
	{
		int Mode;
		int Observer;
		unsigned Template;
	};
	for (Case const & each : std::vector<Case>{{0, 0, 0xB5}, {5, 0, 0xB5}, {3, 0, 0xBBA}, {4, 1, 0xBBA},
			 {4, 0, 0xFF}}) {
		Fresh();
		bool const savedInLoop = Game::InMainLoop;
		Game::InMainLoop = true; // a network game's wait is only the pump
		SessionClass::Instance.GameMode = each.Mode;
		SessionClass::Instance.MultiplayerObserver = each.Observer;
		GameOptionsDialog::Run();
		Game::InMainLoop = savedInLoop;
		Check("options: the template by mode", Templates() == std::vector<unsigned>{each.Template}
			&& W23dStage::Destroyed.size() == 1);
		W23dStage::Remove();
	}
	// 0x3EC restates the briefing (no file here: nothing more).
	Fresh();
	Answers[0xB5] = 0x3EC;
	GameOptionsDialog::Run();
	Check("options: 0x3EC, no briefing file", Templates() == std::vector<unsigned>{0xB5});
	W23dStage::Remove();
}

void WriteFile(char const * name, char const * text)
{
	FILE * const file = std::fopen(name, "wb");
	std::fputs(text, file);
	std::fclose(file);
}

void TestRestate()
{
	ScenarioClass & scenario = *ScenarioClass::Instance;
	std::snprintf(scenario.FileName, sizeof scenario.FileName, "%s", "ALL01SMD.MAP");
	WriteFile("MISSIONMD.INI", "[ALL01SMD.MAP]\nBriefing=Brief:ALL01\n[OTHER]\nName=x\n");

	Fresh();
	Game::ScenarioStarted = true;
	bool startedDuring = true;
	bool lockedDuring = false;
	OnDialog = [&](unsigned) {
		startedDuring = Game::ScenarioStarted;
		lockedDuring = Unsorted::UserInputLocked;
		// The dialog prepared: the text to 0x6E7.
		W23dStage::Opened.back().Proc(W23dStage::Top(), 0x497, 0, 0);
	};
	RestateDialog::Run(&scenario);
	Check("restate: the dialog 0x10C with its procedure", Templates() == std::vector<unsigned>{0x10C}
		&& W23dStage::Opened[0].Proc == &RestateDialog::Procedure && W23dStage::Destroyed.size() == 1);
	Check("restate: the briefing's text", RestateDialog::Text != nullptr
		&& std::u16string(RestateDialog::Text) == u"MISSING:'Brief:ALL01'");
	Check("restate: not started and locked meanwhile", !startedDuring && lockedDuring);
	Check("restate: started again, the lock the scenario's", Game::ScenarioStarted && !Unsorted::UserInputLocked);
	bool sent = false;
	for (W23dStage::Call const & call : W23dStage::Calls('S')) {
		sent = sent || (call.Window == W23dStage::Item(0x6E7) && call.Message == 0x4B2
			&& call.LParam == reinterpret_cast<std::intptr_t>(RestateDialog::Text));
	}
	Check("restate: 0x497 sent the text to 0x6E7", sent);
	W23dStage::Remove();

	// A section without the key: "Brief:Error".
	std::snprintf(scenario.FileName, sizeof scenario.FileName, "%s", "OTHER");
	Fresh();
	RestateDialog::Run(&scenario);
	Check("restate: no key, Brief:Error", std::u16string(RestateDialog::Text) == u"MISSING:'Brief:Error'"
		&& Templates() == std::vector<unsigned>{0x10C});
	W23dStage::Remove();

	// No template: no dialog, the lock still the scenario's at the end.
	Fresh();
	scenario.UserInputLocked = true;
	W23dStage::Missing.push_back(0x10C);
	RestateDialog::Run(&scenario);
	Check("restate: no template, nothing opened, locked as the scenario", W23dStage::Opened.empty()
		&& Unsorted::UserInputLocked && Game::ScenarioStarted);
	scenario.UserInputLocked = false;
	W23dStage::Remove();
	unlink("MISSIONMD.INI");
	Game::ScenarioStarted = false;

	// The procedure alone.
	W23dStage::Install();
	int answer = 0;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&answer);
	void * const dialog = &W23dStage::Windows[0];
	RestateDialog::Procedure(dialog, 0x111, 0x423 | (1u << 16), reinterpret_cast<std::intptr_t>(W23dStage::Item(0x423)));
	Check("restate procedure: a notification, nothing", answer == 0);
	RestateDialog::Procedure(dialog, 0x111, 0x424, reinterpret_cast<std::intptr_t>(W23dStage::Item(0x424)));
	Check("restate procedure: another control, nothing", answer == 0);
	Check("restate procedure: 0x423 answers", RestateDialog::Procedure(dialog, 0x111, 0x423,
		reinterpret_cast<std::intptr_t>(W23dStage::Item(0x423))) == 0 && answer == 0x423);
	Check("restate procedure: the standard procedure first", RestateDialog::Procedure(dialog, 0x14, 0, 0) == 1);
	// No value: the default build stores through null (FIX
	// RestateAnswerNull).
	if constexpr (Fixes::Enabled) {
		W23dStage::Values[0] = 0;
		Check("restate procedure: no value, nothing", RestateDialog::Procedure(dialog, 0x111, 0x423,
			reinterpret_cast<std::intptr_t>(W23dStage::Item(0x423))) == 0);
	}
	W23dStage::Remove();
}

void TestSmallRuns()
{
	// The sound controls: 0xD6 outside a game, Prepared cleared.
	Fresh();
	SoundControlsDialog::Prepared = true;
	SoundControlsDialog::Run();
	Check("sound: 0xD6 outside a game, Prepared cleared", Templates() == std::vector<unsigned>{0xD6}
		&& !SoundControlsDialog::Prepared && W23dStage::Destroyed.size() == 1);
	W23dStage::Remove();
	Fresh();
	Game::IsActive = true;
	SoundControlsDialog::Run();
	Check("sound: 0xB8 in a game", Templates() == std::vector<unsigned>{0xB8});
	Game::IsActive = false;
	W23dStage::Remove();
	Fresh();
	W23dStage::Missing.push_back(0xD6);
	SoundControlsDialog::Run();
	Check("sound: no template, nothing", W23dStage::Opened.empty());
	W23dStage::Remove();

	// The keyboard dialog: true, answered at once.
	Fresh();
	Answers[0xA3] = 0;
	Check("keyboard: true", GameOptionsClass::Instance.Run_Keyboard_Dialog());
	Check("keyboard: 0xA3, one round", Templates() == std::vector<unsigned>{0xA3} && Answered.size() == 1);
	W23dStage::Remove();
	Fresh();
	W23dStage::Missing.push_back(0xA3);
	Check("keyboard: no template, still true", GameOptionsClass::Instance.Run_Keyboard_Dialog()
		&& W23dStage::Opened.empty());
	W23dStage::Remove();

	// Diplomacy: locked meanwhile, the scenario's lock after.
	Fresh();
	bool locked = false;
	OnDialog = [&](unsigned) { locked = Unsorted::UserInputLocked; };
	DiplomacyDialog::Run();
	Check("diplomacy: 0x73, locked meanwhile, unlocked after", Templates() == std::vector<unsigned>{0x73} && locked
		&& !Unsorted::UserInputLocked && W23dStage::Destroyed.size() == 1);
	W23dStage::Remove();
	Fresh();
	W23dStage::Missing.push_back(0x73);
	DiplomacyDialog::Run();
	Check("diplomacy: no template, unlocked", W23dStage::Opened.empty() && !Unsorted::UserInputLocked);
	W23dStage::Remove();

	// Chat: shown, run until it leaves the stack.
	Fresh();
	locked = false;
	OnDialog = [&](unsigned) { locked = Unsorted::UserInputLocked; };
	ChatDialog::Run();
	bool shown = false;
	for (W23dStage::Call const & call : W23dStage::Calls('W')) {
		shown = shown || (call.Window == &W23dStage::Windows[0] && call.WParam == 1);
	}
	Check("chat: 0xCF shown, locked meanwhile, unlocked after", Templates() == std::vector<unsigned>{0xCF} && shown
		&& locked && !Unsorted::UserInputLocked);
	W23dStage::Remove();

	// The chat's service: the lobby dialog repainted when open; false.
	W23dStage::Install();
	Check("chat service: no lobby, false", !ChatDialog::Service() && W23dStage::Calls('I').empty());
	void * const lobby = UI::BeginDialog(reinterpret_cast<char const *>(0xC2), &RestateDialog::Procedure, 0);
	Check("chat service: false", !ChatDialog::Service());
	std::vector<W23dStage::Call> const painted = W23dStage::Calls('I');
	Check("chat service: the lobby invalidated with erasing", painted.size() == 1 && painted[0].Window == lobby
		&& painted[0].WParam == 1);
	W23dStage::Remove();
}

} // namespace

int main()
{
	mkdir("w23d_specialdialog.d", 0755);
	if (chdir("w23d_specialdialog.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	mouse = new Mouse;
	WWMouseClass::Instance = mouse;
	BSurface composite(4, 4);
	DSurface::Composite = &composite;
	Target hidden;
	DSurface::Hidden = &hidden;
	TacticalClass::Instance = nullptr;
	ChronoScreenEffect::Status = 1; // Render skips the tactical and tab passes
	RulesClass::Instance = new RulesClass;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	AudioEventTag::List.InitHead();
	VocClass::TrackedList.InitHead();
	Audio::Device = nullptr;
	AudioStream::Instance = nullptr;
	VoxClass::Stream = nullptr;
	static AudioLevelsTag levels{};
	SessionClass::PausedLevels = &levels;
	ToolTipManager::GameInstance = nullptr;
	player = new HouseClass; // kept: the executable's houses live on
	player->ArrayIndex = 2;
	HouseClass::CurrentPlayer = player;
	StringTable::Labels = new CSFLabel[1]; // a loaded table without labels, kept to the end
	StringTable::LabelCount = 0;
	StringTable::ValueCount = 0;
	StringTable::IsLoaded = true;

	TestNothing();
	TestLeave();
	TestAbort();
	TestChains();
	TestOptionsRun();
	TestRestate();
	TestSmallRuns();

	HouseClass::CurrentPlayer = nullptr;
	WWMouseClass::Instance = nullptr;
	DSurface::Hidden = nullptr;
	DSurface::Composite = nullptr;
	if (chdir("..") == 0) {
		rmdir("w23d_specialdialog.d");
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w23d_specialdialog: all passed\n");
	return 0;
}
