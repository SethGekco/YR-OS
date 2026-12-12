#pragma once

#include "facing/facingclass.h"
#include "locomotion/locomotionclass.h"

// The locomotor of hovercraft (YRpp HoverLocomotionClass.h; class id
// {4A582742-9839-11D1-B709-00A024DDAFD1}, vtables 0x7EADC8 and 0x7EACFC,
// 0x78 bytes). One object stands for both interface pointers, as in
// LocomotionClass; the field offsets are the executable's, from the start
// of the object. Every function of its own is converted.
class HoverLocomotionClass : public LocomotionClass
{
public:
	// The base's part, both coordinates the zero coordinate (0xA8F180), a
	// facing that does not turn (FacingClass(0), stamped with the current
	// frame), the speeds 0 but BoostSpeed 1.0, no kick.
	HoverLocomotionClass();

	// Slot 3: the base's link, then LocomotionFacing becomes a fresh
	// facing turning at twice the linked object's type's ROT. Answers what
	// the base answers.
	int OPENYR_SYSTEM_CALL Link_To_Object(void * object) override;

	// IPersistStream slot 8, the deleting destructor: the vtables, the
	// base's part (0x55A6F0), then the memory.
	~HoverLocomotionClass() override;

	// IPersist slot 3: the class id; 0x80004003 (E_POINTER) without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// IPersistStream slot 5: the base's worker (Load_Image), whose answer
	// it gives. Quirk kept: after a load that succeeded LocomotionFacing
	// is constructed afresh (FacingClass's default constructor 0x4C91C0),
	// so the facing that was saved is lost.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// IPersistStream slot 9.
	// gamemd 0x5172B0 HoverLocomotionClass::Size()
	int Size() const override { return 0x78; }

