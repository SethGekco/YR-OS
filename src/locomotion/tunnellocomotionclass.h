#pragma once

#include "locomotion/locomotionclass.h"
#include "runtime/timer.h"

// The locomotor of units that burrow (YRpp TunnelLocomotionClass.h; class
// id {4A582743-9839-11D1-B709-00A024DDAFD1}, vtables 0x7F5AF0
// (IPersistStream) and 0x7F5A24 (ILocomotion), 0x3C bytes). One object
// stands for both interface pointers, as in LocomotionClass; the field
// offsets are the executable's, from the start of the object.
//
// A unit told to go somewhere turns toward it (PreDigIn), sinks into the
// ground (DiggingIn, DugIn), travels underground at depth -256 toward the
// destination (Digging), rises (PreDigOut, DiggingOut) and stops (DugOut).
// Converted from gamemd 0x728A00-0x72A210 with every slot of its own.
class TunnelLocomotionClass : public LocomotionClass
{
public:
	// YRpp TunnelLocomotionClass::State.
	enum class DigState : int
	{
		Idle = 0,
		PreDigIn = 1,
		DiggingIn = 2,
		DugIn = 3,
		Digging = 4,
		PreDigOut = 5,
		DiggingOut = 6,
		DugOut = 7,
	};

	// The base's part; idle, no destination (the zero coordinate at
	// 0xB0F910), the dig timer stamped with the current frame and no time,
	// no rate, the flag cleared.
	TunnelLocomotionClass();

	// IPersistStream slot 8, the deleting destructor: the base's part
	// (0x55A6F0), then the memory.
	~TunnelLocomotionClass() override;

	// IPersist slot 3: the class id; 0x80004003 (E_POINTER) without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;
	// IPersistStream slot 5: the base's worker (Load_Image), whose answer
	// it gives. After a load that succeeded the timer is made anew (stamped
	// with the current frame, no time) and the rate cleared: what was saved
	// of them is lost.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;
	// IPersistStream slot 9.
	// gamemd 0x72A200 TunnelLocomotionClass::Size()
	int Size() const override { return 0x3C; }

	// Slot 4: any state but Idle.
	bool OPENYR_SYSTEM_CALL Is_Moving() override;
	// Slot 5: Coords while moving (slot 4), else where the linked object
	// is.
	CoordStruct OPENYR_SYSTEM_CALL Destination() override;
	// Slot 7: 7 (YRpp Move::No) for a cell the unit cannot burrow in
	// (CellClass::CanBurrowHere), unless Armageddon mode is on; 0
	// otherwise.
	int OPENYR_SYSTEM_CALL Can_Enter_Cell(CellStruct cell) override;
	// Slot 8: a shadow while idle, starting, going down, coming up or done
	// (states 0, 1, 2, 6, 7).
	bool OPENYR_SYSTEM_CALL Is_To_Have_Shadow() override;
	// Slot 9: idle, the body sits on the slope of its cell (the cell's
	// ramp matrix times the base's matrix; the key gets six bits of slope);
	// otherwise the base's matrix is pitched about Y: a quarter turn down
	// while dug in, up while coming out, along the dig timer while going
	// down (2) or up (6, 7), level while digging. The moving states void
	// the key; the others give it six bits of the pitch (32 per radian).
	Matrix3D OPENYR_SYSTEM_CALL Draw_Matrix(VoxelIndexKey * key) override;
	// Slot 13: underground (Digging), 4 or (with `raw`) 5; 0 otherwise.
	int OPENYR_SYSTEM_CALL Visual_Character(bool raw) override;
	// Slot 14: how far, in pixels, the body is drawn below its position
	// on the screen while it is in the ground (see the body).
	int OPENYR_SYSTEM_CALL Z_Adjust() override;
	// Slot 15: 2 (YRpp ZGradient::Ground) in states 2, 3, 5, 6, 7, the
	// base's answer otherwise.
	int OPENYR_SYSTEM_CALL Z_Gradient() override;
	// Slot 16: nothing when not moving (false). Else one step of the
	// state's work, the shroud check on a selected unit and the damage
	// smoke; true.
	bool OPENYR_SYSTEM_CALL Process() override;
	// Slot 17: nothing for a unit under EMP, paralyzed, being warped out
	// or warping in. Otherwise Coords becomes `to` raised to the ground
	// (the type's slot 27); a real destination for a unit below the ground
	// in no state of the dig takes it off the map (Mark Up) and sets
	// Digging; an idle unit starts (PreDigIn).
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override;
	// Slot 18: digging far (over sqrt(131072) leptons) from Coords, the
	// unit comes up at the nearest burrowable place (see the body); the
	// other states turn round or forget the destination.
	void OPENYR_SYSTEM_CALL Stop_Moving() override;
	// Slot 19: the linked object's body (PrimaryFacing) is told to turn
	// toward `facing`.
	void OPENYR_SYSTEM_CALL Do_Turn(DirStruct facing) override;
	// Slot 29: Underground (0) while digging, Ground (2) otherwise.
	Layer OPENYR_SYSTEM_CALL In_Which_Layer() override;
	// Slot 32: moving (slot 4) and not about to start (PreDigIn).
	bool OPENYR_SYSTEM_CALL Is_Moving_Now() override;
	// Slot 35: the base's answer, or 7 (YRpp FireError::CANT) when that is
	// 0 and the unit is not idle.
	int OPENYR_SYSTEM_CALL Can_Fire() override;
	// Slot 38: coming up (PreDigOut, DiggingOut).
	bool OPENYR_SYSTEM_CALL Is_Surfacing() override;

	// The states' work (YRpp's names; each a function of the executable;
	// YRpp declares them bool, but the bodies leave no answer). Process
	// calls the first three of them and has the others in line, as the
	// executable does.
	void ProcessPreDigIn();
	void ProcessDigging();
	void ProcessPreDigOut();
	void ProcessDiggingIn();
	void ProcessDugIn();
	void ProcessDiggingOut();
	void ProcessDugOut();

	// YRpp's names.
	DigState State = DigState::Idle;  // +0x18
	CoordStruct Coords{0, 0, 0};      // +0x1C  where it is going
	CDTimerClass DigTimer;            // +0x28  YRpp RateTimer DigTimer: the countdown,
	int DigRate = 0;                  // +0x34  and the frames it was started with
	bool bool38 = false;              // +0x38  set by Z_Adjust once going down is 40% done

	// The memory image (see LocomotionClass): the base's part and the
	// fields above.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;
};
