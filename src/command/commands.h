#pragma once

#include "command/commandclass.h"

// The keyboard commands derived from CommandClass (YRpp CommandClass.h
// lists their names), one class per command, no fields. Each has a
// deleting destructor that only sets the vtable back to CommandClass's
// (0x7EBE3C), its INI name (slot 1), the name, category and description
// the options dialog shows (slots 2 to 4: string-table texts asked for
// with "D:\ra2mdpost\Init.CPP" and a line), CommandClass's slots 5 to 7,
// and its action (slot 8, Execute). Wave 18b, middle range.

// The next selectable object (vtable 0x7EB9DC): "NextObject",
// TXT_NEXT_OBJECT, TXT_SELECTION, TXT_NEXT_OBJECT_DESC.
class NextObjectCommandClass : public CommandClass
{
public:
	~NextObjectCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;

	// The power toggle, planning, repair and sell modes end; then the
	// object MapClass::NextObject finds after the first selected one (none:
	// from the start) becomes the only one selected (MapClass::
	// UnselectAll, slot 83), the view centres on the selection and the
	// sidebar is redrawn (RedrawSidebar(1)).
	void Execute(unsigned key) const override;
};

// The previous selectable object (vtable 0x7EBA04): "PreviousObject",
// TXT_PREV_OBJECT, TXT_SELECTION, TXT_PREV_OBJECT_DESC. Execute is
// NextObjectCommandClass's with DisplayClass::NextObject (the walk the
// other way round).
class PrevObjectCommandClass : public CommandClass
{
public:
	~PrevObjectCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	void Execute(unsigned key) const override;
};

// The selection and view commands (wave 18b, middle range, second
// part): command/commandorders.cpp.

// StopCommandClass (vtable 0x7EBA7C): "StopObject", TXT_STOP_OBJECT,
// TXT_CONTROL, TXT_STOP_OBJECT_DESC.
class StopCommandClass : public CommandClass
{
public:
	~StopCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The selection stops (Game::StopSelected).
	void Execute(unsigned key) const override;
};

// DeployCommandClass (vtable 0x7EBA2C): "DeployObject", TXT_DEPLOY_OBJECT,
// TXT_CONTROL, TXT_DEPLOY_OBJECT_DESC.
class DeployCommandClass : public CommandClass
{
public:
	~DeployCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The selection deploys (Game::DeploySelected).
	void Execute(unsigned key) const override;
};

// AllToCheerCommandClass (vtable 0x7EBA54): "AllToCheer", Cmnd:AllCheer,
// TXT_CONTROL, Cmnd:AllCheerDesc.
class AllToCheerCommandClass : public CommandClass
{
public:
	~AllToCheerCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The player's soldiers cheer (Game::Cheer).
	void Execute(unsigned key) const override;
};

// GuardCommandClass (vtable 0x7EBAA4): "GuardObject", TXT_GUARD,
// TXT_CONTROL, TXT_GUARD_DESC.
class GuardCommandClass : public CommandClass
{
public:
	~GuardCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The selection guards (Game::GuardSelected).
	void Execute(unsigned key) const override;
};

// ScatterCommandClass (vtable 0x7EBACC): "ScatterObject", TXT_SCATTER,
// TXT_CONTROL, TXT_SCATTER_DESC.
class ScatterCommandClass : public CommandClass
{
public:
	~ScatterCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The selection scatters (Game::ScatterSelected).
	void Execute(unsigned key) const override;
};

// CenterViewCommandClass (vtable 0x7EBAF4): "CenterView", TXT_CENTER_VIEW,
// TXT_SELECTION, TXT_CENTER_VIEW_DESC.
class CenterViewCommandClass : public CommandClass
{
public:
	~CenterViewCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// With a selection, the view centres on it and the sidebar is redrawn
	// (MapClass::CenterMap, RedrawSidebar(1)); nothing without one.
	void Execute(unsigned key) const override;
};

// CenterBaseCommandClass (vtable 0x7EBB1C): "CenterBase", TXT_CENTER_BASE,
// TXT_SELECTION, TXT_CENTER_BASE_DESC.
class CenterBaseCommandClass : public CommandClass
{
public:
	~CenterBaseCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The view jumps to the player's base (TacticalClass::JumpToPlayerBase).
	void Execute(unsigned key) const override;
};

