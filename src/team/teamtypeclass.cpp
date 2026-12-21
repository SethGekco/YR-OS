#include "team/teamtypeclass.h"

#include "saveload/classids.h"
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
#include "runtime/fixes.h"

// gamemd 0x4E70E0 TeamTypeClass::Array initializer (?)
// gamemd 0x4E7120 TeamTypeClass::Array exit routine (?)
DynamicVectorClass<TeamTypeClass *> TeamTypeClass::Array; // 0xA8ECA0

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
long OPENYR_SYSTEM_CALL TeamTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xD1DBA64E, 0x11D20778, 0x6000A5AC, 0xB55B0508.
	*id = ClassIds::TeamType;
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
// SuggestedTeams' own (0x6F0AB0): its list built empty, and its result
// copied (VectorClass's part in line, then this assignment, then Count and
// CapacityIncrement).
// gamemd 0x6F2230 DynamicVectorClass<TeamTypeClass const *>::DynamicVectorClass(int, TeamTypeClass const * *) (as 0x477DB0)
template DynamicVectorClass<TeamTypeClass const *>::DynamicVectorClass(int, TeamTypeClass const * *);
// gamemd 0x6F2780 VectorClass<TeamTypeClass const *>::operator=(VectorClass<TeamTypeClass const *> const &) (as 0x478720)
template VectorClass<TeamTypeClass const *> & VectorClass<TeamTypeClass const *>::operator=(VectorClass<TeamTypeClass const *> const &);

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
long OPENYR_SYSTEM_CALL TeamTypeClass::Save(IStream * stream, int clearDirty)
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

#include "foot/footclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/iniclass.h"
#include "map/mapclass.h"
#include "mission/missionclass.h"
#include "runtime/crc.h"
#include "swizzle/swizzlemanagerclass.h"
#include "text/stricmp.h"
#include "text/strtrim.h"
#include "trigger/tagtypeclass.h"
#include "trigger/triggerimage.h"
#include "trigger/waypointname.h"
#include "types/technotypeclass.h"
#include "library/delta6.h"
#include "library/library.h"

#include <cctype>
#include <cstdio>

// gamemd 0x6F0680 TeamTypeClass::HexIDValue(char const *) (?)
int TeamTypeClass::HexIDValue(char const * text)
{
	// isxdigit (0x7C99B4), isdigit (0x7C998C), toupper (0x7C97D3); the
	// value grows as an unsigned (the original's multiply wraps). A byte
	// above 0x7F is no digit here.
	unsigned value = 0;
	for (;; ++text) {
		unsigned char const c = static_cast<unsigned char>(*text);
		if (c >= 0x80 || std::isxdigit(c) == 0) {
			break;
		}
		if (std::isdigit(c) == 0) {
			value = value * 16 - 0x37 + static_cast<unsigned>(std::toupper(c));
		} else {
			value = value * 16 - 0x30 + c;
		}
	}
	return static_cast<int>(value);
}

