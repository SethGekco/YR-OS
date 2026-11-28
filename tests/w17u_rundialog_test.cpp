// UI::RunDialog (wave 17b, upper range): a dialog run to its end through
// an OwnerDraw::DialogControl, which reaches the dialog procedure as
// BeginDialog's parameter (pointer-sized since this wave, at +4 of the
// WM_INITDIALOG block). Expected values by hand from the disassembly. The
// Win32 dialog calls go to recorders (platform/window.h, windowops.h);
// Game::CallBack (0x48D080, real since wave 19a) is counted at its
// in-game movie question (tests/w19l_callbackprobe.h); there is no game
// window,
// so the message pump does nothing, and the dialog frame is clean, so
// Refresh_Dialog_Frame does nothing either.
// VERIFIES 0x6241F0
#include "w24u_b_standins.h"
#include "w19l_callbackprobe.h"

#include "game/game.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "ui/dialogcontrolclass.h"
#include "ui/ui.h"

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

char dialogTemplate = 0;
bool templateMissing = false;
char window = 0;           // the dialog made
std::intptr_t passed = 0;  // what the WM_INITDIALOG block held at +4
std::vector<std::string> calls;

std::intptr_t Proc(void *, unsigned, std::uintptr_t, std::intptr_t)
{
	return 0;
}

// A control that is done after `DoneAfter` questions and stops when told.
class Control final : public OwnerDraw::DialogControl
{
public:
	void End(void * dialog, int result) override
	{
		++Ends;
		EndedDialog = dialog;
		EndedResult = result;
	}
	bool IsDone() const override
	{
		calls.push_back("done?");
		return ++Asked > DoneAfter;
	}
	int GetResult() const override
	{
		calls.push_back("result");
		return 7;
	}
	bool ShouldStop() override
	{
		calls.push_back("stop?");
		return Stop;
	}

	int DoneAfter = 0;
	mutable int Asked = 0;
	bool Stop = false;
	int Ends = 0;
	void * EndedDialog = &window;
	int EndedResult = -1;
};

void Install()
{
	Platform::FindResourceHandler = [](void *, char const *, char const *) -> void * {
		return templateMissing ? nullptr : &dialogTemplate;
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc,
												std::intptr_t param) -> void * {
		std::memcpy(&passed, reinterpret_cast<unsigned char const *>(param) + 4, sizeof passed);
		calls.push_back("create");
		return &window;
	};
	Platform::ShowWindowHandler = [](void * shown, int command) {
		calls.push_back(shown == &window && command == 1 ? "show" : "show?");
		return 0;
	};
	Platform::ForegroundWindowHandler = [](void * front) {
		calls.push_back(front == &window ? "front" : "front game"); // EndDialog: the game window then
		return 1;
	};
	Platform::DestroyWindowHandler = [](void * gone) {
		calls.push_back(gone == &window ? "destroy" : "destroy?");
		return 1;
	};
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };
}

void Reset()
{
	for (UI::DialogStackEntry & entry : UI::DialogStack) {
		entry = UI::DialogStackEntry{};
	}
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	UI::TopDialogValue = 0;
	UI::ModelessDialogs.Clear();
	calls.clear();
	passed = 0;
	templateMissing = false;
}

std::vector<std::string> Expect(std::initializer_list<char const *> list)
{
	return std::vector<std::string>(list.begin(), list.end());
}

} // namespace

int main()
{
	Install();
	int callbacks = 0;
	// Game::CallBack (real since wave 19a) also services the global channel
	// in GameMode 3 and 4 (Game::Service_Global_Channel, 0x48D1E0, real
	// since wave 19a: with the IPX manager down it reads no packets).
	CallBackProbe::Probe callback([&callbacks] { ++callbacks; calls.push_back("callback"); });
	SessionClass & session = SessionClass::Instance;
	char const * const name = reinterpret_cast<char const *>(std::uintptr_t{0x123});

	// No template: the control ended with no dialog and 0; 0 answered.
	Reset();
	templateMissing = true;
	{
		Control control;
		int const result = UI::RunDialog(name, &Proc, &control);
		Check("none made: 0, the control ended", result == 0 && control.Ends == 1 && control.EndedDialog == nullptr
			&& control.EndedResult == 0 && calls.empty());
	}

	// A campaign: two rounds (the callback each), done at the third
	// question; the control reached the dialog; the dialog shown, in front,
	// destroyed at the end; the result answered.
	Reset();
	session.GameMode = 0;
	callbacks = 0;
	{
		Control control;
		control.DoneAfter = 2;
		int const result = UI::RunDialog(name, &Proc, &control);
		Check("campaign: the result", result == 7 && control.Ends == 0);
		Check("campaign: the control passed", passed == reinterpret_cast<std::intptr_t>(&control));
		Check("campaign: the rounds", calls == Expect({"create", "show", "front", "done?", "stop?", "callback", "done?",
			"stop?", "callback", "done?", "destroy", "front game", "result"}) && callbacks == 2);
		Check("campaign: off the stack", UI::DialogCount == 0 && UI::TopDialog == nullptr);
	}

	// Done at once: no round; stopped at once: none either.
	Reset();
	{
		Control control;
		UI::RunDialog(name, &Proc, &control);
		Check("done at once", calls == Expect({"create", "show", "front", "done?", "destroy", "front game", "result"}));
	}
	Reset();
	{
		Control control;
		control.DoneAfter = 5;
		control.Stop = true;
		UI::RunDialog(name, &Proc, &control);
		Check("stopped at once", calls == Expect({"create", "show", "front", "done?", "stop?", "destroy", "front game", "result"}));
	}

	// A LAN game inside the main loop: neither the callback nor a frame.
	Reset();
	session.GameMode = 3;
	Game::EnterMainLoop();
	{
		Control control;
		control.DoneAfter = 1;
		UI::RunDialog(name, &Proc, &control);
		Check("LAN in the main loop: nothing run", calls == Expect({"create", "show", "front", "done?", "stop?", "done?",
			"destroy", "front game", "result"}));
		// In the lobby, or suspended, or a skirmish: the callback.
		calls.clear();
		session.InLobby = true;
		control.Asked = 0;
		UI::RunDialog(name, &Proc, &control);
		Check("the lobby: the callback", calls == Expect({"create", "show", "front", "done?", "stop?", "callback",
			"done?", "destroy", "front game", "result"}));
		session.InLobby = false;
		session.Suspended = 1;
		calls.clear();
		control.Asked = 0;
		UI::RunDialog(name, &Proc, &control);
		Check("suspended: the callback", calls.size() == 10 && calls[5] == "callback");
		session.Suspended = 0;
		session.GameMode = 5;
		calls.clear();
		control.Asked = 0;
		UI::RunDialog(name, &Proc, &control);
		Check("a skirmish: the callback", calls.size() == 10 && calls[5] == "callback");
	}
	Game::LeaveMainLoop();

	// A LAN game outside the main loop: one frame, which answers true at
	// once while the game is not active; the run ends before the frame is
	// refreshed and before the control is asked again.
	Reset();
	session.GameMode = 3;
	bool const wasActive = Game::IsActive;
	Game::IsActive = false;
	{
		Control control;
		control.DoneAfter = 5;
		UI::RunDialog(name, &Proc, &control);
		Check("LAN: the main loop ends it", calls == Expect({"create", "show", "front", "done?", "stop?", "destroy",
			"front game", "result"}));
	}
	Game::IsActive = wasActive;
	session.GameMode = 0;

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17u_rundialog: all passed\n");
	return 0;
}
