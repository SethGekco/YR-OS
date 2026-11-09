#pragma once

#include "abstract/abstractclass.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"

class CellClass;
class FootClass;
class HouseClass;
class ScriptClass;
class TagClass;
class TeamTypeClass;
class TechnoTypeClass;

// A live team of units following a script (YRpp TeamClass.h): an
// AbstractClass (0x24 bytes) followed by its type, script, focus, the
// member list (threaded through FootClass::NextTeamMember) and the
// bookkeeping flags, 0xA0 bytes in all; names and offsets from YRpp. The
// constructor (0x6E8A90) and destructor are not converted yet; the default
// constructor here is the loading path. The vtable (0x7F4730) has
// AbstractClass's 24 slots.
class TeamClass : public AbstractClass
{
public:
	// gamemd 0x6F0440 TeamClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Team; }

	// Items and Count of the DynamicVectorClass<TeamClass*> TeamClass::Array
	// at 0x8B40E8 (MERGE when the vector exists).
	static TeamClass ** ArrayItems;  // 0x8B40EC
	static int ArrayCount;           // 0x8B40F8

	// Takes `member` out of the team: its unknown_bool_6B8 is set; nothing
	// more for a foot of another team (true all the same). The team's tag
	// is taken off a computer house's member; the task force entry of the
	// member's type (`typeIndex`, found when -1) loses one of its count;
	// the member is unlinked (its team, next member, suspended mission,
	// last destination and last target cleared) and its threat value taken
	// off the team's; unless a scenario is being set up, or the member is
	// dead, crashing, in limbo or `unknown` is set, it enters idle mode;
	// when no remaining member is initiated the first one becomes so and
	// the spawn cell is forgotten; NeedsToDisappear and JustDisappeared
	// are set (YRpp's names for those two bytes). Always true.
	bool LiberateMember(FootClass * member, int typeIndex, bool unknown);

	// Points the team at `target`: members whose target or destination was
	// the queued focus are sent to Guard and lose that target or
	// destination; Focus follows when it was the queued focus or unset;
	// the queued focus becomes `target`. A target cell outside the usable
	// map area (level check on) marks the team as leaving the map and
	// drops every member's destination; one inside clears the flag.
	void AssignMissionTarget(AbstractClass * target);

	// Appends to `result` every type the task force asks for, as many
	// times as it asks, then takes one entry off for each member's type
	// that is found in it: what is still missing.
	void GetTaskForceMissingMemberTypes(DynamicVectorClass<TechnoTypeClass *> & result) const;

	TeamTypeClass * Type = nullptr;          // +0x24
	ScriptClass * CurrentScript = nullptr;   // +0x28
	HouseClass * Owner = nullptr;            // +0x2C
	HouseClass * Target = nullptr;           // +0x30  YRpp's name: the house the team is after
	CellClass * SpawnCell = nullptr;         // +0x34
	FootClass * ClosestMember = nullptr;     // +0x38
	AbstractClass * QueuedFocus = nullptr;   // +0x3C
	AbstractClass * Focus = nullptr;         // +0x40
	int unknown_44 = 0;                      // +0x44  YRpp's name
	int TotalObjects = 0;                    // +0x48
	int TotalThreatValue = 0;                // +0x4C
	int CreationFrame = 0;                   // +0x50
	FootClass * FirstUnit = nullptr;         // +0x54  head of the member list
	CDTimerClass GuardAreaTimer;             // +0x58
	CDTimerClass SuspendTimer;               // +0x64
	TagClass * Tag = nullptr;                // +0x70
	bool IsTransient = false;                // +0x74
	bool NeedsReGrouping = false;            // +0x75
	bool GuardSlowerIsNotUnderStrength = false; // +0x76
	bool IsForcedActive = false;             // +0x77
	bool IsHasBeen = false;                  // +0x78
	bool IsFullStrength = false;             // +0x79
	bool IsUnderStrength = false;            // +0x7A
	bool IsReforming = false;                // +0x7B
	bool IsLagging = false;                  // +0x7C
	bool NeedsToDisappear = false;           // +0x7D
	bool JustDisappeared = false;            // +0x7E
	bool IsMoving = false;                   // +0x7F
	bool StepCompleted = false;              // +0x80  the script may go on to its next step
	bool TargetNotAssigned = false;          // +0x81
	bool IsLeavingMap = false;               // +0x82
	bool IsSuspended = false;                // +0x83
	bool AchievedGreatSuccess = false;       // +0x84
	int CountObjects[6] = {};                // +0x88  members per task force entry
};
