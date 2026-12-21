// The team, sidebar, planning, selection, bookmark and debug commands of
// command/commands.h (wave 19b, middle range): their constructors, INI
// names, the texts the options dialog shows, their own modifier slots,
// deletion through the base, and what Execute does, on the wave 10a world.
// Expected values by hand from the disassembly. The string table holds
// TXT_CREATE_TEAM and its description (formatted with the team number);
// every other label gives its own "missing" text, asked of the table again
// here. The five selection commands of UICmnds.cpp are real (wave 20a):
// their effects are checked.
//
// Not covered: the placement the structure and defense tabs start when
// the followed building has a factory (HouseClass::BeginPlacement, tested
// with the house), the placement cursor moved by the view jumps while a
// building is being placed (DisplayClass::SetCursorPos), and the message
// of the sync switch (no font: MessageListClass::AddMessage answers null).
// VERIFIES 0x535C00
// VERIFIES 0x535CD0
// VERIFIES 0x535C20
// VERIFIES 0x535C40
// VERIFIES 0x535C70
// VERIFIES 0x535C90
// VERIFIES 0x535CC0
// VERIFIES 0x535FC0
// VERIFIES 0x536090
// VERIFIES 0x535FE0
// VERIFIES 0x536000
// VERIFIES 0x536030
// VERIFIES 0x536050
// VERIFIES 0x536080
// VERIFIES 0x5360B0
// VERIFIES 0x536180
// VERIFIES 0x5360D0
// VERIFIES 0x5360F0
// VERIFIES 0x536120
// VERIFIES 0x536140
// VERIFIES 0x536170
// VERIFIES 0x5361A0
// VERIFIES 0x536270
// VERIFIES 0x5361C0
// VERIFIES 0x5361E0
// VERIFIES 0x536210
// VERIFIES 0x536230
// VERIFIES 0x536260
// VERIFIES 0x5383C0
// VERIFIES 0x535D20
// VERIFIES 0x535D30
// VERIFIES 0x535D50
// VERIFIES 0x535D70
// VERIFIES 0x535D90
// VERIFIES 0x5383E0
// VERIFIES 0x535DE0
// VERIFIES 0x535DF0
// VERIFIES 0x535E10
// VERIFIES 0x535E30
// VERIFIES 0x535E50
// VERIFIES 0x538420
// VERIFIES 0x535EA0
// VERIFIES 0x535EB0
// VERIFIES 0x535ED0
// VERIFIES 0x535EF0
// VERIFIES 0x535F10
// VERIFIES 0x538400
// VERIFIES 0x535F30
// VERIFIES 0x535F40
// VERIFIES 0x535F60
// VERIFIES 0x535F80
// VERIFIES 0x535FA0
// VERIFIES 0x538320
// VERIFIES 0x5366A0
// VERIFIES 0x5366B0
// VERIFIES 0x5366D0
// VERIFIES 0x5366F0
// VERIFIES 0x536710
// VERIFIES 0x536730
// VERIFIES 0x536740
// VERIFIES 0x536750
// VERIFIES 0x538340
// VERIFIES 0x536770
// VERIFIES 0x536780
// VERIFIES 0x5367A0
// VERIFIES 0x5367C0
// VERIFIES 0x5367E0
// VERIFIES 0x5367F0
// VERIFIES 0x538360
// VERIFIES 0x536810
// VERIFIES 0x536820
// VERIFIES 0x536840
// VERIFIES 0x536860
// VERIFIES 0x536880
// VERIFIES 0x536890
// VERIFIES 0x5368A0
// VERIFIES 0x5368B0
// VERIFIES 0x538380
// VERIFIES 0x5368D0
// VERIFIES 0x5368E0
// VERIFIES 0x536900
// VERIFIES 0x536920
// VERIFIES 0x536940
// VERIFIES 0x536950
// VERIFIES 0x5383A0
// VERIFIES 0x536970
// VERIFIES 0x536980
// VERIFIES 0x5369A0
// VERIFIES 0x5369C0
// VERIFIES 0x5369E0
// VERIFIES 0x5369F0
// VERIFIES 0x538180
// VERIFIES 0x537030
// VERIFIES 0x537040
// VERIFIES 0x537060
// VERIFIES 0x537080
// VERIFIES 0x5370A0
// VERIFIES 0x538120
// VERIFIES 0x537140
// VERIFIES 0x537150
// VERIFIES 0x537170
// VERIFIES 0x537190
// VERIFIES 0x5371B0
// VERIFIES 0x538140
// VERIFIES 0x5371D0
// VERIFIES 0x5371E0
// VERIFIES 0x537200
// VERIFIES 0x537220
// VERIFIES 0x537240
// VERIFIES 0x538100
// VERIFIES 0x537260
// VERIFIES 0x537270
// VERIFIES 0x537290
// VERIFIES 0x5372B0
// VERIFIES 0x5372D0
// VERIFIES 0x538000
// VERIFIES 0x5372E0
// VERIFIES 0x5372F0
// VERIFIES 0x537310
// VERIFIES 0x537330
// VERIFIES 0x537350
// VERIFIES 0x538020
// VERIFIES 0x5373D0
// VERIFIES 0x5373E0
// VERIFIES 0x537400
// VERIFIES 0x537420
// VERIFIES 0x537440
// VERIFIES 0x538040
// VERIFIES 0x5374C0
// VERIFIES 0x5374D0
// VERIFIES 0x5374F0
// VERIFIES 0x537510
// VERIFIES 0x537530
// VERIFIES 0x538060
// VERIFIES 0x5375B0
// VERIFIES 0x5375C0
// VERIFIES 0x5375E0
// VERIFIES 0x537600
// VERIFIES 0x537620
// VERIFIES 0x538080
// VERIFIES 0x5376A0
// VERIFIES 0x5376B0
// VERIFIES 0x5376D0
// VERIFIES 0x5376F0
// VERIFIES 0x537710
// VERIFIES 0x5380A0
// VERIFIES 0x537760
// VERIFIES 0x537770
// VERIFIES 0x537790
// VERIFIES 0x5377B0
// VERIFIES 0x5377D0
// VERIFIES 0x5380C0
// VERIFIES 0x537820
// VERIFIES 0x537830
// VERIFIES 0x537850
// VERIFIES 0x537870
// VERIFIES 0x537890
// VERIFIES 0x5380E0
// VERIFIES 0x5378E0
// VERIFIES 0x5378F0
// VERIFIES 0x537910
// VERIFIES 0x537930
// VERIFIES 0x537950
// VERIFIES 0x537FE0
// VERIFIES 0x5379A0
// VERIFIES 0x5379B0
// VERIFIES 0x5379D0
// VERIFIES 0x5379F0
// VERIFIES 0x537A10
// VERIFIES 0x537FA0
// VERIFIES 0x537A50
// VERIFIES 0x537A70
// VERIFIES 0x537A60
// VERIFIES 0x537A80
// VERIFIES 0x537A90
// VERIFIES 0x537FC0
// VERIFIES 0x537AB0
// VERIFIES 0x537AD0
// VERIFIES 0x537AC0
// VERIFIES 0x537AE0
// VERIFIES 0x537AF0
// VERIFIES 0x537DD0
// VERIFIES 0x538460
// VERIFIES 0x537DE0
// VERIFIES 0x537DF0
// VERIFIES 0x537E10
// VERIFIES 0x537E30
// VERIFIES 0x537E50
// VERIFIES 0x537E70
// VERIFIES 0x538480
// VERIFIES 0x537E80
// VERIFIES 0x537E90
// VERIFIES 0x537EB0
// VERIFIES 0x537ED0
// VERIFIES 0x537EF0
// VERIFIES 0x537F10
#include "w10a_world.h"

