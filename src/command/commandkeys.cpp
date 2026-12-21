// The team, sidebar, planning, selection, bookmark and debug commands of
// command/commands.h (wave 19b, middle range): each one's names and texts,
// the constructors the command list builder (0x532150) calls, and the
// actions, most of them one call of the helper the command stands for.

#include "command/commands.h"

#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "convert/bytepalette.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "file/ccfileclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "game/mainloop.h"
#include "graphics/readpcx.h"
#include "graphics/surface.h"
#include "housetype/housetypeclass.h"
#include "ipx/ipxmanagerclass.h"
#include "library/delta1.h"
#include "platform/time.h"
#include "platform/windowops.h"
#include "session/framecrc.h"
#include "session/globalpackettype.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "ui/wwmouseclass.h"
#include "game/synclog.h"
#include "game/typeselecting.h"
#include "game/uicommands.h"
#include "house/houseclass.h"
#include "library/alpha5.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "object/objectclass.h"
#include "platform/wprintf.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "ui/tooltipmanager.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string_view>

namespace {

// The source file the commands' texts name to the string table.
char const InitSource[] = "D:\\ra2mdpost\\Init.CPP"; // 0x825FB8

// The buffers the four team commands format their INI name (0xA8F5B4)
// and their name and description (0xA8F654) into, shared by all of them:
// each answer stands until the next call. 128 characters each (the next
// globals the executable keeps follow at 0xA8F638 and 0xA8F758); the
// original sprintf and swprintf write unbounded, here at most that much.
char NameBuffer[128];
WideChar TextBuffer[128];

// swprintf (0x7CA564) into TextBuffer.
void Format(WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(TextBuffer, sizeof(TextBuffer) / sizeof(TextBuffer[0]), format, args);
	va_end(args);
}

// The jump of the four view commands (each inlines it): the centre of
// `cell` at the ground's height there becomes the view's centre; while a
// building is being placed the placement goes to where the mouse is
// (SetCursorPos with the zero cell, 0xA8F2F8).
void Jump_To(CellStruct const & cell)
{
	CoordStruct where{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
	where.Z = MapClass::Instance.GetZPos(where);            // 0x578080 on the map object 0x87F7E8
	TacticalClass::Instance->SetTacticalPosition(&where);   // 0x6D6070
	DisplayClass & display = DisplayClass::Instance;
	if (display.CurrentBuildingType != nullptr) { // +0x11A8 (0x880990)
		CellStruct const zero{InitialValues::g_a8f2f8, InitialValues::g_a8f2fa};
		CellStruct placed;
		display.SetCursorPos(&placed, &zero); // 0x4A91B0
	}
}

// The cell of the four bookmark commands (each inlines it): the one at
// the view's position (TacticalCoord1 in the view, turned into a cell).
CellStruct View_Cell()
{
	TacticalClass * const tactical = TacticalClass::Instance; // 0x887324
	Point2D view;
	tactical->GetTacticalCoord1InView(&view); // 0x6D6190
	CellStruct cell;
	tactical->CoordsToCell(&cell, &view); // 0x6D6590
	return cell;
}

} // namespace

// gamemd 0x537F10 DeleteCommandClass::DeleteCommandClass()
DeleteCommandClass::DeleteCommandClass()
{
}

// gamemd 0x535C00 CreateTeamCommandClass::CreateTeamCommandClass(int)
CreateTeamCommandClass::CreateTeamCommandClass(int number) : Number(number)
{
}

// gamemd 0x535CD0 CreateTeamCommandClass::~CreateTeamCommandClass()
CreateTeamCommandClass::~CreateTeamCommandClass()
{
}

// gamemd 0x535C20 CreateTeamCommandClass::GetName() const
char const * CreateTeamCommandClass::GetName() const
{
	std::snprintf(NameBuffer, sizeof(NameBuffer), "TeamCreate_%d", Number); // 0x7C8EF4 sprintf, 0x826F84
	return NameBuffer;
}

// gamemd 0x535C40 CreateTeamCommandClass::GetUIName() const
WideChar const * CreateTeamCommandClass::GetUIName() const
{
	// The label at 0x826F94.
	WideChar const * const format = StringTable::LoadString("TXT_CREATE_TEAM", nullptr, InitSource, 0x1815);
	Format(format, Number); // 0x7CA564 swprintf
	return TextBuffer;
}

// gamemd 0x535C70 CreateTeamCommandClass::GetUICategory() const
WideChar const * CreateTeamCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_TEAM", nullptr, InitSource, 0x1817); // 0x826FA4
}

// gamemd 0x535C90 CreateTeamCommandClass::GetUIDescription() const
WideChar const * CreateTeamCommandClass::GetUIDescription() const
{
	// The label at 0x826FB0.
	WideChar const * const format = StringTable::LoadString("TXT_CREATE_TEAM_DESC", nullptr, InitSource, 0x1819);
	Format(format, Number); // 0x7CA564 swprintf
	return TextBuffer;
}

// gamemd 0x535CC0 CreateTeamCommandClass::Execute(WWKey) const
void CreateTeamCommandClass::Execute(unsigned) const
{
	Game::CreateTeam(Number); // 0x731060
}

// gamemd 0x535FC0 SelectTeamCommandClass::SelectTeamCommandClass(int)
SelectTeamCommandClass::SelectTeamCommandClass(int number) : Number(number)
{
}

// gamemd 0x536090 SelectTeamCommandClass::~SelectTeamCommandClass()
SelectTeamCommandClass::~SelectTeamCommandClass()
{
}

// gamemd 0x535FE0 SelectTeamCommandClass::GetName() const
char const * SelectTeamCommandClass::GetName() const
{
	std::snprintf(NameBuffer, sizeof(NameBuffer), "TeamSelect_%d", Number); // 0x7C8EF4 sprintf, 0x8270D8
	return NameBuffer;
}

// gamemd 0x536000 SelectTeamCommandClass::GetUIName() const
WideChar const * SelectTeamCommandClass::GetUIName() const
{
	// The label at 0x8270E8.
	WideChar const * const format = StringTable::LoadString("TXT_SELECT_TEAM", nullptr, InitSource, 0x1894);
	Format(format, Number); // 0x7CA564 swprintf
	return TextBuffer;
}

// gamemd 0x536030 SelectTeamCommandClass::GetUICategory() const
WideChar const * SelectTeamCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_TEAM", nullptr, InitSource, 0x1896); // 0x826FA4
}

// gamemd 0x536050 SelectTeamCommandClass::GetUIDescription() const
WideChar const * SelectTeamCommandClass::GetUIDescription() const
{
	// The label at 0x8270F8.
	WideChar const * const format = StringTable::LoadString("TXT_SELECT_TEAM_DESC", nullptr, InitSource, 0x1898);
	Format(format, Number); // 0x7CA564 swprintf
	return TextBuffer;
}

// gamemd 0x536080 SelectTeamCommandClass::Execute(WWKey) const
void SelectTeamCommandClass::Execute(unsigned) const
{
	Game::SelectTeam(Number); // 0x7311C0
}

// gamemd 0x5360B0 AddTeamCommandClass::AddTeamCommandClass(int)
AddTeamCommandClass::AddTeamCommandClass(int number) : Number(number)
{
}

