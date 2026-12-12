#pragma once

#include "facing/facingclass.h"
#include "locomotion/locomotionclass.h"

// The locomotor of jumpjets (YRpp JumpjetLocomotionClass.h; class id
// {92612C46-F71F-11D1-AC9F-006008055BB5}, vtables 0x7ECE34 (IPersistStream),
// 0x7ECD68 (ILocomotion) and 0x7ECD44 (IPiggyback, at +0x18), 0x98 bytes).
// One object stands for all three interface pointers, as in
// LocomotionClass; the field offsets are the executable's, from the start
// of the object.
//
// Every function of its own is converted.
class JumpjetLocomotionClass : public LocomotionClass, public IPiggyback
{
public:
	// What the jumpjet is doing (YRpp JumpjetLocomotionClass::State).
	enum : int
	{
		Grounded = 0,
		Ascending = 1,
		Hovering = 2,
		Cruising = 3,
		Descending = 4,
		Crashing = 5,
		// (?) Past YRpp's states: a crash that has ended (the Crashing step
		// sets it once down). Named by behavior.
		Crashed = 6,
	};

	// The base's part; no destination (the zero coordinate at 0xABC5A8),
	// on the ground and at rest; a facing turning at [General] TurnRate
	// that looks east (0x4000, set as the target and then as the facing
	// right now); nothing underneath.
	JumpjetLocomotionClass();

	// IPersistStream slot 8, the deleting destructor: the locomotor
	// underneath is released, then the base's part (0x55A6F0) and the
	// memory.
	~JumpjetLocomotionClass() override;

	// IUnknown slot 0: the base's answer; an id the base does not know
	// answers this object's IPiggyback part for IPiggyback, with one more
	// reference, and 0x80004002 (E_NOINTERFACE) otherwise.
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override;
	// Slots 1 and 2: the base's count.
	unsigned long OPENYR_SYSTEM_CALL AddRef() override;
	unsigned long OPENYR_SYSTEM_CALL Release() override;

	// IPersist slot 3: the class id; 0x80004003 (E_POINTER) without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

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
	// gamemd 0x54DF90 JumpjetLocomotionClass::Size()
	int Size() const override { return 0x98; }

	// Slot 3: the jumpjet settings of the linked object's type (its slot
	// 33) are copied: TurnRate, Speed, Climb, Crash, Accel, Wobbles,
	// Deviation, NoWobbles, and Height, which is at least two levels
	// (twice the level height this file computes at 0xABC5E8); the facing
	// becomes a fresh one turning at TurnRate that looks east; then the
	// base's link, whose answer it gives.
	int OPENYR_SYSTEM_CALL Link_To_Object(void * object) override;
	// Slot 4: the IsMoving flag.
	// gamemd 0x54AE50 JumpjetLocomotionClass::Is_Moving()
	bool OPENYR_SYSTEM_CALL Is_Moving() override { return IsMoving; }
	// Slot 5: DestinationCoords while moving (slot 4), else the zero
	// coordinate at 0xABC5A8.
	CoordStruct OPENYR_SYSTEM_CALL Destination() override;
	// Slot 6: where the linked object is while on the ground (State 0),
	// else DestinationCoords.
	CoordStruct OPENYR_SYSTEM_CALL Head_To_Coord() override;
	// Slot 9: the base's matrix, unless the linked object's type is
	// TiltCrashJumpjet and the object is tilted (either angle at least
	// 0.005 radians either way). Then the cache key is voided and the
	// result is lift * base * tilt: `lift` raises the body by |sin
	// sideways| * VoxelScaleX + |sin forwards| * VoxelScaleY, `tilt` moves
	// it by what each scale loses to the tilt (scale - scale * cos, each
	// product and difference truncated; the sign follows the angle) and
	// turns it about X by the sideways angle and about Y by the forward
	// one.
	Matrix3D OPENYR_SYSTEM_CALL Draw_Matrix(VoxelIndexKey * key) override;
	// Slot 16: nothing but the layer check unless moving (slot 4 or 32).
	// Then the flight step (Movement_AI); a dead object stops there. When
	// its owner's ion-sensitive units are offline an object in the air
	// (not Grounded or Crashing) is told to crash (slot 247). A crashing
	// object above the ground that is not yet Crashing (nor in state 6) is
	// sent to its cell's centre while a magnetron holds it away from it,
	// else it falls: CurrentHeight -5 and the state Crashing, infantry
	// playing AirDeathStart. Then the state's step. A selected object of
	// another house under the shroud (or the fog, when the scenario has
	// it) is deselected; one the player has not discovered and that is not
	// under the shroud is discovered by the player (slot 102). Last, a live
	// object whose layer (slot 29) changed is submitted to the display
	// again. Always false.
	bool OPENYR_SYSTEM_CALL Process() override;
	// Slot 17: a destination held while airborne and reached gives up its
	// cell first (the linked object's slot 61). The zero coordinate: not
	// moving. Otherwise the free cell nearest `to` for a flier
	// (MapClass::NearByLocation: speed 3, any zone, MovementZone::Fly, one
	// cell; for a vehicle not BalloonHover on the ground level only, for
	// anything else on the bridge level of `to` and with bridges allowed)
	// gives the place to come down (Landing_Coord). When there is one the
	// jumpjet moves: it becomes the destination (for a vehicle only when it
	// is not BalloonHover and neither queued nor running Enter), the
	// object's Destination is its cell (unless entering), and a jumpjet
	// coming down climbs again (Ascending, back at Height, InAir cleared);
	// one unloading is told to guard and, when ready, starts its next
	// mission.
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override;
	// (?) Where the jumpjet would come down at `coord`: the middle of its
	// cell for a vehicle (CellClass::GetCoords), an infantry spot there for
	// anything else (MapClass::PickInfantrySublocation); on the floor, plus
	// a bridge's height on a bridge head (cell flag 0x100). The zero
	// coordinate stays zero. Named by behavior.
	CoordStruct Landing_Coord(CoordStruct const & coord) const;
	// Slot 18: nothing while a scenario is being set up or while the
	// jumpjet is not moving. Otherwise a destination held while flying
	// (not Grounded) and reached gives up its cell (the linked object's
	// slot 61) and DestinationReached is cleared; then the nearest free
	// cell to the object's cell (NearByLocation: its type's SpeedType and
	// MovementZone, any zone, one cell, bridges allowed) is the new
	// destination, its centre at the floor height there (plus a bridge's
	// height over a bridge head), through slot 17 (Move_To). When no cell
	// is found a living object takes its own health in damage from
	// [CombatDamage] C4Warhead (defenses ignored, passengers kept in) and
	// the destination is cleared.
	void OPENYR_SYSTEM_CALL Stop_Moving() override;

