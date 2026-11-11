#pragma once

#include "locomotion/locomotionclass.h"

// The locomotor of walkers (class id {55D141B8-DB94-11D1-AC98-006008055BB5},
// vtables 0x7EDC38 and 0x7EDB6C, 0x34 bytes). YRpp has no header for it;
// the field names follow its HoverLocomotionClass.h, whose first two
// fields these are. One object stands for both interface pointers, as in
// LocomotionClass; the offsets are from the start of the object.
//
// Not yet converted, and pure here: Process (slot 16, 0x5B0060, with its
// worker 0x5B01C0).
class MechLocomotionClass : public LocomotionClass
{
public:
	MechLocomotionClass();

	// IPersistStream slot 8, the deleting destructor: the vtables, the
	// base's part (0x55A6F0), then the memory.
	~MechLocomotionClass() override;

	// IPersist slot 3: the class id; 0x80004003 (E_POINTER) without `id`.
	long GetClassID(ClassID * id) override;

	// IPersistStream slot 5: the base's worker (Load_Image), whose answer
	// it gives; the executable stores the two vtables again after a load
	// that succeeded.
	long Load(IStream * stream) override;

	// IPersistStream slot 9.
	// gamemd 0x5B1B40 MechLocomotionClass::Size()
	int Size() override { return 0x34; }

	// Slot 4: the IsMoving flag.
	// gamemd 0x5AFF70 MechLocomotionClass::Is_Moving()
	bool Is_Moving() override { return IsMoving; }
	// Slot 5: MovingDestination while moving (slot 4), else the zero
	// coordinate at 0xABEE10.
	CoordStruct Destination() override;
	// Slot 6: HeadToCoord, or where the linked object is when it is unset.
	CoordStruct Head_To_Coord() override;
	// Slot 16 (0x5B0060, not converted).
	bool Process() override = 0;
	// Slot 17: takes `to` as MovingDestination and starts moving, unless
	// the linked object is under EMP, paralyzed, being warped out or
	// warping in. A destination whose cell is a bridge head is raised by
	// the height of 60 pixels (TacticalClass::HeightFromPixels).
	void Move_To(CoordStruct to) override;
	// Slot 18: forgets MovingDestination; with no HeadToCoord either the
	// walker is no longer moving. A walker in mid-step keeps IsMoving until
	// it arrives.
	void Stop_Moving() override;
	// Slot 19: turns the linked object's body (PrimaryFacing) toward
	// `facing`.
	void Do_Turn(DirStruct facing) override;
	// Slot 29: mov eax, 2.
	// gamemd 0x5B19D0 MechLocomotionClass::In_Which_Layer()
	Layer In_Which_Layer() override { return static_cast<Layer>(2); } // Layer::Ground
	// Slot 30: HeadToCoord becomes `coord`; nothing else changes.
	void Force_Immediate_Destination(CoordStruct coord) override;
	// Slot 32: the body is still turning, or the walker is moving (slot 4)
	// toward a set HeadToCoord at a speed over 0 (the linked object's
	// GetCurrentSpeed).
	bool Is_Moving_Now() override;
	// Slot 39: taking the object off the map (MarkType::Up) clears the
	// occupation bit at Head_To_Coord (the object's slot 61); any other
	// mark does nothing.
	void Mark_All_Occupation_Bits(MarkType mark) override;
	// Slot 40: whether `to` is in the cell Head_To_Coord is in (as 16-bit
	// cell numbers) and no further than a level's height above or below.
	bool Is_Moving_Here(CoordStruct to) override;

	CoordStruct MovingDestination; // +0x18  where the walker was told to go
	CoordStruct HeadToCoord;       // +0x24  the cell center it is stepping to
	bool IsMoving;                 // +0x30

	// The memory image (see LocomotionClass): the base's part and the
	// three fields above.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;
};
