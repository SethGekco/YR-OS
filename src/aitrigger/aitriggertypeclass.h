#pragma once

#include "abstracttype/abstracttypeclass.h"

class HouseClass;
class INIClass;
struct IStream;
class TeamTypeClass;
class TechnoTypeClass;

// An AI trigger ([AITriggerTypes] of the AI INI or a map): an
// AbstractTypeClass followed by the condition, the teams and the weight it
// is picked with. Names from YRpp's AITriggerTypeClass.h; only the fields
// the converted functions touch are declared (MERGE: LoadFromINI, the
// condition parser). The default constructor is the loading path (see
// AbstractTypeClass()).
class AITriggerTypeClass : public AbstractTypeClass
{
public:
	// Every AI trigger type: the DynamicVectorClass<AITriggerTypeClass*> at
	// 0xA8B200. The constructor appends to it.
	static DynamicVectorClass<AITriggerTypeClass *> Array;

	// A trigger named `id` with no condition (-1), no house (-1), weights of
	// 1.0, enabled for every difficulty but not itself enabled; appended to
	// Array.
	explicit AITriggerTypeClass(char const * id);
	AITriggerTypeClass() = default;

	// gamemd 0x41FFD0 AITriggerTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::AITriggerType; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x110).
	// gamemd 0x41FFE0 AITriggerTypeClass::Size() const
	int Size() const override { return 0x110; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14): AbstractClass's part (Internal_Load); then
	// AbstractTypeClass's no-init constructor runs in place (0x410960, a
	// seam: it resolves the UI name again) and ConditionObject, Team1 and
	// Team2 go to the swizzle manager.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); any answer
	// that is not a failure becomes 0 (S_OK).
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 8 (+0x20): the trigger leaves Array (no announcement: the
	// executable's destructor tells no one), then AbstractTypeClass's part.
	~AITriggerTypeClass() override;

	// Slot 13 (+0x34): AbstractTypeClass's part, then the condition, the
	// global flag, the house kind and index, the tech level; the first
	// comparator (operand, operator) only for conditions 0, 1, 4 and 7;
	// the three weights; the skirmish and difficulty flags, the side and
	// the base-defense flag.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 25 (+0x64): the trigger's line in [AITriggerTypes]: name, team
	// 1, owner house, (a tech level the line's is not used for), condition,
	// condition object, the comparators in hex, the three weights,
	// skirmish, (one unused field), side, base defense, team 2 and the
	// three difficulties. False without the line or when one of the first
	// seven fields is missing. The tech level is the highest of the two
	// teams' task forces.
	bool LoadFromINI(INIClass * ini) override;

	// Slot 26 (+0x68): writes the line back in the same order (the unused
	// field as 0, the tech level as stored). Always true (the executable's
	// slot leaves AL as the INI writer's answer; nothing reads it).
	bool SaveToINI(INIClass * ini) override;

	// Not game functions: the saved-game image of the fields (see
	// AbstractClass::Pack_Image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// The trigger named `id` (case does not matter), a new one when none
	// is; null for "<none>" and "none". A __fastcall with the name in ECX.
	static AITriggerTypeClass * FindOrAllocate(char const * id);

	// Whether the trigger may fire for `owner` against `enemy`: it needs a
	// team 1; base-defense teams only when `enoughBaseDefense` is false
	// (and, with [General] UseMinDefenseRule, while the owner has fewer
	// base-defense teams than MinimumAIDefensiveTeams for its difficulty,
	// even without an enemy); a global trigger not when the scenario
	// ignores global AI triggers; enabled, for the difficulty in play, the
	// house and side, the owner's tech level; then the condition itself
	// (without an enemy only conditions -1 and 1, the latter as
	// OwnerHouseOwns with no enemy); then both teams must be able to reach
	// the enemy (TeamTypeCanReach), be fillable by the owner (a seam), and
	// stay below their Max of live teams.
	bool ConditionMet(HouseClass * owner, HouseClass * enemy, bool enoughBaseDefense) const;

	// Condition 7: how many of ConditionObject the first house of the side
	// named "Civilian" has, compared like the other counts. No such house:
	// no.
	bool CivilianHouseOwns(HouseClass * owner, HouseClass * enemy) const;

	// (?) Whether a team of `type` can travel from the owner's base to the
	// enemy's: yes when TeamTypeClass::field_F0 is clear (a base-defense
	// type, or a task force with a naval type that carries no passengers;
	// see ProcessTaskForce) or there is no enemy. Otherwise the two base
	// centers must lie in the same zone of the task force's movement zone
	// (field_EC); for a task force with a naval transport (field_F1) they
	// must instead lie in different zones of it that are one zone of
	// movement zone 5. Named by behavior; a member function that does not
	// read the trigger.
	bool TeamTypeCanReach(TeamTypeClass * type, HouseClass * owner, HouseClass * enemy) const;

	// Writes the triggers to the INI: the [AITriggerTypes] section is
	// emptied (and, quirk, every section named like one of its values),
	// then each trigger whose IsGlobal matches `global` saves itself. For
	// the local list [AITriggerTypesEnable] is rewritten as well, with
	// every trigger's IsEnabled.
	static void SaveToINIList(INIClass * ini, bool global);

	// A team of this trigger finished its script: the weight rises by
	// [General] AITriggerSuccessWeightDelta plus a bonus for a record above
	// even (never below zero), clamped to [Weight_Minimum, Weight_Maximum];
	// both counters advance.
	void RegisterSuccess();

	// A team of this trigger failed: the weight changes by
	// AITriggerFailureWeightDelta plus a penalty for a record below even,
	// scaled by AITriggerTrackRecordCoefficient (never above zero), clamped
	// the same way; only TimesCompleted advances.
	void RegisterFailure();

	// Reads the triggers the INI lists under [AITriggerTypes]: each key's
	// name is a trigger's ID; "<none>" and "none" name no trigger; one not
	// in Array yet is made; each loads itself (slot 25) and takes `global`
	// as its IsGlobal, and a global one is enabled. For a local list (a
	// map's) the [AITriggerTypesEnable] section then switches the listed
	// triggers on or off; outside a campaign every listed one goes on.
	static void LoadFromINIList(INIClass * ini, int global);

	// Two of the condition tests (YRpp AITriggerCondition 0 and 1): how
	// many of ConditionObject the enemy house (the second argument), or
	// the owning house (the first), has on the map, compared with the
	// first comparator's operand by its operator (0 <, 1 <=, 2 ==, 3 >=,
	// 4 >, 5 !=; anything else: no). No house: no. No object, or one that
	// is not an aircraft, building, infantry or vehicle type: a count of 0.
	bool EnemyHouseOwns(HouseClass * owner, HouseClass * enemy) const;
	bool OwnerHouseOwns(HouseClass * owner, HouseClass * enemy) const;

	// The enemy house's money (IHouse::Available_Money) compared with the
	// first comparator the same way. No enemy: no.
	bool HouseCredits(HouseClass * owner, HouseClass * enemy) const;

	// (?) Condition kinds 2 and 3 out of line (ConditionMet has them in
	// line): the enemy house's power surplus (IHouse Power_Output less
	// Power_Drain) below 100.0, or below 0.0. No enemy: no. No caller in the
	// executable (0x41F030, 0x41F080).
	bool EnemyYellowPower(HouseClass * owner, HouseClass * enemy) const;
	bool EnemyRedPower(HouseClass * owner, HouseClass * enemy) const;

	// (?) Store ConditionObject, Team1 and Team2. No caller in the executable.
	void SetConditionObject(TechnoTypeClass * object);
	void SetTeam1(TeamTypeClass * team);
	void SetTeam2(TeamTypeClass * team);

	// Whether the owning house's iron curtain (the first of its
	// superweapons whose type's kind is 1) or chronosphere (kind 3) is
	// nearly ready: the weapon is present and the part of its recharge
	// time still to run is at most 1 - [General] AIMinorSuperReadyPercent.
	// No house, no such weapon, or one not present: no. The search reads
	// each weapon and its type unchecked. The trigger itself is not read.
	bool IronCurtainCharged(HouseClass * owner, HouseClass * enemy) const;
	bool ChronoSphereCharged(HouseClass * owner, HouseClass * enemy) const;

	int ConditionType = -1;       // +0x98  YRpp: AITriggerCondition
	int IsGlobal = 0;             // +0x9C  belongs to the global AI INI list, not a map's
	int OwnerHouseType = 0;       // +0xA0  YRpp: AITriggerHouseType
	bool IsEnabled = false;       // +0xA4
	int HouseIndex = -1;          // +0xA8
	int SideIndex = 0;            // +0xAC
	int TechLevel = 0;            // +0xB0
	double Weight_Current = 0.0;  // +0xB8
	double Weight_Minimum = 0.0;  // +0xC0
	double Weight_Maximum = 0.0;  // +0xC8
	bool IsForSkirmish = false;   // +0xD0
	bool IsForBaseDefense = false; // +0xD1
	bool Enabled_Easy = false;    // +0xD2
	bool Enabled_Normal = false;  // +0xD3
	bool Enabled_Hard = false;    // +0xD4
	TechnoTypeClass * ConditionObject = nullptr; // +0xD8
	TeamTypeClass * Team1 = nullptr;             // +0xDC
	TeamTypeClass * Team2 = nullptr;             // +0xE0
	int Conditions[8] = {};       // +0xE4  YRpp: AITriggerConditionComparator[4] (operand, comparator)
	// YRpp's names. By what the two functions do, TimesExecuted counts the
	// successes and TimesCompleted every registration, success or failure.
	int TimesExecuted = 0;        // +0x104
	int TimesCompleted = 0;       // +0x108
};
