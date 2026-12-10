#pragma once

#include "abstracttype/abstracttypeclass.h"
#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

struct IStream;

class FootClass;
class INIClass;

class HouseClass;
class ScriptTypeClass;
class TagClass;
class TagTypeClass;
class TaskForceClass;
class TeamClass;

// A team definition ([TeamTypes] of a map or the AI INI): an
// AbstractTypeClass followed by the team keys. Names from YRpp's
// TeamTypeClass.h. The default constructor is the loading path (see
// AbstractTypeClass()).
class TeamTypeClass : public AbstractTypeClass
{
public:
	// Slot 5 (+0x14): AbstractClass's part (Internal_Load); then
	// AbstractTypeClass's no-init constructor runs in place (0x410960, a
	// seam) and the owner, the tag, the script and the task force go to
	// the swizzle manager.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); any answer
	// that is not a failure becomes 0 (S_OK). (AbstractTypeClass packs no
	// fields of its own yet: MERGE.)
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 8 (+0x20): announced as expired, out of Array and
	// NotifyInvalidType, then AbstractTypeClass's part.
	~TeamTypeClass() override;

	// Slot 13 (+0x34): AbstractTypeClass's part, the group, ten of the
	// flags (Recruiter to UseTransportOrigin), priority, maximum,
	// field_BC, the owner's kind and id, the tech level, the tag's id, the
	// two waypoints, the instance count and the ids of the script and the
	// task force (each id only when there is one).
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 25 (+0x64): AbstractTypeClass's keys, then the team keys of the
	// type's section (House= read through INIClass::ReadHouseType, a seam:
	// a multiplayer slot goes to idxHouse, a country to Owner); every key
	// defaults to the current value. Without a script or a task force the
	// first of their arrays is taken; false when that array is empty, or
	// without the section.
	bool LoadFromINI(INIClass * ini) override;

	// Slot 26 (+0x68): AbstractTypeClass's keys, then the team keys (Tag,
	// Script and TaskForce only when set). Always true once the base wrote.
	bool SaveToINI(INIClass * ini) override;

	// Not game functions: the saved-game image of the fields (see
	// AbstractClass::Pack_Image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// [TeamTypes]: every value is the ID of a type (found or made), which
	// reads itself (slot 25) and takes `global` as IsGlobal. A __fastcall
	// with the INI in ECX and `global` in EDX.
	static void LoadFromINIList(INIClass * ini, int global);

	// The sections the list names are removed and the list emptied; then
	// every type whose IsGlobal is `global` is listed again ("0", "1",
	// ...) and writes itself (slot 26).
	static void SaveToINIList(INIClass * ini, int global);

	// Whether `foot` may be recruited into a team of this type for
	// `house`: not already in a team of this type, alive with health
	// left, on the map, without a radio contact, owned by `house`, on a
	// mission that allows recruitment (or none), recruitable for this
	// type (RecruitableB for an Autocreate type, RecruitableA for the
	// others) and, when in a team, that team's type of lower priority; an
	// aircraft whose first weapon is out of ammo is not.
	bool CanRecruitUnit(FootClass * foot, HouseClass * house) const;

	// Works out field_F0, field_F1 and field_EC from the task force: F0
	// (cleared by a naval type without passenger room, and for a base
	// defense type), F1 (set by a naval type with passenger room) and the
	// movement zone all its types share (MapClass::SharedMovementZone,
	// from 9). The task force is read unchecked.
	void ProcessTaskForce();

	// ProcessTaskForce for every type.
	static void ProcessAllTaskforces();

	// (?) The value of the hex digits `text` starts with (isxdigit,
	// isdigit, toupper of the C runtime); not null-checked. A __fastcall
	// with the text in ECX nothing calls. Named by behavior.
	static int HexIDValue(char const * text);

