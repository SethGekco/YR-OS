#include "team/teamclass.h"

#include "aitrigger/aitriggertypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/delta3.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "runtime/fixes.h"
#include "saveload/classids.h"
#include "scenario/scenarioclass.h"
#include "team/taskforceclass.h"
#include "team/teamtypeclass.h"
#include "types/technotypeclass.h"

#include "object/pointerexpirednotification.h"
#include "team/scriptclass.h"
#include "trigger/tagclass.h"

// gamemd 0x4E6DE0 TeamClass::Array initializer (?)
// gamemd 0x4E6E20 TeamClass::Array exit routine (?)
DynamicVectorClass<TeamClass *> TeamClass::Array;
TeamClass **& TeamClass::ArrayItems = TeamClass::Array.Items;
int & TeamClass::ArrayCount = TeamClass::Array.Count;

// gamemd 0x6E8A90 TeamClass::TeamClass(TeamTypeClass*, HouseClass*, int)
TeamClass::TeamClass(TeamTypeClass * type, HouseClass * owner, int unknown)
	: AbstractClass()
	, Type(type)
{
	CurrentScript = nullptr;
	Owner = owner;
	Target = nullptr;
	SpawnCell = nullptr;
	ClosestMember = nullptr;
	QueuedFocus = nullptr;
	Focus = nullptr;
	unknown_44 = unknown;
	TotalObjects = 0;
	TotalThreatValue = 0;
	CreationFrame = Unsorted::CurrentFrame;
	FirstUnit = nullptr;
	// The clock words of both timers are not written (an uninitialized
	// word in the original; they carry no data). They stay 0 here.
	GuardAreaTimer.StartTime = Unsorted::CurrentFrame;
	GuardAreaTimer.TimeLeft = 0;
	SuspendTimer.StartTime = Unsorted::CurrentFrame;
	SuspendTimer.TimeLeft = 0;
	Tag = nullptr;
	IsTransient = false;
	NeedsReGrouping = false;
	GuardSlowerIsNotUnderStrength = false;
	IsForcedActive = false;
	IsHasBeen = false;
	IsFullStrength = false;
	IsUnderStrength = true;
	IsReforming = false;
	IsLagging = false;
	NeedsToDisappear = true;
	JustDisappeared = false;
	IsMoving = false;
	StepCompleted = true;
	TargetNotAssigned = false;
	IsLeavingMap = false;
	IsSuspended = false;
	AchievedGreatSuccess = false;
	// The five appends are DynamicVectorClass::AddItem inlined.
	Array.AddItem(this);
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this);
	PointerExpiredNotification::NotifyInvalidTag.Array.AddItem(this);
	PointerExpiredNotification::NotifyInvalidObject.Array.AddItem(this);
	PointerExpiredNotification::NotifyInvalidNeuron.Array.AddItem(this);
	for (int & count : CountObjects) {
		count = 0;
	}
	if (Type == nullptr) {
		return;
	}
	if (Owner != nullptr && Type->IsBaseDefense) {
		++Owner->BaseDefenseTeamCount;
	}
	// The zero cell at 0xB0E948 means "no waypoint" (another global than
	// the one GetWaypoint hands out for waypoint -1, also zero).
	CellStruct waypoint{0, 0};
	Type->GetWaypoint(&waypoint);
	if (waypoint.X != 0 || waypoint.Y != 0) {
		// The original asks the type a second time for the cell.
		Type->GetWaypoint(&waypoint);
		SpawnCell = MapClass::Instance.GetCellAt(waypoint);
	}
	++Type->cntInstances;
	if (Type->Tag != nullptr) {
		// operator new(0x38); a failed allocation leaves no tag.
		Tag = new TagClass(Type->Tag);
	}
	// operator new(0x30); a failed allocation leaves no script.
	CurrentScript = new ScriptClass(Type->ScriptType);
}

namespace {

// DynamicVectorClass::Remove in place: the first equal entry leaves.
template<class T>
void RemoveFrom(DynamicVectorClass<T *> & list, TeamClass * team)
{
	int const index = list.FindItemIndex(team);
	if (index != -1) {
		list.RemoveItem(index);
	}
}

} // namespace

