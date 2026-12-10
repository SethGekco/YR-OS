#pragma once

#include "abstract/abstractclass.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"

struct IStream;

class BuildingClass;
class BuildingTypeClass;
class CellClass;
class FootClass;
class HouseClass;
class ScriptClass;
class TagClass;
class TeamTypeClass;
class TechnoClass;
class TechnoTypeClass;
enum class DamageState : int;
struct ScriptActionNode;

// A live team of units following a script (YRpp TeamClass.h): an
// AbstractClass (0x24 bytes) followed by its type, script, focus, the
// member list (threaded through FootClass::NextTeamMember) and the
// bookkeeping flags, 0xA0 bytes in all; names and offsets from YRpp. The
// vtable (0x7F4730) has AbstractClass's 24 slots.
class ObjectClass;

class TeamClass : public AbstractClass
{
public:
	// Slot 5 (+0x14): AbstractClass's part (Internal_Load); then the
	// no-init constructors run in place and the eleven pointers (type,
	// script, owner, tag, first member, closest member, focus, spawn cell,
	// queued focus, target house and the word at +0x44) go to the swizzle
	// manager.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); any answer
	// that is not a failure becomes 0 (S_OK).
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Not game functions: the saved-game image of the fields (see
	// AbstractClass::Pack_Image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x6F0430 TeamClass::Size() const
	int Size() const override { return 0xA0; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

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

	// Takes `foot` into the team when CanAddMember allows it (null: no):
	// out of its old team first; unless `force`, the task force entry of
	// its type counts one more; it is initiated when it is the first
	// member and is put at the head of the list; it takes the type's
	// group, the team's tag (not a member that carries no passengers
	// while the type is OnTransOnly), its threat value is added and,
	// without a spawn cell, the team's center is computed (CalcCenter);
	// NeedsToDisappear and JustDisappeared are set and the member's
	// RecruitableB becomes the type's AreTeamMembersRecruitable.
	bool AddMember(FootClass * foot, bool force);

	// (?) AddMember with `force` set. Named by behavior.
	bool AddMemberForced(FootClass * foot);

	// The recruitment gate: whether `foot` may join. Not a member already,
	// alive with health, on the map (unless a scenario is being set up),
	// of the team's owner; one with a radio link only as an AirportBound
	// aircraft. `entryIndex` becomes the task force entry of its type
	// (CountEntries when none; then only with `force`). Its mission, if
	// any, must be a recruitable one; RecruitableA or an Autocreate type;
	// RecruitableB, a type that is not Autocreate, an aircraft or a script
	// on action 8; not on its way into a reactor, bunker or neutral
	// building (a seam), not draining, in no bunker, not in a team of the
	// same or a higher Priority; an aircraft with a weapon needs
	// ammunition; the entry must have room (or `force`); and no magnetron
	// may hold it (LocomotorSource).
	bool CanAddMember(FootClass * foot, int * entryIndex, bool force);

	// (?) Finds the nearest foot (squared distance to the team's center,
	// or to the type's waypoint when it has one; 0x3200 more for a foot of
	// another group) that may fill task force entry `entryIndex` and adds
	// it: infantry for an infantry entry, aircraft for an aircraft entry
	// (any type the task force lists), a vehicle of the entry's type and
	// the owner's for a vehicle entry, with its passengers. Only the
	// type's group (or any foot for group -2 or a Recruiter type). True
	// when a foot was added. Named by behavior.
	bool Recruit(int entryIndex);

	// (?) The strength flags again from TotalObjects against the task
	// force's total: an empty team is under strength and drops its spawn
	// cell, and one that has been at full strength (IsHasBeen) raises
	// event 0x17 (leaving the map) on every logic tag when it was leaving
	// the map, deletes itself and answers false. Otherwise full strength,
	// under strength (a Reinforce type: a third of the total or less, for
	// more than two; else whether it ever was full) and the GuardSlower
	// flag follow. A change of under strength sets IsReforming. True.
	// Named by behavior.
	bool Recalculate();

	// (?) The team sets out: IsMoving and IsHasBeen set, IsUnderStrength
	// cleared; every member initiated when the team is reforming or forced
	// active; the script's mission cleared and StepCompleted set. Named by
	// behavior.
	void BeginMoving();

	// (?) The team's center and the member nearest the focus. On script
	// action 10 the nearest allied vehicle or infantry (of another team)
	// to the first member: its tunnel's exit cell, or the object itself
	// when it is in no tunnel; the closest member is then the first one.
	// Otherwise the cell under the average position of the initiated
	// members and aircraft in the playfield (a GuardSlower type counts the
	// slow ones twice), or the member nearest the focus when that cell is
	// taken for it, and that member (one that is no loaded naval
	// transport) as the closest member. Both are null for a team without
	// members. Named by behavior.
	void CalcCenter(AbstractClass ** center, FootClass ** closest) const;

	// (?) A member took damage from `source`: not for a Suicide type; a
	// team that is not moving regroups (spawn cell dropped, NeedsReGrouping
	// and IsReforming set); one with a non-aircraft armed first member
	// whose focus is not the source regroups when the type is Annoyance.
	// The member is not read. Named by behavior.
	void TookDamage(FootClass * member, DamageState state, ObjectClass * source);

	// (?) The attack step: the focus falls back to the queued one (a cell
	// focus becomes the object on it); every eighth frame an illegal shot
	// by the leader sets TargetNotAssigned; stragglers are sent back to
	// the spawn cell; initiated members attack the focus (engineers
	// capture it on action 15). The step is complete when no member is
	// still at it. Named by behavior.
	void CoordinateAttack();

	// (?) While IsLagging: members farther from the closest member than
	// the stray distance (three times for aircraft, a third for slow
	// members of a GuardSlower type) move to it, the others guard. The
	// answer and the new IsLagging: whether any member was too far. Named
	// by behavior.
	bool HandleLaggingMembers();

	// (?) The move step: stragglers are sent back to the spawn cell;
	// unless HandleLaggingMembers holds the team, initiated members move
	// to the focus (the queued focus when there is none); the step is
	// complete when every member arrived and the team is moving. Named by
	// behavior.
	void CoordinateMove();

	// (?) The leader: the member with the highest LeadershipRating among
	// the initiated members and aircraft that are alive and on the map;
	// the first member when none is; null without members. Named by
	// behavior.
	FootClass * FetchLeader() const;

	// (?) Regroups around the spawn cell: members too far move there, the
	// others guard (area guarding members with a target stay). True, and
	// NeedsReGrouping cleared, when no member had to be sent. Named by
	// behavior.
	bool Regroup();

	// (?) Every team of `house` whose type's Priority is below `priority`
	// lets all its members go and is suspended for [General] SuspendDelay
	// minutes. A __fastcall (priority in ECX, house in EDX). Named by
	// behavior.
	static void SuspendTeams(int priority, HouseClass * house);

	// Slot 23 (+0x5C), the team's logic frame (YRpp AI). A suspended team
	// waits out SuspendTimer; one that needs to disappear is recalculated
	// first (and is gone when that says so). A team that is not moving
	// sets out at full strength or when forced active; a moving one that
	// is under strength regroups near its base. The center is recomputed
	// while reforming or moving or without one; members are recruited
	// for the task force while the team is not moving (or is under full
	// strength with a Reinforce type), unless a human's team has been at
	// full strength. A team without members that has been at full
	// strength, or a multiplayer one older than [General]
	// DissolveUnfilledTeamDelay, raises event 0x17 on every logic tag
	// when it was leaving the map and deletes itself. A team that is not
	// moving coordinates its move; a reforming or under strength one, or
	// one whose first member is warping in, regroups (IsReforming
	// follows). Otherwise a completed step moves the script on (the team
	// deletes itself at the script's end) and the current action is
	// carried out: most actions through the Step_ handlers below, the
	// rest here. Unknown actions (above 64) do nothing.
	void Update() override;

	// The script-step handlers (wave 12t). Each takes the current step
	// (a copy of the script's action and argument) and whether this is the
	// step's first pass, as TeamClass's AI (0x6E9140) hands them; most mark
	// StepCompleted. Those without a caller are the out-of-line copies of
	// steps the AI inlines. Named by behavior.

	// (?) Every member scatters (slot 93, from the zero coordinates at
	// 0xB0E968, ignoring its mission).
	void Step_Scatter(ScriptActionNode * action, bool firstPass);
	// (?) The script is replaced by a new one of ScriptTypeClass `action`
	// Argument, started from its first step.
	void Step_ChangeScript(ScriptActionNode * action, bool firstPass);
	// (?) The members board the first member that can carry more
	// passengers (an aircraft when the task force has a carrying aircraft
	// type, else a vehicle), one order per pass; done when nobody is left
	// to board (the transport then remembers its cell when the type's
	// transports return).
	void Step_LoadOntoTransport(ScriptActionNode * action, bool firstPass);
	// (?) Every member's panic ends (slot 327).
	void Step_UnPanic(ScriptActionNode * action, bool firstPass);
	// (?) Every member that stands still turns to direction `action`
	// Argument (eighths); done when nobody was moving.
	void Step_ForceFacing(ScriptActionNode * action, bool firstPass);
	// (?) Every member panics (slot 326).
	void Step_Panic(ScriptActionNode * action, bool firstPass);
	// (?) Every member goes berserk (slot 325).
	void Step_GoBerzerk(ScriptActionNode * action, bool firstPass);
	// (?) The current player wins (HouseClass::Win) or loses (Lose).
	void Step_PlayerWins(ScriptActionNode * action, bool firstPass);
	void Step_PlayerLoses(ScriptActionNode * action, bool firstPass);
	// (?) The tiberium around every member's cell is reduced.
	void Step_ReduceTiberium(ScriptActionNode * action, bool firstPass);
	// (?) A lightning storm of `action` Argument frames starts unless one
	// is active; the other stops an active one.
	void Step_StartLightningStorm(ScriptActionNode * action, bool firstPass);
	void Step_StopLightningStorm(ScriptActionNode * action, bool firstPass);
	// (?) Done once no member that carries passengers has room left.
	void Step_WaitTillFullyLoaded(ScriptActionNode * action, bool firstPass);
	// (?) The transports unload: until every carrying member has set down
	// its passengers, then members are let go by `action` Argument (1: the
	// others, 2: the transports, 3: everyone; transports of a type whose
	// transports return go back to their remembered target instead).
	void Step_Unload(ScriptActionNode * action, bool firstPass);
	// (?) On the first pass, every member gets an animation of AnimType
	// (Argument & 0xFFFF), looping (Argument >> 16) times, attached to it.
	void Step_PlayAnim(ScriptActionNode * action, bool firstPass);

	// (?) On the first pass the team heads for waypoint `action` Argument's
	// cell, or the nearest free cell when the leader cannot enter it; moves
	// on every pass.
	void Step_MoveToWaypoint(ScriptActionNode * action, bool firstPass);
	// (?) On the first pass the target is the object in waypoint `action`
	// Argument's cell (else the cell itself); the team attacks while a
	// member has ammunition or needs none, else the step is done.
	void Step_AttackWaypoint(ScriptActionNode * action, bool firstPass);
	// (?) The same, with the cell's object only when it is a building (no
	// target otherwise).
	void Step_AttackWaypointBuilding(ScriptActionNode * action, bool firstPass);
	// (?) The waypoint's cell is the target; while it is a cell, the object
	// found there becomes the target and is attacked (none: wait).
	void Step_AttackWaypointObject(ScriptActionNode * action, bool firstPass);
	// (?) A new team of TeamTypeClass `action` Argument (same owner) takes
	// every member, and this team deletes itself.
	void Step_ChangeTeam(ScriptActionNode * action, bool firstPass);
	// (?) The team gathers on its center and its armed, idle (guarding)
	// members join the attack of the techno found there; never done.
	void Step_FollowFriendlies(ScriptActionNode * action, bool firstPass);
	// (?) Every TRUCKB vehicle becomes a TRUCKA (unloaded), or the other way
	// round.
	void Step_TruckUnload(ScriptActionNode * action, bool firstPass);
	void Step_TruckLoad(ScriptActionNode * action, bool firstPass);
	// (?) On the first pass without a focus, the target is the building of
	// BuildingType (Argument & 0xFFFF) that FindBuilding picks by mode
	// (Argument >> 16) among the leader's enemy's (FindBuilding with the
	// type's OnlyTargetHouseEnemy); then as Step_AttackWaypoint.
	void Step_AttackEnemyStructure(ScriptActionNode * action, bool firstPass);
	// (?) Without a focus, the team heads for a free cell near such a
	// building (the first member's view); done when none was found; moves
	// on every pass.
	void Step_MoveToEnemyStructure(ScriptActionNode * action, bool firstPass);
	// (?) The same for a building of the leader's own house (FindOwnBuilding),
	// looked for on the first pass only; done without a focus.
	void Step_MoveToOwnBuilding(ScriptActionNode * action, bool firstPass);

	// The script-step handlers of wave 12b. Named by behavior.

	// (?) Attacks a quarry: without a queued focus, the leader's greatest
	// threat of the kinds QuarryToThreat gives for `action` Argument
	// (around the leader, only the chosen enemy's when the type is
	// OnlyTargetHouseEnemy) becomes the target. Done when there is no
	// target or no member needs no ammunition or still has some; the team
	// attacks in any case.
	void Step_AttackQuarry(ScriptActionNode * action, bool firstPass);
	// (?) Patrols to waypoint `action` Argument: it is the target on the
	// first pass, and again whenever there is no focus while the argument
	// is a waypoint number (below 702). Every PatrolScan * 900 frames the
	// leader's greatest threat of any kind (1) around it is the target
	// (none: the waypoint stays when it is the focus, else no target).
	// Attacks an object focus, else moves.
	void Step_PatrolToWaypoint(ScriptActionNode * action, bool firstPass);
	// (?) Gives every member mission `action` Argument: stragglers gather;
	// an active member without target or destination farther than twice
	// the stray distance from the spawn cell goes back there (not for
	// Area_Guard); one without either takes the mission when it is not
	// on it (a Guard step leaves an Unloading member alone).
	void Step_DoMission(ScriptActionNode * action, bool firstPass);
	// (?) The leader's house uses its iron curtain (the first superweapon
	// of kind 1) on the spawn cell when it is ready and the power is
	// full; without it, or one that is not present, or one charged past
	// 1 - AIMinorSuperReadyPercent, the step is done.
	void Step_IronCurtainMe(ScriptActionNode * action, bool firstPass);
	// (?) The leader's house chronoshifts the team (the last superweapons
	// of kinds 3 and 4: the sphere on the spawn cell, the warp on the
	// target) to the building FindBuilding picks of BuildingType
	// (Argument & 0xFFFF) by mode (Argument >> 16) among the leader's
	// enemy's, which becomes the target; the step is then done. As
	// Step_IronCurtainMe while the sphere is not ready.
	void Step_ChronoshiftToBuilding(ScriptActionNode * action, bool firstPass);
	// (?) The same, to the leader's greatest threat of the quarry
	// `action` Argument.
	void Step_ChronoshiftToTarget(ScriptActionNode * action, bool firstPass);
	// (?) Script action 48. Without a target house, one of the owner's
	// scout nodes not yet preferred is picked at random as Target, and
	// the team moves next to one of its buildings picked at random (or,
	// when it has none, the house is preferred and Target dropped). With
	// one, a leader that is neither moving nor about to prefers it and
	// drops it. Done only when no node was left to pick.
	void Step_Scout(ScriptActionNode * action, bool firstPass);
	// (?) Script action 53. On the first pass the team moves to a free
	// 3 x 3 place AISafeDistance cells from the leader's enemy's base
	// centre toward its own (or toward the leader without a base). Done
	// at once without a leader, an enemy or an enemy base.
	void Step_GatherAtEnemyBase(ScriptActionNode * action, bool firstPass);
	// (?) Script action 54. On the first pass the team moves to a free
	// 3 x 3 place AISafeDistance cells from its own base centre toward the
	// leader's enemy's (a random direction without an enemy).
	void Step_RegroupAtBase(ScriptActionNode * action, bool firstPass);
	// (?) The regroup of a team under strength (TeamClass::AI while
	// IsUnderStrength): no longer moving, the script's mission cleared;
	// without members the spawn cell goes. Otherwise the centre
	// (CalcCenter, or the closest member) becomes the spawn cell, and the
	// team moves to the place the leader finds 2 to 4 cells past the
	// owner's unarmed building of least (threat there + 1) x distance from
	// it (halved for a repair depot), or to the spawn cell's own cell.
	void RegroupNearBase();
	// (?) Script action 9. Stragglers are gathered; every active vehicle
	// that unpacks into a building is deployed (Unload) where the building
	// may stand, or has what stands in the way scattered first; simple
	// deployers and deploying infantry are asked to Unload. Done once no
	// member unpacks into a building.
	void Step_Deploy(ScriptActionNode * action, bool firstPass);
	// (?) Script actions 35 and 36: the map's shroud is reset
	// (MapClass::ResetShroud) or cleared (ClearShroud) without a house,
	// and the step is done. TeamClass::AI has both in line; nothing calls
	// these.
	void Step_Reshroud(ScriptActionNode * action, bool firstPass);
	void Step_RevealMap(ScriptActionNode * action, bool firstPass);

	// (?) The out-of-line copies of the steps TeamClass's AI writes in its
	// switch (wave 25b, team/teamgaps.cpp): nothing calls them and each is
	// the case's instructions, so the AI calls them. All but the two
	// moves and the guard mark StepCompleted; script actions 4 (a move to
	// the cell `argument` = x + y * 128), 5 (guard: Regroup until the
	// timer of argument * 15 frames is out), 6 (jump to line `argument`),
	// 12, 38, 39 and 40 (a global or local variable set or cleared), 13
	// (every member's idle animation `argument`), 20 (every member to the
	// country `argument`), 22 (a move to a shrouded cell near the spawn
	// cell), 24 (nothing), 25, 26 and 27 (a sound, a movie, a theme), 29
	// (the owner's production on), 30 (its AI to fire-sale mode, 4), 31
	// (self-destruct: C4 damage until no member is left), 34 (the camera
	// to the spawn cell at speed `argument`), 37 (the members deleted),
	// 49 (great success), 50 and 52 (on the first pass: the members flash
	// for `argument` frames, the first member says talk bubble
	// `argument`), 60 to 64 (members that head for a grinder, a tank
	// bunker, a bio reactor, a battle bunker or a structure to garrison
	// leave the team). Named by behavior.
	void Step_MoveToCell(ScriptActionNode * action, bool firstPass);
	void Step_Guard(ScriptActionNode * action, bool firstPass);
	void Step_JumpToLine(ScriptActionNode * action, bool firstPass);
	void Step_SetGlobal(ScriptActionNode * action, bool firstPass);
	void Step_ClearGlobal(ScriptActionNode * action, bool firstPass);
	void Step_SetLocal(ScriptActionNode * action, bool firstPass);
	void Step_ClearLocal(ScriptActionNode * action, bool firstPass);
	void Step_IdleAnim(ScriptActionNode * action, bool firstPass);
	void Step_ChangeHouse(ScriptActionNode * action, bool firstPass);
	void Step_MoveToShroud(ScriptActionNode * action, bool firstPass);
	void Step_Nothing(ScriptActionNode * action, bool firstPass);
	void Step_PlaySound(ScriptActionNode * action, bool firstPass);
	void Step_PlayMovie(ScriptActionNode * action, bool firstPass);
	void Step_PlayMusic(ScriptActionNode * action, bool firstPass);
	void Step_BeginProduction(ScriptActionNode * action, bool firstPass);
	void Step_FireSale(ScriptActionNode * action, bool firstPass);
	void Step_SelfDestruct(ScriptActionNode * action, bool firstPass);
	void Step_CenterCamera(ScriptActionNode * action, bool firstPass);
	void Step_DeleteMembers(ScriptActionNode * action, bool firstPass);
	void Step_GreatSuccess(ScriptActionNode * action, bool firstPass);
	void Step_FlashMembers(ScriptActionNode * action, bool firstPass);
	void Step_TalkBubble(ScriptActionNode * action, bool firstPass);
	void Step_EnterGrinder(ScriptActionNode * action, bool firstPass);
	void Step_EnterTankBunker(ScriptActionNode * action, bool firstPass);
	void Step_EnterBioReactor(ScriptActionNode * action, bool firstPass);
	void Step_EnterBattleBunker(ScriptActionNode * action, bool firstPass);
	void Step_GarrisonStructure(ScriptActionNode * action, bool firstPass);

	// (?) A usable member not initiated yet is gathered: sent back to the
	// spawn cell when farther than the stray distance (true), else
	// initiated. False for any other member. The out-of-line copy of the
	// test the coordinating functions inline (TeamHelpers::Is_Straggler
	// and Gather_Straggler); nothing calls it. Named by behavior.
	bool GatherStraggler(FootClass * member);

	// (?) Whether `member` is in the member chain. No caller. Named by
	// behavior.
	bool Contains(FootClass const * member) const;

	// (?) Whether a member whose type carries ammunition has none left. No
	// caller. Named by behavior.
	bool HasMemberOutOfAmmo() const;

	// (?) The building of `type` among `from`'s owner's that is best by `mode`
	// (as FindBuilding), null for none. A __fastcall like FindBuilding; its
	// house (EDX) and last argument are not read. Named by behavior.
	static BuildingClass * FindOwnBuilding(BuildingTypeClass * type, HouseClass * house, TechnoClass * from, int mode,
		bool unused);

	// (?) Whether the type's task force names an aircraft type that carries
	// passengers. Named by behavior.
	bool HasCarryingAircraftType() const;

	// (?) The building of `type` that `from` finds best by `mode` (0: the
	// least threatened cell, 1: the most threatened, 2: the nearest, 3:
	// the farthest) among those of `house` and those of houses `from`'s
	// owner is not allied with or that are multiplayer-passive. The best
	// building of `house` when `houseOnly` (null without one), else the
	// best of all. A __fastcall (type in ECX, house in EDX). Named by
	// behavior.
	static BuildingClass * FindBuilding(BuildingTypeClass * type, HouseClass * house, TechnoClass * from, int mode,
		bool houseOnly);

	TeamTypeClass * Type = nullptr;          // +0x24
	ScriptClass * CurrentScript = nullptr;   // +0x28
	HouseClass * Owner = nullptr;            // +0x2C
	HouseClass * Target = nullptr;           // +0x30  YRpp's name: the house the team is after
	// YRpp types it CellClass *; CalcCenter (0x6EAEE0) stores a member or
	// a vehicle there as well: the team's center, a cell or an object.
	AbstractClass * SpawnCell = nullptr;     // +0x34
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