// gamemd 0x536180 AddTeamCommandClass::~AddTeamCommandClass()
AddTeamCommandClass::~AddTeamCommandClass()
{
}

// gamemd 0x5360D0 AddTeamCommandClass::GetName() const
char const * AddTeamCommandClass::GetName() const
{
	std::snprintf(NameBuffer, sizeof(NameBuffer), "TeamAddSelect_%d", Number); // 0x7C8EF4 sprintf, 0x827134
	return NameBuffer;
}

// gamemd 0x5360F0 AddTeamCommandClass::GetUIName() const
WideChar const * AddTeamCommandClass::GetUIName() const
{
	// The label at 0x827148.
	WideChar const * const format = StringTable::LoadString("TXT_ADD_SELECT_TEAM", nullptr, InitSource, 0x18B6);
	Format(format, Number); // 0x7CA564 swprintf
	return TextBuffer;
}

// gamemd 0x536120 AddTeamCommandClass::GetUICategory() const
WideChar const * AddTeamCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_TEAM", nullptr, InitSource, 0x18B8); // 0x826FA4
}

// gamemd 0x536140 AddTeamCommandClass::GetUIDescription() const
WideChar const * AddTeamCommandClass::GetUIDescription() const
{
	// The label at 0x82715C.
	WideChar const * const format = StringTable::LoadString("TXT_ADD_SELECT_TEAM_DESC", nullptr, InitSource, 0x18BA);
	Format(format, Number); // 0x7CA564 swprintf
	return TextBuffer;
}

// gamemd 0x536170 AddTeamCommandClass::Execute(WWKey) const
void AddTeamCommandClass::Execute(unsigned) const
{
	Game::AddTeam(Number); // 0x7314C0
}

// gamemd 0x5361A0 CenterTeamCommandClass::CenterTeamCommandClass(int)
CenterTeamCommandClass::CenterTeamCommandClass(int number) : Number(number)
{
}

// gamemd 0x536270 CenterTeamCommandClass::~CenterTeamCommandClass()
CenterTeamCommandClass::~CenterTeamCommandClass()
{
}

// gamemd 0x5361C0 CenterTeamCommandClass::GetName() const
char const * CenterTeamCommandClass::GetName() const
{
	std::snprintf(NameBuffer, sizeof(NameBuffer), "TeamCenter_%d", Number); // 0x7C8EF4 sprintf, 0x8271A0
	return NameBuffer;
}

// gamemd 0x5361E0 CenterTeamCommandClass::GetUIName() const
WideChar const * CenterTeamCommandClass::GetUIName() const
{
	// The label at 0x8271B0.
	WideChar const * const format = StringTable::LoadString("TXT_CENTER_TEAM", nullptr, InitSource, 0x18D9);
	Format(format, Number); // 0x7CA564 swprintf
	return TextBuffer;
}

// gamemd 0x536210 CenterTeamCommandClass::GetUICategory() const
WideChar const * CenterTeamCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_TEAM", nullptr, InitSource, 0x18DB); // 0x826FA4
}

// gamemd 0x536230 CenterTeamCommandClass::GetUIDescription() const
WideChar const * CenterTeamCommandClass::GetUIDescription() const
{
	// The label at 0x8271C0.
	WideChar const * const format = StringTable::LoadString("TXT_CENTER_TEAM_DESC", nullptr, InitSource, 0x18DD);
	Format(format, Number); // 0x7CA564 swprintf
	return TextBuffer;
}

// gamemd 0x536260 CenterTeamCommandClass::Execute(WWKey) const
void CenterTeamCommandClass::Execute(unsigned) const
{
	Game::CenterOnTeam(Number); // 0x7313A0
}

// gamemd 0x5383C0 SetStructureTabCommandClass::~SetStructureTabCommandClass()
SetStructureTabCommandClass::~SetStructureTabCommandClass()
{
}

// gamemd 0x535D20 SetStructureTabCommandClass::GetName() const
char const * SetStructureTabCommandClass::GetName() const
{
	return "StructureTab"; // 0x826FC8
}

// gamemd 0x535D30 SetStructureTabCommandClass::GetUIName() const
WideChar const * SetStructureTabCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_STRUCTURE_TAB", nullptr, InitSource, 0x182A); // 0x826FD8
}

// gamemd 0x535D50 SetStructureTabCommandClass::GetUICategory() const
WideChar const * SetStructureTabCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x182C); // 0x826FEC
}

// gamemd 0x535D70 SetStructureTabCommandClass::GetUIDescription() const
WideChar const * SetStructureTabCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_STRUCTURE_TAB_DESC", nullptr, InitSource, 0x182E); // 0x826FFC
}

// gamemd 0x535D90 SetStructureTabCommandClass::Execute(WWKey) const
void SetStructureTabCommandClass::Execute(unsigned) const
{
	TabClass & sidebar = TabClass::Instance; // the map object 0x87F7E8
	if (!sidebar.Tabs[0].HasCameos()) { // +0x1544 + 0 * 0xF94 (0x6ABAC0)
		return;
	}
	sidebar.SetTab(0); // 0x6A7590
	if constexpr (Library::Points) {
		// LIBRARY Delta1 (Phobos 0.1): the tip on show goes.
		Library::Delta1::Tab_Switched();
	}
	// The building the tab follows.
	TechnoClass * const object = TechnoClass::GetStructureTabObject(); // 0x7342A0
	if (object != nullptr) {
		// Slot 100 (+0x190): its factory, occupied ones not allowed, power not
		// required.
		BuildingClass * const factory = object->FindFactory(false, false);
		HouseClass::CurrentPlayer->BeginPlacement(factory, object); // 0x4FB840
	}
}

// gamemd 0x5383E0 SetDefenseTabCommandClass::~SetDefenseTabCommandClass()
SetDefenseTabCommandClass::~SetDefenseTabCommandClass()
{
}

// gamemd 0x535DE0 SetDefenseTabCommandClass::GetName() const
char const * SetDefenseTabCommandClass::GetName() const
{
	return "DefenseTab"; // 0x827014
}

// gamemd 0x535DF0 SetDefenseTabCommandClass::GetUIName() const
WideChar const * SetDefenseTabCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_DEFENSE_TAB", nullptr, InitSource, 0x1844); // 0x827020
}

// gamemd 0x535E10 SetDefenseTabCommandClass::GetUICategory() const
WideChar const * SetDefenseTabCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1846); // 0x826FEC
}

// gamemd 0x535E30 SetDefenseTabCommandClass::GetUIDescription() const
WideChar const * SetDefenseTabCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_DEFENSE_TAB_DESC", nullptr, InitSource, 0x1848); // 0x827030
}

// gamemd 0x535E50 SetDefenseTabCommandClass::Execute(WWKey) const
void SetDefenseTabCommandClass::Execute(unsigned) const
{
	TabClass & sidebar = TabClass::Instance; // the map object 0x87F7E8
	if (!sidebar.Tabs[1].HasCameos()) { // +0x1544 + 1 * 0xF94 (0x6ABAC0)
		return;
	}
	sidebar.SetTab(1); // 0x6A7590
	if constexpr (Library::Points) {
		// LIBRARY Delta1 (Phobos 0.1): the tip on show goes.
		Library::Delta1::Tab_Switched();
	}
	// The building the tab follows.
	TechnoClass * const object = TechnoClass::GetDefenseTabObject(); // 0x7342B0
	if (object != nullptr) {
		// Slot 100 (+0x190): its factory, occupied ones not allowed, power not
		// required.
		BuildingClass * const factory = object->FindFactory(false, false);
		HouseClass::CurrentPlayer->BeginPlacement(factory, object); // 0x4FB840
	}
}

