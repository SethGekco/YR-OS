#pragma once

#include "locomotion/locomotionclass.h"
#include "runtime/timer.h"

// The locomotor of wheeled and tracked vehicles (YRpp
// DriveLocomotionClass.h; class id {4A582741-9839-11D1-B709-00A024DDAFD1},
// vtables 0x7E7F7C (IPersistStream), 0x7E7EB0 (ILocomotion) and 0x7E7E8C
// (IPiggyback, at +0x18), 0x70 bytes). One object stands for all three
// interface pointers, as in LocomotionClass; the field offsets are the
// executable's, from the start of the object.
class DriveLocomotionClass : public LocomotionClass, public IPiggyback
{
public:
	// The base's part; flat ground (both ramps 0), the slope timer stamped
	// with the current frame with nothing on it; no destination and no
	// coordinate headed to (the zero coordinate at 0x8A0790); no speed, no
	// track (-1, -1), every flag clear but UnLocked; nothing underneath.
	DriveLocomotionClass();

	// IPersistStream slot 8, the deleting destructor: the locomotor
	// underneath is released, then the base's part (0x55A6F0) and the
	// memory.
	~DriveLocomotionClass() override;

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
	// made and loaded (Platform_OleLoadFromStream, asked for ILocomotion),
	// whose HRESULT is the answer then.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// IPersistStream slot 6: the base's Save, whose failure is the answer;
	// then one byte saying whether a locomotor is underneath, and that
	// locomotor through Platform_OleSaveToStream (its class id, then its
	// own Save), whose HRESULT is the answer then. Without one the answer
	// is the base's.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// IPersistStream slot 9.
	// gamemd 0x4B4CF0 DriveLocomotionClass::Size()
	int Size() override { return 0x70; }

	// Slot 4: a destination is set, or the coordinate headed to is set and
	// is not where the linked object stands (X and Y; the height is not
	// compared).
	bool OPENYR_SYSTEM_CALL Is_Moving() override;
	// Slot 5: MovingDestination, set or not.
	CoordStruct OPENYR_SYSTEM_CALL Destination() override;
	// Slot 6: HeadToCoord, or where the linked object is when it is unset.
	CoordStruct OPENYR_SYSTEM_CALL Head_To_Coord() override;
	// Slot 9: the slope matrix times the base's matrix, or the tilted
	// matrix with the slope matrix in it (LocomotionClass::
	// Sloped_Draw_Matrix with CurrentRamp, PreviousRamp, SlopeTimer and
	// SlopeRate).
	Matrix3D OPENYR_SYSTEM_CALL Draw_Matrix(VoxelIndexKey * key) override;
	// Slot 10: the base's matrix; the cache key is voided first while the
	// body is still tipping onto a new slope (the slope timer has frames
	// left) or is tilted (either angle at least 0.005 radians either way).
	Matrix3D OPENYR_SYSTEM_CALL Shadow_Matrix(VoxelIndexKey * key) override;
	// Slot 14: xor eax, eax.
	// gamemd 0x4B4870 DriveLocomotionClass::Z_Adjust()
	int OPENYR_SYSTEM_CALL Z_Adjust() override { return 0; }
	// Slot 15: the base's answer (2), through a call of its body.
	int OPENYR_SYSTEM_CALL Z_Gradient() override;
	// Slot 16: a frame of driving (DriveTrack::Process): the slope taken,
	// the track driven and the next one started, the move given up at an
	// arrived destination or one in another zone; the wake every tenth
	// frame on water. Answers Is_Moving (slot 4), or false when the
	// vehicle stopped, died or went idle on the way.
	bool OPENYR_SYSTEM_CALL Process() override;
	// Slot 17: takes `to` as MovingDestination, unless the linked object
	// is under EMP, paralyzed, being warped out or warping in. A set
	// destination whose cell is a bridge head is raised by the bridge's
	// height (four levels, this file's copy at 0x8A07C4).
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override;
	// Slot 18: no destination any more (the zero coordinate), and a speed
	// of at most 0.3. While heading somewhere, a train's engine (its type
	// IsTrain, itself no FollowerCar) stops the cars that follow it.
	void OPENYR_SYSTEM_CALL Stop_Moving() override;
	// Slot 19: turns the linked object's body (PrimaryFacing) toward
	// `facing`.
	void OPENYR_SYSTEM_CALL Do_Turn(DirStruct facing) override;
	// Slot 20: takes the slope of the cell the linked object stands in
	// (its slot 111) through Force_New_Slope (slot 31).
	void OPENYR_SYSTEM_CALL Unlimbo() override;
	// Slot 28: onto turn track `track` at its start, heading for `coord`
	// (driving); the crate in that cell is collected (CellClass::
	// CollectCrate, 0x481A00). Collected by an object on the map: it is
	// marked down there and on the track, `coord` is the destination and
	// the speed 1. Otherwise a live object gives the coordinate up again.
	// The zero coordinate: only the track is taken.
	void OPENYR_SYSTEM_CALL Force_Track(int track, CoordStruct coord) override;
	// Slot 29: mov eax, 2.
	// gamemd 0x4B4820 DriveLocomotionClass::In_Which_Layer()
	Layer OPENYR_SYSTEM_CALL In_Which_Layer() override { return static_cast<Layer>(2); } // Layer::Ground
	// Slot 31: both ramps become `ramp` at once: the slope timer is
	// stamped with the current frame with nothing on it and its rate
	// cleared.
	void OPENYR_SYSTEM_CALL Force_New_Slope(int ramp) override;
	// Slot 32: the body is still turning, or the vehicle is moving (slot
	// 4) toward a set HeadToCoord at a speed over 0 (the linked object's
	// GetCurrentSpeed).
	bool OPENYR_SYSTEM_CALL Is_Moving_Now() override;
	// Slot 39: Mark_Track_Occupation at HeadToCoord, when it is set.
	void OPENYR_SYSTEM_CALL Mark_All_Occupation_Bits(MarkType mark) override;
	// Slot 40: heading somewhere (slot 6), and `to` is in the cell headed
	// for and at most a level from its height; or, short of the point where
	// the current (normal) track enters its next cell, in that cell and at
	// most a level from the height of the linked object.
	bool OPENYR_SYSTEM_CALL Is_Moving_Here(CoordStruct to) override;
	// Slot 41: at the jump point of the turn track, and the first step of
	// the linked object's path (PathDirections[0], 0 to 7) turns from the
	// turn's facing to one whose turn track has an entry.
	bool OPENYR_SYSTEM_CALL Will_Jump_Tracks() override;
	// Slots 45 and 46: clear and set UnLocked.
	void OPENYR_SYSTEM_CALL Lock() override;
	void OPENYR_SYSTEM_CALL Unlock() override;
	// Slots 47 to 49: TrackNumber, TrackIndex, SpeedAccum.
	int OPENYR_SYSTEM_CALL Get_Track_Number() override;
	int OPENYR_SYSTEM_CALL Get_Track_Index() override;
	int OPENYR_SYSTEM_CALL Get_Speed_Accum() override;

