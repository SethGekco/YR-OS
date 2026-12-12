#pragma once

#include "core/basicstructures.h"
#include "platform/cominterfaces.h"
#include "graphics/matrix3d.h"
#include "platform/systemcall.h"
#include "runtime/structures.h"

class FacingClass;
struct CDTimerClass;     // runtime/timer.h
class ObjectClass;
struct IStream;             // the platform's stream interface (platform/com.h)
enum class Layer : int;     // object/objectclass.h
enum class MarkType : int;  // object/objectclass.h

class LocomotionClass;
struct ILocomotion;

// The interface of a locomotor that can sit on top of another one and hand
// control back to it (YRpp Interfaces.h, {92FEA800-A184-11D1-B70A-
// 00A024DDAFD1}), in the interface's order. A locomotor that implements it
// derives from both classes and answers this interface from
// QueryInterface; its one QueryInterface, AddRef and Release serve both
// bases (the executable's entries on this interface move `this` back and
// jump to the main ones). Every slot is __stdcall (OPENYR_SYSTEM_CALL).
class OPENYR_NOVTABLE IPiggyback
{
public:
	virtual long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) = 0; // slot 0
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef() = 0;                                        // slot 1
	virtual unsigned long OPENYR_SYSTEM_CALL Release() = 0;                                       // slot 2
	// Slot 3: takes `pointer` as the locomotor to hand control back to.
	virtual long OPENYR_SYSTEM_CALL Begin_Piggyback(ILocomotion * pointer) = 0;
	// Slot 4: gives that locomotor back in `*pointer`.
	virtual long OPENYR_SYSTEM_CALL End_Piggyback(ILocomotion ** pointer) = 0;
	// Slot 5: whether the ride may end now.
	virtual bool OPENYR_SYSTEM_CALL Is_Ok_To_End() = 0;
	// Slot 6: the class id of the locomotor underneath.
	virtual long OPENYR_SYSTEM_CALL Piggyback_CLSID(ClassID * classId) = 0;
	// Slot 7: whether a locomotor is held underneath.
	virtual bool OPENYR_SYSTEM_CALL Is_Piggybacking() = 0;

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

// The class templates ILocomotion takes by value, made complete before
// it: the 32-bit MinGW compiler decorates a __stdcall overrider that has a
// thunk (every locomotor's, ILocomotion being its second base) without the
// bytes of a by-value argument whose template was not yet instantiated
// where the interface was declared (@4 for Can_Enter_Cell(CellStruct)),
// and the callers, which count them, do not link.
static_assert(sizeof(CellStruct) == 4);
static_assert(sizeof(CoordStruct) == 12);