// gamemd 0x6F1090 TeamTypeClass::LoadFromINI(CCINIClass *)
// gamemd 0x6F1320 TeamTypeClass::CanRecruitUnit(FootClass*, HouseClass*)
// (0x6F1320 is YRpp's name and a seeded function start, but no function
// starts there: it is the tail of this one from the TechLevel store on.
// The real CanRecruitUnit is 0x6F1E20.)
bool TeamTypeClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!AbstractTypeClass::LoadFromINI(ini)) { // 0x410A60
		return false;
	}
	char const * const section = ID;
	// The house: the owner's country index is the default.
	int const current = Owner != nullptr ? Owner->Type->ArrayIndex : -1; // +0xC4; +0x34, +0xB8
	int const house = ini->ReadHouseType(section, "House", current); // 0x475540; 0x8173E8
	if (HouseClass::Index_IsMP(house)) { // 0x510F60
		idxHouse = house; // +0xC8
		Owner = nullptr;
	} else if (house != -1) {
		Owner = HouseClass::FindByCountryIndex(house); // 0x502D30
		idxHouse = -1;
	}
	VeteranLevel = ini->ReadInteger(section, "VeteranLevel", VeteranLevel); // 0x5276D0; +0xA0
	MindControlDecision = ini->ReadInteger(section, "MindControlDecision", MindControlDecision); // +0xC0
	Loadable = ini->ReadBool(section, "Loadable", Loadable); // 0x5295F0; +0xA4
	Full = ini->ReadBool(section, "Full", Full); // +0xA5
	Annoyance = ini->ReadBool(section, "Annoyance", Annoyance); // +0xA6
	GuardSlower = ini->ReadBool(section, "GuardSlower", GuardSlower); // +0xA7
	Autocreate = ini->ReadBool(section, "Autocreate", Autocreate); // +0xA9
	Prebuild = ini->ReadBool(section, "Prebuild", Prebuild); // +0xAA
	Reinforce = ini->ReadBool(section, "Reinforce", Reinforce); // +0xAB
	Droppod = ini->ReadBool(section, "Droppod", Droppod); // +0xB0
	UseTransportOrigin = ini->ReadBool(section, "UseTransportOrigin", UseTransportOrigin); // +0xB1
	Recruiter = ini->ReadBool(section, "Recruiter", Recruiter); // +0xA8
	Whiner = ini->ReadBool(section, "Whiner", Whiner); // +0xAC
	Suicide = ini->ReadBool(section, "Suicide", Suicide); // +0xAF
	LooseRecruit = ini->ReadBool(section, "LooseRecruit", LooseRecruit); // +0xAE
	Aggressive = ini->ReadBool(section, "Aggressive", Aggressive); // +0xAD
	OnTransOnly = ini->ReadBool(section, "OnTransOnly", OnTransOnly); // +0xB3
	Priority = ini->ReadInteger(section, "Priority", Priority); // +0xB4
	Max = ini->ReadInteger(section, "Max", Max); // +0xB8
	TechLevel = ini->ReadInteger(section, "TechLevel", TechLevel); // +0xCC
	// YRpp places CanRecruitUnit at 0x6F1320, inside this function.
	char buffer[0x80];
	TagTypeClass * tag = Tag;
	if (ini->ReadString(section, "Tag", "", buffer, sizeof(buffer)) != 0) { // 0x528A10
		tag = TagTypeClass::FindOrAllocate(buffer); // 0x6E6310
	}
	Tag = tag; // +0xD0
	Group = ini->ReadInteger(section, "Group", Group); // +0x9C
	AvoidThreats = ini->ReadBool(section, "AvoidThreats", AvoidThreats); // +0xF2
	IonImmune = ini->ReadBool(section, "IonImmune", IonImmune); // +0xF3
	IsBaseDefense = ini->ReadBool(section, "IsBaseDefense", IsBaseDefense); // +0xF6
	OnlyTargetHouseEnemy = ini->ReadBool(section, "OnlyTargetHouseEnemy", OnlyTargetHouseEnemy); // +0xF7
	TransportsReturnOnUnload = ini->ReadBool(section, "TransportsReturnOnUnload", TransportsReturnOnUnload); // +0xF4
	AreTeamMembersRecruitable = ini->ReadBool(section, "AreTeamMembersRecruitable", AreTeamMembersRecruitable); // +0xF5
	// The waypoints default to their own letters (0x763610), read into a
	// 64-byte buffer.
	char letters[0x40];
	if (ini->ReadString(section, "Waypoint", Waypoint::Name(Waypoint), letters, sizeof(letters)) > 0) {
		Waypoint = Waypoint::Index(letters); // 0x763690; +0xD4
	}
	if (ini->ReadString(section, "TransportWaypoint", Waypoint::Name(TransportWaypoint), letters, sizeof(letters)) > 0) {
		TransportWaypoint = Waypoint::Index(letters); // +0xD8
	}
	ScriptTypeClass * script = ScriptType;
	if (ini->ReadString(section, "Script", "", buffer, sizeof(buffer)) != 0) {
		script = ScriptTypeClass::FindOrAllocate(buffer); // 0x691C00
	}
	ScriptType = script; // +0xE0
	TaskForceClass * force = TaskForce;
	if (ini->ReadString(section, "TaskForce", "", buffer, sizeof(buffer)) != 0) {
		force = TaskForceClass::FindOrAllocate(buffer); // 0x6E85F0
	}
	TaskForce = force; // +0xE4
	if constexpr (Library::Points) {
		// LIBRARY Delta6 SetRecruitableOnLiberate= (Phobos 0.5).
		Library::Delta6::Read_Liberate_Team(this, ini);
	}
	if (TaskForce == nullptr) {
		if (TaskForceClass::Array.Count < 1) { // 0xA8E8E0
			return false;
		}
		TaskForce = TaskForceClass::Array.Items[0];
	}
	if (ScriptType == nullptr) {
		if (ScriptTypeClass::Array.Count < 1) { // 0x8B41D8
			return false;
		}
		ScriptType = ScriptTypeClass::Array.Items[0];
	}
	return true;
}

