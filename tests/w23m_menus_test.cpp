// Wave 23b (middle range): the procedures of three of Select_Game's menus
// (game/selectgame.cpp): the single player menu (0x52D640), the extras
// menu (0x52D790) and the movie list (0x52D870), in the ledger since
// wave 25b. The dialogs are staged by W23dStage (a window of
// the stage, its value the test's answer; GetDlgItem answers 0x10000 +
// id); the window is no owner-drawn dialog, so StandardWndProc answers 0
// for WM_PAINT and the procedures go on. The single player menu's start
// runs in the test's own directory (w23m_menus.d), which has no saved
// game, so load is disabled (the enabled case needs a real saved game and
// is not tested). The movie list is filled with a loaded string table
// without labels and only the intro movie. Expected values by hand from
// the disassembly. Also the display mode confirmation's procedure
// (0x561350, game/videomode.cpp).
// VERIFIES 0x52D640
// VERIFIES 0x52D790
// VERIFIES 0x52D870
// VERIFIES 0x561350
#include "w23d_stage.h"

#include "game/gameoptionsclass.h"
#include "game/init.h"
#include "game/videomode.h"
#include "movie/movie.h"
#include "text/stringtable.h"

#include <cstdio>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

void * Window()
{
	return &W23dStage::Windows[0];
}

void * Item(int id)
{
	return W23dStage::Item(id);
}

using Procedure = std::intptr_t (*)(void *, unsigned, std::uintptr_t, std::intptr_t);

std::intptr_t Command(Procedure proc, unsigned id, unsigned code = 0)
{
	return proc(Window(), 0x111, id | (static_cast<std::uintptr_t>(code) << 16),
		reinterpret_cast<std::intptr_t>(Item(static_cast<int>(id))));
}

// The answer each command gives, -7 when it leaves the answer alone.
int Answer_Of(Procedure proc, int & answer, unsigned id, unsigned code = 0)
{
	answer = -7;
	Command(proc, id, code);
	return answer;
}

bool Painted()
{
	std::vector<W23dStage::Call> const sent = W23dStage::Calls('S');
	return sent.size() == 1 && sent[0].Window == Item(0x71A) && sent[0].Message == 0x4F0 && sent[0].WParam == 0
		&& sent[0].LParam == 0;
}

std::vector<unsigned> Messages()
{
	std::vector<unsigned> out;
	for (W23dStage::Call const & call : W23dStage::Calls('S')) {
		out.push_back(call.Message);
	}
	return out;
}

void Test_Single_Player(int & answer)
{
	Procedure const proc = &Game::Single_Player_Menu_Proc;
	Check("single: back", Answer_Of(proc, answer, 0x686) == 0x12);
	Check("single: skirmish", Answer_Of(proc, answer, 0x579) == 0xB);
	Check("single: a new campaign", Answer_Of(proc, answer, 0x688) == 8);
	Check("single: load", Answer_Of(proc, answer, 0x689) == 9);
	Check("single: 0x68A", Answer_Of(proc, answer, 0x68A) == 0xA);
	Check("single: any notification", Answer_Of(proc, answer, 0x688, 5) == 8);
	Check("single: other buttons nothing", Answer_Of(proc, answer, 0x687) == -7 && Answer_Of(proc, answer, 0x68B) == -7
		&& Answer_Of(proc, answer, 0x578) == -7);
	Check("single: a command answers 0", Command(proc, 0x686) == 0);

	W23dStage::Log.clear();
	Check("single: paint 0", proc(Window(), 0xF, 0, 0) == 0);
	Check("single: paint, the title picture told", Painted());

	W23dStage::Log.clear();
	Check("single: start 0", proc(Window(), 0x497, 0, 0) == 0);
	std::vector<W23dStage::Call> const enables = W23dStage::Calls('E');
	Check("single: start, no saved game: load off", enables.size() == 1 && enables[0].Window == Item(0x689)
		&& enables[0].WParam == 0);

	W23dStage::Log.clear();
	answer = -7;
	proc(Window(), 0x200, 0x686, 0);
	Check("single: another message nothing", W23dStage::Log.empty() && answer == -7);
}