	// IPiggyback slot 3: 0x80004003 without `pointer`; 0x80004005 (E_FAIL)
	// when a locomotor is already underneath; else that locomotor is kept,
	// with one more reference, answering 0.
	long OPENYR_SYSTEM_CALL Begin_Piggyback(LocomotionClass * pointer) override;
	// IPiggyback slot 4: 0x80004003 without `pointer`; the locomotor
	// underneath is handed over in `*pointer` (its reference with it)
	// answering 0, or 1 (S_FALSE) when there is none.
	long OPENYR_SYSTEM_CALL End_Piggyback(LocomotionClass ** pointer) override;
	// IPiggyback slot 5: at rest (slot 4), riding on a locomotor,
	// UnLocked, and the linked object not held (IsAttackedByLocomotor
	// clear).
	bool OPENYR_SYSTEM_CALL Is_Ok_To_End() override;
	// IPiggyback slot 6: the class id of the locomotor underneath, or this
	// one's own without one, asked through IPersist; 0x80004003
	// (E_POINTER) without `classId`, 0x80004005 (E_FAIL) when the object
	// asked does not answer for IPersist.
	long OPENYR_SYSTEM_CALL Piggyback_CLSID(ClassID * classId) override;
	// IPiggyback slot 7.
	bool OPENYR_SYSTEM_CALL Is_Piggybacking() override;

	// (?) The point `offset` of the current turn track turned to fit it
	// (DriveTrack::Track_Point_Coord), from HeadToCoord. 0x4B4780.
	Point2D Track_Point_Coord(Point2D const & offset, int & face) const;

