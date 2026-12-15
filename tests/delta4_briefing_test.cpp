// Library Delta 4 (Phobos 0.4): the briefing at a campaign mission's
// start. ShowBriefing= from the map's [Basic] (first) or its missionmd.ini
// section, RA2MD.INI [Phobos] ShowBriefing=no turning it off;
// BriefingTheme= from the map, missionmd.ini, then the player's side in
// the rules; the resume button's label (GUI:Resume, through message 0x4B2)
// and status bar text (STT:BriefingButtonReturn) only while the startup
// briefing shows. The dialog and the theme are watched; the hooks in
// Start_Scenario, RestateDialog::Procedure and
// OwnerDraw::GetTooltipStringLabel are checked by the code review.

#include "w10a_world.h"

#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "platform/window.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"

#include <cstdint>
#include <cstdio>
#include <string>

using namespace W10a;

namespace Library {
namespace Delta4 {
extern void (*Briefing_Runner)();
extern void (*Briefing_Theme)(char const *);
} // namespace Delta4
} // namespace Library

namespace {

int runs = 0;
std::string theme;
std::string tooltip;
int labelled = 0;
void * const Dialog = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0xB41E));

void Runner()
{
	++runs;
	char const * const own = Library::Delta4::Briefing_Tooltip(0x10C, 0x423);
	tooltip = own != nullptr ? own : "";
	Library::Delta4::Briefing_Labels(Dialog);
}

void Theme(char const * name)
{
	theme = name;
}

void * ItemHandler(void * dialog, int id)
{
	return dialog == Dialog ? reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id)) : nullptr;
}

std::intptr_t SendHandler(void * window, unsigned message, std::uintptr_t, std::intptr_t)
{
	if (window == reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + 0x423)) && message == 0x4B2) {
		++labelled;
	}
	return 0;
}

} // namespace

int main()
{
	static World world;
	Library::Delta4::Briefing_Runner = Runner;
	Library::Delta4::Briefing_Theme = Theme;
	Platform::DialogItemHandler = ItemHandler;
	Platform::SendMessageHandler = SendHandler;
	SessionClass::Instance.GameMode = 0;
	SideClass & side = *new SideClass("D4BRSIDE"); // kept
	ScenarioClass::Instance->PlayerSideIndex = SideClass::Array.FindItemIndex(&side);
	CCINIClass rules;
	rules.WriteString("D4BRSIDE", "BriefingTheme", "SIDETHEME");
	CCINIClass * const savedRules = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;

	CCINIClass map;
	CCINIClass mission;
	auto const start = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Delta4::Read_Briefing_Map(&map);
		Library::Delta4::Read_Briefing_Mission(&mission, "D4BR01.MAP");
		runs = 0;
		labelled = 0;
		theme.clear();
		tooltip.clear();
		return Library::Delta4::Startup_Briefing();
	};

	mission.WriteString("D4BR01.MAP", "ShowBriefing", "yes");
	Check("delta3: none", !start(Library::Id::Delta3) && runs == 0);
	Check("missionmd ShowBriefing=yes: shown", start(Library::Id::Delta4) && runs == 1);
	Check("the side's theme without the map's or missionmd's", theme == "SIDETHEME");
	Check("while shown: the resume button's labels", tooltip == "STT:BriefingButtonReturn" && labelled == 1);
	Check("after: gamemd's labels", Library::Delta4::Briefing_Tooltip(0x10C, 0x423) == nullptr);
	Library::Delta4::Briefing_Labels(Dialog);
	CheckIs("after: the button left", labelled, 1);

	mission.WriteString("D4BR01.MAP", "BriefingTheme", "MISTHEME");
	start(Library::Id::Delta4);
	Check("missionmd's theme over the side's", theme == "MISTHEME");
	map.WriteString("Basic", "BriefingTheme", "MAPTHEME");
	start(Library::Id::Delta4);
	Check("the map's theme first", theme == "MAPTHEME");

	map.WriteString("Basic", "ShowBriefing", "no");
	Check("the map's ShowBriefing=no over missionmd's yes", !start(Library::Id::Delta4) && runs == 0);
	map.WriteString("Basic", "ShowBriefing", "yes");
	mission.WriteString("D4BR01.MAP", "ShowBriefing", "no");
	Check("the map's yes over missionmd's no", start(Library::Id::Delta4) && runs == 1);

	CCINIClass::INI_RA2MD.WriteString("Phobos", "ShowBriefing", "no");
	Check("RA2MD.INI ShowBriefing=no: none", !start(Library::Id::Delta4) && runs == 0);
	CCINIClass::INI_RA2MD.WriteString("Phobos", "ShowBriefing", "yes");
	SessionClass::Instance.GameMode = 1;
	Check("not a campaign: none", !start(Library::Id::Delta4) && runs == 0);
	SessionClass::Instance.GameMode = 0;

	CCINIClass plain;
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Library::Delta4::Read_Briefing_Map(&plain);
	runs = 0;
	Check("a map without missionmd's entry: none", !Library::Delta4::Startup_Briefing() && runs == 0);

	Library::Clear();
	CCINIClass::INI_Rules = savedRules;
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
