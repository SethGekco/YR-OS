#include "locomotion/locomotionclass.h"

#include "cell/cellclass.h"
#include "facing/facingclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "graphics/matrix3dmath.h"
#include "graphics/quaternion.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "library/delta4.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/timer.h"
#include "swizzle/swizzlemanagerclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include "object/objectclass.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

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
// {00000001-0000-0000-C000-000000000046}
ClassID const LocomotionClass::IID_IClassFactory{0x00000001u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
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
long OPENYR_SYSTEM_CALL LocomotionClass::QueryInterface(ClassID const & interfaceId, void ** out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	*out = nullptr;
	// The four ids are compared in this order, each as four dwords; the
	// first and third answer the ILocomotion pointer, the second and fourth
	// the IPersistStream one (the object).
	if (Platform_SameId(interfaceId, IID_IUnknown)) {
		*out = static_cast<ILocomotion *>(this);
	}
	if (Platform_SameId(interfaceId, IID_IPersistStream)) {
		*out = static_cast<COM::IPersistStream *>(this);
	}
	if (Platform_SameId(interfaceId, IID_ILocomotion)) {
		*out = static_cast<ILocomotion *>(this);
	}
	if (Platform_SameId(interfaceId, IID_IPersist)) {
		*out = static_cast<COM::IPersist *>(this);
	}
	if (*out == nullptr) {
		return static_cast<long>(0x80004002u); // E_NOINTERFACE
	}
	AddRef(); // through the vtable
	return 0; // S_OK
}

// gamemd 0x4B4C30 LocomotionClass::IsDirty()
long OPENYR_SYSTEM_CALL LocomotionClass::IsDirty() const
{
	return Dirty ? 0 : 1; // S_OK / S_FALSE
}

// gamemd 0x55AB40 LocomotionClass::GetSizeMax(ULARGE_INTEGER*)
long OPENYR_SYSTEM_CALL LocomotionClass::GetSizeMax(unsigned long long * size) const
{
	if (size == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The low dword is Size() + 4 (wrapping as a 32-bit sum), the high one 0.
	*size = static_cast<unsigned int>(Size() + 4);
	return 0; // S_OK
}

// gamemd 0x41C250 LocomotionClass::CreateInstance(ILocomotion**, const CLSID*, LPUNKNOWN, DWORD)
long LocomotionClass::CreateInstance(ILocomotion ** holder, ClassID const * classId, void * outer, unsigned context)
{
	if (*holder != nullptr) {
		(*holder)->Release();
	}
	if ((context & 0x14) == 0) {
		void * made = nullptr;
		long const result = Platform_CoCreateInstance(*classId, outer, context, IID_ILocomotion, &made);
		*holder = static_cast<ILocomotion *>(made);
		return result;
	}
	// A server context: the object as IUnknown first (the original reuses
	// the `outer` parameter's stack word for it), run, then asked for
	// ILocomotion into the holder, and the IUnknown reference dropped.
	// Quirk kept: when a step before QueryInterface fails the holder is not
	// written, so it keeps the pointer released above (stale).
	if constexpr (Fixes::Enabled) {
		// FIX LocomotorCreateStaleHolder: the executable leaves the pointer
		// it released in the holder when the creation or OleRun fails (a
		// stale pointer its caller releases or calls again); this empties
		// the holder first.
		*holder = nullptr;
	}
	void * made = nullptr;
	long result = Platform_CoCreateInstance(*classId, outer, context, IID_IUnknown, &made);
	if (static_cast<int>(result) >= 0) {
		COM::IUnknown * const unknown = static_cast<COM::IUnknown *>(made);
		result = Platform_OleRun(unknown);
		if (static_cast<int>(result) >= 0) {
			void * locomotion = nullptr;
			result = unknown->QueryInterface(IID_ILocomotion, &locomotion);
			*holder = static_cast<ILocomotion *>(locomotion);
		}
		unknown->Release();
	}
	return result;
}

// gamemd 0x45AF20 LocomotionClass::TryPiggyback(IPiggyback**, ILocomotion**)
long LocomotionClass::TryPiggyback(IPiggyback ** piggy, ILocomotion ** locomotor)
{
	ILocomotion * const source = *locomotor;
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

// gamemd 0x5233A0 _com_ptr_t<IPiggyback>::operator=(IPiggyback *)
IPiggyback ** LocomotionClass::AssignPiggyback(IPiggyback ** holder, IPiggyback * value)
{
	IPiggyback * const old = *holder;
	if (old != value) {
		*holder = value;
		if (value != nullptr) {
			value->AddRef(); // slot 1
		}
		if (old != nullptr) {
			old->Release(); // slot 2
		}
	}
	return holder;
}

// gamemd 0x45A170 LocomotionClass::AddRef1(ILocomotion**)
// gamemd 0x6CE270 LocomotionClass::AddRef2(LocomotionClass**)
// (The executable has the body twice, for two holder types.)
void LocomotionClass::AddRef1(ILocomotion ** locomotor)
{
	if (*locomotor != nullptr) {
		(*locomotor)->AddRef();
	}
}

// gamemd 0x55A950 LocomotionClass::AddRef()
// gamemd 0x4D0520 LocomotionClass::AddRef()
// The second address is the ILocomotion-side entry, as for QueryInterface.
unsigned long OPENYR_SYSTEM_CALL LocomotionClass::AddRef()
{
	// InterlockedIncrement in the original; the result is not returned
	// there (the function falls off with the increment's value in EAX).
	++LocomotorCount;
	return static_cast<unsigned long>(++RefCount);
}

// gamemd 0x55A970 LocomotionClass::Release()
// gamemd 0x4D0530 LocomotionClass::Release()
// The second address is the ILocomotion-side entry, as for QueryInterface.
unsigned long OPENYR_SYSTEM_CALL LocomotionClass::Release()
{
	--LocomotorCount;
	int const count = --RefCount;
	if (count == 0) {
		delete this;
	}
	return static_cast<unsigned long>(count);
}

// gamemd 0x55A710 LocomotionClass::Link_To_Object(void*)
int OPENYR_SYSTEM_CALL LocomotionClass::Link_To_Object(void * object)
{
	Owner = static_cast<ObjectClass *>(object);
	LinkedTo = static_cast<ObjectClass *>(object);
	return 0; // S_OK
}

// gamemd 0x55ACD0 LocomotionClass::Is_Moving()
bool OPENYR_SYSTEM_CALL LocomotionClass::Is_Moving()
{
	return false;
}

// gamemd 0x55AC70 LocomotionClass::Destination()
CoordStruct OPENYR_SYSTEM_CALL LocomotionClass::Destination()
{
	return DefaultDestination;
}

// gamemd 0x55ACA0 LocomotionClass::Head_To_Coord()
CoordStruct OPENYR_SYSTEM_CALL LocomotionClass::Head_To_Coord()
{
	return LinkedTo->Location;
}

// gamemd 0x55ABF0 LocomotionClass::Can_Enter_Cell(CellStruct)
int OPENYR_SYSTEM_CALL LocomotionClass::Can_Enter_Cell(CellStruct)
{
	return 0;
}

// gamemd 0x55ABE0 LocomotionClass::Is_To_Have_Shadow()
bool OPENYR_SYSTEM_CALL LocomotionClass::Is_To_Have_Shadow()
{
	return true;
}

// gamemd 0x55ABD0 LocomotionClass::Draw_Point()
Point2D OPENYR_SYSTEM_CALL LocomotionClass::Draw_Point()
{
	return Point2D{0, 0};
}

// gamemd 0x55ABC0 LocomotionClass::Visual_Character(bool)
int OPENYR_SYSTEM_CALL LocomotionClass::Visual_Character(bool)
{
	return 0;
}

// gamemd 0x55ABA0 LocomotionClass::Z_Adjust()
int OPENYR_SYSTEM_CALL LocomotionClass::Z_Adjust()
{
	return 0;
}

// gamemd 0x55ABB0 LocomotionClass::Z_Gradient()
int OPENYR_SYSTEM_CALL LocomotionClass::Z_Gradient()
{
	return 2;
}

// gamemd 0x55AC60 LocomotionClass::Process()
bool OPENYR_SYSTEM_CALL LocomotionClass::Process()
{
	return true;
}

// gamemd 0x55AC50 LocomotionClass::Move_To(CoordStruct)
void OPENYR_SYSTEM_CALL LocomotionClass::Move_To(CoordStruct)
{
}

// gamemd 0x55AC40 LocomotionClass::Stop_Moving()
void OPENYR_SYSTEM_CALL LocomotionClass::Stop_Moving()
{
}

// gamemd 0x55AC30 LocomotionClass::Do_Turn(DirStruct)
void OPENYR_SYSTEM_CALL LocomotionClass::Do_Turn(DirStruct)
{
}

// gamemd 0x55AC20 LocomotionClass::Unlimbo()
void OPENYR_SYSTEM_CALL LocomotionClass::Unlimbo()
{
}

// gamemd 0x55AB90 LocomotionClass::Tilt_Pitch_AI()
void OPENYR_SYSTEM_CALL LocomotionClass::Tilt_Pitch_AI()
{
}

// gamemd 0x55A8F0 LocomotionClass::Power_On()
bool OPENYR_SYSTEM_CALL LocomotionClass::Power_On()
{
	Powered = true;
	// Through the vtable (slot 24 of ILocomotion), so a derived locomotor
	// answers for itself.
	return Is_Powered();
}

// gamemd 0x55A910 LocomotionClass::Power_Off()
bool OPENYR_SYSTEM_CALL LocomotionClass::Power_Off()
{
	Powered = false;
	return Is_Powered();
}

// gamemd 0x55A930 LocomotionClass::Is_Powered()
bool OPENYR_SYSTEM_CALL LocomotionClass::Is_Powered()
{
	return Powered;
}

// gamemd 0x55A940 LocomotionClass::Is_Ion_Sensitive()
bool OPENYR_SYSTEM_CALL LocomotionClass::Is_Ion_Sensitive()
{
	return false;
}

// gamemd 0x55AB70 LocomotionClass::Push(DirStruct)
bool OPENYR_SYSTEM_CALL LocomotionClass::Push(DirStruct)
{
	return false;
}

// gamemd 0x55AB80 LocomotionClass::Shove(DirStruct)
bool OPENYR_SYSTEM_CALL LocomotionClass::Shove(DirStruct)
{
	return false;
}

// gamemd 0x55AC10 LocomotionClass::Force_Track(int, CoordStruct)
void OPENYR_SYSTEM_CALL LocomotionClass::Force_Track(int, CoordStruct)
{
}

// gamemd 0x55AC00 LocomotionClass::Force_Immediate_Destination(CoordStruct)
void OPENYR_SYSTEM_CALL LocomotionClass::Force_Immediate_Destination(CoordStruct)
{
}

// gamemd 0x55ACE0 LocomotionClass::Force_New_Slope(int)
void OPENYR_SYSTEM_CALL LocomotionClass::Force_New_Slope(int)
{
}

// gamemd 0x55ACF0 LocomotionClass::Drawing_Code()
int OPENYR_SYSTEM_CALL LocomotionClass::Drawing_Code()
{
	return 0;
}

// gamemd 0x55AD00 LocomotionClass::Can_Fire()
int OPENYR_SYSTEM_CALL LocomotionClass::Can_Fire()
{
	return 0;
}

// gamemd 0x55A8C0 LocomotionClass::Shadow_Point()
Point2D OPENYR_SYSTEM_CALL LocomotionClass::Shadow_Point()
{
	// The owner's height (slot 114) through the view adjustment; X is 0.
	int const adjusted = TacticalClass::AdjustForZ(LinkedTo->GetHeight());
	return Point2D{0, adjusted};
}

// gamemd 0x55AD10 LocomotionClass::Apparent_Speed()
int OPENYR_SYSTEM_CALL LocomotionClass::Apparent_Speed()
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
Matrix3D OPENYR_SYSTEM_CALL LocomotionClass::Draw_Matrix(VoxelIndexKey * key)
{
	// LIBRARY Delta4 (Phobos 0.4): a teleporting vehicle on its slope,
	// turned over.
	if constexpr (Library::Points) {
		Matrix3D still;
		if (Library::Delta4::Still_Matrix(this, key, &still, true)) {
			return still;
		}
	}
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
Matrix3D OPENYR_SYSTEM_CALL LocomotionClass::Shadow_Matrix(VoxelIndexKey * key)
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

// Not a game function (see the header): the tilted branch of the Hover and
// Jumpjet Draw_Matrix bodies, and of Drive's and Ship's (with a ramp).
Matrix3D LocomotionClass::Tilted_Draw_Matrix(VoxelIndexKey * key, Matrix3D const * ramp)
{
	TechnoClass const * const techno = static_cast<TechnoClass const *>(LinkedTo);
	if (key != nullptr) {
		key->Value = -1;
	}

	Matrix3D lift;
	Matrix3D tilt;
	Matrix3D_MakeIdentity(&lift);
	Matrix3D_MakeIdentity(&tilt);

	// The two scales (the type through slot 33, asked twice) and three of
	// the four sines and cosines are stored as floats before use; the sine
	// of the sideways angle is used straight off the x87 stack, at full
	// width.
	float const scaleX = FPU::Chop_To_Float(LinkedTo->GetTechnoType()->VoxelScaleX); // +0x360
	float const scaleY = FPU::Chop_To_Float(LinkedTo->GetTechnoType()->VoxelScaleY); // +0x368
	float const cosForwards = FPU::Chop_To_Float(Math::cos(static_cast<double>(techno->AngleRotatedForwards))); // +0x32C
	float const sinForwards = FPU::Chop_To_Float(Math::sin(static_cast<double>(techno->AngleRotatedForwards)));
	float const cosSideways = FPU::Chop_To_Float(Math::cos(static_cast<double>(techno->AngleRotatedSideways))); // +0x328
	double const sinSideways = Math::sin(static_cast<double>(techno->AngleRotatedSideways));

	int const rise = FPU::Ftol(FPU::Chop_Add(
		FPU::Chop_Multiply(std::fabs(sinSideways), static_cast<double>(scaleX)),
		FPU::Chop_Multiply(std::fabs(static_cast<double>(sinForwards)), static_cast<double>(scaleY))));
	// scale - trunc(cos * scale), truncated again.
	int shiftX = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(scaleY), static_cast<double>(
		FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(cosForwards), static_cast<double>(scaleY))))));
	int shiftY = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(scaleX), static_cast<double>(
		FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(cosSideways), static_cast<double>(scaleX))))));
	if (techno->AngleRotatedForwards < 0.0f) { // 0x7E1748
		shiftX = -shiftX;
	}
	if (techno->AngleRotatedSideways > 0.0f) {
		shiftY = -shiftY;
	}

	Matrix3D_TranslateZ(&lift, static_cast<float>(rise));
	Matrix3D_TranslateX(&tilt, static_cast<float>(shiftX));
	Matrix3D_TranslateY(&tilt, static_cast<float>(shiftY));
	Matrix3D_RotateX(&tilt, techno->AngleRotatedSideways);
	Matrix3D_RotateY(&tilt, techno->AngleRotatedForwards);

	Matrix3D const base = LocomotionClass::Draw_Matrix(key); // 0x55A730, not through the vtable (the key is -1 by now)
	Matrix3D liftedBase;
	Matrix3D result;
	if (ramp == nullptr) {
		Matrix3D_MatrixMultiply(&liftedBase, &lift, &base);
	} else {
		// Drive and Ship: ((lift * ramp) * base) * tilt (0x5AF980 three
		// times).
		Matrix3D liftedRamp;
		Matrix3D_MatrixMultiply(&liftedRamp, &lift, ramp);
		Matrix3D_MatrixMultiply(&liftedBase, &liftedRamp, &base);
	}
	Matrix3D_MatrixMultiply(&result, &liftedBase, &tilt);
	return result;
}

