#pragma once

#include "foot/footclass.h"

class CCINIClass;
class InfantryTypeClass;

// A soldier (YRpp InfantryClass.h): a FootClass (0x6C0 bytes) followed by
// the infantry state. Only the type is declared (MERGE: InfantryClass vtable
// and fields; the vtable at 0x7EB058 has 343 slots, two of its own). A slot
// whose body is not converted is pure here (docs/PLAN.md, wave 4a).
// The animation sequences of an infantry (YRpp Sequence).
enum class Sequence : int
{
	Nothing = -1,
	Ready = 0,
	Guard = 1,
	Prone = 2,
	Walk = 3,
	FireUp = 4,
	Down = 5,
	Crawl = 6,
	Up = 7,
	FireProne = 8,
	Idle1 = 9,
	Idle2 = 10,
	Die1 = 11,
	Die2 = 12,
	Die3 = 13,
	Die4 = 14,
	Die5 = 15,
	Tread = 16,
	Swim = 17,
	WetIdle1 = 18,
	WetIdle2 = 19,
	WetDie1 = 20,
	WetDie2 = 21,
	WetAttack = 22,
	Hover = 23,
	Fly = 24,
	Tumble = 25,
	FireFly = 26,
	Deploy = 27,
	Deployed = 28,
	DeployedFire = 29,
	DeployedIdle = 30,
	Undeploy = 31,
	Cheer = 32,
	Paradrop = 33,
	AirDeathStart = 34,
	AirDeathFalling = 35,
	AirDeathFinish = 36,
	Panic = 37,
	Shovel = 38,
	Carry = 39,
	SecondaryFire = 40,
	SecondaryProne = 41,
};

class InfantryClass : public FootClass
{
public:
	// Whether the sequence playing is one of the deaths: Die1..Die5,
	// WetDie1, WetDie2 or the three AirDeath ones. Named by behavior.
	bool IsDying() const;

	// No initialization beyond the members' (the tests' soldiers).
	InfantryClass() = default;

	// A soldier of `type` for `owner`: FootClass's part, the fields, an id,
	// listed in Array, Init (slot 9's body, called directly); with a type a
	// locomotor of the type's class linked to it; the body's turning rate
	// 127; listed in TargetIndex by its id. See the definition.
	InfantryClass(InfantryTypeClass * type, HouseClass * owner);

	// During a game, for a soldier with a type: its owner rechecks the tech
	// tree when it cannot build the type now, its team lets it go, its
	// slave owner's manager loses it, its owner stops counting it, its
	// locomotor's movement animation stops, the sequence goes back to
	// Ready and it leaves the map (FootClass::Limbo). Then the pointers to
	// it expire, it leaves Array and TargetIndex and is no longer alive.
	~InfantryClass() override;

	// The soldiers in the game, in the order they were made.
	static DynamicVectorClass<InfantryClass *> & Array; // 0xA83DE8

	// gamemd 0x523340 InfantryClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Infantry; }

	// Slot 12 (+0x30): the object's size in the executable (0x6F0).
	// gamemd 0x5232F0 InfantryClass::Size() const
	int Size() const override { return 0x6F0; }

	// Slot 61 (+0xF4): clears this infantry's sub-cell bit (CellClass::
	// OccupationBitOfPosition) from the cell under `coords`: the ground's
	// bits below the bridge height over the ground, else the bridge's;
	// when none of the three outer positions (bits 2..4) is left, the
	// cell forgets the infantry's owner. The byte-sized stores of the
	// original touch only the low byte of the flags.
	void UnmarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 85 (+0x154): no curtain for a soldier: it takes its type's
	// Strength in damage from the rules' C4Warhead (ReceiveDamage, slot 91,
	// no distance or attacker, defenses ignored, passengers not freed),
	// credited to `source`. The duration and forceShield are not read.
	void IronCurtain(int duration, HouseClass * source, bool forceShield) override;

	// Slot 204 (+0x330): the type's Engineer flag.
	bool IsEngineer() const override;

	// Slot 34 (+0x88): the type.
	ObjectTypeClass * GetType() const override;

	// Slot 36 (+0x90): a technician is the string table's TXT_TECHNICIAN;
	// a disguised soldier of a house not allied to the player shows its
	// disguise's UIName (slot 51 asked with true); otherwise its type's.
	WideChar const * GetUIName() const override;

	// Slot 128 (+0x200): not in a Sticky or Rescue mission, not firing
	// (IsFiring), not falling; while the locomotor moves (Is_Moving_Now)
	// only in a Guard or Hunt mission or an Attack without a target; then
	// when no sequence plays or the one playing may be interrupted
	// (SequenceControls). Without a locomotor the executable raises
	// E_POINTER (FIX InfantryNullLocomotor: it counts as not moving).
	bool ReadyToNextMission() const override;

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 44 (+0xB0): where weapon `weaponIndex` fires from. A passenger
	// of an open-topped transport fires from the transport's FLH for its
	// place there negated (PassengersClass::IndexOf, counted from 1; 0
	// when the transport lists nobody); anyone else, and place 0, from
	// TechnoClass's FLH. Quirk kept: either is asked over (0, 0, 0), not
	// over `base`.
	CoordStruct * GetFLH(CoordStruct * result, int weaponIndex, CoordStruct base) const override;

	// Slots 50 to 52 (+0xC8 .. +0xD0), the disguise as `house` sees it.
	// IsDisguisedAs: disguised (slot 49), the owner not allied with
	// `house`, no disguise sensor of `house` over the cell, and the house
	// shown (DisguisedAsHouse) none, `house` itself or one `house` is
	// allied with. GetDisguise / GetDisguiseHouse: for an owner allied
	// with the player (HouseClass::CurrentPlayer), unless
	// `disguisedAgainstAllies`, the soldier's own type / owner; otherwise
	// the Disguise / DisguisedAsHouse, else the rules' disguise of the
	// player's side (AlliedDisguise, SovietDisguise, else ThirdDisguise;
	// ThirdDisguise without a player) / the player.
	bool IsDisguisedAs(HouseClass * house) const override;
	ObjectTypeClass * GetDisguise(bool disguisedAgainstAllies) const override;
	HouseClass * GetDisguiseHouse(bool disguisedAgainstAllies) const override;

	// Slot 60 (+0xF0): sets this infantry's sub-cell bit
	// (CellClass::OccupationBitOfPosition) in the cell under `coords`: in
	// the bridge's flags (and the bridge's owner index) when the position
	// is at or above bridge height over the ground and the cell is a
	// bridge head, else in the ground's; the owner index is the owner's
	// (slot 14). The byte-sized stores touch only the low byte.
	void MarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 185 (+0x2E4): a DeployFire type uses its DeployFireWeapon in one
	// of the four deployed sequences, else the OpenTransportWeapon when in
	// an open-topped transport and the type has one (not -1), else weapon
	// 0; any other type TechnoClass's choice.
	int SelectWeapon(AbstractClass * target) const override;

	// Slots 225 and 226 (+0x384, +0x388): a soldier in a Guard or
	// Area_Guard mission (slot 97) playing Ready, Idle1, Idle2 or Cheer may
	// cheer; Cheer plays the Cheer sequence (slot 342, not forced) when it
	// may, or always with `force`.
	bool CanCheer() const override;
	void Cheer(bool force) override;

