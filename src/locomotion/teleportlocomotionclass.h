#pragma once

#include "locomotion/locomotionclass.h"
#include "object/objectclass.h"
#include "runtime/timer.h"

// The locomotor of chrono-shifting units (YRpp TeleportLocomotionClass.h;
// class id {4A582747-9839-11D1-B709-00A024DDAFD1}, vtables 0x7F50CC
// (IPersistStream), 0x7F5000 (ILocomotion) and 0x7F4FDC (IPiggyback, at
// +0x18), 0x4C bytes). One object stands for all three interface
// pointers, as in LocomotionClass; the field offsets are the executable's,
// from the start of the object. Every function of its own is converted.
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
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override;
	// Slots 1 and 2: the base's count.
	unsigned long OPENYR_SYSTEM_CALL AddRef() override;
	unsigned long OPENYR_SYSTEM_CALL Release() override;

	// IPersist slot 3: the class id; 0x80004003 (E_POINTER) without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) override;
	// IPersistStream slot 5: the base's worker (Load_Image); after a load
	// that succeeded the timer is made anew (stamped with the current
	// frame, no time: what was saved is lost) and no locomotor is held;
	// then one byte is read, and when it is not 0 the locomotor saved after
	// it is made and loaded (Platform_OleLoadFromStream), whose HRESULT is
	// the answer then.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;
	// IPersistStream slot 6: the base's Save, one byte saying whether a
	// locomotor is underneath, and that locomotor
	// (LocomotionClass::Save_With_Piggybackee).
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;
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
	bool OPENYR_SYSTEM_CALL Is_Moving() override;
	// Slot 5: MovingDestination while moving (slot 4), else where the
	// linked object is.
	CoordStruct OPENYR_SYSTEM_CALL Destination() override;
	// Slot 17: an object under EMP, paralyzed, being warped out or warping
	// in only forgets its Destination (FootClass +0x5A4, written directly).
	// Otherwise an infantry being unlimboed first has the content of the
	// cell at `to` scattered (CellClass::ScatterContent toward the zero
	// coordinate); then the spot is searched (Find_Destination, into
	// LastCoords). None found: the object's destination is cleared (slot
	// 288 with none, true); else it is moving toward that spot.
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override;
	// Slot 16: always false. An object phasing in (WarpingOut) at State 0
	// with no pending state (TechnoClass +0x280) waits for its timer
	// (Warp_Timer_AI); with one, State takes it. An immobilized object (held
	// by a chrono legionnaire, IsImmobilized) at State 0 is marked
	// BeingWarpedOut, its timer set to 60 frames, State 1. Otherwise at
	// State 0 or below a moving object that is not already at LastCoords
	// (nor LastCoords the zero coordinate, which, like being there, only
	// clears the destination, slot 288, and stops it) jumps: it can no
	// longer be targeted (every bullet aimed at it loses its target), the
	// rules' WarpOut animation plays where it stands, the timer gets its
	// distance divided by the rules' ChronoDistanceFactor (ChronoTrigger;
	// else 0), at least ChronoMinimumDelay, which also applies under
	// ChronoRangeMinimum; it is WarpingOut (a chrono harvester: no time,
	// not warping); a parasite inside lets go; lifted (Mark Up), the type's
	// ChronoOutSound (else the rules') where it stood, put at LastCoords
	// (twice), on a bridge when that cell is a bridge head, height 0, put
	// down, ChronoInSound; then UpdatePosition(2), stopped, the crate there
	// collected, no destination, a WarpOut animation, the pending state
	// cleared. With State above 0 the legionnaire's warp runs: 1 and 6 wait
	// for the timer (Warp_Timer_AI moves State on); 2 phases out (WarpOut,
	// Mark Up, ChronoOutSound, WarpingOut, no longer held, not on a bridge)
	// and clears the landing at ChronoDestCoords (Clear_Landing), on to 4
	// when it is clear, else to 3, which tries again each frame (and sets
	// ChronoLockRemaining to the rules' ChronoDelay); 4 settles the landing
	// and puts the object there; 5 puts it there again, plays ChronoInSound,
	// marks it out of the playfield when its cell is outside the usable
	// area, lets the spot take its toll (Settle_At, unless a state is
	// pending) and, when it survives, stops it, forgets who warped it, its
	// archive target and destination, starts ChronoLockRemaining on the
	// timer and plays WarpOut; 7 ends it (State 0, not moving).
	bool OPENYR_SYSTEM_CALL Process() override;
	// Slot 18: no destination (the zero coordinate), not moving, and
	// unknown_bool_36 cleared.
	void OPENYR_SYSTEM_CALL Stop_Moving() override;
	// Slot 19: the linked object's body (PrimaryFacing) is told to turn
	// toward `facing` (FacingClass::SetDesired).
	void OPENYR_SYSTEM_CALL Do_Turn(DirStruct facing) override;
	// Slot 29: 2 (Layer::Ground).
	// gamemd 0x719E20 TeleportLocomotionClass::In_Which_Layer()
	Layer OPENYR_SYSTEM_CALL In_Which_Layer() override { return Layer::Ground; }
	// Slot 39: taking the object off the map (MarkType::Up) clears the
	// occupation bits at Head_To_Coord (the object's slot 61); any other
	// mark does nothing.
	void OPENYR_SYSTEM_CALL Mark_All_Occupation_Bits(MarkType mark) override;

	// IPiggyback slot 3: 0x80004003 without `pointer`; 0x80004005 (E_FAIL)
	// when a locomotor is already underneath; else that locomotor is kept,
	// with one more reference, answering 0.
	long OPENYR_SYSTEM_CALL Begin_Piggyback(LocomotionClass * pointer) override;
	// IPiggyback slot 4: 0x80004003 without `pointer`. The linked object,
	// when there is one, loses BeingManipulatedBy and ChronoWarpedByHouse.
	// Then the locomotor underneath is handed over in `*pointer` (its
	// reference with it) answering 0, or 1 (S_FALSE) when there is none.
	long OPENYR_SYSTEM_CALL End_Piggyback(LocomotionClass ** pointer) override;
	// IPiggyback slot 5: at rest (slot 4), riding on a locomotor,
	// unknown_bool_35 clear, the linked object not immobilized, State 0
	// and the object not held by a locomotor (IsAttackedByLocomotor).
	bool OPENYR_SYSTEM_CALL Is_Ok_To_End() override;
	// IPiggyback slot 6: the class id of the locomotor underneath, or this
	// one's own without one (LocomotionClass::Piggyback_CLSID_Of).
	long OPENYR_SYSTEM_CALL Piggyback_CLSID(ClassID * classId) override;
	// IPiggyback slot 7.
	bool OPENYR_SYSTEM_CALL Is_Piggybacking() override;

	// (?) Where the warp ends for `to`, kept in LastCoords. The occupation
	// marked at LastCoords (or where the object stands) is lifted first;
	// `to` the zero coordinate is no spot. An infantry takes its
	// subposition in the cell at `to` (CellClass::FindInfantrySubposition,
	// its own spot not refused when it is entering, capturing or
	// patrolling to the unit, aircraft or building there), none when it
	// may not stand there (slot 107); without one, and with a destination
	// object, the nearest free cell around that destination. Any other
	// object, not immobilized, takes the cell at `to` or, when it may not
	// stand there, the nearest free one (NearByLocation), its centre on
	// the ground; with none LastCoords stays. The occupation is marked at
	// LastCoords (true), or, when it is the zero coordinate, where the
	// object stands (false). Named by behavior.
	bool Find_Destination(CoordStruct const & to);

	// (?) The landing at `coords` for a legionnaire's warp (Process states
	// 2 to 4). Unless `settle`: every foot object in that cell (on the
	// bridge when the cell is a bridge head) dies (its whole Strength as
	// C4Warhead damage, defenses ignored), except that between two
	// infantry only one at exactly `coords` does; an iron-curtained one
	// kills the warping object instead; anything else, or a bridge head
	// without bit 0x200, blocks the landing. Blocked: ChronoDestCoords
	// moves to the same spot in the nearest free cell (NearByLocation, its
	// movement zone with Fly and Destroyer taken as Normal and
	// AmphibiousDestroyer as Amphibious), false. With `settle` the occupation
	// marked at LastCoords (or where it stands) is lifted, LastCoords takes
	// ChronoDestCoords on the ground, raised by a bridge's height and on the
	// bridge over a bridge head unless it was already on one (then neither),
	// and marked. Not blocked or settled: the occupation is marked at
	// LastCoords (or where it stands), true. Named by behavior.
	bool Clear_Landing(CoordStruct coords, bool settle);
	// (?) What the spot at `coords` does to the object after the warp
	// (Process state 5): an iron-curtained object there kills it (once
	// each). On water that it does not hover over (a powered hover unit
	// needs a powered-unit centre), not naval, not infantry, not under a
	// bridge head nor on a road: it sinks (IsSinking, stunned, its slave
	// manager killed and deleted), the kill booked for whoever warped it.
	// Otherwise, where it may not stand (slot 107 answers 7) or, naval, on
	// a bridge head or road: on a wet tile a non-infantry sinks (nothing
	// booked); anything else dies (its Strength as C4Warhead damage).
	// Named by behavior.
	void Settle_At(CoordStruct coords);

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