// The movement driver's interface (YRpp ILocomotion,
// {070F3290-9841-11D1-B709-00A024DDAFD1}, 0x7ED358): IUnknown's three
// slots, then these 47, in the interface's order. Every slot is __stdcall
// (OPENYR_SYSTEM_CALL). A foot object holds its locomotor through this
// interface (FootClass::Locomotor), as a riding locomotor holds the one
// underneath; LocomotionClass::Of gives the object behind it.
struct OPENYR_NOVTABLE ILocomotion : public COM::IUnknown
{
	virtual int OPENYR_SYSTEM_CALL Link_To_Object(void * object) = 0;                   // slot 3, +0x0C
	virtual bool OPENYR_SYSTEM_CALL Is_Moving() = 0;                                    // slot 4, +0x10
	virtual CoordStruct OPENYR_SYSTEM_CALL Destination() = 0;                           // slot 5, +0x14
	virtual CoordStruct OPENYR_SYSTEM_CALL Head_To_Coord() = 0;                         // slot 6, +0x18
	virtual int OPENYR_SYSTEM_CALL Can_Enter_Cell(CellStruct cell) = 0;                 // slot 7, +0x1C
	virtual bool OPENYR_SYSTEM_CALL Is_To_Have_Shadow() = 0;                            // slot 8, +0x20
	virtual Matrix3D OPENYR_SYSTEM_CALL Draw_Matrix(VoxelIndexKey * key) = 0;           // slot 9, +0x24
	virtual Matrix3D OPENYR_SYSTEM_CALL Shadow_Matrix(VoxelIndexKey * key) = 0;         // slot 10, +0x28
	virtual Point2D OPENYR_SYSTEM_CALL Draw_Point() = 0;                                // slot 11, +0x2C
	virtual Point2D OPENYR_SYSTEM_CALL Shadow_Point() = 0;                              // slot 12, +0x30
	virtual int OPENYR_SYSTEM_CALL Visual_Character(bool raw) = 0;                      // slot 13, +0x34
	virtual int OPENYR_SYSTEM_CALL Z_Adjust() = 0;                                      // slot 14, +0x38
	virtual int OPENYR_SYSTEM_CALL Z_Gradient() = 0;                                    // slot 15, +0x3C
	virtual bool OPENYR_SYSTEM_CALL Process() = 0;                                      // slot 16, +0x40
	virtual void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) = 0;                        // slot 17, +0x44
	virtual void OPENYR_SYSTEM_CALL Stop_Moving() = 0;                                  // slot 18, +0x48
	virtual void OPENYR_SYSTEM_CALL Do_Turn(DirStruct facing) = 0;                      // slot 19, +0x4C
	virtual void OPENYR_SYSTEM_CALL Unlimbo() = 0;                                      // slot 20, +0x50
	virtual void OPENYR_SYSTEM_CALL Tilt_Pitch_AI() = 0;                                // slot 21, +0x54
	virtual bool OPENYR_SYSTEM_CALL Power_On() = 0;                                     // slot 22, +0x58
	virtual bool OPENYR_SYSTEM_CALL Power_Off() = 0;                                    // slot 23, +0x5C
	virtual bool OPENYR_SYSTEM_CALL Is_Powered() = 0;                                   // slot 24, +0x60
	virtual bool OPENYR_SYSTEM_CALL Is_Ion_Sensitive() = 0;                             // slot 25, +0x64
	virtual bool OPENYR_SYSTEM_CALL Push(DirStruct direction) = 0;                      // slot 26, +0x68
	virtual bool OPENYR_SYSTEM_CALL Shove(DirStruct direction) = 0;                     // slot 27, +0x6C
	virtual void OPENYR_SYSTEM_CALL Force_Track(int track, CoordStruct coord) = 0;      // slot 28, +0x70
	virtual Layer OPENYR_SYSTEM_CALL In_Which_Layer() = 0;                              // slot 29, +0x74
	virtual void OPENYR_SYSTEM_CALL Force_Immediate_Destination(CoordStruct coord) = 0; // slot 30, +0x78
	virtual void OPENYR_SYSTEM_CALL Force_New_Slope(int ramp) = 0;                      // slot 31, +0x7C
	virtual bool OPENYR_SYSTEM_CALL Is_Moving_Now() = 0;                                // slot 32, +0x80
	virtual int OPENYR_SYSTEM_CALL Apparent_Speed() = 0;                                // slot 33, +0x84
	virtual int OPENYR_SYSTEM_CALL Drawing_Code() = 0;                                  // slot 34, +0x88
	virtual int OPENYR_SYSTEM_CALL Can_Fire() = 0;                                      // slot 35, +0x8C
	virtual int OPENYR_SYSTEM_CALL Get_Status() = 0;                                    // slot 36, +0x90
	virtual void OPENYR_SYSTEM_CALL Acquire_Hunter_Seeker_Target() = 0;                 // slot 37, +0x94
	virtual bool OPENYR_SYSTEM_CALL Is_Surfacing() = 0;                                 // slot 38, +0x98
	virtual void OPENYR_SYSTEM_CALL Mark_All_Occupation_Bits(MarkType mark) = 0;        // slot 39, +0x9C
	virtual bool OPENYR_SYSTEM_CALL Is_Moving_Here(CoordStruct to) = 0;                 // slot 40, +0xA0
	virtual bool OPENYR_SYSTEM_CALL Will_Jump_Tracks() = 0;                             // slot 41, +0xA4
	virtual bool OPENYR_SYSTEM_CALL Is_Really_Moving_Now() = 0;                         // slot 42, +0xA8
	virtual void OPENYR_SYSTEM_CALL Stop_Movement_Animation() = 0;                      // slot 43, +0xAC
	virtual void OPENYR_SYSTEM_CALL Limbo() = 0;                                        // slot 44, +0xB0
	virtual void OPENYR_SYSTEM_CALL Lock() = 0;                                         // slot 45, +0xB4
	virtual void OPENYR_SYSTEM_CALL Unlock() = 0;                                       // slot 46, +0xB8
	virtual int OPENYR_SYSTEM_CALL Get_Track_Number() = 0;                              // slot 47, +0xBC
	virtual int OPENYR_SYSTEM_CALL Get_Track_Index() = 0;                               // slot 48, +0xC0
	virtual int OPENYR_SYSTEM_CALL Get_Speed_Accum() = 0;                               // slot 49, +0xC4
};