	// Slot 285 (+0x474): TechnoClass's timer has run out, the locomotor
	// does not move (Is_Moving, ILocomotion slot 4), the soldier does not
	// crawl or fire, and it plays Guard, Ready or Tread (none of the four
	// deployed sequences). Without a locomotor the executable raises
	// E_POINTER (FIX InfantryNullLocomotor: it counts as not moving).
	bool IsItTimeForIdleActionYet() const override;

	// Slot 286 (+0x478), YRpp UpdateIdleAction: false while it is not time
	// for an idle action (slot 285). Otherwise the idle timer restarts at
	// a random span between IdleActionFrequency times 450 and times 1800
	// frames (the scenario's generator, chopped arithmetic), and true is
	// answered after one of: a panicking fraidycat of a house no human
	// controls scatters (Scatter, slot 93, to nowhere, ignoring the
	// mission); else a draw of 0..10 (8 for a COW half the time): 1, 2, 7
	// play Idle2 (slot 342) and, one global draw in three, the first
	// VoiceComment of an unselected soldier of the player's; 3..5 play
	// Idle1; 6, 9, 10 turn to a random eighth (PrimaryFacing.SetCurrent);
	// 8 turns and then scatters a cow, or a fraidycat of a house no human
	// controls; 0 does nothing.
	bool UpdateIdleAction() override;

	// Slot 289 (+0x484): FootClass's body (its answer is returned), then,
	// without a mega mission (slot 299) and unless waiting, a mission is
	// queued (slot 122): Attack (Sabotage, Capture kept) with a target,
	// Move (Capture, Sabotage kept) with a destination after the next
	// navigation point; else Guard or Area_Guard by the owner, team, IQ,
	// slave owner, weapons, Engineer, VehicleThief, the GUARD_AREA
	// ability and DefaultToGuardArea. Nothing is queued while patrolling
	// or in Area_Guard. False without queuing while in Guard or
	// Area_Guard with neither, or when the mission's control is Zombie or
	// Paralyzed.
	bool EnterIdleMode(bool initial, bool followPath) override;

	// Slot 27 (+0x6C): a jump thunk to FootClass's body (0x4DED70).
	SHPStruct * GetImage() const override;

	// Slot 69 (+0x114), YRpp DrawIt (infantry/infantrydraw.cpp). In a
	// tunnel the soldier is only entered as selectable at `location`
	// (TacticalClass::AddSelectable). A drop-pod locomotor above the
	// ground draws POD.SHP: its shadow at the locomotor's shadow point
	// (CC_Draw_Shape, flags 0x2E01, tinted) and the pod in the locomotor's
	// drawing frame through slot 323. Otherwise, with an image (slot 27;
	// none: nothing at all), the soldier is entered as selectable; the
	// brightness is the cell's Intensity_Normal (less 500 under a
	// DrawDarkenIfInAir cell) or, on a bridge or high over such a cell,
	// that plus the height over twice a level times the ambient level
	// (ion storm, psychic dominator, nuke flash or normal lighting), plus
	// ExtraInfantryLight; above the ground (less a bridge's height over a
	// bridge head) INFSHDW.SHP frame 1 is drawn as the shadow, then the
	// soldier in DrawFrame's frame through slot 323. A berzerk soldier is
	// tinted with [ColorAdd] BerserkColor unless the cell under its centre
	// is shrouded. FootClass's DrawIt ends every path that drew. Without
	// a locomotor or its IPersist the executable raises a COM error (FIX
	// InfantryNullLocomotor: an unknown locomotor class is no drop pod).
	// Modelling: the tint's upper half, register leftovers there that no
	// blitter reads, is 0.
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override;

	// (?) The frame of the soldier's image to draw: the sequence playing
	// (none: Tread in the water off a bridge, else Ready) of the type the
	// player sees (GetDisguise when not clearly visible to the player),
	// its StartFrame plus the animation stage modulo CountFrames (at
	// least 1) plus, for a FacingMultiplier above 0, the eighth of the
	// facing (0x7EAEFC, counted the other way round from the north-east)
	// times the multiplier. The facing is the body's, or the direction to
	// the target for a jumpjet locomotor without JumpJetTurn. The
	// executable reads the sequences of whatever the disguise is (FIX
	// InfantryDisguiseNotInfantry: one that is no infantry type, or none,
	// draws the own type) and raises a COM error without a locomotor (FIX
	// InfantryNullLocomotor: an unknown locomotor class is no jumpjet's).
	// Named by behavior; DrawIt calls it.
	int DrawFrame() const;

	// (?) INFSHDW.SHP, loaded by DrawIt the first time a shadow is drawn
	// (0xA8F244; nothing else reads it). Named by behavior.
	static SHPStruct * ShadowShape;

	// Slot 29 (+0x74): the action the cursor offers over `object`
	// (infantry/infantrymouse.cpp). FootClass's answer first (ToggleSelect
	// stays), then in order: an Engineer disarms a visible bomb, repairs a
	// Repairable building (bridge huts, hospitals, grinders, captures); a
	// building it may garrison is Capture; a healer heals, guards itself or
	// selects; a VehicleThief steals; allied hospitals and armories are
	// entered; C4 sabotages; the weapon's Sabotage and MigAttack cursors;
	// an Ivan bombs; a deployed Deployer limits its orders; transports are
	// entered; an Infiltrator captures or spies; Grinding buildings take
	// the player's soldiers; nothing becomes NoMove, NoMove over an overlay
	// disguise Move, and Attack on an Immune object NoMove. The force keys
	// are read unless `ignoreForce`; force fire keeps a soldier out of a
	// garrison or a hospital (not while force select is held too).
	int MouseOverObject(ObjectClass const * object, bool ignoreForce) const override;

	// Slot 28 (+0x70): nothing (0) for a soldier not of the player's;
	// else FootClass's answer, with GuardArea for Attack for a healer
	// (negative CombatDamage), nothing for a jumpjet's Move or NoMove at a
	// tunnel mouth or near a tunnel; a deployed Deployer (Deploy ..
	// DeployedIdle) answers NoMove for Move, and for Attack unless it is a
	// DeployFire type whose weapon (slot 185, no target) reaches the
	// middle of the cell (slot 89); otherwise a Move into a tunnel answers
	// 0x23 when the soldier may enter it, 0x24 when not (and nothing more
	// is asked). An Engineer over a building under the fog of war (the
	// scenario's FogOfWar and `checkFog`; the first fogged building of the
	// cell and its first picture's type) answers GRepair (0x1D) for a
	// BridgeRepairHut whose bridge is down, NoGRepair (0x20) for one whose
	// bridge stands, Capture (9) for a Repairable type. An unarmed soldier's
	// Attack is 0x3B. Last, nothing becomes NoMove for a controllable
	// (slot 40) soldier of the player's that is not a jumpjet.
	int MouseOverCell(CellStruct const * cell, bool checkFog, bool ignoreForce) const override;

