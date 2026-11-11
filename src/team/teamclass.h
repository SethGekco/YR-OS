#pragma once

#include "abstract/abstractclass.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"

struct IStream;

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
// vtable (0x7F4730) has AbstractClass's 24 slots.
class ObjectClass;

class TeamClass : public AbstractClass
{
public:
	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); any answer
	// that is not a failure becomes 0 (S_OK). (No class of the chain
	// packs fields of its own yet: MERGE.)
	long Save(IStream * stream, int clearDirty) override;

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x6F0430 TeamClass::Size() const
	int Size() const override { return 0xA0; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// Slot 10 (+0x28): `object` has died. Whichever of the tag, the owner,
	// the script, the focus, the queued focus, the spawn cell, the type,
	// the closest member, the +0x44 word and the target house is `object`
	// is forgotten. A dead first member is skipped over, but only when it
	// is `removed` from the game.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 13 (+0x34): the base's words, then the ids of the type, the
	// owner and the closest member, the two totals, the first member's
	// id, what is left on the two timers, the tag's id, twelve of the
	// flags (+0x77..+0x80, +0x82, +0x83) and the six member counts as raw
	// bytes.
	void ComputeCRC(CRCEngine & crc) const override;

	// gamemd 0x6F0440 TeamClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Team; }

	// Every live team: the DynamicVectorClass<TeamClass*> at 0x8B40E8, and
	// its Items and Count words under the names the older conversions use.
	static DynamicVectorClass<TeamClass *> Array;  // 0x8B40E8
	static TeamClass **& ArrayItems;               // 0x8B40EC
	static int & ArrayCount;                       // 0x8B40F8

	// A team of `type` for `owner` (the third word is kept in unknown_44):
	// no members, created on the current frame, both timers started on it
	// with nothing left, under strength, NeedsToDisappear and StepCompleted
	// set; appended to Array and to the type, tag, object and neuron
	// expiry lists. With a type: a base defense type counts on its owner;
	// the spawn cell is the type's waypoint cell unless that is the zero
	// cell; the type counts one more instance; a tagged type gets a new
	// tag, and the team a new script of the type's script type.
	TeamClass(TeamTypeClass * type, HouseClass * owner, int unknown);

	// The loading path and the tests.
	TeamClass() = default;

	// Slot 8 (+0x20). Every AI trigger type whose first team type is this
	// team's records a success (AchievedGreatSuccess) or a failure; a base
	// defense team counts off its owner. In a running game, with a type,
	// every member is liberated, the type counts one instance less and the
	// tag is destroyed when nothing else is attached to it. The death is
	// announced, the team leaves the neuron, object, type and tag expiry
	// lists and Array, and a transient team deletes its type.
	~TeamClass() override;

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

	// YRpp ScanLimit: the team gives its mission target up
	// (AssignMissionTarget with null) and every member drops its target
	// (slot 242) and is flagged IsScanLimited.
	void ScanLimit();

	// Appends to `result` every type the task force asks for, as many
	// times as it asks, then takes one entry off for each member's type
	// that is found in it: what is still missing.
	void GetTaskForceMissingMemberTypes(DynamicVectorClass<TechnoTypeClass *> & result) const;

	// (?) Whether `object` can be used by a team: not null, alive, with
	// health left, and on the map unless a scenario is being set up. A
	// member function called on a possibly null object in the executable;
	// a static here. Named by behavior.
	static bool IsUsable(ObjectClass const * object);

	// (?) How far a member may stray from the team: [General]
	// RelaxedStray while the script's current action is 53 or 54 (the two
	// gather actions), else [General] Stray. The script is not checked
	// for null. Named by behavior.
	int GetStrayDistance() const;

	// (?) Whether every member is in the playfield (true for a team
	// without members). Named by behavior.
	bool AreAllMembersInPlayfield() const;

	// (?) Every member flashes for `duration` frames (its
	// Flashing.DurationRemaining is set). Named by behavior.
	void FlashMembers(int duration);

	// (?) Whether the team is on its way off the map: it is moving, its
	// script is on an action, that action is 3 (move to a waypoint) and
	// the waypoint's cell lies outside the usable map area (level check
	// on). FootClass slot 200 asks it. Named by behavior.
	bool IsMovingOffMap() const;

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
