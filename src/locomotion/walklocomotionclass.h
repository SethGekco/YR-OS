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
// The two large steps behind Process and Force_Immediate_Destination
// (Movement_AI 0x75AEC0 and Set_Head_To_Coord 0x75C240) are pending seams.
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
	long QueryInterface(ClassID const & interfaceId, void ** out) override;
	// Slots 1 and 2: the base's count.
	unsigned long AddRef() override;
	unsigned long Release() override;

	// IPersist slot 3: the class id; 0x80004003 (E_POINTER) without `id`.
	long GetClassID(ClassID * id) override;
	// IPersistStream slot 5: the base's worker (Load_Image), then, after a
	// load that succeeded, the locomotor underneath: none is held, one
	// byte is read, and when it is not 0 the locomotor saved after it is
	// made and loaded (Platform_OleLoadFromStream), whose HRESULT is the
	// answer then.
	long Load(IStream * stream) override;
	// IPersistStream slot 6: the base's Save, one byte saying whether a
	// locomotor is underneath, and that locomotor
	// (LocomotionClass::Save_With_Piggybackee).
	long Save(IStream * stream, int clearDirty) override;
	// IPersistStream slot 9.
	// gamemd 0x75CBD0 WalkLocomotionClass::Size()
	int Size() override { return 0x3C; }

	// Slot 4: the IsMoving flag.
	// gamemd 0x75AB30 WalkLocomotionClass::Is_Moving()
	bool Is_Moving() override { return IsMoving; }
	// Slot 5: MovingDestination while moving (slot 4), else the zero
	// coordinate.
	CoordStruct Destination() override;
	// Slot 6: HeadToCoord, or where the linked object is while that is the
	// zero coordinate.
	CoordStruct Head_To_Coord() override;
	// Slot 16: one step of the walk: Movement_AI(true) with InProcessing
	// set meanwhile; then whether the walker is moving (slot 4).
	bool Process() override;
	// Slot 17: nothing for a linked object under EMP (slot 223) or being
	// warped out or in (slots 117, 118). Otherwise `to` becomes the
	// destination; a destination on a bridge head cell (Flags 0x100 of
	// the cell under its X and Y) is raised by the height of 60 pixels
	// (TacticalClass::HeightFromPixels) and the walker is moving. The zero
	// coordinate as `to`: when no cell is headed for either, the walker
	// stops moving (and the linked object's slot 339 runs when it was).
	void Move_To(CoordStruct to) override;
	// Slot 30: the walker heads for `coord` (Set_Head_To_Coord); then,
	// when it heads for no cell and has no destination, it stops moving
	// (the linked object's slot 339 when it was moving before).
	void Force_Immediate_Destination(CoordStruct coord) override;
	// Slot 40: whether the cell headed for (slot 6) is `to`'s (the 16-bit
	// cell numbers, leptons divided toward zero) and the heights differ by
	// at most one level (the copy at 0xB45C28; the difference wraps as
	// 32-bit arithmetic does).
	bool Is_Moving_Here(CoordStruct to) override;

	// (?) The walk step itself (4,988 bytes; `unknown` is 1 from Process).
	// Not converted: it needs Set_Head_To_Coord; a pending seam
	// (runtime/pending.h) whose test handler has the signature
	// void(WalkLocomotionClass *, bool). Named by behavior (YRpp's comment
	// on InProcessing names it).
	void Movement_AI(bool unknown);
	// (?) Makes `coord` the coordinate headed for, after marking the
	// occupation (1,019 bytes; it collects crates, CellClass::CollectCrate
	// the lower range's, and asks the upper range's 0x6B0880). Not
	// converted; a pending seam whose test handler has the signature
	// bool(WalkLocomotionClass *, CoordStruct const *). Named by behavior.
	bool Set_Head_To_Coord(CoordStruct const & coord);

	// Slot 18: no destination; when no cell is headed for either, the
	// walker is at rest (IsMoving and IsReallyMoving cleared) and the
	// linked object's slot 339 is called.
	void Stop_Moving() override;
	// Slot 19: the linked object's body (PrimaryFacing) looks toward
	// `facing` at once (FacingClass::SetCurrent).
	void Do_Turn(DirStruct facing) override;
	// Slot 29: 2 (Layer::Ground).
	// gamemd 0x75C7E0 WalkLocomotionClass::In_Which_Layer()
	Layer In_Which_Layer() override { return Layer::Ground; }
	// Slot 32: moving (slot 4), the linked object's SpeedPercentage above
	// 0 and a cell headed for.
	bool Is_Moving_Now() override;
	// Slot 39: taking the object off the map (MarkType::Up) clears the
	// occupation bits at Head_To_Coord (the object's slot 61); any other
	// mark does nothing.
	void Mark_All_Occupation_Bits(MarkType mark) override;
	// Slot 42: the IsReallyMoving flag.
	// gamemd 0x75CB20 WalkLocomotionClass::Is_Really_Moving_Now()
	bool Is_Really_Moving_Now() override { return IsReallyMoving; }
	// Slot 43: clears IsReallyMoving.
	// gamemd 0x75CBC0 WalkLocomotionClass::Stop_Movement_Animation()
	void Stop_Movement_Animation() override { IsReallyMoving = false; }
	// Slot 44: no destination and no cell headed for.
	void Limbo() override;

	// IPiggyback slot 3: 0x80004003 without `pointer`; 0x80004005 (E_FAIL)
	// when a locomotor is already underneath; else that locomotor is kept,
	// with one more reference, answering 0.
	long Begin_Piggyback(LocomotionClass * pointer) override;
	// IPiggyback slot 4: 0x80004003 without `pointer`; the locomotor
	// underneath is handed over in `*pointer` (its reference with it)
	// answering 0, or 1 (S_FALSE) when there is none.
	long End_Piggyback(LocomotionClass ** pointer) override;
	// IPiggyback slot 5: at rest (slot 4), riding on a locomotor, not in
	// the middle of its own movement step (InProcessing) and the linked
	// object not held by a locomotor (IsAttackedByLocomotor).
	bool Is_Ok_To_End() override;
	// IPiggyback slot 6: the class id of the locomotor underneath, or this
	// one's own without one (LocomotionClass::Piggyback_CLSID_Of).
	long Piggyback_CLSID(ClassID * classId) override;
	// IPiggyback slot 7.
	bool Is_Piggybacking() override;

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
