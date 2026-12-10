#pragma once

#include "locomotion/locomotionclass.h"
#include "object/objectclass.h"

// The locomotor of infantry (YRpp WalkLocomotionClass.h; class id
// {4A582744-9839-11D1-B709-00A024DDAFD1}, vtables 0x7F6AC4
// (IPersistStream), 0x7F69F8 (ILocomotion) and 0x7F69D4 (IPiggyback, at
// +0x18), 0x3C bytes). One object stands for all three interface
// pointers, as in LocomotionClass; the field offsets are the executable's,
// from the start of the object.
//
// Every function of its own is converted.
class WalkLocomotionClass : public LocomotionClass, public IPiggyback
{
public:
	// The base's part; no destination and no cell headed for (the zero
	// coordinate at 0xB45BE8), at rest, nothing underneath.
	WalkLocomotionClass();

	// IPersistStream slot 8 (0x75CBE0, the deleting destructor; 0x75AB00 is
	// the same without the free): the locomotor underneath is released,
	// then the base's part (0x55A6F0).
	~WalkLocomotionClass() override;

	// IUnknown slot 0: the base's answer; an id the base does not know
	// answers this object's IPiggyback part for IPiggyback, with one more
	// reference, and 0x80004002 (E_NOINTERFACE) otherwise.
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override;
	// Slots 1 and 2: the base's count.
	unsigned long OPENYR_SYSTEM_CALL AddRef() override;
	unsigned long OPENYR_SYSTEM_CALL Release() override;

	// IPersist slot 3: the class id; 0x80004003 (E_POINTER) without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) override;
	// IPersistStream slot 5: the base's worker (Load_Image), then, after a
	// load that succeeded, the locomotor underneath: none is held, one
	// byte is read, and when it is not 0 the locomotor saved after it is
	// made and loaded (Platform_OleLoadFromStream), whose HRESULT is the
	// answer then.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;
	// IPersistStream slot 6: the base's Save, one byte saying whether a
	// locomotor is underneath, and that locomotor
	// (LocomotionClass::Save_With_Piggybackee).
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;
	// IPersistStream slot 9.
	// gamemd 0x75CBD0 WalkLocomotionClass::Size()
	int Size() override { return 0x3C; }

	// Slot 4: the IsMoving flag.
	// gamemd 0x75AB30 WalkLocomotionClass::Is_Moving()
	bool OPENYR_SYSTEM_CALL Is_Moving() override { return IsMoving; }
	// Slot 5: MovingDestination while moving (slot 4), else the zero
	// coordinate.
	CoordStruct OPENYR_SYSTEM_CALL Destination() override;
	// Slot 6: HeadToCoord, or where the linked object is while that is the
	// zero coordinate.
	CoordStruct OPENYR_SYSTEM_CALL Head_To_Coord() override;
	// Slot 16: one step of the walk: Movement_AI(true) with InProcessing
	// set meanwhile; then whether the walker is moving (slot 4).
	bool OPENYR_SYSTEM_CALL Process() override;
	// Slot 17: nothing for a linked object under EMP (slot 223) or being
	// warped out or in (slots 117, 118). Otherwise `to` becomes the
	// destination; a destination on a bridge head cell (Flags 0x100 of
	// the cell under its X and Y) is raised by the height of 60 pixels
	// (TacticalClass::HeightFromPixels) and the walker is moving. The zero
	// coordinate as `to`: when no cell is headed for either, the walker
	// stops moving (and the linked object's slot 339 runs when it was).
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override;
	// Slot 30: the walker heads for `coord` (Set_Head_To_Coord); then,
	// when it heads for no cell and has no destination, it stops moving
	// (the linked object's slot 339 when it was moving before).
	void OPENYR_SYSTEM_CALL Force_Immediate_Destination(CoordStruct coord) override;
	// Slot 40: whether the cell headed for (slot 6) is `to`'s (the 16-bit
	// cell numbers, leptons divided toward zero) and the heights differ by
	// at most one level (the copy at 0xB45C28; the difference wraps as
	// 32-bit arithmetic does).
	bool OPENYR_SYSTEM_CALL Is_Moving_Here(CoordStruct to) override;

