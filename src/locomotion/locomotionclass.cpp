#include "locomotion/locomotionclass.h"

#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "graphics/matrix3dmath.h"
#include "map/mapclass.h"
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

// gamemd 0x55A950 LocomotionClass::AddRef()
unsigned long LocomotionClass::AddRef()
{
	// InterlockedIncrement in the original; the result is not returned
	// there (the function falls off with the increment's value in EAX).
	++LocomotorCount;
	return static_cast<unsigned long>(++RefCount);
}

// gamemd 0x55A970 LocomotionClass::Release()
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