	// Slot 4: whether either coordinate is set (not the zero coordinate at
	// 0xA8F180).
	bool OPENYR_SYSTEM_CALL Is_Moving() override;
	// Slot 5: MovingDestination (the original tests it against the zero
	// coordinate and answers that one when equal: the same value).
	CoordStruct OPENYR_SYSTEM_CALL Destination() override;
	// Slot 6: HeadToCoord, or where the linked object is when it is unset.
	CoordStruct OPENYR_SYSTEM_CALL Head_To_Coord() override;
	// Slot 9: a tilted craft (either angle at least 0.005 radians either
	// way) gets the tilted matrix (LocomotionClass::Tilted_Draw_Matrix,
	// the key voided); an upright one with power (slot 24) the base's
	// matrix; an upright one without power lies on the ground: the slope
	// matrix of the cell under it turned to its facing, the key shifted
	// up six bits for the slope and five for the direction (the body of
	// the base's Shadow_Matrix, inlined in the executable).
	Matrix3D OPENYR_SYSTEM_CALL Draw_Matrix(VoxelIndexKey * key) override;
	// Slot 10: the base's matrix; a tilted object (either angle at least
	// 0.005 radians either way) first voids the cache key.
	Matrix3D OPENYR_SYSTEM_CALL Shadow_Matrix(VoxelIndexKey * key) override;
	// Slot 16: a frame. Moving (slot 4, asked twice): it steers (Steer);
	// a dead object answers false there. Its speed this frame is the
	// object's current speed (FootClass slot 334) times CurrentSpeed,
	// truncated. Standing (speed 0) and facing exactly toward HeadToCoord
	// it gets going: MaxSpeed and the speed percentage 1.0, a path step
	// (Path_Step(0)) and, heading nowhere or with the head-to cell its own,
	// the next cell (Head_To_Next_Cell(true)); the speed is taken again.
	// Within this frame's speed of HeadToCoord (level distance, the table
	// root, truncated) it has arrived: FrozenStill, not waiting on a
	// blockage, unknown_bool_70 cleared, a path step, HeadToCoord dropped
	// with no path and no destination; then, with a destination or standing
	// in the cell its first radio contact is going to (slot 19), the next
	// cell: dead, in limbo or falling it answers the byte 7 (true); a 0
	// with HeadToCoord dropped marks it where it is and updates its position
	// (2), answering false when that killed it; a 7 outside a tunnel gives
	// up the destination and halts it, the step this frame still taken
	// (in a tunnel: false); any other
	// refusal halts it, lets the head-to cell go and drops it, not moving
	// this frame. Then with a speed it moves: standing still it lets its
	// cell go (no longer FrozenStill nor waiting); its spot this frame's
	// speed along LocomotionFacing (the sine and cosine tables), its height
	// kept (ObjectClass::SetZ); within its cell it is put there with
	// IsOnMap cleared meanwhile, into another cell it is lifted and put
	// down, on a bridge over a bridge head when at least a bridge's height
	// up, off it elsewhere. Last, moving now on water every tenth frame
	// (not on a bridge) the rules' Wake plays; the height (UpdateHeight); a
	// kick turns the body by its size times 256 and eases by one (none
	// without power), and the frame it ends the cell's veins wake and, over
	// water less than a level above the ground, the object drops (slot
	// 59). Answers Is_Moving.
	bool OPENYR_SYSTEM_CALL Process() override;
	// Slot 17: `to` becomes MovingDestination. A paralyzed object stops
	// there. A powered, ion-sensitive craft whose house has its
	// ion-sensitive units offline powers off (slot 23). The destination
	// takes the ground's height at `to` (a bridge's deck over a bridge
	// cell). For `to` the zero coordinate, or without power, that is all.
	// A craft that is not moving now gets full speed (the object's speed
	// percentage 1.0), a path step (Path_Step) and its next cell
	// (Head_To_Next_Cell); a moving one does the same, with MaxSpeed 1.0,
	// only while it heads nowhere (HeadToCoord the zero coordinate).
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override;
	// Slot 18: a craft whose destination is not the coordinate it is
	// heading to gives the destination up (the zero coordinate) and
	// forgets the linked object's path (FootClass::PathDirections[0] = -1);
	// one already heading to its destination keeps both.
	void OPENYR_SYSTEM_CALL Stop_Moving() override;
	// Slot 19: turns the linked object's body (PrimaryFacing) toward
	// `facing`.
	void OPENYR_SYSTEM_CALL Do_Turn(DirStruct facing) override;
	// Slot 23: a powered craft doing anything but sleeping or entering
	// gets a kick (see Shove); a moving one is stopped (slot 18); then the
	// base's Power_Off.
	bool OPENYR_SYSTEM_CALL Power_Off() override;
	// Slot 24: powered, or still in the air (the linked object's GetHeight
	// over 0).
	bool OPENYR_SYSTEM_CALL Is_Powered() override;
	// Slot 25: false for a craft in radio contact with a weapons factory
	// (its first link), or standing in one of three cells of the weapons
	// factory under it: the building's own column, or two or three columns
	// east of it, one row south of the building's cell. True otherwise.
	bool OPENYR_SYSTEM_CALL Is_Ion_Sensitive() override;
	// Slot 26: pushes a powered craft one cell in the direction (as one of
	// eight), once: false when it has no power, was pushed before
	// (unknown_bool_70) or the linked object may not enter that cell. A
	// craft on its way gets the cell's center as the coordinate it heads
	// to (the occupation bit moved along, the path forgotten); a resting
	// one is told to move there (slot 17).
	bool OPENYR_SYSTEM_CALL Push(DirStruct direction) override;
	// Slot 27: asks Push (slot 26); when that takes it, the craft gets a
	// kick: unknown_bool_68 set and unknown_int_6C drawn from 20..30 with
	// an even chance of the opposite sign (two draws from the scenario's
	// random numbers).
	bool OPENYR_SYSTEM_CALL Shove(DirStruct direction) override;
	// Slot 29: mov eax, 2.
	// gamemd 0x517100 HoverLocomotionClass::In_Which_Layer()
	Layer OPENYR_SYSTEM_CALL In_Which_Layer() override { return static_cast<Layer>(2); } // Layer::Ground
	// Slot 32: moving (slot 4) with a nonzero MaxSpeed.
	bool OPENYR_SYSTEM_CALL Is_Moving_Now() override;
	// Slot 39: taking the object off the map (MarkType::Up) clears the
	// occupation bit at Head_To_Coord (the object's slot 61); any other
	// mark does nothing.
	void OPENYR_SYSTEM_CALL Mark_All_Occupation_Bits(MarkType mark) override;
	// Slot 40: whether `to` is in the cell Head_To_Coord is in (as 16-bit
	// cell numbers) and no further than a level's height above or below.
	bool OPENYR_SYSTEM_CALL Is_Moving_Here(CoordStruct to) override;