// gamemd 0x754B70 VoxelRampQuaternion initializer (?)
// The 21 entries (0, 0, 0, 1) through the constructor 0x645C30; no exit
// routine. Init_Voxel_Tables fills them.
Quaternion VoxelRampQuaternion[21] = {
	{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f},
	{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f},
	{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f},
	{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f},
	{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f},
	{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f},
	{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}; // 0xB43188

// gamemd 0x755A40 BlendVoxelRampMatrix(Matrix3D *, int, int, double) (?)
Matrix3D * BlendVoxelRampMatrix(Matrix3D * out, int from, int to, double ratio)
{
	if (from == to) {
		*out = VoxelRampMatrix[to]; // 0xB45188, the index not checked
		return out;
	}
	// The indices are not checked either.
	Quaternion blend;
	Quaternion::Slerp(&blend, VoxelRampQuaternion[from], VoxelRampQuaternion[to], static_cast<float>(ratio)); // 0x646590
	Matrix3D rotation;
	Matrix3D::FromQuaternion(&rotation, &blend); // 0x646980
	*out = rotation;
	return out;
}

// Not a game function (see the header): the Draw_Matrix body of Drive and
// Ship.
Matrix3D LocomotionClass::Sloped_Draw_Matrix(VoxelIndexKey * key, int currentRamp, int previousRamp,
	CDTimerClass const & slopeTimer, int slopeRate)
{
	// How far the body has tipped: fild / fidiv against the double 1.0
	// (0x7E1718), the timer's frames left inlined.
	auto const tipped = [&]() {
		if (slopeRate == 0) {
			return 1.0;
		}
		return FPU::Chop_Divide(static_cast<double>(slopeRate - Timer_Left(slopeTimer)), static_cast<double>(slopeRate));
	};
	// The slope matrix (made after the base matrix in the executable; it
	// reads no state the base changes).
	auto const slope = [&](Matrix3D * ramp) {
		Matrix3D_MakeIdentity(ramp); // 0x5AE860
		if (slopeRate != 0 && tipped() < 1.0) {
			// The tilted path asks the timer through 0x4B4D70 here.
			BlendVoxelRampMatrix(ramp, previousRamp, currentRamp, tipped()); // 0x755A40
		} else if (currentRamp != 0) {
			CopyVoxelRampMatrix(ramp, currentRamp); // 0x7559B0
		}
	};
	TechnoClass const * const techno = static_cast<TechnoClass const *>(LinkedTo);
	// Each angle as a float against the double 0.005 (0x7E44E8).
	if (tipped() == 1.0 && std::fabs(static_cast<double>(techno->AngleRotatedSideways)) < 0.005 // +0x328
		&& std::fabs(static_cast<double>(techno->AngleRotatedForwards)) < 0.005) {             // +0x32C
		if (key != nullptr && key->Value != -1) {
			key->Value = static_cast<int>(static_cast<unsigned>(key->Value) << 6) + currentRamp;
		}
		Matrix3D const base = LocomotionClass::Draw_Matrix(key); // 0x55A730, not through the vtable
		Matrix3D ramp;
		slope(&ramp);
		Matrix3D result;
		Matrix3D_MatrixMultiply(&result, &ramp, &base); // 0x5AF980
		return result;
	}
	// The executable writes Tilted_Draw_Matrix's instructions out here,
	// the key voided just before the base matrix rather than first.
	Matrix3D ramp;
	slope(&ramp);
	return Tilted_Draw_Matrix(key, &ramp);
}

// gamemd 0x4B6610 LocomotionClass::Is_Moving_Now()
bool OPENYR_SYSTEM_CALL LocomotionClass::Is_Moving_Now()
{
	return Is_Moving(); // ILocomotion slot 4, through the vtable
}

// gamemd 0x4B4C60 LocomotionClass::Get_Status()
int OPENYR_SYSTEM_CALL LocomotionClass::Get_Status()
{
	return 0;
}

// gamemd 0x4B4C70 LocomotionClass::Acquire_Hunter_Seeker_Target()
void OPENYR_SYSTEM_CALL LocomotionClass::Acquire_Hunter_Seeker_Target()
{
}

// gamemd 0x4B4C80 LocomotionClass::Is_Surfacing()
bool OPENYR_SYSTEM_CALL LocomotionClass::Is_Surfacing()
{
	return false;
}

// gamemd 0x4B6620 LocomotionClass::Mark_All_Occupation_Bits(MarkType)
void OPENYR_SYSTEM_CALL LocomotionClass::Mark_All_Occupation_Bits(MarkType /*mark*/)
{
}

// gamemd 0x4B6630 LocomotionClass::Is_Moving_Here(CoordStruct)
bool OPENYR_SYSTEM_CALL LocomotionClass::Is_Moving_Here(CoordStruct /*to*/)
{
	return false;
}

// gamemd 0x4B6640 LocomotionClass::Will_Jump_Tracks()
bool OPENYR_SYSTEM_CALL LocomotionClass::Will_Jump_Tracks()
{
	return false;
}

// gamemd 0x4B4C50 LocomotionClass::Is_Really_Moving_Now()
bool OPENYR_SYSTEM_CALL LocomotionClass::Is_Really_Moving_Now()
{
	return Is_Moving_Now(); // ILocomotion slot 32, through the vtable
}

// gamemd 0x4B4C90 LocomotionClass::Stop_Movement_Animation()
void OPENYR_SYSTEM_CALL LocomotionClass::Stop_Movement_Animation()
{
}

// gamemd 0x4B4CA0 LocomotionClass::Limbo()
void OPENYR_SYSTEM_CALL LocomotionClass::Limbo()
{
}

// gamemd 0x4B6650 LocomotionClass::Lock()
void OPENYR_SYSTEM_CALL LocomotionClass::Lock()
{
}

// gamemd 0x4B6660 LocomotionClass::Unlock()
void OPENYR_SYSTEM_CALL LocomotionClass::Unlock()
{
}

// gamemd 0x4B6670 LocomotionClass::Get_Track_Number()
int OPENYR_SYSTEM_CALL LocomotionClass::Get_Track_Number()
{
	return -1;
}

// gamemd 0x4B6680 LocomotionClass::Get_Track_Index()
int OPENYR_SYSTEM_CALL LocomotionClass::Get_Track_Index()
{
	return -1;
}

// gamemd 0x4B6690 LocomotionClass::Get_Speed_Accum()
int OPENYR_SYSTEM_CALL LocomotionClass::Get_Speed_Accum()
{
	return -1;
}

// Image helpers, not game functions (see the header).
void LocomotionClass::Put32(unsigned char * image, int offset, unsigned value)
{
	image[offset] = static_cast<unsigned char>(value);
	image[offset + 1] = static_cast<unsigned char>(value >> 8);
	image[offset + 2] = static_cast<unsigned char>(value >> 16);
	image[offset + 3] = static_cast<unsigned char>(value >> 24);
}

unsigned LocomotionClass::Get32(unsigned char const * image, int offset)
{
	return static_cast<unsigned>(image[offset]) | static_cast<unsigned>(image[offset + 1]) << 8
		| static_cast<unsigned>(image[offset + 2]) << 16 | static_cast<unsigned>(image[offset + 3]) << 24;
}

void LocomotionClass::Put64(unsigned char * image, int offset, unsigned long long value)
{
	Put32(image, offset, static_cast<unsigned>(value));
	Put32(image, offset + 4, static_cast<unsigned>(value >> 32));
}

unsigned long long LocomotionClass::Get64(unsigned char const * image, int offset)
{
	return static_cast<unsigned long long>(Get32(image, offset))
		| static_cast<unsigned long long>(Get32(image, offset + 4)) << 32;
}

unsigned LocomotionClass::IdOf(void const * pointer)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
}

