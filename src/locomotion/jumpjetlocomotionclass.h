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
// Not yet converted, and pure here: Process (16, 0x54AEC0) and Move_To
// (17, 0x54B1C0).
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
	long QueryInterface(ClassID const & interfaceId, void ** out) override;
	// Slots 1 and 2: the base's count.
	unsigned long AddRef() override;
	unsigned long Release() override;

	// IPersist slot 3: the class id; 0x80004003 (E_POINTER) without `id`.
	long GetClassID(ClassID * id) override;

	// IPersistStream slot 5: the base's worker (Load_Image), then, after a
	// load that succeeded, the locomotor underneath: none is held, one
	// byte is read, and when it is not 0 the locomotor saved after it is
	// made and loaded (Platform_OleLoadFromStream, asked for ILocomotion),
	// whose HRESULT is the answer then.
	long Load(IStream * stream) override;

	// IPersistStream slot 6: the base's Save, whose failure is the answer;
	// then one byte saying whether a locomotor is underneath, and that
	// locomotor through Platform_OleSaveToStream (its class id, then its
	// own Save), whose HRESULT is the answer then. Without one the answer
	// is the base's.
	long Save(IStream * stream, int clearDirty) override;

	// IPersistStream slot 9.
	// gamemd 0x54DF90 JumpjetLocomotionClass::Size()
	int Size() override { return 0x98; }

	// Slot 3: the jumpjet settings of the linked object's type (its slot
	// 33) are copied: TurnRate, Speed, Climb, Crash, Accel, Wobbles,
	// Deviation, NoWobbles, and Height, which is at least two levels
	// (twice the level height this file computes at 0xABC5E8); the facing
	// becomes a fresh one turning at TurnRate that looks east; then the
	// base's link, whose answer it gives.
	int Link_To_Object(void * object) override;
	// Slot 4: the IsMoving flag.
	// gamemd 0x54AE50 JumpjetLocomotionClass::Is_Moving()
	bool Is_Moving() override { return IsMoving; }
	// Slot 5: DestinationCoords while moving (slot 4), else the zero
	// coordinate at 0xABC5A8.
	CoordStruct Destination() override;
	// Slot 6: where the linked object is while on the ground (State 0),
	// else DestinationCoords.
	CoordStruct Head_To_Coord() override;
	// Slot 9: the base's matrix, unless the linked object's type is
	// TiltCrashJumpjet and the object is tilted (either angle at least
	// 0.005 radians either way). Then the cache key is voided and the
	// result is lift * base * tilt: `lift` raises the body by |sin
	// sideways| * VoxelScaleX + |sin forwards| * VoxelScaleY, `tilt` moves
	// it by what each scale loses to the tilt (scale - scale * cos, each
	// product and difference truncated; the sign follows the angle) and
	// turns it about X by the sideways angle and about Y by the forward
	// one.
	Matrix3D Draw_Matrix(VoxelIndexKey * key) override;
	// Slot 16 (0x54AEC0, not converted).
	bool Process() override = 0;
	// Slot 17 (0x54B1C0, not converted).
	void Move_To(CoordStruct to) override = 0;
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
	void Stop_Moving() override;

	// (?) The Grounded step of Process (state 0): nothing unless the jumpjet
	// is moving (slot 4). Then the object's speed goes to 100% (its slot
	// 337), the jumpjet's facing takes the body's (PrimaryFacing) current
	// one, both speeds go to 0 and the height to climb to is Height; unless
	// the owner's ion-sensitive units are offline, an object the aircraft
	// tracker does not hold (its last flight cell is the empty one) is
	// added to it, and the state becomes Ascending. Named by behavior.
	void Process_Grounded();
	// Slot 19: the linked object's body (PrimaryFacing) looks toward
	// `facing` at once (FacingClass::SetCurrent).
	void Do_Turn(DirStruct facing) override;
	// Slot 29: Ground for an object that is not in the air (its slot 21)
	// or at height 0; else Top at JumpjetHeight or above and Air below it.
	// Over a bridge head the bridge's height (four levels, 0xABC5DC) is
	// taken off first, unless the object is on the bridge, is falling, or
	// is lower than that.
	Layer In_Which_Layer() override;
	// Slot 32: any state but Grounded and Hovering.
	bool Is_Moving_Now() override;
	// Slot 39: taking the object off the map (MarkType::Up) clears the
	// occupation bit at Head_To_Coord (the object's slot 61) when that is
	// a set coordinate and the jumpjet is on the ground or has arrived;
	// DestinationReached is cleared with it. Any other mark does nothing.
	void Mark_All_Occupation_Bits(MarkType mark) override;

	// IPiggyback slot 3: 0x80004003 without `pointer`; 0x80004005 (E_FAIL)
	// when a locomotor is already underneath; else that locomotor is kept,
	// with one more reference, answering 0.
	long Begin_Piggyback(LocomotionClass * pointer) override;
	// IPiggyback slot 4: 0x80004003 without `pointer`. The linked object,
	// when there is one, is let go first: a held or dropped one
	// (IsAttackedByLocomotor, IsLetGoByLocomotor) loses both flags and,
	// when its house is not a human's and its type gathers resources, is
	// sent back to harvesting; BeingManipulatedBy and ChronoWarpedByHouse
	// are cleared. Then the locomotor underneath is handed over in
	// `*pointer` (its reference with it) answering 0, or 1 (S_FALSE) when
	// there is none.
	long End_Piggyback(LocomotionClass ** pointer) override;
	// IPiggyback slot 5: at rest (slot 4), riding on a locomotor, the
	// byte at +0x91 clear, and the linked object not held or already
	// dropped (IsAttackedByLocomotor clear or IsLetGoByLocomotor set).
	bool Is_Ok_To_End() override;
	// IPiggyback slot 6: the class id of the locomotor underneath, or this
	// one's own without one, asked through IPersist; 0x80004003
	// (E_POINTER) without `classId`, 0x80004005 (E_FAIL) when the object
	// asked does not answer for IPersist.
	long Piggyback_CLSID(ClassID * classId) override;
	// IPiggyback slot 7.
	bool Is_Piggybacking() override;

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
	LocomotionClass * Piggybackee = nullptr; // +0x94 the locomotor underneath (an ILocomotion pointer)

	// The memory image (see LocomotionClass): the base's part, the
	// IPiggyback vtable at +0x18 and the fields above.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;
};