	// (?) The Grounded step of Process (state 0): nothing unless the jumpjet
	// is moving (slot 4). Then the object's speed goes to 100% (its slot
	// 337), the jumpjet's facing takes the body's (PrimaryFacing) current
	// one, both speeds go to 0 and the height to climb to is Height; unless
	// the owner's ion-sensitive units are offline, an object the aircraft
	// tracker does not hold (its last flight cell is the empty one) is
	// added to it, and the state becomes Ascending. Named by behavior.
	void Process_Grounded();
	// (?) The Ascending step (state 1). The height over the ground (less a
	// bridge's under an object not on the bridge and at least that high);
	// the aircraft tracker follows the object into a new cell. At the
	// height to climb to: when another jumpjet holds the cell the object
	// is sent to a random neighbour (its slot 288) and cruises, otherwise
	// it takes the cell (CellClass::TryAssignJumpjet) and hovers; either
	// way it is taken off the map's cells keeping its IsOnMap flag. Below
	// it, once past a quarter of the height (half for a BalloonHover
	// vehicle): MaxSpeed becomes Speed, the jumpjet turns toward its
	// destination, an object whose first radio contact is a war factory or
	// a barracks is notified (0x117B through the interface at +0x08), and
	// over the destination's cell an object whose type is not BalloonHover
	// cruises from the height reached. Named by behavior.
	void Process_Ascending();
	// (?) The Hovering step (state 2): nothing unless moving (slot 4).
	// Away from the destination (X or Y): the jumpjet turns toward it,
	// gives up the cell it holds (and the tracker's last cell when the
	// current one is free) and cruises. Over it, while the object has no
	// target: a simple-deployer vehicle that is not held by a magnetron
	// hovers on at Height when its type deploys to land and it is not in
	// the air; any other BalloonHover object hovers on; otherwise it lets
	// its cell go and descends. Each of those asks for the next planned
	// waypoint (TechnoClass::TryNextPlanningTokenNode). Named by behavior.
	void Process_Hovering();
	// (?) The Cruising step (state 3). The aircraft tracker follows the
	// object; the jumpjet turns toward its destination. Within 20 leptons
	// (X and Y) it has arrived: stopped and put on the spot; a magnetron's
	// catch is set down (CurrentHeight 0, the magnetron told to let go,
	// TechnoClass::ReleaseLocomotor) and descends; with a target, or a
	// balloon, it stays up (a random neighbour when another jumpjet holds
	// the cell, else the cell taken and hovering); a simple-deployer
	// vehicle that deploys to land does the same at Height; anything else
	// descends (CurrentHeight 0); the last two ask for the next planned
	// waypoint. Further off MaxSpeed and the height to hold go by the
	// distance: under Speed an eighth of it and half the height (kept with
	// a target), under twice Speed a quarter and half the height (a tenth,
	// at least 1, while the turn left, FacingClass 0x4C9530 in 1/256
	// turns, is more than TurnRate), under Speed * 50 / TurnRate a half
	// and three quarters of the height (a fifth, at least 1, past five
	// TurnRates), else Speed and Height. Last, a balloon, a destination on
	// water or a beach, or a vehicle type that deploys to land holds
	// Height. Named by behavior.
	void Process_Cruising();
	// (?) The Descending step (state 4). Unless a magnetron holds it: over
	// water or a beach (not while entering something, queued or running)
	// it goes up again, cruising to a random neighbour of its cell when
	// another jumpjet holds the cell, else taking it and hovering at
	// Height. Otherwise, not entering, it stops (slot 18) when the
	// destination's spot is taken (CellClass 0x481130, the bridge's bits
	// over a bridge head; spot 0 is always fine for a vehicle) and it has
	// not claimed it, or, off a bridge head, when the cell refuses it
	// (slot 107 above 2, or 2 before the claim); else it claims the spot
	// once (DestinationReached, the occupation bit set, slot 60). A
	// simple-deployer vehicle turns to [AudioVisual] DeployDir. The height
	// to hold is 0; at height 0 (a bridge under an object not on it taken
	// off) it has landed: speed 0, put on the destination (unless held),
	// on the bridge when above a bridge head's ground, no destination,
	// not moving, slot 99 told 2, the object's destination cleared; a live
	// object on the map moves its sight (slots 291 and 290, the shroud
	// revealed from LastSightRange less 3 to plus 3), lets its cell and the aircraft
	// tracker go, becomes Grounded, picks up a crate (CellClass 0x481A00)
	// and is no longer held, manipulated or crashing; a vehicle type that
	// deploys to land is no longer in the air. Named by behavior.
	void Process_Descending();
	// (?) The Crashing step (state 5). The object falls by Crash (held by
	// a magnetron: no speed and Crash grows by 1 a step; else it spins,
	// 0x2D00 more than it faces) and is moved there on the map (a legal
	// cell only). Reaching the ground, or falling through a bridge deck,
	// while manipulated: the first other object in its cell breaks the
	// fall when a vehicle or a building; infantry there is crushed (every
	// object from it on along the cell: CrushSound, the kill booked to the
	// magnetron's owner, the warping house or the jumpjet, gone); anything
	// else takes its whole health as CrushWarhead damage. Then the ground
	// is asked (slot 107; Aircraft and jumpjet types also CellClass
	// 0x4834A0): refused on water (not a beach) it sinks, stunned, its
	// slave manager killed and gone, the kill booked; refused elsewhere,
	// or free at speed 5.0 or 7.0 off water, the impact is done; free
	// otherwise it lets the cell go and descends with no destination.
	// Down for good (unless still held with the impact not done): the
	// cell and the aircraft tracker let go, no speed, state Crashed, told
	// 0x117C, no longer manipulated. Named by behavior.
	void Process_Crashing();
	// (?) The height the jumpjet must clear: the top of what stands in its
	// cell (CellClass 0x485080), plus a bridge's height over a bridge
	// head; while moving (CurrentSpeed above 0) also the next cell along
	// its facing (one of eight): that one's top when higher, else the mean
	// of the two (halved toward zero). Quirk: a bridge head ahead raises
	// the height underneath. Named by behavior.
	int Ground_Height_Ahead() const;
	// (?) The flight step Process runs before each state's: the object is
	// taken off the map's cells while it moves (any state but Hovering and
	// Cruising; in those two only its IsOnMap flag is cleared). The speed
	// goes up by Accel toward MaxSpeed (at most Speed) or down by 1.5 Accel
	// (not below 0), and the object is told the fraction of Speed (slot
	// 337). Hovering or cruising, unless NoWobbles, the wobble phase grows
	// by 2 pi / (15 / Wobbles), else it is 0; the height to hold is
	// CurrentHeight plus sin(phase) * Deviation. The object climbs or sinks
	// toward it by Climb a step (exactly onto it when closer), measured over
	// what lies ahead (Ground_Height_Ahead) while it is in the air on its
	// way, else over the ground (plus a bridge it is near or on); it never
	// sinks below the ground, and an object that was at height 0 gives up
	// its occupation bits as it climbs. Away from the destination's cell a
	// jumpjet below half (or a quarter) of that height stops. It then moves
	// CurrentSpeed leptons along its facing (slot 109) and the body's facing
	// follows (an infantry type with JumpJetTurn hovering at a target looks
	// at it instead), unless a magnetron holds it. Named by behavior.
	void Movement_AI();
	// Slot 19: the linked object's body (PrimaryFacing) looks toward
	// `facing` at once (FacingClass::SetCurrent).
	void OPENYR_SYSTEM_CALL Do_Turn(DirStruct facing) override;
	// Slot 29: Ground for an object that is not in the air (its slot 21)
	// or at height 0; else Top at JumpjetHeight or above and Air below it.
	// Over a bridge head the bridge's height (four levels, 0xABC5DC) is
	// taken off first, unless the object is on the bridge, is falling, or
	// is lower than that.
	Layer OPENYR_SYSTEM_CALL In_Which_Layer() override;
	// Slot 32: any state but Grounded and Hovering.
	bool OPENYR_SYSTEM_CALL Is_Moving_Now() override;
	// (?) 0x54D0C0: an empty function (a lone `ret`, no caller, between
	// Process_Crashing and Is_Moving_Now). Named by behavior.
	static void Empty();
	// Slot 39: taking the object off the map (MarkType::Up) clears the
	// occupation bit at Head_To_Coord (the object's slot 61) when that is
	// a set coordinate and the jumpjet is on the ground or has arrived;
	// DestinationReached is cleared with it. Any other mark does nothing.
	void OPENYR_SYSTEM_CALL Mark_All_Occupation_Bits(MarkType mark) override;