void LocomotionClass::PutDouble(unsigned char * image, int offset, double value)
{
	unsigned long long bits;
	std::memcpy(&bits, &value, sizeof bits);
	Put64(image, offset, bits);
}

double LocomotionClass::GetDouble(unsigned char const * image, int offset)
{
	unsigned long long const bits = Get64(image, offset);
	double value;
	std::memcpy(&value, &bits, sizeof value);
	return value;
}

void LocomotionClass::PutCoord(unsigned char * image, int offset, CoordStruct const & value)
{
	Put32(image, offset, static_cast<unsigned>(value.X));
	Put32(image, offset + 4, static_cast<unsigned>(value.Y));
	Put32(image, offset + 8, static_cast<unsigned>(value.Z));
}

CoordStruct LocomotionClass::GetCoord(unsigned char const * image, int offset)
{
	return CoordStruct{static_cast<int>(Get32(image, offset)), static_cast<int>(Get32(image, offset + 4)),
		static_cast<int>(Get32(image, offset + 8))};
}

void LocomotionClass::PutFacing(unsigned char * image, int offset, FacingClass const & value)
{
	Put32(image, offset + 0x00, static_cast<unsigned>(value.DesiredFacing.Raw) | static_cast<unsigned>(value.DesiredFacing.Padding) << 16);
	Put32(image, offset + 0x04, static_cast<unsigned>(value.StartFacing.Raw) | static_cast<unsigned>(value.StartFacing.Padding) << 16);
	Put32(image, offset + 0x08, static_cast<unsigned>(value.RotationTimer.StartTime));
	Put32(image, offset + 0x0C, static_cast<unsigned>(value.RotationTimer.Clock));
	Put32(image, offset + 0x10, static_cast<unsigned>(value.RotationTimer.TimeLeft));
	Put32(image, offset + 0x14, static_cast<unsigned>(value.ROT.Raw) | static_cast<unsigned>(value.ROT.Padding) << 16);
}