void Test_Extras(int & answer)
{
	Procedure const proc = &Game::Extras_Menu_Proc;
	Check("extras: back", Answer_Of(proc, answer, 0x686) == 0x12);
	Check("extras: the intro", Answer_Of(proc, answer, 0x68D) == 0xD);
	Check("extras: the movies", Answer_Of(proc, answer, 0x68E) == 0xE);
	Check("extras: the credits", Answer_Of(proc, answer, 0x68F, 3) == 0xF);
	bool none = true;
	for (unsigned id = 0x687; id <= 0x68C; ++id) {
		none = none && Answer_Of(proc, answer, id) == -7;
	}
	Check("extras: 0x687 to 0x68C nothing", none);
	Check("extras: past the table nothing", Answer_Of(proc, answer, 0x690) == -7 && Answer_Of(proc, answer, 0x685) == -7);
	W23dStage::Log.clear();
	Check("extras: paint 0", proc(Window(), 0xF, 0, 0) == 0 && Painted());
	W23dStage::Log.clear();
	answer = -7;
	// StandardWndProc's own part of the start (0x4A9 to the dialog) only.
	Check("extras: start 0, nothing", proc(Window(), 0x497, 0, 0) == 0 && Messages() == std::vector<unsigned>{0x4A9}
		&& answer == -7);
}

// The list's answers: LB_SETCURSEL fails for SetFails, LB_GETCURSEL is
// Selected, LB_GETITEMDATA is Data; an added string goes to index 0.
std::intptr_t SetFails = 0;
std::intptr_t Selected = 0;
std::intptr_t Data = 0;

std::intptr_t List_Answer(void *, unsigned message, std::uintptr_t, std::intptr_t)
{
	switch (message) {
	case 0x186: return SetFails;
	case 0x188: return Selected;
	case 0x199: return Data;
	default: return 0;
	}
}