	// Slot 81 (+0x144): `action` is not read; the infantry asks its own
	// MouseOverObject (slot 29) for `target`. Capture, Damage and GRepair
	// become Capture, Heal and DisarmBomb Attack. Nothing (false) for
	// Attack at itself, or while Berzerk; else FootClass's body with that
	// action (infantry/infantryclick.cpp).
	bool ObjectClickedAction(int action, ObjectClass * target, bool unknown) override;

	// Slot 80 (+0x140): a deployed soldier (Deploy to DeployedIdle) whose
	// own MouseOverCell (slot 28, no fog check) answers NoMove for `cell`
	// takes nothing (false), nor one that is Berzerk; else FootClass's
	// body with the same arguments.
	bool CellClickedAction(int action, CellStruct * cell, CellStruct * cell2, bool unknown) override;

	// Slots 303 and 304 (+0x4BC, +0x4C0): InfantryClass's vtable holds
	// jump thunks (0x5228B0, 0x5228C0) to TechnoClass's bodies.
	bool CanUseWaypoint() const override;
	bool CanAttackOnTheMove() const override;

	// Slot 317 (+0x4F4): FootClass's body; then, for a jumpjet type less
	// than 0x400 leptons from its destination, the locomotor's class id is
	// asked for through IPersist and not read. The executable raises
	// E_POINTER without a locomotor or its IPersist (FIX
	// InfantryNullLocomotor: nothing is asked then).
	void vt_entry_4F4() override;

	// Slot 318 (+0x4F8), YRpp's name: a jumpjet soldier (a JumpJet type
	// whose locomotor is the jumpjet one, not already carrying another)
	// lands to walk: unless its destination is four path steps or more
	// away, a walking locomotor linked to it takes over with the jumpjet
	// riding on it (IPiggyback), the path's first step is cleared and the
	// walker heads for the destination. Whether it changed over.
	bool vt_entry_4F8() override;

	// Slot 288 (+0x480). A human's soldier in a deploy sequence, or a
	// jumpjet soldier sent to its own cell, takes nothing. Otherwise the
	// rocker link is cut; a moving soldier on a cell it may stand in
	// stops (StopMoving) unless it walks, attacks and is given its
	// destination again; a human's crawling soldier given its destination
	// again stands up (Up) unless a Fraidycat or a Cyborg. Entering
	// without a radio contact: a busy vehicle or building to enter is
	// queued up for (QueueUpToEnter) and the soldier stays put, any other
	// busy techno becomes the archive target, a free one is asked for a
	// link and then for loading (an answer of loading ends here, nothing
	// more done); otherwise the path's first step is cleared. A walking
	// jumpjet soldier puts the new place first in its NavQueue and goes to
	// its own cell instead. A jumpjet soldier at rest then flies or walks
	// as JumpjetShouldFly says (always flies with HoverAttack), changing
	// its locomotor: a walker takes over with the jumpjet riding on it, or
	// the walker hands the jumpjet back. Then FootClass's body.
	void SetDestination(AbstractClass * destination, bool unknown) override;

	// (?) Whether a jumpjet soldier flies from cell `from` to cell `to`
	// rather than walks: never in an ion storm, always when in the air;
	// a human's soldier at a tunnel mouth walks; flies when the cells lie
	// in different infantry zones, walks to its own or a next cell, flies
	// four cells or more away or when either cell is outside the usable
	// area, else flies when the walk takes more than 7 path steps. Named
	// by behavior.
	bool JumpjetShouldFly(CellStruct * from, CellStruct * to);

	// Slot 334 (+0x538): FootClass's speed; a crawling soldier goes a third
	// slower (by integer division toward zero) when its type Crawls, half
	// again as fast when it does not.
	int GetCurrentSpeed() const override;

	// Slot 242 (+0x3C8). For a new target a living infantry stops firing
	// and goes back to its rest sequence (PlayAnim, slot 342: Deployed
	// when it plays one of the four deployed sequences, Prone when
	// Crawling, else Ready), and the rocker link (DirectRockerLinkedUnit)
	// is cut on both sides. Then, unless it is deployed with a type that
	// does not DeployFire: the next step of the path is dropped,
	// TechnoClass's body takes the target, and an Infiltrate type with no
	// destination is sent into a building it may enter (SetDestination,
	// slot 288, with true): an Agent into a Spyable one, anyone else into
	// a Capturable one. unknown_bool_68E is cleared at the end. A
	// deployed infantry that does not DeployFire keeps its target.
	void SetTarget(AbstractClass * target) override;

	// Slot 243 (+0x3CC), YRpp Fire: the soldier's firing pose ends
	// (IsFiring), then TechnoClass's shot. A Fraidycat that fired with its
	// last round (Ammo 0) while on the map panics for 300 frames, and one
	// attacking or hunting is told to guard instead (QueueMission). The
	// bullet, or null.
	BulletClass * Fire(AbstractClass * target, int weaponIndex) override;

	// Slot 341 (+0x554), the first of InfantryClass's own (YRpp
	// IsDeployed): a Deployer type playing Deploy, Deployed, DeployedFire
	// or DeployedIdle.
	virtual bool IsDeployed() const;

	// Slot 342 (+0x558), the second (YRpp PlayAnim): starts sequence
	// `index` and answers whether it did. Not for no sequence (-1), one
	// the type's art has no frames for, anything while a paradrop is
	// still falling, or Down for a type that does not crawl. The sequence
	// asked for is replaced on the way: Walk by Carry for a slave whose
	// load is full; the swimming sequences for an amphibious type
	// (MovementZone 3) on water or beach and off a bridge (Walk and Crawl
	// by Swim, Prone and Ready by Tread, Idle1/2 by WetIdle1/2, Die1/2 by
	// WetDie1/2, FireUp and FireProne by WetAttack), with the type's
	// LeaveWaterSound or EnterWaterSound played when that state changed
	// since the last call; Ready by Hover in the air (off a bridge, a
	// type with Hover frames); Walk by Panic with 200 or more frames of
	// panic left. Nothing happens when the result is the sequence already
	// playing, or when the one playing may not be interrupted
	// (SequenceControls) and `force` is off. Deploy and Undeploy play the
	// type's DeploySound / UndeploySound. Then the animation is restarted
	// at the sequence's rate (the idle, hover and cheer sequences scale
	// theirs by the game speed setting) from frame 0, or with
	// `randomStartFrame` from a random frame of the sequence (the
	// scenario's generator); an infantry with no health left stops its
	// locomotor (slot 320); Down sets Crawling, Up and Deploy clear it.
	// The sequence index is not checked against the 42 there are.
	virtual bool PlayAnim(Sequence index, bool force, bool randomStartFrame);

	// (?) The one slot of the interface at +0x08 (vtable 0x7EB034, a
	// thiscall on the interface pointer, ret 8; ObjectClass::
	// Receive_Notice). Code 0x117B for a BalloonHover or JumpJet type
	// (+0xD6A, +0xD94) while the soldier has a radio link: the first link
	// is told NotifyUnloaded (slot 157); then the soldier heads for its
	// ArchiveTarget (slot 288, true) when it has one other than its
	// Destination, else its motion is aborted (AbortMotion) and it
	// scatters from the zero position (slot 93, ignoring its mission);
	// true. Code 0x117C for a Crashable type (+0xD95): put on the ground
	// (slot 115: 0, or the bridge height 0xA8F234 when the cell under it
	// has the bridge flag 0x100) and AirDeathFinish played, forced (slot
	// 342); true. Anything else: false. `value` is never read. Named by
	// behavior.
	bool Receive_Notice(int code, int value) override;