// gamemd 0x538420 SetInfantryTabCommandClass::~SetInfantryTabCommandClass()
SetInfantryTabCommandClass::~SetInfantryTabCommandClass()
{
}

// gamemd 0x535EA0 SetInfantryTabCommandClass::GetName() const
char const * SetInfantryTabCommandClass::GetName() const
{
	return "InfantryTab"; // 0x827048
}

// gamemd 0x535EB0 SetInfantryTabCommandClass::GetUIName() const
WideChar const * SetInfantryTabCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_INFANTRY_TAB", nullptr, InitSource, 0x185E); // 0x827054
}

// gamemd 0x535ED0 SetInfantryTabCommandClass::GetUICategory() const
WideChar const * SetInfantryTabCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1860); // 0x826FEC
}

// gamemd 0x535EF0 SetInfantryTabCommandClass::GetUIDescription() const
WideChar const * SetInfantryTabCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_INFANTRY_TAB_DESC", nullptr, InitSource, 0x1862); // 0x827068
}

// gamemd 0x535F10 SetInfantryTabCommandClass::Execute(WWKey) const
void SetInfantryTabCommandClass::Execute(unsigned) const
{
	TabClass & sidebar = TabClass::Instance; // the map object 0x87F7E8
	if (!sidebar.Tabs[2].HasCameos()) { // +0x1544 + 2 * 0xF94 (0x6ABAC0)
		return;
	}
	sidebar.SetTab(2); // 0x6A7590
	if constexpr (Library::Points) {
		// LIBRARY Delta1 (Phobos 0.1): the tip on show goes.
		Library::Delta1::Tab_Switched();
	}
}

// gamemd 0x538400 SetUnitTabCommandClass::~SetUnitTabCommandClass()
SetUnitTabCommandClass::~SetUnitTabCommandClass()
{
}

// gamemd 0x535F30 SetUnitTabCommandClass::GetName() const
char const * SetUnitTabCommandClass::GetName() const
{
	return "UnitTab"; // 0x827080
}

// gamemd 0x535F40 SetUnitTabCommandClass::GetUIName() const
WideChar const * SetUnitTabCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_UNIT_TAB", nullptr, InitSource, 0x1873); // 0x827088
}

// gamemd 0x535F60 SetUnitTabCommandClass::GetUICategory() const
WideChar const * SetUnitTabCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1875); // 0x826FEC
}

// gamemd 0x535F80 SetUnitTabCommandClass::GetUIDescription() const
WideChar const * SetUnitTabCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_UNIT_TAB_DESC", nullptr, InitSource, 0x1877); // 0x827098
}

// gamemd 0x535FA0 SetUnitTabCommandClass::Execute(WWKey) const
void SetUnitTabCommandClass::Execute(unsigned) const
{
	TabClass & sidebar = TabClass::Instance; // the map object 0x87F7E8
	if (!sidebar.Tabs[3].HasCameos()) { // +0x1544 + 3 * 0xF94 (0x6ABAC0)
		return;
	}
	sidebar.SetTab(3); // 0x6A7590
	if constexpr (Library::Points) {
		// LIBRARY Delta1 (Phobos 0.1): the tip on show goes.
		Library::Delta1::Tab_Switched();
	}
}

// gamemd 0x538320 PlanningModeCommandClass::~PlanningModeCommandClass()
PlanningModeCommandClass::~PlanningModeCommandClass()
{
}

// gamemd 0x5366A0 PlanningModeCommandClass::GetName() const
char const * PlanningModeCommandClass::GetName() const
{
	return "PlanningMode"; // 0x827278
}

// gamemd 0x5366B0 PlanningModeCommandClass::GetUIName() const
WideChar const * PlanningModeCommandClass::GetUIName() const
{
	return StringTable::LoadString("Cmnd:PlanningMode", nullptr, InitSource, 0x19B4); // 0x827288
}

// gamemd 0x5366D0 PlanningModeCommandClass::GetUICategory() const
WideChar const * PlanningModeCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_CONTROL", nullptr, InitSource, 0x19B6); // 0x82729C
}

// gamemd 0x5366F0 PlanningModeCommandClass::GetUIDescription() const
WideChar const * PlanningModeCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("Cmnd:PlanningModeDesc", nullptr, InitSource, 0x19B8); // 0x8272A8
}

// gamemd 0x536710 PlanningModeCommandClass::PreventCombinationOverride(WWKey) const
bool PlanningModeCommandClass::PreventCombinationOverride(unsigned key) const
{
	return (key & 0x700) != 0;
}

// gamemd 0x536730 PlanningModeCommandClass::ExtraTriggerCondition(WWKey) const
bool PlanningModeCommandClass::ExtraTriggerCondition(unsigned) const
{
	return true;
}

// gamemd 0x536740 PlanningModeCommandClass::CheckLoop55E020(WWKey) const
bool PlanningModeCommandClass::CheckLoop55E020(unsigned key) const
{
	return (~key >> 11 & 1) != 0;
}

// gamemd 0x536750 PlanningModeCommandClass::Execute(WWKey) const
void PlanningModeCommandClass::Execute(unsigned key) const
{
	if ((key & 0x800) != 0) { // released
		Game::LeavePlanningMode(false); // 0x731A70
	} else {
		Game::EnterPlanningMode(false); // 0x731A50
	}
}

// gamemd 0x538340 CombatantSelectCommandClass::~CombatantSelectCommandClass()
CombatantSelectCommandClass::~CombatantSelectCommandClass()
{
}

// gamemd 0x536770 CombatantSelectCommandClass::GetName() const
char const * CombatantSelectCommandClass::GetName() const
{
	return "CombatantSelect"; // 0x8272C0
}

// gamemd 0x536780 CombatantSelectCommandClass::GetUIName() const
WideChar const * CombatantSelectCommandClass::GetUIName() const
{
	return StringTable::LoadString("Cmnd:CombatantSelect", nullptr, InitSource, 0x1A08); // 0x8272D0
}

// gamemd 0x5367A0 CombatantSelectCommandClass::GetUICategory() const
WideChar const * CombatantSelectCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_SELECTION", nullptr, InitSource, 0x1A0A); // 0x827250
}

// gamemd 0x5367C0 CombatantSelectCommandClass::GetUIDescription() const
WideChar const * CombatantSelectCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("Cmnd:CombatantSelectDesc", nullptr, InitSource, 0x1A0C); // 0x8272E8
}

// gamemd 0x5367E0 CombatantSelectCommandClass::PreventCombinationOverride(WWKey) const
bool CombatantSelectCommandClass::PreventCombinationOverride(unsigned key) const
{
	return (key >> 8 & 1) != 0;
}

// gamemd 0x5367F0 CombatantSelectCommandClass::Execute(WWKey) const
void CombatantSelectCommandClass::Execute(unsigned key) const
{
	Game::CombatantSelect((key >> 8 & 1) == 0); // 0x732280
}

// gamemd 0x538360 TypeSelectCommandClass::~TypeSelectCommandClass()
TypeSelectCommandClass::~TypeSelectCommandClass()
{
}

