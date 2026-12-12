#pragma once

#include "foot/footclass.h"

class AircraftTypeClass;
class CCINIClass;

// IFlyControl ({820F501C-4F39-11D2-9B70-00104B972FE8}), what the aircraft
// locomotor asks the aircraft: AircraftClass's base at +0x6C0 (vtable
// 0x7E2250). Every slot is __stdcall with the interface pointer for `this`
// (OPENYR_SYSTEM_CALL); YRpp's names.
struct OPENYR_NOVTABLE IFlyControl : public COM::IUnknown
{
	virtual int OPENYR_SYSTEM_CALL Landing_Altitude() = 0;  // +0x0C
	virtual int OPENYR_SYSTEM_CALL Landing_Direction() = 0; // +0x10
	virtual long OPENYR_SYSTEM_CALL Is_Loaded() = 0;        // +0x14
	virtual long OPENYR_SYSTEM_CALL Is_Strafe() = 0;        // +0x18
	virtual long OPENYR_SYSTEM_CALL Is_Fighter() = 0;       // +0x1C
	virtual long OPENYR_SYSTEM_CALL Is_Locked() = 0;        // +0x20
};

// An aircraft (YRpp AircraftClass.h): a FootClass (0x6C0 bytes), the
// IFlyControl interface at +0x6C0, then the flight state. The vtable at
// 0x7E22A4 has FootClass's 341 slots. Slots whose bodies are not converted
// are pure (docs/PLAN.md, wave 4a) or, when no base declares them yet,
// listed in docs/PLAN.md.
class AircraftClass : public FootClass, public IFlyControl
{
public:
	// 0x41C180: mov eax, 2.
	// gamemd 0x41C180 AircraftClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Aircraft; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x6D8).
	// gamemd 0x41C170 AircraftClass::Size() const
	int Size() const override { return 0x6D8; }

	// Slot 0 (+0x00), IUnknown: AbstractClass's answer when that succeeds;
	// otherwise the interface at +0x6C0 for IFlyControl with one more
	// reference. Quirk kept: any other id
	// the base refused still counts a reference and answers 0 (S_OK) with
	// `*out` null. Without `out` the original writes through null when
	// asked for IFlyControl; E_POINTER here, and the quirk's counted S_OK
	// for the other ids.
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override;

	// Slots 1 and 2 (+0x04, +0x08), IUnknown: AircraftClass's own entries
	// forward to AbstractClass's (which count nothing and answer 1).
	unsigned long OPENYR_SYSTEM_CALL AddRef() override;
	unsigned long OPENYR_SYSTEM_CALL Release() override;

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 23 (+0x5C): one logic frame of an aircraft. The lock drops
	// outside Attack, ParadropOverfly and the spy plane missions; the
	// temporal weapon warping it runs its frame; while warped out or
	// phasing in a ChronoSparkle1 every 24th frame, the locomotor runs
	// when phasing in (or warped out while immobilized), and phasing in
	// under a temporal weapon or warped out it only loses its target and
	// destination. Otherwise a target in the air, or a cloaked techno its
	// owner can neither overpower nor sense, is dropped; FootClass's frame
	// runs; a sinking aircraft goes down 5 leptons a frame (destroyed and
	// removed 400 under the ground) with a Wake spark every 4th frame;
	// the Trailer every SpawnDelay frames; one off the usable area (not
	// FlyBy or FlyBack) or off the map that is leaving the map is
	// removed; an invalid-cell destination or target is let go (idle);
	// the queued mission starts when ready; a spent round is taken off
	// once the attack is over; SGRYSMK1 smoke below ConditionRed in the
	// air; a Carryall's cargo takes its facing and position. As in the
	// executable, a missing locomotor raises E_POINTER, a SpawnDelay of 0
	// divides by zero and a missing SGRYSMK1 type reads the word before
	// AnimTypeClass's array; FIX AircraftUpdateNoLocomotor,
	// AircraftTrailerNoDelay and AircraftSmokeNoType in the body process
	// nothing, leave no trailer and make an untyped animation instead.
	void Update() override;

	// Slot 69 (+0x114), YRpp DrawIt (aircraft/aircraftdraw.cpp). Under fog
	// of war (a window, not Armageddon mode) an aircraft whose heading
	// (with its own height) and position are both fogged and which the
	// player does not control is not drawn (MapClass::IsLocationFogged
	// answers false, so never). The point is `location` moved by the
	// locomotor's draw point; a Carryall's first passenger is drawn there
	// first (slot 69). A voxel type (Voxel, a body) draws its shadow
	// (FootClass::DrawLocomotorShadow, unless sinking) at the screen point
	// of the ground under it moved by the locomotor's shadow point (added
	// once more there, kept), through the shadow matrix keyed by the
	// motion frame (the stage WalkedFramesSoFar modulo the frame count of
	// the type the player sees), set for the moment at a bridge's height
	// over a bridge head (else on the ground) and not standing still;
	// then the aircraft is selectable at the point and drawn (slot 324)
	// with the draw matrix at the cell's light plus ExtraAircraftLight
	// plus the height over twice a level times the ambient level (the ion
	// storm's or the normal lighting's). FootClass's DrawIt ends it.
	// As in the executable, a missing locomotor raises E_POINTER, a null
	// disguise and missing motion data are read through and a frame count
	// of 0 divides; FIX AircraftDrawNoLocomotor, AircraftDrawNoDisguise and
	// AircraftDrawNoMotion in the body draw nothing, take the own type and
	// take motion frame 0 instead.
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override;