	// IPiggyback slot 3: 0x80004003 without `pointer`; 0x80004005 (E_FAIL)
	// when a locomotor is already underneath; else that locomotor is kept,
	// with one more reference, answering 0.
	long OPENYR_SYSTEM_CALL Begin_Piggyback(ILocomotion * pointer) override;
	// IPiggyback slot 4: 0x80004003 without `pointer`. The linked object,
	// when there is one, is let go first: a held or dropped one
	// (IsAttackedByLocomotor, IsLetGoByLocomotor) loses both flags and,
	// when its house is not a human's and its type gathers resources, is
	// sent back to harvesting; BeingManipulatedBy and ChronoWarpedByHouse
	// are cleared. Then the locomotor underneath is handed over in
	// `*pointer` (its reference with it) answering 0, or 1 (S_FALSE) when
	// there is none.
	long OPENYR_SYSTEM_CALL End_Piggyback(ILocomotion ** pointer) override;
	// IPiggyback slot 5: at rest (slot 4), riding on a locomotor, the
	// byte at +0x91 clear, and the linked object not held or already
	// dropped (IsAttackedByLocomotor clear or IsLetGoByLocomotor set).
	bool OPENYR_SYSTEM_CALL Is_Ok_To_End() override;
	// IPiggyback slot 6: the class id of the locomotor underneath, or this
	// one's own without one, asked through IPersist; 0x80004003
	// (E_POINTER) without `classId`, 0x80004005 (E_FAIL) when the object
	// asked does not answer for IPersist.
	long OPENYR_SYSTEM_CALL Piggyback_CLSID(ClassID * classId) override;
	// IPiggyback slot 7.
	bool OPENYR_SYSTEM_CALL Is_Piggybacking() override;