// AllianceCommandClass (vtable 0x7EBB44): "ToggleAlliance", TXT_ALLIANCE,
// TXT_CONTROL, TXT_ALLIANCE_DESC.
class AllianceCommandClass : public CommandClass
{
public:
	~AllianceCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The first selected object's owner is allied with or left
	// (Game::AllyWithSelectedOwner).
	void Execute(unsigned key) const override;
};

// ToggleRepairCommandClass (vtable 0x7EBB6C): "ToggleRepair",
// TXT_REPAIR_MODE, TXT_INTERFACE, TXT_REPAIR_MODE_DESC.
class ToggleRepairCommandClass : public CommandClass
{
public:
	~ToggleRepairCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The repair mode toggled (DisplayClass::SetRepairMode(-1)).
	void Execute(unsigned key) const override;
};

// ToggleSellCommandClass (vtable 0x7EBB94): "ToggleSell", TXT_SELL_MODE,
// TXT_INTERFACE, TXT_SELL_MODE_DESC.
class ToggleSellCommandClass : public CommandClass
{
public:
	~ToggleSellCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The sell mode toggled (DisplayClass::SetSellMode(-1)).
	void Execute(unsigned key) const override;
};

// CenterREventCommandClass (vtable 0x7EBBE4): "CenterOnRadarEvent",
// TXT_RADAR_EVENT, TXT_INTERFACE, TXT_RADAR_EVENT_DESC.
class CenterREventCommandClass : public CommandClass
{
public:
	~CenterREventCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The view jumps to the last radar event (Game::JumpToLastEvent).
	void Execute(unsigned key) const override;
};

// DeleteCommandClass (vtable 0x7EBF7C): "Delete", Cmnd:Delete,
// TXT_INTERFACE, Cmnd:DeleteDesc.
class DeleteCommandClass : public CommandClass
{
public:
	DeleteCommandClass();
	~DeleteCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The planning node or the beacon under the mouse is deleted
	// (Game::DeletePlanningNodeOrBeacon).
	void Execute(unsigned key) const override;
};

// The team, sidebar, planning, selection, bookmark and debug commands
// (wave 19b, middle range): command/commandkeys.cpp. The team commands
// keep their team number (+0x04); the others have no fields. Slots 5 to 7
// are CommandClass's unless a class declares them.

// CreateTeamCommandClass (vtable 0x7EB84C): "TeamCreate_%d",
// TXT_CREATE_TEAM, TXT_TEAM, TXT_CREATE_TEAM_DESC.
// The INI name and the two texts are formatted with Number into buffers
// all four team commands share (sprintf into 0xA8F5B4, swprintf of the
// string-table text into 0xA8F654): each call overwrites the last answer.
class CreateTeamCommandClass : public CommandClass
{
public:
	explicit CreateTeamCommandClass(int number);
	~CreateTeamCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The selection becomes team Number (Game::CreateTeam).
	void Execute(unsigned key) const override;

	// (?) The team the command is for (0 to 9). Named by behavior.
	int Number; // +0x04
};

// SelectTeamCommandClass (vtable 0x7EBE64): "TeamSelect_%d",
// TXT_SELECT_TEAM, TXT_TEAM, TXT_SELECT_TEAM_DESC.
// The INI name and the two texts are formatted with Number into buffers
// all four team commands share (sprintf into 0xA8F5B4, swprintf of the
// string-table text into 0xA8F654): each call overwrites the last answer.
class SelectTeamCommandClass : public CommandClass
{
public:
	explicit SelectTeamCommandClass(int number);
	~SelectTeamCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// Team Number is selected, or the view centred on it when pressed
	// twice (Game::SelectTeam).
	void Execute(unsigned key) const override;

	// (?) The team the command is for (0 to 9). Named by behavior.
	int Number; // +0x04
};