FacingClass LocomotionClass::GetFacing(unsigned char const * image, int offset)
{
	FacingClass value;
	unsigned word = Get32(image, offset + 0x00);
	value.DesiredFacing = DirStruct{static_cast<unsigned short>(word), static_cast<unsigned short>(word >> 16)};
	word = Get32(image, offset + 0x04);
	value.StartFacing = DirStruct{static_cast<unsigned short>(word), static_cast<unsigned short>(word >> 16)};
	value.RotationTimer.StartTime = static_cast<int>(Get32(image, offset + 0x08));
	value.RotationTimer.Clock = static_cast<int>(Get32(image, offset + 0x0C));
	value.RotationTimer.TimeLeft = static_cast<int>(Get32(image, offset + 0x10));
	word = Get32(image, offset + 0x14);
	value.ROT = DirStruct{static_cast<unsigned short>(word), static_cast<unsigned short>(word >> 16)};
	return value;
}

void LocomotionClass::Pack_Base(unsigned char * image, unsigned persistVtable, unsigned locomotionVtable) const
{
	Put32(image, 0x00, persistVtable);
	Put32(image, 0x04, locomotionVtable);
	Put32(image, 0x08, IdOf(Owner));
	Put32(image, 0x0C, IdOf(LinkedTo));
	image[0x10] = Powered ? 1 : 0;
	image[0x11] = Dirty ? 1 : 0;
	Put32(image, 0x14, static_cast<unsigned>(RefCount));
}

