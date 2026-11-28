// A dialog run to its end and its movie control started (wave 19a,
// foundation pass).
// VERIFIES 0x60D380
// VERIFIES 0x52B9B0
//
// UI::RunModalDialog: BeginDialog, the answer word's address in DWL_USER,
// shown, brought to the front, the input manager's step, the movie with
// `startMovie`; then the wait: each round the message pump (watched
// through PeekMessageA, which sets the word on a chosen round) and, in a
// campaign, a skirmish, the lobby or a suspended session, the game's
// callback (watched at its in-game movie question,
// tests/w19l_callbackprobe.h; its audio service 0x406F70 is real since
// wave 19b); otherwise nothing while the main loop runs already. The
// branch that runs a round of the main loop (Game::MainLoop, when it is
// not running) is not driven here: it is the whole game's loop. Expected
// values by hand from the disassembly.
#include "w24u_b_standins.h"
#include "w19l_callbackprobe.h"

#include "game/globals.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

using V = std::vector<std::string>;
V Log;
char gameWindow = 0;
char dialogWindow = 0;
char movieControl = 0;
char dialogTemplate = 0;
bool templateMissing = false;
bool movieMissing = false;
int * Word = nullptr;
int Peeks = 0;
int AnswerOnPeek = 0;  // the peek that sets the word (0: none)
int AnswerValue = 0;
bool AnswerAtFront = false;
int Callbacks = 0;

std::intptr_t DialogProcedure(void *, unsigned, std::uintptr_t, std::intptr_t)
{
	return 0;
}

std::string Name(void const * window)
{
	if (window == &dialogWindow) {
		return "dialog";
	}
	if (window == &movieControl) {
		return "movie";
	}
	if (window == &gameWindow) {
		return "game";
	}
	return window == nullptr ? "null" : "?";
}

void Install()
{
	Game::hWnd = &gameWindow;
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		Log.push_back("template " + std::to_string(static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(name))));
		return templateMissing ? nullptr : &dialogTemplate;
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const * dialogTemplateData, void * parent,
												Platform::DialogProc proc, std::intptr_t) -> void * {
		Log.push_back(std::string("create in ") + Name(parent)
			+ (proc == &DialogProcedure && dialogTemplateData == &dialogTemplate ? "" : " ?"));
		return &dialogWindow;
	};
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		Log.push_back("setlong " + Name(window) + " " + std::to_string(index));
		if (window == &dialogWindow && index == 8) {
			Word = reinterpret_cast<int *>(value);
			Check("the word starts at 0", Word != nullptr && *Word == 0);
		}
		return 0;
	};
	Platform::WindowLongHandler = [](void *, int) -> std::intptr_t { return 0; };
	Platform::ShowWindowHandler = [](void * window, int command) {
		Log.push_back("show " + Name(window) + " " + std::to_string(command));
		return 0;
	};
	Platform::ForegroundWindowHandler = [](void * window) {
		Log.push_back("front " + Name(window));
		if (AnswerAtFront && Word != nullptr) {
			*Word = AnswerValue;
		}
		return 1;
	};
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		Log.push_back("item " + Name(dialog) + " " + std::to_string(id));
		return movieMissing ? nullptr : &movieControl;
	};
	Platform::WindowPosHandler = [](void * window, void * after, int x, int y, int width, int height, unsigned flags) {
		Log.push_back("pos " + Name(window) + " " + Name(after) + " " + std::to_string(x) + " " + std::to_string(y)
			+ " " + std::to_string(width) + " " + std::to_string(height) + " " + std::to_string(flags));
		return 1;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		std::string text = "send " + Name(window) + " " + std::to_string(message) + " " + std::to_string(wParam) + " ";
		text += message == 0x4E4 ? std::string(reinterpret_cast<char const *>(lParam)) : std::to_string(lParam);
		Log.push_back(text);
		return 0;
	};
	Platform::DestroyWindowHandler = [](void * window) {
		Log.push_back("destroy " + Name(window));
		return 1;
	};
	Platform::PeekWindowMessageHandler = [](Platform::Message *, void *, unsigned, unsigned, unsigned) {
		++Peeks;
		Log.push_back("pump");
		if (AnswerOnPeek > 0 && Peeks == AnswerOnPeek && Word != nullptr) {
			*Word = AnswerValue;
		}
		return 0;
	};
}

struct Session
{
	int GameMode;
	bool InLobby;
	int Suspended;
};

void Fresh(Session const & session)
{
	Log.clear();
	Word = nullptr;
	// The lent input manager's two pumps (Opening) come first; the count
	// of the wait's pumps starts after them.
	Peeks = -2;
	AnswerOnPeek = 0;
	AnswerValue = 0;
	AnswerAtFront = false;
	Callbacks = 0;
	templateMissing = false;
	movieMissing = false;
	SessionClass & s = SessionClass::Instance;
	s.GameMode = static_cast<decltype(s.GameMode)>(session.GameMode);
	s.InLobby = session.InLobby;
	s.Suspended = session.Suspended;
	Game::InMainLoop = false;
}

char const * const Name1 = reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xBC7));

// Then the input manager's step: the manager lent in both builds
// (w24u_b_standins.h; the executable always has one, FIX
// UIFocusNoInputManager) pumps twice (InputManagerClass::DoSomething).
V Opening()
{
	return V{"template 3015", "create in game", "setlong dialog 8", "show dialog 1", "front dialog", "pump", "pump"};
}

// EndDialog: the input manager's two pumps, destroyed, and with no
// dialog left the game's window brought to the front.
V Closing()
{
	return V{"pump", "pump", "destroy dialog", "front game"};
}

