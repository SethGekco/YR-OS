// The in-game "Game Controls" dialog's procedure (wave 23a, dialog pass):
// GameControlsDialog::Procedure, called directly on a window of the stage
// (tests/w23d_stage.h: GetDlgItem answers 0x10000 + id, the dialog's value
// is kept, the messages and ShowWindow / EnableWindow calls are logged).
// The string table is loaded without labels, so a label's text is
// "MISSING:'label'". Expected values by hand from the disassembly.
// VERIFIES 0x4E1FE0
#include "w23d_stage.h"

#include "audio/audiocontroller.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/gamecontrolsdialog.h"

#include <cstdint>
#include <cstdio>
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

void * Dialog()
{
	return &W23dStage::Windows[0];
}

std::intptr_t Send(unsigned message, std::uintptr_t wParam, std::intptr_t lParam = 0)
{
	return GameControlsDialog::Procedure(Dialog(), message, wParam, lParam);
}

std::uintptr_t Words(unsigned low, unsigned high)
{
	return static_cast<std::uintptr_t>(low) | (static_cast<std::uintptr_t>(high) << 16);
}

std::intptr_t Item(int id)
{
	return reinterpret_cast<std::intptr_t>(W23dStage::Item(id));
}

// The calls to controls logged, as "S id msg w l" (the id and message in
// hex, the parameters in decimal), "W id cmd" and "E id on".
std::vector<std::string> Logged()
{
	std::vector<std::string> out;
	for (W23dStage::Call const & call : W23dStage::Log) {
		long const id = static_cast<long>(reinterpret_cast<std::uintptr_t>(call.Window)) - 0x10000;
		if (id < 0 || id >= 0x10000) {
			continue; // not a control (StandardWndProc's 0x4A9 to the dialog)
		}
		char line[96];
		if (call.Kind == 'S') {
			std::snprintf(line, sizeof line, "S %lx %x %lu %ld", id, call.Message,
				static_cast<unsigned long>(call.WParam), static_cast<long>(call.LParam));
		} else {
			std::snprintf(line, sizeof line, "%c %lx %lx", call.Kind, id, static_cast<unsigned long>(call.WParam));
		}
		out.push_back(line);
	}
	return out;
}

void CheckList(char const * what, std::vector<std::string> const & got, std::vector<std::string> const & want)
{
	Check(what, got == want);
	if (got != want) {
		for (std::string const & line : got) {
			std::printf("  got  %s\n", line.c_str());
		}
		for (std::string const & line : want) {
			std::printf("  want %s\n", line.c_str());
		}
	}
}

// The text last sent to control `id` (0x4B2), empty when none.
std::u16string Text_Of(int id)
{
	std::u16string text;
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Kind == 'S' && call.Message == 0x4B2 && call.Window == W23dStage::Item(id)) {
			text = reinterpret_cast<char16_t const *>(call.LParam);
		}
	}
	return text;
}

void TestCommand()
{
	W23dStage::Install();
	int answer = -1;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&answer);
	Game::SpecialDialog = 0;

	Game::IsActive = false;
	Check("command: keyboard outside a game, nothing", Send(0x111, 0x52C, Item(0x52C)) == 0 && answer == -1
		&& Game::SpecialDialog == 0);
	Check("command: sound outside a game, nothing", Send(0x111, 0x52D) == 0 && answer == -1 && Game::SpecialDialog == 0);
	Check("command: another button, nothing", Send(0x111, 0x601) == 0 && answer == -1);
	Send(0x111, 0x686);
	Check("command: 0x686 answers 1", answer == 1 && Game::SpecialDialog == 0);

	Game::IsActive = true;
	answer = -1;
	Send(0x111, Words(0x52C, 1));
	Check("command: keyboard with a notification, nothing", answer == -1 && Game::SpecialDialog == 0);
	Send(0x111, 0x52C);
	Check("command: keyboard in a game, dialog 4", answer == 1 && Game::SpecialDialog == 4);
	answer = -1;
	Send(0x111, 0x52D);
	Check("command: sound in a game, dialog 6", answer == 1 && Game::SpecialDialog == 6);
	answer = -1;
	Send(0x111, Words(0x686, 3));
	Check("command: 0x686 whatever the notification", answer == 1);

	if constexpr (Fixes::Enabled) {
		// FIX GameControlsNoValue: no value, nothing stored, the dialog
		// still asked for (the executable writes through null).
		W23dStage::Values[0] = 0;
		Game::SpecialDialog = 0;
		Check("command: no value", Send(0x111, 0x52C) == 0 && Game::SpecialDialog == 4);
	}
	Game::SpecialDialog = 0;
	Game::IsActive = false;
	W23dStage::Remove();
}