// AddTeamCommandClass (vtable 0x7EBE8C): "TeamAddSelect_%d",
// TXT_ADD_SELECT_TEAM, TXT_TEAM, TXT_ADD_SELECT_TEAM_DESC.
// The INI name and the two texts are formatted with Number into buffers
// all four team commands share (sprintf into 0xA8F5B4, swprintf of the
// string-table text into 0xA8F654): each call overwrites the last answer.
class AddTeamCommandClass : public CommandClass
{
public:
	explicit AddTeamCommandClass(int number);
	~AddTeamCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// Team Number joins the selection (Game::AddTeam).
	void Execute(unsigned key) const override;

	// (?) The team the command is for (0 to 9). Named by behavior.
	int Number; // +0x04
};

// CenterTeamCommandClass (vtable 0x7EBEB4): "TeamCenter_%d",
// TXT_CENTER_TEAM, TXT_TEAM, TXT_CENTER_TEAM_DESC.
// The INI name and the two texts are formatted with Number into buffers
// all four team commands share (sprintf into 0xA8F5B4, swprintf of the
// string-table text into 0xA8F654): each call overwrites the last answer.
class CenterTeamCommandClass : public CommandClass
{
public:
	explicit CenterTeamCommandClass(int number);
	~CenterTeamCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The view is centred on team Number (Game::CenterOnTeam).
	void Execute(unsigned key) const override;

	// (?) The team the command is for (0 to 9). Named by behavior.
	int Number; // +0x04
};

// SetStructureTabCommandClass (vtable 0x7EB8EC): "StructureTab",
// TXT_STRUCTURE_TAB, TXT_INTERFACE, TXT_STRUCTURE_TAB_DESC.
class SetStructureTabCommandClass : public CommandClass
{
public:
	~SetStructureTabCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// When the structure strip lists anything (StripClass::HasCameos) it is
	// shown (SidebarClass::SetTab(0)); then, when the tab follows a building
	// (TechnoClass::SidebarTabObjects[0]), the player starts placing it:
	// HouseClass::BeginPlacement with the building's factory (slot 100,
	// FindFactory(false, false)).
	void Execute(unsigned key) const override;
};

// SetDefenseTabCommandClass (vtable 0x7EB8C4): "DefenseTab",
// TXT_DEFENSE_TAB, TXT_INTERFACE, TXT_DEFENSE_TAB_DESC.
class SetDefenseTabCommandClass : public CommandClass
{
public:
	~SetDefenseTabCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// SetStructureTabCommandClass's with the defense strip (1) and
	// SidebarTabObjects[1].
	void Execute(unsigned key) const override;
};

// SetInfantryTabCommandClass (vtable 0x7EB874): "InfantryTab",
// TXT_INFANTRY_TAB, TXT_INTERFACE, TXT_INFANTRY_TAB_DESC.
class SetInfantryTabCommandClass : public CommandClass
{
public:
	~SetInfantryTabCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The infantry strip (2) shown when it lists anything.
	void Execute(unsigned key) const override;
};

// SetUnitTabCommandClass (vtable 0x7EB89C): "UnitTab", TXT_UNIT_TAB,
// TXT_INTERFACE, TXT_UNIT_TAB_DESC.
class SetUnitTabCommandClass : public CommandClass
{
public:
	~SetUnitTabCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The vehicle strip (3) shown when it lists anything.
	void Execute(unsigned key) const override;
};

// PlanningModeCommandClass (vtable 0x7EB9B4): "PlanningMode",
// Cmnd:PlanningMode, TXT_CONTROL, Cmnd:PlanningModeDesc.
class PlanningModeCommandClass : public CommandClass
{
public:
	~PlanningModeCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// Slot 5: true with Shift, Ctrl or Alt held (bits 0x700): the key
	// runs this command whatever modifiers come with it.
	bool PreventCombinationOverride(unsigned key) const override;
	// Slot 6: true, so Execute also sees the release.
	bool ExtraTriggerCondition(unsigned key) const override;
	// Slot 7: true for a key going down (bit 0x800 clear).
	bool CheckLoop55E020(unsigned key) const override;
	// The key going down enters the planning mode (Game::EnterPlanningMode),
	// its release leaves it (LeavePlanningMode); `button` false both times.
	void Execute(unsigned key) const override;
};

