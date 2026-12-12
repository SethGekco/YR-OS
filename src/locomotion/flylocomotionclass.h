#pragma once

#include "locomotion/locomotionclass.h"

// The locomotor of aircraft (YRpp FlyLocomotionClass.h; class id
// {4A582746-9839-11D1-B709-00A024DDAFD1}, vtables 0x7E8AC0
// (IPersistStream) and 0x7E89F4 (ILocomotion), 0x60 bytes). One object
// stands for both interface pointers, as in LocomotionClass; the field
// offsets are the executable's, from the start of the object.
//
// Every slot of its own is converted, and so are the helpers of Process.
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
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;
	// IPersistStream slot 5: the base's worker (Load_Image), whose answer
	// it gives; the executable stores the two vtables again after a load
	// that succeeded.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;
	// IPersistStream slot 9.
	// gamemd 0x4D0390 FlyLocomotionClass::Size()
	int Size() const override { return 0x60; }

	// Slot 3: the base's link; when that succeeds, AirportBound is the
	// object's (an aircraft whose type is AirportBound), false for any
	// other object or none.
	int OPENYR_SYSTEM_CALL Link_To_Object(void * object) override;
	// Slot 4: told to move, or the linked object pitched up (PitchAngle
	// over 0).
	bool OPENYR_SYSTEM_CALL Is_Moving() override;
	// Slot 5: MovingDestination while moving (slot 4), else the zero
	// coordinate.
	CoordStruct OPENYR_SYSTEM_CALL Destination() override;
	// Slot 9: the body turned about Z to the turret facing (one of 32;
	// the key takes that direction above its low three bits). In the air
	// a crashing aircraft also leans by its sideways angle and pitches by
	// its forward one (plus the type's PitchAngle when faster than
	// PitchSpeed; the key then -1); any other pitches by PitchAngle (key
	// bit 2) and rolls by RollAngle toward the way the turret turns (bit
	// 0 clockwise, bit 1 counterclockwise), both only when faster than
	// PitchSpeed.
	Matrix3D OPENYR_SYSTEM_CALL Draw_Matrix(VoxelIndexKey * key) override;
	// Slot 10: the ramp of the cell under the object (flat for a
	// Dropship type) turned to the turret facing; the key, unless -1,
	// takes the ramp and the direction as LocomotionClass's does.
	Matrix3D OPENYR_SYSTEM_CALL Shadow_Matrix(VoxelIndexKey * key) override;
	// Slot 11: (0, the bob): an aircraft above its landing altitude
	// (IFlyControl), neither landing nor taking off and not a Dropship
	// bobs by the sine of a twentieth of a turn per frame, truncated (so
	// up one frame in 20, down one).
	Point2D OPENYR_SYSTEM_CALL Draw_Point() override;
	// Slot 12: (0, 0): the shadow is drawn right below the body.
	Point2D OPENYR_SYSTEM_CALL Shadow_Point() override;
	// Slot 16: once moving at full speed (TargetSpeed 1 or more), neither
	// landing nor taking off, the flight level is the type's when it was
	// 0; an object with health, neither landing nor taking off, starts its
	// next mission when ready (slots 128, 123). Then the drift (Drift) and
	// the flight (Update_Flight). Unpowered, or not alive: false. Otherwise
	// an object with health flies toward its destination (Fly_Toward) when
	// it has one, is in the air and neither lands nor takes off, then
	// takes off or lands (Process_Landing_Takeoff); last the map's edge is
	// minded (Check_Off_Map). The answer is then Is_Moving (slot 4).
	bool OPENYR_SYSTEM_CALL Process() override;
	// Slot 17: nothing for an object already landing on that cell, under
	// EMP, paralyzed, warping, or without power. To the zero coordinate:
	// an aircraft above its landing altitude (IFlyControl) or taking off
	// lands where it is (Land), any other has no destination; not
	// climbing. Elsewhere: the destination is `to` (at the flight level
	// over the ground there while attacking with ammo), told to move; an
	// object with health on the ground (or landing) and not taking off
	// takes off; it climbs when the destination is over 0x78 leptons
	// above its ground, when attacking with ammo or when locked, and
	// always when it is an aircraft that cannot land.
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override;
	// Slot 18: nothing while not moving (slot 4). The cell under the
	// object, moved to the visible area's edge (MapClass::PickEdgeCell)
	// when it lies outside the usable area and the object is neither
	// Spawned nor leaving the map (slot 311). An aircraft: on the zero cell
	// it destroys itself (its whole health in C4Warhead damage) and has no
	// destination; on the Attack mission it heads for a spot beside a dock
	// (AircraftClass::Nearby_Dock_Spot), otherwise for a landing spot at
	// that cell (AircraftClass::Good_Landing_Spot). Any other object heads
	// for a free cell near it (NearByLocation, flying zone), told twice
	// unless landing; with none it destroys itself while it has health,
	// and then has no destination.
	void OPENYR_SYSTEM_CALL Stop_Moving() override;
	// Slot 37: an object without a target picks one at random among the
	// living, selectable, visible legal targets that are not its own
	// house's allies (in a multiplayer game against the computer's chosen
	// enemy house: that house's only); Harvesters are left out under
	// HarvesterImmune. Units, buildings, infantry and aircraft
	// of non-passive houses come first when the owner is a human player
	// in a multiplayer game.
	void OPENYR_SYSTEM_CALL Acquire_Hunter_Seeker_Target() override;
	// Slot 19: the linked object's turret facing (SecondaryFacing) is set
	// to `facing` at once (FacingClass::SetCurrent).
	void OPENYR_SYSTEM_CALL Do_Turn(DirStruct facing) override;
	// Slot 23: an aircraft in flight (slot 4) starts to drift (a turn of
	// 20 to 30 a frame either way, see Drift) and stops (slot 18); then
	// the base's Power_Off, whose answer it gives.
	bool OPENYR_SYSTEM_CALL Power_Off() override;
	// Slot 24: the base's answer.
	bool OPENYR_SYSTEM_CALL Is_Powered() override;
	// Slot 25: anything but a HunterSeeker.
	bool OPENYR_SYSTEM_CALL Is_Ion_Sensitive() override;
	// Slot 29: Top (4) above the ground, Ground (2) on it.
	Layer OPENYR_SYSTEM_CALL In_Which_Layer() override;
	// Slot 32: a CurrentSpeed other than 0 (NaN counts as 0).
	bool OPENYR_SYSTEM_CALL Is_Moving_Now() override;
	// Slot 33: the type's Speed times CurrentSpeed, truncated.
	int OPENYR_SYSTEM_CALL Apparent_Speed() override;
	// Slot 36: 1 landing, 0 taking off, 2 flying (slot 4), 3 otherwise.
	int OPENYR_SYSTEM_CALL Get_Status() override;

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

	// (?) The landing or the take-off of an object with health that is
	// doing either (Landing_Step, Takeoff_Step), the object off the map's
	// cells and layers meanwhile. An aircraft that cannot land instead
	// climbs back to its flight level at once. When that changed its
	// layer: on the ground (not taking off) where it may not land
	// (slot 340) it takes off again 10 leptons up; on the ground otherwise
	// it has no destination, tells its first contact RequestTether (24),
	// and its sight is taken back and given anew around it; in the air it
	// tells RequestUntether (25), and NotifyUnlink (3) too when its
	// destination is not its first contact. Always false. Named by
	// behavior.
	bool Process_Landing_Takeoff();
	// (?) A take-off step: no longer taking off nor landing; above two
	// thirds of the way from the landing altitude (IFlyControl) to the
	// flight level the turret is to face where the body is to face; above
	// half way the body is to face the destination, at full speed. The
	// height counts from a bridge under it. Always true. Named by
	// behavior.
	bool Takeoff_Step();
	// (?) A landing step: true at once when not landing. No speed wanted
	// (a dropship on the ground levels its pitch by 0.02). When the
	// destination's cell is taken (the dock not linked for an
	// airport-bound aircraft, else occupied for it) it takes off toward a
	// free cell near it, or with none takes all its health as C4 damage
	// and drops the destination (false). Under 300 leptons the landing
	// dust (DROPLAND, CARYLAND) and AuxSound2 once. Down at the landing
	// altitude and level: landed (onto a bridge when the ground is the
	// bridge's), off the tracker, no speed, the landing count of the eight
	// cells around moved to this cell, and on the destination's cell or
	// its dock's the move ends; true then. Named by behavior.
	bool Landing_Step();
	// (?) The flight of the frame. A new cell while moving tells the
	// aircraft tracker; entering stops the climb. Without power or health
	// in the air it falls (+0x58 grows by 3 a frame, 1 when dead); down,
	// it leaves the tracker and a dead one fires its death weapon, plays
	// the impact sound for water or land (the type's, else the rules') and
	// goes (UnInit), a live one takes all its health as C4 damage with the
	// explosion. Otherwise a guard with a destination queues Move. Moving,
	// it steps forward at the apparent speed along its facing (kept on
	// the map unless leaving it, else nudged or put at a random spot),
	// climbs to the flight level (16, 10 loaded, 20 a frame), comes down
	// (dropships slower, landing by a twentieth plus 10, others 20 to 50)
	// drawn 5 leptons toward the destination's cell centre, sets the speed
	// wanted from the share of SlowdownDistance left (full when it may
	// not come down, HunterSeekers by their target), pitches a dropship
	// over the last 40%, lands over the destination with nothing to do,
	// and eases the speed by 0.1. Named by behavior.
	void Update_Flight();
	// (?) The approach to `to`: the body turns toward it (a strafer near
	// it only within 45 degrees), the turret toward it, or on the last
	// cell at the target or the landing direction; the flight level set
	// (the destination's height while climbing near it, a third of the
	// type's for a dropship slowing down, else the type's); the speed
	// wanted cut to 0.75, 0.5 and 0 inside 0x300, 0x200 and 0x80 leptons
	// (landing under 0.05) when it may come down; a selected object of
	// another player out of sight deselected. The low byte of `unknown`
	// allows the speed and turret changes (never for a strafer attacking
	// or a FlyBy aircraft). Answers the distance, to the dock or landing
	// spot when a building stands at `to`. Named by behavior.
	int Fly_Toward(int unknown, CoordStruct to);
	// (?) The map's edge (Process): an object outside the usable area on
	// the Retreat mission leaves the game with its passengers (civilians
	// that are not technicians count as evacuated for their house; every
	// team concerned is leaving the map; each passenger deleted), Stun
	// (slot 232) and UnInit (slot 62) for the object; true then. An object
	// inside the usable area is in the playfield from now on. Named by
	// behavior.
	bool Check_Off_Map();
	// (?) Whether the object may come down: not a locked aircraft (always
	// false then); true when landing or not climbing; false for a FlyBy
	// aircraft; a strafing or Fighter aircraft, or an object without
	// IFlyControl, only once out of ammunition; any other true. Named by
	// behavior.
	bool Can_Descend();
	// (?) `coord` moved ahead by the apparent speed (slot 33) along
	// `facing` (its word read signed, less 0x3FFF, times -2 pi / 65534;
	// Y less the sine, X plus the cosine, each truncated; Z kept): 0 when
	// the speed is not above 0 (`coord` untouched), else 1 when the new
	// cell lies inside the map's diamond (CoordinatesLegal), 2 when not.
	// Named by behavior; nothing in the executable calls it.
	int Step_Ahead(CoordStruct * coord, DirStruct facing);
	// (?) Whether the aircraft is to climb: the destination more than
	// 0x78 leptons above its ground, the linked object with a target and
	// ammunition (read without a null test, quirk), or a locked aircraft
	// (IFlyControl slot 8). Move_To holds the same test in line. Named by
	// behavior; nothing in the executable calls it.
	bool Should_Elevate();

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