void LocomotionClass::Pack_Image(unsigned char * image) const
{
	Pack_Base(image, 0x7EAEC0u, 0x7EADF4u);
}

void LocomotionClass::Unpack_Image(unsigned char const * image)
{
	Owner = reinterpret_cast<ObjectClass *>(static_cast<std::uintptr_t>(Get32(image, 0x08)));
	LinkedTo = reinterpret_cast<ObjectClass *>(static_cast<std::uintptr_t>(Get32(image, 0x0C)));
	Powered = image[0x10] != 0;
	Dirty = image[0x11] != 0;
}

// gamemd 0x55AA60 LocomotionClass::Save(IStream*, BOOL)
long OPENYR_SYSTEM_CALL LocomotionClass::Save(IStream * stream, int clearDirty)
{
	if (stream == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The object's address is its id: four bytes.
	unsigned char id[4];
	Put32(id, 0, IdOf(this));
	long result = stream->Write(id, 4, nullptr);
	if (static_cast<int>(result) >= 0) {
		// The original writes Size() bytes of the object's own memory; the
		// same bytes are built here (see Pack_Image). A class smaller than
		// the base's part (the base itself answers 0) has no image.
		int const size = Size(); // slot 9
		std::vector<unsigned char> image(static_cast<std::size_t>(size > 0 ? size : 0), 0);
		if (size >= 0x18) {
			Pack_Image(image.data());
		}
		result = stream->Write(image.data(), static_cast<unsigned long>(size), nullptr);
		if (static_cast<int>(result) >= 0 && clearDirty != 0) {
			Dirty = false; // +0x11
		}
	}
	return result;
}

// gamemd 0x55AAC0 LocomotionClass::Load(IStream*)
long LocomotionClass::Load_Image(IStream * stream)
{
	if (stream == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	unsigned char id[4] = {};
	long result = stream->Read(id, 4, nullptr);
	if (static_cast<int>(result) >= 0) {
		SwizzleManagerClass::Instance.Here_I_Am(static_cast<long>(Get32(id, 0)), this); // 0xB0C110
		// The original reads Size() bytes straight over the object, vtable
		// pointers included (the derived Load stores them again), and puts
		// the reference count back. Here the bytes are read into a block
		// and the fields taken from it; after a failed read the object
		// keeps its fields (a stream that fails after moving some of the
		// bytes would have changed that part in the original).
		int const size = Size(); // slot 9
		std::vector<unsigned char> image(static_cast<std::size_t>(size > 0 ? size : 0), 0);
		result = stream->Read(image.data(), static_cast<unsigned long>(size), nullptr);
		if (size >= 0x18 && static_cast<int>(result) >= 0) {
			Unpack_Image(image.data());
		}
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&LinkedTo)); // +0x0C
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Owner));    // +0x08
	}
	return result;
}