// gamemd 0x536810 TypeSelectCommandClass::GetName() const
char const * TypeSelectCommandClass::GetName() const
{
	return "TypeSelect"; // 0x827304
}

// gamemd 0x536820 TypeSelectCommandClass::GetUIName() const
WideChar const * TypeSelectCommandClass::GetUIName() const
{
	return StringTable::LoadString("Cmnd:TypeSelect", nullptr, InitSource, 0x1A22); // 0x827310
}

// gamemd 0x536840 TypeSelectCommandClass::GetUICategory() const
WideChar const * TypeSelectCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_SELECTION", nullptr, InitSource, 0x1A24); // 0x827250
}

// gamemd 0x536860 TypeSelectCommandClass::GetUIDescription() const
WideChar const * TypeSelectCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("Cmnd:TypeSelectDesc", nullptr, InitSource, 0x1A26); // 0x827320
}

// gamemd 0x536880 TypeSelectCommandClass::PreventCombinationOverride(WWKey) const
bool TypeSelectCommandClass::PreventCombinationOverride(unsigned key) const
{
	return (key >> 8 & 1) != 0;
}

// gamemd 0x536890 TypeSelectCommandClass::ExtraTriggerCondition(WWKey) const
bool TypeSelectCommandClass::ExtraTriggerCondition(unsigned) const
{
	return true;
}

// gamemd 0x5368A0 TypeSelectCommandClass::CheckLoop55E020(WWKey) const
bool TypeSelectCommandClass::CheckLoop55E020(unsigned key) const
{
	return (~key >> 11 & 1) != 0;
}

// gamemd 0x5368B0 TypeSelectCommandClass::Execute(WWKey) const
void TypeSelectCommandClass::Execute(unsigned key) const
{
	if ((key & 0x800) != 0) { // released
		Game::EndTypeSelect(); // 0x732CC0
	} else {
		Game::BeginTypeSelect(); // 0x732CA0
	}
}

// gamemd 0x538380 HealthNavCommandClass::~HealthNavCommandClass()
HealthNavCommandClass::~HealthNavCommandClass()
{
}

// gamemd 0x5368D0 HealthNavCommandClass::GetName() const
char const * HealthNavCommandClass::GetName() const
{
	return "HealthNav"; // 0x827334
}

// gamemd 0x5368E0 HealthNavCommandClass::GetUIName() const
WideChar const * HealthNavCommandClass::GetUIName() const
{
	return StringTable::LoadString("Cmnd:HealthNavigation", nullptr, InitSource, 0x1A48); // 0x827340
}

// gamemd 0x536900 HealthNavCommandClass::GetUICategory() const
WideChar const * HealthNavCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_SELECTION", nullptr, InitSource, 0x1A4A); // 0x827250
}

// gamemd 0x536920 HealthNavCommandClass::GetUIDescription() const
WideChar const * HealthNavCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("Cmnd:HealthNavigationDesc", nullptr, InitSource, 0x1A4C); // 0x827358
}

// gamemd 0x536940 HealthNavCommandClass::PreventCombinationOverride(WWKey) const
bool HealthNavCommandClass::PreventCombinationOverride(unsigned key) const
{
	return (key >> 8 & 1) != 0;
}

// gamemd 0x536950 HealthNavCommandClass::Execute(WWKey) const
void HealthNavCommandClass::Execute(unsigned key) const
{
	Game::HealthNav((key >> 8 & 1) == 0); // 0x733380
}

// gamemd 0x5383A0 VeterancyNavCommandClass::~VeterancyNavCommandClass()
VeterancyNavCommandClass::~VeterancyNavCommandClass()
{
}

// gamemd 0x536970 VeterancyNavCommandClass::GetName() const
char const * VeterancyNavCommandClass::GetName() const
{
	return "VeterancyNav"; // 0x827374
}

// gamemd 0x536980 VeterancyNavCommandClass::GetUIName() const
WideChar const * VeterancyNavCommandClass::GetUIName() const
{
	return StringTable::LoadString("Cmnd:VetNavigation", nullptr, InitSource, 0x1A62); // 0x827384
}

// gamemd 0x5369A0 VeterancyNavCommandClass::GetUICategory() const
WideChar const * VeterancyNavCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_SELECTION", nullptr, InitSource, 0x1A64); // 0x827250
}

// gamemd 0x5369C0 VeterancyNavCommandClass::GetUIDescription() const
WideChar const * VeterancyNavCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("Cmnd:VetNavigationDesc", nullptr, InitSource, 0x1A66); // 0x827398
}

// gamemd 0x5369E0 VeterancyNavCommandClass::PreventCombinationOverride(WWKey) const
bool VeterancyNavCommandClass::PreventCombinationOverride(unsigned key) const
{
	return (key >> 8 & 1) != 0;
}

// gamemd 0x5369F0 VeterancyNavCommandClass::Execute(WWKey) const
void VeterancyNavCommandClass::Execute(unsigned key) const
{
	Game::VeterancyNav((key >> 8 & 1) == 0); // 0x7336C0
}

// gamemd 0x538180 BeaconPlacementCommandClass::~BeaconPlacementCommandClass()
BeaconPlacementCommandClass::~BeaconPlacementCommandClass()
{
}

// gamemd 0x537030 BeaconPlacementCommandClass::GetName() const
char const * BeaconPlacementCommandClass::GetName() const
{
	return "PlaceBeacon"; // 0x81BD08
}

// gamemd 0x537040 BeaconPlacementCommandClass::GetUIName() const
WideChar const * BeaconPlacementCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_PLACE_BEACON", nullptr, InitSource, 0x1C04); // 0x8275E4
}

// gamemd 0x537060 BeaconPlacementCommandClass::GetUICategory() const
WideChar const * BeaconPlacementCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1C06); // 0x826FEC
}

// gamemd 0x537080 BeaconPlacementCommandClass::GetUIDescription() const
WideChar const * BeaconPlacementCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_PLACE_BEACON_DESC", nullptr, InitSource, 0x1C08); // 0x8275F8
}

// gamemd 0x5370A0 BeaconPlacementCommandClass::Execute(WWKey) const
void BeaconPlacementCommandClass::Execute(unsigned) const
{
	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	bool single = false;
	if constexpr (Library::Points) {
		// LIBRARY Delta6 AllowBeaconHotKeyInSinglePlayer= (Phobos 0.5).
		single = Library::Delta6::Single_Player_Beacon_Hotkey();
	}
	if (single || (mode != 0 && mode != 5)) {
		Game::CancelBeaconMode(); // 0x731A30
	}
}

// gamemd 0x538120 SidebarUpCommandClass::~SidebarUpCommandClass()
SidebarUpCommandClass::~SidebarUpCommandClass()
{
}

// gamemd 0x537140 SidebarUpCommandClass::GetName() const
char const * SidebarUpCommandClass::GetName() const
{
	return "SidebarUp"; // 0x82764C
}

// gamemd 0x537150 SidebarUpCommandClass::GetUIName() const
WideChar const * SidebarUpCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_SIDEBAR_UP", nullptr, InitSource, 0x1C51); // 0x827658
}

// gamemd 0x537170 SidebarUpCommandClass::GetUICategory() const
WideChar const * SidebarUpCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1C53); // 0x826FEC
}

