// The selection, view and mode commands of command/commands.h (wave
// 18b, middle range): each one's names and texts and its action, the
// action a single call of the helper the command stands for.

#include "command/commands.h"

#include "display/displayclass.h"
#include "game/uicommands.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "tactical/tacticalclass.h"
#include "text/stringtable.h"

namespace {

// The source file the commands' texts name to the string table.
char const InitSource[] = "D:\\ra2mdpost\\Init.CPP"; // 0x825FB8

} // namespace

// gamemd 0x538280 StopCommandClass::~StopCommandClass()
StopCommandClass::~StopCommandClass()
{
}

// gamemd 0x536B10 StopCommandClass::GetName() const
char const * StopCommandClass::GetName() const
{
	return "StopObject"; // 0x8273E8
}

// gamemd 0x536B20 StopCommandClass::GetUIName() const
WideChar const * StopCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_STOP_OBJECT", nullptr, InitSource, 0x1ACA); // 0x8273F4
}

// gamemd 0x536B40 StopCommandClass::GetUICategory() const
WideChar const * StopCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_CONTROL", nullptr, InitSource, 0x1ACC); // 0x82729C
}

// gamemd 0x536B60 StopCommandClass::GetUIDescription() const
WideChar const * StopCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_STOP_OBJECT_DESC", nullptr, InitSource, 0x1ACE); // 0x827404
}

// gamemd 0x536B80 StopCommandClass::Execute(WWKey) const
void StopCommandClass::Execute(unsigned) const
{
	Game::StopSelected(); // 0x730EA0
}

// gamemd 0x5382C0 DeployCommandClass::~DeployCommandClass()
DeployCommandClass::~DeployCommandClass()
{
}

// gamemd 0x536C10 DeployCommandClass::GetName() const
char const * DeployCommandClass::GetName() const
{
	return "DeployObject"; // 0x82744C
}

// gamemd 0x536C20 DeployCommandClass::GetUIName() const
WideChar const * DeployCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_DEPLOY_OBJECT", nullptr, InitSource, 0x1AF7); // 0x82745C
}

// gamemd 0x536C40 DeployCommandClass::GetUICategory() const
WideChar const * DeployCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_CONTROL", nullptr, InitSource, 0x1AF9);
}

// gamemd 0x536C60 DeployCommandClass::GetUIDescription() const
WideChar const * DeployCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_DEPLOY_OBJECT_DESC", nullptr, InitSource, 0x1AFB); // 0x827470
}

// gamemd 0x536C80 DeployCommandClass::Execute(WWKey) const
void DeployCommandClass::Execute(unsigned) const
{
	Game::DeploySelected(); // 0x730AF0
}

// gamemd 0x5382A0 AllToCheerCommandClass::~AllToCheerCommandClass()
AllToCheerCommandClass::~AllToCheerCommandClass()
{
}

// gamemd 0x536B90 AllToCheerCommandClass::GetName() const
char const * AllToCheerCommandClass::GetName() const
{
	return "AllToCheer"; // 0x82741C
}

// gamemd 0x536BA0 AllToCheerCommandClass::GetUIName() const
WideChar const * AllToCheerCommandClass::GetUIName() const
{
	return StringTable::LoadString("Cmnd:AllCheer", nullptr, InitSource, 0x1ADC); // 0x827428
}

// gamemd 0x536BC0 AllToCheerCommandClass::GetUICategory() const
WideChar const * AllToCheerCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_CONTROL", nullptr, InitSource, 0x1ADE);
}

// gamemd 0x536BE0 AllToCheerCommandClass::GetUIDescription() const
WideChar const * AllToCheerCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("Cmnd:AllCheerDesc", nullptr, InitSource, 0x1AE0); // 0x827438
}

// gamemd 0x536C00 AllToCheerCommandClass::Execute(WWKey) const
void AllToCheerCommandClass::Execute(unsigned) const
{
	Game::Cheer(); // 0x730F30
}

// gamemd 0x538260 GuardCommandClass::~GuardCommandClass()
GuardCommandClass::~GuardCommandClass()
{
}

// gamemd 0x536C90 GuardCommandClass::GetName() const
char const * GuardCommandClass::GetName() const
{
	return "GuardObject"; // 0x827488
}

// gamemd 0x536CA0 GuardCommandClass::GetUIName() const
WideChar const * GuardCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_GUARD", nullptr, InitSource, 0x1B13); // 0x827494
}

// gamemd 0x536CC0 GuardCommandClass::GetUICategory() const
WideChar const * GuardCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_CONTROL", nullptr, InitSource, 0x1B15);
}

// gamemd 0x536CE0 GuardCommandClass::GetUIDescription() const
WideChar const * GuardCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_GUARD_DESC", nullptr, InitSource, 0x1B17); // 0x8274A0
}

// gamemd 0x536D00 GuardCommandClass::Execute(WWKey) const
void GuardCommandClass::Execute(unsigned) const
{
	Game::GuardSelected(); // 0x730D60
}