#include "audio/vocclass.h"
#include "command/commands.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "game/globals.h"
#include "game/synclog.h"
#include "game/typeselecting.h"
#include "game/uicommands.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "planning/planningtokenclass.h"
#include "platform/time.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "techno/technoclass.h"
#include "text/stringtable.h"
#include "ui/tooltipmanager.h"
#include "ui/wwmouseclass.h"

#include <cstring>
#include <string>
#include <vector>

using namespace W10a;

namespace {

World * world = nullptr;
HouseClass * player = nullptr;

// The string table: the two texts of CreateTeamCommandClass, sorted.
void Load_Strings()
{
	static char const * const labels[2] = {"TXT_CREATE_TEAM", "TXT_CREATE_TEAM_DESC"};
	static char16_t const * const texts[2] = {u"Create team %d", u"Team %d from the selection"};
	StringTable::Labels = new CSFLabel[2]{};
	StringTable::Values = new WideChar *[2];
	StringTable::ExtraValues = new char *[2];
	for (int i = 0; i < 2; ++i) {
		std::strcpy(StringTable::Labels[i].Name, labels[i]);
		StringTable::Labels[i].NumValues = 1;
		StringTable::Labels[i].FirstValueIndex = i;
		std::size_t length = 0;
		while (texts[i][length] != 0) {
			++length;
		}
		StringTable::Values[i] = new WideChar[length + 1];
		for (std::size_t c = 0; c <= length; ++c) {
			StringTable::Values[i][c] = texts[i][c];
		}
		StringTable::ExtraValues[i] = nullptr;
	}
	StringTable::LabelCount = 2;
	StringTable::ValueCount = 2;
	StringTable::IsLoaded = true;
}

bool Equal(WideChar const * text, char16_t const * expected)
{
	if (text == nullptr) {
		return false;
	}
	for (int i = 0;; ++i) {
		if (text[i] != expected[i]) {
			return false;
		}
		if (text[i] == 0) {
			return true;
		}
	}
}

// The text the table gives `label` (a "missing" text for every label but
// the two loaded).
bool Same(WideChar const * text, char const * label)
{
	WideChar const * const expected = StringTable::LoadString(label, nullptr, "", 0);
	return expected != nullptr && Equal(text, expected);
}

void CheckLabels(CommandClass const & command, std::string const & prefix, char const * name, char const * label,
	char const * category, char const * description)
{
	Check((prefix + ": name").c_str(), command.GetName() != nullptr && std::strcmp(command.GetName(), name) == 0);
	Check((prefix + ": UI name").c_str(), Same(command.GetUIName(), label));
	Check((prefix + ": category").c_str(), Same(command.GetUICategory(), category));
	Check((prefix + ": description").c_str(), Same(command.GetUIDescription(), description));
}

bool BaseSlots(CommandClass const & command)
{
	return !command.PreventCombinationOverride(0) && !command.PreventCombinationOverride(0x700)
		&& command.ExtraTriggerCondition(0) && !command.ExtraTriggerCondition(0x800) && !command.CheckLoop55E020(0);
}

// The names, texts and CommandClass's slots 5 to 7 of a command without
// fields, and its deletion through the base.
template<class Command>
void CheckTexts(char const * what, char const * name, char const * label, char const * category,
	char const * description)
{
	Command command;
	CommandClass const & base = command;
	std::string const prefix = what;
	CheckLabels(base, prefix, name, label, category, description);
	Check((prefix + ": CommandClass's slots").c_str(), BaseSlots(base));
	CommandClass * const made = new Command;
	delete made;
}

// The same for a command with slots of its own (checked separately).
template<class Command>
void CheckOwnTexts(char const * what, char const * name, char const * label, char const * category,
	char const * description)
{
	Command command;
	CheckLabels(command, what, name, label, category, description);
	CommandClass * const made = new Command;
	delete made;
}

void TestTexts()
{
	CheckTexts<SetStructureTabCommandClass>("structure tab", "StructureTab", "TXT_STRUCTURE_TAB", "TXT_INTERFACE",
		"TXT_STRUCTURE_TAB_DESC");
	CheckTexts<SetDefenseTabCommandClass>("defense tab", "DefenseTab", "TXT_DEFENSE_TAB", "TXT_INTERFACE",
		"TXT_DEFENSE_TAB_DESC");
	CheckTexts<SetInfantryTabCommandClass>("infantry tab", "InfantryTab", "TXT_INFANTRY_TAB", "TXT_INTERFACE",
		"TXT_INFANTRY_TAB_DESC");
	CheckTexts<SetUnitTabCommandClass>("unit tab", "UnitTab", "TXT_UNIT_TAB", "TXT_INTERFACE", "TXT_UNIT_TAB_DESC");
	CheckTexts<BeaconPlacementCommandClass>("beacon", "PlaceBeacon", "TXT_PLACE_BEACON", "TXT_INTERFACE",
		"TXT_PLACE_BEACON_DESC");
	CheckTexts<SidebarUpCommandClass>("sidebar up", "SidebarUp", "TXT_SIDEBAR_UP", "TXT_INTERFACE",
		"TXT_SIDEBAR_UP_DESC");
	CheckTexts<SidebarDownCommandClass>("sidebar down", "SidebarDown", "TXT_SIDEBAR_DOWN", "TXT_INTERFACE",
		"TXT_SIDEBAR_DOWN_DESC");
	CheckTexts<OptionsCommandClass>("options", "Options", "TXT_OPTIONS", "TXT_INTERFACE", "TXT_OPTIONS_DESC");
	CheckTexts<View1CommandClass>("view 1", "View1", "TXT_VIEW_BOOKMARK1", "TXT_INTERFACE", "TXT_VIEW_BOOKMARK1_DESC");
	CheckTexts<View2CommandClass>("view 2", "View2", "TXT_VIEW_BOOKMARK2", "TXT_INTERFACE", "TXT_VIEW_BOOKMARK2_DESC");
	CheckTexts<View3CommandClass>("view 3", "View3", "TXT_VIEW_BOOKMARK3", "TXT_INTERFACE", "TXT_VIEW_BOOKMARK3_DESC");
	CheckTexts<View4CommandClass>("view 4", "View4", "TXT_VIEW_BOOKMARK4", "TXT_INTERFACE", "TXT_VIEW_BOOKMARK4_DESC");
	CheckTexts<SetView1CommandClass>("set view 1", "SetView1", "TXT_SET_BOOKMARK1", "TXT_INTERFACE",
		"TXT_SET_BOOKMARK1_DESC");
	CheckTexts<SetView2CommandClass>("set view 2", "SetView2", "TXT_SET_BOOKMARK2", "TXT_INTERFACE",
		"TXT_SET_BOOKMARK2_DESC");
	CheckTexts<SetView3CommandClass>("set view 3", "SetView3", "TXT_SET_BOOKMARK3", "TXT_INTERFACE",
		"TXT_SET_BOOKMARK3_DESC");
	CheckTexts<SetView4CommandClass>("set view 4", "SetView4", "TXT_SET_BOOKMARK4", "TXT_INTERFACE",
		"TXT_SET_BOOKMARK4_DESC");
	CheckTexts<FollowCommandClass>("follow", "Follow", "TXT_FOLLOW", "TXT_INTERFACE", "TXT_FOLLOW_DESC");
	CheckTexts<PageUserCommandClass>("page user", "PageUser", "TXT_PAGEUSER", "TXT_INTERFACE", "TXT_PAGEUSER_DESC");
	CheckTexts<CursorPositionCommandClass>("cursor", "CursorCheat", "GUI:CursorCheat", "GUI:Debug", "DESC:CursorCheat");
	CheckOwnTexts<PlanningModeCommandClass>("planning", "PlanningMode", "Cmnd:PlanningMode", "TXT_CONTROL",
		"Cmnd:PlanningModeDesc");
	CheckOwnTexts<CombatantSelectCommandClass>("combatants", "CombatantSelect", "Cmnd:CombatantSelect",
		"TXT_SELECTION", "Cmnd:CombatantSelectDesc");
	CheckOwnTexts<TypeSelectCommandClass>("type select", "TypeSelect", "Cmnd:TypeSelect", "TXT_SELECTION",
		"Cmnd:TypeSelectDesc");
	CheckOwnTexts<HealthNavCommandClass>("health", "HealthNav", "Cmnd:HealthNavigation", "TXT_SELECTION",
		"Cmnd:HealthNavigationDesc");
	CheckOwnTexts<VeterancyNavCommandClass>("veterancy", "VeterancyNav", "Cmnd:VetNavigation", "TXT_SELECTION",
		"Cmnd:VetNavigationDesc");

	// The two debug commands answer constants of their own, not the table's.
	MultiplayerDebugCommandClass debug;
	CommandClass const & debugBase = debug;
	Check("mp debug: name", std::strcmp(debugBase.GetName(), "MultiplayerDebug") == 0);
	Check("mp debug: texts", Equal(debugBase.GetUIName(), u"Multiplayer debug info")
		&& Equal(debugBase.GetUICategory(), u"Debug")
		&& Equal(debugBase.GetUIDescription(), u"Turns multiplayer debug on or off."));
	Check("mp debug: CommandClass's slots", BaseSlots(debugBase));
	MultiplayerSyncCommandClass sync;
	CommandClass const & syncBase = sync;
	Check("mp sync: name", std::strcmp(syncBase.GetName(), "ExtraSyncChecking") == 0);
	Check("mp sync: texts", Equal(syncBase.GetUIName(), u"Game sync logging")
		&& Equal(syncBase.GetUICategory(), u"Debug")
		&& Equal(syncBase.GetUIDescription(), u"Turns extra game sync logging on or off."));
	Check("mp sync: CommandClass's slots", BaseSlots(syncBase));
	CommandClass * made = new MultiplayerDebugCommandClass;
	delete made;
	made = new MultiplayerSyncCommandClass;
	delete made;
	made = new DeleteCommandClass;
	Check("delete: made", std::strcmp(made->GetName(), "Delete") == 0);
	delete made;
}

// The modifier slots of the five commands that have their own.
void TestSlots()
{
	PlanningModeCommandClass planning;
	CommandClass const & p = planning;
	Check("planning: slot 5 with a modifier", !p.PreventCombinationOverride(0) && p.PreventCombinationOverride(0x100)
		&& p.PreventCombinationOverride(0x200) && p.PreventCombinationOverride(0x400)
		&& !p.PreventCombinationOverride(0x800) && !p.PreventCombinationOverride(0x8FF));
	Check("planning: slot 6 always", p.ExtraTriggerCondition(0) && p.ExtraTriggerCondition(0x800));
	Check("planning: slot 7 going down", p.CheckLoop55E020(0) && p.CheckLoop55E020(0x700) && !p.CheckLoop55E020(0x800));

	TypeSelectCommandClass type;
	CommandClass const & t = type;
	Check("type select: slot 5 with Shift", t.PreventCombinationOverride(0x100) && t.PreventCombinationOverride(0x1FF)
		&& !t.PreventCombinationOverride(0x200) && !t.PreventCombinationOverride(0x400));
	Check("type select: slot 6 always", t.ExtraTriggerCondition(0) && t.ExtraTriggerCondition(0x800));
	Check("type select: slot 7 going down", t.CheckLoop55E020(0) && !t.CheckLoop55E020(0x900));

	CombatantSelectCommandClass combatants;
	HealthNavCommandClass health;
	VeterancyNavCommandClass veterancy;
	for (CommandClass const * command : {static_cast<CommandClass const *>(&combatants),
			 static_cast<CommandClass const *>(&health), static_cast<CommandClass const *>(&veterancy)}) {
		Check("selection: slot 5 with Shift", command->PreventCombinationOverride(0x100)
			&& !command->PreventCombinationOverride(0x600) && !command->PreventCombinationOverride(0));
		Check("selection: slots 6 and 7 CommandClass's", command->ExtraTriggerCondition(0)
			&& !command->ExtraTriggerCondition(0x800) && !command->CheckLoop55E020(0));
	}
}

// A techno of the player's that selects and deselects itself as the real
// ones do (a foot of the kind Aircraft: no Unit or Infantry cast).
struct Member : FakeFoot
{
	Member() : FakeFoot(AbstractType::Aircraft) {}
	bool Select() override
	{
		this->IsSelected = true;
		ObjectClass * const self = this;
		ObjectClass::CurrentObjects.AddItem(self);
		return true;
	}
	void Deselect() override
	{
		this->IsSelected = false;
		ObjectClass * const self = this;
		int const index = ObjectClass::CurrentObjects.FindItemIndex(self);
		if (index >= 0) {
			ObjectClass::CurrentObjects.RemoveItem(index);
		}
	}
};

// The building a sidebar tab follows: its factory is asked for and none
// is found.
struct Tabbed : FakeTechno
{
	Tabbed() : FakeTechno(AbstractType::Building) {}
	BuildingClass * FindFactory(bool allowOccupied, bool requirePower) const override
	{
		++Asked;
		Flags = (allowOccupied ? 1 : 0) | (requirePower ? 2 : 0);
		return nullptr;
	}
	mutable int Asked = 0;
	mutable int Flags = -1;
};

Member * a = nullptr;
Member * b = nullptr;
Tabbed * tabbed = nullptr;

void Unselect_All()
{
	while (ObjectClass::CurrentObjects.Count != 0) {
		ObjectClass::CurrentObjects.Items[0]->Deselect();
	}
}

void TestTeams()
{
	// Names and texts: TXT_CREATE_TEAM and its description are in the
	// table, formatted with the number; the other labels are missing (no
	// %d in their text).
	CreateTeamCommandClass create(3);
	CommandClass const & base = create;
	CheckIs("create team: the number", create.Number, 3);
	Check("create team: name", std::strcmp(base.GetName(), "TeamCreate_3") == 0);
	Check("create team: UI name", Equal(base.GetUIName(), u"Create team 3"));
	Check("create team: category", Same(base.GetUICategory(), "TXT_TEAM"));
	Check("create team: description", Equal(base.GetUIDescription(), u"Team 3 from the selection"));
	Check("create team: CommandClass's slots", BaseSlots(base));

	// The buffers are shared: the next answer overwrites the last.
	SelectTeamCommandClass select(4);
	char const * const firstName = base.GetName();
	char const * const secondName = select.GetName();
	Check("team names: one buffer", firstName == secondName && std::strcmp(firstName, "TeamSelect_4") == 0);
	WideChar const * const firstText = base.GetUIName();
	WideChar const * const secondText = select.GetUIDescription();
	Check("team texts: one buffer", firstText == secondText && Same(secondText, "TXT_SELECT_TEAM_DESC"));
	CheckLabels(select, "select team", "TeamSelect_4", "TXT_SELECT_TEAM", "TXT_TEAM", "TXT_SELECT_TEAM_DESC");
	AddTeamCommandClass add(5);
	CheckLabels(add, "add team", "TeamAddSelect_5", "TXT_ADD_SELECT_TEAM", "TXT_TEAM", "TXT_ADD_SELECT_TEAM_DESC");
	CenterTeamCommandClass centre(5);
	CheckLabels(centre, "centre team", "TeamCenter_5", "TXT_CENTER_TEAM", "TXT_TEAM", "TXT_CENTER_TEAM_DESC");
	Check("team commands: CommandClass's slots", BaseSlots(select) && BaseSlots(add) && BaseSlots(centre));
	CommandClass * made = new CreateTeamCommandClass(1);
	delete made;
	made = new SelectTeamCommandClass(1);
	delete made;
	made = new AddTeamCommandClass(1);
	delete made;
	made = new CenterTeamCommandClass(1);
	delete made;

	// The actions, in a campaign (the player's house is in the player's
	// control). Team 3 is group 2.
	SessionClass::Instance.GameMode = 0;
	Unselect_All();
	a->Group = -1;
	b->Group = 2;
	a->Select();
	create.Execute(0);
	Check("create team: the selected joins, the old member leaves", a->Group == 2 && b->Group == -1);

	// Team 5 (group 4) added to the selection.
	b->Group = 4;
	add.Execute(0);
	Check("add team: b joins the selection", a->IsSelected && b->IsSelected && ObjectClass::CurrentObjects.Count == 2);

	// Team 3 selected: everything else deselected, the number noted.
	TechnoClass::TeamSelectTime = Platform_TimeGetTime() - 10000;
	TechnoClass::TeamSelectNumber = -1;
	select.Number = 3;
	select.Execute(0);
	Check("select team: only team 3", a->IsSelected && !b->IsSelected && ObjectClass::CurrentObjects.Count == 1);
	CheckIs("select team: the number noted", TechnoClass::TeamSelectNumber, 3);

	// The view on team 5: a (not of it) deselected first.
	centre.Execute(0);
	Check("centre team: only team 5", !a->IsSelected && b->IsSelected && ObjectClass::CurrentObjects.Count == 1);
	Unselect_All();
	a->Group = b->Group = -1;
}

void TestTabs()
{
	TabClass & sidebar = TabClass::Instance;
	int savedCounts[4];
	for (int i = 0; i < 4; ++i) {
		savedCounts[i] = sidebar.Tabs[i].CameoCount;
		sidebar.Tabs[i].CameoCount = 0;
	}
	int const savedActive = sidebar.ActiveTabIndex;
	sidebar.ActiveTabIndex = 0;
	DisplayClass::Instance.CurrentBuildingType = nullptr;
	TechnoClass::SidebarTabObjects[0] = nullptr;
	TechnoClass::SidebarTabObjects[1] = nullptr;

	SetInfantryTabCommandClass().Execute(0);
	SetUnitTabCommandClass().Execute(0);
	SetDefenseTabCommandClass().Execute(0);
	CheckIs("tabs: no cameos, no change", sidebar.ActiveTabIndex, 0);

	sidebar.Tabs[2].CameoCount = 1;
	SetInfantryTabCommandClass().Execute(0);
	CheckIs("infantry tab: shown", sidebar.ActiveTabIndex, 2);
	sidebar.Tabs[3].CameoCount = 1;
	SetUnitTabCommandClass().Execute(0);
	CheckIs("unit tab: shown", sidebar.ActiveTabIndex, 3);

	// The defense tab follows a building: its factory asked for (none, so
	// nothing is placed).
	sidebar.Tabs[1].CameoCount = 1;
	SetDefenseTabCommandClass().Execute(0);
	CheckIs("defense tab: shown", sidebar.ActiveTabIndex, 1);
	TechnoClass::SidebarTabObjects[1] = tabbed;
	SetDefenseTabCommandClass().Execute(0);
	Check("defense tab: the factory asked for, false, false", tabbed->Asked == 1 && tabbed->Flags == 0);
	Check("defense tab: no factory, nothing placed", DisplayClass::Instance.CurrentBuildingType == nullptr);
	// The structure tab without cameos: nothing, the building not asked.
	TechnoClass::SidebarTabObjects[0] = tabbed;
	SetStructureTabCommandClass().Execute(0);
	Check("structure tab: no cameos, nothing", sidebar.ActiveTabIndex == 1 && tabbed->Asked == 1);
	sidebar.Tabs[0].CameoCount = 1;
	SetStructureTabCommandClass().Execute(0);
	Check("structure tab: shown, the factory asked for", sidebar.ActiveTabIndex == 0 && tabbed->Asked == 2);
	TechnoClass::SidebarTabObjects[0] = nullptr;
	TechnoClass::SidebarTabObjects[1] = nullptr;

	// The strip showing scrolls.
	StripClass & strip = sidebar.Tabs[0];
	Unsorted::WSDialogCount = 0;
	strip.TopRowIndex = 0;
	strip.unknown_48 = 0;
	SidebarUpCommandClass().Execute(0);
	CheckIs("sidebar up: at the top, nothing", strip.unknown_48, 0);
	strip.TopRowIndex = 1;
	SidebarUpCommandClass().Execute(0);
	CheckIs("sidebar up: one row up", static_cast<int>(strip.unknown_48), -1);
	strip.CameoCount = 1000;
	SidebarDownCommandClass().Execute(0);
	SidebarDownCommandClass().Execute(0);
	CheckIs("sidebar down: two rows down", strip.unknown_48, 1);
	strip.TopRowIndex = 0;
	strip.unknown_48 = 0;

	for (int i = 0; i < 4; ++i) {
		sidebar.Tabs[i].CameoCount = savedCounts[i];
	}
	sidebar.SetTab(savedActive);
}

void ClearOut()
{
	EventClass::OutList.Count = 0;
	EventClass::OutList.Head = 0;
	EventClass::OutList.Tail = 0;
}

void TestModes()
{
	// Planning: in on the key, out on its release; the first tip each way.
	SessionClass::Instance.MultiplayerObserver = 0;
	PlanningNodeClass::PlanningModeActive = false;
	Planning::HintCounts[1] = 0;
	Planning::HintCounts[2] = 0;
	ClearOut();
	PlanningModeCommandClass planning;
	planning.Execute(0);
	Check("planning: entered, the key's tip", PlanningNodeClass::PlanningModeActive && Planning::HintCounts[1] == 1
		&& Planning::HintCounts[2] == 0);
	planning.Execute(0x800);
	Check("planning: left, the third tip", !PlanningNodeClass::PlanningModeActive && Planning::HintCounts[2] == 1);
	Check("planning: the plan committed", EventClass::OutList.Count == 1
		&& EventClass::OutList[0].Type == EventType::PlanCommit);
	ClearOut();

	// The beacon mode ends in a multiplayer game only (not in a campaign,
	// not in skirmish). SetPlaceBeaconMode(-1) toggles from RepairMode:
	// with it on, the beacon mode goes off.
	DisplayClass & display = DisplayClass::Instance;
	display.CurrentBuildingType = nullptr;
	BeaconPlacementCommandClass beacon;
	for (int mode : {0, 5}) {
		SessionClass::Instance.GameMode = mode;
		display.PlaceBeaconMode = true;
		display.RepairMode = true;
		beacon.Execute(0);
		Check("beacon: campaign or skirmish, nothing", display.PlaceBeaconMode && display.RepairMode);
	}
	{
		// LIBRARY Delta6 AllowBeaconHotKeyInSinglePlayer= (Phobos 0.5).
		CCINIClass ini;
		ini.WriteString("General", "AllowBeaconHotKeyInSinglePlayer", "yes");
		for (Library::Id id : {Library::Id::Delta5, Library::Id::Delta6}) {
			Library::Clear();
			Library::Select(id);
			Library::Read_General(&ini);
			for (int mode : {0, 5}) {
				SessionClass::Instance.GameMode = mode;
				display.PlaceBeaconMode = true;
				display.RepairMode = true; // the toggle reads it (gamemd's quirk)
				beacon.Execute(0);
				Check(id == Library::Id::Delta5 ? "delta5 AllowBeaconHotKeyInSinglePlayer=yes: nothing"
												: "delta6 AllowBeaconHotKeyInSinglePlayer=yes: the mode toggled off",
					display.PlaceBeaconMode == (id == Library::Id::Delta5));
			}
		}
		Library::Clear();
		display.PlaceBeaconMode = true;
		display.RepairMode = true;
	}
	SessionClass::Instance.GameMode = 3;
	beacon.Execute(0);
	Check("beacon: LAN, the mode ends", !display.PlaceBeaconMode);
	display.RepairMode = false;

	// Options: an Options event. PageUser: in an Internet game only.
	OptionsCommandClass().Execute(0);
	Check("options: an Options event", EventClass::OutList.Count == 1
		&& EventClass::OutList[0].Type == EventType::Options);
	ClearOut();
	PageUserCommandClass page;
	page.Execute(0);
	CheckIs("page user: LAN, nothing", EventClass::OutList.Count, 0);
	SessionClass::Instance.GameMode = 4;
	page.Execute(0);
	Check("page user: Internet, a PageUser event", EventClass::OutList.Count == 1
		&& EventClass::OutList[0].Type == EventType::PageUser);
	ClearOut();
	SessionClass::Instance.GameMode = 0;

	// The switches.
	Unsorted::EnableMPDebug = false;
	Unsorted::DrawMPDebugStats = false;
	MultiplayerDebugCommandClass debug;
	debug.Execute(0);
	Check("mp debug: off, nothing", !Unsorted::DrawMPDebugStats);
	Unsorted::EnableMPDebug = true;
	debug.Execute(0);
	Check("mp debug: the stats on", Unsorted::DrawMPDebugStats);
	debug.Execute(0);
	Check("mp debug: and off", !Unsorted::DrawMPDebugStats);
	Unsorted::EnableMPDebug = false;

	Game::EnableMPSyncDebug = false;
	MultiplayerSyncCommandClass sync;
	sync.Execute(0);
	Check("mp sync: on", Game::EnableMPSyncDebug);
	sync.Execute(0);
	Check("mp sync: off", !Game::EnableMPSyncDebug);

	ToolTipManager::DebugCellTips = false;
	CursorPositionCommandClass cursor;
	cursor.Execute(0);
	Check("cursor: on", ToolTipManager::DebugCellTips);
	cursor.Execute(0);
	Check("cursor: off", !ToolTipManager::DebugCellTips);
}

// The selection commands of UICmnds.cpp, real since wave 20a
// (game/typeselecting.cpp; their own test is w20a_nav_test): each command
// reaches its body with Shift from the key (bit 0x100 clear: the
// selection is dropped first). A selected non-techno object shows the
// drop; the world has no technos, so nothing else is selected.
void TestSelection()
{
	// No techno on the screen or on the map: the combatant selection finds
	// none to select (the whole map's walk asks each techno's type, which
	// the other tests' technos need not have).
	LentArray<TechnoClass *> noTechnos(TechnoClass::Array, nullptr, 0);
	int const drawn = TacticalClass::Instance->SelectableCount;
	TacticalClass::Instance->SelectableCount = 0;
	static FakeObject selected(AbstractType::Terrain); // static: objects stay listed
	auto Select = [] {
		if (!selected.IsSelected) {
			ObjectClass::CurrentObjects.AddItem(&selected);
			selected.IsSelected = true; // +0x83
		}
	};
	Select();
	Game::LastSelectionCommand = 0;
	CombatantSelectCommandClass().Execute(0x100);
	Check("combatants, Shift down: kept, the command noted", selected.IsSelected && Game::LastSelectionCommand == 1);
	CombatantSelectCommandClass().Execute(0);
	Check("combatants, Shift up: dropped", !selected.IsSelected && ObjectClass::CurrentObjects.Count == 0
		&& Game::LastSelectionCommand == 1);

	// The navigation after itself steps its band; Shift up drops the
	// selection there. An empty list leaves LastSelectionCommand 0.
	Game::DeleteCommandSelection();
	Game::CommandSelection = new DynamicVectorClass<ObjectClass *>;
	Select();
	Game::LastSelectionCommand = 3;
	Game::LastHealthLevel = 0;
	HealthNavCommandClass().Execute(0x1FF);
	Check("health, Shift down: band 1, kept", Game::LastHealthLevel == 1 && selected.IsSelected
		&& Game::LastSelectionCommand == 0);
	Game::LastSelectionCommand = 3;
	HealthNavCommandClass().Execute(0x400);
	Check("health, Shift up: band 2, dropped", Game::LastHealthLevel == 2 && !selected.IsSelected);
	Select();
	Game::LastSelectionCommand = 4;
	Game::LastVeterancyLevel = -1;
	VeterancyNavCommandClass().Execute(0x300);
	Check("veterancy, Shift down: rank 0, kept", Game::LastVeterancyLevel == 0 && selected.IsSelected
		&& Game::LastSelectionCommand == 0);
	Game::LastSelectionCommand = 4;
	VeterancyNavCommandClass().Execute(0);
	Check("veterancy, Shift up: rank 1, dropped", Game::LastVeterancyLevel == 1 && !selected.IsSelected);
	Game::DeleteCommandSelection();

	// Select by type: the key down notes it, up (at once) selects by type.
	Game::TypeSelecting = false;
	TypeSelectCommandClass().Execute(0x100);
	Check("type select: down", Game::TypeSelecting);
	TypeSelectCommandClass().Execute(0x900);
	Check("type select: up, the selection by type run", !Game::TypeSelecting && Game::LastSelectionCommand == 2);
	Game::LastSelectionCommand = 0;
	Game::LastHealthLevel = -1;
	Game::LastVeterancyLevel = -1;
	TacticalClass::Instance->SelectableCount = drawn;
}

bool ViewAt(Point2D const & expected)
{
	return world->Tactical.TacticalCoord1.X == expected.X && world->Tactical.TacticalCoord1.Y == expected.Y;
}

bool CellIs(CellStruct const & cell, CellStruct const & expected)
{
	return cell.X == expected.X && cell.Y == expected.Y;
}

void TestBookmarks()
{
	Unsorted::ArmageddonMode = true;
	ScenarioClass & scenario = world->Scenario;
	DisplayClass::Instance.CurrentBuildingType = nullptr;

	// View 1 on (5, 6), level 0: the centre (1408, 1664, 0), so
	// X = (42240 - 49920) / 256 = -30 and Y = (21120 + 24960) / 256 = 180.
	scenario.View1 = CellStruct{5, 6};
	world->Tactical.TacticalCoord1 = Point2D{-1, -1};
	View1CommandClass().Execute(0);
	Check("view 1: on (5, 6)", ViewAt(Point2D{-30, 180}));

	// The others, each against the jump asked by hand, level 2 under view 3.
	CellStruct const cells[3] = {{2, 9}, {10, 3}, {7, 7}};
	scenario.View2 = cells[0];
	scenario.View3 = cells[1];
	scenario.View4 = cells[2];
	world->At(10, 3).Level = 2;
	CommandClass * const views[3] = {new View2CommandClass, new View3CommandClass, new View4CommandClass};
	for (int i = 0; i < 3; ++i) {
		CoordStruct where{cells[i].X * 256 + 128, cells[i].Y * 256 + 128, 0};
		where.Z = MapClass::Instance.GetZPos(where);
		world->Tactical.SetTacticalPosition(&where);
		Point2D const expected = world->Tactical.TacticalCoord1;
		world->Tactical.TacticalCoord1 = Point2D{-1, -1};
		views[i]->Execute(0);
		Check(("view " + std::to_string(i + 2) + ": on its bookmark").c_str(), ViewAt(expected) && expected.X != -1);
		delete views[i];
	}
	world->At(10, 3).Level = 0;

	// The bookmarks set: the cell at the view's position, asked by hand.
	View1CommandClass().Execute(0);
	Point2D inView;
	world->Tactical.GetTacticalCoord1InView(&inView);
	CellStruct expected;
	world->Tactical.CoordsToCell(&expected, &inView);
	Check("set view: a cell to compare", !CellIs(expected, CellStruct{-7, -7}));
	CommandClass * const sets[4] = {new SetView1CommandClass, new SetView2CommandClass, new SetView3CommandClass,
		new SetView4CommandClass};
	CellStruct * const marks[4] = {&scenario.View1, &scenario.View2, &scenario.View3, &scenario.View4};
	for (int i = 0; i < 4; ++i) {
		for (CellStruct * mark : marks) {
			*mark = CellStruct{-7, -7};
		}
		sets[i]->Execute(0);
		bool othersKept = true;
		for (int j = 0; j < 4; ++j) {
			if (j != i && !CellIs(*marks[j], CellStruct{-7, -7})) {
				othersKept = false;
			}
		}
		Check(("set view " + std::to_string(i + 1) + ": its bookmark only").c_str(),
			CellIs(*marks[i], expected) && othersKept);
		delete sets[i];
	}
	Unsorted::ArmageddonMode = false;
}

void TestFollow()
{
	DisplayClass & display = DisplayClass::Instance;
	display.SetObjectToFollow(nullptr);
	Unselect_All();
	FollowCommandClass follow;
	follow.Execute(0);
	Check("follow: nothing selected, nothing followed", display.GetObjectToFollow() == nullptr && !display.FollowObject);
	a->Select();
	b->Select();
	follow.Execute(0);
	Check("follow: the first selected", display.GetObjectToFollow() == a && display.FollowObject);
	follow.Execute(0);
	Check("follow: again, stopped", display.GetObjectToFollow() == nullptr && !display.FollowObject);
	Unselect_All();
}

class TestMouse : public WWMouseClass
{
public:
	void ShowCursor() override {}
};

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	VocClass::VoicesEnabled = false;
	static TestMouse mouse;
	WWMouseClass::Instance = &mouse;
	DisplayClass::MouseShape = nullptr;
	DisplayClass::CursorShown = true; // the cursor calls change nothing
	Load_Strings();

	player = new HouseClass;
	player->ArrayIndex = 2;
	player->IsInPlayerControl = true;
	HouseClass::CurrentPlayer = player;
	// Made once and kept (TechnoClass's constructor lists each in
	// TechnoClass::Array, which the team commands walk).
	static Member first;
	static Member second;
	static Tabbed follower;
	for (TechnoClass * techno : {static_cast<TechnoClass *>(&first), static_cast<TechnoClass *>(&second),
			 static_cast<TechnoClass *>(&follower)}) {
		techno->Owner = player;
		techno->InLimbo = false;
		techno->Group = -1;
	}
	follower.InLimbo = true; // never a team member
	a = &first;
	b = &second;
	tabbed = &follower;

	TestTexts();
	TestSlots();
	TestTeams();
	TestTabs();
	TestModes();
	TestSelection();
	TestBookmarks();
	TestFollow();

	ObjectClass::CurrentObjects.Clear();
	HouseClass::CurrentPlayer = nullptr;
	WWMouseClass::Instance = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
