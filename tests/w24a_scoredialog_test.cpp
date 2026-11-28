// Wave 24a (foundation): the campaign score dialog's procedure,
// ScoreClass::Dialog_Procedure (0x6C8FF0), and its two helpers
// ScoreClass::Show_Time (0x6C8F10) and ScoreClass::Show_Number (0x6C8FA0).
// None of the three is in the ledger, so this test has no VERIFIES line.
// Expected values by hand from the disassembly of 0x6C8F10-0x6C93E9 (there
// is no pseudocode): the dialog staged by W23dStage (GetDlgItem answers
// 0x10000 + id; SendMessageA and PostMessageA calls recorded with the texts
// they carry), a string table without labels ("MISSING:'label'"), and the
// scenario, the rules and three houses in zeroed storage with only the
// fields the procedure reads set.
//
// Pinned: an answer of UI::StandardWndProc returned as it is (the dialog's
// value not asked); the start message 0x497: StandardWndProc's own 0x4A9,
// the sound handle made in place, the par time of the difficulty and the
// elapsed time (stopped, and running) in sixtieths of a second as
// hours:minutes:seconds, the under-par texts when the elapsed seconds are
// not above the par seconds (also with more ticks within the same second)
// and the over-par ones one second later, 0x4D7 posted to 0x72B with the
// dialog, the kills of the houses in the player's control over their four
// trackers' counted entries; WM_COMMAND from 0x423 (any notification) and
// from another control; WM_DESTROY with and without the handle made; 0x4D8
// with wParam 0 and 1; 0x4EC; a message not handled. The helpers: a time
// in seconds (negative values formatted as they come) and a number.
//
// Not pinned: the theme "SCORE" played (no sound device here) and the
// ticking sound itself (no sound system: PlayGlobal answers no event).
#include "w23d_stage.h"

#include "audio/audiocontroller.h"
#include "audio/audioidxdata.h"
#include "house/houseclass.h"
#include "platform/postmessage.h"
#include "rules/rulesclass.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "score/scoreclass.h"
#include "sidebar/sidebarclass.h"
#include "text/stringtable.h"

#include <cstdint>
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

using W23dStage::Item;

// Every SendMessageA and PostMessageA call in order, with the text of a
// 0x4B2 (read when it is sent: the procedure's buffers are its own).
struct Sent
{
	char Kind; // 'S' sent, 'P' posted
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;
	std::u16string Text;
};

std::vector<Sent> Calls;
int WindowLongAsked = 0;

std::intptr_t On_Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	Sent sent{'S', window, message, wParam, lParam, {}};
	if (message == 0x4B2 && lParam != 0) {
		sent.Text = reinterpret_cast<char16_t const *>(lParam);
	}
	Calls.push_back(sent);
	return 0;
}

int On_Post(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	Calls.push_back(Sent{'P', window, message, wParam, lParam, {}});
	return 1;
}

std::intptr_t On_Window_Long(void * window, int index)
{
	++WindowLongAsked;
	int const at = W23dStage::Index_Of(window);
	return at >= 0 && index == 8 ? W23dStage::Values[at] : 0;
}

bool Text_Sent(std::size_t i, int id, char16_t const * text)
{
	return i < Calls.size() && Calls[i].Kind == 'S' && Calls[i].Window == Item(id) && Calls[i].Message == 0x4B2
		&& Calls[i].WParam == 0 && Calls[i].Text == text;
}

bool Is(std::size_t i, char kind, void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return i < Calls.size() && Calls[i].Kind == kind && Calls[i].Window == window && Calls[i].Message == message
		&& Calls[i].WParam == wParam && Calls[i].LParam == lParam;
}

} // namespace