	// (?) Whether the soldier flies as a jumpjet: a JumpJet type (+0xD94)
	// on a locomotor of the Jumpjet class ({92612C46-F71F-11D1-AC9F-
	// 006008055BB5}, 0x7E9AC0), asked through IPersist (the executable
	// raises a COM error for a soldier without a locomotor). No caller in
	// the executable reaches it. Named by behavior.
	bool FliesAsJumpjet() const;

	// MissionClass slot 139 (+0x22C), Mission_Move: a deployed soldier
	// (Deploy to DeployedIdle) of a human player stays put: its
	// destination is dropped (slot 288) and the answer is 1. One of a
	// computer player whose type's UndeployDelay is negative undeploys at
	// once (PlayAnim, Undeploy, not forced) and answers the frames of its
	// Undeploy sequence. Otherwise FootClass's body.
	int Mission_Move() override;

	// MissionClass slot 132 (+0x210), Mission_Attack. A soldier that
	// plants C4 (the type or ability 14) with a building target whose type
	// is CanC4 and not InvisibleInGame heads for it (slot 288) and queues
	// Sabotage; answers 1. A computer player's soldier with a building
	// target that is an Infiltrate type, or an Occupier or Assaulter the
	// building can take (BuildingClass::CanBeOccupiedBy), heads for it and
	// switches to Capture at once (slot 124); answers 1. A human player's
	// deployed soldier (Deploy to DeployedIdle) looks for something to
	// shoot (slot 266) and answers Rate x 900 plus 0 to 2. Otherwise
	// FootClass's body.
	int Mission_Attack() override;

	// MissionClass slot 138 (+0x228), Mission_Hunt. A computer player's
	// soldier with a building target that is an Infiltrate type, or an
	// Occupier or Assaulter the building can take, heads for it (slot 288)
	// and switches to Capture at once (slot 124); answers 1. A computer
	// player's deployed soldier (Deploy to DeployedIdle) without a target
	// undeploys (PlayAnim, Undeploy, not forced); answers 1. Otherwise
	// FootClass's body.
	int Mission_Hunt() override;

	// MissionClass slot 143 (+0x23C), Mission_Unload. A Deployer type's
	// soldier playing a deployed sequence (Deploy to DeployedIdle) plays
	// Undeploy (slot 342, forced) unless the type has an UndeployDelay
	// (above -1); otherwise it plays Deploy, and with an AreaFire deploy
	// weapon a "DESO" type waits its Deploy frames plus one, any other
	// targets its own cell (slot 242); the type's UndeployDelay, when set,
	// is the answer. Then Guard at once (slot 124) and no destination
	// (slot 288); the answer is that delay, or FootClass's when none was
	// found. FootClass's body for any other type.
	int Mission_Unload() override;

	// MissionClass slot 135 (+0x21C), Mission_Guard: Guard_Deployer's
	// delay, or FootClass's body when it has none (-1).
	int Mission_Guard() override;

	// MissionClass slot 136 (+0x220), Mission_AreaGuard: Guard_Deployer's
	// delay, or FootClass's body when it has none (-1).
	int Mission_AreaGuard() override;

	// MissionClass slot 137 (+0x224), Mission_Harvest: a type that stores
	// tiberium (Storage), standing on tiberium land and not full (a load
	// fraction, slot 173, neither 1.0 nor NaN), plays Shovel (slot 342, not
	// forced, unless it plays already) and takes from the cell the room it
	// has left, at most 1 (chopped to an int), adding what the cell gave
	// to its load as the cell's tiberium; the answer is the type's
	// HarvestRate. Otherwise Ready (not forced), Guard queued (slot 122,
	// not started), and 1.
	int Mission_Harvest() override;

	// Slot 319 (+0x4FC): the soldier heads for the free sub-position of
	// the cell under `coords` nearest the spot 124 leptons from it on the
	// line turned from the soldier's way there (the facing between them,
	// plus 0x7FFF as a short, less 0x3FFF, as radians; X plus the cosine,
	// Y less the sine), the bridge head bit of the cell as the search's
	// `alt`. Without one, when the cell may be entered (slot 107: no
	// facing, any level, no source, alt), the search runs again 128
	// leptons out toward the zero position the first left (taking any
	// position). The position found is written back to `coords` (the
	// executable's pointer is not const); none (the zero position) is
	// false. Then FootClass's MoveTo; when that moves and the soldier is
	// alive, its occupation bits move from Location to the new position
	// (slots 61, 60) and the answer is true.
	bool MoveTo(CoordStruct const * coords) override;

	// Slot 335 (+0x53C), ApproachTarget: no target, null. A soldier not
	// playing a deployed sequence (Deploy to DeployedIdle): FootClass's
	// body, asked with false whatever `unknown` is. Deployed: null for a
	// human player's (slot 15), a type that is not a Deployer or not
	// DeployFire, or a DeployFireWeapon that is missing or AreaFire;
	// otherwise, with `unknown` off, a deployed soldier whose weapon does
	// not reach the target (slot 234) plays Undeploy (not forced); one
	// that is in reach stays. (Another sequence when asked again, a path
	// only another sequence by then would take: in reach and standing, it
	// plays Deploy; moving, its locomotor is stopped, unknown_bool_6E4
	// set and the scenario's generator drawn, 0 to 2, unused.) Always
	// null after the deployed check.
	AbstractClass * ApproachTarget(bool unknown) override;

	// (?) What a guarding soldier does about deploying; -1 is "nothing",
	// any other answer is the delay. Playing a deployed sequence (Deploy
	// to DeployedIdle): a type with an UndeployDelay (above -1) plays
	// Undeploy (slot 342, not forced) and waits its frames; a DeployFire
	// type that is not ImmuneToRadiation looks for something to shoot
	// (slot 266) and waits Rate x 900 plus 0 to 2; one that is fires its
	// secondary weapon at its own cell (slots 242, 240, 243, then no
	// target, and DeployedFire is played for its frames) unless the
	// cell's radiation site already holds a third of that weapon's
	// RadLevel, then waits Rate x 900 plus 10 to 20. Not deployed: a
	// computer player's Deployer type that is DeployFire, has no
	// UndeployDelay, is not ImmuneToRadiation, has no destination, is
	// still in the cell of its ArchiveTarget (when it has one) and has
	// been on this mission longer than the rules' AIAutoDeployFrameDelay
	// for its owner's difficulty deploys: a moving locomotor is stopped
	// (ILocomotion slot 18) and unknown_bool_6E4 set, waiting Rate x 900
	// plus 0 to 2; a standing soldier plays Deploy and waits its frames.
	int Guard_Deployer();
	// (?) The deploy step Guard_Deployer and ApproachTarget run in line
	// (the executable's copy at 0x522550 has no caller): a standing soldier
	// plays Deploy (slot 342, not forced) and the answer is that
	// sequence's frame count; a moving one has its locomotor stopped
	// (ILocomotion slot 18), unknown_bool_6E4 set, and the answer is Rate
	// x 900 plus 0 to 2 (the scenario's generator). A soldier without a
	// locomotor raises E_POINTER in the executable (FIX
	// InfantryNullLocomotor: standing). Named by behavior.
	int Begin_Deploy();

