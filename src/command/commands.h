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
	~DeleteCommandClass() override;
	char const * GetName() const override;
	WideChar const * GetUIName() const override;
	WideChar const * GetUICategory() const override;
	WideChar const * GetUIDescription() const override;
	// The planning node or the beacon under the mouse is deleted
	// (Game::DeletePlanningNodeOrBeacon).
	void Execute(unsigned key) const override;
};