// gamemd 0x4B4D50 LocomotionClass::ReleaseHolder(IPersist **) (?)
void LocomotionClass::ReleaseHolder(COM::IPersist ** holder)
{
	if (*holder != nullptr) {
		(*holder)->Release(); // +0x08
	}
}

// gamemd 0x4B4D60 LocomotionClass::ReleaseHolder(IPersistStream **) (?)
void LocomotionClass::ReleaseHolder(COM::IPersistStream ** holder)
{
	if (*holder != nullptr) {
		(*holder)->Release(); // +0x08
	}
}

// gamemd 0x45AEA0 LocomotionClass::AssignPersist(IPersist **, ILocomotion * const *) (?)
long LocomotionClass::AssignPersist(COM::IPersist ** holder, ILocomotion * const * source)
{
	ILocomotion * const from = *source;
	if (from == nullptr) {
		COM::IPersist * const old = *holder;
		if (old != nullptr) {
			*holder = nullptr;
			old->Release();
		}
		return static_cast<long>(0x80004002u); // E_NOINTERFACE
	}
	void * got = nullptr;
	long const result = from->QueryInterface(IID_IPersist, &got); // 0x818858
	if (static_cast<int>(result) < 0) {
		if (*holder != nullptr) {
			(*holder)->Release();
		}
		*holder = nullptr;
		return result;
	}
	if (*holder != nullptr) {
		(*holder)->Release();
	}
	*holder = static_cast<COM::IPersist *>(got);
	return result;
}