	// Slot 241 (+0x3C4): the greatest threat for a soldier. A computer
	// player's engineer goes for its house's ToCapture when that is less
	// than 0xF00 away (3D, chopped), else adds bit 0x200 (buildings to
	// capture). A vehicle thief goes for a techno destination that is not
	// a train and that slot 32 answers for, less than 0xF00 away. An
	// unarmed soldier (slot 171) searches only as a vehicle thief (bits
	// 2, 5 and 7 off, 4 on) or an infiltrator, else finds nothing. With
	// none of the bits 0x1B978 asked, the weapons' AllowedThreats are
	// added; an armed soldier whose primary warhead has the flag at +0x149
	// drops bits 2, 4, 5 and 7. A computer player's C4 planter adds 0x20,
	// a Thief type 0x240. Then FootClass's search.
	AbstractClass * GreatestThreat(unsigned threat, CoordStruct * coords, bool onlyTargetHouseEnemy) override;

	// Slot 58 (+0xE8): ObjectClass's parachute drop; when it worked the
	// soldier is given Guard (a human's) or Hunt (a computer's) to start
	// with (slot 122, not started) and plays Paradrop (slot 342, forced).
	bool SpawnParachuted(CoordStruct const & coords) override;

	// Slot 192 (+0x300): where weapon `weaponIndex`'s shots leave: its FLH
	// (slot 44) over no base.
	CoordStruct * vt_entry_300(CoordStruct * result, int weaponIndex) const override;

	// Slot 266 (+0x428): the soldier looks for something to shoot. A
	// target within reach of the weapon it would use (slot 185 with no
	// target, slot 234) is kept. Otherwise the greatest threat around its
	// position (slot 241, threat 1) becomes the target (slot 242) when
	// there is one, or replaces a target out of reach with none; without
	// one a soldier not on Guard that is not a JumpJet type goes idle
	// (slot 289, not initial).
	void vt_entry_428() override;

	// Slot 283 (+0x46C): only another infantry is a disguise: TechnoClass's
	// body, then the look: the other's own disguise and disguise house
	// when it is disguised (slots 49, 51, 52), else its type (slot 34)
	// and owner (slot 15).
	void DisguiseAs(AbstractClass * target) override;

	// Slot 54 (+0xD8): an infantry put at the ground's height is first
	// moved to a free sub-position of its cell (FindInfantrySubposition;
	// the position's own spot whatever stands there while a scenario is
	// being set up or the cell lies outside the usable map) and stays in
	// limbo when the cell has none; then FootClass's Unlimbo. A type
	// without Sight is not marked as discovered by the player; at or
	// below bridge height over the ground it takes its sub-cell bit (slot
	// 60); the water state (unknown_int_6E8) becomes 2, neither land nor
	// water, so the next PlayAnim plays no splash.
	bool Unlimbo(CoordStruct const & coords, DirType facing) override;

	// Slot 53 (+0xD4): the locomotor stops the movement animation
	// (ILocomotion slot 43), the water state (unknown_int_6E8) becomes 2,
	// the infantry stops crawling and its sequence is Ready; then
	// FootClass's body. Without a locomotor the executable raises
	// E_POINTER (FIX InfantryNullLocomotor: the call is skipped).
	bool Limbo() override;

	// Slot 320 (+0x500): back to the rest sequence (Deployed while one of
	// the four deployed sequences plays, Prone when Crawling, else Ready;
	// through PlayAnim, not forced), then whether the cell it stands on
	// could be entered now (slot 107 with the facing it looks in, the
	// cell's level and `alt` on) is kept in unknown_bool_6DC, and
	// FootClass's body stops the locomotor.
	void StopMoving() override;

	// Slot 322 (+0x508): FootClass's chrono warp in another order. The
	// same five refusals; then the old locomotor lets go of its cells,
	// the soldier lets go of its sub-cell (both at the coordinates as
	// given), is frozen, heads for the cell and its locomotor is sent
	// there at once; only then is the teleport locomotor made, the bridge
	// head's height added, the piggy-back begun, the soldier immobilized
	// with the raised coordinates as its destination, and the teleport
	// locomotor lets go of the cells too. No clearing of the destination
	// in between.
	bool ChronoWarpTo(CoordStruct coords) override;

	// FootClass slots (YRpp's names), nothing in FootClass's own bodies.
	//
	// Slot 284 (+0x470): the disguise goes, except for a PermaDisguise
	// type, which falls back to the disguise it was born with: Disguised
	// stays set, DisguisedAsHouse is the owner and Disguise the rules'
	// disguise infantry of the owner's side (0 AlliedDisguise, 1
	// SovietDisguise, else ThirdDisguise).
	void ClearDisguise() override;

	// Slot 325 (+0x514), GoBerzerk: sets PermanentBerzerk.
	void GoBerzerk() override;
	// Slot 326 (+0x518), Panic: a type that is not Fearless, unless the
	// soldier has ability 13 (TechnoClass::HasAbility), panics for 300
	// frames (PanicDurationLeft).
	void Panic() override;
	// Slot 327 (+0x51C), UnPanic: the panic of a type that is not
	// Fearless ends (PanicDurationLeft 0).
	void UnPanic() override;
	// Slot 328 (+0x520), PlayIdleAnim: plays Idle2 for number 1 and Idle1
	// for any other (PlayAnim, slot 342, not forced).
	void PlayIdleAnim(int number) override;
	// Slot 338 (+0x548), vt_entry_548: a soldier playing Walk, Crawl or
	// Swim plays nothing from now on (SequenceAnim -1).
	void vt_entry_548() override;
	// Slot 339 (+0x54C), vt_entry_54C: when unknown_bool_6E4 is set it is
	// cleared and the Deploy sequence started (PlayAnim, not forced).
	void vt_entry_54C() override;

	// (?) Whether one of the four deployed sequences plays (Deploy,
	// Deployed, DeployedFire, DeployedIdle), whatever the type. Named by
	// behavior.
	bool IsInDeploySequence() const;

	// (?) The panic countdown of Update (infantry/infantryupdate.cpp):
	// panic runs down by a frame unless Fearless; at 0 an armed soldier
	// with no ammunition gets the type's Ammo back. Outside a deploy
	// sequence, a crawling soldier under 50 gets up and a standing one at
	// 50 or more goes down (not a Fraidycat, nor a human player's soldier
	// on its way). A Fraidycat above 50, still, not falling and with no
	// destination scatters from the zero position. Named by behavior.
	void UpdatePanic();

	// (?) A soldier of a Thief type (+0xEC5, the money thief's flag) sent
	// at a strange vehicle: within a level's height and 0x80 leptons of it,
	// the vehicle changes hands (its tag hears 1, NotifyUnlink, Disappear,
	// the soldier's tag, SetOwningHouse with announcement,
	// HijackerInfantryType) and the soldier is gone (UnInit): true. Else
	// the destination is set again (slot 288) unless the locomotor already
	// goes to (near) the vehicle: false. Named by behavior.
	bool UpdateVehicleTheft();

