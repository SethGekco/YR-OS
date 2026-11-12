#include "team/teamclass.h"

#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "layer/logicclass.h"
#include "map/mapclass.h"
#include "movie/movie.h"
#include "pending/seams_upper.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamtypeclass.h"
#include "theme/themeclass.h"
#include "trigger/tagclass.h"
#include "types/technotypeclass.h"

namespace {

// (?) The height of a bridge in leptons: four levels, computed by the
// static initializer 0x6E89F0 from 0xB0E9A8. Named by behavior.
int & BridgeLeptons = InitialValues::g_b0e99c; // 0xB0E99C

} // namespace

// gamemd 0x6E9140 TeamClass::Update()
void TeamClass::Update()
{
	if (IsSuspended) { // +0x83
		// CDTimerClass::GetTimeLeft inlined (StartTime +0x64, TimeLeft +0x6C).
		if (SuspendTimer.GetTimeLeft() != 0) {
			return;
		}
		IsSuspended = false;
	}
	// A false answer means the team deleted itself.
	if (NeedsToDisappear && !Recalculate()) { // +0x7D; 0x6EA3E0
		return;
	}
	if (IsMoving && IsUnderStrength) { // +0x7F; +0x7A
		RegroupNearBase(); // 0x6EA0D0
	}
	if (!IsMoving && (IsFullStrength || IsForcedActive)) { // +0x79; +0x77
		BeginMoving(); // 0x6EA080, inlined
	}
	if (IsReforming || IsMoving || SpawnCell == nullptr || ClosestMember == nullptr) { // +0x7B; +0x34; +0x38
		CalcCenter(&SpawnCell, &ClosestMember); // 0x6EAEE0
	}
	if ((!IsMoving || (!IsFullStrength && Type->Reinforce)) // +0x24; +0xAB
		&& (!Owner->IsControlledByHuman() || !IsHasBeen)) { // +0x2C; 0x50B730; +0x78
		for (int entry = 0; entry < Type->TaskForce->CountEntries; ++entry) { // +0xE4; +0x9C
			if (CountObjects[entry] < Type->TaskForce->Entries[entry].Amount) { // +0x88; +0xA4
				Recruit(entry); // 0x6EAA90
			}
		}
	}

	bool warping = false;
	if (FirstUnit == nullptr) { // +0x54
		if (IsHasBeen
			|| (SessionClass::Instance.GameMode != 0 // 0xA8B238
				&& Unsorted::CurrentFrame - CreationFrame > RulesClass::Instance->DissolveUnfilledTeamDelay)) { // 0xA8ED84; +0x50; +0x1190
			if (IsLeavingMap) { // +0x82
				DynamicVectorClass<TagClass *> & tags = LogicClass::LogicTags; // 0x8B40C8
				for (int i = 0; i < tags.Count; ++i) {
					// A tag whose event fired is gone: the next one moved
					// into its place.
					if (tags.Items[i]->RaiseEvent(0x17, nullptr, CellStruct{0, 0}, false, nullptr)) { // 0x6E53A0; the zero cell 0xB0E948
						--i;
						if (tags.Count == 0) {
							break;
						}
					}
				}
			}
			delete this; // slot 8 with 1
			return;
		}
	} else {
		warping = FirstUnit->IsWarpingIn(); // slot 118
	}

	if (!IsMoving) {
		CoordinateMove(); // 0x6EBAD0
		return;
	}
	if (IsReforming || IsUnderStrength || warping) {
		IsReforming = !Regroup(); // 0x6EB870
		return;
	}

	bool firstPass = false;
	if (StepCompleted) { // +0x80
		firstPass = true;
		StepCompleted = false;
		CurrentScript->HasNextMission(); // +0x28; 0x6915B0, the answer dropped
		for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) { // +0x5D8
			if (!Type->TransportsReturnOnUnload || member->GetTechnoType()->Passengers <= 0) { // +0xF4; slot 33, +0x5E0
				member->SetArchiveTarget(nullptr); // 0x70C610
			}
			// A transport of such a type with an ArchiveTarget (+0x218)
			// logs "A Transport just recieved orders..." (0x4068E0,
			// compiled out); one without keeps it as it is.
		}
		// The script is over: the team is done.
		if (!CurrentScript->IsOnAction()) { // 0x6915D0
			delete this; // slot 8 with 1
			return;
		}
		AssignMissionTarget(nullptr); // 0x6E9050
		Focus = nullptr; // +0x40
	} else if (Focus == nullptr) {
		Focus = QueuedFocus; // +0x3C
	}
	if (TargetNotAssigned) { // +0x81
		firstPass = true;
		TargetNotAssigned = false;
		AssignMissionTarget(nullptr);
		Focus = nullptr;
	}

	ScriptActionNode node;
	CurrentScript->GetCurrentAction(&node); // 0x691500
	int const argument = node.Argument;
	// The handlers take the step as a copy and whether this is its first
	// pass; most cases below that do not call one are steps inlined here
	// (their out-of-line copies are called instead where the bodies are
	// the same).
	switch (node.Action) {
	case 0:
		Step_AttackQuarry(&node, firstPass); // 0x6ED090
		return;
	case 1:
		Step_AttackWaypoint(&node, firstPass); // 0x6EC9A0
		return;
	case 2:
		// Action 2 (go berserk) has no handler here: nothing happens and
		// the step never completes (Step_GoBerzerk, 0x6EDD90, is not
		// called).
		return;
	case 3:
		Step_MoveToWaypoint(&node, firstPass); // 0x6EC7D0
		return;
	case 4:
		// Move to a cell: the argument is x + y * 128 (the remainder keeps
		// its sign, the quotient goes toward zero).
		if (firstPass) {
			CellStruct const cell{static_cast<short>(argument % 128), static_cast<short>(argument / 128)};
			AssignMissionTarget(MapClass::Instance.GetCellAt(cell)); // 0x87F7E8; 0x5657A0
		}
		CoordinateMove();
		return;
	case 5:
		// Guard: the timer runs for argument * 15 frames from the first
		// pass. The argument is also stored over the timer's clock word
		// (+0x5C), as the executable does.
		if (firstPass) {
			GuardAreaTimer.StartTime = Unsorted::CurrentFrame; // +0x58
			GuardAreaTimer.Clock = argument; // +0x5C
			GuardAreaTimer.TimeLeft = argument * 15; // +0x60
		}
		Regroup(); // the answer dropped
		if (GuardAreaTimer.GetTimeLeft() != 0) { // 0x426630
			return;
		}
		StepCompleted = true;
		return;
	case 6:
		// Jump to line `argument` (one-based; the script steps on first).
		CurrentScript->SetMission(argument - 2); // 0x6915A0
		StepCompleted = true;
		return;
	case 7:
		Step_PlayerWins(&node, firstPass); // inlined: 0x6EDE40
		return;
	case 8:
		Step_Unload(&node, firstPass); // 0x6EF110
		return;
	case 9:
		Step_Deploy(&node, firstPass); // 0x6ED4D0
		return;
	case 10:
		Step_FollowFriendlies(&node, firstPass); // 0x6EDB50
		return;
	case 11:
		Step_DoMission(&node, firstPass); // 0x6ED7E0
		return;
	case 12:
		ScenarioClass::Instance->SetGlobalVariable(static_cast<unsigned>(argument), true); // 0xA8B230; 0x689670
		break;
	case 13:
		for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
			member->PlayIdleAnim(argument); // slot 328
		}
		break;
	case 14:
		Step_LoadOntoTransport(&node, firstPass); // 0x6ED200
		return;
	case 15:
		Step_AttackWaypointObject(&node, firstPass); // 0x6ECE60
		return;
	case 16:
		Step_PatrolToWaypoint(&node, firstPass); // 0x6ECCE0
		return;
	case 17:
		Step_ChangeScript(&node, firstPass); // inlined: 0x6ED030
		return;
	case 18:
		// The team deletes itself in there.
		Step_ChangeTeam(&node, firstPass); // inlined: 0x6ECFB0
		return;
	case 19:
		Step_Panic(&node, firstPass); // inlined: 0x6EDD60
		return;
	case 20:
		for (FootClass * member = FirstUnit; member != nullptr;) {
			FootClass * const next = member->NextTeamMember;
			member->SetOwningHouse(HouseClass::FindByCountryIndex(argument), true); // 0x502D30; slot 245
			member = next;
		}
		break;
	case 21:
		Step_Scatter(&node, firstPass); // inlined: 0x6ECF10
		return;
	case 22:
		// Run for the shroud: a cell found from the spawn cell (the first
		// member without one).
		if (firstPass) {
			AbstractClass * const from = SpawnCell != nullptr ? SpawnCell : FirstUnit;
			AssignMissionTarget(Seam::MapClass_sub_580BC0(&MapClass::Instance, from)); // 0x580BC0
		}
		CoordinateMove();
		return;
	case 23:
		Step_PlayerLoses(&node, firstPass); // inlined: 0x6EDE60
		return;
	case 24:
		break;
	case 25:
		VocClass::PlayGlobal(argument, 0x2000, 1.0f, nullptr); // 0x750920 (__fastcall)
		break;
	case 26:
		Game::PlayMovieByIndex(argument, -1, 1, 1, 1); // 0x5BF260
		break;
	case 27:
		ThemeClass::Instance.Queue(argument); // 0xA83D10; 0x720B20
		break;
	case 28:
		Step_ReduceTiberium(&node, firstPass); // inlined: 0x6EDF10
		return;
	case 29:
		Owner->Production = true; // +0x1EE
		break;
	case 30:
		Owner->AIMode = 4; // +0x250
		break;
	case 31: {
		// Every member on the map takes its own health in damage from
		// [CombatDamage] C4Warhead, over and over until a pass finds none
		// (the next member is read after the damage, so a member that
		// leaves the team ends the pass early). A member the damage
		// cannot finish keeps this going, as in the executable.
		bool any = false;
		do {
			any = false;
			for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
				if (member->Health > 0 && member->IsAlive && member->IsOnMap && !member->InLimbo) { // +0x6C; +0x90; +0x74; +0x81
					int damage = member->Health;
					member->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, false, nullptr); // slot 91; +0xFA8
					any = true;
				}
			}
		} while (any);
		break;
	}
	case 32:
		Step_StartLightningStorm(&node, firstPass); // inlined: 0x6EE0A0
		return;
	case 33:
		Step_StopLightningStorm(&node, firstPass); // inlined: 0x6EE0E0
		return;
	case 34:
		// The camera moves to the spawn cell (raised by a bridge's height
		// over a bridge), at speed `argument`. The executable reads the
		// spawn cell unchecked; without one the camera stays here.
		if (SpawnCell != nullptr) {
			CoordStruct coords;
			SpawnCell->GetCoords(&coords); // slot 18
			coords.Z = MapClass::Instance.GetZPos(coords); // 0x578080
			Point2D const where{coords.X, coords.Y};
			if ((MapClass::Instance.GetTargetCell(where)->Flags & 0x100) != 0 // 0x565730; +0x140
				|| (MapClass::Instance.GetTargetCell(where)->Flags & 0x400) != 0) {
				coords.Z += BridgeLeptons;
			}
			TacticalClass::Instance->FocusOn(&coords, argument); // 0x887324; 0x6D2420
		}
		break;
	case 35:
		Step_Reshroud(&node, firstPass); // inlined: 0x6EE1B0
		return;
	case 36:
		Step_RevealMap(&node, firstPass); // inlined: 0x6EE1D0
		return;
	case 37:
		// The members are taken off the map and destroyed.
		for (FootClass * member = FirstUnit; member != nullptr;) {
			FootClass * const next = member->NextTeamMember;
			member->Limbo(); // slot 53
			member->UnInit(); // slot 62
			member = next;
		}
		break;
	case 38:
		ScenarioClass::Instance->SetGlobalVariable(static_cast<unsigned>(argument), false);
		break;
	case 39:
		ScenarioClass::Instance->SetLocalVariable(static_cast<unsigned>(argument), true); // 0x689910
		break;
	case 40:
		ScenarioClass::Instance->SetLocalVariable(static_cast<unsigned>(argument), false);
		break;
	case 41:
		Step_UnPanic(&node, firstPass); // inlined: 0x6EDC70
		return;
	case 42:
		Step_ForceFacing(&node, firstPass); // 0x6EDCA0
		return;
	case 43:
		Step_WaitTillFullyLoaded(&node, firstPass); // inlined: 0x6EE1F0
		return;
	case 44:
		Step_TruckUnload(&node, firstPass); // inlined: 0x6EE230
		return;
	case 45:
		Step_TruckLoad(&node, firstPass); // inlined: 0x6EE2A0
		return;
	case 46:
		Step_AttackEnemyStructure(&node, firstPass); // 0x6EE310
		return;
	case 47:
		Step_MoveToEnemyStructure(&node, firstPass); // 0x6EE3F0
		return;
	case 48:
		Step_Scout(&node, firstPass); // 0x6EE800
		return;
	case 49:
		StepCompleted = true;
		AchievedGreatSuccess = true; // +0x84
		return;
	case 50:
		if (!firstPass) {
			return;
		}
		FlashMembers(argument); // inlined: 0x6EF5F0
		break;
	case 51:
		Step_PlayAnim(&node, firstPass); // 0x6EF610
		return;
	case 52:
		if (!firstPass) {
			return;
		}
		TechnoClass::SetTalkBubble(FirstUnit, argument); // 0x70F120
		break;
	case 53:
		Step_GatherAtEnemyBase(&node, firstPass); // 0x6EF700
		return;
	case 54:
		Step_RegroupAtBase(&node, firstPass); // 0x6EFA10
		return;
	case 55:
		Step_IronCurtainMe(&node, firstPass); // 0x6EFC70
		return;
	case 56:
		Step_ChronoshiftToBuilding(&node, firstPass); // 0x6EFE60
		return;
	case 57:
		Step_ChronoshiftToTarget(&node, firstPass); // 0x6F0130
		return;
	case 58:
		Step_MoveToOwnBuilding(&node, firstPass); // 0x6EE5C0
		return;
	case 59:
		Step_AttackWaypointBuilding(&node, firstPass); // 0x6ECA70
		return;
	case 60:
	case 61:
	case 62:
	case 63:
	case 64:
		// Members that head for a grinder, a tank bunker, a bio reactor, a
		// battle bunker or a structure to garrison leave the team.
		for (FootClass * member = FirstUnit; member != nullptr;) {
			FootClass * const next = member->NextTeamMember;
			bool entered = false;
			switch (node.Action) {
			case 60: entered = member->EnterGrinder(); break;       // slot 207
			case 61: entered = member->EnterTankBunker(); break;    // slot 209
			case 62: entered = member->EnterBioReactor(); break;    // slot 208
			case 63: entered = member->EnterBattleBunker(); break;  // slot 210
			default: entered = member->GarrisonStructure(); break;  // slot 211
			}
			if (entered) {
				LiberateMember(member, -1, true); // 0x6EA870
			}
			member = next;
		}
		break;
	default:
		// Above 64: nothing.
		return;
	}
	StepCompleted = true;
}