// CombatantSelectCommandClass (vtable 0x7EB98C): "CombatantSelect",
// Cmnd:CombatantSelect, TXT_SELECTION, Cmnd:CombatantSelectDesc.
class CombatantSelectCommandClass : public CommandClass
{
public:
	~CombatantSelectCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// Slot 5: true with Shift held (bit 0x100).
	bool PreventCombinationOverride(unsigned key) const override;
	// The selection command of the upper range (0x732280, the combatants among the selection), told
	// whether Shift is up (bit 0x100 clear).
	void Execute(unsigned key) const override;
};

// TypeSelectCommandClass (vtable 0x7EB964): "TypeSelect", Cmnd:TypeSelect,
// TXT_SELECTION, Cmnd:TypeSelectDesc.
class TypeSelectCommandClass : public CommandClass
{
public:
	~TypeSelectCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// Slots 5 to 7: true with Shift held (bit 0x100); true; true for a key
	// going down (bit 0x800 clear).
	bool PreventCombinationOverride(unsigned key) const override;
	bool ExtraTriggerCondition(unsigned key) const override;
	bool CheckLoop55E020(unsigned key) const override;
	// The key going down starts the select-by-type mode (0x732CA0), its
	// release ends it (0x732CC0, which selects by type after a short press).
	void Execute(unsigned key) const override;
};

// HealthNavCommandClass (vtable 0x7EB93C): "HealthNav",
// Cmnd:HealthNavigation, TXT_SELECTION, Cmnd:HealthNavigationDesc.
class HealthNavCommandClass : public CommandClass
{
public:
	~HealthNavCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// Slot 5: true with Shift held (bit 0x100).
	bool PreventCombinationOverride(unsigned key) const override;
	// The selection command of the upper range (0x733380, the health navigation), told
	// whether Shift is up (bit 0x100 clear).
	void Execute(unsigned key) const override;
};

// VeterancyNavCommandClass (vtable 0x7EB914): "VeterancyNav",
// Cmnd:VetNavigation, TXT_SELECTION, Cmnd:VetNavigationDesc.
class VeterancyNavCommandClass : public CommandClass
{
public:
	~VeterancyNavCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// Slot 5: true with Shift held (bit 0x100).
	bool PreventCombinationOverride(unsigned key) const override;
	// The selection command of the upper range (0x7336C0, the veterancy navigation), told
	// whether Shift is up (bit 0x100 clear).
	void Execute(unsigned key) const override;
};

// BeaconPlacementCommandClass (vtable 0x7EBBBC): "PlaceBeacon",
// TXT_PLACE_BEACON, TXT_INTERFACE, TXT_PLACE_BEACON_DESC.
class BeaconPlacementCommandClass : public CommandClass
{
public:
	~BeaconPlacementCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// In a multiplayer game (GameMode neither 0 nor 5, skirmish) the beacon
	// placement mode ends (Game::CancelBeaconMode).
	void Execute(unsigned key) const override;
};

// SidebarUpCommandClass (vtable 0x7EBC34): "SidebarUp", TXT_SIDEBAR_UP,
// TXT_INTERFACE, TXT_SIDEBAR_UP_DESC.
class SidebarUpCommandClass : public CommandClass
{
public:
	~SidebarUpCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The showing strip scrolls one row up (SidebarClass::Scroll(true, -1)).
	void Execute(unsigned key) const override;
};

// SidebarDownCommandClass (vtable 0x7EBC0C): "SidebarDown",
// TXT_SIDEBAR_DOWN, TXT_INTERFACE, TXT_SIDEBAR_DOWN_DESC.
class SidebarDownCommandClass : public CommandClass
{
public:
	~SidebarDownCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The showing strip scrolls one row down (Scroll(false, -1)).
	void Execute(unsigned key) const override;
};

// OptionsCommandClass (vtable 0x7EBC5C): "Options", TXT_OPTIONS,
// TXT_INTERFACE, TXT_OPTIONS_DESC.
class OptionsCommandClass : public CommandClass
{
public:
	~OptionsCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// An Options event is queued (EventClass::Queue_Options).
	void Execute(unsigned key) const override;
};