	// (?) The firing of Update: with no target IsFiring is cleared. Not
	// firing yet, the fire error decides: OK starts the firing sequence
	// (FireFly for a jumpjet soldier on its jumpjet locomotor,
	// DeployedFire deployed, the secondary sequence started over while
	// calling in an air strike, else SecondaryProne / SecondaryFire /
	// FireProne / FireUp), sets IsFiring, turns at once to the target and
	// stops when the target is the destination; ILLEGAL makes a healer
	// drop a target it cannot heal; CLOAKED uncloaks. On the sequence's
	// fire frame the shot goes off (or the firing ends: Prone, Deployed or
	// Ready), and a primary weapon slower than the rules' Incoming
	// scatters what stands in the target's cell. Named by behavior.
	void UpdateFiring();

	// (?) The sequence of Update: one that has run through (or none)
	// decides what comes next: a death leaves a body (the type's
	// DeadBodies, else the rules' unless NotHuman) and the soldier goes; a
	// wet or air death ends; Deploy becomes Deployed (Uncrushable unless
	// DeployedCrushable, the targeting timer hurried) and Undeploy Ready;
	// AirDeathStart falls; Shovel shovels on while harvesting; any other
	// takes its facing and goes on as Crawl / Walk (moving faster than
	// 0.1), the secondary sequence again (calling in an air strike), or
	// Deployed / Prone / Ready. A paradropping soldier no longer falling
	// stands; the sequence's sounds play on their frames. Named by
	// behavior.
	void UpdateSequence();

	// (?) The movement of Update: on Move with the locomotor still, idle
	// without a destination or the destination again at full speed; a
	// destination out of the soldier's zone dropped (not for a soldier that
	// infiltrates or is on Enter); then the movement sequence: Walk / Fly /
	// Hover end in Ready, Crawl in Prone, Swim in Tread when not really
	// moving; moving, Fly / Hover (a jumpjet soldier, not firing) or Crawl
	// / Walk. Named by behavior.
	void UpdateMovement();

	// (?) A soldier in a tunnel (TubeIndex 0 or more): UnitClass::
	// UpdateTube's walk along the tube's steps at the type's Speed; at the
	// end, out at a free sub-position of the exit cell once IsCellOccupied
	// lets it (else whatever stands still there scatters and the soldier
	// waits). Named after UnitClass::UpdateTube.
	void UpdateTube();

	// Slot 23 (+0x5C), YRpp Update (infantry/infantryupdate.cpp): a
	// soldier in a tunnel only walks it (UpdateTube, then
	// RadarTrackingUpdate(false)). Else: the chrono sparkle while warping;
	// the temporal weapon on it updated; the locomotor processed while
	// warping in (or out and immobilized); warped out it drops target and
	// destination and stops there. Then the next mission (idle first with
	// nothing current nor queued), Health back to 1 outside a death
	// sequence, FootClass::Update; alive, a guard on the map scatters off
	// a building that counts (not its slave owner's home cell), the layer
	// is marked changed off the ground, firing ends with a stopped
	// sequence, a team member in the playfield sets the team's
	// IsLeavingMap, a guard with no team off the map's diamond goes; then
	// UpdateVehicleTheft (true ends the frame), the next mission again,
	// UpdatePanic, unknown_bool_6DA's timer, UpdateFiring and, while
	// alive, UpdateSequence and UpdateMovement.
	void Update() override;

	// (?) The scenario's [Infantry] (a static in the executable, the file
	// in ECX). Each line is house, type, health (of 256), cell x and y (one
	// packed number before NewINIFormat 4), sub-position (0 the centre,
	// 1 to 4 the quarters), mission, facing (of 256), tag, veterancy
	// (percent), group, on a bridge and two recruitable flags, comma
	// separated. A soldier is made of each line with a known house and
	// type, put at the sub-position of the cell (on the ground, or a
	// bridge's height above it, when the bridge field is there) with its
	// tag, veterancy, group and flags, its health set and its mission
	// queued and begun; one off the map or that the map does not take is
	// deleted. Named by behavior (YRpp has no name; UnitClass's and
	// AircraftClass's are ReadINI).
	static void ReadINI(CCINIClass * ini);

	// (?) The [Infantry] section written: cleared, then one line per
	// soldier of Array not in limbo (dead ones not in limbo included; a
	// null entry is read unchecked in the original), keyed by its index:
	// house name, type id, health in 256ths, cell X and Y, sub-position
	// (CellClass::OccupationBitOfPosition of Location), mission name (the
	// current one, QueuedMission when that is None), facing in 256 steps,
	// tag type or "None", veterancy percent, group, OnBridge,
	// RecruitableA, RecruitableB. Named by behavior, as ReadINI.
	static void WriteINI(CCINIClass * ini);

	// (?) The type's Deployer flag. Named by behavior.
	bool IsDeployer() const;

	// (?) Whether the type's UndeployDelay is 0 or more. Named by
	// behavior.
	bool HasUndeployDelay() const;

	// (?) The map's edge for infantry: a team member in the playfield
	// (+0x3D5) marks its team as leaving the map (+0x82); one without a
	// team on the Guard mission (slot 97 answering 5) whose position lies
	// outside the map's diamond (MapClass::CoordinatesLegal) is stunned
	// (slot 232) and leaves the game (slot 62); true then. Named by
	// behavior; nothing in the executable calls it.
	bool Check_Off_Map();
	// (?) The type's DeployFire (+0x6AC); the executable answers it in AL
	// with the type pointer's upper bytes in EAX. Named by behavior;
	// nothing in the executable calls it.
	bool Is_Deploy_Fire() const;
	// (?) Whether `sequence` is an idle one: Idle1, Idle2, WetIdle1,
	// WetIdle2, Hover or Cheer. `this` is not read. Named by behavior;
	// nothing in the executable calls it.
	static bool Is_Idle_Sequence(Sequence sequence);
	// (?) Whether `sequence` is a death: Die1 to Die5, the three air deaths
	// or WetDie1 and WetDie2. `this` is not read. Named by behavior;
	// nothing in the executable calls it.
	static bool Is_Death_Sequence(Sequence sequence);

	// (?) Sends the soldier harvesting: mission Harvest is queued (slot
	// 122, not started at once) unless it is the current one (the field,
	// not the slot); the second queues Guard unconditionally; the third
	// answers whether the current mission (slot 97) is Harvest. Named by
	// behavior.
	void QueueHarvest();
	void QueueGuard();
	bool IsHarvesting() const;

	// (?) Whether the soldier's load is full: GetStoragePercentage (slot
	// 173) equal to 1.0 (fcomp; a NaN answer counts as full too). Named
	// by behavior; asked by the slave manager (0x6AF6C0).
	bool IsFullyLoaded() const;