	// (?) 0x4B4800: whether `cell` can be made passable for the object the
	// locomotor drives (LinkedTo): MapClass::MakeTraversable (0x578AD0) on
	// the map, its answer passed on. Nothing calls it. Named by behavior.
	bool Make_Traversable(CellStruct cell) const;
	// (?) Marks or unmarks the linked object at `coord` and at the point
	// where the current track enters its next cell (DriveTrack::
	// Mark_Track_Occupation). 0x4B0AD0.
	void Mark_Track_Occupation(CoordStruct const & coord, MarkType mark);
	// (?) The track step (DriveTrack::Drive_Along_Track): the speed set and
	// the vehicle moved along its track; true when it went idle or left
	// the map at the end of the track. 0x4B0F20.
	bool Drive_Along_Track(bool again);
	// (?) The start of the next track (DriveTrack::Start_Next_Track), from
	// the path; true to try again next frame, `stop` set when the vehicle
	// went idle or lost its object. 0x4B2630.
	bool Start_Next_Track(bool & stop, bool retry, bool straight);
	// (?) No queued destinations: the destination dropped (false);
	// otherwise the motion aborted and EnterIdleMode's answer. 0x4B4890.
	bool Give_Up_Move();

	// (?) 0x4AF9B0: the slope matrix alone (Sloped_Draw_Matrix's): the
	// identity; while tipping (a SlopeRate, Slope_Progress under 1 or a
	// NaN) the blend from PreviousRamp to CurrentRamp (0x755A40); else, for
	// a CurrentRamp other than 0, its ramp matrix (0x7559B0). No caller in
	// the executable. Named by behavior.
	Matrix3D Slope_Matrix() const;

	// (?) 0x4AFAA0: how far the body has tipped onto its new slope: 1 with
	// no SlopeRate, else (rate - frames left on SlopeTimer) / rate. No
	// caller in the executable. Named by behavior.
	double Slope_Progress() const;

	// (?) 0x4AFB00: a `ramp` other than CurrentRamp becomes it, the old
	// one PreviousRamp, and the tipping starts over three frames
	// (SlopeTimer from now with 3 left, SlopeRate 3; the timer's clock word
	// gets an uninitialized stack word in the original, left alone here).
	// Nothing for the same ramp. No caller in the executable. Named by
	// behavior.
	void Start_Slope(int ramp);

	// (?) 0x4AFED0: fully tipped (Slope_Progress exactly 1) and upright
	// (each of the techno's angles under 0.005 radians either way, a NaN
	// counted as under). No caller in the executable. Named by behavior.
	bool Is_Upright() const;

	// (?) 0x4B0DA0: HeadToCoord cleared (the zero coordinate, IsDriving
	// false) when it was set; whether it was. No caller in the executable.
	// Named by behavior.
	bool Clear_Head_To();

	// (?) 0x4B0DF0: HeadToCoord cleared as Clear_Head_To does; then a
	// `coord` other than zero becomes it (IsDriving true). When the cell
	// there gives its crate to the object (CellClass::CollectCrate) and the
	// object is out of limbo, the track there is marked down
	// (Mark_Track_Occupation) and the answer is true; otherwise a live
	// object (+0x90) has HeadToCoord cleared again. False but for that
	// mark. No caller in the executable. Named by behavior.
	bool Set_Head_To(CoordStruct const & coord);

	// YRpp's names (its Destination is MovingDestination here, the name of
	// slot 5; its RateTimer SlopeTimer is the timer and the rate).
	int CurrentRamp = 0;                    // +0x1C
	int PreviousRamp = 0;                   // +0x20
	CDTimerClass SlopeTimer;                // +0x24  frames left of tipping onto a new slope
	int SlopeRate = 0;                      // +0x30  the frames that tipping takes in all
	CoordStruct MovingDestination{0, 0, 0}; // +0x34
	CoordStruct HeadToCoord{0, 0, 0};       // +0x40
	int SpeedAccum = 0;                     // +0x4C
	double movementspeed_50 = 0.0;          // +0x50
	int TrackNumber = -1;                   // +0x58
	int TrackIndex = -1;                    // +0x5C
	bool IsOnShortTrack = false;            // +0x60
	bool IsTurretLockedDown = false;        // +0x61
	bool IsRotating = false;                // +0x62
	bool IsDriving = false;                 // +0x63
	bool IsRocking = false;                 // +0x64
	bool UnLocked = true;                   // +0x65
	LocomotionClass * Piggybackee = nullptr; // +0x68 the locomotor underneath (an ILocomotion pointer)

	// The memory image (see LocomotionClass): the base's part, the
	// IPiggyback vtable at +0x18 and the fields above.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;
};