void Test_Movie_List(int & answer)
{
	Procedure const proc = &Game::Movie_List_Proc;
	W23dStage::Answer = &List_Answer;
	void * const list = Item(0x744);

	// The start: filled (the intro only), the last selection selected.
	GameOptionsClass::Instance.LastUnlockedSovMovie = -1;
	GameOptionsClass::Instance.LastUnlockedAllMovie = -1;
	Game::MovieListSelection = 2;
	W23dStage::Log.clear();
	answer = -7;
	Check("movies: start 0", proc(Window(), 0x497, 0, 0) == 0);
	std::vector<W23dStage::Call> sent = W23dStage::Calls('S');
	// (0x4A9 to the dialog first: StandardWndProc's part of the start.)
	Check("movies: start, filled and selected", Messages() == std::vector<unsigned>{0x4A9, 0x4CD, 0x19A, 0x186}
		&& sent[2].LParam == reinterpret_cast<std::intptr_t>(&MovieUnlockableInfo::Common[0])
		&& sent[3].Window == list && sent[3].WParam == 2 && answer == -7);
	// The selection fails: the first entry.
	SetFails = -1;
	W23dStage::Log.clear();
	proc(Window(), 0x497, 0, 0);
	sent = W23dStage::Calls('S');
	Check("movies: start, the selection failed, the first",
		Messages() == std::vector<unsigned>{0x4A9, 0x4CD, 0x19A, 0x186, 0x186} && sent[4].WParam == 0);
	SetFails = 0;

	// No list: back at once (the list asked for first, the stage's
	// GetDlgItem answering null for it).
	Platform::DialogItemHandler = [](void *, int id) -> void * { return id == 0x744 ? nullptr : Item(id); };
	W23dStage::Log.clear();
	answer = -7;
	Check("movies: no list, start: back", proc(Window(), 0x497, 0, 0) == 0 && answer == -1
		&& Messages() == std::vector<unsigned>{0x4A9});
	W23dStage::Log.clear();
	answer = -7;
	Command(proc, 0x745);
	Check("movies: no list, play: nothing", answer == -7 && W23dStage::Log.empty());
	Platform::DialogItemHandler = [](void *, int id) { return Item(id); };

	// Back.
	Check("movies: back", Answer_Of(proc, answer, 0x686) == -1);
	// Play: the selection kept, its entry answered.
	Selected = 3;
	Data = 0x1234;
	W23dStage::Log.clear();
	Check("movies: play", Answer_Of(proc, answer, 0x745) == 0x1234 && Game::MovieListSelection == 3
		&& Messages() == std::vector<unsigned>{0x188, 0x199} && W23dStage::Calls('S')[1].WParam == 3);
	// The list itself with notification 0, the same; another notification
	// nothing.
	Data = 0x5678;
	Check("movies: the list, notification 0", Answer_Of(proc, answer, 0x744) == 0x5678);
	W23dStage::Log.clear();
	Check("movies: the list, notification 1, nothing", Answer_Of(proc, answer, 0x744, 1) == -7 && W23dStage::Log.empty());
	// An entry without data: not answered; nothing selected: -1 kept, no
	// data asked.
	Data = 0;
	Check("movies: no data, no answer", Answer_Of(proc, answer, 0x745) == -7);
	Selected = -1;
	W23dStage::Log.clear();
	Check("movies: none selected", Answer_Of(proc, answer, 0x745) == -7 && Game::MovieListSelection == -1
		&& Messages() == std::vector<unsigned>{0x188});
	// Other commands and messages: nothing.
	W23dStage::Log.clear();
	Check("movies: another command", Answer_Of(proc, answer, 0x687) == -7 && W23dStage::Log.empty());
	W23dStage::Answer = nullptr;
}

void Test_Mode_Confirm(int & answer)
{
	Procedure const proc = &Game::Mode_Confirm_Dialog_Proc;
	Check("mode: keep", Answer_Of(proc, answer, 0x5C1) == 1);
	Check("mode: the time is up", Answer_Of(proc, answer, 0x6CA, 2) == 2);
	Check("mode: others nothing", Answer_Of(proc, answer, 0x5C2) == -7 && Answer_Of(proc, answer, 0x686) == -7);
	W23dStage::Log.clear();
	answer = -7;
	Check("mode: start 0", proc(Window(), 0x497, 0, 0) == 0 && answer == -7);
	std::vector<W23dStage::Call> const sent = W23dStage::Calls('S');
	Check("mode: start, the question in its static", sent.size() == 2 && sent[0].Message == 0x4A9
		&& sent[1].Window == Item(0x5DB) && sent[1].Message == 0x4B2 && sent[1].WParam == 0
		&& std::u16string(reinterpret_cast<char16_t const *>(sent[1].LParam)) == u"MISSING:'GUI:ConfirmModeChange'");
	W23dStage::Log.clear();
	Check("mode: paint nothing", proc(Window(), 0xF, 0, 0) == 0 && W23dStage::Log.empty());
}

} // namespace

int main()
{
	mkdir("w23m_menus.d", 0755);
	if (chdir("w23m_menus.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	// A loaded table without labels: every label is "MISSING:'<label>'".
	StringTable::Labels = new CSFLabel[1];
	StringTable::LabelCount = 0;
	StringTable::ValueCount = 0;
	StringTable::IsLoaded = true;

	W23dStage::Install();
	int answer = -7;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&answer);

	Test_Single_Player(answer);
	Test_Extras(answer);
	Test_Movie_List(answer);
	Test_Mode_Confirm(answer);

	W23dStage::Remove();
	if (chdir("..") != 0) {
		std::printf("FAIL no way back\n");
		return 1;
	}
	if (failures == 0) {
		std::printf("w23m_menus: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
