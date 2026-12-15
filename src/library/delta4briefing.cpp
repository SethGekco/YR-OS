// Library Delta 4 (Phobos 0.4): the briefing shown when a campaign mission
// starts (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// ShowBriefing= in the map's [Basic] (first) or its missionmd.ini section;
// RA2MD.INI [Phobos] ShowBriefing=no turns it off for the player.
// BriefingTheme= from the map's [Basic], its missionmd.ini section or the
// player's side in the rules (in that order) plays while it shows; without
// one the loading theme goes on. uimd.ini [UISettings]
// ShowBriefingResumeButtonLabel= (GUI:Resume) and
// ShowBriefingResumeButtonStatusLabel= (STT:BriefingButtonReturn) are the
// resume button's text and its status bar text then.
//
// Startup_Briefing (Start_Scenario, after the screen is set up and before
// the elapsed timer starts and the mission's theme is queued) runs
// gamemd's briefing dialog (RestateDialog::Run: the missionmd.ini
// Briefing= text); Briefing_Labels (RestateDialog::Procedure on 0x497)
// and Briefing_Tooltip (OwnerDraw::GetTooltipStringLabel) give its
// labels. Modelled: the timer starts after the briefing, so the par time
// does not count it.

#include "library/delta4.h"

#include "file/ccfileclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "platform/dialogcontrol.h"
#include "platform/window.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "ui/specialdialog.h"

#include <cstdint>
#include <string>

namespace Library {
namespace Delta4 {

namespace {

int const BriefingDialog = 0x10C;
int const ResumeButton = 0x423;

int mapShow = -1;     // [Basic] ShowBriefing= (-1 not given)
int missionShow = -1; // missionmd.ini ShowBriefing=
std::string mapTheme;
std::string missionTheme;
bool uiRead = false;
std::string resumeLabel = "GUI:Resume";
std::string resumeStatus = "STT:BriefingButtonReturn";
bool startup = false; // the startup briefing showing

int Read_Show(INIClass & ini, char const * section)
{
	return ini.Exists(section, "ShowBriefing") ? (ini.ReadBool(section, "ShowBriefing", false) ? 1 : 0) : -1;
}

std::string Read_Name(INIClass & ini, char const * section, char const * key)
{
	char value[0x40] = {};
	ini.ReadString(section, key, "", value, sizeof(value));
	return value;
}

void Ensure_UI()
{
	if (uiRead) {
		return;
	}
	uiRead = true;
	CCINIClass ui;
	CCFileClass file("UIMD.INI");
	if (file.Exists(false)) {
		ui.ReadCCFile(&file, false, false);
	}
	std::string const label = Read_Name(ui, "UISettings", "ShowBriefingResumeButtonLabel");
	if (!label.empty()) {
		resumeLabel = label;
	}
	std::string const status = Read_Name(ui, "UISettings", "ShowBriefingResumeButtonStatusLabel");
	if (!status.empty()) {
		resumeStatus = status;
	}
}

std::string Side_Theme()
{
	ScenarioClass const * const scenario = ScenarioClass::Instance;
	CCINIClass * const rules = CCINIClass::INI_Rules;
	if (scenario == nullptr || rules == nullptr) {
		return std::string();
	}
	int const side = scenario->PlayerSideIndex;
	if (side < 0 || side >= SideClass::Array.Count || SideClass::Array.Items[side] == nullptr) {
		return std::string();
	}
	return Read_Name(*rules, SideClass::Array.Items[side]->ID, "BriefingTheme");
}

void Run_Dialog()
{
	RestateDialog::Run(ScenarioClass::Instance);
}

void Play_Theme(char const * name)
{
	int const index = ThemeClass::Instance.FindIndex(name);
	if (index != -1) {
		ThemeClass::Instance.Play(index);
	}
}

} // namespace

// The dialog and the theme (a test may watch them).
void (*Briefing_Runner)() = &Run_Dialog;
void (*Briefing_Theme)(char const *) = &Play_Theme;

void Read_Briefing_Map(INIClass * map)
{
	mapShow = -1;
	missionShow = -1;
	mapTheme.clear();
	missionTheme.clear();
	if (!In_Series() || map == nullptr) {
		return;
	}
	mapShow = Read_Show(*map, "Basic");
	mapTheme = Read_Name(*map, "Basic", "BriefingTheme");
}

void Read_Briefing_Mission(INIClass * mission, char const * section)
{
	if (!In_Series() || mission == nullptr || section == nullptr) {
		return;
	}
	missionShow = Read_Show(*mission, section);
	missionTheme = Read_Name(*mission, section, "BriefingTheme");
}

bool Startup_Briefing()
{
	if (!In_Series() || SessionClass::Instance.GameMode != 0) {
		return false;
	}
	int const show = mapShow != -1 ? mapShow : missionShow;
	if (show != 1 || !CCINIClass::INI_RA2MD.ReadBool("Phobos", "ShowBriefing", true)) {
		return false;
	}
	Ensure_UI();
	std::string const theme = !mapTheme.empty() ? mapTheme : !missionTheme.empty() ? missionTheme : Side_Theme();
	if (!theme.empty()) {
		Briefing_Theme(theme.c_str());
	}
	startup = true;
	Briefing_Runner();
	startup = false;
	return true;
}

void Briefing_Labels(void * dialog)
{
	if (!In_Series() || !startup || dialog == nullptr) {
		return;
	}
	WideChar const * const text = StringTable::LoadString(resumeLabel.c_str(), nullptr, nullptr, 0);
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, ResumeButton), 0x4B2, 0,
		reinterpret_cast<std::intptr_t>(text));
}

char const * Briefing_Tooltip(int dialog, int control)
{
	if (!In_Series() || !startup || dialog != BriefingDialog || control != ResumeButton) {
		return nullptr;
	}
	return resumeStatus.c_str();
}

void Reset_Briefing()
{
	mapShow = -1;
	missionShow = -1;
	mapTheme.clear();
	missionTheme.clear();
	uiRead = false;
	resumeLabel = "GUI:Resume";
	resumeStatus = "STT:BriefingButtonReturn";
	startup = false;
}

} // namespace Delta4
} // namespace Library
