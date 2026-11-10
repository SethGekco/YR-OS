#pragma once

#include "facing/facingclass.h"
#include "locomotion/locomotionclass.h"

// The locomotor of hovercraft (YRpp HoverLocomotionClass.h; class id
// {4A582742-9839-11D1-B709-00A024DDAFD1}, vtables 0x7EADC8 and 0x7EACFC,
// 0x78 bytes). One object stands for both interface pointers, as in
// LocomotionClass; the field offsets are the executable's, from the start
// of the object.
//
// The constructor (0x513C20) waits for FacingClass::FacingClass 0x4C91E0;
// the default member initializers below give what it stores. Not yet
// converted, so the base's entries still answer for them: Link_To_Object
// (slot 3, 0x513CB0), Draw_Matrix (9, 0x513F40), Process (16, 0x514310),
// Move_To (17, 0x514D90), Is_Ion_Sensitive (25, 0x516CA0), Push (26,
// 0x516E10) and the stream's Load (0x5170B0).
class HoverLocomotionClass : public LocomotionClass
{
public:
	// IPersistStream slot 8, the deleting destructor: the vtables, the
	// base's part (0x55A6F0), then the memory.
	~HoverLocomotionClass() override;

	// IPersist slot 3: the class id; 0x80004003 (E_POINTER) without `id`.
	virtual long GetClassID(ClassID * id);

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
	// Slot 10: the base's matrix; a tilted object (either angle at least
	// 0.005 radians either way) first voids the cache key.
	Matrix3D Shadow_Matrix(VoxelIndexKey * key) override;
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
	bool unknown_bool_70 = false;           // +0x70
};