// The destructor and its deleting form (vtable slot 8).
// gamemd 0x6E8DE0 TeamClass::~TeamClass()
// gamemd 0x6F0450 TeamClass::~TeamClass()
TeamClass::~TeamClass()
{
	if constexpr (Library::Points) {
		// LIBRARY Delta3 (Phobos 0.3): the scripts' state of the team.
		Library::Delta3::Team_Gone(this);
	}
	// The count is read again on every pass. A team without a type scores
	// on every AI trigger type without a first team type (quirk kept).
	for (int i = 0; i < AITriggerTypeClass::Array.Count; ++i) {
		AITriggerTypeClass * const trigger = AITriggerTypeClass::Array.Items[i];
		if (trigger->Team1 == Type) {
			if (AchievedGreatSuccess) {
				trigger->RegisterSuccess();
			} else {
				trigger->RegisterFailure();
			}
		}
	}
	if (Owner != nullptr && Type != nullptr && Type->IsBaseDefense) {
		--Owner->BaseDefenseTeamCount;
	}
	if (Game::IsActive && Type != nullptr) {
		// LiberateMember unlinks the first member; one that belongs to
		// another team would be asked forever, in the original as well.
		while (FirstUnit != nullptr) {
			LiberateMember(FirstUnit, -1, false);
		}
		--Type->cntInstances;
		if (Tag != nullptr) {
			if (Tag->InstanceCount == 0) {
				Tag->Destroy();
			}
			Tag = nullptr;
		}
	}
	AbstractClass::AnnounceExpiredPointer(this, true);
	RemoveFrom(PointerExpiredNotification::NotifyInvalidNeuron.Array, this);
	RemoveFrom(PointerExpiredNotification::NotifyInvalidObject.Array, this);
	RemoveFrom(PointerExpiredNotification::NotifyInvalidType.Array, this);
	RemoveFrom(PointerExpiredNotification::NotifyInvalidTag.Array, this);
	RemoveFrom(Array, this);
	if (IsTransient && Type != nullptr) {
		delete Type; // slot 8 of the type
	}
}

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
		if constexpr (Library::Points) {
			// LIBRARY Delta6 TeamMember.ConsideredAs= (Phobos 0.5): the
			// entry it joined under.
			typeIndex = Library::Delta6::Member_Entry(this, member, typeIndex);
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
	if constexpr (Library::Points) {
		// LIBRARY Delta6 SetRecruitableOnLiberate= (Phobos 0.5).
		Library::Delta6::Liberated(this, member);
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

// gamemd 0x6EC560 TeamClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL TeamClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0E272DCF, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24.
	*id = ClassIds::Team;
	return 0;
}

#include "runtime/crc.h"

#include <cstdint>

// gamemd 0x6EAE60 TeamClass::PointerExpired(AbstractClass *, bool)
void TeamClass::PointerExpired(AbstractClass * object, bool removed)
{
	if (static_cast<AbstractClass *>(Tag) == object) {
		Tag = nullptr;
	}
	// A null `object` with no members and `removed` set reads address 0x5D8
	// in the executable; the null stays here.
	if (FirstUnit != nullptr && static_cast<AbstractClass *>(FirstUnit) == object && removed) {
		FirstUnit = FirstUnit->NextTeamMember;
	}
	if (static_cast<AbstractClass *>(Owner) == object) {
		Owner = nullptr;
	}
	if (static_cast<AbstractClass *>(CurrentScript) == object) {
		CurrentScript = nullptr;
	}
	if (Focus == object) {
		Focus = nullptr;
	}
	if (QueuedFocus == object) {
		QueuedFocus = nullptr;
	}
	if (static_cast<AbstractClass *>(SpawnCell) == object) {
		SpawnCell = nullptr;
	}
	if (static_cast<AbstractClass *>(Type) == object) {
		Type = nullptr;
	}
	if (static_cast<AbstractClass *>(ClosestMember) == object) {
		ClosestMember = nullptr;
	}
	// The word at +0x44 is compared with the pointer like its neighbors
	// (YRpp types it int; every caller of the constructor passes 0).
	if (static_cast<std::uintptr_t>(static_cast<unsigned>(unknown_44)) == reinterpret_cast<std::uintptr_t>(object)) {
		unknown_44 = 0;
	}
	if (static_cast<AbstractClass *>(Target) == object) {
		Target = nullptr;
	}
}

namespace
{

// CDTimerClass::GetTimeLeft, inlined at each use in the executable: the
// frames left, none once the timer has run out; the stored count while
// the timer is stopped (StartTime -1).
int TeamTimeLeft(CDTimerClass const & timer)
{
	int const remain = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int const passed = Unsorted::CurrentFrame - timer.StartTime; // 0xA8ED84
		if (passed < remain) {
			return remain - passed;
		} else {
			return 0;
		}
	}
	return remain;
}

} // namespace

// gamemd 0x6EC5A0 TeamClass::ComputeCRC(CRCEngine &) const
// The type and the owner are read without a check: a team without one
// faults, as in the original.
void TeamClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	if constexpr (Fixes::Enabled) {
		// FIX TeamCRCNoTypeOrOwner: the executable asks the id of a team's
		// type and owner unchecked (a fault for a team without one); this
		// leaves a missing one's id out.
		if (Type != nullptr) {
			crc(Type->Fetch_ID());
		}
		if (Owner != nullptr) {
			crc(Owner->Fetch_ID());
		}
	} else {
		crc(Type->Fetch_ID());  // +0x24, unchecked
		crc(Owner->Fetch_ID()); // +0x2C, unchecked
	}
	if (ClosestMember != nullptr) {
		crc(ClosestMember->Fetch_ID());
	}
	crc(TotalObjects);
	crc(TotalThreatValue);
	if (FirstUnit != nullptr) {
		crc(FirstUnit->Fetch_ID());
	}
	crc(TeamTimeLeft(GuardAreaTimer));
	crc(TeamTimeLeft(SuspendTimer));
	if (Tag != nullptr) {
		crc(Tag->Fetch_ID());
	}
	crc(IsForcedActive);
	crc(IsHasBeen);
	crc(IsFullStrength);
	crc(IsUnderStrength);
	crc(IsReforming);
	crc(IsLagging);
	crc(NeedsToDisappear);
	crc(JustDisappeared);
	crc(IsMoving);
	crc(StepCompleted);
	// TargetNotAssigned (+0x81) is not part of the checksum.
	crc(IsLeavingMap);
	crc(IsSuspended);
	crc(CountObjects, 0x18);
}