	// Slot 101 (+0x194): on a run (Retreat, the paradrop and spy plane
	// missions) without an airstrike every message answers AnswerInvalid.
	// Otherwise FootClass's answer (0x4D8FB0), except: NotifyUnloaded, to
	// a Carryall moving while tethered, is refused (AnswerNegative) from
	// its first passenger or its destination. RequestLoading with room
	// aboard: FootClass's body runs, and a stopped aircraft starts its
	// unload timer (DeployTime), asks `from` whether it moves
	// (QueryMoving) and, answered, tells it to move to the aircraft
	// (RequestMoveTo with the aircraft as data; refused: NotifyUnlink),
	// the first link then deselected; always AnswerPositive.
	// QueryCanEnter: AnswerInvalid without passenger room or from someone
	// not allied, else AnswerNegative when full, AnswerPositive with room.
	// RequestMoveTo: FootClass's body, then Enter to a building that
	// answers QueryCanEnter (refused: AnswerNegative) or Move to anything
	// else, the destination the data, the mission started; AnswerPositive.
	// QueryMoving: FootClass's body; AnswerPositive when stopped, without
	// a destination, or for an AirportBound aircraft over its destination
	// cell, else AnswerNegative. RequestCompleteEnter: the unload timer
	// starts the other way when full; a Civilian infantry that is not a
	// Technician sends the aircraft away (no target, no destination,
	// Retreat); answer 5 (FootClass's body is not run). NotifyLeave: Move
	// to a spot near a dock and unlink, then FootClass's answer.
	// QueryReadiness: AnswerNegative with a target or ammunition short of
	// full, else AnswerPositive; QueryDone the same without the target
	// test. RequestReload: AnswerPositive with a target and at least half
	// the ammunition, else FootClass's answer.
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data) override;

	// Slot 28 (+0x70): nothing for an aircraft that is not the player's;
	// else FootClass's answer, with Attack turned None when weapon 0 has
	// no weapon type.
	int MouseOverCell(CellStruct const * cell, bool checkFog, bool ignoreForce) const override;

	// Slot 29 (+0x74): FootClass's answer (ToggleSelect as it is), then:
	// GuardArea is None for an AirportBound type. A Carryall of the
	// player's that carries nothing offers Tote at an allied vehicle
	// (Select or None before; a techno whose house is no ally of the
	// aircraft's does not count). Otherwise None asks the aircraft's own
	// slot 28 at the object's cell (no fog check), Self_Deploy needs
	// passengers and Attack a weapon type in weapon 0 (or None). Select
	// at a UnitRepair building of the player's aircraft is Enter when the
	// type docks there, the building has a free radio link, no passenger
	// and answers QueryCanEnter positively, else NoEnter. Tote is None
	// over a cell with a WeaponsFactory (the object's cell, unless it is
	// 0x889E68's). NoMove at a disguised object with no disguise house
	// that looks like an overlay type is Move; Attack at an Immune
	// object's type is NoMove. A null object and a null disguise are read
	// through, as in the executable (FIX AircraftMouseNoObject and
	// AircraftMouseNoDisguise in the body answer FootClass's answer and
	// take no overlay type).
	int MouseOverObject(ObjectClass const * object, bool ignoreForce) const override;

	// Slot 81 (+0x144): `action` is not read; the aircraft asks its own
	// MouseOverObject (slot 29) for `target`. Tote is a Move to the
	// object, Enter an Enter of it, Self_Deploy an Unload (each
	// ClickedMission, slot 222, its answer returned; the object in the
	// cell parameter), NoMove nothing (false); anything else FootClass's
	// body with that action (aircraft/aircraftclick.cpp).
	bool ObjectClickedAction(int action, ObjectClass * target, bool unknown) override;

	// Slot 80 (+0x140): FootClass's body with the same arguments.
	bool CellClickedAction(int action, CellStruct * cell, CellStruct * cell2, bool unknown) override;

	// Slot 30 (+0x78): AircraftClass's own copy of FootClass's body, the
	// locomotor's layer; Ground without a locomotor, where the original
	// raises a COM error.
	Layer InWhichLayer() const override;

	// Slot 32 (+0x80): a jump through slot 20: an aircraft is "strange"
	// while it rests on the ground.
	// gamemd 0x41B910 AircraftClass::IsStrange() const
	bool IsStrange() const override { return IsOnFloor(); }

	// Slot 34 (+0x88). 0x41C200 is vtable-only: mov eax, [ecx+0x6C4].
	ObjectTypeClass * GetType() const override;

	// Slot 36 (+0x90). 0x41C1D0 is vtable-only: the type's UIName.
	WideChar const * GetUIName() const override;

	// Slots 122 and 124 (+0x1E8, +0x1F0): MissionClass's bodies, except
	// that an aircraft on a Retreat, a paradrop or a spy plane run (Retreat,
	// ParadropApproach, ParadropOverfly, SpyplaneApproach, SpyplaneOverfly)
	// without an Airstrike takes only another of those five.
	void QueueMission(Mission mission, bool start) override;
	void ForceMission(Mission mission) override;

	// (?) Whether `mission` suits the aircraft: one of the five run
	// missions (Retreat, ParadropApproach, ParadropOverfly,
	// SpyplaneApproach, SpyplaneOverfly) only with an Airstrike (+0x294),
	// any other always. A switch over the mission less 4 through a byte
	// table (0x414A58, 28 entries) and a table of two case addresses
	// (0x414A50), both in .text after the code. Nothing calls it
	// (0x414A20, before Mission_Hunt). Named by behavior.
	bool MissionSuits(Mission mission) const;

	// Slots 20 and 21 (+0x50, +0x54): ObjectClass's bodies, except for the
	// two missile types of the rules (V3Rocket and DMisl): those are in the
	// air while their locomotor moves (ILocomotion slot 32) and on the floor
	// when it does not.
	bool IsOnFloor() const override;
	bool IsInAir() const override;

	// Slot 222 (+0x378): TechnoClass's body, called (0x417CA0 pushes the
	// four arguments again and calls 0x6FFBE0).
	bool ClickedMission(Mission mission, AbstractClass * target, AbstractClass * targetCell, AbstractClass * nearestCell) override;

	// IFlyControl (the interface at +0x6C0, vtable 0x7E2250; reached through
	// QueryInterface): what the aircraft locomotor asks the aircraft. The
	// aircraft's own calls go through the interface's vtable too.
	//
	// Slot 3: 100 for a Carryall that carries something or is in radio
	// contact, else 0; but 0 for an empty Carryall entering (Enter) the
	// building it is in contact with when that is a UnitRepair or Helipad
	// building.
	int OPENYR_SYSTEM_CALL Landing_Altitude() override;
	// Slot 4: the facing to land at, one of eight (the direction word's
	// top three bits, rounded): the first radio contact's PrimaryFacing,
	// else (carrying someone) the aircraft's own SecondaryFacing, else the
	// rules' PoseDir as it stands.
	int OPENYR_SYSTEM_CALL Landing_Direction() override;
	// Slot 5: carrying someone.
	long OPENYR_SYSTEM_CALL Is_Loaded() override;
	// Slot 6: weapon 0 exists and its projectile turns at most 1 (ROT) and
	// is not Inviso.
	long OPENYR_SYSTEM_CALL Is_Strafe() override;
	// Slot 7: the type's Fighter.
	long OPENYR_SYSTEM_CALL Is_Fighter() override;
	// Slot 8: IsLocked (the byte as it stands).
	long OPENYR_SYSTEM_CALL Is_Locked() override;

	// (?) Slot 311 (+0x4DC), YRpp FootClass::IsLeavingMap: an aircraft
	// without a target, or on SpyplaneOverfly, that is in the playfield and
	// not on a paradrop run (slot 97) leaves the map when its team moves off
	// the map, or without a team when it was Spawned.
	bool IsLeavingMap() const override;

	// Slot 138 (+0x228): an aircraft out of ammunition leaves its team and
	// goes idle (slot 289), back in Rate * 900 frames (the mission's
	// control) plus 0 to 2; otherwise without a target it looks for one
	// (GreatestThreat with 0x40 first in a multiplayer game, then with 0;
	// SetTarget), goes idle when it finds none, and with one queues Attack.
	// The answer then is 1.
	int Mission_Hunt() override;

	// Slot 136 (+0x220): at its type's flight level the aircraft goes idle
	// unless it is in a team (answer 1). Otherwise an armed aircraft out of
	// ammunition and without a radio link goes idle and carries on; with a
	// target it queues Attack (1), without one FootClass's area guard
	// (0x4D6AA0) answers.
	int Mission_AreaGuard() override;

	// Slot 135 (+0x21C): at its type's flight level a team aircraft with
	// a destination queues Move, not landing (answer Rate x 900); an
	// armed one idles, not landing, an unarmed one heads for the cell
	// under it and queues Move (1). Elsewhere an armed aircraft short of
	// ammunition (see RearmOnlyWhenEmpty, RearmBelowHalf) without a radio
	// contact docks at the nearest building of its type's Dock list
	// (Enter, no target; 1); below half its rounds on a UnitReload pad it
	// waits (1); with a target it queues Attack (1); unarmed, or on the
	// ground without a contact, 45. A computer player's aircraft then
	// attacks the house's nearest enemy vehicle around it
	// (HouseClass::Nearest_Enemy_Unit); a human player's not in the air answers Rate x 900 plus 0
	// to 2, everything else FootClass's guard (0x4D5070).
	int Mission_Guard() override;

	// (?) 0x889ECC and 0x889ECD: flags no code of the executable writes
	// (zero in its image), read by Mission_Guard only: with the first an
	// aircraft rearms only when out of rounds, with the second below half
	// its type's Ammo, with neither below its type's Ammo. Named by
	// behavior.
	static bool RearmOnlyWhenEmpty;
	static bool RearmBelowHalf;

	// Slot 152 (+0x260): without a target the aircraft drops its
	// destination and queues Retreat; without a destination it heads for
	// the target; within ParadropRadius of the target it queues
	// ParadropOverfly and has one paradrop fewer left. Always 3.
	int Mission_ParaDropApproach() override;
	// Slot 153 (+0x264): the aircraft is locked meanwhile. With a target
	// and passengers within ParadropRadius of it, one paratrooper jumps
	// while the aircraft is inside the usable area (Drop_Paratrooper).
	// Farther, it approaches again (ParadropApproach queued) while it has
	// paradrops left. Otherwise, or without a target or passengers, it
	// drops its target and destination and queues Retreat. Always 5.
	int Mission_ParaDropOverfly() override;

	// Slot 143 (+0x23C): putting the passengers down, by MissionStatus:
	// 0, on the way: landed (height 0, no pitch, on its destination's
	// coordinates when it has one) goes to 3. In the air with no destination
	// a Dropship heads for a dock of its type's Dock list
	// (TryNearestDockBuilding) or else a spot near one (Nearby_Dock_Spot);
	// any other without a destination goes to 2. With a destination where
	// it may not land (FootClass slot 340) it goes to 1 at its type's
	// flight level, else to 4; where it may, it heads for a landing spot
	// (Good_Landing_Spot) at the waypoint of the first passenger's team's
	// type, or else at waypoint 700 of the scenario, which its own team
	// then gets as its mission target. 1, landing: no longer moving goes to
	// 2, a destination it may no longer land on back to 0. 2: no longer
	// moving goes to 3 (answer 1). 3, on the ground (not tethered): with no
	// passengers it goes idle; a Carryall sets its cargo down
	// (Drop_Off_Cargo, the aircraft lifted off its cells meanwhile);
	// otherwise the first passenger is let out (KickOutUnit, with the
	// aircraft off its cell meanwhile; let out, it is no longer on a
	// Carryall) and, off a Carryall and in a team, joins the aircraft's
	// team; with none left the aircraft goes idle. 4: back to 0 (answer 1). Otherwise the answer is the mission's
	// Rate times 900 frames plus 0 to 2.
	int Mission_Unload() override;

	// Slot 140 (+0x230): without a destination the aircraft heads for a
	// cell on its house's starting edge (the house's edge, GetEdge, when
	// that is not 0..3) picked for a Winged object; with none found it
	// stays put. With a destination that is the cell under it, it has none
	// any more. Always 3.
	int Mission_Retreat() override;
	// Slot 155 (+0x26C): without a target the aircraft drops its
	// destination and queues Retreat; without a destination it heads for
	// the target; within its first weapon's Range of the target its sight
	// is taken back and given anew with the weapon's Damage as the range,
	// the area around it redrawn, and the Rules' SpyPlaneCamera sound
	// plays where it is. Then, within 0x300 leptons of the target (none counts
	// as 0), it queues SpyplaneOverfly, is locked, and heads for a cell on
	// the edge opposite its house's. The answer is the Rules'
	// SpyPlaneCameraFrames.
	int Mission_SpyPlaneApproach() override;
	// Slot 156 (+0x270): within its first weapon's Range of the target
	// (none counts as 0) its sight is taken back and given anew with the
	// weapon's Damage as the range, the area around it redrawn; without a
	// destination it heads for a cell on the edge opposite its house's.
	// Always 3.
	int Mission_SpyPlaneOverfly() override;
	// Slot 151 (+0x25C), Mission_Patrol: unknown_bool_430 is set, then by
	// MissionStatus. 0: without a destination the aircraft idles
	// (EnterIdleMode(false, true)); with one it heads for a good landing
	// spot there (Good_Landing_Spot; slot 288 with true), its team is told
	// the destination as its mission target, and it goes to 1; either way
	// the answer is the mission control's Rate x 900 (x87, truncated) plus
	// 0 to 2 (the scenario's generator), as for an unknown status. 1:
	// without a destination it idles; with one the locomotor moves to the
	// destination's slot 19 coordinates, then 2. 3: it idles. 2: out of
	// ammunition it docks (slot 330 with the type's Dock list; when one
	// answers, slot 125 Enter with it, then 0); with ammunition (also
	// after no dock, as long as there is ammunition) the greatest threat
	// of kind 2 from where it is (slot 241), when it is an object, is
	// attacked (slot 125 Attack, then 0). On a planning path, with no
	// destination or one within 256 leptons (in X and Y; the game's square
	// root, truncated), the next waypoint is clicked. Then: not moving
	// (ILocomotion slot 4): 3; else with a destination whose cell (slot 19,
	// divided by 256 toward zero) is no free landing spot
	// (Is_Landing_Spot_Free, the aircraft counted): 0; else 4. 4: not
	// moving: 3; a destination's cell no free landing spot: 0. The answer
	// is 1 but for statuses 0 and unknown ones. As in the executable, a
	// missing locomotor raises a COM error and a missing planning path is
	// called into; FIX AircraftPatrolNoLocomotor and AircraftPatrolNoPath in
	// the body count it as not moving (not told to move) and do nothing.
	int Mission_Patrol() override;

	// Slot 132 (+0x210), Mission_Attack: the attack run, by MissionStatus
	// (the fire error is GetFireError with the selected weapon and range
	// checked; "strafing" is IFlyControl Is_Strafe, "a fighter" Is_Fighter;
	// "the delay" is the mission control's Rate x 900, truncated, plus 0 to
	// 2 from the scenario's generator; "shuffle" is 1 with the Rules'
	// CurleyShuffle, else 4). 0: unlocked; 1 with a target, else 10;
	// answers 1. 1: unlocked, a shot owed (ShouldLoseAmmo) is taken from
	// Ammo; without a target or ammunition 10, else it heads for
	// FindFireLocation (slot 288 with true) and goes to 3 with a
	// destination, 10 without; the delay. 3: as 1 for the owed shot and
	// the lock; without a target or ammunition 10 (answers 1). Strafing,
	// nearer the target than the first weapon's Range: 4; farther: it
	// heads for the target. Not strafing: a fighter, or a locomotor not
	// moving (ILocomotion slot 32), 4. Then without a destination 1;
	// within 0x200 leptons of it the second facing turns to the target,
	// and within 0x10 it is 4 with no destination; farther the second
	// facing turns from its first weapon's FLH toward the destination.
	// 4: without a target or ammunition 10; not strafing, both facings
	// turn to the target. OK: a shot owed, the weapon's Burst shots fired
	// (slot 243), what stands in the target's cell scattered
	// (ScatterContent from where the aircraft is); strafing it is locked
	// and 6, a fighter locked and 1 (10 without ammunition), both
	// answering the first weapon's ROF; else 5. FACING: without
	// ammunition 10; close enough (slot 235) and not strafing, 4 for a
	// fighter, else shuffle; otherwise 1; answers 45 strafing. REARM:
	// nothing. CLOAKED: it uncloaks (slot 279). Others: without
	// ammunition 10; not strafing 5. These answer 1. 5: without a target
	// 10 (answers 1); both facings turn to the target. OK: one shot and
	// the scatter, then 10 without ammunition, else shuffle. FACING: as
	// in 4 without the fighter's case (45 strafing). REARM: nothing.
	// CLOAKED: it uncloaks. Others: without ammunition 10, else shuffle
	// when close enough, else 1. The delay. 6, 7, 8: without a target 10;
	// OK, FACING, RANGE (first heading for the target) and CLOAKED: one
	// shot, the scatter, it heads for the target and goes on to the next
	// step, answering the first weapon's ROF. 9: the same without heading
	// for the target, then 3, answering the first weapon's Range plus
	// 0x400 over the type's Speed. Other errors in 6 to 9: without
	// ammunition 10 and unlocked; answers 1. 10: unlocked, a shot owed
	// taken (not below 0); with ammunition and a target 1 (answers 1);
	// out of ammunition a spawned aircraft, or one of a human house,
	// drops its target. Then it heads for a cell on its house's edge
	// (MapClass::PickCellOnEdge), and with an air strike and ammunition
	// queues Retreat, else idles (EnterIdleMode(false, true));
	// IsReturningFromAttackRun is set; answers 1. 2 and unknown steps:
	// the delay. As in the executable, a missing locomotor raises a COM
	// error and a type of Speed 0 divides by zero in 9; FIX
	// AircraftAttackNoLocomotor and AircraftAttackNoSpeed in the body count
	// it as not moving and answer 1 instead.
	int Mission_Attack() override;

	// Slot 139 (+0x22C), Mission_Move. A Carryall's type hands over to
	// Mission_Move_Carryall. Otherwise by MissionStatus. 0: without a
	// destination the aircraft idles (EnterIdleMode(false, true)); with
	// one it heads for a good landing spot there (Good_Landing_Spot; slot
	// 288 with true) and goes to 1; either way the answer is the mission
	// control's Rate x 900 (x87, truncated) plus 0 to 2 (the scenario's
	// generator), as for an unknown status. 1: without a destination it
	// idles; with one the locomotor moves to the destination's slot 19
	// coordinates, then 2. 2: on a planning path, with no destination or
	// one less than 256 leptons away in X and Y (Math::Length of the
	// difference with Z 0), the next waypoint is clicked; then not moving
	// (ILocomotion slot 4): 3; a destination whose cell (slot 19, divided
	// by 256 toward zero) is the aircraft's own (slot 110): 3; one whose
	// cell is no free landing spot (Is_Landing_Spot_Free, the aircraft
	// counted): 0; else 4. 3: idles once the locomotor stops. 4: as 2
	// without the planning path and the last step (it stays 4). The
	// answer is 1 but for statuses 0 and unknown ones. As in the
	// executable, a missing locomotor raises a COM error and a missing
	// planning path is called into; FIX AircraftMoveNoLocomotor and
	// AircraftMoveNoPath in the body count it as not moving (not told to
	// move) and do nothing instead.
	int Mission_Move() override;

	// (?) Mission_Move of a Carryall (the log lines name it
	// Do_MISSION_MOVE_Carryall), by MissionStatus. 0 (VALIDATE_LZ):
	// without a destination it idles. With one that is a techno, while
	// nothing is on board, the aircraft's house allied to it and (a techno
	// flag set) its house allied to the aircraft: a vehicle is asked by
	// radio (any other first contact dropped, NotifyUnlink): RequestLink
	// then QueryCanTote; when either is not answered AnswerPositive the
	// aircraft gives up (after RequestLink: no destination; after
	// QueryCanTote: NotifyUnlink to its contact) and idles; otherwise
	// NotifyBeginLoad. Then it heads for a good landing spot at the
	// destination (slot 288 with true), its team is told the destination
	// as its mission target, and 1. Statuses 0 and unknown ones answer the
	// mission control's Rate x 900 plus 0 to 2. 1: as Mission_Move's 1.
	// 2 (FLY_TO_LZ): a destination other than a cell that is not the
	// first radio contact: 0 ("Lost contact"); a cell destination whose
	// landing zone is not clear (slot 340): 0. When the locomotor's status
	// (ILocomotion slot 36) is 1, a vehicle destination standing on
	// another cell than the aircraft's (both by their Location, toward
	// zero) gives 0 ("Target moved"), else IsCarryallNotLanding is
	// cleared. Then not moving: 3. 3 (LAND): with cargo on board, waiting
	// for a techno to enter (QueueUpToEnter) sets IsCarryallNotLanding;
	// otherwise the cargo is set down (Drop_Off_Cargo between Mark Up and
	// Mark Down) and 0. With no cargo it is picked up: lifted (Mark Up),
	// the unit of the aircraft's cell (on the bridge when the cell is a
	// bridge head), if it is the first radio contact and answers
	// QueryMoving with AnswerPositive, is limboed, taken off the bridge,
	// marked as on a Carryall and added to the passengers; otherwise 0.
	// Then NotifyUnlink, Mark Down, IsCarryallNotLanding set, idle. The
	// answer is 1 but for statuses 0 and unknown ones. A missing
	// locomotor raises a COM error, as in the executable (FIX
	// AircraftMoveNoLocomotor in the body: not moving, status 0, not told
	// to move). Named by behavior.
	int Mission_Move_Carryall();

	// MissionClass slot 144 (+0x240), Mission_Enter: an airport-bound
	// aircraft on the ground whose destination is not the building under
	// it heads for it (DockNowHeadingTo the destination when a building),
	// lets its radio contact go and starts Move; 1. In the air a building
	// destination becomes DockNowHeadingTo. With no destination, off the
	// ground, refused loading by the contact and nobody queued to enter
	// (TechnoClass::ApproachQueued): idle, 1. Then by MissionStatus: 0
	// becomes 6; 0 to 5 set IsCarryallNotLanding, 1. 6: an airport-bound
	// one in the air asks its contact for loading; with a contact the
	// answer is 3, and 7 follows when the locomotor's status (slot 36) is
	// 1 or an airport-bound one is on the ground (IsCarryallNotLanding
	// cleared); without one and nobody queued, status 1 gives 7, and no
	// queued mission drops the destination and idles; 1. 7: status 1
	// steps at most 5 leptons in X and Y toward the destination (a
	// building's dock); 1. Otherwise RequestCompleteEnter: unknown_5 puts
	// the aircraft into the contact's passengers (after Limbo); a refusal
	// idles; granted, a Carryall with cargo lets the contact go and its
	// cargo asks the contact for a link (set down here when granted, else
	// a spot near a dock), then Move; any other queues Guard; 1. The
	// answer is 1 for statuses above 7. A missing locomotor raises a COM
	// error, as in the executable (FIX AircraftEnterNoLocomotor in the body
	// gives it status 0).
	int Mission_Enter() override;

	// (?) A Carryall's cargo set down (the log line says "Dropping off
	// cargo"): the first passenger, at the aircraft's place on the ground
	// (on a bridge there: on the bridge), gets a new locomotor of its
	// type's class and is unlimboed facing north; when that fails it is
	// put back on board. Put down, it is no longer on a Carryall, its sight
	// is taken back and given anew, the map is revealed around the aircraft
	// by its sight, the aircraft's radio contact with it is ended
	// (RequestUntether, NotifyUnlink) and the aircraft heads for a nearby
	// cell (TechnoClass::NearbyLocation), or nowhere without one. Named by
	// behavior.
	void Drop_Off_Cargo();
	// (?) One paratrooper jumps: the first passenger, half a cell to the
	// left or right of the aircraft's facing (by the parity of the
	// ammunition left, which drops by one), on a free infantry spot of the
	// cell there at the aircraft's height, by parachute (slot 58). Then the
	// ChuteSound plays, the trooper leaves the aircraft's team, the
	// aircraft has 5 paradrops again and its rearm timer starts now. When
	// the cell is taken, no spot is free or the parachute fails, the
	// trooper is back on board, undiscovered (slot 71), and the ammunition
	// as it was. Named by behavior.
	void Drop_Paratrooper();
	// Where to fire at `target` from (YRpp's name): none without a target;
	// the target itself for a strafing aircraft (IFlyControl slot 6).
	// Otherwise rings around the target, from the weapon's range (weapon
	// 0, slot 90) less a cell inward by a cell while more than a cell,
	// each tried at 16 directions: a cell inside the usable area (with the
	// level check) that is free to land on (Is_Landing_Spot_Free, the
	// aircraft counted) and, in a campaign, for an aircraft that is not
	// Spawned, has AltFlags bit 0x10. The first ring with such cells gives
	// the one nearest (in X and Y) the destination of a moving target
	// (a foot with one), or else the aircraft, and the one that was best
	// before it; even odds pick between those two (the scenario's
	// generator; the best alone when there is only one). None found:
	// none.
	AbstractClass * FindFireLocation(AbstractClass * target);

	// The scenario's [Aircraft] section, one aircraft a line: house, type,
	// health in 256ths, cell (x,y, or one packed number before
	// NewINIFormat 4), facing in 256ths, mission, tag, veterancy, group and
	// the two recruitable flags, comma separated. ReadINI makes an aircraft
	// of each line with a known house and type (unlimboed at the cell's
	// center; one that cannot be is deleted), its health the fraction of
	// its Strength (full within 3, at least 1), and starts its mission at
	// once. WriteINI replaces the section with every living aircraft on
	// the map, keyed by its position in Array.
	static void ReadINI(CCINIClass * ini);
	static void WriteINI(CCINIClass * ini);

	// Slot 64 (+0x100): `techno` (the passenger leaving) is put down next to
	// the aircraft, in the first of eight neighbouring cells (in the order
	// of the table at 0x817A58) it can take (slot 107 answers 0), facing
	// that way; when it is placed it queues Move to the cell (0, 0) (the
	// destination cell is never filled in: quirk kept), and when the
	// aircraft's link request (RequestLink) is answered positively the
	// aircraft asks its first link to unload. `cell` is not read. 1 when
	// placed, else 0.
	int KickOutUnit(TechnoClass * techno, CellStruct cell) override;

	// Slot 72 (+0x120): reveals the map around the aircraft: on the ground
	// one cell, in the air its type's Sight (twice, the second pass with
	// the increase flag), passing both arguments' low bytes on. An aircraft
	// in the air without Sight lifts the fog only (with FogOfWar on), by
	// the rules' AircraftFogReveal, checking heights while below half the
	// rules' FlightLevel.
	void See(unsigned unknown1, unsigned unknown2) override;

	// Slot 107 (+0x1AC): 0 (free) or 7 (no). A team aircraft moving off
	// the map may fly anywhere off the usable area. The cell's first
	// object, when it is a techno of a house not allied with the aircraft's
	// that is cloaked, or any while the scenario is loading, or an
	// Invisible building, does not block it; otherwise the cell must be
	// clear for a Winged mover. In a campaign the player's aircraft, unless
	// Spawned, does not enter a shrouded cell.
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override;

	// Slot 240 (+0x3C0): TechnoClass's answer, when that is 0 (OK): 1 (AMMO)
	// for an aircraft that had passengers and has none left; then, unless
	// it is a Fighter (IFlyControl slot 7), 2 (FACING) when its body
	// (SecondaryFacing) is more than 0x800 off the direction to `target`.
	int GetFireError(AbstractClass * target, int weaponIndex, bool checkRange) override;

	// Slot 243 (+0x3CC): an aircraft with passengers drops one
	// (Drop_Paratrooper) and fires nothing. Otherwise TechnoClass's shot;
	// a straight projectile (ROT 0) flies level along the body
	// (SecondaryFacing) at the apparent speed, one of ROT 1 straight at
	// the target at weapon 0's Speed. When the player's aircraft fires
	// from near a shrouded place, or at one, the ground around it is
	// revealed (AttackingAircraftSightRange). A kamikaze goes away
	// (UnInit) after the shot, made or not.
	BulletClass * Fire(AbstractClass * target, int weaponIndex) override;

	// The destructor and, in the vtable (slot 8), its deleting variant:
	// during a game (Game::IsActive) an aircraft with a type tells its
	// owner to recheck the tech tree when the type became temporarily
	// unbuildable, kills its passengers, leaves its team, is no longer
	// tracked by the owner and leaves the map (FootClass::Limbo); its type
	// is then cleared. Always: it is announced gone, leaves Array and the
	// target index, and is no longer alive. FootClass's destructor follows.
	~AircraftClass() override;

	// Slot 123 (+0x1EC): starting the queued mission drops the lock, except
	// on a spy plane's approach; then MissionClass's body.
	bool NextMission() override;

	// Slot 128 (+0x200): never during Sticky or Rescue, and a locked
	// aircraft only on a spy plane's approach; otherwise the flag at +0x6D4
	// answers (YRpp names it IsCarryallNotLanding).
	bool ReadyToNextMission() const override;

	// Slot 125 (+0x1F4): during a run (Retreat, the paradrop and spy plane
	// missions) without an airstrike only another run overrides the
	// mission; otherwise FootClass's body.
	void Override_Mission(Mission mission, AbstractClass * target, AbstractClass * destination) override;

	// Slot 193 (+0x304): looks for a cell next to the aircraft for
	// `object`, the eight neighbours of the aircraft's cell tried south
	// first (S, SW, SE, W, E, NW, NE, N; the table at 0x817A78). Each one
	// tried is written to `cell`; the search stops on a legal cell that is
	// the object's own or clear to move to (speed type 0, any zone and
	// level, on a bridge). `cell` starts as the empty cell, and with none
	// found holds the last one tried. Always answers 0. A null object is
	// asked through, as in the executable (FIX AircraftNeighbourNoObject in
	// the body skips the own-cell test).
	int vt_entry_304(ObjectClass * object, CellStruct * cell) override;

	// Slot 93 (+0x174): when the current mission's control allows
	// scattering, the aircraft enters idle mode (slot 289); the three
	// arguments are not read.
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override;

	// Slot 288 (+0x480): FootClass's body (0x4D94B0) with what is left of
	// `destination`; none for no destination or one in the air. Entering
	// (Enter current or queued) a building: without radio contact, a
	// building with no free link for the aircraft becomes the archive
	// target; a Helipad then sends the aircraft to the nearest dock of its
	// type's Dock list (Enter when it answers QueryCanEnter and is linked,
	// else Move to a spot near a dock; mission queued and started when
	// ready), and a UnitRepair building is queued up to enter (no
	// destination). With a free link the aircraft asks to load
	// (RequestLoading) and unlinks when refused; a UnitRepair or UnitReload
	// building then gives no destination and is the archive target, the
	// destination (or old Destination for those) otherwise. In contact, a
	// building with no free link becomes the archive target; one it is not
	// linked to is asked through the first link (RequestLoading): answered,
	// nothing more happens (not even FootClass's body). Last, on a cell
	// that is not a bridge head, the first other building there that is a
	// UnitRepair or UnitReload pad powers the locomotor on (unless the owner
	// keeps ion-sensitive units offline) and is unlinked when it is the
	// first link and not the destination.
	void SetDestination(AbstractClass * destination, bool unknown) override;

	// Slot 289 (+0x484): an overridden mission is reverted (a reverted
	// Patrol starts over, unlocked) and the answer is false; so is a run
	// (Retreat, paradrop or spy plane missions) without an airstrike, and a
	// queued paradrop or spy plane approach is started instead. Otherwise
	// FootClass's body answers, and the aircraft picks a mission: on the
	// ground (layer, landing altitude, or a MissileSpawn type) a Spawned
	// one unloads its passengers or retreats, any other stays put guarding
	// (Area_Guard for an armed computer aircraft out of a team); in the
	// air it unloads or moves near a dock with passengers, otherwise it may
	// leave its team, hunts or retreats when Spawned, keeps attacking, or
	// heads for a dock (Enter when linked; an AirportBound aircraft without
	// one crashes and answers false). An armed aircraft out of ammunition
	// and without a link heads for a dock too; any link means Enter. The
	// mission is queued and started when ready.
	bool EnterIdleMode(bool initial, bool unused) override;

	// Slots 170 and 194 (+0x2A8, +0x308): both answer the secondary facing
	// (the body's facing in flight), two identical bodies.
	DirStruct * TurretFacing(DirStruct * buffer) const override;
	DirStruct * GetRealFacing(DirStruct * buffer) const override;

	// Slot 228 (+0x390): a lone ret; an aircraft's ammunition is not spent
	// here (TechnoClass's body takes one round).
	// gamemd 0x41B900 AircraftClass::DecreaseAmmo()
	void DecreaseAmmo() override {}

	// Slot 268 (+0x430): the flag at +0x6D5 (YRpp names it
	// IsReturningFromAttackRun; TechnoClass's body is 0x705D50).
	// gamemd 0x41B9E0 AircraftClass::IsNotWarpingIn() const
	bool IsNotWarpingIn() const override { return IsReturningFromAttackRun; }

	// Slot 54 (+0xD8): FootClass's Unlimbo at `coords` with the height
	// replaced (not for a MissileSpawn type): the ground's height there
	// for an aircraft that is not Spawned and is put inside the usable
	// map, else the ground's height plus the type's flight level (type
	// slot 47). When that worked: Spawned is set unless the type is
	// Selectable and Landable and its weapon 0 is missing or not a
	// Camera; HasPassengers is set when it carries someone; the
	// SecondaryFacing is turned to `facing` at once; the body animation
	// starts at stage 0 stepping every frame; and the speed is full
	// (slot 337) when the aircraft is exactly at its flight level (slot
	// 114), else zero.
	bool Unlimbo(CoordStruct const & coords, DirType facing) override;

	// Slot 53 (+0xD4): AircraftClass's vtable names FootClass's body
	// (0x4DB260) itself.
	bool Limbo() override { return FootClass::Limbo(); }

	// (?) The one slot of the interface at +0x08 (vtable 0x7E2280, a
	// thiscall on the interface pointer, ret 8; INoticeSink::Receive_Notice).
	// Neither argument is read. Unless a magnetron holds the aircraft
	// (IsAttackedByLocomotor, +0x6AD), false and nothing done. Otherwise
	// it crashes: the damage is its health (CurrentStrengthDamage, Rules
	// +0xF68) or its type's Strength, times FallingDamageMultiplier
	// (+0xF64), truncated, at least 0; two bullets of the rules'
	// DeathWeapon's projectile (unchecked) with C4Warhead, both aimed at
	// the aircraft and fired by whoever manipulates it (BeingManipulatedBy)
	// or else the aircraft itself, at speed 0 and bright, go off: the
	// first on the ground under it (its centre minus its height), the
	// second at its centre (each limboed, detonated, released). Between
	// them the kill is credited (RegisterDestruction to the manipulator,
	// else RegisterKill to ChronoWarpedByHouse, else nobody). Then
	// UnInit (slot 62), and true. Named by behavior.
	bool Receive_Notice(int code, int value) override;

	// Slot 91 (+0x16C): FootClass's answer. When it is NowDead the
	// aircraft is destroyed (slot 238, no killer), one of its type's
	// Explosion animations (picked by the scenario's generator) is made at
	// its target coordinates (slot 41), and an aircraft that does not crash
	// (slot 247, asked with the attacker) is removed (slot 62).
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override;

	// The loading path and the tests: a FootClass without owner or type,
	// the flags below as declared.
	AircraftClass() = default;

	// An aircraft of `type` for `owner` (either may be null): five
	// paradrops left, IsCarryallNotLanding and IsReturningFromAttackRun
	// set; a new unique id; a locomotor of the type's class is made
	// (what the holder held is released first) and linked to the
	// aircraft; Init (below); listed in Array; entered in TargetIndex
	// under its id.
	AircraftClass(AircraftTypeClass * type, HouseClass * owner);

	// Slot 9 (+0x24): TechnoClass's Init; then, with a type: an aircraft
	// of one of the owner's country's VeteranAircraft types starts as a
	// veteran; both facings turn at the type's ROT and the second looks
	// where the first does; the aircraft is put at the type's flight
	// level (slot 115); Ammo is the type's InitialAmmo (its Ammo when
	// that is -1); Health and EstimatedHealth are its Strength. Last the
	// owner counts the aircraft (HouseClass::AddTracking).
	void Init() override;

	// Slot 5 (+0x14): the aircraft leaves TargetIndex under the id it had;
	// FootClass's Load; then the loading constructor (FootClass's, which
	// clears the locomotor holder, and the vtables) and the loaded
	// locomotor put back; the aircraft enters TargetIndex under its loaded
	// id; Type and DockNowHeadingTo go to the swizzle manager. A failed
	// FootClass Load answers at once (the aircraft stays out of the
	// index).
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): FootClass's Save.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 10 (+0x28): FootClass's body; then DockNowHeadingTo and Type
	// are forgotten when they are `object`.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 13 (+0x34): FootClass's sum, then HasPassengers,
	// unknown_bool_6D0, unknown_bool_6D1 and NumParadropsLeft (as an int).
	void ComputeCRC(CRCEngine & crc) const override;

	// The save image: AircraftClass's fields at their offsets (+0x6C0, the
	// IFlyControl vtable, stays zero).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// (?) A place to land at or near `target`: `target` itself for none,
	// while the team moves off the map, when the aircraft may land there
	// (FootClass slot 340) and its cell is free (Is_Landing_Spot_Free,
	// the aircraft not counted), during the scenario's set-up, or when no
	// ring around it offers one. The rings: up to the rules' word at
	// +0x1478 in cells (32 by default), ring r tried at eight directions an
	// eighth of a turn apart from a random start (the scenario's
	// generator), each cell inside the usable area and other than the one
	// tried before it taken when the aircraft may land there and it is
	// free. Named by behavior.
	AbstractClass * Good_Landing_Spot(AbstractClass * target);
	// (?) Whether `cell` is free to land on: always outside the usable
	// area, and for an AirportBound type; a Spawned type refuses the cell
	// of a carrier (a techno with a spawn manager) or of another Spawned
	// one. Otherwise no object on the map (in FootClass::Array, not in
	// limbo; the aircraft itself only with `includeSelf`; a Carryall's
	// unit it is heading for left out) stands on `cell` or heads for it.
	// Named by behavior.
	bool Is_Landing_Spot_Free(CellStruct const & cell, bool includeSelf) const;
	// (?) A cell to wait at near a dock. With docks in the type's Dock list:
	// among the owner's buildings on the map, the nearest (the first dock
	// type's counting at a quarter of its distance) with a free cell near it
	// (NearByLocation, 3 by 3, ground zone); within a cell of it, a free
	// cell beside the aircraft instead (1 by 1, not checked). Otherwise the
	// nearest other aircraft of the house on the map with a free cell near
	// it (1 by 1), and failing that the cell under the aircraft. Named by
	// behavior.
	AbstractClass * Nearby_Dock_Spot();
	// Slot 330 (+0x528), YRpp FootClass::TryNearestDockBuilding (YRpp makes
	// it const, but the aircraft's body writes DockNowHeadingTo). An
	// AirportBound aircraft keeps the dock it heads for while that answers
	// QueryCanEnter (15) with AnswerPositive (slot 158), and otherwise
	// forgets it; then FootClass's search (0x4DF040, its second argument
	// 0 whatever was asked) picks the dock it heads for now, the answer.
	BuildingClass * TryNearestDockBuilding(DynamicVectorClass<BuildingTypeClass *> const * types, int unknown2,
		int unknown3) override;

	// (?) The facing (16 bits) of the elevation of `vector`: atan2 of Z
	// over the horizontal length (sqrt of X squared plus Y squared), less a
	// quarter turn, in facing units, truncated; written into `result`,
	// which is returned. A method of Vector3D<double> in the executable
	// (MERGE: belongs with Vector3D<double>); named by behavior.
	static DirStruct * Pitch_Facing(DirStruct * result, Vector3D<double> const & vector);

	// (?) [AudioVisual] PoseDir of the rules: the facing an aircraft takes
	// on its pad (BuildingClass code asks through this). A free function
	// among AircraftClass's in the executable; named by behavior.
	static int GetPoseDir();

	// All aircraft: the DynamicVectorClass<AircraftClass*> at 0xA8E390
	// (the generated AircraftClass_Array of game/initialvalues.h).
	static DynamicVectorClass<AircraftClass *> & Array; // 0xA8E390

	AircraftTypeClass * Type = nullptr;      // +0x6C4
	bool ShouldLoseAmmo = false;             // +0x6C8
	bool HasPassengers = false;              // +0x6C9  set by Unlimbo for an aircraft that carries someone (YRpp: parachutes)
	bool IsKamikaze = false;                 // +0x6CA  crashing into its target (Kamikaze::Add sets it)
	BuildingClass * DockNowHeadingTo = nullptr; // +0x6CC
	bool unknown_bool_6D0 = false;           // +0x6D0  YRpp's name
	bool unknown_bool_6D1 = false;           // +0x6D1  YRpp's name
	bool IsLocked = false;                   // +0x6D2
	signed char NumParadropsLeft = 0;        // +0x6D3  the constructor sets 5
	bool IsCarryallNotLanding = false;       // +0x6D4  the constructor sets it
	bool IsReturningFromAttackRun = false;   // +0x6D5  the constructor sets it
};