void TestScroll()
{
	W23dStage::Install();
	Game::IsActive = false;
	Send(0x114, Words(5, 5), Item(0x529));
	Check("scroll: speed 5 is TXT_FASTER on 0x671", Text_Of(0x671) == u"MISSING:'TXT_FASTER'");
	Send(0x114, Words(5, 0), Item(0x52A));
	Check("scroll: rate 0 is TXT_SLOWEST on 0x672", Text_Of(0x672) == u"MISSING:'TXT_SLOWEST'");
	Send(0x114, Words(5, 2), Item(0x52B));
	Check("scroll: detail 2 is TXT_HIGH on 0x673", Text_Of(0x673) == u"MISSING:'TXT_HIGH'");
	Send(0x114, Words(5, 1), Item(0x50F));
	Check("scroll: difficulty 1 is TXT_NORMAL on 0x670", Text_Of(0x670) == u"MISSING:'TXT_NORMAL'");
	// Quirk: one past the speed table reads the rate table's first label.
	Send(0x114, Words(5, 7), Item(0x529));
	Check("scroll: speed 7 reads on, TXT_SLOWEST", Text_Of(0x671) == u"MISSING:'TXT_SLOWEST'");
	std::size_t const sent = W23dStage::Calls('S').size();
	if constexpr (Fixes::Enabled) {
		// FIX GameControlsLabelBound: past the last table nothing is sent
		// (the executable reads a wild label pointer).
		Send(0x114, Words(5, 3), Item(0x50F));
		Check("scroll: difficulty 3 is past the labels, nothing", W23dStage::Calls('S').size() == sent);
	}
	Send(0x114, Words(4, 1), Item(0x529));
	Check("scroll: not a thumb drag, nothing", W23dStage::Calls('S').size() == sent);
	Send(0x114, Words(5, 1), Item(0x601));
	Check("scroll: another control, nothing", W23dStage::Calls('S').size() == sent);
	Game::IsActive = true;
	Send(0x114, Words(5, 1), Item(0x50F));
	Check("scroll: no difficulty in a game", W23dStage::Calls('S').size() == sent);
	Game::IsActive = false;
	W23dStage::Remove();
}

void Options()
{
	GameOptionsClass & options = GameOptionsClass::Instance;
	options.GameSpeed = 2;
	options.ScrollRate = 1;
	options.DetailLevel = 1;
	options.UnitActionLines = true;
	options.ShowHidden = false;
	options.Tooltips = true;
	options.Difficulty = 2;
}

void TestPrepare()
{
	SessionClass & session = SessionClass::Instance;
	Options();

	// A campaign without speed control, outside a game: the speed hidden,
	// the difficulty prepared.
	W23dStage::Install();
	session.GameMode = 0;
	session.MultiplayerObserver = 0;
	Game::SpeedControl = false;
	Game::IsActive = false;
	Check("prepare: answers 0", Send(0x497, 0) == 0);
	CheckList("prepare: campaign", Logged(), {
		"W 529 0", "W 714 0", "W 671 0",
		"S 52a 4ac 0 0", "S 52a 406 1 393216", "S 52a 405 1 5",
		"S 52b 4ac 0 0", "S 52b 406 1 131072", "S 52b 405 1 1",
		"S 601 f1 1 0", "S 604 f1 0 0", "S 602 f1 1 0",
		"S 50f 4ac 0 0", "S 50f 406 1 131072", "S 50f 405 1 2",
	});
	W23dStage::Remove();

	// A network game being played by an observer: the speed prepared, then
	// hidden twice; the sound button enabled as the device allows (none).
	W23dStage::Install();
	session.GameMode = 3;
	session.MultiplayerObserver = 1;
	Game::IsActive = true;
	Audio::Device = nullptr;
	Send(0x497, 0);
	CheckList("prepare: observer", Logged(), {
		"S 529 4ac 0 0", "S 529 406 1 393216", "S 529 405 1 4",
		"W 529 0", "W 714 0", "W 671 0", "W 529 0", "W 714 0", "W 671 0",
		"S 52a 4ac 0 0", "S 52a 406 1 393216", "S 52a 405 1 5",
		"S 52b 4ac 0 0", "S 52b 406 1 131072", "S 52b 405 1 1",
		"S 601 f1 1 0", "S 604 f1 0 0", "S 602 f1 1 0",
		"E 52d 0",
	});
	W23dStage::Remove();

	// A campaign with speed control: the speed prepared.
	W23dStage::Install();
	session.GameMode = 0;
	session.MultiplayerObserver = 0;
	Game::SpeedControl = true;
	Game::IsActive = false;
	GameOptionsClass::Instance.GameSpeed = 6;
	Send(0x497, 0);
	std::vector<std::string> const got = Logged();
	Check("prepare: speed control, the speed slider at 0", got.size() > 3 && got[0] == "S 529 4ac 0 0"
		&& got[2] == "S 529 405 1 0");
	W23dStage::Remove();
	Game::SpeedControl = false;
	Game::IsActive = false;
	session.GameMode = 0;
}

} // namespace

int main()
{
	// A loaded table without labels (kept to the end).
	StringTable::Labels = new CSFLabel[1];
	StringTable::LabelCount = 0;
	StringTable::ValueCount = 0;
	StringTable::IsLoaded = true;
	TestCommand();
	TestScroll();
	TestPrepare();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w23d_gamecontrols: all passed\n");
	return 0;
}