int main()
{
	W23dStage::Install();
	Platform::SendMessageHandler = &On_Send;
	Platform::PostMessageHandler = &On_Post;
	Platform::WindowLongHandler = &On_Window_Long;
	void * const dialog = &W23dStage::Windows[0];
	int answer = 0;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&answer);
	auto const proc = [&](unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0) {
		Calls.clear();
		WindowLongAsked = 0;
		return ScoreClass::Dialog_Procedure(dialog, message, wParam, lParam);
	};

	// The scenario, the rules and the houses: zeroed storage, the fields
	// read set (their constructors do much more than these tests need).
	alignas(ScenarioClass) static unsigned char scenarioStorage[sizeof(ScenarioClass)];
	ScenarioClass * const scenario = reinterpret_cast<ScenarioClass *>(scenarioStorage);
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = scenario;
	alignas(RulesClass) static unsigned char rulesStorage[sizeof(RulesClass)];
	RulesClass * const rules = reinterpret_cast<RulesClass *>(rulesStorage);
	rules->ScoreAnimSound = 3;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = rules;
	alignas(HouseClass) static unsigned char houseStorage[3][sizeof(HouseClass)];
	HouseClass * houses[3];
	for (int i = 0; i < 3; ++i) {
		houses[i] = reinterpret_cast<HouseClass *>(houseStorage[i]);
	}
	// In control: aircraft 1 + 2 + 3, infantry 4 + 5, vehicles 7, a
	// building entry past the count (not summed).
	houses[0]->IsInPlayerControl = true;
	houses[0]->KilledAircraftTypes.UnitCount = 3;
	houses[0]->KilledAircraftTypes.UnitTotals[0] = 1;
	houses[0]->KilledAircraftTypes.UnitTotals[1] = 2;
	houses[0]->KilledAircraftTypes.UnitTotals[2] = 3;
	houses[0]->KilledInfantryTypes.UnitCount = 2;
	houses[0]->KilledInfantryTypes.UnitTotals[0] = 4;
	houses[0]->KilledInfantryTypes.UnitTotals[1] = 5;
	houses[0]->KilledUnitTypes.UnitCount = 1;
	houses[0]->KilledUnitTypes.UnitTotals[0] = 7;
	houses[0]->KilledBuildingTypes.UnitCount = 0;
	houses[0]->KilledBuildingTypes.UnitTotals[0] = 100;
	// Not in control: not counted.
	houses[1]->IsInPlayerControl = false;
	houses[1]->KilledAircraftTypes.UnitCount = 1;
	houses[1]->KilledAircraftTypes.UnitTotals[0] = 50;
	// In control: buildings 10 + 20.
	houses[2]->IsInPlayerControl = true;
	houses[2]->KilledBuildingTypes.UnitCount = 2;
	houses[2]->KilledBuildingTypes.UnitTotals[0] = 10;
	houses[2]->KilledBuildingTypes.UnitTotals[1] = 20;
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedHouseCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 3;

	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	std::strcpy(scenario->UnderParTitle, "TXT_UNDER_T");
	std::strcpy(scenario->UnderParMessage, "TXT_UNDER_M");
	std::strcpy(scenario->OverParTitle, "TXT_OVER_T");
	std::strcpy(scenario->OverParMessage, "TXT_OVER_M");

	// 12,307 seconds (3:25:07) for medium; other values for the others.
	scenario->ParTimeEasy = 60;
	scenario->ParTimeMedium = 12307 * 60;
	scenario->ParTimeDifficult = 120;
	scenario->Difficulty1 = 1;
	scenario->ElapsedTimer.StartTime = -1;
	scenario->ElapsedTimer.TimeLeft = 12307 * 60 + 59; // more ticks, the same second

	// An answer of StandardWndProc (WM_ERASEBKGND: 1), the value not asked.
	Check("StandardWndProc's answer", proc(0x14) == 1 && WindowLongAsked == 0 && Calls.empty());

	// The start.
	ScoreClass::Sound.AudioIndex = nullptr; // as the executable's zeroed static
	ScoreClass::SoundMade = 0;
	Check("start: 0", proc(0x497) == 0 && WindowLongAsked == 1);
	Check("start: the handle made", ScoreClass::SoundMade == 1
		&& ScoreClass::Sound.AudioIndex == &AudioIDXData::Instance && ScoreClass::Sound.Event == nullptr);
	Check("start: seven calls", Calls.size() == 7);
	Check("start: StandardWndProc's 0x4A9 first", Is(0, 'S', dialog, 0x4A9, reinterpret_cast<std::uintptr_t>(dialog), 1));
	Check("start: the par time", Text_Sent(1, 0x6F1, u"03:25:07"));
	Check("start: the elapsed time", Text_Sent(2, 0x6F2, u"03:25:07"));
	Check("start: under par (the same second)", Text_Sent(3, 0x6F3, u"MISSING:'TXT_UNDER_T'")
		&& Text_Sent(4, 0x6F4, u"MISSING:'TXT_UNDER_M'"));
	Check("start: 0x4D7 posted to 0x72B", Is(5, 'P', Item(0x72B), 0x4D7, 0, reinterpret_cast<std::intptr_t>(dialog)));
	Check("start: the kills", Text_Sent(6, 0x6F6, u"52"));

	// One second more: over par.
	scenario->ElapsedTimer.TimeLeft = 12308 * 60;
	proc(0x497);
	Check("start: over par", Calls.size() == 7 && Text_Sent(2, 0x6F2, u"03:25:08")
		&& Text_Sent(3, 0x6F3, u"MISSING:'TXT_OVER_T'") && Text_Sent(4, 0x6F4, u"MISSING:'TXT_OVER_M'"));

	// Easy and hard; a difficulty past them has no par time (0: over par
	// for any second).
	scenario->Difficulty1 = 0;
	scenario->ElapsedTimer.TimeLeft = 59;
	proc(0x497);
	Check("start: easy", Text_Sent(1, 0x6F1, u"00:00:01") && Text_Sent(2, 0x6F2, u"00:00:00")
		&& Text_Sent(3, 0x6F3, u"MISSING:'TXT_UNDER_T'"));
	scenario->Difficulty1 = 2;
	proc(0x497);
	Check("start: hard", Text_Sent(1, 0x6F1, u"00:00:02"));
	scenario->Difficulty1 = 3;
	scenario->ElapsedTimer.TimeLeft = 60;
	proc(0x497);
	Check("start: no par time", Text_Sent(1, 0x6F1, u"00:00:00") && Text_Sent(3, 0x6F3, u"MISSING:'TXT_OVER_T'"));

	// A running elapsed timer: 120 ticks ago, nothing gathered: 2 seconds
	// (the test takes far less than another second).
	scenario->Difficulty1 = 1;
	scenario->ElapsedTimer.TimeLeft = 0;
	scenario->ElapsedTimer.StartTime = static_cast<int>(SystemTimer::GetTime()) - 120;
	proc(0x497);
	Check("start: a running timer", Text_Sent(2, 0x6F2, u"00:00:02"));
	scenario->ElapsedTimer.StartTime = -1;

	// WM_COMMAND: 0x423 (with a notification in the high word) sets the
	// answer and ends the sound (End forgets the type); another control
	// does nothing.
	auto * const marker = reinterpret_cast<AudioEventClassTag *>(&answer);
	ScoreClass::Sound.EventType = marker;
	Check("0x423: 0", proc(0x111, 0x10423, reinterpret_cast<std::intptr_t>(Item(0x423))) == 0);
	Check("0x423: the answer 1, the sound ended", answer == 1 && ScoreClass::Sound.EventType == nullptr && Calls.empty());
	answer = 0;
	ScoreClass::Sound.EventType = marker;
	proc(0x111, 0x424, reinterpret_cast<std::intptr_t>(Item(0x424)));
	Check("another control: nothing", answer == 0 && ScoreClass::Sound.EventType == marker && Calls.empty());

	// 0x4D8: with wParam 0 the control 0x72B is sent 0x4D5 (0, 0x1D); with
	// another wParam nothing.
	Check("0x4D8: 0", proc(0x4D8, 0, 0) == 0);
	Check("0x4D8 with 0: 0x4D5 to 0x72B", Calls.size() == 1 && Is(0, 'S', Item(0x72B), 0x4D5, 0, 0x1D));
	proc(0x4D8, 1, 0);
	Check("0x4D8 with 1: nothing", Calls.empty());

	// 0x4EC: the sound stopped (the type forgotten), the new event (none
	// without a sound system) taken, 0x4D3 (0, 0) sent to 0x72B.
	ScoreClass::Sound.EventType = marker;
	Check("0x4EC: 0", proc(0x4EC) == 0);
	Check("0x4EC: stopped, 0x4D3 to 0x72B", ScoreClass::Sound.EventType == nullptr && ScoreClass::Sound.Event == nullptr
		&& Calls.size() == 1 && Is(0, 'S', Item(0x72B), 0x4D3, 0, 0));

	// A message not handled.
	Check("WM_TIMER: 0, nothing", proc(0x113, 1, 0) == 0 && Calls.empty() && WindowLongAsked == 1);

	// WM_DESTROY: the handle ended and destroyed (no index), SoundMade
	// cleared; a second time nothing is done to it.
	int const dialogs = Unsorted::WSDialogCount;
	ScoreClass::Sound.EventType = marker;
	Check("destroy: 0", proc(0x2) == 0);
	Check("destroy: the handle gone", ScoreClass::SoundMade == 0 && ScoreClass::Sound.AudioIndex == nullptr
		&& ScoreClass::Sound.EventType == nullptr);
	ScoreClass::Sound.EventType = marker;
	proc(0x2);
	Check("destroy again: the handle left alone", ScoreClass::SoundMade == 0 && ScoreClass::Sound.EventType == marker);
	Unsorted::WSDialogCount = dialogs;
	ScoreClass::Sound.EventType = nullptr;

	// The helpers.
	Calls.clear();
	ScoreClass::Show_Time(dialog, 0x6F9, 12307);
	ScoreClass::Show_Time(dialog, 0x6FA, -61);
	ScoreClass::Show_Number(dialog, 0x6FB, -42);
	Check("Show_Time: seconds", Text_Sent(0, 0x6F9, u"03:25:07"));
	Check("Show_Time: negative seconds as they come", Text_Sent(1, 0x6FA, u"00:-1:-1"));
	Check("Show_Number", Text_Sent(2, 0x6FB, u"-42") && Calls.size() == 3);

	// Teardown.
	delete[] StringTable::Labels;
	StringTable::Labels = nullptr;
	StringTable::IsLoaded = false;
	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedHouseCount;
	RulesClass::Instance = savedRules;
	ScenarioClass::Instance = savedScenario;
	Platform::PostMessageHandler = nullptr;
	W23dStage::Remove();
	if (failures == 0) {
		std::printf("w24a_scoredialog: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