long LocomotionClass::Save_With_Piggybackee(IStream * stream, int clearDirty, ILocomotion * piggybackee)
{
	long const result = LocomotionClass::Save(stream, clearDirty); // 0x55AA60
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// One byte: whether a locomotor is underneath.
	if (piggybackee == nullptr) {
		unsigned char const none = 0;
		stream->Write(&none, 1, nullptr); // the answer is dropped
		return result;
	}
	unsigned char const present = 1;
	stream->Write(&present, 1, nullptr);
	// An IPersistStream holder filled by asking the locomotor underneath
	// ({00000109-0000-0000-C000-000000000046}, the id at 0x820270). A
	// failure other than E_NOINTERFACE raises a COM error in the
	// original; here the holder just stays empty.
	COM::IPersistStream * persist = nullptr;
	void * got = nullptr;
	long const asked = piggybackee->QueryInterface(IID_IPersistStream, &got);
	if (static_cast<int>(asked) < 0) {
		ReleaseHolder(&persist); // 0x4B4D60
		persist = nullptr;
	} else {
		persist = static_cast<COM::IPersistStream *>(got);
	}
	long const saved = Platform_OleSaveToStream(persist, stream); // the import at 0x7E15F4
	if (persist != nullptr) {
		persist->Release();
	}
	return saved;
}

