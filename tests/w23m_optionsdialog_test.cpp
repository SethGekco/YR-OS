// Wave 23b (middle range): Options_Dialog (game/optionsdialog.cpp), the
// game's options: the settings kept in OptionsBackup, dialog 0xD5 run
// until it answers, its controls applied, the network options (0xD7)
// when it answered 0x5CD and the options again, and at the end the
// settings saved (RA2MD.INI) with the game's activity given back. The
// dialogs are staged by W23dStage (a network game's wait is only the
// message pump) in the test's own directory (w23m_optionsdialog.d); their
// procedures are not converted (pending, no marker). The controls are
// applied and the session's settings read for real (Apply_Options_Dialog
// and SessionClass::Read_Settings, converted by other ranges): the sliders
// answer 0 and the rules INI is empty. Expected values by hand from the
// disassembly.
// VERIFIES 0x55F970
// VERIFIES 0x55FC80
#include "w24u_b_standins.h" // the input manager the game always has (FIX UIFocusNoInputManager)
#include "w24u_mode_standins.h" // a game mode, which the game always has (FIX SessionOptionsNoMode)
#include "w23d_stage.h"

#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "game/optionsdialog.h"
#include "ini/cciniclass.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <sys/stat.h>
#include <unistd.h>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

bool ActiveSeen = true;
int BackupSpeed = -1;
int Rounds = 0;
std::size_t Answered = 0; // the dialogs answered so far

} // namespace

int main()
{
	mkdir("w23m_optionsdialog.d", 0755);
	if (chdir("w23m_optionsdialog.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	// The initializer: OptionsBackup is a default GameOptionsClass.
	GameOptionsClass const fresh;
	Check("backup: made as a GameOptionsClass", OptionsBackup.GameSpeed == fresh.GameSpeed
		&& OptionsBackup.ScrollRate == fresh.ScrollRate && OptionsBackup.Tooltips == fresh.Tooltips);

	SessionClass::Instance.GameMode = 3;
	Game::InMainLoop = true;
	Game::IsActive = true;
	GameOptionsClass::Instance.GameSpeed = 3;
	GameOptionsClass::Instance.ScrollRate = 5;
	// The controls are applied for real (Apply_Options_Dialog): the stage
	// answers every slider 0, so a detail level of 0 is no change (a change
	// would reset the lighting, which needs the game's palettes).
	GameOptionsClass::Instance.DetailLevel = 0;
	// The network options read the session's settings first (SessionClass::
	// Read_Settings, real): the countries from an empty rules INI.
	static CCINIClass rules;
	CCINIClass * const savedRules = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	RulesClass::Instance = new RulesClass;
	std::remove("RA2MD.INI");

	// Each dialog answered once, at its first pump (the lent input
	// manager's, w24u_b_standins.h, when it comes to the front).
	W23dStage::Install([](int) {
		++Rounds;
		std::size_t const dialogs = W23dStage::Opened.size();
		if (dialogs == Answered) {
			return;
		}
		Answered = dialogs;
		if (dialogs == 1) {
			ActiveSeen = Game::IsActive;
			BackupSpeed = OptionsBackup.GameSpeed;
			*W23dStage::Answer_Of() = 0x5CD; // the network options
		} else if (dialogs == 2) {
			*W23dStage::Answer_Of() = 1;     // the network dialog closed
		} else if (dialogs == 3) {
			*W23dStage::Answer_Of() = 0x5C1; // the options closed
		}
	});

	Options_Dialog();

	std::vector<unsigned> templates;
	std::vector<Platform::DialogProc> procs;
	for (W23dStage::Made const & made : W23dStage::Opened) {
		templates.push_back(made.Template);
		procs.push_back(made.Proc);
	}
	Check("dialogs: options, network, options", templates == std::vector<unsigned>{0xD5, 0xD7, 0xD5}
		&& Rounds == 12 && W23dStage::Destroyed.size() == 3); // with the lent pumps at each dialog's front and end
	Check("dialogs: their procedures", procs.size() == 3 && procs[0] == &Options_Dialog_Procedure
		&& procs[1] == &Options_Network_Dialog_Procedure && procs[2] == &Options_Dialog_Procedure);
	Check("the game inactive meanwhile, the settings kept first", !ActiveSeen && BackupSpeed == 3);
	Check("the game's activity given back", Game::IsActive);
	struct stat status;
	Check("the settings saved", stat("RA2MD.INI", &status) == 0);

	W23dStage::Remove();
	CCINIClass::INI_Rules = savedRules;
	Game::InMainLoop = false;
	std::remove("RA2MD.INI");
	if (chdir("..") != 0) {
		std::printf("FAIL no way back\n");
		return 1;
	}
	if (failures == 0) {
		std::printf("w23m_optionsdialog: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