	// (?) Cuts the linked object's path short when the craft is as good
	// as there; true when it did. Only for a moving craft (slot 4) with a
	// path (PathDirections[0] set). Heading for a vehicle or an infantry
	// (the linked object's Destination): the distance from where the
	// object is (its slot 18) to MovingDestination, in whole cells
	// (the game's square root, truncated, divided by 256 toward zero),
	// picks the path step that is ended (-1) when it is one of the 24.
	// Otherwise, or when that distance is 24 cells or more: with a Target
	// that the object is close enough to attack (its slot 235) the whole
	// path is dropped. Named by behavior.
	bool CutPathShort();

	// (?) One frame of hovering height. The linked object is put (slot
	// 115, with IsOnMap cleared meanwhile) at its height plus
	// CurrentWobbles, truncated, plus twice the sine of where the frame
	// (offset by twice the object's id) stands in the bobbing period
	// ([General] HoverBob times 900 frames, 1.1 times as long for an even
	// id), truncated again; a negative height becomes 0 and stops the
	// vertical speed. Then CurrentWobbles, the vertical speed, changes:
	// while the height (taken [General] HoverHeight lower when the ground
	// of the cell the object moves to next is higher than the ground
	// under it) is below HoverHeight, a powered locomotor adds
	// (2 HoverHeight - height) / HoverHeight times [AudioVisual] Gravity,
	// and below a quarter of HoverHeight a third of Gravity is added;
	// last Gravity is taken off and the rest multiplied by HoverDampen.
	// A period of no frames (HoverBob 0) divides by zero, a fault (FIX
	// HoverBobNoPeriod: no bobbing). Named by behavior.
	void UpdateHeight();

	// (?) A path step, called with false by Move_To. First CutPathShort.
	// In the destination's cell already, less than two levels from where
	// the object is headed (its slot 19): stopped (slot 18), no
	// destination (slot 288 with null). Otherwise only for an object
	// without a path, with a destination, not in its cell within two
	// levels (inclusive this time), its PathDelayTimer over: a path is
	// asked for (FootClass::UpdatePathfinding of the destination's cell,
	// `mode` its mode: 0, or from Head_To_Next_Cell 1 or 2) and the timer runs [General] PathDelay minutes
	// either way. With a path: the first step's cell, when usable and
	// held for now (slot 107 answers 6) by a techno of an allied house
	// (CellClass::FindTechnoNearestTo, the bridge's list when the object
	// is more than three levels over that cell's ground), either ends the
	// move (closer than [General] CloseEnough, not in radio contact,
	// within two levels, not standing in a tunnel: stopped, no
	// destination) or is scattered (CellClass::ScatterContent, forced;
	// the bridge's content for a bridge head more than two levels from
	// the object); then PathWaitTimes is 10. Without: out of reach (slot
	// 179) the destination is dropped. Else close enough (not entering)
	// while moving or area-guarding drops it too (a dead object stops
	// there); else a wait is used up, or with none left the destination
	// is dropped (a dead object stops there) and a foot flagged at +0x68A
	// scolds ([AudioVisual] ScoldSound) and is unflagged. Then a craft
	// not moving (slot 4) drops a target out of reach (slot 235: scan-
	// limited, its team too, slot 242); the head-to cell is let go (slot
	// 61); stopped. Named by behavior.
	void Path_Step(int mode);
	// (?) Picks the next cell the craft heads to (HeadToCoord) and answers
	// the move question's result (slot 107; 7 for "no"), called with
	// `retry` true by Move_To (3,730 bytes). The old head-to cell is let go
	// first; paralyzed: 7; not moving or no destination: 0. Path step 8 is
	// a tunnel: through to its exit (FootClass Tube fields; CurrentTunnelCoords
	// the first face's cell from the object, its height the climb to the
	// exit's ground over the tunnel's FaceCount steps) or, with no tunnel
	// there, a full stop (7). No path: Path_Step(0), 0. Else the next cell
	// (a bridge's deck when the object is three levels or more above that
	// ground; no bridge test): its crate collected (CellClass::CollectCrate),
	// refused: a full stop (7); a bridge change ahead noted (+0x68B). Then
	// by the answer: 0 moves (slot 99 with 2, the cell claimed on the
	// playfield, the path up a step); 1/7 reveal the cell's objects; 2 waits
	// on the blockage ([General] BlockagePathDelay) and steps the path
	// (1, or 2 once that wait is over); 3 opens the gate; 4/5 attack an
	// enemy there or a wall; 6 stops close to the destination or scatters
	// the cell. A `retry` on 1/7, 4/5 and 6 asks for the path again at once
	// and answers a second try without retry. Named by behavior.
	int Head_To_Next_Cell(bool retry);

