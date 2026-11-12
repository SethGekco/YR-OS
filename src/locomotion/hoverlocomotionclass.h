#pragma once

#include "facing/facingclass.h"
#include "locomotion/locomotionclass.h"

// The locomotor of hovercraft (YRpp HoverLocomotionClass.h; class id
// {4A582742-9839-11D1-B709-00A024DDAFD1}, vtables 0x7EADC8 and 0x7EACFC,
// 0x78 bytes). One object stands for both interface pointers, as in
// LocomotionClass; the field offsets are the executable's, from the start
// of the object.
//
// Not yet converted, and pure here: Process (16, 0x514310). Move_To's two
// helpers (0x5164D0, 0x514F70) are pending calls.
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
	int Link_To_Object(void * object) override;

	// IPersistStream slot 8, the deleting destructor: the vtables, the
	// base's part (0x55A6F0), then the memory.
	~HoverLocomotionClass() override;

	// IPersist slot 3: the class id; 0x80004003 (E_POINTER) without `id`.
	long GetClassID(ClassID * id) override;

	// IPersistStream slot 5: the base's worker (Load_Image), whose answer
	// it gives. Quirk kept: after a load that succeeded LocomotionFacing
	// is constructed afresh (FacingClass's default constructor 0x4C91C0),
	// so the facing that was saved is lost.
	long Load(IStream * stream) override;

	// IPersistStream slot 9.
	// gamemd 0x5172B0 HoverLocomotionClass::Size()
	int Size() override { return 0x78; }

	// Slot 4: whether either coordinate is set (not the zero coordinate at
	// 0xA8F180).
	bool Is_Moving() override;
	// Slot 5: MovingDestination (the original tests it against the zero
	// coordinate and answers that one when equal: the same value).
	CoordStruct Destination() override;
	// Slot 6: HeadToCoord, or where the linked object is when it is unset.
	CoordStruct Head_To_Coord() override;
	// Slot 9: a tilted craft (either angle at least 0.005 radians either
	// way) gets the tilted matrix (LocomotionClass::Tilted_Draw_Matrix,
	// the key voided); an upright one with power (slot 24) the base's
	// matrix; an upright one without power lies on the ground: the slope
	// matrix of the cell under it turned to its facing, the key shifted
	// up six bits for the slope and five for the direction (the body of
	// the base's Shadow_Matrix, inlined in the executable).
	Matrix3D Draw_Matrix(VoxelIndexKey * key) override;
	// Slot 10: the base's matrix; a tilted object (either angle at least
	// 0.005 radians either way) first voids the cache key.
	Matrix3D Shadow_Matrix(VoxelIndexKey * key) override;
	// Slot 16 (0x514310, not converted).
	bool Process() override = 0;
	// Slot 17: `to` becomes MovingDestination. A paralyzed object stops
	// there. A powered, ion-sensitive craft whose house has its
	// ion-sensitive units offline powers off (slot 23). The destination
	// takes the ground's height at `to` (a bridge's deck over a bridge
	// cell). For `to` the zero coordinate, or without power, that is all.
	// A craft that is not moving now gets full speed (the object's speed
	// percentage 1.0), a path step (Path_Step) and its next cell
	// (Head_To_Next_Cell); a moving one does the same, with MaxSpeed 1.0,
	// only while it heads nowhere (HeadToCoord the zero coordinate).
	void Move_To(CoordStruct to) override;
	// Slot 18: a craft whose destination is not the coordinate it is
	// heading to gives the destination up (the zero coordinate) and
	// forgets the linked object's path (FootClass::PathDirections[0] = -1);
	// one already heading to its destination keeps both.
	void Stop_Moving() override;
	// Slot 19: turns the linked object's body (PrimaryFacing) toward
	// `facing`.
	void Do_Turn(DirStruct facing) override;
	// Slot 23: a powered craft doing anything but sleeping or entering
	// gets a kick (see Shove); a moving one is stopped (slot 18); then the
	// base's Power_Off.
	bool Power_Off() override;
	// Slot 24: powered, or still in the air (the linked object's GetHeight
	// over 0).
	bool Is_Powered() override;
	// Slot 25: false for a craft in radio contact with a weapons factory
	// (its first link), or standing in one of three cells of the weapons
	// factory under it: the building's own column, or two or three columns
	// east of it, one row south of the building's cell. True otherwise.
	bool Is_Ion_Sensitive() override;
	// Slot 26: pushes a powered craft one cell in the direction (as one of
	// eight), once: false when it has no power, was pushed before
	// (unknown_bool_70) or the linked object may not enter that cell. A
	// craft on its way gets the cell's center as the coordinate it heads
	// to (the occupation bit moved along, the path forgotten); a resting
	// one is told to move there (slot 17).
	bool Push(DirStruct direction) override;
	// Slot 27: asks Push (slot 26); when that takes it, the craft gets a
	// kick: unknown_bool_68 set and unknown_int_6C drawn from 20..30 with
	// an even chance of the opposite sign (two draws from the scenario's
	// random numbers).
	bool Shove(DirStruct direction) override;
	// Slot 29: mov eax, 2.
	// gamemd 0x517100 HoverLocomotionClass::In_Which_Layer()
	Layer In_Which_Layer() override { return static_cast<Layer>(2); } // Layer::Ground
	// Slot 32: moving (slot 4) with a nonzero MaxSpeed.
	bool Is_Moving_Now() override;
	// Slot 39: taking the object off the map (MarkType::Up) clears the
	// occupation bit at Head_To_Coord (the object's slot 61); any other
	// mark does nothing.
	void Mark_All_Occupation_Bits(MarkType mark) override;
	// Slot 40: whether `to` is in the cell Head_To_Coord is in (as 16-bit
	// cell numbers) and no further than a level's height above or below.
	bool Is_Moving_Here(CoordStruct to) override;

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
	// Deliberate change: a period of no frames (a division fault in the
	// original) gives no bobbing. Named by behavior.
	void UpdateHeight();

	// (?) A path step, called with false by Move_To (1,809 bytes, after
	// CutPathShort). Not converted yet: the pending call (0x5164D0). Named
	// by behavior.
	void Path_Step(bool unknown);
	// (?) Picks the next cell the craft heads to (HeadToCoord), called
	// with true by Move_To (3,730 bytes). Not converted yet: the pending
	// call (0x514F70). Named by behavior.
	bool Head_To_Next_Cell(bool unknown);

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