// gamemd 0x537190 SidebarUpCommandClass::GetUIDescription() const
WideChar const * SidebarUpCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_SIDEBAR_UP_DESC", nullptr, InitSource, 0x1C55); // 0x827668
}

// gamemd 0x5371B0 SidebarUpCommandClass::Execute(WWKey) const
void SidebarUpCommandClass::Execute(unsigned) const
{
	TabClass::Instance.Scroll(true, -1); // 0x6A6A00 on the map object 0x87F7E8
}

// gamemd 0x538140 SidebarDownCommandClass::~SidebarDownCommandClass()
SidebarDownCommandClass::~SidebarDownCommandClass()
{
}

// gamemd 0x5371D0 SidebarDownCommandClass::GetName() const
char const * SidebarDownCommandClass::GetName() const
{
	return "SidebarDown"; // 0x82767C
}

// gamemd 0x5371E0 SidebarDownCommandClass::GetUIName() const
WideChar const * SidebarDownCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_SIDEBAR_DOWN", nullptr, InitSource, 0x1CDD); // 0x827688
}

// gamemd 0x537200 SidebarDownCommandClass::GetUICategory() const
WideChar const * SidebarDownCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1CDF); // 0x826FEC
}

// gamemd 0x537220 SidebarDownCommandClass::GetUIDescription() const
WideChar const * SidebarDownCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_SIDEBAR_DOWN_DESC", nullptr, InitSource, 0x1CE1); // 0x82769C
}

// gamemd 0x537240 SidebarDownCommandClass::Execute(WWKey) const
void SidebarDownCommandClass::Execute(unsigned) const
{
	TabClass::Instance.Scroll(false, -1); // 0x6A6A00 on the map object 0x87F7E8
}

// gamemd 0x538100 OptionsCommandClass::~OptionsCommandClass()
OptionsCommandClass::~OptionsCommandClass()
{
}

// gamemd 0x537260 OptionsCommandClass::GetName() const
char const * OptionsCommandClass::GetName() const
{
	return "Options"; // 0x8254DC
}

// gamemd 0x537270 OptionsCommandClass::GetUIName() const
WideChar const * OptionsCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_OPTIONS", nullptr, InitSource, 0x1D6A); // 0x8276B4
}

// gamemd 0x537290 OptionsCommandClass::GetUICategory() const
WideChar const * OptionsCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1D6C); // 0x826FEC
}

// gamemd 0x5372B0 OptionsCommandClass::GetUIDescription() const
WideChar const * OptionsCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_OPTIONS_DESC", nullptr, InitSource, 0x1D6E); // 0x8276C0
}

// gamemd 0x5372D0 OptionsCommandClass::Execute(WWKey) const
void OptionsCommandClass::Execute(unsigned) const
{
	EventClass::Queue_Options(); // 0x647040
}

// gamemd 0x538000 View1CommandClass::~View1CommandClass()
View1CommandClass::~View1CommandClass()
{
}

// gamemd 0x5372E0 View1CommandClass::GetName() const
char const * View1CommandClass::GetName() const
{
	return "View1"; // 0x8276D4
}

// gamemd 0x5372F0 View1CommandClass::GetUIName() const
WideChar const * View1CommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_VIEW_BOOKMARK1", nullptr, InitSource, 0x1E1B); // 0x8276DC
}

// gamemd 0x537310 View1CommandClass::GetUICategory() const
WideChar const * View1CommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1E1D); // 0x826FEC
}

// gamemd 0x537330 View1CommandClass::GetUIDescription() const
WideChar const * View1CommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_VIEW_BOOKMARK1_DESC", nullptr, InitSource, 0x1E1F); // 0x8276F0
}

// gamemd 0x537350 View1CommandClass::Execute(WWKey) const
void View1CommandClass::Execute(unsigned) const
{
	Jump_To(ScenarioClass::Instance->View1); // +0x348E
}

// gamemd 0x538020 View2CommandClass::~View2CommandClass()
View2CommandClass::~View2CommandClass()
{
}

// gamemd 0x5373D0 View2CommandClass::GetName() const
char const * View2CommandClass::GetName() const
{
	return "View2"; // 0x827708
}

// gamemd 0x5373E0 View2CommandClass::GetUIName() const
WideChar const * View2CommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_VIEW_BOOKMARK2", nullptr, InitSource, 0x1E3F); // 0x827710
}

// gamemd 0x537400 View2CommandClass::GetUICategory() const
WideChar const * View2CommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1E41); // 0x826FEC
}

// gamemd 0x537420 View2CommandClass::GetUIDescription() const
WideChar const * View2CommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_VIEW_BOOKMARK2_DESC", nullptr, InitSource, 0x1E43); // 0x827724
}

// gamemd 0x537440 View2CommandClass::Execute(WWKey) const
void View2CommandClass::Execute(unsigned) const
{
	Jump_To(ScenarioClass::Instance->View2); // +0x3492
}

// gamemd 0x538040 View3CommandClass::~View3CommandClass()
View3CommandClass::~View3CommandClass()
{
}

// gamemd 0x5374C0 View3CommandClass::GetName() const
char const * View3CommandClass::GetName() const
{
	return "View3"; // 0x82773C
}

// gamemd 0x5374D0 View3CommandClass::GetUIName() const
WideChar const * View3CommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_VIEW_BOOKMARK3", nullptr, InitSource, 0x1E63); // 0x827744
}

// gamemd 0x5374F0 View3CommandClass::GetUICategory() const
WideChar const * View3CommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1E65); // 0x826FEC
}

// gamemd 0x537510 View3CommandClass::GetUIDescription() const
WideChar const * View3CommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_VIEW_BOOKMARK3_DESC", nullptr, InitSource, 0x1E67); // 0x827758
}

// gamemd 0x537530 View3CommandClass::Execute(WWKey) const
void View3CommandClass::Execute(unsigned) const
{
	Jump_To(ScenarioClass::Instance->View3); // +0x3496
}

// gamemd 0x538060 View4CommandClass::~View4CommandClass()
View4CommandClass::~View4CommandClass()
{
}

// gamemd 0x5375B0 View4CommandClass::GetName() const
char const * View4CommandClass::GetName() const
{
	return "View4"; // 0x827770
}

// gamemd 0x5375C0 View4CommandClass::GetUIName() const
WideChar const * View4CommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_VIEW_BOOKMARK4", nullptr, InitSource, 0x1E87); // 0x827778
}

// gamemd 0x5375E0 View4CommandClass::GetUICategory() const
WideChar const * View4CommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1E89); // 0x826FEC
}

// gamemd 0x537600 View4CommandClass::GetUIDescription() const
WideChar const * View4CommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_VIEW_BOOKMARK4_DESC", nullptr, InitSource, 0x1E8B); // 0x82778C
}

// gamemd 0x537620 View4CommandClass::Execute(WWKey) const
void View4CommandClass::Execute(unsigned) const
{
	Jump_To(ScenarioClass::Instance->View4); // +0x349A
}

// gamemd 0x538080 SetView1CommandClass::~SetView1CommandClass()
SetView1CommandClass::~SetView1CommandClass()
{
}

// gamemd 0x5376A0 SetView1CommandClass::GetName() const
char const * SetView1CommandClass::GetName() const
{
	return "SetView1"; // 0x8277A4
}