// gamemd 0x6F1550 TeamTypeClass::SaveToINI(CCINIClass *)
bool TeamTypeClass::SaveToINI(INIClass * ini)
{
	if (!AbstractTypeClass::SaveToINI(ini)) { // 0x410B90
		return false;
	}
	int house = -1;
	if (Owner != nullptr) {
		house = Owner->Type->ArrayIndex; // +0x34, +0xB8
	} else if (HouseClass::Index_IsMP(idxHouse)) { // 0x510F60
		house = idxHouse;
	}
	char const * const section = ID;
	ini->WriteInteger(section, "VeteranLevel", VeteranLevel, 0); // 0x5275C0
	ini->WriteInteger(section, "MindControlDecision", MindControlDecision, 0);
	ini->WriteBool(section, "Loadable", Loadable); // 0x529560
	ini->WriteBool(section, "Full", Full);
	ini->WriteBool(section, "Annoyance", Annoyance);
	ini->WriteBool(section, "GuardSlower", GuardSlower);
	ini->WriteHouseType(section, "House", house); // 0x475610
	ini->WriteBool(section, "Recruiter", Recruiter);
	ini->WriteBool(section, "Autocreate", Autocreate);
	ini->WriteBool(section, "Prebuild", Prebuild);
	ini->WriteBool(section, "Reinforce", Reinforce);
	ini->WriteBool(section, "Droppod", Droppod);
	ini->WriteBool(section, "UseTransportOrigin", UseTransportOrigin);
	ini->WriteBool(section, "Whiner", Whiner);
	ini->WriteBool(section, "LooseRecruit", LooseRecruit);
	ini->WriteBool(section, "Aggressive", Aggressive);
	ini->WriteBool(section, "Suicide", Suicide);
	ini->WriteInteger(section, "Priority", Priority, 0);
	ini->WriteInteger(section, "Max", Max, 0);
	ini->WriteInteger(section, "TechLevel", TechLevel, 0);
	ini->WriteInteger(section, "Group", Group, 0);
	ini->WriteBool(section, "OnTransOnly", OnTransOnly);
	ini->WriteBool(section, "AvoidThreats", AvoidThreats);
	ini->WriteBool(section, "IonImmune", IonImmune);
	ini->WriteBool(section, "TransportsReturnOnUnload", TransportsReturnOnUnload);
	ini->WriteBool(section, "AreTeamMembersRecruitable", AreTeamMembersRecruitable);
	ini->WriteBool(section, "IsBaseDefense", IsBaseDefense);
	ini->WriteBool(section, "OnlyTargetHouseEnemy", OnlyTargetHouseEnemy);
	if (Tag != nullptr) {
		ini->WriteString(section, "Tag", Tag->ID); // 0x528660
	}
	ini->WriteString(section, "Waypoint", Waypoint::Name(Waypoint)); // 0x763610
	ini->WriteString(section, "TransportWaypoint", Waypoint::Name(TransportWaypoint));
	if (ScriptType != nullptr) {
		ini->WriteString(section, "Script", ScriptType->ID);
	}
	if (TaskForce != nullptr) {
		ini->WriteString(section, "TaskForce", TaskForce->ID);
	}
	return true;
}

