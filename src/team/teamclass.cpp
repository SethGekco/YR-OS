#include "team/teamclass.h"

#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "team/taskforceclass.h"
#include "team/teamtypeclass.h"
#include "types/technotypeclass.h"

TeamClass ** TeamClass::ArrayItems = nullptr;
int TeamClass::ArrayCount = 0;

// gamemd 0x6EA870 TeamClass::LiberateMember(FootClass*, int, byte)
bool TeamClass::LiberateMember(FootClass * member, int typeIndex, bool unknown)
{
	member->unknown_bool_6B8 = true;
	if (member->Team != this) {
		return true;
	}
	// The team's tag comes off a computer house's member.
	if (member->AttachedTag == Tag && member->Owner != nullptr && !member->Owner->IsControlledByHuman()) {
		member->AttachTrigger(nullptr);
	}
	TaskForceClass const * const taskForce = Type != nullptr ? Type->TaskForce : nullptr;
	if (typeIndex == -1 && taskForce != nullptr && taskForce->CountEntries > 0) {
		// The entry whose type is the member's (slot 34), or CountEntries.
		typeIndex = 0;
		for (;;) {
			if (taskForce->Entries[typeIndex].Type == member->GetType()) {
				break;
			}
			++typeIndex;
			if (typeIndex >= taskForce->CountEntries) {
				break;
			}
		}
	}
	// An unsigned compare: -1 (no entry) never counts.
	if (taskForce != nullptr && static_cast<unsigned>(typeIndex) < static_cast<unsigned>(taskForce->CountEntries)) {
		--CountObjects[typeIndex];
	}
	// The member list is walked until the member was unlinked and an
	// initiated member seen (or the list ends).
	bool anyInitiated = false;
	bool found = false;
	FootClass * previous = nullptr;
	FootClass * node = FirstUnit;
	while (node != nullptr && (!found || !anyInitiated)) {
		if (node == member) {
			if (previous == nullptr) {
				FirstUnit = node->NextTeamMember;
			} else {
				previous->NextTeamMember = node->NextTeamMember;
			}
			FootClass * const next = node->NextTeamMember;
			node->NextTeamMember = nullptr;
			node->Team = nullptr;
			node->SuspendedMission = Mission::None;
			node->LastDestination = nullptr;
			node->LastTarget = nullptr;
			--TotalObjects;
			int const threat = member->GetThreatValue(); // slot 176
			found = true;
			TotalThreatValue -= threat;
			node = next;
		} else {
			if (anyInitiated || node->IsInitiated) {
				anyInitiated = true;
			}
			previous = node;
			node = node->NextTeamMember;
		}
	}
	if (member->Team != nullptr) {
		member->Team = nullptr;
	}
	if (Unsorted::ScenarioInit == 0 && member->IsAlive && !member->IsCrashing && !member->InLimbo && !unknown) {
		member->EnterIdleMode(false, true); // slot 289
	}
	if (!anyInitiated && FirstUnit != nullptr) {
		FirstUnit->IsInitiated = true;
		SpawnCell = nullptr;
	}
	JustDisappeared = true;
	NeedsToDisappear = true;
	return true;
}

// gamemd 0x6E9050 TeamClass::AssignMissionTarget(AbstractClass*)
void TeamClass::AssignMissionTarget(AbstractClass * target)
{
	if (target != QueuedFocus && QueuedFocus != nullptr) {
		for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
			AbstractClass * const focus = QueuedFocus;
			AbstractClass * const memberTarget = member->Target;
			AbstractClass * const destination = member->Destination;
			if (memberTarget == focus || destination == focus) {
				member->QueueMission(Mission::Guard, false); // slot 122
				if (destination == focus) {
					member->SetDestination(nullptr, true); // slot 288
				}
				if (memberTarget == focus) {
					member->SetTarget(nullptr); // slot 242
				}
			}
		}
	}
	if (Focus == QueuedFocus || Focus == nullptr) {
		Focus = target;
	}
	QueuedFocus = target;
	if (target != nullptr && target->WhatAmI() == AbstractType::Cell) {
		if (!MapClass::Instance.IsWithinUsableArea(static_cast<CellClass *>(target), true)) {
			IsLeavingMap = true;
			for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
				member->SetDestination(nullptr, true); // slot 288
			}
		} else {
			IsLeavingMap = false;
		}
	}
}

// gamemd 0x6EF4D0 TeamClass::GetTaskForceMissingMemberTypes(DynamicVectorClass<TechnoTypeClass*>&)
void TeamClass::GetTaskForceMissingMemberTypes(DynamicVectorClass<TechnoTypeClass *> & result) const
{
	// The type and its task force are read unchecked.
	TaskForceClass const * const taskForce = Type->TaskForce;
	for (int i = 0; i < taskForce->CountEntries; ++i) {
		TechnoTypeClass * const type = taskForce->Entries[i].Type;
		// DynamicVectorClass::AddItem, inlined in the original (the growth
		// through SetCapacity goes through the vector's vtable).
		for (int n = taskForce->Entries[i].Amount; n > 0; --n) {
			result.AddItem(type);
		}
	}
	for (FootClass const * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		TechnoTypeClass * const type = member->GetTechnoType(); // slot 33
		int const index = result.FindItemIndex(type); // through the vector's vtable
		// RemoveItem, inlined: the count drops and the entries above the
		// index move down.
		if (index != -1 && index < result.Count) {
			result.RemoveItem(index);
		}
	}
}