	// Slot 10 (+0x28): `object` has died. A dead tag type, owner, task
	// force or script type is forgotten; the script type that is left is
	// told as well (with the same `removed`).
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x6F20B0 TeamTypeClass::Size() const
	int Size() const override { return 0xF8; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// gamemd 0x6F20A0 TeamTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::TeamType; }

	// Slot 16 (+0x40).
	// gamemd 0x6F20C0 TeamTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Every team type: the DynamicVectorClass<TeamTypeClass*> at 0xA8ECA0.
	static DynamicVectorClass<TeamTypeClass *> Array;

	// A type named `id` with the defaults the INI reader starts from (group
	// -1, veteran level 1, priority 7, no maximum, no owner, waypoints -1,
	// field_EC 9, field_F0 and AreTeamMembersRecruitable on), appended to
	// Array (its ArrayIndex found by searching it) and NotifyInvalidType.
	explicit TeamTypeClass(char const * id);

	// (?) The first type whose ID or Name equals `name` ignoring case, or
	// null (also for a null name). A __fastcall with the name in ECX. Named
	// by behavior.
	static TeamTypeClass * FindByNameOrID(char const * name);

	// (?) The type with the ID `name` (case does not matter), a new one
	// when no type has that ID; null for "<none>" and "none". A __fastcall
	// with the name in ECX; the map's trigger actions are read with it.
	// Named by behavior.
	static TeamTypeClass * FindOrAllocate(char const * name);

	// The loading path (see AbstractTypeClass()).
	TeamTypeClass() = default;

	// The group, or the task force's when it is -1 and there is a task force.
	int GetGroup() const;

	// Deletes every live team of this type (each takes itself out of
	// TeamClass::Array, so the walk stays on the index). A transient team
	// deletes this type with it; the walk goes on comparing the address.
	void DestroyAllInstances();

	// The waypoint's cell from the scenario, or UndefinedTeamWaypointCell for
	// waypoint -1.
	void GetWaypoint(CellStruct * dest) const;
	void GetTransportWaypoint(CellStruct * dest) const;

	// The house the type's teams are made for: Owner, else the house
	// playing multiplayer slot idxHouse (HouseClass::FindByPlayerAt) when
	// idxHouse is a slot number, else none.
	HouseClass * GetHouse() const;

	// A new team of this type for `owner`; without one, for the type's
	// Owner; without that, for the house of multiplayer slot idxHouse
	// (null when that is no multiplayer slot or no house holds it). Outside
	// scenario set-up a type with a Max of 0 or more makes no team beyond
	// it: in the campaign by cntInstances, otherwise by the owner's count
	// of teams of this type. Null when refused.
	TeamClass * CreateTeam(HouseClass * owner);

	// Every member of every live team of this type flashes for `duration`
	// frames.
	void FlashAllInstances(int duration);

	// The first live team of this type in TeamClass::Array, or null.
	TeamClass * FindFirstInstance() const;

	// The AI's next team types for `house` (HouseClass::Update when the
	// house's TeamDelayTimer has run out, and 0x4FA210): `result` is
	// replaced by the list (assigned, so its Count and CapacityIncrement are
	// the list's). Only when Random(1, 100) is within the house's
	// RatioAITriggerTeam and its AI triggers are active: the house's teams
	// and its base-defense teams are counted; at the TotalAITeamCap for its
	// difficulty with at least half of them base defense, its oldest
	// base-defense team (lowest CreationFrame) is deleted and the triggers
	// are told there is enough base defense, which they are also told
	// below the cap with more base-defense teams than
	// MaximumAIDefensiveTeams. Below the cap, one of the AI triggers whose
	// condition is met (against the house's enemy) is picked by its
	// truncated current weight (a weight of exactly 5000 keeps only those
	// of 5000) and its Team1 and Team2 are listed. The list is empty when
	// the house has a team of one of them that is reforming or not moving;
	// otherwise the listed types are marked Autocreate. A __fastcall with
	// the result in ECX, the house in EDX and `unused` on the stack, which
	// the function never reads.
	static void SuggestedTeams(DynamicVectorClass<TeamTypeClass *> * result, HouseClass * house, bool unused);

	int ArrayIndex = -1;                  // +0x98
	int Group = 0;                        // +0x9C
	int VeteranLevel = 0;                 // +0xA0
	bool Loadable = false;                // +0xA4
	bool Full = false;                    // +0xA5
	bool Annoyance = false;               // +0xA6
	bool GuardSlower = false;             // +0xA7
	bool Recruiter = false;               // +0xA8
	bool Autocreate = false;              // +0xA9
	bool Prebuild = false;                // +0xAA
	bool Reinforce = false;               // +0xAB
	bool Whiner = false;                  // +0xAC
	bool Aggressive = false;              // +0xAD
	bool LooseRecruit = false;            // +0xAE
	bool Suicide = false;                 // +0xAF
	bool Droppod = false;                 // +0xB0
	bool UseTransportOrigin = false;      // +0xB1
	bool DropshipLoadout = false;         // +0xB2
	bool OnTransOnly = false;             // +0xB3
	int Priority = 0;                     // +0xB4
	int Max = 0;                          // +0xB8
	int field_BC = 0;                     // +0xBC  YRpp's name
	int MindControlDecision = 0;          // +0xC0
	HouseClass * Owner = nullptr;         // +0xC4
	int idxHouse = 0;                     // +0xC8  the house index in multiplayer (YRpp's name)
	int TechLevel = 0;                    // +0xCC
	// YRpp types this TagClass*; the TeamClass constructor (0x6E8A90) hands
	// it to the TagClass constructor, which takes a tag type.
	TagTypeClass * Tag = nullptr;         // +0xD0
	int Waypoint = 0;                     // +0xD4
	int TransportWaypoint = 0;            // +0xD8
	int cntInstances = 0;                 // +0xDC  YRpp's name
	ScriptTypeClass * ScriptType = nullptr; // +0xE0
	TaskForceClass * TaskForce = nullptr; // +0xE4
	int IsGlobal = 0;                     // +0xE8  an int in the executable
	int field_EC = 0;                     // +0xEC  YRpp's name
	bool field_F0 = false;                // +0xF0  YRpp's name
	bool field_F1 = false;                // +0xF1  YRpp's name
	bool AvoidThreats = false;            // +0xF2
	bool IonImmune = false;               // +0xF3
	bool TransportsReturnOnUnload = false; // +0xF4
	bool AreTeamMembersRecruitable = false; // +0xF5
	bool IsBaseDefense = false;           // +0xF6
	bool OnlyTargetHouseEnemy = false;    // +0xF7
};

// (?) The cell handed out for waypoint -1: a zero-initialized global at
// 0xB0E9C8 that nothing in the pseudocode writes, so it stays (0, 0). Named by
// behavior, like UndefinedWaypointCell in scenario/scenarioclass.h.
extern CellStruct UndefinedTeamWaypointCell;