// gamemd 0x5376B0 SetView1CommandClass::GetUIName() const
WideChar const * SetView1CommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_SET_BOOKMARK1", nullptr, InitSource, 0x1EAB); // 0x8277B0
}

// gamemd 0x5376D0 SetView1CommandClass::GetUICategory() const
WideChar const * SetView1CommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1EAD); // 0x826FEC
}

// gamemd 0x5376F0 SetView1CommandClass::GetUIDescription() const
WideChar const * SetView1CommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_SET_BOOKMARK1_DESC", nullptr, InitSource, 0x1EAF); // 0x8277C4
}

// gamemd 0x537710 SetView1CommandClass::Execute(WWKey) const
void SetView1CommandClass::Execute(unsigned) const
{
	ScenarioClass::Instance->View1 = View_Cell(); // +0x348E
}

// gamemd 0x5380A0 SetView2CommandClass::~SetView2CommandClass()
SetView2CommandClass::~SetView2CommandClass()
{
}

// gamemd 0x537760 SetView2CommandClass::GetName() const
char const * SetView2CommandClass::GetName() const
{
	return "SetView2"; // 0x8277DC
}

// gamemd 0x537770 SetView2CommandClass::GetUIName() const
WideChar const * SetView2CommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_SET_BOOKMARK2", nullptr, InitSource, 0x1EC6); // 0x8277E8
}

// gamemd 0x537790 SetView2CommandClass::GetUICategory() const
WideChar const * SetView2CommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1EC8); // 0x826FEC
}

// gamemd 0x5377B0 SetView2CommandClass::GetUIDescription() const
WideChar const * SetView2CommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_SET_BOOKMARK2_DESC", nullptr, InitSource, 0x1ECA); // 0x8277FC
}

// gamemd 0x5377D0 SetView2CommandClass::Execute(WWKey) const
void SetView2CommandClass::Execute(unsigned) const
{
	ScenarioClass::Instance->View2 = View_Cell(); // +0x3492
}

// gamemd 0x5380C0 SetView3CommandClass::~SetView3CommandClass()
SetView3CommandClass::~SetView3CommandClass()
{
}

// gamemd 0x537820 SetView3CommandClass::GetName() const
char const * SetView3CommandClass::GetName() const
{
	return "SetView3"; // 0x827814
}

// gamemd 0x537830 SetView3CommandClass::GetUIName() const
WideChar const * SetView3CommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_SET_BOOKMARK3", nullptr, InitSource, 0x1EE1); // 0x827820
}

// gamemd 0x537850 SetView3CommandClass::GetUICategory() const
WideChar const * SetView3CommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1EE3); // 0x826FEC
}

// gamemd 0x537870 SetView3CommandClass::GetUIDescription() const
WideChar const * SetView3CommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_SET_BOOKMARK3_DESC", nullptr, InitSource, 0x1EE5); // 0x827834
}

// gamemd 0x537890 SetView3CommandClass::Execute(WWKey) const
void SetView3CommandClass::Execute(unsigned) const
{
	ScenarioClass::Instance->View3 = View_Cell(); // +0x3496
}

// gamemd 0x5380E0 SetView4CommandClass::~SetView4CommandClass()
SetView4CommandClass::~SetView4CommandClass()
{
}

// gamemd 0x5378E0 SetView4CommandClass::GetName() const
char const * SetView4CommandClass::GetName() const
{
	return "SetView4"; // 0x82784C
}

// gamemd 0x5378F0 SetView4CommandClass::GetUIName() const
WideChar const * SetView4CommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_SET_BOOKMARK4", nullptr, InitSource, 0x1EFC); // 0x827858
}

// gamemd 0x537910 SetView4CommandClass::GetUICategory() const
WideChar const * SetView4CommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1EFE); // 0x826FEC
}

// gamemd 0x537930 SetView4CommandClass::GetUIDescription() const
WideChar const * SetView4CommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_SET_BOOKMARK4_DESC", nullptr, InitSource, 0x1F00); // 0x82786C
}

// gamemd 0x537950 SetView4CommandClass::Execute(WWKey) const
void SetView4CommandClass::Execute(unsigned) const
{
	ScenarioClass::Instance->View4 = View_Cell(); // +0x349A
}

// gamemd 0x537FE0 FollowCommandClass::~FollowCommandClass()
FollowCommandClass::~FollowCommandClass()
{
}

// gamemd 0x5379A0 FollowCommandClass::GetName() const
char const * FollowCommandClass::GetName() const
{
	return "Follow"; // 0x818BB4
}

// gamemd 0x5379B0 FollowCommandClass::GetUIName() const
WideChar const * FollowCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_FOLLOW", nullptr, InitSource, 0x1F17); // 0x827884
}

// gamemd 0x5379D0 FollowCommandClass::GetUICategory() const
WideChar const * FollowCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1F19); // 0x826FEC
}

// gamemd 0x5379F0 FollowCommandClass::GetUIDescription() const
WideChar const * FollowCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_FOLLOW_DESC", nullptr, InitSource, 0x1F1B); // 0x827890
}

// gamemd 0x537A10 FollowCommandClass::Execute(WWKey) const
void FollowCommandClass::Execute(unsigned) const
{
	DisplayClass & display = DisplayClass::Instance; // the map object 0x87F7E8
	DynamicVectorClass<ObjectClass *> const & selected = ObjectClass::CurrentObjects; // 0xA8ECBC
	if (selected.Count != 0 && display.GetObjectToFollow() == nullptr) { // 0x4AEB10
		display.SetObjectToFollow(selected.Items[0]); // 0x4AEB30
	} else {
		display.SetObjectToFollow(nullptr);
	}
}

// gamemd 0x537FA0 MultiplayerDebugCommandClass::~MultiplayerDebugCommandClass()
MultiplayerDebugCommandClass::~MultiplayerDebugCommandClass()
{
}

// gamemd 0x537A50 MultiplayerDebugCommandClass::GetName() const
char const * MultiplayerDebugCommandClass::GetName() const
{
	return "MultiplayerDebug"; // 0x8278A0
}

// gamemd 0x537A70 MultiplayerDebugCommandClass::GetUIName() const
WideChar const * MultiplayerDebugCommandClass::GetUIName() const
{
	return u"Multiplayer debug info"; // 0x8278C0
}

// gamemd 0x537A60 MultiplayerDebugCommandClass::GetUICategory() const
WideChar const * MultiplayerDebugCommandClass::GetUICategory() const
{
	return u"Debug"; // 0x8278B4
}

// gamemd 0x537A80 MultiplayerDebugCommandClass::GetUIDescription() const
WideChar const * MultiplayerDebugCommandClass::GetUIDescription() const
{
	return u"Turns multiplayer debug on or off."; // 0x8278F0
}

// gamemd 0x537A90 MultiplayerDebugCommandClass::Execute(WWKey) const
void MultiplayerDebugCommandClass::Execute(unsigned) const
{
	if (Unsorted::EnableMPDebug) { // 0xA8B8B4
		Unsorted::DrawMPDebugStats = !Unsorted::DrawMPDebugStats; // 0xA8B8B5
	}
}

// gamemd 0x537FC0 MultiplayerSyncCommandClass::~MultiplayerSyncCommandClass()
MultiplayerSyncCommandClass::~MultiplayerSyncCommandClass()
{
}