V Rounds(int count, bool callback)
{
	V out;
	for (int i = 0; i < count; ++i) {
		out.push_back("pump");
		if (callback) {
			out.push_back("callback");
		}
	}
	return out;
}

V Join(V a, V const & b)
{
	a.insert(a.end(), b.begin(), b.end());
	return a;
}

void TestWaits()
{
	// A campaign (0), a skirmish (5), the lobby, a suspended session: the
	// pump and the callback each round; the word set on the third pump.
	// The lobby and suspended cases use modes (6, 7) for which the
	// callback does nothing past the audio service, so that its network
	// branches stay out of this test.
	Session const callbackSessions[] = {{0, false, 0}, {5, false, 0}, {6, true, 0}, {7, false, 2}, {6, true, 1}};
	for (Session const & session : callbackSessions) {
		Fresh(session);
		AnswerOnPeek = 3;
		AnswerValue = 42;
		int const answer = UI::RunModalDialog(Name1, &DialogProcedure, false);
		std::string const what = "mode " + std::to_string(session.GameMode) + (session.InLobby ? " lobby" : "")
			+ (session.Suspended != 0 ? " suspended" : "");
		Check(what + ": the answer", answer == 42);
		// The round that sets the word still calls back before the word is
		// looked at.
		Check(what + ": the steps", Log == Join(Join(Opening(), Rounds(3, true)), Closing()));
		Check(what + ": the stack", UI::DialogCount == 0);
	}

	// A network game in the main loop already: the pump alone.
	Fresh(Session{3, false, 0});
	Game::InMainLoop = true;
	AnswerOnPeek = 2;
	AnswerValue = -7;
	int answer = UI::RunModalDialog(Name1, &DialogProcedure, false);
	Check("in the main loop: the answer", answer == -7);
	Check("in the main loop: pumps only", Log == Join(Join(Opening(), Rounds(2, false)), Closing()));

	// Answered before the wait: no round at all.
	Fresh(Session{0, false, 0});
	AnswerAtFront = true;
	AnswerValue = 1;
	answer = UI::RunModalDialog(Name1, &DialogProcedure, false);
	Check("answered at once", answer == 1 && Log == Join(Opening(), Closing()));

	// No template: 0, nothing more.
	Fresh(Session{0, false, 0});
	templateMissing = true;
	answer = UI::RunModalDialog(Name1, &DialogProcedure, true);
	Check("no dialog: 0 and nothing", answer == 0 && Log == V{"template 3015"});

	// With the movie: started after the front, before the wait (640: the
	// small movie at 0, 0).
	Fresh(Session{0, false, 0});
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	AnswerOnPeek = 1;
	AnswerValue = 2;
	answer = UI::RunModalDialog(Name1, &DialogProcedure, true);
	Check("movie: the answer", answer == 2);
	Check("movie: the steps", Log == Join(Join(Opening(), V{"item dialog 1818", "pos movie null 0 0 -1 -1 13",
		"send movie 1251 1 0", "send movie 1252 0 Ra2ts_s"}), Join(Rounds(1, true), Closing())));

	// The input manager's step: its message pump runs before the movie
	// and the wait (two pumps for a fresh manager).
	Fresh(Session{0, false, 0});
	InputManagerClass * const savedManager = InputManagerClass::Instance;
	InputManagerClass manager;
	InputManagerClass::Instance = &manager;
	AnswerAtFront = true;
	AnswerValue = 9;
	answer = UI::RunModalDialog(Name1, &DialogProcedure, false);
	InputManagerClass::Instance = savedManager;
	int pumpsBeforeEnd = 0;
	for (std::string const & step : Log) {
		pumpsBeforeEnd += step == "pump" ? 1 : 0;
	}
	Check("input manager: answered", answer == 9);
	Check("input manager: its pumps right after the front", Log.size() > 6 && Log[4] == "front dialog"
		&& Log[5] == "pump" && pumpsBeforeEnd >= 1);
}

void TestMovie()
{
	struct Case
	{
		int Width;
		int Height;
		int X;
		int Y;
		char const * Movie;
	};
	Case const cases[] = {
		{640, 480, 0, 0, "Ra2ts_s"},
		{800, 600, 0, 0, "Ra2ts_l"},
		{1024, 768, 112, 84, "Ra2ts_l"},
		{801, 601, 0, 0, "Ra2ts_l"},   // halves toward zero
		{803, 605, 1, 2, "Ra2ts_l"},
		{640, 900, 0, 150, "Ra2ts_s"},
		{1280, 400, 240, 0, "Ra2ts_l"},
	};
	for (Case const & c : cases) {
		Fresh(Session{0, false, 0});
		Drawing::RenderWidth = c.Width;
		Drawing::RenderHeight = c.Height;
		UI::StartDialogMovie(&dialogWindow);
		std::string const what = "movie at " + std::to_string(c.Width) + " x " + std::to_string(c.Height);
		Check(what, Log == V{"item dialog 1818", "pos movie null " + std::to_string(c.X) + " " + std::to_string(c.Y)
			+ " -1 -1 13", "send movie 1251 1 0", std::string("send movie 1252 0 ") + c.Movie});
	}
	Fresh(Session{0, false, 0});
	movieMissing = true;
	UI::StartDialogMovie(&dialogWindow);
	Check("no movie control: only the lookup", Log == V{"item dialog 1818"});
}

} // namespace

int main()
{
	Install();
	CallBackProbe::Probe audio{[]() {
		++Callbacks;
		Log.push_back("callback");
	}};
	TestWaits();
	TestMovie();
	Drawing::RenderWidth = 0;
	Drawing::RenderHeight = 0;
	Game::hWnd = nullptr;
	if (failures == 0) {
		std::printf("w19a_modaldialog: all checks passed\n");
	}
	return failures == 0 ? 0 : 1;
}
