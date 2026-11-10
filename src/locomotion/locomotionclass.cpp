#include "locomotion/locomotionclass.h"

#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "graphics/matrix3dmath.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "runtime/fpu.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"

#include "object/objectclass.h"

int LocomotionClass::LocomotorCount = 0;
CoordStruct LocomotionClass::DefaultDestination{0, 0, 0};

// gamemd 0x55A6C0 LocomotionClass::LocomotionClass()
LocomotionClass::LocomotionClass()
	: Owner(nullptr)
	, LinkedTo(nullptr)
	, Powered(true)
	, Dirty(true)
	, RefCount(0)
{
}

// gamemd 0x55A6F0 LocomotionClass::LocomotionClass(NoInit) (?)
// Sets the two vtables and clears LinkedTo (+0x0C), nothing else (the
// loading path).
LocomotionClass::LocomotionClass(NoInit)
	: LinkedTo(nullptr)
{
}

// {00000000-0000-0000-C000-000000000046}
ClassID const LocomotionClass::IID_IUnknown{0x00000000u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
// {00000109-0000-0000-C000-000000000046}
ClassID const LocomotionClass::IID_IPersistStream{0x00000109u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
// {070F3290-9841-11D1-B709-00A024DDAFD1}
ClassID const LocomotionClass::IID_ILocomotion{0x070F3290u, 0x9841, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
// {0000010C-0000-0000-C000-000000000046}
ClassID const LocomotionClass::IID_IPersist{0x0000010Cu, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
// {92FEA800-A184-11D1-B70A-00A024DDAFD1}
ClassID const LocomotionClass::IID_IPiggyback{0x92FEA800u, 0xA184, 0x11D1, {0xB7, 0x0A, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

// gamemd 0x5172F0 LocomotionClass::~LocomotionClass()
// The scalar deleting destructor. Its body is 0x55A6F0 (converted above as
// the NoInit constructor, the same bytes: both vtables, LinkedTo cleared);
// the memory is the language's part here.
LocomotionClass::~LocomotionClass()
{
	LinkedTo = nullptr;
}

// gamemd 0x55A9B0 LocomotionClass::QueryInterface(REFIID, LPVOID*)
// gamemd 0x4D0510 LocomotionClass::QueryInterface(REFIID, void**)
// The second address is the ILocomotion-side entry (`this` moved back four
// bytes, then a jump to the first).
long LocomotionClass::QueryInterface(ClassID const & interfaceId, void ** out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	*out = nullptr;
	// The four ids are compared in this order, each as four dwords; the
	// first and third answer the ILocomotion pointer, the second and fourth
	// the IPersistStream one. One object stands for both here.
	if (Platform_SameId(interfaceId, IID_IUnknown)) {
		*out = this;
	}
	if (Platform_SameId(interfaceId, IID_IPersistStream)) {
		*out = this;
	}
	if (Platform_SameId(interfaceId, IID_ILocomotion)) {
		*out = this;
	}
	if (Platform_SameId(interfaceId, IID_IPersist)) {
		*out = this;
	}
	if (*out == nullptr) {
		return static_cast<long>(0x80004002u); // E_NOINTERFACE
	}
	AddRef(); // through the vtable
	return 0; // S_OK
}

// gamemd 0x4B4C30 LocomotionClass::IsDirty()
long LocomotionClass::IsDirty()
{
	return Dirty ? 0 : 1; // S_OK / S_FALSE
}

// gamemd 0x55AB40 LocomotionClass::GetSizeMax(ULARGE_INTEGER*)
long LocomotionClass::GetSizeMax(unsigned long long * size)
{
	if (size == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The low dword is Size() + 4 (wrapping as a 32-bit sum), the high one 0.
	*size = static_cast<unsigned int>(Size() + 4);
	return 0; // S_OK
}

// gamemd 0x41C250 LocomotionClass::CreateInstance(ILocomotion**, const CLSID*, LPUNKNOWN, DWORD)
long LocomotionClass::CreateInstance(LocomotionClass ** holder, ClassID const * classId, void * outer, unsigned context)
{
	if (*holder != nullptr) {
		(*holder)->Release();
	}
	if ((context & 0x14) == 0) {
		void * made = nullptr;
		long const result = Platform_CoCreateInstance(*classId, outer, context, IID_ILocomotion, &made);
		*holder = static_cast<LocomotionClass *>(made);
		return result;
	}
	// A server context: the object as IUnknown first (the original reuses
	// the `outer` parameter's stack word for it), run, then asked for
	// ILocomotion into the holder, and the IUnknown reference dropped.
	// Deliberate change: the original does not write the holder when a step
	// before QueryInterface fails, leaving the pointer released above in
	// it; here the holder is null then.
	*holder = nullptr;
	void * made = nullptr;
	long result = Platform_CoCreateInstance(*classId, outer, context, IID_IUnknown, &made);
	if (static_cast<int>(result) >= 0) {
		// Every class the registry makes is a locomotor, whose IUnknown is
		// the object itself in this model.
		LocomotionClass * const unknown = static_cast<LocomotionClass *>(made);
		result = Platform_OleRun(unknown);
		if (static_cast<int>(result) >= 0) {
			void * locomotion = nullptr;
			result = unknown->QueryInterface(IID_ILocomotion, &locomotion);
			*holder = static_cast<LocomotionClass *>(locomotion);
		}
		unknown->Release();
	}
	return result;
}

// gamemd 0x45AF20 LocomotionClass::TryPiggyback(IPiggyback**, ILocomotion**)
long LocomotionClass::TryPiggyback(IPiggyback ** piggy, LocomotionClass ** locomotor)
{
	LocomotionClass * const source = *locomotor;
	if (source == nullptr) {
		IPiggyback * const held = *piggy;
		if (held != nullptr) {
			*piggy = nullptr;
			held->Release();
		}
		return static_cast<long>(0x80004002u); // E_NOINTERFACE
	}
	void * found = nullptr;
	long const result = source->QueryInterface(IID_IPiggyback, &found);
	IPiggyback * const held = *piggy;
	if (held != nullptr) {
		held->Release();
	}
	// Failure stores null, success the interface QueryInterface gave.
	*piggy = static_cast<int>(result) < 0 ? nullptr : static_cast<IPiggyback *>(found);
	return result;
}

// gamemd 0x45A170 LocomotionClass::AddRef1(LocomotionClass**)
void LocomotionClass::AddRef1(LocomotionClass ** locomotor)
{
	if (*locomotor != nullptr) {
		(*locomotor)->AddRef();
	}
}

// gamemd 0x55A950 LocomotionClass::AddRef()
// gamemd 0x4D0520 LocomotionClass::AddRef()
// The second address is the ILocomotion-side entry, as for QueryInterface.
unsigned long LocomotionClass::AddRef()
{
	// InterlockedIncrement in the original; the result is not returned
	// there (the function falls off with the increment's value in EAX).
	++LocomotorCount;
	return static_cast<unsigned long>(++RefCount);
}

// gamemd 0x55A970 LocomotionClass::Release()
// gamemd 0x4D0530 LocomotionClass::Release()
// The second address is the ILocomotion-side entry, as for QueryInterface.
unsigned long LocomotionClass::Release()
{
	--LocomotorCount;
	int const count = --RefCount;
	if (count == 0) {
		delete this;
	}
	return static_cast<unsigned long>(count);
}

// gamemd 0x55A710 LocomotionClass::Link_To_Object(void*)
int LocomotionClass::Link_To_Object(void * object)
{
	Owner = static_cast<ObjectClass *>(object);
	LinkedTo = static_cast<ObjectClass *>(object);
	return 0; // S_OK
}

// gamemd 0x55ACD0 LocomotionClass::Is_Moving()
bool LocomotionClass::Is_Moving()
{
	return false;
}

// gamemd 0x55AC70 LocomotionClass::Destination()
CoordStruct LocomotionClass::Destination()
{
	return DefaultDestination;
}

// gamemd 0x55ACA0 LocomotionClass::Head_To_Coord()
CoordStruct LocomotionClass::Head_To_Coord()
{
	return LinkedTo->Location;
}

// gamemd 0x55ABF0 LocomotionClass::Can_Enter_Cell(CellStruct)
int LocomotionClass::Can_Enter_Cell(CellStruct)
{
	return 0;
}

// gamemd 0x55ABE0 LocomotionClass::Is_To_Have_Shadow()
bool LocomotionClass::Is_To_Have_Shadow()
{
	return true;
}

// gamemd 0x55ABD0 LocomotionClass::Draw_Point()
Point2D LocomotionClass::Draw_Point()
{
	return Point2D{0, 0};
}

// gamemd 0x55ABC0 LocomotionClass::Visual_Character(bool)
int LocomotionClass::Visual_Character(bool)
{
	return 0;
}

// gamemd 0x55ABA0 LocomotionClass::Z_Adjust()
int LocomotionClass::Z_Adjust()
{
	return 0;
}

// gamemd 0x55ABB0 LocomotionClass::Z_Gradient()
int LocomotionClass::Z_Gradient()
{
	return 2;
}

// gamemd 0x55AC60 LocomotionClass::Process()
bool LocomotionClass::Process()
{
	return true;
}

// gamemd 0x55AC50 LocomotionClass::Move_To(CoordStruct)
void LocomotionClass::Move_To(CoordStruct)
{
}

// gamemd 0x55AC40 LocomotionClass::Stop_Moving()
void LocomotionClass::Stop_Moving()
{
}

// gamemd 0x55AC30 LocomotionClass::Do_Turn(DirStruct)
void LocomotionClass::Do_Turn(DirStruct)
{
}

// gamemd 0x55AC20 LocomotionClass::Unlimbo()
void LocomotionClass::Unlimbo()
{
}

// gamemd 0x55AB90 LocomotionClass::Tilt_Pitch_AI()
void LocomotionClass::Tilt_Pitch_AI()
{
}

// gamemd 0x55A8F0 LocomotionClass::Power_On()
bool LocomotionClass::Power_On()
{
	Powered = true;
	// Through the vtable (slot 24 of ILocomotion), so a derived locomotor
	// answers for itself.
	return Is_Powered();
}

// gamemd 0x55A910 LocomotionClass::Power_Off()
bool LocomotionClass::Power_Off()
{
	Powered = false;
	return Is_Powered();
}

// gamemd 0x55A930 LocomotionClass::Is_Powered()
bool LocomotionClass::Is_Powered()
{
	return Powered;
}

// gamemd 0x55A940 LocomotionClass::Is_Ion_Sensitive()
bool LocomotionClass::Is_Ion_Sensitive()
{
	return false;
}

// gamemd 0x55AB70 LocomotionClass::Push(DirStruct)
bool LocomotionClass::Push(DirStruct)
{
	return false;
}

// gamemd 0x55AB80 LocomotionClass::Shove(DirStruct)
bool LocomotionClass::Shove(DirStruct)
{
	return false;
}

// gamemd 0x55AC10 LocomotionClass::Force_Track(int, CoordStruct)
void LocomotionClass::Force_Track(int, CoordStruct)
{
}

// gamemd 0x55AC00 LocomotionClass::Force_Immediate_Destination(CoordStruct)
void LocomotionClass::Force_Immediate_Destination(CoordStruct)
{
}

// gamemd 0x55ACE0 LocomotionClass::Force_New_Slope(int)
void LocomotionClass::Force_New_Slope(int)
{
}

// gamemd 0x55ACF0 LocomotionClass::Drawing_Code()
int LocomotionClass::Drawing_Code()
{
	return 0;
}

// gamemd 0x55AD00 LocomotionClass::Can_Fire()
int LocomotionClass::Can_Fire()
{
	return 0;
}

// gamemd 0x55A8C0 LocomotionClass::Shadow_Point()
Point2D LocomotionClass::Shadow_Point()
{
	// The owner's height (slot 114) through the view adjustment; X is 0.
	int const adjusted = TacticalClass::AdjustForZ(LinkedTo->GetHeight());
	return Point2D{0, adjusted};
}

// gamemd 0x55AD10 LocomotionClass::Apparent_Speed()
int LocomotionClass::Apparent_Speed()
{
	// Slot 334 (+0x538) of the owner, a FootClass in the game.
	return static_cast<FootClass *>(LinkedTo)->GetCurrentSpeed();
}

namespace {

// The owner's body facing as one of 32 directions, the nearest one:
// 0 north, 8 east, and so on around.
int Facing32(ObjectClass const * owner)
{
	DirStruct const facing = static_cast<TechnoClass const *>(owner)->PrimaryFacing.Current();
	return static_cast<int>((((static_cast<unsigned>(facing.Raw) >> 10) + 1) >> 1) & 0x1F);
}

// The turn about Z for one of those directions: none for east, a sixteenth
// of a half turn per direction (the double at 0x7E4408 is -pi/16). The
// product is formed on the x87 stack and stored as a float; the float then
// picks the entries of the sine and cosine tables, so both steps chop as
// the original's do.
float FacingAngle(int direction)
{
	return FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(direction - 8), -0.19634954084936207));
}

} // namespace

// Both functions below read the object at +0x0C (the interface pointer's
// +0x08), LinkedTo.

// gamemd 0x55A730 LocomotionClass::Draw_Matrix(VoxelIndexKey*)
Matrix3D LocomotionClass::Draw_Matrix(VoxelIndexKey * key)
{
	Matrix3D matrix;
	Matrix3D_MakeIdentity(&matrix);
	Matrix3D_RotateZ(&matrix, FacingAngle(Facing32(LinkedTo)));
	if (key != nullptr && key->Value != -1) {
		// The facing is asked for a second time for the key.
		key->Value = static_cast<int>(static_cast<unsigned>(key->Value) << 5);
		key->Value |= Facing32(LinkedTo);
	}
	return matrix;
}

// gamemd 0x55A7D0 LocomotionClass::Shadow_Matrix(VoxelIndexKey*)
Matrix3D LocomotionClass::Shadow_Matrix(VoxelIndexKey * key)
{
	CoordStruct const where = LinkedTo->Location;
	CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y});
	unsigned const slope = cell->SlopeIndex;
	Matrix3D matrix;
	CopyVoxelRampMatrix(&matrix, static_cast<int>(slope));
	Matrix3D_RotateZ(&matrix, FacingAngle(Facing32(LinkedTo)));
	if (key != nullptr && key->Value != -1) {
		key->Value = static_cast<int>(((static_cast<unsigned>(key->Value) << 6) + slope) << 5);
		key->Value |= Facing32(LinkedTo);
	}
	return matrix;
}

// gamemd 0x4B6610 LocomotionClass::Is_Moving_Now()
bool LocomotionClass::Is_Moving_Now()
{
	return Is_Moving(); // ILocomotion slot 4, through the vtable
}

// gamemd 0x4B4C60 LocomotionClass::Get_Status()
int LocomotionClass::Get_Status()
{
	return 0;
}

// gamemd 0x4B4C70 LocomotionClass::Acquire_Hunter_Seeker_Target()
void LocomotionClass::Acquire_Hunter_Seeker_Target()
{
}

// gamemd 0x4B4C80 LocomotionClass::Is_Surfacing()
bool LocomotionClass::Is_Surfacing()
{
	return false;
}

// gamemd 0x4B6620 LocomotionClass::Mark_All_Occupation_Bits(MarkType)
void LocomotionClass::Mark_All_Occupation_Bits(MarkType /*mark*/)
{
}

// gamemd 0x4B6630 LocomotionClass::Is_Moving_Here(CoordStruct)
bool LocomotionClass::Is_Moving_Here(CoordStruct /*to*/)
{
	return false;
}

// gamemd 0x4B6640 LocomotionClass::Will_Jump_Tracks()
bool LocomotionClass::Will_Jump_Tracks()
{
	return false;
}

// gamemd 0x4B4C50 LocomotionClass::Is_Really_Moving_Now()
bool LocomotionClass::Is_Really_Moving_Now()
{
	return Is_Moving_Now(); // ILocomotion slot 32, through the vtable
}

// gamemd 0x4B4C90 LocomotionClass::Stop_Movement_Animation()
void LocomotionClass::Stop_Movement_Animation()
{
}

// gamemd 0x4B4CA0 LocomotionClass::Limbo()
void LocomotionClass::Limbo()
{
}

// gamemd 0x4B6650 LocomotionClass::Lock()
void LocomotionClass::Lock()
{
}

// gamemd 0x4B6660 LocomotionClass::Unlock()
void LocomotionClass::Unlock()
{
}

// gamemd 0x4B6670 LocomotionClass::Get_Track_Number()
int LocomotionClass::Get_Track_Number()
{
	return -1;
}

// gamemd 0x4B6680 LocomotionClass::Get_Track_Index()
int LocomotionClass::Get_Track_Index()
{
	return -1;
}

// gamemd 0x4B6690 LocomotionClass::Get_Speed_Accum()
int LocomotionClass::Get_Speed_Accum()
{
	return -1;
}