// View1CommandClass (vtable 0x7EBD9C): "View1", TXT_VIEW_BOOKMARK1,
// TXT_INTERFACE, TXT_VIEW_BOOKMARK1_DESC.
class View1CommandClass : public CommandClass
{
public:
	~View1CommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The view is centred on bookmark 1 (ScenarioClass::View1): the cell's
	// centre at the ground's height there (MapClass::GetZPos); while a
	// building is being placed (DisplayClass::CurrentBuildingType) the
	// placement goes to where the mouse is (SetCursorPos with the zero
	// cell).
	void Execute(unsigned key) const override;
};

// View2CommandClass (vtable 0x7EBD74): "View2", TXT_VIEW_BOOKMARK2,
// TXT_INTERFACE, TXT_VIEW_BOOKMARK2_DESC.
class View2CommandClass : public CommandClass
{
public:
	~View2CommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// View1CommandClass's with bookmark 2 (ScenarioClass::View2).
	void Execute(unsigned key) const override;
};

// View3CommandClass (vtable 0x7EBD4C): "View3", TXT_VIEW_BOOKMARK3,
// TXT_INTERFACE, TXT_VIEW_BOOKMARK3_DESC.
class View3CommandClass : public CommandClass
{
public:
	~View3CommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// View1CommandClass's with bookmark 3 (ScenarioClass::View3).
	void Execute(unsigned key) const override;
};

// View4CommandClass (vtable 0x7EBD24): "View4", TXT_VIEW_BOOKMARK4,
// TXT_INTERFACE, TXT_VIEW_BOOKMARK4_DESC.
class View4CommandClass : public CommandClass
{
public:
	~View4CommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// View1CommandClass's with bookmark 4 (ScenarioClass::View4).
	void Execute(unsigned key) const override;
};

// SetView1CommandClass (vtable 0x7EBCFC): "SetView1", TXT_SET_BOOKMARK1,
// TXT_INTERFACE, TXT_SET_BOOKMARK1_DESC.
class SetView1CommandClass : public CommandClass
{
public:
	~SetView1CommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// Bookmark 1 (ScenarioClass::View1) becomes the cell at the view's
	// position (TacticalClass::GetTacticalCoord1InView, CoordsToCell).
	void Execute(unsigned key) const override;
};

// SetView2CommandClass (vtable 0x7EBCD4): "SetView2", TXT_SET_BOOKMARK2,
// TXT_INTERFACE, TXT_SET_BOOKMARK2_DESC.
class SetView2CommandClass : public CommandClass
{
public:
	~SetView2CommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// SetView1CommandClass's with bookmark 2 (ScenarioClass::View2).
	void Execute(unsigned key) const override;
};

// SetView3CommandClass (vtable 0x7EBCAC): "SetView3", TXT_SET_BOOKMARK3,
// TXT_INTERFACE, TXT_SET_BOOKMARK3_DESC.
class SetView3CommandClass : public CommandClass
{
public:
	~SetView3CommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// SetView1CommandClass's with bookmark 3 (ScenarioClass::View3).
	void Execute(unsigned key) const override;
};

// SetView4CommandClass (vtable 0x7EBC84): "SetView4", TXT_SET_BOOKMARK4,
// TXT_INTERFACE, TXT_SET_BOOKMARK4_DESC.
class SetView4CommandClass : public CommandClass
{
public:
	~SetView4CommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// SetView1CommandClass's with bookmark 4 (ScenarioClass::View4).
	void Execute(unsigned key) const override;
};

// FollowCommandClass (vtable 0x7EBDC4): "Follow", TXT_FOLLOW,
// TXT_INTERFACE, TXT_FOLLOW_DESC.
class FollowCommandClass : public CommandClass
{
public:
	~FollowCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// With a selection and the view following nothing, the view follows the
	// first selected object (DisplayClass::SetObjectToFollow); otherwise it
	// stops following.
	void Execute(unsigned key) const override;
};