	// (?) A slave's load delivered to its master's house: every used
	// tiberium slot of Tiberium (+0x33C) is emptied (RemoveAmount of the
	// whole amount) and given to the master's Owner (GiveTiberium); the
	// house's purifier bonus (NumOrePurifiers, plus the AI's virtual
	// purifiers for its difficulty outside campaigns, times PurifierBonus
	// times the amount) is given on top when it is above 0. Once
	// anything was given, the master's slot 282 runs. Named by behavior;
	// the slave manager (0x6AF6C0) calls it with its Owner.
	void UnloadTiberiumTo(TechnoClass * master);

	// (?) What PlayAnim knows about each sequence (four bytes each at
	// 0x7EAF7C): whether one that is playing may be replaced without
	// `force`, and the frames per step. Named by behavior; the two bytes
	// between are not read by converted code.
	struct SequenceControl
	{
		bool Interrupt;          // +0x00
		unsigned char unknown_1; // +0x01
		unsigned char unknown_2; // +0x02
		unsigned char Rate;      // +0x03
	};
	static SequenceControl const SequenceControls[42]; // 0x7EAF7C

	// Slot 9 (+0x24): TechnoClass's body, then the owner counts the
	// soldier (HouseClass::AddTracking). With a type: a soldier whose type
	// is in the owning country's VeteranInfantry list starts veteran, and
	// so does a Trainable one of a house whose barracks a spy entered
	// (BarracksInfiltrated); Health and EstimatedHealth take the type's
	// Strength, Ammo the type's InitialAmmo (its Ammo when that is -1),
	// and Cloakable the type's.
	void Init() override;

	// Slot 240 (+0x3C0): CANT (6) while dying (the ten death sequences);
	// a healer (CombatDamage below zero) only at infantry below the rules'
	// health fraction (unknown_double_16F8), else ILLEGAL (5); with Pushy,
	// not at a vehicle another object is rocking (DirectRockerLinkedUnit);
	// then TechnoClass's answer; then MOVING (7) while faster than 0.1, on
	// the way with a sequence that may not be interrupted, as a turning
	// jumpjet soldier whose jumpjet locomotor moves, or with a weapon of
	// fire particles on the way; ILLEGAL for an AreaFire weapon at
	// anything but its own cell, or an Ivan bomb weapon at an object that
	// carries a bomb; at last the locomotor's Can_Fire when it objects.
	int GetFireError(AbstractClass * target, int weaponIndex, bool checkRange) override;

	// Slot 99 (+0x18C), arriving: for any `how` but 2 only FootClass's
	// body (while alive). Arrived (2), by the mission (slot 97) and what
	// stands in the soldier's cell (GetTargetCell of Location):
	//  - Capture as an Assaulter or Occupier whose destination is the
	//    building there: one it cannot take (CanBeOccupiedBy) is left
	//    (no destination, slot 288 with true; scattered from the
	//    building's coordinates, slot 93, both flags); else the building's
	//    tag hears event 1 and OccupyBuilding takes over.
	//  - Eaten by the building there (its destination or target): the
	//    building's tag hears 1; the type's VoiceDie (for the player's own
	//    soldier) and DieSound play a random entry at Location; the
	//    building's owner is paid the refund (slot 175); the soldier's tag
	//    hears 0x30; a Grinding building plays EnterGrinderSound and, with
	//    an Active animation, swaps it for Special (damaged at or below
	//    ConditionYellow); the soldier is gone (UnInit, slot 62).
	//  - Capture, Area_Guard or Patrol: a strange building (slot 32) that
	//    is the destination is hijacked once the soldier stands in its
	//    cell (Disappear(false), the soldier's owner with announcement,
	//    HijackerInfantryType, GotHijacked, the tag handed over when it
	//    should be replaced, the soldier's tag hears 0x30, UnInit); before
	//    that, a locomotor going nowhere or to the soldier's cell gets the
	//    destination again. Then the building in the cell, when it is the
	//    destination or the target (its tag hears 1): an Engineer repairs a
	//    BridgeRepairHut's bridge (EVA_BridgeRepaired with a radar event
	//    for the player, RepairBridgeSound, a wooden bridge when a cell of
	//    the 5 x 5 around has a WoodBridgeSet tile or overlay 0x4A..0x65,
	//    else concrete; every soldier, last first, forgets the hut, then
	//    the hut's GotHijacked); an enemy building (not a passive country's
	//    occupiable one) is damaged with the C4 warhead in a MultiEngineer
	//    game while above ConditionRed, else captured when Capturable
	//    (left when selling or warping out); a friendly one is left at full
	//    health, else its OnFinishRepair (slot 259) runs. An Agent
	//    infiltrates it; anyone else leaves it. Each but the leaving ends
	//    with the tag event 0x30 and UnInit. No such building and no
	//    destination: idle (slot 289, not initial, unless in Area_Guard)
	//    and scattered from the zero position when a building stands there.
	//  - Enter: the object in the cell (a vehicle thief looks for a unit,
	//    an aircraft, a building; anyone else the other way round) that is
	//    the destination, the target or what stands in a destination cell:
	//    its tag hears 1; a building that answers RequestCompleteEnter takes
	//    the soldier in (bio reactor sound and Absorbed for InfantryAbsorb,
	//    Limbo, counted out of the owner's infantry, the radio link or the
	//    power recheck, its passengers, AbortMotion); a transport in the
	//    same cell that is the destination takes it in on QueryCanEnter,
	//    else the soldier gives up (Guard, scattered from the zero position).
	//  - Sabotage as a C4 soldier: at the destination building not being
	//    sold nor iron curtained it plants C4 (Flash for C4Delay x 450,
	//    C4Timer for C4Delay x 900, C4AppliedBy) or, already planted, only
	//    leaves; then it stops moving, uncloaks, rearms (GetROF(1)) and
	//    scatters from the building. At a destination cell it is standing
	//    in, BridgeStrength damage goes off there three times (credited to
	//    the soldier the first), it steps one cell the way it faces and
	//    moves on (Mark(Down) without a destination or one over water).
	// Then a tethered soldier tells its link NotifyUnloaded, says its
	// second VoiceComment and scatters a full cell; one with nothing to do
	// goes idle; the next mission, sight and RevealArea3 by LastSightRange +
	// 3; a soldier standing still on water or rock (not on a bridge's
	// head), not C4 nor ability 14, takes its Health in C4 damage and
	// stops there; else FootClass's body (while alive).
	void UpdatePosition(int how) override;

	// (?) A soldier at the building it was sent to capture: an Occupier
	// leaves the map (Limbo) into the building's Occupants (the threat of
	// its cell updated; the first occupant marks the building changed and,
	// for the player, EVA_StructureGarrisoned and BuildingGarrisonedSound);
	// a human player's soldier forgets both garrison orders. An Assaulter
	// kills the occupants and leaves (no destination, scattered from the
	// building). Named by behavior; UpdatePosition calls it.
	void OccupyBuilding(BuildingClass * building);

