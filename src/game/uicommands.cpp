// The keyboard commands' helpers of UICmnds.cpp (wave 17b, upper range).

#include "game/uicommands.h"

#include "audio/vocclass.h"
#include "beacon/beaconmanagerclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "game/typeselecting.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "library/beta4.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "planning/planningtokenclass.h"
#include "platform/time.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "text/stringtable.h"
#include "trigger/printmessage.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

namespace Game {

CellStruct CellZero = {InitialValues::g_b0fdf0, InitialValues::g_b0fdf2}; // 0xB0FDF0

} // namespace Game

namespace {

// Not game functions: what the helpers repeat inline.

// The owner's test: IsInPlayerControl (+0x1ED) in a campaign, else
// HouseClass::IsControlledByCurrentPlayer (0x50B6F0).
bool Is_Controlled(TechnoClass const * techno)
{
	if (SessionClass::Instance.GameMode == 0) { // 0xA8B238
		return techno->Owner->IsInPlayerControl; // +0x21C, +0x1ED
	}
	return techno->Owner->IsControlledByCurrentPlayer();
}

// The display's five placement modes off (each on 0x87F7E8).
void Modes_Off()
{
	DisplayClass & display = DisplayClass::Instance;
	display.SetTogglePowerMode(0);      // 0x4AC820
	display.SetWaypointMode(0, false);  // 0x4AC700
	display.SetRepairMode(0);           // 0x4AC8C0
	display.SetSellMode(0);             // 0x4AC660
	display.SetPlaceBeaconMode(0);      // 0x4AC960
	if constexpr (Library::Points) {
		// LIBRARY Beta4 fix 89 (NPatch Extended): a group key drops the
		// superweapon aimed.
		Library::Beta4::Drop_Super();
	}
}

// A command sound: VocClass::PlayGlobal with the panning 0x2000 and the
// volume 1.0 (0x3F800000), no controller.
void Play_Command_Sound(int sound)
{
	VocClass::PlayGlobal(sound, 0x2000, 1.0f, nullptr); // 0x750920
}

// The Ally event's terms: a multiplayer game without FixedAlliance whose
// rules allow alliances and changing them; then the event queued.
void Queue_Ally(int houseIndex)
{
	if (SessionClass::Instance.GameMode == 0) { // 0xA8B238
		return;
	}
	if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FixedAlliance)) != 0) { // 0xA8B230
		return;
	}
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	if (!rules->AlliesAllowed || !rules->AllyChangeAllowed) { // +0x14B5, +0x14BB
		return;
	}
	EventClass const event(HouseClass::CurrentPlayer->ArrayIndex, EventType::Ally, houseIndex); // 0xA83D4C, +0x30; 0x4C6720
	EventClass::OutList.Add(event); // QueueClass::Add inlined
}

// The stop and scatter commands' loop: each selected techno that passes
// `asks` is asked for `type`; the first refusal ends it (false). The
// selection's count is read once.
template<class Asks>
bool Ask_Selected(EventType type, Asks asks)
{
	DynamicVectorClass<ObjectClass *> const & selected = ObjectClass::CurrentObjects; // 0xA8ECB8
	int const count = selected.Count;
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = selected.Items[i];
		if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) { // +0x14
			continue;
		}
		if (!asks(object)) {
			continue;
		}
		if (!static_cast<TechnoClass *>(object)->ClickedEvent(type)) { // slot 221
			return false;
		}
	}
	return true;
}

// The selection pass of CenterOnTeam and AddTeam: every techno on the map,
// of the team, controlled and not selected is selected, MoveFeedback off
// after each. The count is read anew each round.
void Select_Team_Members(int number)
{
	for (int i = 0; i < TechnoClass::Array.Count; ++i) { // 0xA8EC88
		TechnoClass * const techno = TechnoClass::Array.Items[i]; // 0xA8EC7C
		if (techno == nullptr || techno->InLimbo || techno->Group != number - 1) { // +0x81; +0x214
			continue;
		}
		if (!Is_Controlled(techno) || techno->IsSelected) { // +0x83
			continue;
		}
		techno->Select(); // slot 83
		TechnoClass::MoveFeedback = false; // 0x822CF2
	}
}

} // namespace

// gamemd 0x730970 Game::DeleteCommandSelection() (?)
void Game::DeleteCommandSelection()
{
	if (CommandSelection != nullptr) { // 0xB0FE6C
		delete CommandSelection; // slot 0 with 1
		CommandSelection = nullptr;
	}
}

