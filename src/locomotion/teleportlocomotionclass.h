#pragma once

#include "locomotion/locomotionclass.h"
#include "object/objectclass.h"
#include "runtime/timer.h"

// The locomotor of chrono-shifting units (YRpp TeleportLocomotionClass.h;
// class id {4A582747-9839-11D1-B709-00A024DDAFD1}, vtables 0x7F50CC
// (IPersistStream), 0x7F5000 (ILocomotion) and 0x7F4FDC (IPiggyback, at
// +0x18), 0x4C bytes). One object stands for all three interface
// pointers, as in LocomotionClass; the field offsets are the executable's,
// from the start of the object.
//
// Not yet converted (the base's body answers meanwhile): Process (16,
// 0x7192F0, with its helpers 0x718260 and 0x7187A0); the search behind
// Move_To (Find_Destination, 0x718B70) is a pending call.
class TeleportLocomotionClass : public LocomotionClass, public IPiggyback
{
public:
	// The base's part; no destination and no marked position (the zero
	// coordinate at 0xB0EBF8), at rest, state 0, a timer stamped with the
	// current frame and no time, nothing underneath.
	TeleportLocomotionClass();

	// IPersistStream slot 8, the deleting destructor: the locomotor
	// underneath is released, then the base's part (0x55A6F0) and the
	// memory.
	~TeleportLocomotionClass() override;

	// IUnknown slot 0: the base's answer; an id the base does not know
	// answers this object's IPiggyback part for IPiggyback, with one more
	// reference, and 0x80004002 (E_NOINTERFACE) otherwise.
	long QueryInterface(ClassID const & interfaceId, void ** out) override;
	// Slots 1 and 2: the base's count.
	unsigned long AddRef() override;
	unsigned long Release() override;

	// IPersist slot 3: the class id; 0x80004003 (E_POINTER) without `id`.
	long GetClassID(ClassID * id) override;
	// IPersistStream slot 5: the base's worker (Load_Image); after a load
	// that succeeded the timer is made anew (stamped with the current
	// frame, no time: what was saved is lost) and no locomotor is held;
	// then one byte is read, and when it is not 0 the locomotor saved after
	// it is made and loaded (Platform_OleLoadFromStream), whose HRESULT is
	// the answer then.
	long Load(IStream * stream) override;
	// IPersistStream slot 6: the base's Save, one byte saying whether a
	// locomotor is underneath, and that locomotor
	// (LocomotionClass::Save_With_Piggybackee).
	long Save(IStream * stream, int clearDirty) override;
	// IPersistStream slot 9.
	// gamemd 0x71A120 TeleportLocomotionClass::Size()
	int Size() override { return 0x4C; }
	// (?) The class's own slot 10 of the first vtable (YRpp vt_entry_28;
	// Process calls it): once the timer has run out the object is no
	// longer warping out; one without a target hurries its targeting
	// timer (TechnoClass::HurryTargetingTimer) and looks for one nearby
	// (0x709480), going idle (slot 289) when it finds none; a State above
	// 0 then moves on by one. Named by behavior.
	virtual void Warp_Timer_AI();
	// The class's own slot 11 of the first vtable (YRpp's name): not
	// moving (ILocomotion slot 4).
	virtual bool IsStill();

	// Slot 4: Moving is exactly 1.
	bool Is_Moving() override;
	// Slot 5: MovingDestination while moving (slot 4), else where the
	// linked object is.
	CoordStruct Destination() override;
	// Slot 17: an object under EMP, paralyzed, being warped out or warping
	// in only forgets its Destination (FootClass +0x5A4, written directly).
	// Otherwise an infantry being unlimboed first has the content of the
	// cell at `to` scattered (CellClass::ScatterContent toward the zero
	// coordinate); then the spot is searched (Find_Destination, into
	// LastCoords). None found: the object's destination is cleared (slot
	// 288 with none, true); else it is moving toward that spot.
	void Move_To(CoordStruct to) override;
	// Slot 18: no destination (the zero coordinate), not moving, and
	// unknown_bool_36 cleared.
	void Stop_Moving() override;
	// Slot 19: the linked object's body (PrimaryFacing) is told to turn
	// toward `facing` (FacingClass::SetDesired).
	void Do_Turn(DirStruct facing) override;
	// Slot 29: 2 (Layer::Ground).
	// gamemd 0x719E20 TeleportLocomotionClass::In_Which_Layer()
	Layer In_Which_Layer() override { return Layer::Ground; }
	// Slot 39: taking the object off the map (MarkType::Up) clears the
	// occupation bits at Head_To_Coord (the object's slot 61); any other
	// mark does nothing.
	void Mark_All_Occupation_Bits(MarkType mark) override;

	// IPiggyback slot 3: 0x80004003 without `pointer`; 0x80004005 (E_FAIL)
	// when a locomotor is already underneath; else that locomotor is kept,
	// with one more reference, answering 0.
	long Begin_Piggyback(LocomotionClass * pointer) override;
	// IPiggyback slot 4: 0x80004003 without `pointer`. The linked object,
	// when there is one, loses BeingManipulatedBy and ChronoWarpedByHouse.
	// Then the locomotor underneath is handed over in `*pointer` (its
	// reference with it) answering 0, or 1 (S_FALSE) when there is none.
	long End_Piggyback(LocomotionClass ** pointer) override;
	// IPiggyback slot 5: at rest (slot 4), riding on a locomotor,
	// unknown_bool_35 clear, the linked object not immobilized, State 0
	// and the object not held by a locomotor (IsAttackedByLocomotor).
	bool Is_Ok_To_End() override;
	// IPiggyback slot 6: the class id of the locomotor underneath, or this
	// one's own without one (LocomotionClass::Piggyback_CLSID_Of).
	long Piggyback_CLSID(ClassID * classId) override;
	// IPiggyback slot 7.
	bool Is_Piggybacking() override;

	// (?) Where the warp ends for `to` (1,870 bytes; the answer goes to
	// LastCoords). Not converted yet: the pending call (0x718B70). Named
	// by behavior.
	bool Find_Destination(CoordStruct const & to);

	// YRpp's names.
	CoordStruct MovingDestination{0, 0, 0};  // +0x1C  current destination
	CoordStruct LastCoords{0, 0, 0};         // +0x28  YRpp: "marked occupation bits there"
	bool Moving = false;                     // +0x34
	bool unknown_bool_35 = false;            // +0x35  blocks Is_Ok_To_End while set
	bool unknown_bool_36 = false;            // +0x36
	int State = 0;                           // +0x38
	CDTimerClass Timer;                      // +0x3C
	LocomotionClass * Piggybackee = nullptr; // +0x48 the locomotor underneath (an ILocomotion pointer)

	// The memory image (see LocomotionClass): the base's part, the
	// IPiggyback vtable at +0x18 and the fields above.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;
};
