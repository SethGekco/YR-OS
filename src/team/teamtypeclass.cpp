#include "team/teamtypeclass.h"

#include "scenario/scenarioclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"

CellStruct UndefinedTeamWaypointCell = {0, 0};

// gamemd 0x6F1870 TeamTypeClass::GetGroup() const
int TeamTypeClass::GetGroup() const
{
	int group = Group;
	// The test against -2 is redundant (a -2 is not -1); kept as written.
	if (group != -2 && group == -1 && TaskForce != nullptr) {
		group = TaskForce->Group;
	}
	return group;
}

// gamemd 0x6F18A0 TeamTypeClass::GetWaypoint(CellStruct * dest) const
void TeamTypeClass::GetWaypoint(CellStruct * dest) const
{
	if (Waypoint == -1) {
		*dest = UndefinedTeamWaypointCell;
		return;
	}
	ScenarioClass::Instance->GetWaypointCoords(dest, Waypoint);
}

// gamemd 0x6F18E0 TeamTypeClass::GetTransportWaypoint(CellStruct * dest) const
void TeamTypeClass::GetTransportWaypoint(CellStruct * dest) const
{
	if (TransportWaypoint == -1) {
		*dest = UndefinedTeamWaypointCell;
		return;
	}
	ScenarioClass::Instance->GetWaypointCoords(dest, TransportWaypoint);
}

// gamemd 0x6F1F70 TeamTypeClass::FindFirstInstance() const
TeamClass * TeamTypeClass::FindFirstInstance() const
{
	for (int i = 0; i < TeamClass::ArrayCount; ++i) {
		TeamClass * team = TeamClass::ArrayItems[i];
		if (team->Type == this) {
			return team;
		}
	}
	return nullptr;
}

#include "object/pointerexpirednotification.h"
#include "object/pointerexpirednotification.h"

DynamicVectorClass<TeamTypeClass *> TeamTypeClass::Array;

// gamemd 0x6F06E0 TeamTypeClass::TeamTypeClass(const char*)
TeamTypeClass::TeamTypeClass(char const * id)
	: AbstractTypeClass(id)
{
	ArrayIndex = -1;
	Group = -1;
	VeteranLevel = 1;
	// The sixteen flags from Loadable to OnTransOnly are cleared, which
	// the member initializers do.
	Priority = 7;
	Max = -1;
	field_BC = 0;
	MindControlDecision = 0;
	Owner = nullptr;
	idxHouse = -1;
	TechLevel = 0;
	Tag = nullptr;
	Waypoint = -1;
	TransportWaypoint = -1;
	cntInstances = 0;
	ScriptType = nullptr;
	TaskForce = nullptr;
	IsGlobal = 0;
	field_EC = 9;
	field_F0 = true;
	field_F1 = false;
	AvoidThreats = false;
	IonImmune = false;
	TransportsReturnOnUnload = false;
	AreTeamMembersRecruitable = true;
	IsBaseDefense = false;
	OnlyTargetHouseEnemy = false;
	// The original stores the four vtable pointers, appends to Array
	// (DynamicVectorClass::AddItem inlined), takes the index the search of
	// Array finds (-1 when the append failed) and appends to
	// NotifyInvalidType.
	Array.AddItem(this);
	ArrayIndex = Array.FindItemIndex(this); // slot 4 of the vector
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this);
}

#include "team/scripttypeclass.h"

// gamemd 0x6F1030 TeamTypeClass::PointerExpired(AbstractClass *, bool)
void TeamTypeClass::PointerExpired(AbstractClass * object, bool removed)
{
	if (reinterpret_cast<AbstractClass *>(Tag) == object) {
		Tag = nullptr;
	}
	if (reinterpret_cast<AbstractClass *>(Owner) == object) {
		Owner = nullptr;
	}
	if (static_cast<AbstractClass *>(TaskForce) == object) {
		TaskForce = nullptr;
	}
	if (static_cast<AbstractClass *>(ScriptType) == object) {
		ScriptType = nullptr;
	}
	if (ScriptType != nullptr) {
		ScriptType->PointerExpired(object, removed);
	}
}