// gamemd 0x6F19B0 TeamTypeClass::LoadFromINIList(CCINIClass*, bool)
void TeamTypeClass::LoadFromINIList(INIClass * ini, int global)
{
	int const count = ini->GetKeyCount("TeamTypes"); // 0x526960; 0x8430FC
	for (int i = 0; i < count; ++i) {
		char id[0x20];
		// The value is used whether or not it was read.
		ini->ReadString("TeamTypes", ini->GetKeyName("TeamTypes", i), "", id, sizeof(id)); // 0x526CC0, 0x528A10
		// FindOrAllocate inlined (0x6F06E0 for a new one); slot 25 is
		// called on its answer unchecked.
		TeamTypeClass * const type = FindOrAllocate(id);
		if constexpr (Fixes::Enabled) {
			// FIX TeamTypeListNoneEntry: the executable calls slot 25 on
			// the null answer for "<none>" and "none" (or a failed
			// allocation) and stores into it (a fault); this passes the
			// key over.
			if (type == nullptr) {
				continue;
			}
		}
		type->LoadFromINI(ini); // slot 25
		type->IsGlobal = global; // +0xE8
	}
}

// gamemd 0x6F1AB0 TeamTypeClass::SaveToINIList(CCINIClass*, bool)
void TeamTypeClass::SaveToINIList(INIClass * ini, int global)
{
	int const count = ini->GetKeyCount("TeamTypes");
	for (int i = 0; i < count; ++i) {
		char section[0x20];
		ini->ReadString("TeamTypes", ini->GetKeyName("TeamTypes", i), "", section, sizeof(section));
		ini->Clear(section, nullptr); // 0x5257C0
	}
	ini->Clear("TeamTypes", nullptr);
	int listed = 0;
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i]->IsGlobal != global) {
			continue;
		}
		char key[0x20];
		std::sprintf(key, "%d", listed++); // 0x817F6C
		ini->WriteString("TeamTypes", key, Array.Items[i]->ID); // 0x528660
		Array.Items[i]->SaveToINI(ini); // slot 26
	}
}

// gamemd 0x6F1BB0 TeamTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL TeamTypeClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	ConstructNoInit(); // 0x410960, then the vtables
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Owner));      // +0xC4; 0x6CF240 on 0xB0C110
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Tag));        // +0xD0
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&ScriptType)); // +0xE0
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&TaskForce));  // +0xE4
	return 0;
}

// gamemd 0x6F1C80 TeamTypeClass::ComputeCRC(CRCEngine &) const
void TeamTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(Group); // +0x9C
	crc(Recruiter);          // +0xA8
	crc(Autocreate);         // +0xA9
	crc(Prebuild);           // +0xAA
	crc(Reinforce);          // +0xAB
	crc(Whiner);             // +0xAC
	crc(Aggressive);         // +0xAD
	crc(LooseRecruit);       // +0xAE
	crc(Suicide);            // +0xAF
	crc(Droppod);            // +0xB0
	crc(UseTransportOrigin); // +0xB1
	crc(Priority);           // +0xB4
	crc(Max);                // +0xB8
	crc(field_BC);           // +0xBC
	if (Owner != nullptr) {
		crc(static_cast<int>(Owner->WhatAmI())); // slot 11
	}
	if (Owner != nullptr) {
		crc(Owner->Fetch_ID()); // slot 4 of the interface at +0x04
	}
	crc(TechLevel); // +0xCC
	if (Tag != nullptr) {
		crc(Tag->Fetch_ID());
	}
	crc(Waypoint);          // +0xD4
	crc(TransportWaypoint); // +0xD8
	crc(cntInstances);      // +0xDC
	if (ScriptType != nullptr) {
		crc(ScriptType->Fetch_ID());
	}
	if (TaskForce != nullptr) {
		crc(TaskForce->Fetch_ID());
	}
}

// gamemd 0x6F1E20 TeamTypeClass::CanRecruitUnit(FootClass*, HouseClass*) (?)
bool TeamTypeClass::CanRecruitUnit(FootClass * foot, HouseClass * house) const
{
	if (foot->Team != nullptr && foot->Team->Type == this) { // +0x5D4; +0x24
		return false;
	}
	if (foot->Health <= 0 || !foot->IsAlive || foot->InLimbo) { // +0x6C, +0x90, +0x81
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.6): not a crashing or sinking unit.
		if (Library::Delta6::Recruit_Refused(foot)) {
			return false;
		}
	}
	if (foot->HasAnyLink()) { // 0x65AE30
		return false;
	}
	if (foot->Owner != house) { // +0x21C
		return false;
	}
	// The mission is asked for again before the test (slot 97).
	if (foot->GetCurrentMission() != Mission::None
		&& !MissionClass::IsRecruitableMission(foot->GetCurrentMission())) { // 0x5B36E0
		return false;
	}
	// RecruitableB (+0x422) for an Autocreate type (+0xA9), RecruitableA
	// (+0x421) for the others.
	if (!(foot->RecruitableA || Autocreate) || !(foot->RecruitableB || !Autocreate)) {
		return false;
	}
	if (foot->Team != nullptr && foot->Team->Type->Priority >= Priority) { // +0xB4
		return false;
	}
	if (foot->WhatAmI() == AbstractType::Aircraft && foot->GetWeapon(0)->WeaponType != nullptr // slots 11, 254
		&& foot->Ammo == 0) { // +0x2FC
		return false;
	}
	return true;
}

