// The about box (wave 27b, batch 10; game/mainmenu.cpp). Expected values by
// hand from the disassembly, the date from the build stamp (FILETIME
// 0x01C16168B983CC00 is 10/30/2001 17:31:36):
// - About_Dialog_Proc (0x531A00): UI::StandardWndProc (0x622B50) first, its
//   answer when not 0; GetWindowLongA (dialog, 8) for the answer word; for
//   WM_COMMAND a low word of 1 or 2 stored through it (0 and above 2 not),
//   0; for 0x497 the list (GetDlgItem 0x5B5) given TXT_SHORT_TITLE
//   (message 0x4CD) and then the lines (0x4C8, each a narrow text):
//   "Version " Product_Version_Text, "Internal Version " the version's
//   name, "Release Build: <number> by <builder> - <date>", CPUText,
//   RAMText, VRAMText, BlitText, ProfileText, "MMX Yes|No, Vendor: Not
//   available" (IdentifyProcessor with family 5 and no MMX to start, no
//   vendor buffer), and the video description (emptied: the stub); 0;
//   any other message 0.
// - About_Dialog (0x531C30): UI::BeginDialog (0xD4, About_Dialog_Proc, 0);
//   nothing without a dialog; else SetWindowLongA (dialog, 8, &answer),
//   UI::FocusOnWindow, and the wait while the answer is 0 and UI::Updated
//   is false (the frame redrawn while DialogFrameDirty); UI::EndDialog.
//   The tests answer as soon as the answer's address is set, so the wait
//   is not entered (UI::Updated runs the game's callback).
// VERIFIES 0x531A00
// VERIFIES 0x531C30
#include "w24u_b_standins.h"

#include "game/buildinfo.h"
#include "game/game.h"
#include "game/init.h"
#include "game/versionclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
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

char dialogWindow = 0;
char listWindow = 0;
int answer = 0;
std::vector<std::string> Log;

std::string Narrow(char16_t const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out.push_back(static_cast<char>(*text));
	}
	return out;
}

void Install()
{
	Platform::DialogItemHandler = [](void * window, int id) -> void * {
		Log.push_back("item " + std::to_string(id) + (window == &dialogWindow ? "" : "?"));
		return &listWindow;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam,
									   std::intptr_t lParam) -> std::intptr_t {
		if (window != &listWindow) {
			return 0; // StandardWndProc's own
		}
		char head[32];
		std::snprintf(head, sizeof head, "%X %X ", message, static_cast<unsigned>(wParam));
		if (message == 0x4CD) {
			Log.push_back(head + Narrow(reinterpret_cast<char16_t const *>(lParam)));
		} else {
			Log.push_back(head + std::string(reinterpret_cast<char const *>(lParam)));
		}
		return 0;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		return window == &dialogWindow && index == 8 ? reinterpret_cast<std::intptr_t>(&answer) : 0;
	};
}

void TestProc()
{
	// WM_ERASEBKGND: StandardWndProc answers 1, which is answered.
	answer = 0;
	Log.clear();
	Check("erase: StandardWndProc's 1", Game::About_Dialog_Proc(&dialogWindow, 0x14, 1, 0) == 1 && answer == 0
		&& Log.empty());

	// WM_COMMAND: ids 1 and 2 only.
	struct Case
	{
		std::uintptr_t WParam;
		int Answer;
	};
	Case const cases[] = {{1, 1}, {2, 2}, {0x10001, 1}, {0xFFFF0002u, 2}, {0, 0}, {3, 0}, {0xFFFF, 0}, {0x10000, 0}};
	for (Case const & c : cases) {
		answer = 0;
		bool const ok = Game::About_Dialog_Proc(&dialogWindow, 0x111, c.WParam, 0) == 0 && answer == c.Answer;
		if (!ok) {
			std::printf("  command %#lx: %d\n", static_cast<unsigned long>(c.WParam), answer);
		}
		Check("command", ok);
	}

	// Another message: 0, nothing.
	Log.clear();
	Check("other: 0", Game::About_Dialog_Proc(&dialogWindow, 0x200, 0, 0) == 0 && Log.empty() && answer == 0);

	// 0x497: the title and the lines.
	std::strcpy(Game::CPUText, "cpu line");
	std::strcpy(Game::RAMText, "ram line");
	std::strcpy(Game::VRAMText, "vram line");
	std::strcpy(Game::BlitText, "blit line");
	std::strcpy(Game::ProfileText, "profile line");
	int family = 5;
	bool mmx = false;
	Game::IdentifyProcessor(&family, &mmx, nullptr, 0);
	std::string const title = Narrow(StringTable::LoadString("TXT_SHORT_TITLE", nullptr, "x", 0));
	Log.clear();
	Check("init: 0", Game::About_Dialog_Proc(&dialogWindow, 0x497, 0, 0) == 0);
	std::vector<std::string> const expected{
		"item 1461",
		"4CD 0 " + title,
		std::string("4C8 0 Version ") + Product_Version_Text(),
		std::string("4C8 0 Internal Version ") + VersionClass::Instance.Version_Name(),
		"4C8 0 Release Build: 25 by gsmallwoo - 10/30/2001 - 17:31:36",
		"4C8 0 cpu line",
		"4C8 0 ram line",
		"4C8 0 vram line",
		"4C8 0 blit line",
		"4C8 0 profile line",
		std::string("4C8 0 MMX ") + (mmx ? "Yes" : "No") + ", Vendor: Not available",
		"4C8 0 ",
	};
	Check("init: the title and the lines", Log == expected);
	if (Log != expected) {
		for (std::string const & line : Log) {
			std::printf("  [%s]\n", line.c_str());
		}
	}
}

char Template = 0;
void * setPointer = nullptr;
int focusShows = 0;
int destroyed = 0;
Platform::DialogProc madeWith = nullptr;
std::uintptr_t askedId = 0;

void TestDialog()
{
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		askedId = reinterpret_cast<std::uintptr_t>(name);
		return askedId == 0xD4 ? &Template : nullptr;
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc proc,
												std::intptr_t) -> void * {
		madeWith = proc;
		return &dialogWindow;
	};
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		if (window == &dialogWindow && index == 8) {
			setPointer = reinterpret_cast<void *>(value);
			*reinterpret_cast<int *>(value) = 2; // answered at once
		}
		return 0;
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		focusShows += window == &dialogWindow && command == 1 ? 1 : 0;
		return 0;
	};
	Platform::DestroyWindowHandler = [](void * window) {
		destroyed += window == &dialogWindow ? 1 : 0;
		return 1;
	};
	Game::About_Dialog();
	Check("dialog: template 0xD4, the procedure", askedId == 0xD4 && madeWith == &Game::About_Dialog_Proc);
	Check("dialog: the answer's address set, focused, ended", setPointer != nullptr && focusShows == 1
		&& destroyed == 1);

	// No template: nothing more.
	Platform::FindResourceHandler = [](void *, char const *, char const *) -> void * { return nullptr; };
	setPointer = nullptr;
	madeWith = nullptr;
	Game::About_Dialog();
	Check("dialog: none, nothing", setPointer == nullptr && madeWith == nullptr && focusShows == 1 && destroyed == 1);
}

} // namespace

int main()
{
	Install();
	TestProc();
	TestDialog();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