	// (?) The walk step itself (4,988 bytes; `retry` is true from Process).
	// Named by behavior (YRpp's comment on InProcessing names it).
	// Heading for a cell (HeadToCoord) it is really moving; within 16
	// leptons of it (the distance truncated) it has arrived: lifted, the
	// path up a step, placed there on the ground (its current cell), no
	// longer waiting on a blockage, heading nowhere (Set_Head_To_Coord with
	// the zero coordinate; speed 0 when the path is empty), its position
	// told (slot 99, 2); a dead, limbo or falling object stops there;
	// otherwise without a destination, or with the destination's cell that
	// of where the object goes (slot 19) within two levels, it stops for
	// good (no destination, speed 0, Stop_Moving, not really moving); put
	// down. Farther, under EMP (slot 223) it is not really moving;
	// otherwise at full speed, not waiting, turned at once toward the cell,
	// it steps its current speed (slot 334) along that facing (chopped x87
	// sine and cosine): within its cell with IsOnMap clear meanwhile, into
	// the next lifted and put down, a bridge entered four levels down or
	// left noted (OnBridge), the veins there woken.
	// Heading nowhere and nowhere to go: a speed above 0 set to 0. Without a
	// path: nothing while the path delay runs (slot 338); else the delay
	// restarted ([General] PathDelay) and a path asked for
	// (FootClass::UpdatePathfinding): none found, not really moving; out of
	// reach (slot 179) no destination; else slot 317, then close
	// ([General] CloseEnough, not tethered) no destination, or a wait used
	// up, or out of waits a scold (flagged at +0x68A) and the destination
	// and target dropped when out of zone; stopped (speed 0, Stop_Moving).
	// Found: ten waits, and slot 318 answering true ends the step.
	// Step 8 goes into the tunnel under the object (its exit headed for,
	// CurrentTunnelCoords the first face's cell, the height climbing evenly;
	// no tunnel: no path, stopped, no destination). Any other step asks the
	// cell a cell ahead (slot 107, the cell level, alt): free, the spot
	// there is headed for (refused: speed 0), really moving, turned toward
	// it, full speed. Otherwise not really moving, slot 338 told, and: 6
	// retries (the path again, no delay, once more without retry), or stops
	// for good when close (CloseEnough, no radio link, two levels, not in a
	// tunnel), or scatters the cell (the bridge's content more than two
	// levels from it); 2 starts the blockage wait and, the path delay over,
	// asks for a path (mode 2 once the wait is over, else 1); 3 opens the
	// gate (ten waits); 1 reveals the cell, then as 7, which retries; 4 and
	// 5 retry, or attack an enemy (or a wall) there, then stop with no path.
	void Movement_AI(bool retry);
	// (?) Makes `coord` the coordinate headed for. The occupation marked
	// at HeadToCoord (or where the object stands) is lifted first; the
	// zero coordinate heads nowhere. Otherwise the infantry sub-position
	// the cell at `coord` gives (CellClass::FindInfantrySubposition, on
	// the bridge's bits when the object is more than three levels over
	// the ground of a bridge head; its own spot not refused when it goes
	// into the unit, aircraft or building there on the Capture, Eaten,
	// Enter, Area_Guard or Patrol mission, or when it is a slave going home
	// to its master's cell), the cell's crate collected
	// (CellClass::CollectCrate); refused, it heads nowhere unless it is in
	// limbo, and a dead object answers false at once. The occupation is
	// marked where it heads (true), or where it stands (false). Named by
	// behavior.
	bool Set_Head_To_Coord(CoordStruct const & coord);

	// Slot 18: no destination; when no cell is headed for either, the
	// walker is at rest (IsMoving and IsReallyMoving cleared) and the
	// linked object's slot 339 is called.
	void OPENYR_SYSTEM_CALL Stop_Moving() override;
	// Slot 19: the linked object's body (PrimaryFacing) looks toward
	// `facing` at once (FacingClass::SetCurrent).
	void OPENYR_SYSTEM_CALL Do_Turn(DirStruct facing) override;
	// Slot 29: 2 (Layer::Ground).
	// gamemd 0x75C7E0 WalkLocomotionClass::In_Which_Layer()
	Layer OPENYR_SYSTEM_CALL In_Which_Layer() override { return Layer::Ground; }
	// Slot 32: moving (slot 4), the linked object's SpeedPercentage above
	// 0 and a cell headed for.
	bool OPENYR_SYSTEM_CALL Is_Moving_Now() override;
	// Slot 39: taking the object off the map (MarkType::Up) clears the
	// occupation bits at Head_To_Coord (the object's slot 61); any other
	// mark does nothing.
	void OPENYR_SYSTEM_CALL Mark_All_Occupation_Bits(MarkType mark) override;
	// Slot 42: the IsReallyMoving flag.
	// gamemd 0x75CB20 WalkLocomotionClass::Is_Really_Moving_Now()
	bool OPENYR_SYSTEM_CALL Is_Really_Moving_Now() override { return IsReallyMoving; }
	// Slot 43: clears IsReallyMoving.
	// gamemd 0x75CBC0 WalkLocomotionClass::Stop_Movement_Animation()
	void OPENYR_SYSTEM_CALL Stop_Movement_Animation() override { IsReallyMoving = false; }
	// Slot 44: no destination and no cell headed for.
	void OPENYR_SYSTEM_CALL Limbo() override;

	// IPiggyback slot 3: 0x80004003 without `pointer`; 0x80004005 (E_FAIL)
	// when a locomotor is already underneath; else that locomotor is kept,
	// with one more reference, answering 0.
	long OPENYR_SYSTEM_CALL Begin_Piggyback(LocomotionClass * pointer) override;
	// IPiggyback slot 4: 0x80004003 without `pointer`; the locomotor
	// underneath is handed over in `*pointer` (its reference with it)
	// answering 0, or 1 (S_FALSE) when there is none.
	long OPENYR_SYSTEM_CALL End_Piggyback(LocomotionClass ** pointer) override;
	// IPiggyback slot 5: at rest (slot 4), riding on a locomotor, not in
	// the middle of its own movement step (InProcessing) and the linked
	// object not held by a locomotor (IsAttackedByLocomotor).
	bool OPENYR_SYSTEM_CALL Is_Ok_To_End() override;
	// IPiggyback slot 6: the class id of the locomotor underneath, or this
	// one's own without one (LocomotionClass::Piggyback_CLSID_Of).
	long OPENYR_SYSTEM_CALL Piggyback_CLSID(ClassID * classId) override;
	// IPiggyback slot 7.
	bool OPENYR_SYSTEM_CALL Is_Piggybacking() override;

	// YRpp's names, except MovingDestination (YRpp: Destination, the name
	// of slot 5).
	CoordStruct MovingDestination{0, 0, 0};  // +0x1C
	CoordStruct HeadToCoord{0, 0, 0};        // +0x28
	bool IsMoving = false;                   // +0x34
	bool InProcessing = false;               // +0x35  YRpp: true while in Movement_AI
	bool IsReallyMoving = false;             // +0x36
	LocomotionClass * Piggybackee = nullptr; // +0x38 the locomotor underneath (an ILocomotion pointer)

	// The memory image (see LocomotionClass): the base's part, the
	// IPiggyback vtable at +0x18 and the fields above.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;
};
