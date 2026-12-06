// Small Game functions without a caller of their own (wave 27b, batch 10).
// Expected values by hand from the disassembly:
// - Intro_Theme_Index (0x5355C0): ThemeClass::FindIndex (0x721210) on the
//   theme (0xA83D10) of "INTRO" (0x8263A8), answered.
// - Play_Intro_Movie (0x539320): with bit 2 of the special flags
//   (0xA8E960), Game::PlayMovieByIndex (0x5BF260) of Movies::FindIndex
//   ("INTRO") with -1, 0, 1, 1; nothing otherwise. The movie is seen where
//   Game::PlayMovie starts: FindMovieFile hands the name to
//   GameOptionsClass::UnlockMovie, which raises LastUnlockedSovMovie to its
//   place in a lent Soviet table (no file of the name: nothing plays);
//   the battlefield (TacticalActive) is stopped meanwhile and running again
//   after.
// - Unhandled_Exception_Filter (0x6BB990): `mov eax, [ecx]; mov edx, ecx;
//   mov ecx, [eax]; jmp 0x4C8FE0`: Exceptions::Exception_Handler with the
//   record's code and the pointers, its answer answered (its cheapest
//   path, as in w25a_winmainhandler_test: depth 0 to 1, another thread
//   than the main one, no dump and no dialog: 0).
// - Exit (0x6BEC50): exit (0x7CBDDC) with the code: the process ends with
//   it, the exit routines run.
// - Fatal (0x54A8C0): Game::ShutDown (0x6BEC60); vsprintf of the format
//   and the arguments into the text at 0x87BF90; DebugPage::Printf on page
//   4 (Page, ECX 4) of the format alone (it prints nothing while the
//   pages' window is not up); then a jump to Exit with 1.
// Exit and Fatal end the program: each runs in a forked child whose exit
// routine reports through a pipe, the parent reads it and the status.
// VERIFIES 0x5355C0
// VERIFIES 0x539320
// VERIFIES 0x6BB990
// VERIFIES 0x6BEC50
// VERIFIES 0x54A8C0
#include "event/eventclass.h"
#include "game/debugpages.h"
#include "game/exceptiondump.h"
#include "game/fatal.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/init.h"
#include "game/winmain.h"
#include "movie/movie.h"
#include "platform/com.h"
#include "platform/crashprobe.h"
#include "theme/themeclass.h"

#include <sys/wait.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestIntroThemeIndex()
{
	ThemeControl first{};
	ThemeControl second{};
	ThemeControl intro{};
	std::strcpy(first.ID, "INTROX");
	std::strcpy(second.ID, "SOMETHING");
	std::strcpy(intro.ID, "intro"); // compared without case
	ThemeControl * items[3] = {&first, &second, &intro};
	ThemeClass & theme = ThemeClass::Instance;
	ThemeControl ** const savedItems = theme.Themes_Items;
	int const savedCount = theme.Themes_Count;
	theme.Themes_Items = items;
	theme.Themes_Count = 3;
	Check("intro theme: its index", Game::Intro_Theme_Index() == 2);
	theme.Themes_Count = 2;
	Check("intro theme: none, -1", Game::Intro_Theme_Index() == -1);
	theme.Themes_Items = savedItems;
	theme.Themes_Count = savedCount;
}

void TestPlayIntroMovie()
{
	MovieUnlockableInfo const savedFirst = MovieUnlockableInfo::Soviet[1];
	MovieUnlockableInfo::Soviet[1].Filename = "INTRO";
	GameOptionsClass & options = GameOptionsClass::Instance;
	int const savedSoviet = options.LastUnlockedSovMovie;
	MovieInfo::Array.Clear();
	MovieInfo::Array.AddItem("ALLIEND");
	MovieInfo::Array.AddItem("Intro");
	Unsorted::TacticalActive = true;

	EventClass::SpecialFlags = 0xFB; // every bit but 4
	options.LastUnlockedSovMovie = -1;
	Game::Play_Intro_Movie();
	Check("intro movie: without the flag, nothing", options.LastUnlockedSovMovie == -1);

	EventClass::SpecialFlags = 4;
	Game::Play_Intro_Movie();
	Check("intro movie: INTRO played", options.LastUnlockedSovMovie == 1 && Unsorted::TacticalActive);

	// Not in the list: index -1, nothing played.
	MovieInfo::Array.Items[1] = "INTRO2";
	options.LastUnlockedSovMovie = -1;
	Game::Play_Intro_Movie();
	Check("intro movie: not listed, nothing", options.LastUnlockedSovMovie == -1);

	MovieInfo::Array.Clear();
	EventClass::SpecialFlags = 0;
	options.LastUnlockedSovMovie = savedSoviet;
	MovieUnlockableInfo::Soviet[1] = savedFirst;
}

