#pragma once

#include "core/basicstructures.h"

// The keyboard commands' helpers of UICmnds.cpp (0x730000-0x734FFF; wave
// 17b, upper range): what the command classes' Execute (0x535xxx-0x538xxx)
// call for the teams, the selected units' orders, alliances, cheering and
// the radar events. Named by behavior; YRpp declares none of them.
//
// "Controlled" below is the executable's test, repeated inline: in a
// campaign (SessionClass GameMode 0) the owner's IsInPlayerControl, in any
// other game HouseClass::IsControlledByCurrentPlayer. A team is the
// technos whose Group is the team's number less one. "The modes off" is
// the display's five placement modes cleared in this order: toggle power,
// waypoint (path not kept), repair, sell, beacon (each SetXxxMode(0)).
namespace Game {

// (?) The cell (0, 0) (0xB0FDF0; its initializer is 0x730920), what the
// radar event jump and TacticalClass::JumpToPlayerBase hand
// DisplayClass::SetCursorPos and compare event cells with.
extern CellStruct CellZero;

// (?) CommandSelection deleted (its deleting destructor) and forgotten,
// when there is one (0x730970).
void DeleteCommandSelection();

// (?) Whether team `number` is selected: false as soon as a techno that
// is on the map (not InLimbo), controlled, of the team is not selected;
// otherwise true (also for an empty team). TechnoClass::Array's count is
// read once (0x730990; `number` in ECX).
bool IsTeamSelected(int number);

// (?) How many technos on the map (not InLimbo), controlled, are of team
// `number` (0x730A10; `number` in ECX).
int TeamSize(int number);

// (?) The deploy command (0x730AF0). Nothing without a selection. When
// the first selected object is a building with occupants (slot 258) whose
// owner the current player controls, only it is asked (ClickedEvent
// Deploy, a techno only) and its answer decides the sound. Otherwise the
// selection is looked over first (soldiers that are deployers and
// vehicles of simple-deployer types: whether some are deployed or in
// their deploy sequence, and some are not; the look stops once both are
// seen); then every selected techno that takes orders or is active (slot
// 40, else 39), is not berzerk, passes slots 196 and 197, and is not one
// of the deployed ones of a mixed selection is asked for a Deploy event.
// When one of them took it, the rules' DeploySound plays (VocClass
// PlayGlobal, panning 0x2000, full volume). The selection's count is read
// once.
void DeploySelected();

// (?) The guard command (0x730D60). In planning mode only the warning
// (Planning::WarnNoGuardArea). Otherwise each selected techno that takes
// orders and is active (slots 40 and 39) and is not a building, or else
// is a vehicle with a slave manager or of a harvester type, is given
// Area_Guard on its cell (ClickedMission with GetCellAgain, slot 113); the
// first refusal ends it without a sound. Then the rules' GuardSound.
// Nothing without a selection.
void GuardSelected();

// (?) The stop command (0x730EA0): each selected techno that takes orders
// or is active (slot 40, else 39) is asked for an Idle event; the first
// refusal ends it without a sound; then the rules' StopSound. Nothing
// without a selection.
void StopSelected();

// (?) The cheer command (0x730F30): unless the player only observes
// (SessionClass MultiplayerObserver), and once MaximumCheerRate frames
// have passed since the last cheer (TechnoClass::CheerFrame), an AllCheer
// event of the current player's house is queued (nothing when the queue
// is full) and the frame noted.
void Cheer();

// (?) The scatter command (0x730FE0): as StopSelected, for the technos
// that take orders (slot 40 only), with a Scatter event and the rules'
// ScatterSound.
void ScatterSelected();

// (?) Team `number` made from the selection (0x731060): every controlled
// techno (in limbo or not) of the team leaves it (Group -1), every
// selected one joins it.
void CreateTeam(int number);

// (?) Team `number` broken up (0x7310D0): every controlled techno of the
// team leaves it (Group -1).
void ClearTeam(int number);

// (?) The team hotkey (0x7311C0). The modes off. The same number again
// within 800 ms (TechnoClass::TeamSelectTime and TeamSelectNumber) while
// the selection is exactly the team (looked over from the end of
// TechnoClass::Array: on the map, controlled; a team member not selected
// or a selected one not of the team breaks it) centres the view on it
// (CenterOnTeam). Otherwise the time and number are noted, everything is
// deselected (TacticalClass::UnselectAll), and every techno on the map, of
// the team, controlled and not selected is selected (slot 83) with its
// RadarFlashTimer started (the rules' RadarCombatFlashTime), MoveFeedback
// off meanwhile (on before and after); then TechnoClass::StartTimer_B0EA80.
void SelectTeam(int number);

// (?) Whether the selection is exactly team `number` (0x731130; `number`
// in ECX): looked over from the end of TechnoClass::Array (its count read
// once), each techno on the map (not InLimbo) and controlled: a team
// member not selected or a selected one not of the team answers false;
// otherwise true. SelectTeam has the same test inline. Nothing calls it.
bool IsTeamExactlySelected(int number);

// (?) The view centred on team `number` (0x7313A0). The modes off; unless
// the first selected object is a foot of the team (or nothing is
// selected), everything is deselected; every techno on the map,
// controlled, of the team and not selected is selected (MoveFeedback off
// meanwhile); then the map centred on the selection (MapClass::CenterMap),
// the sidebar redrawn (RedrawSidebar(1)) and MoveFeedback on.
void CenterOnTeam(int number);

// (?) Team `number` added to the selection (0x7314C0): the modes off,
// MoveFeedback on; every techno on the map, of the team, controlled and
// not selected is selected (MoveFeedback off meanwhile); MoveFeedback on.
void AddTeam(int number);

// (?) An Ally event of the current player's house for house index
// `houseIndex` queued (nothing when the queue is full), in a
// multiplayer game (GameMode not 0) without FixedAlliance whose rules
// allow alliances and changing them (AlliesAllowed, AllyChangeAllowed)
// (0x731840; `houseIndex` in ECX).
void RequestAlly(int houseIndex);

// (?) The ally command (0x7318F0): with a selection, a current player
// not defeated, and a first selected object owned by another house that a
// human plays, an Ally event for that owner's index (slot 14), on
// RequestAlly's terms (inline).
void AllyWithSelectedOwner();

// (?) The delete command (0x731A10; DeleteCommandClass's Execute,
// 0x537F90, calls it): the planning node the mode points at
// (PlanningNodeClass::unknown_AC4BF0) queued for deletion (QueueDelete),
// else the selected beacon deleted (BeaconManagerClass::DeleteBeacon(-1,
// -1)).
void DeletePlanningNodeOrBeacon();

// (?) The beacon placement mode ended (SetPlaceBeaconMode(-1)) unless
// the player only observes (0x731A30).
void CancelBeaconMode();

// (?) The planning mode entered (0x731A50; `button` in CL: by the command
// bar's button rather than a key) unless the player only observes
// (SessionClass::MultiplayerObserver): Planning::Start_Mode, then the
// first tip (Planning::ShowIntro(button, true)).
void EnterPlanningMode(bool button);

// (?) The planning mode left (0x731A70; `button` in CL): Planning::End_Mode,
// then, unless the player only observes, the third tip
// (Planning::ShowIntro(button, false)).
void LeavePlanningMode(bool button);

// (?) The attack-move command (0x731AF0): with nothing selected the
// message MSG:NothingSelected; with a selected techno that cannot attack
// on the move (slot 304) the message MSG:AttackMoveUnsupported and
// nothing else; SelectionCommandFlag set in the two other cases (nothing
// selected included). The messages go out as PrintMessage's (timeout
// 0xF0).
void BeginAttackMove();

// (?) Whether every selected techno can attack on the move (0x731AA0):
// false at the first selected object that is a techno and whose slot 304
// (CanAttackOnTheMove) answers false, else true (also with nothing
// selected). The selection's count is read once. AttackMoveRequested and
// BeginAttackMove have the same loop inline. Nothing calls it.
bool SelectionCanAttackMove();

// (?) The jump to the last radar event (0x734120): within 1,600 ms of
// the last jump (TechnoClass::EventJumpTime) the event before
// (RadarEventClass::PreviousEventCell), else the newest one
// (NewestEventCell); the time noted. Unless that is the cell (0, 0)
// (CellZero), the view is centred on the cell's centre lowered by half its
// level's height (Level times 256 halved, toward zero, off X and Y; Z 0)
// and, while a building is being placed (DisplayClass
// CurrentBuildingType), the placement cursor goes to CellZero
// (DisplayClass::SetCursorPos).
void JumpToLastEvent();

} // namespace Game
