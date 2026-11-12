#pragma once

#include "locomotion/locomotionclass.h"

// The locomotor of aircraft (YRpp FlyLocomotionClass.h; class id
// {4A582746-9839-11D1-B709-00A024DDAFD1}, vtables 0x7E8AC0
// (IPersistStream) and 0x7E89F4 (ILocomotion), 0x60 bytes). One object
// stands for both interface pointers, as in LocomotionClass; the field
// offsets are the executable's, from the start of the object.
//
// Not yet converted (the base's bodies answer meanwhile, as for
// TeleportLocomotionClass, and the slots are not declared): Draw_Matrix
// (9, 0x4CF610), Shadow_Matrix (10, 0x4CFB00), Draw_Point (11, 0x4CF830),
// Process (16, 0x4CCB40), Move_To (17, 0x4CCC80), Stop_Moving (18,
// 0x4CCFD0) and Acquire_Hunter_Seeker_Target (37, 0x4CFE80).
class FlyLocomotionClass : public LocomotionClass
{
public:
	// The base's part; no destination (the zero coordinate at 0x8B3C78),
	// every flag and number cleared.
	FlyLocomotionClass();

	// IPersistStream slot 8, the deleting destructor: the vtables, the
	// base's part (0x55A6F0), then the memory.
	~FlyLocomotionClass() override;

	// IPersist slot 3: the class id; 0x80004003 (E_POINTER) without `id`.
	long GetClassID(ClassID * id) override;
	// IPersistStream slot 5: the base's worker (Load_Image), whose answer
	// it gives; the executable stores the two vtables again after a load
	// that succeeded.
	long Load(IStream * stream) override;
	// IPersistStream slot 9.
	// gamemd 0x4D0390 FlyLocomotionClass::Size()
	int Size() override { return 0x60; }

	// Slot 3: the base's link; when that succeeds, AirportBound is the
	// object's (an aircraft whose type is AirportBound), false for any
	// other object or none.
	int Link_To_Object(void * object) override;
	// Slot 4: told to move, or the linked object pitched up (PitchAngle
	// over 0).
	bool Is_Moving() override;
	// Slot 5: MovingDestination while moving (slot 4), else the zero
	// coordinate.
	CoordStruct Destination() override;
	// Slot 12: (0, 0): the shadow is drawn right below the body.
	Point2D Shadow_Point() override;
	// Slot 19: the linked object's turret facing (SecondaryFacing) is set
	// to `facing` at once (FacingClass::SetCurrent).
	void Do_Turn(DirStruct facing) override;
	// Slot 23: an aircraft in flight (slot 4) starts to drift (a turn of
	// 20 to 30 a frame either way, see Drift) and stops (slot 18); then
	// the base's Power_Off, whose answer it gives.
	bool Power_Off() override;
	// Slot 24: the base's answer.
	bool Is_Powered() override;
	// Slot 25: anything but a HunterSeeker.
	bool Is_Ion_Sensitive() override;
	// Slot 29: Top (4) above the ground, Ground (2) on it.
	Layer In_Which_Layer() override;
	// Slot 32: a CurrentSpeed other than 0 (NaN counts as 0).
	bool Is_Moving_Now() override;
	// Slot 33: the type's Speed times CurrentSpeed, truncated.
	int Apparent_Speed() override;
	// Slot 36: 1 landing, 0 taking off, 2 flying (slot 4), 3 otherwise.
	int Get_Status() override;

	// (?) Not landing, and (taking off) at least half way up to the
	// flight level. Named by behavior; nothing in the executable calls it.
	bool Is_Clear_Of_Ground() const;
	// (?) Starts a drift: unknown_bool_53 set and a turn of 20 to 30 a
	// frame, either way at even odds, put in unknown_54. Named by behavior;
	// nothing in the executable calls it.
	void Start_Drift();
	// (?) What Process (0x4CCB40) calls each frame: a drifting aircraft
	// that is alive turns by unknown_54 (in 256ths of the direction word)
	// while it has no power, the turn easing toward 0 by one a frame; with
	// power again the drift ends and the cell under it activates its
	// veins (CellClass::ActivateVeins). Named by behavior.
	void Drift();
	// (?) Takes off (Move_To calls it): nothing for an object under EMP,
	// paralyzed, being warped out or warping in. Otherwise taking off, not
	// landing; an aircraft with no last flight cell is added to the
	// aircraft tracker; the flight level is the type's; on the ground the
	// body is turned at once to where the turret wants to face; the type's
	// AuxSound1 plays where it is. Named by behavior.
	void Take_Off();
	// (?) Lands (Move_To and Process call it): an object on another
	// mission than Enter whose planned path has a next node goes on with
	// it instead; an AirportBound aircraft not in radio contact with the
	// building under it goes idle (slot 289); otherwise landing, not taking
	// off, flight level 0. Named by behavior.
	void Land();

	// YRpp's names.
	bool AirportBound = false;                 // +0x18
	CoordStruct MovingDestination{0, 0, 0};    // +0x1C
	CoordStruct XYZ2{0, 0, 0};                 // +0x28
	bool HasMoveOrder = false;                 // +0x34
	int FlightLevel = 0;                       // +0x38
	double TargetSpeed = 0.0;                  // +0x40
	double CurrentSpeed = 0.0;                 // +0x48
	bool IsTakingOff = false;                  // +0x50  YRpp: char
	bool IsLanding = false;                    // +0x51
	bool WasLanding = false;                   // +0x52
	bool unknown_bool_53 = false;              // +0x53  drifting (see Drift)
	int unknown_54 = 0;                        // +0x54  the drift's turn
	int unknown_58 = 0;                        // +0x58
	bool IsElevating = false;                  // +0x5C
	bool unknown_bool_5D = false;              // +0x5D  not set by the constructor
	bool unknown_bool_5E = false;              // +0x5E
	bool unknown_bool_5F = false;              // +0x5F

	// The memory image (see LocomotionClass): the base's part and the
	// fields above.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;
};