// gamemd 0x538240 ScatterCommandClass::~ScatterCommandClass()
ScatterCommandClass::~ScatterCommandClass()
{
}

// gamemd 0x536D10 ScatterCommandClass::GetName() const
char const * ScatterCommandClass::GetName() const
{
	return "ScatterObject"; // 0x8274B0
}

// gamemd 0x536D20 ScatterCommandClass::GetUIName() const
WideChar const * ScatterCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_SCATTER", nullptr, InitSource, 0x1B30); // 0x8274C0
}

// gamemd 0x536D40 ScatterCommandClass::GetUICategory() const
WideChar const * ScatterCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_CONTROL", nullptr, InitSource, 0x1B32);
}

// gamemd 0x536D60 ScatterCommandClass::GetUIDescription() const
WideChar const * ScatterCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_SCATTER_DESC", nullptr, InitSource, 0x1B34); // 0x8274CC
}

// gamemd 0x536D80 ScatterCommandClass::Execute(WWKey) const
void ScatterCommandClass::Execute(unsigned) const
{
	Game::ScatterSelected(); // 0x730FE0
}

// gamemd 0x538220 CenterViewCommandClass::~CenterViewCommandClass()
CenterViewCommandClass::~CenterViewCommandClass()
{
}

// gamemd 0x536D90 CenterViewCommandClass::GetName() const
char const * CenterViewCommandClass::GetName() const
{
	return "CenterView"; // 0x8274E0
}

// gamemd 0x536DA0 CenterViewCommandClass::GetUIName() const
WideChar const * CenterViewCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_CENTER_VIEW", nullptr, InitSource, 0x1B4B); // 0x8274EC
}

// gamemd 0x536DC0 CenterViewCommandClass::GetUICategory() const
WideChar const * CenterViewCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_SELECTION", nullptr, InitSource, 0x1B4D); // 0x827250
}

// gamemd 0x536DE0 CenterViewCommandClass::GetUIDescription() const
WideChar const * CenterViewCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_CENTER_VIEW_DESC", nullptr, InitSource, 0x1B4F); // 0x8274FC
}

// gamemd 0x536E00 CenterViewCommandClass::Execute(WWKey) const
void CenterViewCommandClass::Execute(unsigned) const
{
	if (ObjectClass::CurrentObjects.Count > 0) { // 0xA8ECC8
		// MERGE: the Map object.
		MapClass::Instance.CenterMap();      // 0x4AE290
		MapClass::Instance.RedrawSidebar(1); // 0x4F42F0
	}
}

// gamemd 0x538200 CenterBaseCommandClass::~CenterBaseCommandClass()
CenterBaseCommandClass::~CenterBaseCommandClass()
{
}

// gamemd 0x536E30 CenterBaseCommandClass::GetName() const
char const * CenterBaseCommandClass::GetName() const
{
	return "CenterBase"; // 0x827514
}

// gamemd 0x536E40 CenterBaseCommandClass::GetUIName() const
WideChar const * CenterBaseCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_CENTER_BASE", nullptr, InitSource, 0x1B6A); // 0x827520
}

// gamemd 0x536E60 CenterBaseCommandClass::GetUICategory() const
WideChar const * CenterBaseCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_SELECTION", nullptr, InitSource, 0x1B6C);
}

// gamemd 0x536E80 CenterBaseCommandClass::GetUIDescription() const
WideChar const * CenterBaseCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_CENTER_BASE_DESC", nullptr, InitSource, 0x1B6E); // 0x827530
}

// gamemd 0x536EA0 CenterBaseCommandClass::Execute(WWKey) const
void CenterBaseCommandClass::Execute(unsigned) const
{
	TacticalClass::JumpToPlayerBase(); // 0x7315A0
}

// gamemd 0x5381E0 AllianceCommandClass::~AllianceCommandClass()
AllianceCommandClass::~AllianceCommandClass()
{
}

// gamemd 0x536EB0 AllianceCommandClass::GetName() const
char const * AllianceCommandClass::GetName() const
{
	return "ToggleAlliance"; // 0x827548
}

// gamemd 0x536EC0 AllianceCommandClass::GetUIName() const
WideChar const * AllianceCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_ALLIANCE", nullptr, InitSource, 0x1B85); // 0x827558
}

// gamemd 0x536EE0 AllianceCommandClass::GetUICategory() const
WideChar const * AllianceCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_CONTROL", nullptr, InitSource, 0x1B87);
}

// gamemd 0x536F00 AllianceCommandClass::GetUIDescription() const
WideChar const * AllianceCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_ALLIANCE_DESC", nullptr, InitSource, 0x1B89); // 0x827568
}

// gamemd 0x536F20 AllianceCommandClass::Execute(WWKey) const
void AllianceCommandClass::Execute(unsigned) const
{
	Game::AllyWithSelectedOwner(); // 0x7318F0
}