// gamemd 0x6F1FA0 TeamTypeClass::ProcessTaskForce()
void TeamTypeClass::ProcessTaskForce()
{
	field_F0 = true;  // +0xF0
	field_F1 = false; // +0xF1
	field_EC = 9;     // +0xEC
	for (int i = 0; i < TaskForce->CountEntries; ++i) { // +0xE4, unchecked
		TechnoTypeClass const * const type = TaskForce->Entries[i].Type; // unchecked
		if (type->Naval) { // +0xCCE
			if (type->Passengers == 0) { // +0x5E0
				field_F0 = false;
			} else {
				field_F1 = true;
			}
		}
		field_EC = static_cast<int>(MapClass::SharedMovementZone(static_cast<MovementZone>(type->MovementZone), // +0x5B4
			static_cast<MovementZone>(field_EC))); // 0x5889F0
	}
	if (IsBaseDefense) { // +0xF6
		field_F0 = false;
	}
}

// gamemd 0x6F2040 TeamTypeClass::ProcessAllTaskforces()
void TeamTypeClass::ProcessAllTaskforces()
{
	for (int i = 0; i < Array.Count; ++i) {
		Array.Items[i]->ProcessTaskForce();
	}
}

// gamemd 0x6F08F0 TeamTypeClass::~TeamTypeClass()
// gamemd 0x6F20D0 TeamTypeClass::~TeamTypeClass() (deleting)
TeamTypeClass::~TeamTypeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// DynamicVectorClass::RemoveItem inlined twice, each after the search
	// (slot 4).
	TeamTypeClass * const self = this;
	int index = Array.FindItemIndex(self); // 0xA8ECA0
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	AbstractClass * const object = this;
	DynamicVectorClass<AbstractClass *> & types = PointerExpiredNotification::NotifyInvalidType.Array; // 0xB0F670
	index = types.FindItemIndex(object);
	if (index != -1 && index < types.Count) {
		types.RemoveItem(index);
	}
	// AbstractTypeClass's destructor (0x4109C0) follows.
}

void TeamTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractTypeClass::Pack_Image(image);
	Put32(image, 0x98, static_cast<unsigned>(ArrayIndex));
	Put32(image, 0x9C, static_cast<unsigned>(Group));
	Put32(image, 0xA0, static_cast<unsigned>(VeteranLevel));
	bool const flags[16] = {Loadable, Full, Annoyance, GuardSlower, Recruiter, Autocreate, Prebuild, Reinforce,
		Whiner, Aggressive, LooseRecruit, Suicide, Droppod, UseTransportOrigin, DropshipLoadout, OnTransOnly};
	for (int i = 0; i < 16; ++i) {
		image[0xA4 + i] = flags[i] ? 1 : 0;
	}
	Put32(image, 0xB4, static_cast<unsigned>(Priority));
	Put32(image, 0xB8, static_cast<unsigned>(Max));
	Put32(image, 0xBC, static_cast<unsigned>(field_BC));
	Put32(image, 0xC0, static_cast<unsigned>(MindControlDecision));
	Put32(image, 0xC4, IdOf(Owner));
	Put32(image, 0xC8, static_cast<unsigned>(idxHouse));
	Put32(image, 0xCC, static_cast<unsigned>(TechLevel));
	Put32(image, 0xD0, IdOf(Tag));
	Put32(image, 0xD4, static_cast<unsigned>(Waypoint));
	Put32(image, 0xD8, static_cast<unsigned>(TransportWaypoint));
	Put32(image, 0xDC, static_cast<unsigned>(cntInstances));
	Put32(image, 0xE0, IdOf(ScriptType));
	Put32(image, 0xE4, IdOf(TaskForce));
	Put32(image, 0xE8, static_cast<unsigned>(IsGlobal));
	Put32(image, 0xEC, static_cast<unsigned>(field_EC));
	bool const tail[8] = {field_F0, field_F1, AvoidThreats, IonImmune, TransportsReturnOnUnload,
		AreTeamMembersRecruitable, IsBaseDefense, OnlyTargetHouseEnemy};
	for (int i = 0; i < 8; ++i) {
		image[0xF0 + i] = tail[i] ? 1 : 0;
	}
}

void TeamTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractTypeClass::Unpack_Image(image);
	ArrayIndex = static_cast<int>(Get32(image, 0x98));
	Group = static_cast<int>(Get32(image, 0x9C));
	VeteranLevel = static_cast<int>(Get32(image, 0xA0));
	bool * const flags[16] = {&Loadable, &Full, &Annoyance, &GuardSlower, &Recruiter, &Autocreate, &Prebuild,
		&Reinforce, &Whiner, &Aggressive, &LooseRecruit, &Suicide, &Droppod, &UseTransportOrigin, &DropshipLoadout,
		&OnTransOnly};
	for (int i = 0; i < 16; ++i) {
		*flags[i] = image[0xA4 + i] != 0;
	}
	Priority = static_cast<int>(Get32(image, 0xB4));
	Max = static_cast<int>(Get32(image, 0xB8));
	field_BC = static_cast<int>(Get32(image, 0xBC));
	MindControlDecision = static_cast<int>(Get32(image, 0xC0));
	Owner = FromId<HouseClass>(Get32(image, 0xC4));
	idxHouse = static_cast<int>(Get32(image, 0xC8));
	TechLevel = static_cast<int>(Get32(image, 0xCC));
	Tag = FromId<TagTypeClass>(Get32(image, 0xD0));
	Waypoint = static_cast<int>(Get32(image, 0xD4));
	TransportWaypoint = static_cast<int>(Get32(image, 0xD8));
	cntInstances = static_cast<int>(Get32(image, 0xDC));
	ScriptType = FromId<ScriptTypeClass>(Get32(image, 0xE0));
	TaskForce = FromId<TaskForceClass>(Get32(image, 0xE4));
	IsGlobal = static_cast<int>(Get32(image, 0xE8));
	field_EC = static_cast<int>(Get32(image, 0xEC));
	bool * const tail[8] = {&field_F0, &field_F1, &AvoidThreats, &IonImmune, &TransportsReturnOnUnload,
		&AreTeamMembersRecruitable, &IsBaseDefense, &OnlyTargetHouseEnemy};
	for (int i = 0; i < 8; ++i) {
		*tail[i] = image[0xF0 + i] != 0;
	}
}

#include "aitrigger/aitriggertypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/discretedistributionclass.h"
#include "runtime/fpu.h"

