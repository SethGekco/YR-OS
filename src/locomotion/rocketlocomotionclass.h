#pragma once

#include "locomotion/locomotionclass.h"
#include "runtime/timer.h"

struct RocketStruct;

// The locomotor of the missiles the Spawner launches (V3 rocket, Dreadnought
// and Boomer missiles; YRpp RocketLocomotionClass.h; class id
// {B7B49766-E576-11D3-9BD9-00104B972FE8}, vtables 0x7F0BE8
// (IPersistStream) and 0x7F0B1C (ILocomotion), 0x60 bytes). One object
// stands for both interface pointers, as in LocomotionClass; the field
// offsets are the executable's, from the start of the object.
//
// The flight follows the linked aircraft type's RocketStruct of the rules
// (V3Rocket, CMisl, or DMisl for any other type): it pauses (state 1),
// tilts to its launch pitch (2; a CMisl rises in place instead, 6),
// accelerates up to its altitude (3), flies to the destination (4), and
// dives (5).
//
// Every function of its own is converted.
class RocketLocomotionClass : public LocomotionClass
{
public:
	// The base's part; no destination (the zero coordinate at 0xB04E38),
	// both timers stamped with the current frame and no time, no rate,
	// state 0, no speed, no pitch; unknown_bool_4C set.
	RocketLocomotionClass();

	// IPersistStream slot 8, the deleting destructor: the vtables, the
	// base's part (0x55A6F0), then the memory.
	~RocketLocomotionClass() override;

	// IPersist slot 3: the class id; 0x80004003 (E_POINTER) without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;
	// IPersistStream slot 5: the base's worker (Load_Image), whose answer
	// it gives. After a load that succeeded the trailer timer is made
	// anew (stamped with the current frame, no time).
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;
	// IPersistStream slot 9.
	// gamemd 0x6635B0 RocketLocomotionClass::Size()
	int Size() const override { return 0x60; }

	// Slot 4: a destination is set.
	bool OPENYR_SYSTEM_CALL Is_Moving() override;
	// Slot 5: MovingDestination, set or not.
	CoordStruct OPENYR_SYSTEM_CALL Destination() override;
	// Slot 9: the facing's turn about Z, then the pitch's (negated) about
	// Y. With a key: a pitched rocket marks it 0x20 at the struct's initial
	// pitch, 0x40 at its final one, and spoils it (-1) in between; the
	// facing (of 32) is then ORed in, also into a spoiled key.
	Matrix3D OPENYR_SYSTEM_CALL Draw_Matrix(VoxelIndexKey * key) override;
	// Slot 16: one frame of the flight, by MissionState. 1, the pause: no
	// speed, the spawner's veterancy noted (SpawnerIsElite); a Dreadnought
	// missile (the CMisl's type) smokes (V3TAKOFF) every 24 frames and is
	// lifted, handed to the display and put down once (unknown_bool_4C
	// cleared), any other is flagged; the pause over (the mission timer's
	// share of its rate run, 1.0 without a rate), the tilt (2) or the
	// Dreadnought's rise (6) for TiltFrames. 2, the tilt: no speed; the
	// pitch blends from PitchInitial to PitchFinal (times pi/2) with the
	// share run; over, at the final pitch it climbs (3), into the aircraft
	// tracker when its last flight cell is the zero cell, the takeoff smoke
	// and the type's AuxSound1. 6, the rise: smoke every 24 frames,
	// RaiseRate up where the cell is legal; over, the final pitch, the
	// sound and the tracker when untracked, the trail timer run out, the
	// climb. 3, the climb: lifted and resubmitted when not flagged (then
	// flagged), Acceleration added up to the type's Speed; at Altitude the
	// flight (4), the level distance noted (unknown_58). 4, the flight: on
	// the ground it explodes (false); faster; a LazyCurve rocket with a
	// noted distance stops when Has_Hit (false), else its pitch blends the
	// pitch toward the destination with the final pitch by the distance
	// left; otherwise the pitch falls by TurnRate to level and it dives (5)
	// once the distance (at its own height) is at most its height over the
	// destination; it turns (SetDesired) toward the destination. 5, the
	// dive: stops when Has_Hit (false), else the pitch turns toward the
	// destination by at most TurnRate. Then, under way (slot 32), the trail
	// (V3TRAIL) every 3 frames; with a speed, moved Position_After(the
	// speed truncated) where the cell is legal, a live rocket's cell change
	// told to the tracker, and one with no Health left explodes. The
	// answer is Is_Moving (slot 4).
	bool OPENYR_SYSTEM_CALL Process() override;
	// Slot 17: a rocket without a destination takes `to` and starts: the
	// pause (state 1, PauseFrames) or, with no pause, the tilt (state 2,
	// TiltFrames) on the mission timer, at the struct's initial pitch. A
	// rocket under way ignores it.
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override;
	// Slot 18: nothing (a rocket cannot be stopped).
	// gamemd 0x6633C0 RocketLocomotionClass::Stop_Moving()
	void OPENYR_SYSTEM_CALL Stop_Moving() override {}
	// Slot 29: Air (3).
	Layer OPENYR_SYSTEM_CALL In_Which_Layer() override;
	// Slot 32: accelerating, flying or diving (states 3 to 5).
	bool OPENYR_SYSTEM_CALL Is_Moving_Now() override;

	// (?) Where the rocket will be after `distance` leptons along its
	// heading (the linked object's PrimaryFacing) and pitch: the distance
	// split by the pitch's cosine and sine, the level part by the
	// heading's. Named by behavior; nothing in the executable calls it.
	CoordStruct * Position_After(CoordStruct * result, int distance) const;

	// (?) Whether the rocket has come down, and if so it explodes: its
	// nose (BodyLength along the pitch above the location) at or below the
	// destination's height; or, over a bridge head cell whose height is the
	// destination's, within a bridge's height of it; or the rocket at or
	// below the ground. Named by behavior (Process calls it).
	bool Has_Hit(RocketStruct const & rocket);
	// (?) The pitch toward the destination: the arc tangent of the height
	// difference over the level distance, -pi/2 when the destination is
	// straight below or above. Named by behavior (Process calls it).
	double Pitch_To_Destination() const;
	// (?) The rocket's end: out of the aircraft tracker, the explosion
	// animation at its nose, the flash, the damage around (the rocket the
	// source, no house), then the rocket gone for good. The warhead and
	// damage are the struct's, elite ones for an elite spawner. Named by
	// behavior.
	void Explode();

	// The rules' RocketStruct for the linked aircraft's type: V3Rocket or
	// CMisl when it is theirs, DMisl for any other. Not a game function
	// (each user has it in line).
	RocketStruct const & Rocket() const;

	// YRpp's names (the layout is YRpp's; its offsets in the names are
	// not).
	CoordStruct MovingDestination{0, 0, 0}; // +0x18
	CDTimerClass MissionTimer;              // +0x24  YRpp RateTimer MissionTimer: the countdown,
	int MissionRate = 0;                    // +0x30  and the frames it was started with
	CDTimerClass TrailerTimer;              // +0x34
	int MissionState = 0;                   // +0x40
	int unknown_44 = 0;                     // +0x44  not set by the constructor
	double CurrentSpeed = 0.0;              // +0x48
	bool unknown_bool_4C = true;            // +0x50
	bool SpawnerIsElite = false;            // +0x51
	float CurrentPitch = 0.0f;              // +0x54
	int unknown_58 = 0;                     // +0x58
	int unknown_5C = 0;                     // +0x5C  not set by the constructor

	// The memory image (see LocomotionClass): the base's part and the
	// fields above.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;
};