void TestFilter()
{
	Exceptions::Record32 record;
	record.Code = 0xC0000005u;
	Exceptions::Pointers32 const pointers{&record, nullptr};
	Game::MainThreadId = Platform::Current_Thread_Id() + 1;
	Exceptions::Depth = 0;
	Check("filter: the handler's answer, 0", Game::Unhandled_Exception_Filter(&pointers) == 0);
	Check("filter: the handler ran (depth 1)", Exceptions::Depth == 1);
	Exceptions::Depth = 5; // deeper: the third nesting and on still count up
	Game::Unhandled_Exception_Filter(&pointers);
	Check("filter: counted again", Exceptions::Depth == 6);
	Exceptions::Depth = -1;
}

int reportFd = -1;

void Report(std::string const & text)
{
	std::string const line = text + "\n";
	ssize_t const written = write(reportFd, line.data(), line.size());
	(void)written;
}

struct Outcome
{
	std::string Text;
	int Status = -1;
};

template<typename F>
Outcome Run(F body)
{
	Outcome outcome;
	int fds[2];
	if (pipe(fds) != 0) {
		Check("pipe", false);
		return outcome;
	}
	std::fflush(stdout);
	pid_t const pid = fork();
	if (pid == 0) {
		close(fds[0]);
		reportFd = fds[1];
		body();
		Report("returned"); // never reached when the body exits
		_exit(99);
	}
	close(fds[1]);
	char buffer[512];
	ssize_t got;
	while ((got = read(fds[0], buffer, sizeof buffer)) > 0) {
		outcome.Text.append(buffer, static_cast<std::size_t>(got));
	}
	close(fds[0]);
	int status = 0;
	waitpid(pid, &status, 0);
	outcome.Status = WIFEXITED(status) ? WEXITSTATUS(status) : 1000 + WTERMSIG(status);
	return outcome;
}

void AtExitMark()
{
	Report("exit routine");
}

void TestExit()
{
	Outcome outcome = Run([] {
		std::atexit(&AtExitMark);
		Game::Exit(7);
	});
	Check("exit: status 7, the exit routines run", outcome.Status == 7 && outcome.Text == "exit routine\n");
	outcome = Run([] {
		std::atexit(&AtExitMark);
		Game::Exit(0);
	});
	Check("exit: status 0", outcome.Status == 0 && outcome.Text == "exit routine\n");
	outcome = Run([] { Game::Exit(-1); });
	Check("exit: -1 as 255", outcome.Status == 255 && outcome.Text.empty());
}

void AtExitFatal()
{
	Report(std::string("text [") + FatalText + "]");
	Report(std::string("state ") + std::to_string(Game::ShutdownState));
	bool destroyed = DebugPages::Window == nullptr;
	for (DebugPage * page : DebugPages::Pages) {
		destroyed = destroyed && page == nullptr;
	}
	Report(destroyed ? "pages freed" : "pages kept");
	bool posted = false;
	for (Platform_PostedMessage const & message : Platform_PostedMessages()) {
		posted = posted || message.Id == 2;
	}
	Report(posted ? "destroy posted" : "no destroy");
}

void TestFatal()
{
	Outcome const outcome = Run([] {
		Game::hWnd = nullptr; // no window: the shutdown's pump is not run
		DebugPages::Init(nullptr, nullptr, false); // the pages made, the window not up
		// The posted-message list made before the exit routine is set, so
		// that it is destroyed after the routine reads it.
		Platform_PostedMessages().clear();
		std::atexit(&AtExitFatal);
		Fatal("Fatal %d of %s", 42, "the test");
	});
	Check("fatal: status 1", outcome.Status == 1);
	Check("fatal: shut down, formatted, the pages freed", outcome.Text
		== "text [Fatal 42 of the test]\nstate 1\npages freed\ndestroy posted\n");
	if (outcome.Text != "text [Fatal 42 of the test]\nstate 1\npages freed\ndestroy posted\n") {
		std::printf("  child said: %s (status %d)\n", outcome.Text.c_str(), outcome.Status);
	}
}

} // namespace

int main()
{
	TestIntroThemeIndex();
	TestPlayIntroMovie();
	TestFilter();
	TestExit();
	TestFatal();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
