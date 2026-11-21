// Wave 21b (middle range): three lobby helpers of ui/netshare: the observer
// choice shown on the lobby's dialogs (ShowObserverChoices), the observer
// mode saved to RA2MD.INI (SaveObserverMode) and the rows' start positions
// handed to their nodes (TakeSelectedStarts).
//
// Expected values by hand from the disassembly. The dialogs' controls are
// stand-ins: GetDlgItem answers a window that names the dialog and the
// control (only the check box 0x760 for the observer test, so
// ShowObserverChoice sends one BM_SETCHECK a dialog; its picture lookup
// finds no picture and its texts have no control); SendMessage is
// recorded, and a start combo answers CB_GETCURSEL with its row and
// CB_GETITEMDATA with 10 times the dialog's number plus the item. The INI
// file is written in this test's own directory w21m_observer.d.
// VERIFIES 0x5EE350
// VERIFIES 0x5EE1B0
// VERIFIES 0x5EE6A0
#include "ini/cciniclass.h"
#include "platform/window.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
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

// Dialogs 1 to 4 are the addresses Dialogs + n; a control's window is
// 0x100000 * dialog + id.
char Dialogs[8] = {};
void * DialogOf(int n)
{
	return &Dialogs[n];
}
int NumberOf(void * dialog)
{
	return static_cast<int>(static_cast<char *>(dialog) - Dialogs);
}

bool ObserverControlsOnly = true;
std::vector<std::string> Log;

void Install()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		int const n = NumberOf(dialog);
		if (n < 1 || n > 4 || (ObserverControlsOnly && id != 0x760)) {
			return nullptr;
		}
		return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x100000 * n + id));
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam,
									   std::intptr_t) -> std::intptr_t {
		auto const value = reinterpret_cast<std::uintptr_t>(window);
		int const n = static_cast<int>(value / 0x100000);
		int const id = static_cast<int>(value % 0x100000);
		if (message == 0xF1) {
			Log.push_back("check " + std::to_string(n) + " " + std::to_string(id) + " " + std::to_string(wParam));
		}
		if (id >= 0x6A3 && id <= 0x6AB) {
			int const row = id <= 0x6A8 ? id - 0x6A3 : id - 0x6A4; // 0x6A9 is not a start combo
			if (message == 0x147) { // CB_GETCURSEL
				return row;
			}
			if (message == 0x150) { // CB_GETITEMDATA
				return 10 * n + static_cast<std::intptr_t>(wParam);
			}
		}
		return 0;
	};
}

void TestObserverChoices()
{
	ObserverControlsOnly = true;
	Game::ObserverMode = 1;
	// No dialog and none pushed: nothing.
	UI::DialogCount = 0;
	Log.clear();
	NetShare::ShowObserverChoices(nullptr);
	Check("choices: nothing", Log.empty());
	// The dialog itself, then the ones pushed with 0x116, 0x113 and 0xBB
	// in that order (whatever their order on the stack); 0x114 is not one.
	UI::DialogStack[0] = UI::DialogStackEntry{DialogOf(2), 0xBB};
	UI::DialogStack[1] = UI::DialogStackEntry{DialogOf(3), 0x113};
	UI::DialogStack[2] = UI::DialogStackEntry{DialogOf(4), 0x116};
	UI::DialogStack[3] = UI::DialogStackEntry{DialogOf(1), 0x114};
	UI::DialogCount = 4;
	Log.clear();
	NetShare::ShowObserverChoices(DialogOf(1));
	Check("choices: four dialogs", Log == std::vector<std::string>{"check 1 1888 1", "check 4 1888 1", "check 3 1888 1",
										 "check 2 1888 1"});
	// Without a dialog of its own: only the pushed ones; 0x113 missing.
	UI::DialogStack[1] = UI::DialogStackEntry{DialogOf(3), 0x200};
	Game::ObserverMode = 0;
	Log.clear();
	NetShare::ShowObserverChoices(nullptr);
	Check("choices: pushed only", Log == std::vector<std::string>{"check 4 1888 0", "check 2 1888 0"});
	for (int i = 0; i < 4; ++i) {
		UI::DialogStack[i] = UI::DialogStackEntry{};
	}
	UI::DialogCount = 0;
}

void TestSaveObserverMode()
{
	std::remove("RA2MD.INI");
	Game::ObserverMode = 2;
	NetShare::SaveObserverMode();
	Check("save: the key", CCINIClass::INI_RA2MD.ReadInteger("MultiPlayer", "ObserverMode", -5) == 2);
	std::ifstream file("RA2MD.INI");
	std::stringstream text;
	text << file.rdbuf();
	std::string const written = text.str();
	Check("save: the file", written.find("[MultiPlayer]") != std::string::npos
		&& written.find("ObserverMode=2") != std::string::npos);
	Game::ObserverMode = 0;
	std::remove("RA2MD.INI");
}

void TestTakeSelectedStarts()
{
	ObserverControlsOnly = false;
	NodeNameType nodes[8] = {};
	for (int row = 0; row < 8; ++row) {
		nodes[row].StartPoint = -7;
		nodes[row].InitialStartPoint = -7;
	}
	SessionClass & session = SessionClass::Instance;
	NodeNameType * saved[8];
	std::memcpy(saved, session.PlayerRowNodes, sizeof(saved));
	// Rows 1 and 5 have no node.
	for (int row = 0; row < 8; ++row) {
		session.PlayerRowNodes[row] = (row == 1 || row == 5) ? nullptr : &nodes[row];
	}
	// Null: nothing.
	NetShare::TakeSelectedStarts(nullptr);
	Check("starts: no dialog", nodes[0].StartPoint == -7);
	// Dialog 2: row r's combo has item r selected, whose data is 20 + r.
	NetShare::TakeSelectedStarts(DialogOf(2));
	bool rows = true;
	for (int row = 0; row < 8; ++row) {
		if (row == 1 || row == 5) {
			rows = rows && nodes[row].StartPoint == -7 && nodes[row].InitialStartPoint == -7;
		} else {
			rows = rows && nodes[row].StartPoint == 20 + row && nodes[row].InitialStartPoint == -1;
		}
	}
	Check("starts: each row's node", rows);
	std::memcpy(session.PlayerRowNodes, saved, sizeof(saved));
}

} // namespace

int main()
{
	mkdir("w21m_observer.d", 0755);
	if (chdir("w21m_observer.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	Install();
	TestObserverChoices();
	TestSaveObserverMode();
	TestTakeSelectedStarts();
	if (chdir("..") != 0) {
		std::printf("FAIL chdir back\n");
		return 1;
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