// gamemd 0x6F0AB0 TeamTypeClass::SuggestedTeams(HouseClass *, bool) (?)
void TeamTypeClass::SuggestedTeams(DynamicVectorClass<TeamTypeClass *> * result, HouseClass * house, bool unused)
{
	static_cast<void>(unused); // ret 4: the word is never read
	DynamicVectorClass<TeamTypeClass *> teams; // TypeList<TeamTypeClass const *> (vtable 0x7EA9C4)
	HouseClass * const enemy = house->EnemyHouseIndex != -1 // +0x5600
		? HouseClass::ArrayItems[house->EnemyHouseIndex] // 0xA8022C
		: nullptr;

	if (ScenarioClass::Instance->Random.RandomRanged(1, 100) <= house->RatioAITriggerTeam // 0x65C7E0; +0x565C
		&& house->AITriggersActive) { // +0x1F2
		int total = 0;
		int defense = 0;
		for (int i = 0; i < TeamClass::Array.Count; ++i) {
			TeamClass * const team = TeamClass::Array.Items[i];
			if (team->Owner == house) { // +0x2C
				++total;
				if (team->Type->IsBaseDefense) { // +0x24, +0xF6
					++defense;
				}
			}
		}

		// Told to the triggers' conditions: the base has defense enough.
		bool enoughDefense = false;
		int const difficulty = house->AIDifficulty; // +0x184
		if (total >= RulesClass::Instance->TotalAITeamCap.Items[difficulty] && defense >= total / 2) { // +0x13C8
			// At the cap with half of the teams on base defense: the
			// oldest base-defense team goes (the walk takes the first of
			// equal creation frames below 0x7FFFFFFF).
			TeamClass * oldest = nullptr;
			int oldestFrame = 0x7FFFFFFF;
			for (int i = 0; i < TeamClass::Array.Count; ++i) {
				TeamClass * const team = TeamClass::Array.Items[i];
				if (team->Owner == house && team->Type->IsBaseDefense && team->CreationFrame < oldestFrame) { // +0x50
					oldest = team;
					oldestFrame = team->CreationFrame;
				}
			}
			if (oldest != nullptr) {
				--total;
				enoughDefense = true;
				delete oldest; // slot 8 with 1
			}
		} else if (defense > RulesClass::Instance->MaximumAIDefensiveTeams.Items[difficulty]) { // +0x13AC
			enoughDefense = true;
		}

		if (total < RulesClass::Instance->TotalAITeamCap.Items[difficulty]) {
			// DiscreteDistributionClass<AITriggerTypeClass> (vtable 0x7F4860):
			// its items, then the total weight (+0x18).
			DynamicVectorClass<AITriggerTypeDistributionObject> triggers;
			unsigned int totalWeight = 0;
			triggers.Clear(); // slot 3, 0x6F21B0
			bool urgent = false; // a weight of 5000 seen
			for (int i = 0; i < AITriggerTypeClass::Array.Count; ++i) {
				AITriggerTypeClass * const trigger = AITriggerTypeClass::Array.Items[i];
				if (trigger == nullptr || !trigger->ConditionMet(house, enemy, enoughDefense)) { // 0x41E720
					continue;
				}
				int const weight = FPU::Ftol(trigger->Weight_Current); // +0xB8; 0x7C5F00
				if (weight == 5000) {
					if (!urgent) {
						// The first: those picked so far are dropped.
						urgent = true;
						totalWeight = 0;
						triggers.Clear();
					}
				} else if (urgent) {
					continue;
				}
				AITriggerTypeDistributionObject item;
				item.Value = trigger;
				item.Weight = static_cast<unsigned int>(weight);
				triggers.AddItem(item); // 0x6F25E0
				totalWeight += static_cast<unsigned int>(weight);
			}

			if (totalWeight >= 1 && triggers.Count != 0) {
				// The running sums compare unsigned (a negative weight
				// counts as a huge one).
				unsigned int const pick = static_cast<unsigned int>(
					ScenarioClass::Instance->Random.RandomRanged(1, static_cast<int>(totalWeight)));
				unsigned int sum = 0;
				for (int i = 0; i < triggers.Count; ++i) {
					sum += triggers.Items[i].Weight;
					if (sum >= pick) {
						AITriggerTypeClass * const chosen = triggers.Items[i].Value;
						if (chosen != nullptr) {
							if (chosen->Team1 != nullptr) { // +0xDC
								teams.AddItem(chosen->Team1);
							}
							if (chosen->Team2 != nullptr) { // +0xE0
								teams.AddItem(chosen->Team2);
							}
						}
						break;
					}
				}
			}
		}
	}

	// None at all while the house has a team of a listed type that is
	// reforming or standing.
	for (int i = 0; i < TeamClass::Array.Count; ++i) {
		TeamClass * const team = TeamClass::Array.Items[i];
		if (team->Owner != house || (!team->IsReforming && team->IsMoving)) { // +0x7B, +0x7F
			continue;
		}
		for (int j = 0; j < teams.Count; ++j) {
			if (team->Type == teams.Items[j]) {
				teams.Clear(); // Count 0, the storage freed
				*result = teams;
				return;
			}
		}
	}

	for (int i = 0; i < teams.Count; ++i) {
		teams.Items[i]->Autocreate = true; // +0xA9
	}
	// The executable copies the list's whole capacity, past Count too;
	// those words are never read.
	*result = teams;
}