// The base of every movement driver (YRpp LocomotionClass.h). As in the
// executable the object starts with two COM vtables, IPersistStream at
// +0x00 (0x7EAEC0) and ILocomotion at +0x04 (0x7EADF4), the two bases
// here, and the ILocomotion methods are __stdcall functions that receive
// the interface pointer. One QueryInterface, AddRef and Release serve both
// bases; the ILocomotion-side entries (0x4D0510, 0x4D0520, 0x4D0530:
// `this` moved back four bytes, then a jump) are the language's thunks.
// QueryInterface answers the ILocomotion pointer for IUnknown and
// ILocomotion, the object for IPersistStream and IPersist. Save (0x55AA60)
// and the worker of the derived Loads (0x55AAC0) move the object's raw
// memory image through an IStream (src/platform/com.h). The host object
// is laid out differently (wider pointers), so the image is built and
// taken apart field by field at the executable's offsets by Pack_Image /
// Unpack_Image, which every derived locomotor extends with its own fields.
// The fields keep their offsets in the comments. Converted from gamemd
// 0x55A6C0-0x55AD10 and the small entries at 0x4B4C30-0x4B6690; the
// methods not listed belong to the derived locomotors.
class LocomotionClass : public COM::IPersistStream, public ILocomotion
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

	// The interface ids QueryInterface knows, the one TryPiggyback asks
	// for, and the class factories' (read from the executable's data).
	static ClassID const IID_IUnknown;        // 0x7F7C90 (and 0x817BC0)
	static ClassID const IID_IClassFactory;   // 0x7F7CA0
	static ClassID const IID_IPersistStream;  // 0x7F7C80
	static ClassID const IID_ILocomotion;     // 0x7ED358 (and 0x817BB0)
	static ClassID const IID_IPersist;        // 0x7F7C70
	static ClassID const IID_IPiggyback;      // 0x819088

	// Every slot of the COM interfaces below (IUnknown, IPersist,
	// IPersistStream, ILocomotion) is __stdcall in the executable, `this`
	// on the stack (OPENYR_SYSTEM_CALL), as IPiggyback's are; the
	// destructor, Size and the class's own methods are not.
	//
	// IUnknown slot 0: 0x80004003 (E_POINTER) without `out`; `*out` is
	// cleared, then set to the object for IUnknown, IPersistStream,
	// ILocomotion or IPersist, with one more reference (through the AddRef
	// slot), answering 0; any other id answers 0x80004002 (E_NOINTERFACE)
	// and leaves `*out` null.
	virtual long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out);

	// IUnknown on the IPersistStream interface: the object's reference
	// count, mirrored in a global count of live locomotors; Release
	// deletes the object when the count reaches zero.
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef();
	virtual unsigned long OPENYR_SYSTEM_CALL Release();

	// IPersist slot 3: the class id. LocomotionClass's entry is the shared
	// stub 0x4C9150 (xor eax, eax); every derived locomotor answers its
	// own id.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override
	{
		(void)id;
		return 0;
	}

	// IPersistStream slot 4: 0 (S_OK) while Dirty is set, 1 (S_FALSE) when
	// it is clear.
	long OPENYR_SYSTEM_CALL IsDirty() const override;

	// IPersistStream slot 5. LocomotionClass's entry is the shared stub
	// 0x4C9150 as well; each derived locomotor's entry calls the base's
	// worker 0x55AAC0 (Load_Image below) and stores its own vtables again.
	virtual long OPENYR_SYSTEM_CALL Load(IStream * stream)
	{
		(void)stream;
		return 0;
	}

	// The worker of every derived Load (YRpp calls it LocomotionClass::Load;
	// the base's vtable slot holds the stub above, so it has a name of its
	// own here): 0x80004003 (E_POINTER) without a stream. Reads the four
	// bytes the object was saved under and announces this object for that
	// id (SwizzleManagerClass::Here_I_Am); a failed read answers its
	// HRESULT and does nothing else. Then reads the image, Size() bytes,
	// over the object: every field comes from the stream except RefCount,
	// which is kept. Owner and LinkedTo hold saved ids then and are handed
	// to the swizzle manager (LinkedTo first), also when the second read
	// failed, whose HRESULT is the answer.
	long Load_Image(IStream * stream);

	// IPersistStream slot 6 (the one entry of every locomotor): 0x80004003
	// without a stream; writes the object's id (its address, four bytes),
	// then its memory image (Size() bytes), and clears Dirty when both
	// writes succeeded and `clearDirty` is set. Answers the HRESULT of the
	// last write made.
	virtual long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty);

	// IPersistStream slot 7: the most bytes Save writes: Size() plus the
	// four-byte prefix, as a 64-bit count; 0x80004003 without `size`.
	long OPENYR_SYSTEM_CALL GetSizeMax(unsigned long long * size) const override;

	// IPersistStream slot 9: the object's size in bytes. LocomotionClass's
	// entry is the shared stub 0x4C9150 (xor eax, eax); every derived
	// locomotor answers its own size.
	virtual int Size() const { return 0; }

	// ILocomotion, in the interface's order (slot 3 onward; the first three
	// are IUnknown).
	virtual int OPENYR_SYSTEM_CALL Link_To_Object(void * object);        // slot 3:  both Owner and LinkedTo; answers S_OK
	virtual bool OPENYR_SYSTEM_CALL Is_Moving();                         // slot 4:  false
	virtual CoordStruct OPENYR_SYSTEM_CALL Destination();                // slot 5:  DefaultDestination
	virtual CoordStruct OPENYR_SYSTEM_CALL Head_To_Coord();              // slot 6:  the linked object's Location
	virtual int OPENYR_SYSTEM_CALL Can_Enter_Cell(CellStruct cell);      // slot 7:  0 (YRpp Move::OK)
	virtual bool OPENYR_SYSTEM_CALL Is_To_Have_Shadow();                 // slot 8:  true

	// Slot 9: the transform the owner's voxel body is drawn with: turned
	// about Z to its PrimaryFacing, taken as one of 32 directions (the
	// nearest), a sixteenth of a half turn each, none for direction 8
	// (east). A key that is given and is not -1 is shifted up five bits
	// and gets the direction in them.
	virtual Matrix3D OPENYR_SYSTEM_CALL Draw_Matrix(VoxelIndexKey * key);

	// Slot 10: the same for the shadow, starting from the slope matrix of
	// the cell under the owner (VoxelRampMatrix by its SlopeIndex). The key
	// is shifted up six bits for the slope first, then five for the
	// direction.
	virtual Matrix3D OPENYR_SYSTEM_CALL Shadow_Matrix(VoxelIndexKey * key);

	virtual Point2D OPENYR_SYSTEM_CALL Draw_Point();                     // slot 11: (0, 0)
	virtual int OPENYR_SYSTEM_CALL Visual_Character(bool raw);           // slot 13: 0 (YRpp VisualType::Normal)
	virtual int OPENYR_SYSTEM_CALL Z_Adjust();                           // slot 14: 0
	virtual int OPENYR_SYSTEM_CALL Z_Gradient();                         // slot 15: 2 (YRpp ZGradient::Ground)
	virtual bool OPENYR_SYSTEM_CALL Process();                           // slot 16: true
	virtual void OPENYR_SYSTEM_CALL Move_To(CoordStruct to);             // slot 17: nothing
	virtual void OPENYR_SYSTEM_CALL Stop_Moving();                       // slot 18: nothing
	virtual void OPENYR_SYSTEM_CALL Do_Turn(DirStruct facing);           // slot 19: nothing
	virtual void OPENYR_SYSTEM_CALL Unlimbo();                           // slot 20: nothing
	virtual void OPENYR_SYSTEM_CALL Tilt_Pitch_AI();                     // slot 21: nothing
	virtual bool OPENYR_SYSTEM_CALL Power_On();                          // slot 22: sets Powered, answers Is_Powered
	virtual bool OPENYR_SYSTEM_CALL Power_Off();                         // slot 23: clears Powered, answers Is_Powered
	virtual bool OPENYR_SYSTEM_CALL Is_Powered();                        // slot 24
	virtual bool OPENYR_SYSTEM_CALL Is_Ion_Sensitive();                  // slot 25: false
	virtual bool OPENYR_SYSTEM_CALL Push(DirStruct direction);           // slot 26: false
	virtual bool OPENYR_SYSTEM_CALL Shove(DirStruct direction);          // slot 27: false
	virtual void OPENYR_SYSTEM_CALL Force_Track(int track, CoordStruct coord); // slot 28: nothing

	// Slot 29 (+0x74 of the ILocomotion vtable): the layer the linked
	// object is drawn and sorted in. LocomotionClass's entry is the shared
	// stub 0x4C9150 (xor eax, eax: 0, Layer::Underground); every derived
	// locomotor has a body of its own (Drive 0x4B4820, DropPod 0x4B64D0,
	// Fly 0x4CFCF0, Hover 0x517100, Jumpjet 0x54B8D0, Mech 0x5B19D0,
	// Rocket 0x663460, Ship 0x6A3E50, Teleport 0x719E20, Tunnel 0x72A1A0,
	// Walk 0x75C7E0); the ones of the classes that exist under
	// src/locomotion/ are converted there.
	virtual Layer OPENYR_SYSTEM_CALL In_Which_Layer() { return static_cast<Layer>(0); }

	virtual void OPENYR_SYSTEM_CALL Force_Immediate_Destination(CoordStruct coord); // slot 30: nothing
	virtual void OPENYR_SYSTEM_CALL Force_New_Slope(int ramp);           // slot 31: nothing
	virtual bool OPENYR_SYSTEM_CALL Is_Moving_Now();                     // slot 32: what Is_Moving (slot 4) answers
	virtual int OPENYR_SYSTEM_CALL Drawing_Code();                       // slot 34: 0
	virtual int OPENYR_SYSTEM_CALL Can_Fire();                           // slot 35: 0 (YRpp FireError::OK)
	virtual int OPENYR_SYSTEM_CALL Get_Status();                         // slot 36: 0
	virtual void OPENYR_SYSTEM_CALL Acquire_Hunter_Seeker_Target();      // slot 37: nothing
	virtual bool OPENYR_SYSTEM_CALL Is_Surfacing();                      // slot 38: false
	virtual void OPENYR_SYSTEM_CALL Mark_All_Occupation_Bits(MarkType mark); // slot 39: nothing
	virtual bool OPENYR_SYSTEM_CALL Is_Moving_Here(CoordStruct to);      // slot 40: false
	virtual bool OPENYR_SYSTEM_CALL Will_Jump_Tracks();                  // slot 41: false
	virtual bool OPENYR_SYSTEM_CALL Is_Really_Moving_Now();              // slot 42: what Is_Moving_Now (slot 32) answers
	virtual void OPENYR_SYSTEM_CALL Stop_Movement_Animation();           // slot 43: nothing
	virtual void OPENYR_SYSTEM_CALL Limbo();                             // slot 44: nothing
	virtual void OPENYR_SYSTEM_CALL Lock();                              // slot 45: nothing
	virtual void OPENYR_SYSTEM_CALL Unlock();                            // slot 46: nothing
	virtual int OPENYR_SYSTEM_CALL Get_Track_Number();                   // slot 47: -1
	virtual int OPENYR_SYSTEM_CALL Get_Track_Index();                    // slot 48: -1
	virtual int OPENYR_SYSTEM_CALL Get_Speed_Accum();                    // slot 49: -1

	// Slot 12: where the shadow is drawn relative to the body: straight
	// below, by the owner's height adjusted for the view (TacticalClass::
	// AdjustForZ).
	virtual Point2D OPENYR_SYSTEM_CALL Shadow_Point();

	// Slot 33: the owner's current speed (its FootClass::GetCurrentSpeed).
	virtual int OPENYR_SYSTEM_CALL Apparent_Speed();

	// Makes a locomotor of class `classId` and puts it in `*holder`
	// (YRpp's ILocomotionPtr, this-call on the holder), through the
	// platform's class registry (src/platform/com.h). What the holder held
	// is released first and NOT cleared by this function: the registry
	// clears it, as CoCreateInstance does. With either server bit of
	// `context` (0x14: local or remote server) the object is asked for as
	// IUnknown, run, asked for ILocomotion, and the first reference dropped;
	// a failure before QueryInterface leaves the released pointer in the
	// holder (FIX LocomotorCreateStaleHolder: emptied first).
	// The HRESULT is returned as it comes.
	static long CreateInstance(ILocomotion ** holder, ClassID const * classId, void * outer, unsigned context);

	// Fills `*piggy` (a holder of an IPiggyback) from the locomotor in
	// `*locomotor`: no locomotor releases and clears the holder and answers
	// 0x80004002 (E_NOINTERFACE); else the locomotor is asked for
	// IPiggyback, the holder's old interface is released, and the holder
	// gets the answer (null when the locomotor has no such interface, the
	// failure HRESULT returned).
	static long TryPiggyback(IPiggyback ** piggy, ILocomotion ** locomotor);

	// The assignment of a holder of an IPiggyback (_com_ptr_t<IPiggyback>,
	// YRpp IPiggybackPtr): when `value` is not the interface held, it is
	// stored, gets a reference (slot 1) and then the old one, if any, is
	// released (slot 2). Answers `holder`. A __thiscall on the holder in
	// the executable.
	static IPiggyback ** AssignPiggyback(IPiggyback ** holder, IPiggyback * value);

	// (?) What an interface holder (YRpp's ILocomotionPtr and its kin)
	// does when it lets go: what `*holder` holds is released; the pointer
	// itself is left as it is. The executable has the body twice (two
	// holder types). Named by behavior.
	static void ReleaseHolder(COM::IPersist ** holder);
	static void ReleaseHolder(COM::IPersistStream ** holder);

	// (?) Assigns to an IPersist holder from another holder: what
	// `*source` holds is asked for IPersist ({0000010C-0000-0000-C000-
	// 000000000046}, the id at 0x818858) and the answer takes the place of
	// what `*holder` held, which is released. Without a source object the
	// holder is emptied and the answer is 0x80004002 (E_NOINTERFACE); a
	// failed query empties it too and is the answer. Named by behavior.
	static long AssignPersist(COM::IPersist ** holder, ILocomotion * const * source);

	// What the piggy-back locomotors' Save (IPersistStream slot 6) and
	// Piggyback_CLSID (IPiggyback slot 6) share; not game functions: each
	// class has its own copy of both bodies, differing only in where its
	// Piggybackee holder lies.
	long Save_With_Piggybackee(IStream * stream, int clearDirty, ILocomotion * piggybackee);
	long Piggyback_CLSID_Of(ClassID * classId, ILocomotion * const * piggybackee);

	// One more reference on the locomotor in `*locomotor`, if there is one
	// (the copy of an ILocomotionPtr; YRpp's AddRef1 and AddRef2, the same
	// body twice).
	static void AddRef1(ILocomotion ** locomotor);

	// The locomotor behind an ILocomotion pointer (every ILocomotion in the
	// game is a LocomotionClass's); not a game function.
	static LocomotionClass * Of(ILocomotion * locomotion)
	{
		return static_cast<LocomotionClass *>(locomotion);
	}

	// The frames left on `timer`, as CDTimerClass::GetTimeLeft (0x426630)
	// answers: the executable's second copy of that body, which the
	// Drive, Ship and Tunnel locomotors call.
	static int Timer_Left(CDTimerClass const & timer);

	// Set by the constructors (the NoInit one sets only LinkedTo).
	// YRpp's names and order. Every converted method reads LinkedTo (the
	// interface pointer's +0x08); Link_To_Object sets both.
	ObjectClass * Owner;     // +0x08  a FootClass in the game (MERGE)
	ObjectClass * LinkedTo;  // +0x0C  the same object
	bool Powered;            // +0x10
	bool Dirty;              // +0x11
	int RefCount;            // +0x14

	// Not a game function: the part the Hover and Jumpjet Draw_Matrix
	// bodies (0x513F40, 0x54DCC0) share instruction for instruction, the
	// matrix of a tilted body. The cache key is voided and the result is
	// lift * base * tilt, where `base` is LocomotionClass::Draw_Matrix:
	// `lift` raises the body by |sin sideways| * VoxelScaleX + |sin
	// forwards| * VoxelScaleY (truncated), `tilt` moves it along X by
	// VoxelScaleY - trunc(VoxelScaleY * cos forwards) and along Y by
	// VoxelScaleX - trunc(VoxelScaleX * cos sideways) (each truncated
	// again; the X shift negated for a forward angle below zero, the Y
	// shift for a sideways angle above zero) and turns it about X by the
	// sideways angle and about Y by the forward one (the linked object's
	// AngleRotatedSideways / AngleRotatedForwards, its type's scales).
	// With `ramp` (the Drive and Ship bodies) the result is lift * ramp *
	// base * tilt, multiplied in that order from the left.
	Matrix3D Tilted_Draw_Matrix(VoxelIndexKey * key, Matrix3D const * ramp = nullptr);

	// Not a game function: the Draw_Matrix body Drive and Ship share
	// (0x4AFF60, 0x69F670, instruction for instruction the same after
	// renaming addresses), given their slope fields. How far the body has
	// tipped onto its new slope is 1 with no `slopeRate`, else (rate -
	// frames left on `slopeTimer`) / rate. The slope matrix is the
	// identity, VoxelRampMatrix[currentRamp] for a ramp other than 0, or,
	// while the body is still tipping, the blend from `previousRamp` to
	// `currentRamp` (BlendVoxelRampMatrix). Fully tipped and upright
	// (either angle under 0.005 radians either way): the cache key, unless
	// -1, becomes key * 64 + currentRamp, and the result is slope * base
	// (base: LocomotionClass::Draw_Matrix). Otherwise Tilted_Draw_Matrix
	// with the slope matrix. Quirk kept: on the upright path the body is
	// fully tipped, so the blend there is never taken.
	Matrix3D Sloped_Draw_Matrix(VoxelIndexKey * key, int currentRamp, int previousRamp, CDTimerClass const & slopeTimer,
		int slopeRate);

	// Not game functions: the object's memory image as the executable lays
	// it out, `Size()` bytes (see the class comment). Pack_Image fills a
	// zeroed block: the two vtable addresses of the class, pointers as
	// four-byte ids (the low 32 bits of the host address: MERGE with the
	// id scheme of the save path once it is whole), the fields at their
	// offsets; what a class does not declare stays zero. Unpack_Image
	// stores the fields back, pointers as their ids, and leaves RefCount
	// alone. The base's part is the first 0x18 bytes; a derived class
	// calls the base and adds its own. `vtables` are the addresses Pack
	// writes at +0x00 and +0x04.
	virtual void Pack_Image(unsigned char * image) const;
	virtual void Unpack_Image(unsigned char const * image);
	void Pack_Base(unsigned char * image, unsigned persistVtable, unsigned locomotionVtable) const;

	// Little-endian access to an image, and a pointer's four-byte id.
	static void Put32(unsigned char * image, int offset, unsigned value);
	static unsigned Get32(unsigned char const * image, int offset);
	static void Put64(unsigned char * image, int offset, unsigned long long value);
	static unsigned long long Get64(unsigned char const * image, int offset);
	static unsigned IdOf(void const * pointer);
	static void PutDouble(unsigned char * image, int offset, double value);
	static double GetDouble(unsigned char const * image, int offset);
	static void PutCoord(unsigned char * image, int offset, CoordStruct const & value);
	static CoordStruct GetCoord(unsigned char const * image, int offset);
	// A FacingClass (0x18 bytes: the two facings, the timer's three words,
	// the rate of turn).
	static void PutFacing(unsigned char * image, int offset, FacingClass const & value);
	static FacingClass GetFacing(unsigned char const * image, int offset);

	// (?) Live locomotors, counted by AddRef and Release. Named by
	// behavior.
	static int LocomotorCount; // 0xABCD3C

	// (?) What the base Destination answers: a zero-initialized global the
	// pseudocode never writes. Named by behavior.
	static CoordStruct DefaultDestination; // 0xABCC78
};

struct Quaternion;

// (?) The 21 slope rotations as quaternions, beside VoxelRampMatrix: a
// table at 0xB43188 that the static initializer 0x754B70 sets to
// (0, 0, 0, 1) and Init_Voxel_Tables (0x754CB0, graphics/voxeltables.h)
// fills, all 21 entries.
// Named by behavior. MERGE: belongs with VoxelRampMatrix in
// graphics/matrix3d.
extern Quaternion VoxelRampQuaternion[21];

// (?) The slope matrix part way from ramp `from` to ramp `to`: for the same
// ramp VoxelRampMatrix[to]; otherwise the rotation of the quaternion
// VoxelRampQuaternion[from] slerped toward VoxelRampQuaternion[to] by
// `ratio` (taken as a float). Written to `out` and returned. A __fastcall
// free function in the original (out in ECX, from in EDX). Named by
// behavior. MERGE: belongs with CopyVoxelRampMatrix in graphics/matrix3d.
Matrix3D * BlendVoxelRampMatrix(Matrix3D * out, int from, int to, double ratio);
