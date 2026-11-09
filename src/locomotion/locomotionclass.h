#pragma once

#include "core/basicstructures.h"
#include "graphics/matrix3d.h"
#include "runtime/structures.h"

class ObjectClass;
enum class Layer : int;  // object/objectclass.h

// The key a drawn voxel frame is cached under (YRpp Drawing.h, where it is
// a union of bit-field views over one int); -1 says "do not cache". Only
// the whole value is declared (MERGE: it belongs with the voxel drawing
// code once that is converted).
union VoxelIndexKey
{
	int Value;
};

// The base of every movement driver (YRpp LocomotionClass.h). In the
// executable the object starts with two COM vtables, IPersistStream at
// +0x00 (0x7EAEC0) and ILocomotion at +0x04 (0x7EADF4), and the ILocomotion
// methods are __stdcall functions that receive the interface pointer. That
// layout is not reproduced (docs/PLAN.md): the ILocomotion methods are
// ordinary virtuals here, in the interface's order, and the IPersistStream
// methods (QueryInterface, GetClassID, IsDirty, Load, Save, GetSizeMax) are
// not declared (MERGE: LocomotionClass persistence). The fields keep their
// offsets. Converted from gamemd 0x55A6C0-0x55AD10; the methods not listed
// belong to the derived locomotors.
class LocomotionClass
{
public:
	// Tag for the constructor that sets only the vtables and LinkedTo (YRpp's
	// noinit_t); the loading code uses it.
	struct NoInit {};

	LocomotionClass();
	explicit LocomotionClass(NoInit);
	virtual ~LocomotionClass() = default;

	// IUnknown on the IPersistStream interface: the object's reference
	// count, mirrored in a global count of live locomotors; Release
	// deletes the object when the count reaches zero.
	virtual unsigned long AddRef();
	virtual unsigned long Release();

	// ILocomotion, in the interface's order (slot 3 onward; the first three
	// are IUnknown).
	virtual int Link_To_Object(void * object);        // slot 3:  both Owner and LinkedTo; answers S_OK
	virtual bool Is_Moving();                         // slot 4:  false
	virtual CoordStruct Destination();                // slot 5:  DefaultDestination
	virtual CoordStruct Head_To_Coord();              // slot 6:  the linked object's Location
	virtual int Can_Enter_Cell(CellStruct cell);      // slot 7:  0 (YRpp Move::OK)
	virtual bool Is_To_Have_Shadow();                 // slot 8:  true

	// Slot 9: the transform the owner's voxel body is drawn with: turned
	// about Z to its PrimaryFacing, taken as one of 32 directions (the
	// nearest), a sixteenth of a half turn each, none for direction 8
	// (east). A key that is given and is not -1 is shifted up five bits
	// and gets the direction in them.
	virtual Matrix3D Draw_Matrix(VoxelIndexKey * key);

	// Slot 10: the same for the shadow, starting from the slope matrix of
	// the cell under the owner (VoxelRampMatrix by its SlopeIndex). The key
	// is shifted up six bits for the slope first, then five for the
	// direction.
	virtual Matrix3D Shadow_Matrix(VoxelIndexKey * key);

	virtual Point2D Draw_Point();                     // slot 11: (0, 0)
	virtual int Visual_Character(bool raw);           // slot 13: 0 (YRpp VisualType::Normal)
	virtual int Z_Adjust();                           // slot 14: 0
	virtual int Z_Gradient();                         // slot 15: 2 (YRpp ZGradient::Ground)
	virtual bool Process();                           // slot 16: true
	virtual void Move_To(CoordStruct to);             // slot 17: nothing
	virtual void Stop_Moving();                       // slot 18: nothing
	virtual void Do_Turn(DirStruct facing);           // slot 19: nothing
	virtual void Unlimbo();                           // slot 20: nothing
	virtual void Tilt_Pitch_AI();                     // slot 21: nothing
	virtual bool Power_On();                          // slot 22: sets Powered, answers Is_Powered
	virtual bool Power_Off();                         // slot 23: clears Powered, answers Is_Powered
	virtual bool Is_Powered();                        // slot 24
	virtual bool Is_Ion_Sensitive();                  // slot 25: false
	virtual bool Push(DirStruct direction);           // slot 26: false
	virtual bool Shove(DirStruct direction);          // slot 27: false
	virtual void Force_Track(int track, CoordStruct coord); // slot 28: nothing

	// Slot 29 (+0x74 of the ILocomotion vtable): the layer the linked
	// object is drawn and sorted in. LocomotionClass's entry is the shared
	// stub 0x4C9150 (xor eax, eax: 0, Layer::Underground); every derived
	// locomotor has a body of its own (Drive 0x4B4820, DropPod 0x4B64D0,
	// Fly 0x4CFCF0, Hover 0x517100, Jumpjet 0x54B8D0, Mech 0x5B19D0,
	// Rocket 0x663460, Ship 0x6A3E50, Teleport 0x719E20, Tunnel 0x72A1A0,
	// Walk 0x75C7E0), none converted (no locomotor class exists yet).
	virtual Layer In_Which_Layer() { return static_cast<Layer>(0); }

	virtual void Force_Immediate_Destination(CoordStruct coord); // slot 30: nothing
	virtual void Force_New_Slope(int ramp);           // slot 31: nothing
	virtual int Drawing_Code();                       // slot 34: 0
	virtual int Can_Fire();                           // slot 35: 0 (YRpp FireError::OK)

	// Slot 12: where the shadow is drawn relative to the body: straight
	// below, by the owner's height adjusted for the view (TacticalClass::
	// AdjustForZ).
	virtual Point2D Shadow_Point();

	// Slot 33: the owner's current speed (its FootClass::GetCurrentSpeed).
	virtual int Apparent_Speed();

	// Set by the constructors (the NoInit one sets only LinkedTo).
	// YRpp's names and order. Every converted method reads LinkedTo (the
	// interface pointer's +0x08); Link_To_Object sets both.
	ObjectClass * Owner;     // +0x08  a FootClass in the game (MERGE)
	ObjectClass * LinkedTo;  // +0x0C  the same object
	bool Powered;            // +0x10
	bool Dirty;              // +0x11
	int RefCount;            // +0x14

	// (?) Live locomotors, counted by AddRef and Release. Named by
	// behavior.
	static int LocomotorCount; // 0xABCD3C

	// (?) What the base Destination answers: a zero-initialized global the
	// pseudocode never writes. Named by behavior.
	static CoordStruct DefaultDestination; // 0xABCC78
};