// MultiplayerDebugCommandClass (vtable 0x7EBE14): "MultiplayerDebug",
// L"Multiplayer debug info", L"Debug", L"Turns multiplayer debug on or
// off.".
class MultiplayerDebugCommandClass : public CommandClass
{
public:
	~MultiplayerDebugCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// While EnableMPDebug is set, DrawMPDebugStats is switched (on to off,
	// off to on).
	void Execute(unsigned key) const override;
};

// MultiplayerSyncCommandClass (vtable 0x7EBDEC): "ExtraSyncChecking",
// L"Game sync logging", L"Debug", L"Turns extra game sync logging on or
// off.".
class MultiplayerSyncCommandClass : public CommandClass
{
public:
	~MultiplayerSyncCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// Game::EnableMPSyncDebug is switched and the message list says so
	// ("Extra sync info ON" / "OFF", colour scheme 3, style 0x4046, 150
	// ticks, with the sound).
	void Execute(unsigned key) const override;
};

// PageUserCommandClass (vtable 0x7EBF2C): "PageUser", TXT_PAGEUSER,
// TXT_INTERFACE, TXT_PAGEUSER_DESC.
class PageUserCommandClass : public CommandClass
{
public:
	PageUserCommandClass();
	~PageUserCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// In an Internet game (GameMode 4) a PageUser event is queued.
	void Execute(unsigned key) const override;
};

// CursorPositionCommandClass (vtable 0x7EBF54): "CursorCheat",
// GUI:CursorCheat, GUI:Debug, DESC:CursorCheat.
class CursorPositionCommandClass : public CommandClass
{
public:
	CursorPositionCommandClass();
	~CursorPositionCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The cursor cell tips are switched (ToolTipManager::DebugCellTips:
	// the cursor's cell coordinates as the map's tip).
	void Execute(unsigned key) const override;
};

// TauntCommandClass (vtable 0x7EBEDC; wave 23a): "Taunt_%d",
// TXT_TAUNT_NUMBER, TXT_TAUNT, TXT_TAUNT_DESC (the INI name and the two
// texts formatted with Number into the team commands' shared buffers).
class TauntCommandClass : public CommandClass
{
public:
	explicit TauntCommandClass(int number);
	~TauntCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// In a LAN (GameMode 3) or Internet (4) game, not as an observer, at
	// most once in 5,000 ms (LastTime; the first time always) and only
	// with taunts on for that kind of game (SessionClass::LANTaunts,
	// WOLTaunts): the taunt (global packet 0x1D: the first node's name
	// narrowed, at +0x30 the code Number & 0xF with the first node's
	// country << 4, at +0x31 SessionClass::PlayerColor, at +0x35
	// Game::NetworkText's CRC) is played here (VoxClass::PlayTaunt) and
	// sent as a chat is: to each house of a multiplayer type that the chat
	// would reach (SessionClass::ChatRecipients by house index) through
	// every connection named like the house, or, through the route server
	// (Network::UseRouteServer), those connections' channels gathered in
	// the packet's +0x2F and one packet sent to the first node's address.
	void Execute(unsigned key) const override;

	// (?) The taunt's number (1 to 8). Named by behavior.
	int Number; // +0x04

	// (?) The system clock (timeGetTime) at the last taunt sent; -1 before
	// the first. Named by behavior.
	static unsigned LastTime; // 0x825C88
};

// ScreenCaptureCommandClass (vtable 0x7EBF04; wave 23a): "ScreenCapture",
// TXT_SCRNCAP, TXT_INTERFACE, TXT_SCRNCAP_DESC.
class ScreenCaptureCommandClass : public CommandClass
{
public:
	ScreenCaptureCommandClass();
	~ScreenCaptureCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// With the game window's client rectangle and both its corners on the
	// screen (GetClientRect, ClientToScreen; nothing when any fails): with
	// the cursor hidden, the primary surface from the client's top left
	// corner (screen coordinates), right + 1 by bottom + 1 pixels (cut to
	// the hidden surface's size), is copied into the whole hidden surface
	// (CopyFromPart, not transparent); the cursor shown again. The picture
	// goes to the first SCRN<nnnn>.pcx (from 0000) that does not exist yet
	// (Write_PCX_File with the temperate palette).
	void Execute(unsigned key) const override;
};