// gamemd 0x6F1C40 TeamTypeClass::GetClassID(ClassID *) const
long TeamTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xD1DBA64E, 0x11D20778, 0x6000A5AC, 0xB55B0508.
	*id = ClassID{0xD1DBA64E, 0x0778, 0x11D2, {0xAC, 0xA5, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x6F0A70 TeamTypeClass::DestroyAllInstances()
void TeamTypeClass::DestroyAllInstances()
{
	// The count is read again on every pass; entries are read through
	// without a null check, as in the original.
	for (int i = 0; i < TeamClass::Array.Count; ++i) {
		TeamClass * const team = TeamClass::Array.Items[i];
		if (team->Type == this) {
			delete team; // slot 8
			--i;
		}
	}
}

#include "game/globals.h"
#include "house/houseclass.h"
#include "session/sessionclass.h"

#include <new>

// gamemd 0x6F09C0 TeamTypeClass::CreateTeam(HouseClass*)
TeamClass * TeamTypeClass::CreateTeam(HouseClass * owner)
{
	// (Two calls of the compiled-out debug print 0x4068E0, "Create One
	// Of...." and "Creating a new team named '%s'.", are dropped.)
	if (owner == nullptr) {
		owner = Owner;
		if (owner == nullptr) {
			if (!HouseClass::Index_IsMP(idxHouse)) {
				return nullptr;
			}
			owner = HouseClass::FindByPlayerAt(idxHouse);
			if (owner == nullptr) {
				return nullptr;
			}
		}
	}
	if (Unsorted::ScenarioInit == 0 && Max >= 0) {
		if (SessionClass::Instance.GameMode == 0) {
			if (cntInstances >= Max) {
				return nullptr;
			}
		} else if (owner->CountTeamsOfType(this) >= Max) {
			return nullptr;
		}
	}
	return new (std::nothrow) TeamClass(this, owner, 0);
}

// gamemd 0x6F1F30 TeamTypeClass::FlashAllInstances(int)
void TeamTypeClass::FlashAllInstances(int duration)
{
	// The count is read again on every pass.
	for (int i = 0; i < TeamClass::Array.Count; ++i) {
		TeamClass * const team = TeamClass::Array.Items[i];
		if (team->Type == this) {
			team->FlashMembers(duration);
		}
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for TeamTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0430 VectorClass<TeamTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0480 DynamicVectorClass<TeamTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<TeamTypeClass *>::~VectorClass();
// gamemd 0x4ECC80 VectorClass<TeamTypeClass *>::operator==(VectorClass<TeamTypeClass *> const &) const
template bool VectorClass<TeamTypeClass *>::operator==(VectorClass<TeamTypeClass *> const &) const;
// gamemd 0x4ECCC0 VectorClass<TeamTypeClass *>::SetCapacity(int, TeamTypeClass * *)
template bool VectorClass<TeamTypeClass *>::SetCapacity(int, TeamTypeClass * *);
// gamemd 0x4ECE00 DynamicVectorClass<TeamTypeClass *>::SetCapacity(int, TeamTypeClass * *)
template bool DynamicVectorClass<TeamTypeClass *>::SetCapacity(int, TeamTypeClass * *);
// gamemd 0x4ECD70 VectorClass<TeamTypeClass *>::Clear()
template void VectorClass<TeamTypeClass *>::Clear();
// gamemd 0x4E8BA0 DynamicVectorClass<TeamTypeClass *>::Clear()
template void DynamicVectorClass<TeamTypeClass *>::Clear();
// gamemd 0x4ECDA0 VectorClass<TeamTypeClass *>::FindItemIndex(TeamTypeClass * const &) const
template int VectorClass<TeamTypeClass *>::FindItemIndex(TeamTypeClass * const &) const;
// gamemd 0x4ECEB0 DynamicVectorClass<TeamTypeClass *>::FindItemIndex(TeamTypeClass * const &) const
template int DynamicVectorClass<TeamTypeClass *>::FindItemIndex(TeamTypeClass * const &) const;
// gamemd 0x4ECDE0 VectorClass<TeamTypeClass *>::GetItemIndex(TeamTypeClass * const *) const
// gamemd 0x4E8BD0 VectorClass<TeamTypeClass *>::GetItemIndex(TeamTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TeamTypeClass *>::GetItemIndex(TeamTypeClass * const *) const;
// gamemd 0x4E8BF0 VectorClass<TeamTypeClass *>::GetItem(int) const
template TeamTypeClass * VectorClass<TeamTypeClass *>::GetItem(int) const;

// The vector functions the executable holds for TeamTypeClass const *: each is
// a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x510310 VectorClass<TeamTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x50E8C0 DynamicVectorClass<TeamTypeClass const *>::~DynamicVectorClass() (deleting)
// gamemd 0x50E7E0 TypeList<TeamTypeClass const *>::~TypeList() (deleting)
template VectorClass<TeamTypeClass const *>::~VectorClass();
// gamemd 0x50F740 VectorClass<TeamTypeClass const *>::operator==(VectorClass<TeamTypeClass const *> const &) const
template bool VectorClass<TeamTypeClass const *>::operator==(VectorClass<TeamTypeClass const *> const &) const;
// gamemd 0x50F860 VectorClass<TeamTypeClass const *>::FindItemIndex(TeamTypeClass const * const &) const
template int VectorClass<TeamTypeClass const *>::FindItemIndex(TeamTypeClass const * const &) const;
// gamemd 0x50F8A0 VectorClass<TeamTypeClass const *>::GetItemIndex(TeamTypeClass const * const *) const
// gamemd 0x50E6D0 VectorClass<TeamTypeClass const *>::GetItemIndex(TeamTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TeamTypeClass const *>::GetItemIndex(TeamTypeClass const * const *) const;
// gamemd 0x50E6F0 VectorClass<TeamTypeClass const *>::GetItem(int) const
template TeamTypeClass const * VectorClass<TeamTypeClass const *>::GetItem(int) const;

// gamemd 0x6F2070 TeamTypeClass::GetHouse()
HouseClass * TeamTypeClass::GetHouse() const
{
	if (Owner != nullptr) { // +0xC4
		return Owner;
	}
	if (HouseClass::Index_IsMP(idxHouse)) { // +0xC8
		return HouseClass::FindByPlayerAt(idxHouse);
	}
	return nullptr;
}

// gamemd 0x6F1B90 TeamTypeClass::Save(IStream *, BOOL)
long TeamTypeClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

#include "platform/stricmp.h"
#include "runtime/gamenew.h"

// gamemd 0x6F0FC0 TeamTypeClass::FindByNameOrID(char const *) (?)
TeamTypeClass * TeamTypeClass::FindByNameOrID(char const * name)
{
	if (name != nullptr) {
		for (int i = 0; i < Array.Count; ++i) { // 0xA8ECB0
			if (Platform_Stricmp(name, Array.Items[i]->ID) == 0 // 0xA8ECA4; +0x24
				|| Platform_Stricmp(name, Array.Items[i]->Name) == 0) { // +0x64
				return Array.Items[i];
			}
		}
	}
	return nullptr;
}

// gamemd 0x6F1920 TeamTypeClass::FindOrAllocate(char const *) (?)
TeamTypeClass * TeamTypeClass::FindOrAllocate(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694.
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) {
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) {
			return Array.Items[i];
		}
	}
	return GameNew<TeamTypeClass>(name); // 0xF8 bytes; 0x6F06E0
}