// gamemd 0x537AB0 MultiplayerSyncCommandClass::GetName() const
char const * MultiplayerSyncCommandClass::GetName() const
{
	return "ExtraSyncChecking"; // 0x827938
}

// gamemd 0x537AD0 MultiplayerSyncCommandClass::GetUIName() const
WideChar const * MultiplayerSyncCommandClass::GetUIName() const
{
	return u"Game sync logging"; // 0x82794C
}

// gamemd 0x537AC0 MultiplayerSyncCommandClass::GetUICategory() const
WideChar const * MultiplayerSyncCommandClass::GetUICategory() const
{
	return u"Debug"; // 0x8278B4
}

// gamemd 0x537AE0 MultiplayerSyncCommandClass::GetUIDescription() const
WideChar const * MultiplayerSyncCommandClass::GetUIDescription() const
{
	return u"Turns extra game sync logging on or off."; // 0x827970
}

// gamemd 0x537AF0 MultiplayerSyncCommandClass::Execute(WWKey) const
void MultiplayerSyncCommandClass::Execute(unsigned) const
{
	bool const on = !Game::EnableMPSyncDebug; // 0xB04880
	Game::EnableMPSyncDebug = on;
	char const * const text = on ? "Extra sync info ON" : "Extra sync info OFF"; // 0x8279D8, 0x8279C4
	MessageListClass::Instance.AddMessage(nullptr, 0, CharToWideRing(text), 3, 0x4046, 0x96, false); // 0x5D3BA0
}

// gamemd 0x537DD0 PageUserCommandClass::PageUserCommandClass()
PageUserCommandClass::PageUserCommandClass()
{
}

// gamemd 0x538460 PageUserCommandClass::~PageUserCommandClass()
PageUserCommandClass::~PageUserCommandClass()
{
}

// gamemd 0x537DE0 PageUserCommandClass::GetName() const
char const * PageUserCommandClass::GetName() const
{
	return "PageUser"; // 0x827A7C
}

// gamemd 0x537DF0 PageUserCommandClass::GetUIName() const
WideChar const * PageUserCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_PAGEUSER", nullptr, InitSource, 0x1D8B); // 0x827A88
}

// gamemd 0x537E10 PageUserCommandClass::GetUICategory() const
WideChar const * PageUserCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1D8D); // 0x826FEC
}

// gamemd 0x537E30 PageUserCommandClass::GetUIDescription() const
WideChar const * PageUserCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_PAGEUSER_DESC", nullptr, InitSource, 0x1D8F); // 0x827A98
}

// gamemd 0x537E50 PageUserCommandClass::Execute(WWKey) const
void PageUserCommandClass::Execute(unsigned) const
{
	if (SessionClass::Instance.GameMode == 4) { // 0xA8B238
		EventClass::Queue_PageUser(); // 0x6470F0
	}
}

// gamemd 0x537E70 CursorPositionCommandClass::CursorPositionCommandClass()
CursorPositionCommandClass::CursorPositionCommandClass()
{
}

// gamemd 0x538480 CursorPositionCommandClass::~CursorPositionCommandClass()
CursorPositionCommandClass::~CursorPositionCommandClass()
{
}

// gamemd 0x537E80 CursorPositionCommandClass::GetName() const
char const * CursorPositionCommandClass::GetName() const
{
	return "CursorCheat"; // 0x827ADC
}

// gamemd 0x537E90 CursorPositionCommandClass::GetUIName() const
WideChar const * CursorPositionCommandClass::GetUIName() const
{
	return StringTable::LoadString("GUI:CursorCheat", nullptr, InitSource, 0x2027); // 0x827AE8
}

// gamemd 0x537EB0 CursorPositionCommandClass::GetUICategory() const
WideChar const * CursorPositionCommandClass::GetUICategory() const
{
	return StringTable::LoadString("GUI:Debug", nullptr, InitSource, 0x2028); // 0x827AF8
}

// gamemd 0x537ED0 CursorPositionCommandClass::GetUIDescription() const
WideChar const * CursorPositionCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("DESC:CursorCheat", nullptr, InitSource, 0x2029); // 0x827B04
}

// gamemd 0x537EF0 CursorPositionCommandClass::Execute(WWKey) const
void CursorPositionCommandClass::Execute(unsigned) const
{
	ToolTipManager::DebugCellTips = !ToolTipManager::DebugCellTips; // 0xA8F7D8
}

unsigned TauntCommandClass::LastTime = 0xFFFFFFFFu; // 0x825C88

// gamemd 0x536290 TauntCommandClass::TauntCommandClass(int) (?)
TauntCommandClass::TauntCommandClass(int number) : Number(number)
{
}

// gamemd 0x536580 TauntCommandClass::~TauntCommandClass() (?)
TauntCommandClass::~TauntCommandClass()
{
}

// gamemd 0x5362B0 TauntCommandClass::GetName() const (?)
char const * TauntCommandClass::GetName() const
{
	std::snprintf(NameBuffer, sizeof(NameBuffer), "Taunt_%d", Number); // 0x7C8EF4 sprintf, 0x8271F8
	return NameBuffer;
}

// gamemd 0x5362D0 TauntCommandClass::GetUIName() const (?)
WideChar const * TauntCommandClass::GetUIName() const
{
	// The label at 0x827204.
	WideChar const * const format = StringTable::LoadString("TXT_TAUNT_NUMBER", nullptr, InitSource, 0x1900);
	Format(format, Number); // 0x7CA564 swprintf
	return TextBuffer;
}

// gamemd 0x536300 TauntCommandClass::GetUICategory() const (?)
WideChar const * TauntCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_TAUNT", nullptr, InitSource, 0x1905); // 0x827218
}

// gamemd 0x536320 TauntCommandClass::GetUIDescription() const (?)
WideChar const * TauntCommandClass::GetUIDescription() const
{
	// The label at 0x827224.
	WideChar const * const format = StringTable::LoadString("TXT_TAUNT_DESC", nullptr, InitSource, 0x1909);
	Format(format, Number); // 0x7CA564 swprintf
	return TextBuffer;
}