// gamemd 0x730990 Game::IsTeamSelected(int) (?)
bool Game::IsTeamSelected(int number)
{
	int const count = TechnoClass::Array.Count; // 0xA8EC88, read once
	for (int i = 0; i < count; ++i) {
		TechnoClass const * const techno = TechnoClass::Array.Items[i];
		if (techno == nullptr || techno->InLimbo) {
			continue;
		}
		if (!Is_Controlled(techno) || techno->IsSelected) {
			continue;
		}
		if (techno->Group == number - 1) {
			return false;
		}
	}
	return true;
}

// gamemd 0x730A10 Game::TeamSize(int) (?)
int Game::TeamSize(int number)
{
	int size = 0;
	int const count = TechnoClass::Array.Count; // read once
	for (int i = 0; i < count; ++i) {
		TechnoClass const * const techno = TechnoClass::Array.Items[i];
		if (techno == nullptr || techno->InLimbo || !Is_Controlled(techno)) {
			continue;
		}
		if (techno->Group == number - 1) {
			++size;
		}
	}
	return size;
}

// gamemd 0x730AF0 Game::DeploySelected() (?)
void Game::DeploySelected()
{
	DynamicVectorClass<ObjectClass *> const & selected = ObjectClass::CurrentObjects; // 0xA8ECB8
	if (selected.Count <= 0) {
		return;
	}

	// A building with occupants of the current player's first: only it.
	ObjectClass * const first = selected.Items[0];
	if (first != nullptr && first->WhatAmI() == AbstractType::Building) { // slot 11
		TechnoClass * const building = static_cast<TechnoClass *>(first);
		if (building->GetOccupantCount() > 0 && building->Owner->IsControlledByCurrentPlayer()) { // slot 258; +0x21C
			ObjectClass * const again = selected.Items[0]; // read again
			if (again == nullptr || (again->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
				return;
			}
			if (static_cast<TechnoClass *>(again)->ClickedEvent(EventType::Deploy)) { // slot 221
				int sound = RulesClass::Instance->DeploySound; // +0x72C
				if constexpr (Library::Points) {
					// LIBRARY Delta6 [AudioVisual] DeploySound= (Phobos 0.5).
					sound = Library::Delta6::Deploy_Sound(sound);
				}
				Play_Command_Sound(sound);
			}
			return;
		}
	}

	// Which deployers are deployed (or deploying) and which are not.
	int const count = selected.Count; // read once
	bool someDeployed = false;
	bool someNot = false;
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = selected.Items[i];
		if (object == nullptr) {
			continue;
		}
		bool deployed = false;
		if (object->WhatAmI() == AbstractType::Infantry
			&& static_cast<InfantryClass *>(object)->IsDeployer()) { // 0x5224E0
			deployed = static_cast<InfantryClass *>(object)->IsInDeploySequence(); // 0x522510
		} else if (object->WhatAmI() == AbstractType::Unit
			&& static_cast<UnitClass *>(object)->Type->IsSimpleDeployer) { // +0x6C4, +0xE13
			deployed = static_cast<UnitClass *>(object)->IsDeployedOrDeploying(); // 0x746D90
		} else {
			continue;
		}
		if (deployed) {
			someDeployed = true;
			if (someNot) {
				break;
			}
		} else {
			someNot = true;
			if (someDeployed) {
				break;
			}
		}
	}

	bool played = false;
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = selected.Items[i];
		if (object == nullptr) {
			continue;
		}
		if (!object->IsControllable() && !object->IsActive()) { // slot 40, else 39
			continue;
		}
		if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
			continue;
		}
		TechnoClass * const techno = static_cast<TechnoClass *>(object);
		if (!techno->vt_entry_310() || !techno->CanDeploySlashUnload() || techno->Berzerk) { // slots 196, 197; +0x298
			continue;
		}
		// In a mixed selection the deployed ones stay as they are.
		InfantryClass * const soldier = techno->WhatAmI() == AbstractType::Infantry
			? static_cast<InfantryClass *>(techno) : nullptr;
		UnitClass * const unit = techno->WhatAmI() == AbstractType::Unit ? static_cast<UnitClass *>(techno) : nullptr;
		if (soldier != nullptr && soldier->IsDeployer() && someDeployed && someNot && soldier->IsInDeploySequence()) {
			continue;
		}
		if (unit != nullptr && unit->Type->IsSimpleDeployer && someDeployed && someNot && unit->IsDeployedOrDeploying()) {
			continue;
		}
		// LIBRARY Delta6 LowDeployPriority=, PriorityDeployFiltering= (Phobos
		// 0.5): left out beside one of normal priority.
		if (Library::Points && Library::Delta6::Low_Deploy_Skipped(techno)) {
			continue;
		}
		if (techno->ClickedEvent(EventType::Deploy)) {
			if constexpr (Library::Points) {
				// LIBRARY Delta4 (Phobos 0.4): the first one says its
				// VoiceDeploy.
				Library::Delta4::Deploy_Voice(techno, played);
			}
			played = true;
		}
	}
	if (played) {
		int sound = RulesClass::Instance->DeploySound; // 0x8871E0 +0x72C
		if constexpr (Library::Points) {
			// LIBRARY Delta6 [AudioVisual] DeploySound= (Phobos 0.5).
			sound = Library::Delta6::Deploy_Sound(sound);
		}
		Play_Command_Sound(sound);
	}
}