	// (?) The steering of Process (1,094 bytes). Not moving or heading
	// nowhere: a moving craft gets full speed (the speed percentage 1.0), a
	// path step (Path_Step(0)) and its next cell (Head_To_Next_Cell(true)).
	// Otherwise LocomotionFacing turns toward HeadToCoord (at once after a
	// push, unknown_bool_70). Powered and facing within an eighth of a turn
	// of it, or pushed, MaxSpeed is 0.5 within 256 leptons of the
	// destination (or of HeadToCoord with none) and 1.0 otherwise (and
	// CurrentSpeed 1.0 after a push); else 0. With a MaxSpeed, BoostSpeed is
	// 1.0, or [General] HoverBoost when the first two path steps are the
	// same. CurrentSpeed then goes toward BoostSpeed times MaxSpeed (at most
	// 1.0) by one over [General] HoverAcceleration (up) or HoverBrake
	// (down) times 900 a frame, not below 0. With a MaxSpeed and not
	// pushed, the body turns toward the cell after HeadToCoord along the
	// path's first step (HeadToCoord itself for none or a tunnel, 8).
	// Named by behavior.
	void Steer();

	// (?) The craft gets under way (Process writes the same body inline,
	// where it stands still facing HeadToCoord): MaxSpeed and the speed
	// percentage 1.0 (slot 337), a path step (Path_Step(0)) and, heading
	// nowhere or standing in the head-to cell (slot 110), the next cell
	// (Head_To_Next_Cell(true)). Nothing in the executable calls it.
	// Named by behavior.
	void Get_Under_Way();

	// (?) Whether the craft moves: Is_Moving (ILocomotion slot 4) asked
	// through the interface, its byte answer made a bool. Nothing in the
	// executable calls it. Named by behavior.
	bool Is_Moving_Asked();

	// (?) The kick of Power_Off and Shove (both write this body out):
	// unknown_bool_68 set and unknown_int_6C drawn from 20..30, negated
	// when a second draw from 0..99 is under 50 (the scenario's random
	// numbers). Named by behavior.
	void Kick();

	// (?) Not called anywhere in the executable. The linked object is
	// given no destination (slot 288 with null and true), both speeds
	// become 0 and its speed percentage 0.0 (FootClass slot 337). Named
	// by behavior.
	void HaltAndForget();
	// (?) Not called anywhere in the executable. Both speeds 0, the speed
	// percentage 0.0 (slot 337); then a set HeadToCoord has its
	// occupation bit cleared (the object's slot 61) and becomes the zero
	// coordinate. Named by behavior.
	void HaltHere();

	// YRpp's names.
	CoordStruct MovingDestination{0, 0, 0}; // +0x18  YRpp: Destination (the name of slot 5 here)
	CoordStruct HeadToCoord{0, 0, 0};       // +0x24
	FacingClass LocomotionFacing;           // +0x30
	double MaxSpeed = 0.0;                  // +0x48  what Is_Moving_Now tests
	double CurrentSpeed = 0.0;              // +0x50
	double BoostSpeed = 1.0;                // +0x58
	double CurrentWobbles = 0.0;            // +0x60
	bool unknown_bool_68 = false;           // +0x68  set by a kick
	int unknown_int_6C = 0;                 // +0x6C  the kick's size and sign
	bool unknown_bool_70 = false;           // +0x70  set by the first Push that took

	// The memory image (see LocomotionClass): the base's part and the
	// fields above.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;
};