long LocomotionClass::Piggyback_CLSID_Of(ClassID * classId, ILocomotion * const * piggybackee)
{
	if (classId == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// An IPersist holder: of the locomotor underneath when there is one,
	// else of this object itself. A failed query other than E_NOINTERFACE
	// raises a COM error in the original; here the holder stays empty.
	COM::IPersist * persist = nullptr;
	if (*piggybackee != nullptr) {
		AssignPersist(&persist, piggybackee); // 0x45AEA0
	} else {
		void * got = nullptr;
		long const asked = QueryInterface(IID_IPersist, &got); // 0x818858
		ReleaseHolder(&persist); // 0x4B4D50, on the empty holder
		persist = static_cast<int>(asked) < 0 ? nullptr : static_cast<COM::IPersist *>(got);
	}
	if (persist == nullptr) {
		return static_cast<long>(0x80004005u); // E_FAIL
	}
	long const result = persist->GetClassID(classId); // +0x0C
	persist->Release();
	return result;
}

// gamemd 0x4B4D70 CDTimerClass::GetTimeLeft() const (the copy the locomotors use)
int LocomotionClass::Timer_Left(CDTimerClass const & timer)
{
	int left = timer.TimeLeft; // +0x08
	if (timer.StartTime != -1) { // +0x00
		int const passed = Unsorted::CurrentFrame - timer.StartTime; // 0xA8ED84
		if (passed < left) {
			return left - passed;
		}
		left = 0;
	}
	return left;
}