// gamemd 0x6EC3A0 TeamClass::ScanLimit()
void TeamClass::ScanLimit()
{
	AssignMissionTarget(nullptr);
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		member->SetTarget(nullptr); // slot 242
		member->IsScanLimited = true;
	}
}

// gamemd 0x6EC300 TeamClass::IsMovingOffMap() const (?)
bool TeamClass::IsMovingOffMap() const
{
	// The script is not checked for null, as in the original.
	if (!IsMoving || !CurrentScript->IsOnAction()) {
		return false;
	}
	ScriptActionNode action;
	CurrentScript->GetCurrentAction(&action);
	if (action.Action != 3) {
		return false;
	}
	CellStruct cell;
	ScenarioClass::Instance->GetWaypointCoords(&cell, action.Argument);
	return !MapClass::Instance.IsWithinUsableArea(cell, true);
}

// gamemd 0x6EF5F0 TeamClass::FlashMembers(int) (?)
void TeamClass::FlashMembers(int duration)
{
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		member->Flashing.DurationRemaining = duration;
	}
}

// gamemd 0x6EF9E0 TeamClass::IsUsable(ObjectClass const *) (?)
bool TeamClass::IsUsable(ObjectClass const * object)
{
	return object != nullptr && object->IsAlive && object->Health != 0
		&& (Unsorted::ScenarioInit != 0 || !object->InLimbo);
}

// gamemd 0x6EC370 TeamClass::AreAllMembersInPlayfield() const (?)
bool TeamClass::AreAllMembersInPlayfield() const
{
	for (FootClass const * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		if (!member->IsInPlayfield) {
			return false;
		}
	}
	return true;
}

#include "rules/rulesclass.h"

// gamemd 0x6F03B0 TeamClass::GetStrayDistance() const (?)
int TeamClass::GetStrayDistance() const
{
	ScriptActionNode action;
	CurrentScript->GetCurrentAction(&action); // +0x28; 0x691500
	if (action.Action == 0x36 || action.Action == 0x35) {
		return RulesClass::Instance->RelaxedStray; // +0x1720
	}
	return RulesClass::Instance->Stray; // +0x171C
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for TeamClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EF8A0 VectorClass<TeamClass *>::~VectorClass() (deleting)
// gamemd 0x4EF8F0 DynamicVectorClass<TeamClass *>::~DynamicVectorClass() (deleting)
template VectorClass<TeamClass *>::~VectorClass();
// gamemd 0x4EA040 VectorClass<TeamClass *>::operator==(VectorClass<TeamClass *> const &) const
template bool VectorClass<TeamClass *>::operator==(VectorClass<TeamClass *> const &) const;
// gamemd 0x4EA080 VectorClass<TeamClass *>::SetCapacity(int, TeamClass * *)
template bool VectorClass<TeamClass *>::SetCapacity(int, TeamClass * *);
// gamemd 0x4EA1C0 DynamicVectorClass<TeamClass *>::SetCapacity(int, TeamClass * *)
template bool DynamicVectorClass<TeamClass *>::SetCapacity(int, TeamClass * *);
// gamemd 0x4EA130 VectorClass<TeamClass *>::Clear()
template void VectorClass<TeamClass *>::Clear();
// gamemd 0x4E84D0 DynamicVectorClass<TeamClass *>::Clear()
template void DynamicVectorClass<TeamClass *>::Clear();
// gamemd 0x4EA160 VectorClass<TeamClass *>::FindItemIndex(TeamClass * const &) const
template int VectorClass<TeamClass *>::FindItemIndex(TeamClass * const &) const;
// gamemd 0x4EA270 DynamicVectorClass<TeamClass *>::FindItemIndex(TeamClass * const &) const
template int DynamicVectorClass<TeamClass *>::FindItemIndex(TeamClass * const &) const;
// gamemd 0x4EA1A0 VectorClass<TeamClass *>::GetItemIndex(TeamClass * const *) const
// gamemd 0x4E8500 VectorClass<TeamClass *>::GetItemIndex(TeamClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TeamClass *>::GetItemIndex(TeamClass * const *) const;
// gamemd 0x4E8520 VectorClass<TeamClass *>::GetItem(int) const
template TeamClass * VectorClass<TeamClass *>::GetItem(int) const;

// gamemd 0x6EC540 TeamClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL TeamClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}