// gamemd 0x5381C0 ToggleRepairCommandClass::~ToggleRepairCommandClass()
ToggleRepairCommandClass::~ToggleRepairCommandClass()
{
}

// gamemd 0x536F30 ToggleRepairCommandClass::GetName() const
char const * ToggleRepairCommandClass::GetName() const
{
	return "ToggleRepair"; // 0x82757C
}

// gamemd 0x536F40 ToggleRepairCommandClass::GetUIName() const
WideChar const * ToggleRepairCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_REPAIR_MODE", nullptr, InitSource, 0x1BBF); // 0x82758C
}

// gamemd 0x536F60 ToggleRepairCommandClass::GetUICategory() const
WideChar const * ToggleRepairCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1BC1); // 0x826FEC
}

// gamemd 0x536F80 ToggleRepairCommandClass::GetUIDescription() const
WideChar const * ToggleRepairCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_REPAIR_MODE_DESC", nullptr, InitSource, 0x1BC3); // 0x82759C
}

// gamemd 0x536FA0 ToggleRepairCommandClass::Execute(WWKey) const
void ToggleRepairCommandClass::Execute(unsigned) const
{
	DisplayClass::Instance.SetRepairMode(-1); // 0x4AC8C0 on the Map object 0x87F7E8
}

// gamemd 0x5381A0 ToggleSellCommandClass::~ToggleSellCommandClass()
ToggleSellCommandClass::~ToggleSellCommandClass()
{
}

// gamemd 0x536FB0 ToggleSellCommandClass::GetName() const
char const * ToggleSellCommandClass::GetName() const
{
	return "ToggleSell"; // 0x8275B4
}

// gamemd 0x536FC0 ToggleSellCommandClass::GetUIName() const
WideChar const * ToggleSellCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_SELL_MODE", nullptr, InitSource, 0x1BD9); // 0x8275C0
}

// gamemd 0x536FE0 ToggleSellCommandClass::GetUICategory() const
WideChar const * ToggleSellCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1BDB);
}

// gamemd 0x537000 ToggleSellCommandClass::GetUIDescription() const
WideChar const * ToggleSellCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_SELL_MODE_DESC", nullptr, InitSource, 0x1BDD); // 0x8275D0
}

// gamemd 0x537020 ToggleSellCommandClass::Execute(WWKey) const
void ToggleSellCommandClass::Execute(unsigned) const
{
	DisplayClass::Instance.SetSellMode(-1); // 0x4AC660 on the Map object 0x87F7E8
}

// gamemd 0x538160 CenterREventCommandClass::~CenterREventCommandClass()
CenterREventCommandClass::~CenterREventCommandClass()
{
}

// gamemd 0x5370C0 CenterREventCommandClass::GetName() const
char const * CenterREventCommandClass::GetName() const
{
	return "CenterOnRadarEvent"; // 0x827610
}

// gamemd 0x5370D0 CenterREventCommandClass::GetUIName() const
WideChar const * CenterREventCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_RADAR_EVENT", nullptr, InitSource, 0x1C1B); // 0x827624
}

// gamemd 0x5370F0 CenterREventCommandClass::GetUICategory() const
WideChar const * CenterREventCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x1C1D);
}

// gamemd 0x537110 CenterREventCommandClass::GetUIDescription() const
WideChar const * CenterREventCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_RADAR_EVENT_DESC", nullptr, InitSource, 0x1C1F); // 0x827634
}

// gamemd 0x537130 CenterREventCommandClass::Execute(WWKey) const
void CenterREventCommandClass::Execute(unsigned) const
{
	Game::JumpToLastEvent(); // 0x734120
}

// gamemd 0x5384A0 DeleteCommandClass::~DeleteCommandClass()
DeleteCommandClass::~DeleteCommandClass()
{
}

// gamemd 0x537F20 DeleteCommandClass::GetName() const
char const * DeleteCommandClass::GetName() const
{
	return "Delete"; // 0x827B3C
}

// gamemd 0x537F30 DeleteCommandClass::GetUIName() const
WideChar const * DeleteCommandClass::GetUIName() const
{
	return StringTable::LoadString("Cmnd:Delete", nullptr, InitSource, 0x199F); // 0x827B44
}

// gamemd 0x537F50 DeleteCommandClass::GetUICategory() const
WideChar const * DeleteCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_INTERFACE", nullptr, InitSource, 0x19A1);
}

// gamemd 0x537F70 DeleteCommandClass::GetUIDescription() const
WideChar const * DeleteCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("Cmnd:DeleteDesc", nullptr, InitSource, 0x19A3); // 0x827B50
}

// gamemd 0x537F90 DeleteCommandClass::Execute(WWKey) const
void DeleteCommandClass::Execute(unsigned) const
{
	Game::DeletePlanningNodeOrBeacon(); // 0x731A10
}
