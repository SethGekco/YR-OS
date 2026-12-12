#pragma once

#include "locomotion/locomotionclass.h"

// The locomotor of walkers (class id {55D141B8-DB94-11D1-AC98-006008055BB5},
// vtables 0x7EDC38 and 0x7EDB6C, 0x34 bytes). YRpp has no header for it;
// the field names follow its HoverLocomotionClass.h, whose first two
// fields these are. One object stands for both interface pointers, as in
// LocomotionClass; the offsets are from the start of the object.
//
// Every function of its own is converted.
class MechLocomotionClass : public LocomotionClass
{
public:
	MechLocomotionClass();

	// IPersistStream slot 8, the deleting destructor: the vtables, the
	// base's part (0x55A6F0), then the memory.
	~MechLocomotionClass() override;

	// IPersist slot 3: the class id; 0x80004003 (E_POINTER) without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// IPersistStream slot 5: the base's worker (Load_Image), whose answer
	// it gives; the executable stores the two vtables again after a load
	// that succeeded.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// IPersistStream slot 9.
	// gamemd 0x5B1B40 MechLocomotionClass::Size()
	int Size() const override { return 0x34; }

	// Slot 4: the IsMoving flag.
	// gamemd 0x5AFF70 MechLocomotionClass::Is_Moving()
	bool OPENYR_SYSTEM_CALL Is_Moving() override { return IsMoving; }
	// Slot 5: MovingDestination while moving (slot 4), else the zero
	// coordinate at 0xABEE10.
	CoordStruct OPENYR_SYSTEM_CALL Destination() override;
	// Slot 6: HeadToCoord, or where the linked object is when it is unset.
	CoordStruct OPENYR_SYSTEM_CALL Head_To_Coord() override;
	// Slot 16: one step of the walk (Movement_AI(true)); the answer is
	// Is_Moving (slot 4).
	bool OPENYR_SYSTEM_CALL Process() override;
	// Slot 17: takes `to` as MovingDestination and starts moving, unless
	// the linked object is under EMP, paralyzed, being warped out or
	// warping in. A destination whose cell is a bridge head is raised by
	// the height of 60 pixels (TacticalClass::HeightFromPixels).
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override;
	// Slot 18: forgets MovingDestination; with no HeadToCoord either the
	// walker is no longer moving. A walker in mid-step keeps IsMoving until
	// it arrives.
	void OPENYR_SYSTEM_CALL Stop_Moving() override;
	// Slot 19: turns the linked object's body (PrimaryFacing) toward
	// `facing`.
	void OPENYR_SYSTEM_CALL Do_Turn(DirStruct facing) override;
	// Slot 29: mov eax, 2.
	// gamemd 0x5B19D0 MechLocomotionClass::In_Which_Layer()
	Layer OPENYR_SYSTEM_CALL In_Which_Layer() override { return static_cast<Layer>(2); } // Layer::Ground
	// Slot 30: HeadToCoord becomes `coord`; nothing else changes.
	void OPENYR_SYSTEM_CALL Force_Immediate_Destination(CoordStruct coord) override;
	// Slot 32: the body is still turning, or the walker is moving (slot 4)
	// toward a set HeadToCoord at a speed over 0 (the linked object's
	// GetCurrentSpeed).
	bool OPENYR_SYSTEM_CALL Is_Moving_Now() override;
	// Slot 39: taking the object off the map (MarkType::Up) clears the
	// occupation bit at Head_To_Coord (the object's slot 61); any other
	// mark does nothing.
	void OPENYR_SYSTEM_CALL Mark_All_Occupation_Bits(MarkType mark) override;
	// Slot 40: whether `to` is in the cell Head_To_Coord is in (as 16-bit
	// cell numbers) and no further than a level's height above or below.
	bool OPENYR_SYSTEM_CALL Is_Moving_Here(CoordStruct to) override;

	// (?) The walk step itself (5,602 bytes; `retry` is true from Process).
	// Nothing while the body turns. Heading for a cell: arrived (closer
	// than 16 leptons) the walker is placed on its centre, the path moves
	// up a step, the walk stops for good in the destination's cell (within
	// two levels) and a crusher notes the overlay of index 0 ahead;
	// otherwise at full speed it turns toward the cell and, facing it,
	// steps its current speed along its facing (IsOnMap cleared meanwhile
	// within a cell; into the next one lifted and put down, onto or off a
	// bridge, the veins woken). Heading nowhere with nowhere to go: stopped.
	// With no path (and the path delay over) one is asked for; none found:
	// out of reach the destination is dropped, close enough (not tethered)
	// too, else a wait is used up, or with none left the scold sound plays
	// and destination and target are dropped when out of their zones; then
	// stopped. Path step 8 takes the tunnel under it (as the hovercraft
	// does, but no current cell and the height from the ground under it).
	// Else the next cell's question (slot 107): free (or something
	// destroyable on the overlay of index 0 for a Crusher type) it heads
	// there (Set_Head_To_Coord), turns and goes at full speed; 6 stops close
	// to the destination or scatters the cell; 2 waits on the blockage,
	// turning toward the cell while the path delay runs, else asks for a
	// path; 3 opens the gate; 1 reveals the cell's objects; 4/5 attack an
	// enemy there or a wall, then stop; a `retry` on 1/7, 4/5 and 6 asks
	// for the path again at once and steps again without retry. Named after
	// WalkLocomotionClass's.
	void Movement_AI(bool retry);
	// (?) Heads for the cell center `to`: off the zero coordinate its Z is
	// the ground's there (MapClass::GetZPos), raised by a bridge's height on
	// a bridge cell (Flags 0x100) when the object stands more than three
	// levels above that ground. The occupation bit at the old HeadToCoord
	// is cleared (the object's slot 61) when there was one; the cell there
	// gets the chance to hand a crate to the object
	// (CellClass::CollectCrate). Collected by an object on the map: the
	// cell is headed for; otherwise HeadToCoord is the zero coordinate, and
	// a dead object answers false at once. Then the occupation bit is set
	// (slot 60) at HeadToCoord, answering true, or at the object's Location
	// with none, answering false. Named after WalkLocomotionClass's.
	bool Set_Head_To_Coord(CoordStruct const & to);

	CoordStruct MovingDestination; // +0x18  where the walker was told to go
	CoordStruct HeadToCoord;       // +0x24  the cell center it is stepping to
	bool IsMoving;                 // +0x30

	// The memory image (see LocomotionClass): the base's part and the
	// three fields above.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;
};