	// Slot 91 (+0x16C), YRpp ReceiveDamage (infantry/infantrydamage.cpp).
	// First a crawling soldier takes the warhead's ProneDamage share of a
	// hit (chopped, at least 1) unless the defenses are ignored, and a
	// soldier above the ground takes nothing from an InfDeath 9 warhead.
	// Then FootClass's body, whose answer is returned. Hurt but alive: a
	// computer player's Engineer on Guard or Area_Guard is sent hunting
	// (slot 122); with an attacker the soldier scatters from it (slot 93)
	// and, with less than 100 frames of panic, a Fraidycat panics for
	// 300, anyone else not Fearless (nor of ability 13) for 100; otherwise
	// such a soldier's panic grows by 50 (25 above ConditionRed, halved
	// above ConditionYellow), to at most 300. Killed: its slave owner's
	// manager loses it, a Gunner IFV carrying it lets it go (slot 310),
	// Destroyed (slot 238), StopMoving, Stun, no mission queued then Guard
	// and NextMission, its passengers killed; then the death animation:
	// InfantryExplode for a dropped Cyborg killed with the defenses
	// ignored, a Wake and the first SplashList animation for a bomb that
	// lands on water, InfantryExplode for a crawling Cyborg or a JumpJet
	// type; else by the warhead's InfDeath (3 while paradropping, the
	// InfantryVirus particle let out for 8 first; 5 from a LaserFence):
	// the type's DeathAnims, or for a NotHuman type Die1, or 1 Die1, 2
	// Die2, 3 InfantryExplode, 4 FlamingInfantry, 5 the second animation
	// type, 6 InfantryHeadPop, 7 InfantryNuked, 8 InfantryVirus (in the
	// killer's colours), 9 InfantryMutate where a free sub-position on
	// walkable ground without a building is found (Die2 otherwise), 10
	// InfantryBrute. A soldier left playing Die1 or Die2 stays (NowDead);
	// any other is gone (UnInit), unless a Crashable type's Crash (slot
	// 247) took it.
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override;

	// Slot 93 (+0x174), YRpp Scatter (infantry/infantryscatter.cpp). A
	// soldier playing a deployed sequence undeploys (slot 342) when both
	// flags are set; a human player's deployed soldier does not scatter
	// otherwise. A moving locomotor cancels `ignoreMission`. Without it
	// the mission must allow scattering, a soldier that is not a
	// Fraidycat must have no target, and only a Fraidycat goes (and not
	// even one of a human player's without a team, unless PlayerScatter,
	// ability 3 or `ignoreDestination`). The sequence playing must be
	// interruptible (or none, or Undeploy). The first way to try: away
	// from `coords` (atan2), or for the zero position from the soldier's
	// spot in its cell (its facing at the centre), give or take a random
	// quarter turn; for the zero position the nearest free cell around
	// its destination (NearByLocation) is taken first and its locomotor
	// processed at once. Else the eight neighbours of its destination's
	// cell from that way round: the first usable, enterable (slot 107)
	// one that the tactical view shows as itself and is no bridge head,
	// or the first enterable one, becomes its Move destination.
	// Without a locomotor the executable raises E_POINTER (FIX
	// InfantryNullLocomotor: the soldier does not scatter).
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override;

	// Slot 107 (+0x1AC), YRpp Move (infantry/infantryoccupy.cpp): what
	// stands in the way of the soldier entering `destination` (0 free, 1
	// a cloaked enemy, 2 something moving, 3 a closed allied gate, 4 a
	// friendly wall, 5 an enemy in the way, 6 something standing, 7 no).
	// Tunnels: facing 8 is the way in (7 without a tube or with one that
	// ends where it starts); a tube at the cell or behind it facing more
	// than a quarter turn off is 7. More than 4 levels up is free; then
	// the level step (slot 108) and, in the playfield, the usable area
	// (unless the soldier may leave, slot 200). A crate stops a computer
	// player's soldier; a standing wall takes an armed soldier with a
	// wall-destroying primary weapon (4 or 5). Each object in the cell
	// (the bridge's when the step says so): the parasite's victim's cell
	// is free; the slave miner's home cell does not count the vehicle
	// bit; an entering, capturing, eaten or C4 soldier, or a guarding or
	// patrolling Engineer, may stand where its destination or target is
	// (7 only on iron-curtained objects or unwalkable ground). Buildings:
	// invisible ones and open laser fences are ignored, an active
	// firestorm wall is 7, a gate is passable when open, 3 when allied,
	// else 5 for an armed soldier. Enemies (outside the scenario's set-up)
	// are 1 when cloaked, else 7 for an unarmed soldier (but terrain), 7
	// for a bridge repair hut, 6 for a soldier disguised to it, 5 for the
	// rest but terrain; friends: a standing unit without a destination 6,
	// a moving or frozen one 2, aircraft and buildings 7; standing allied
	// soldiers are counted. Then unwalkable ground (off a bridge, not
	// tethered) is 7, an empty answer with the vehicle bit 2; the cell's
	// infantry owner, when allied, with all three outer spots taken makes
	// 6 for three standing soldiers, else 2; when an enemy's, 7 for an
	// unarmed soldier, at least 5 otherwise. Three outer spots taken with
	// nothing else is 7. `alt` is not read. The executable reads a
	// missing wall weapon type's warhead (FIX InfantryWallNoWeapon: it
	// counts as not destroying walls) and raises E_POINTER for a unit or
	// soldier without a locomotor (FIX InfantryNullLocomotor: standing).
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override;

	// Slot 5 (+0x14): AircraftClass's order (the soldier leaves
	// TargetIndex, FootClass's Load, the loading constructor, the loaded
	// locomotor put back, TargetIndex again under the loaded id); then
	// Type, Disguise and DisguisedAsHouse go to the swizzle manager (the
	// last two a second time: TechnoClass's Load handed them over
	// already).
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): FootClass's Save.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 10 (+0x28): FootClass's body; then Type is forgotten when it
	// is `object`.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 13 (+0x34): FootClass's sum, then SequenceAnim, the frames
	// left on unknown_Timer_6C8, PanicDurationLeft and the five flags
	// from Technician to unknown_bool_6DD.
	void ComputeCRC(CRCEngine & crc) const override;

	// The save image: InfantryClass's fields at their offsets.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	InfantryTypeClass * Type = nullptr;  // +0x6C0
	Sequence SequenceAnim = Sequence::Ready; // +0x6C4  the sequence playing
	CDTimerClass unknown_Timer_6C8;      // +0x6C8  YRpp's name; started at creation with nothing left
	int PanicDurationLeft = 0;           // +0x6D4  frames of panic left (compared signed)
	bool PermanentBerzerk = false;       // +0x6D8  set by GoBerzerk
	bool Technician = false;             // +0x6D9  a technician (HouseClass::AddTracking does not count it)
	bool unknown_bool_6DA = false;       // +0x6DA  YRpp's name
	bool Crawling = false;               // +0x6DB
	bool unknown_bool_6DC = false;       // +0x6DC  YRpp's name: StopMoving found its own cell blocked
	bool unknown_bool_6DD = false;       // +0x6DD  YRpp's name
	int unknown_6E0 = 0;                 // +0x6E0  YRpp's name
	bool unknown_bool_6E4 = false;       // +0x6E4  (?) vt_entry_54C starts the Deploy sequence when it is set (YRpp: ShouldDeploy)
	int unknown_int_6E8 = 0;             // +0x6E8  YRpp's name: 1 while an amphibious infantry was last seen on land, 0 in the water
};