// gamemd 0x730D60 Game::GuardSelected() (?)
void Game::GuardSelected()
{
	if (Planning::IsActive()) { // 0x637AA0
		Planning::WarnNoGuardArea(); // 0x63A0D0
		return;
	}
	DynamicVectorClass<ObjectClass *> const & selected = ObjectClass::CurrentObjects;
	int const count = selected.Count; // read once
	if (count <= 0) {
		return;
	}
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = selected.Items[i];
		if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
			continue;
		}
		TechnoClass * const techno = static_cast<TechnoClass *>(object);
		bool guards = techno->IsControllable() && techno->IsActive() && techno->WhatAmI() != AbstractType::Building; // slots 40, 39, 11
		if (!guards && techno->WhatAmI() == AbstractType::Unit) {
			UnitClass const * const unit = static_cast<UnitClass const *>(techno);
			guards = unit->SlaveManager != nullptr || unit->Type->Harvester; // +0x2D8; +0x6C4, +0xE0E
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 (Ares 0.1): only the player's own.
				if (guards && !Library::Gamma1::May_Guard(techno)) {
					guards = false;
				}
			}
		}
		if (!guards) {
			continue;
		}
		// The two null cells are pushed before the cell is asked for.
		if (!techno->ClickedMission(Mission::Area_Guard, techno->GetCellAgain(), nullptr, nullptr)) { // slot 113; slot 222
			return;
		}
	}
	Play_Command_Sound(RulesClass::Instance->GuardSound); // +0x724
}

// gamemd 0x730EA0 Game::StopSelected() (?)
void Game::StopSelected()
{
	if (ObjectClass::CurrentObjects.Count <= 0) {
		return;
	}
	bool const all = Ask_Selected(EventType::Idle, [](ObjectClass * object) {
		return object->IsControllable() || object->IsActive(); // slot 40, else 39
	});
	if (all) {
		Play_Command_Sound(RulesClass::Instance->StopSound); // +0x720
	}
}

// gamemd 0x730F30 Game::Cheer() (?)
void Game::Cheer()
{
	if (SessionClass::Instance.MultiplayerObserver != 0) { // 0xA8B538
		return;
	}
	if (RulesClass::Instance->MaximumCheerRate + TechnoClass::CheerFrame >= Unsorted::CurrentFrame) { // +0x580; 0x84555C
		return;
	}
	EventClass const event(HouseClass::CurrentPlayer->ArrayIndex, EventType::AllCheer); // 0x4C66C0
	EventClass::OutList.Add(event);
	TechnoClass::CheerFrame = Unsorted::CurrentFrame; // also when the queue was full
}

// gamemd 0x730FE0 Game::ScatterSelected() (?)
void Game::ScatterSelected()
{
	if (ObjectClass::CurrentObjects.Count <= 0) {
		return;
	}
	bool const all = Ask_Selected(EventType::Scatter, [](ObjectClass * object) {
		return object->IsControllable(); // slot 40
	});
	if (all) {
		Play_Command_Sound(RulesClass::Instance->ScatterSound); // +0x728
	}
}

// gamemd 0x731060 Game::CreateTeam(int) (?)
void Game::CreateTeam(int number)
{
	int const count = TechnoClass::Array.Count; // read once
	for (int i = 0; i < count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		if (techno == nullptr || !Is_Controlled(techno)) {
			continue;
		}
		if (techno->Group == number - 1) {
			techno->Group = -1;
		}
		if (techno->IsSelected) {
			techno->Group = number - 1;
		}
	}
}

// gamemd 0x7310D0 Game::ClearTeam(int) (?)
void Game::ClearTeam(int number)
{
	int const count = TechnoClass::Array.Count; // read once
	for (int i = 0; i < count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		if (techno != nullptr && Is_Controlled(techno) && techno->Group == number - 1) {
			techno->Group = -1;
		}
	}
}