// gamemd 0x536350 TauntCommandClass::Execute(WWKey) const (?)
void TauntCommandClass::Execute(unsigned) const
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	int const mode = session.GameMode;
	if (mode != 3 && mode != 4) {
		return;
	}
	if (session.MultiplayerObserver != 0) { // 0xA8B538
		return;
	}
	unsigned const now = Platform_TimeGetTime(); // 0x7E1530 timeGetTime
	// Signed: a clock that went back counts as too soon.
	if (LastTime != 0xFFFFFFFFu && static_cast<int>(now - LastTime) <= 5000) { // 0x825C88
		return;
	}
	if (!((session.LANTaunts && mode == 3) || (session.WOLTaunts && mode == 4))) { // 0xA8D110, 0xA8D111
		return;
	}
	LastTime = now;

	// The packet on the stack (0x1C7 bytes go out): only the fields below
	// are written; the rest is whatever the stack held.
	alignas(GlobalPacketType) unsigned char bytes[sizeof(GlobalPacketType)];
	if constexpr (Fixes::Enabled) {
		// FIX TauntPacketZeroed: the executable sends the stack's bytes past
		// the fields it writes (garbage C++ cannot reproduce); this zeroes
		// the packet first.
		std::memset(bytes, 0, sizeof(bytes));
	}
	GlobalPacketType & packet = *reinterpret_cast<GlobalPacketType *>(bytes);
	packet.Command = 0x1D;
	NodeNameType const * const first = NodeNameType::Array.Items[0]; // 0xA8DA78
	// strcpy (in line) of the narrowed name (0x7350C0).
	char const * const narrow = WideToCharRing(first->Name);
	if constexpr (Fixes::Enabled) {
		// FIX TauntNameBound: the executable copies the whole narrowed
		// name, past the 43 bytes of the field for a longer one; this
		// stops at the field.
		std::size_t n = 0;
		while (n + 1 < sizeof(packet.Name) && narrow[n] != 0) {
			packet.Name[n] = narrow[n];
			++n;
		}
		packet.Name[n] = 0;
	} else {
		std::strcpy(packet.Name, narrow);
	}
	std::memcpy(bytes + 0x31, &session.PlayerColor, 4); // 0xA8B394
	unsigned const crc = Game::Name_CRC(Game::NetworkText); // 0x5DAC00 on 0xA8D610
	std::memcpy(bytes + 0x35, &crc, 4);
	// The taunt's number in the low four bits, the first node's country's
	// low four bits above them (an 8-bit shift of its first byte).
	unsigned char const code = static_cast<unsigned char>(
		(Number & 0xF) | (static_cast<unsigned char>(first->Country << 4) & 0xF0)); // +0x4B
	bytes[0x30] = code;
	// Heard here first (the byte in CL; the rest of ECX is whatever
	// Name_CRC left, and PlayTaunt reads only the low eight bits).
	VoxClass::PlayTaunt(code); // 0x752B70

	packet.ChatMask = 0; // +0x2F
	IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
	int const count = HouseClass::ArrayCount; // 0xA80238, read once
	for (int i = 0; i < count; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i]; // 0xA8022C
		if (house == nullptr || !house->Type->Multiplay || !Game::IsRecipient(session, i)) { // +0x34; +0x1A5; 0xA8D108
			continue;
		}
		// The connections named like the house (wcscmp 0x7CA5D3).
		int const connections = ipx.Num_Connections(); // 0x540F90
		for (int j = 0; j < connections; ++j) {
			int const id = ipx.Connection_ID(j); // 0x540FA0
			WideChar const * const name = ipx.Connection_Name(id); // 0x540FC0
			if (std::u16string_view(house->UIName) != std::u16string_view(name)) { // +0x1602A
				continue;
			}
			IPXAddressClass * const address = ipx.Connection_Address(id); // 0x541000
			if (!Game::Network::UseRouteServer) { // 0xA8DBA0
				ipx.Send_Global_Message(&packet, 0x1C7, 1, address, 0, 0); // 0x5410F0
				ipx.Service(); // 0x541820
			} else {
				packet.ChatMask |= static_cast<unsigned char>(OwnerTalkClass::Instance.GetChannel(id)); // 0x663D60 on 0xB052D0
			}
		}
	}
	if (Game::Network::UseRouteServer && packet.ChatMask != 0) {
		ipx.Send_Global_Message(&packet, 0x1C7, 1, reinterpret_cast<IPXAddressClass const *>(first->Address), 0,
			0); // +0x28
		ipx.Service();
	}
}

// gamemd 0x537B40 ScreenCaptureCommandClass::ScreenCaptureCommandClass() (?)
ScreenCaptureCommandClass::ScreenCaptureCommandClass()
{
}

// gamemd 0x538440 ScreenCaptureCommandClass::~ScreenCaptureCommandClass() (?)
ScreenCaptureCommandClass::~ScreenCaptureCommandClass()
{
}

// gamemd 0x537B50 ScreenCaptureCommandClass::GetName() const (?)
char const * ScreenCaptureCommandClass::GetName() const
{
	return "ScreenCapture"; // 0x827A18
}

// gamemd 0x537B80 ScreenCaptureCommandClass::GetUIName() const (?)
WideChar const * ScreenCaptureCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_SCRNCAP", nullptr, InitSource, 0x1F88); // 0x827A28
}

// gamemd 0x537B60 ScreenCaptureCommandClass::GetUICategory() const (?)
WideChar const * ScreenCaptureCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1F87); // 0x826FEC
}

// gamemd 0x537BA0 ScreenCaptureCommandClass::GetUIDescription() const (?)
WideChar const * ScreenCaptureCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_SCRNCAP_DESC", nullptr, InitSource, 0x1F89); // 0x827A34
}

// gamemd 0x537BC0 ScreenCaptureCommandClass::Execute(WWKey) const (?)
void ScreenCaptureCommandClass::Execute(unsigned) const
{
	LTRBStruct client;
	if (Platform::Get_Client_Rect(Game::hWnd, &client) == 0) { // 0x7E14C4; 0xB73550
		return;
	}
	Point2D corner{client.Left, client.Top};
	if (Platform::Client_To_Screen(Game::hWnd, &corner) == 0) { // 0x7E14B8
		return;
	}
	// The bottom right corner is turned too, only for its answer.
	Point2D far{client.Right, client.Bottom};
	if (Platform::Client_To_Screen(Game::hWnd, &far) == 0) {
		return;
	}
	Surface * const hidden = DSurface::Hidden; // 0x88730C
	RectangleStruct from(corner.X, corner.Y, client.Right + 1, client.Bottom + 1);
	if (from.Width >= hidden->GetWidth()) { // slot 31
		from.Width = hidden->GetWidth();
	}
	if (from.Height >= hidden->GetHeight()) { // slot 32
		from.Height = hidden->GetHeight();
	}
	WWMouseClass::Instance->HideCursor(); // 0x887640; slot 3
	RectangleStruct const to(0, 0, hidden->GetWidth(), hidden->GetHeight());
	hidden->CopyFromPart(&to, DSurface::Primary, &from, false, true); // slot 2; 0x887308
	WWMouseClass::Instance->ShowCursor(); // slot 4

	// The first picture name not taken (sprintf 0x7C8EF4, "SCRN%04d.pcx"
	// 0x827A48; each probe a CCFileClass's Exists, slot 5).
	char name[0x80];
	int number = -1;
	bool taken;
	do {
		++number;
		if constexpr (Library::Points) {
			// LIBRARY Alpha5 ScreenshotFileName (1.08).
			// LIBRARY Gamma1 bitmap screenshots (0.1): SCRN<nnnn>.bmp.
			if (!Library::Alpha5::Screenshot_Name(name, sizeof name, number)
				&& !Library::Gamma1::Screenshot_Name(name, sizeof name, number)) {
				std::snprintf(name, sizeof name, "SCRN%04d.pcx", number);
			}
		} else {
			std::snprintf(name, sizeof name, "SCRN%04d.pcx", number);
		}
		CCFileClass probe(name); // 0x4739F0
		taken = probe.Exists(false);
	} while (taken);
	CCFileClass file(name);
	bool written = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 bitmap screenshots (0.1): the picture as a BMP.
		written = Library::Gamma1::Write_Screenshot(&file, hidden);
	}
	if (!written) {
		Write_PCX_File(&file, hidden, &FileSystem::TEMPERAT_PAL); // 0x7B05C0; 0x885780
	}
}
