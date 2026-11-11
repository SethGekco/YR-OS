#pragma once

#include "core/basicstructures.h"
#include "graphics/matrix3d.h"
#include "runtime/structures.h"

class ObjectClass;
struct IStream;             // the platform's stream interface; only passed along
enum class Layer : int;     // object/objectclass.h
enum class MarkType : int;  // object/objectclass.h

// The interface of a locomotor that can sit on top of another one and hand
// control back to it (YRpp Interfaces.h, {92FEA800-A184-11D1-B70A-
// 00A024DDAFD1}). Only the reference a holder gives up is declared: the
// interface's own methods (Begin_Piggyback, End_Piggyback, ...) wait for
// the first locomotor that implements it. A locomotor that does derives
// from both classes and answers this interface from QueryInterface.
class IPiggyback
{
public:
	virtual unsigned long Release() = 0;

protected:
	~IPiggyback() = default;
};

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
// ordinary virtuals here, in the interface's order, and one object stands
// for both interface pointers: QueryInterface answers `this` for all four
// interfaces it knows, and the ILocomotion-side entries of QueryInterface,
// AddRef and Release (0x4D0510, 0x4D0520, 0x4D0530: `this` moved back four
// bytes, then a jump) are the same functions. Save (0x55AA60) and the
// worker of the derived Loads (0x55AAC0) move the object's raw memory image
// through an IStream; they wait for a stream model (MERGE: LocomotionClass
// persistence), so Save is a pure slot here. The fields keep their
// offsets. Converted from gamemd 0x55A6C0-0x55AD10 and the small entries at
// 0x4B4C30-0x4B6690; the methods not listed belong to the derived
// locomotors.
class LocomotionClass
{
public:
	// Tag for the constructor that sets only the vtables and LinkedTo (YRpp's
	// noinit_t); the loading code uses it.
	struct NoInit {};

	LocomotionClass();
	explicit LocomotionClass(NoInit);

	// IPersistStream slot 8, the deleting destructor: the vtables again and
	// LinkedTo cleared (0x55A6F0), then the memory.
	virtual ~LocomotionClass();

	// The interface ids QueryInterface knows, and the one TryPiggyback asks
	// for (read from the executable's data).
	static ClassID const IID_IUnknown;        // 0x7F7C90 (and 0x817BC0)
	static ClassID const IID_IPersistStream;  // 0x7F7C80
	static ClassID const IID_ILocomotion;     // 0x7ED358 (and 0x817BB0)
	static ClassID const IID_IPersist;        // 0x7F7C70
	static ClassID const IID_IPiggyback;      // 0x819088

	// IUnknown slot 0: 0x80004003 (E_POINTER) without `out`; `*out` is
	// cleared, then set to the object for IUnknown, IPersistStream,
	// ILocomotion or IPersist, with one more reference (through the AddRef
	// slot), answering 0; any other id answers 0x80004002 (E_NOINTERFACE)
	// and leaves `*out` null.
	virtual long QueryInterface(ClassID const & interfaceId, void ** out);

	// IUnknown on the IPersistStream interface: the object's reference
	// count, mirrored in a global count of live locomotors; Release
	// deletes the object when the count reaches zero.
	virtual unsigned long AddRef();
	virtual unsigned long Release();

	// IPersist slot 3: the class id. LocomotionClass's entry is the shared
	// stub 0x4C9150 (xor eax, eax); every derived locomotor answers its
	// own id.
	virtual long GetClassID(ClassID * id)
	{
		(void)id;
		return 0;
	}

	// IPersistStream slot 4: 0 (S_OK) while Dirty is set, 1 (S_FALSE) when
	// it is clear.
	virtual long IsDirty();

	// IPersistStream slot 5. LocomotionClass's entry is the shared stub
	// 0x4C9150 as well; each derived locomotor's entry calls the base's
	// worker 0x55AAC0 and stores its own vtables again.
	virtual long Load(IStream * stream)
	{
		(void)stream;
		return 0;
	}

	// IPersistStream slot 6 (0x55AA60, the one entry of every locomotor):
	// writes the object's address, then its memory image (Size() bytes),
	// and clears Dirty when asked. Not converted.
	virtual long Save(IStream * stream, int clearDirty) = 0;

	// IPersistStream slot 7: the most bytes Save writes: Size() plus the
	// four-byte prefix, as a 64-bit count; 0x80004003 without `size`.
	virtual long GetSizeMax(unsigned long long * size);

	// IPersistStream slot 9: the object's size in bytes. LocomotionClass's
	// entry is the shared stub 0x4C9150 (xor eax, eax); every derived
	// locomotor answers its own size.
	virtual int Size() { return 0; }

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
	virtual bool Is_Moving_Now();                     // slot 32: what Is_Moving (slot 4) answers
	virtual int Drawing_Code();                       // slot 34: 0
	virtual int Can_Fire();                           // slot 35: 0 (YRpp FireError::OK)
	virtual int Get_Status();                         // slot 36: 0
	virtual void Acquire_Hunter_Seeker_Target();      // slot 37: nothing
	virtual bool Is_Surfacing();                      // slot 38: false
	virtual void Mark_All_Occupation_Bits(MarkType mark); // slot 39: nothing
	virtual bool Is_Moving_Here(CoordStruct to);      // slot 40: false
	virtual bool Will_Jump_Tracks();                  // slot 41: false
	virtual bool Is_Really_Moving_Now();              // slot 42: what Is_Moving_Now (slot 32) answers
	virtual void Stop_Movement_Animation();           // slot 43: nothing
	virtual void Limbo();                             // slot 44: nothing
	virtual void Lock();                              // slot 45: nothing
	virtual void Unlock();                            // slot 46: nothing
	virtual int Get_Track_Number();                   // slot 47: -1
	virtual int Get_Track_Index();                    // slot 48: -1
	virtual int Get_Speed_Accum();                    // slot 49: -1

	// Slot 12: where the shadow is drawn relative to the body: straight
	// below, by the owner's height adjusted for the view (TacticalClass::
	// AdjustForZ).
	virtual Point2D Shadow_Point();

	// Slot 33: the owner's current speed (its FootClass::GetCurrentSpeed).
	virtual int Apparent_Speed();

	// Makes a locomotor of class `classId` and puts it in `*holder`
	// (YRpp's ILocomotionPtr, this-call on the holder), through the
	// platform's class registry (src/platform/com.h). What the holder held
	// is released first and NOT cleared by this function: the registry
	// clears it, as CoCreateInstance does. With either server bit of
	// `context` (0x14: local or remote server) the object is asked for as
	// IUnknown, run, asked for ILocomotion, and the first reference dropped.
	// The HRESULT is returned as it comes.
	static long CreateInstance(LocomotionClass ** holder, ClassID const * classId, void * outer, unsigned context);

	// Fills `*piggy` (a holder of an IPiggyback) from the locomotor in
	// `*locomotor`: no locomotor releases and clears the holder and answers
	// 0x80004002 (E_NOINTERFACE); else the locomotor is asked for
	// IPiggyback, the holder's old interface is released, and the holder
	// gets the answer (null when the locomotor has no such interface, the
	// failure HRESULT returned).
	static long TryPiggyback(IPiggyback ** piggy, LocomotionClass ** locomotor);

	// One more reference on the locomotor in `*locomotor`, if there is one
	// (the copy of an ILocomotionPtr).
	static void AddRef1(LocomotionClass ** locomotor);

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