	// YRpp's names.
	int TurnRate = 0;                       // +0x1C
	int Speed = 0;                          // +0x20
	float Climb = 0.0f;                     // +0x24
	float Crash = 0.0f;                     // +0x28
	int Height = 0;                         // +0x2C
	float Accel = 0.0f;                     // +0x30
	float Wobbles = 0.0f;                   // +0x34
	int Deviation = 0;                      // +0x38
	bool NoWobbles = false;                 // +0x3C
	CoordStruct DestinationCoords{0, 0, 0}; // +0x40
	bool IsMoving = false;                  // +0x4C
	int State = Grounded;                   // +0x50
	FacingClass LocomotionFacing;           // +0x54
	double CurrentSpeed = 0.0;              // +0x70
	double MaxSpeed = 0.0;                  // +0x78
	int CurrentHeight = 0;                  // +0x80
	double CurrentWobbles = 0.0;            // +0x88
	bool DestinationReached = false;        // +0x90
	bool unknown_bool_91 = false;           // +0x91  blocks Is_Ok_To_End while set
	ILocomotion * Piggybackee = nullptr; // +0x94 the locomotor underneath (an ILocomotion pointer)

	// The memory image (see LocomotionClass): the base's part, the
	// IPiggyback vtable at +0x18 and the fields above.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;
};