// gamemd 0x731130 Game::IsTeamExactlySelected(int) (?)
bool Game::IsTeamExactlySelected(int number)
{
	// TechnoClass::Array's count is read once; from the end.
	for (int i = TechnoClass::Array.Count - 1; i >= 0; --i) { // 0xA8EC88, items 0xA8EC7C
		TechnoClass const * const techno = TechnoClass::Array.Items[i];
		if (techno == nullptr || techno->InLimbo || !Is_Controlled(techno)) { // +0x81
			continue;
		}
		bool const member = techno->Group == number - 1; // +0x214
		if (member != techno->IsSelected) {               // +0x83
			return false;
		}
	}
	return true;
}

// gamemd 0x7311C0 Game::SelectTeam(int) (?)
void Game::SelectTeam(int number)
{
	Modes_Off();
	if (Platform_TimeGetTime() - TechnoClass::TeamSelectTime < 800u // 0x845550
		&& number == TechnoClass::TeamSelectNumber) { // 0x845554
		// Is the selection exactly the team? From the end of the array.
		bool exact = true;
		for (int i = TechnoClass::Array.Count - 1; i >= 0; --i) {
			TechnoClass const * const techno = TechnoClass::Array.Items[i];
			if (techno == nullptr || techno->InLimbo || !Is_Controlled(techno)) {
				continue;
			}
			bool const member = techno->Group == number - 1;
			if (member != techno->IsSelected) {
				exact = false;
				break;
			}
		}
		if (exact) {
			CenterOnTeam(number); // 0x7313A0
			return;
		}
	}

	TechnoClass::TeamSelectTime = Platform_TimeGetTime();
	TechnoClass::TeamSelectNumber = number;
	TacticalClass::Instance->UnselectAll(); // 0x6DA740 on 0x887324
	TechnoClass::MoveFeedback = true;
	for (int i = 0; i < TechnoClass::Array.Count; ++i) { // the count read anew
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		if (techno == nullptr || techno->InLimbo || techno->Group != number - 1) {
			continue;
		}
		if (!Is_Controlled(techno) || techno->IsSelected) {
			continue;
		}
		techno->Select(); // slot 83
		// The timer started inline: its clock word (+0x178) gets a stack
		// word the function never wrote in the original; left as it is
		// here.
		techno->RadarFlashTimer.StartTime = Unsorted::CurrentFrame; // +0x174
		techno->RadarFlashTimer.TimeLeft = RulesClass::Instance->RadarCombatFlashTime; // +0x17C; +0x8C
		TechnoClass::MoveFeedback = false;
	}
	TechnoClass::MoveFeedback = true;
	TechnoClass::StartTimer_B0EA80(); // 0x70D150
}

