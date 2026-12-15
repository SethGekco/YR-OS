#include "team/teamclass.h"

#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "layer/logicclass.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "movie/movie.h"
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

	if constexpr (Library::Points) {
		// LIBRARY Delta3 (Phobos 0.3): scripts 16000 and 16001's timed jumps.
		Library::Delta3::Team_Jumps(this);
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
		Step_MoveToCell(&node, firstPass); // inlined: 0x6EC770
		return;
	case 5:
		Step_Guard(&node, firstPass); // inlined: 0x6ED770
		return;
	case 6:
		Step_JumpToLine(&node, firstPass); // inlined: 0x6EDE10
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
		Step_SetGlobal(&node, firstPass); // inlined: 0x6EDA90
		return;
	case 13:
		Step_IdleAnim(&node, firstPass); // inlined: 0x6EDDC0
		return;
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
		Step_ChangeHouse(&node, firstPass); // inlined: 0x6ECF50
		return;
	case 21:
		Step_Scatter(&node, firstPass); // inlined: 0x6ECF10
		return;
	case 22:
		Step_MoveToShroud(&node, firstPass); // inlined: 0x6EC730
		return;
	case 23:
		Step_PlayerLoses(&node, firstPass); // inlined: 0x6EDE60
		return;
	case 24:
		Step_Nothing(&node, firstPass); // inlined: 0x6EDE80
		return;
	case 25:
		Step_PlaySound(&node, firstPass); // inlined: 0x6EDE90
		return;
	case 26:
		Step_PlayMovie(&node, firstPass); // inlined: 0x6EDEC0
		return;
	case 27:
		Step_PlayMusic(&node, firstPass); // inlined: 0x6EDEF0
		return;
	case 28:
		Step_ReduceTiberium(&node, firstPass); // inlined: 0x6EDF10
		return;
	case 29:
		Step_BeginProduction(&node, firstPass); // inlined: 0x6EDF90
		return;
	case 30:
		Step_FireSale(&node, firstPass); // inlined: 0x6EDFB0
		return;
	case 31:
		Step_SelfDestruct(&node, firstPass); // inlined: 0x6EDFD0
		return;
	case 32:
		Step_StartLightningStorm(&node, firstPass); // inlined: 0x6EE0A0
		return;
	case 33:
		Step_StopLightningStorm(&node, firstPass); // inlined: 0x6EE0E0
		return;
	case 34:
		Step_CenterCamera(&node, firstPass); // inlined: 0x6EE100
		return;
	case 35:
		Step_Reshroud(&node, firstPass); // inlined: 0x6EE1B0
		return;
	case 36:
		Step_RevealMap(&node, firstPass); // inlined: 0x6EE1D0
		return;
	case 37:
		Step_DeleteMembers(&node, firstPass); // inlined: 0x6EE050
		return;
	case 38:
		Step_ClearGlobal(&node, firstPass); // inlined: 0x6EDAC0
		return;
	case 39:
		Step_SetLocal(&node, firstPass); // inlined: 0x6EDAF0
		return;
	case 40:
		Step_ClearLocal(&node, firstPass); // inlined: 0x6EDB20
		return;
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
		Step_GreatSuccess(&node, firstPass); // inlined: 0x6EF450
		return;
	case 50:
		Step_FlashMembers(&node, firstPass); // inlined: 0x6EF5C0
		return;
	case 51:
		Step_PlayAnim(&node, firstPass); // 0x6EF610
		return;
	case 52:
		Step_TalkBubble(&node, firstPass); // inlined: 0x6EF6D0
		return;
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
		Step_EnterGrinder(&node, firstPass); // inlined: 0x6ECB50
		return;
	case 61:
		Step_EnterTankBunker(&node, firstPass); // inlined: 0x6ECBA0
		return;
	case 62:
		Step_EnterBioReactor(&node, firstPass); // inlined: 0x6ECBF0
		return;
	case 63:
		Step_EnterBattleBunker(&node, firstPass); // inlined: 0x6ECC40
		return;
	case 64:
		Step_GarrisonStructure(&node, firstPass); // inlined: 0x6ECC90
		return;
	default:
		if constexpr (Library::Points) {
			// LIBRARY Gamma12 (Ares 3.0): scripts 65 to 70.
			if (Library::Gamma12::Script_Step(this, node)) {
				return;
			}
			// LIBRARY Delta2 (Phobos 0.2): scripts 71 to 73.
			if (Library::Delta2::Script_Step(this, node, firstPass)) {
				return;
			}
			// LIBRARY Delta3 (Phobos 0.3): scripts 10000 to 16004.
			if (Library::Delta3::Script_Step(this, node, firstPass)) {
				return;
			}
		}
		// Above 64: nothing.
		return;
	}
}