// gamemd 0x7313A0 Game::CenterOnTeam(int) (?)
void Game::CenterOnTeam(int number)
{
	Modes_Off();
	DynamicVectorClass<ObjectClass *> const & selected = ObjectClass::CurrentObjects;
	if (selected.Count != 0) {
		ObjectClass const * const first = selected.Items[0];
		bool const keep = first != nullptr && (first->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
			&& static_cast<TechnoClass const *>(first)->Group == number - 1;
		if (!keep) {
			TacticalClass::Instance->UnselectAll(); // 0x6DA740
		}
	}
	Select_Team_Members(number);
	MapClass::Instance.CenterMap();       // 0x4AE290 on 0x87F7E8
	MapClass::Instance.RedrawSidebar(1);  // 0x4F42F0
	TechnoClass::MoveFeedback = true;
}

// gamemd 0x7314C0 Game::AddTeam(int) (?)
void Game::AddTeam(int number)
{
	Modes_Off();
	TechnoClass::MoveFeedback = true;
	Select_Team_Members(number);
	TechnoClass::MoveFeedback = true;
}

// gamemd 0x731840 Game::RequestAlly(int) (?)
void Game::RequestAlly(int houseIndex)
{
	Queue_Ally(houseIndex);
}

// gamemd 0x7318F0 Game::AllyWithSelectedOwner() (?)
void Game::AllyWithSelectedOwner()
{
	DynamicVectorClass<ObjectClass *> const & selected = ObjectClass::CurrentObjects;
	if (selected.Count == 0 || HouseClass::CurrentPlayer->Defeated) { // +0x1F5
		return;
	}
	ObjectClass const * const first = selected.Items[0];
	if (first == nullptr) {
		// The original asks a null first entry for its owner (a fault);
		// nothing here.
		return;
	}
	if (first->GetOwningHouse() == HouseClass::CurrentPlayer) { // slot 15
		return;
	}
	if (!first->GetOwningHouse()->IsHumanPlayer) { // asked again; +0x1EC
		return;
	}
	Queue_Ally(first->GetOwningHouseIndex()); // slot 14
}

// gamemd 0x731A10 Game::DeletePlanningNodeOrBeacon() (?)
void Game::DeletePlanningNodeOrBeacon()
{
	PlanningNodeClass * const node = Planning::GetUnknownNode_AC4BF0(); // 0x63AC60
	if (node != nullptr) {
		node->QueueDelete(); // 0x637D00, a tail jump
		return;
	}
	BeaconManagerClass::Instance.DeleteBeacon(-1, -1); // 0x89C3B0; 0x4311C0
}

// gamemd 0x731A30 Game::CancelBeaconMode() (?)
void Game::CancelBeaconMode()
{
	if (SessionClass::Instance.MultiplayerObserver == 0) { // 0xA8B538
		DisplayClass::Instance.SetPlaceBeaconMode(-1); // 0x4AC960 on 0x87F7E8
	}
}

// gamemd 0x731A50 Game::EnterPlanningMode(bool) (?)
void Game::EnterPlanningMode(bool button)
{
	if (SessionClass::Instance.MultiplayerObserver == 0) { // 0xA8B538
		Planning::Start_Mode();             // 0x6379C0
		Planning::ShowIntro(button, true);  // 0x63A120, a __fastcall (CL, DL)
	}
}

// gamemd 0x731A70 Game::LeavePlanningMode(bool) (?)
void Game::LeavePlanningMode(bool button)
{
	Planning::End_Mode(); // 0x637A10
	if (SessionClass::Instance.MultiplayerObserver == 0) { // 0xA8B538
		Planning::ShowIntro(button, false); // 0x63A120
	}
}

// gamemd 0x731AF0 Game::BeginAttackMove() (?)
void Game::BeginAttackMove()
{
	DynamicVectorClass<ObjectClass *> const & selected = ObjectClass::CurrentObjects;
	char const * const file = "D:\\ra2mdpost\\UICmnds.cpp"; // 0x845598
	if (selected.Count == 0) {
		// PrintMessage's body inline (0xA8BC60, the player's colour, 0x4046,
		// 0xF0 frames).
		PrintMessage(StringTable::LoadString("MSG:NothingSelected", nullptr, file, 0x358), 0xF0); // 0x845584; 0x734E60
		SelectionCommandFlag = true; // 0xB0FE58
		return;
	}
	int const count = selected.Count; // read once
	for (int i = 0; i < count; ++i) {
		ObjectClass const * const object = selected.Items[i];
		if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
			continue;
		}
		if (!static_cast<TechnoClass const *>(object)->CanAttackOnTheMove()) { // slot 304
			PrintMessage(StringTable::LoadString("MSG:AttackMoveUnsupported", nullptr, file, 0x35E), 0xF0); // 0x845568
			return;
		}
	}
	SelectionCommandFlag = true;
}

// gamemd 0x731AA0 Game::SelectionCanAttackMove() (?)
bool Game::SelectionCanAttackMove()
{
	DynamicVectorClass<ObjectClass *> const & selected = ObjectClass::CurrentObjects; // 0xA8ECBC, count 0xA8ECC8
	int const count = selected.Count; // read once
	for (int i = 0; i < count; ++i) {
		ObjectClass const * const object = selected.Items[i];
		if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) { // +0x14
			continue;
		}
		if (!static_cast<TechnoClass const *>(object)->CanAttackOnTheMove()) { // slot 304
			return false;
		}
	}
	return true;
}

// gamemd 0x734120 Game::JumpToLastEvent() (?)
void Game::JumpToLastEvent()
{
	CellStruct cell;
	if (Platform_TimeGetTime() - TechnoClass::EventJumpTime < 0x640u) { // 0x845558; 1,600 ms
		RadarEventClass::PreviousEventCell(&cell); // 0x660BE0
	} else {
		RadarEventClass::NewestEventCell(&cell); // 0x660BB0
	}
	TechnoClass::EventJumpTime = Platform_TimeGetTime();
	if (cell.X == CellZero.X && cell.Y == CellZero.Y) { // 0xB0FDF0
		return;
	}
	CoordStruct where{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
	CellClass const * const target = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y}); // 0x565730
	int const lift = (target->Level * 256) / 2; // +0x11B, signed; cdq, sub, sar: toward zero
	where.X -= lift;
	where.Y -= lift;
	TacticalClass::Instance->SetTacticalPosition(&where); // 0x6D6070 on 0x887324
	if (DisplayClass::Instance.CurrentBuildingType != nullptr) { // 0x880990
		DisplayClass::Instance.SetCursorPos(&cell, &CellZero); // 0x4A91B0 on 0x87F7E8
	}
}
