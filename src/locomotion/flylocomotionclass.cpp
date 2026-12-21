#include "locomotion/flylocomotionclass.h"

#include "aircraft/aircraftclass.h"
#include "aircraft/aircrafttrackerclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "core/basicstructures.h"
#include "display/displayclass.h"
#include "foot/footclass.h"
#include "game/game.h"
#include "game/initialvalues.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/alpha8.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "saveload/classids.h"
#include "team/teamclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/randomizer.h"
#include "runtime/structures.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

namespace {

// The zero coordinate at 0x8B3C78 and the zero cell at 0x8B3C58 (constant
// zeros of this file).
const CoordStruct ZeroCoord{InitialValues::g_8b3c78, InitialValues::g_8b3c7c, InitialValues::g_8b3c80};

TechnoClass * Techno(ObjectClass * object)
{
	return static_cast<TechnoClass *>(object);
}

// The drift Power_Off and Start_Drift begin: a turn of 20 to 30 a frame,
// negated when a second draw (0 to 99) is under 50 (the scenario's
// random numbers, 0xA8B230 +0x218).
int DriftTurn()
{
	Randomizer & random = ScenarioClass::Instance->Random;
	int turn = random.RandomRanged(20, 30); // 0x65C7E0
	if (random.RandomRanged(0, 99) < 50) {
		turn = -turn;
	}
	return turn;
}

} // namespace

// gamemd 0x4CC9A0 FlyLocomotionClass::FlyLocomotionClass()
FlyLocomotionClass::FlyLocomotionClass()
	: LocomotionClass() // 0x55A6C0
{
	AirportBound = false;        // +0x18
	MovingDestination = ZeroCoord; // +0x1C
	XYZ2 = ZeroCoord;            // +0x28
	TargetSpeed = 0.0;           // +0x40
	CurrentSpeed = 0.0;          // +0x48
	HasMoveOrder = false;        // +0x34
	FlightLevel = 0;             // +0x38
	IsTakingOff = false;         // +0x50
	IsLanding = false;           // +0x51
	WasLanding = false;          // +0x52
	unknown_bool_53 = false;     // +0x53
	unknown_54 = 0;              // +0x54
	unknown_58 = 0;              // +0x58
	IsElevating = false;         // +0x5C
	// +0x5D-0x5F are not written.
}

// (0x4CCA70 is the same body without the delete: both vtables, then the
// base's part, 0x55A6F0. Nothing calls it.)
// gamemd 0x4D03A0 FlyLocomotionClass::~FlyLocomotionClass()
// gamemd 0x4CCA70 FlyLocomotionClass::~FlyLocomotionClass() (?)
FlyLocomotionClass::~FlyLocomotionClass()
{
}

// gamemd 0x4CFC80 FlyLocomotionClass::GetClassID(CLSID *)
long OPENYR_SYSTEM_CALL FlyLocomotionClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 4A582746, 11D19839, A00009B7, D1AFDD24.
	*id = ClassIds::FlyLocomotion;
	return 0;
}

// gamemd 0x4CFCC0 FlyLocomotionClass::Load(IStream *)
long OPENYR_SYSTEM_CALL FlyLocomotionClass::Load(IStream * stream)
{
	// The executable stores the two vtables again after a load that
	// succeeded; nothing else.
	return Load_Image(stream); // 0x55AAC0
}

// gamemd 0x4CCA20 FlyLocomotionClass::Link_To_Object(void *)
int OPENYR_SYSTEM_CALL FlyLocomotionClass::Link_To_Object(void * object)
{
	int const result = LocomotionClass::Link_To_Object(object); // 0x55A710
	if (result == 0) {
		ObjectClass * const linked = static_cast<ObjectClass *>(object);
		if (linked != nullptr && linked->WhatAmI() == AbstractType::Aircraft // slot 11
			&& static_cast<AircraftClass *>(linked)->Type->AirportBound) { // +0x6C4, +0xE0D
			AirportBound = true;
			return result;
		}
		AirportBound = false;
	}
	return result;
}

// gamemd 0x4CCA90 FlyLocomotionClass::Is_Moving()
bool OPENYR_SYSTEM_CALL FlyLocomotionClass::Is_Moving()
{
	// PitchAngle over 0.0f (0x7E1748); a NaN is not.
	return HasMoveOrder || Techno(LinkedTo)->PitchAngle > 0.0f; // +0x2E8
}

// gamemd 0x4CCAC0 FlyLocomotionClass::Is_Moving_Now()
bool OPENYR_SYSTEM_CALL FlyLocomotionClass::Is_Moving_Now()
{
	// Compared with 0.0 (0x7E2800); unordered counts as equal.
	return !(CurrentSpeed == 0.0 || CurrentSpeed != CurrentSpeed);
}

// gamemd 0x4CCAE0 FlyLocomotionClass::Destination()
CoordStruct OPENYR_SYSTEM_CALL FlyLocomotionClass::Destination()
{
	if (Is_Moving()) { // slot 4
		return MovingDestination;
	}
	return ZeroCoord;
}

// gamemd 0x4CE5A0 FlyLocomotionClass::Drift() (?)
void FlyLocomotionClass::Drift()
{
	if (!unknown_bool_53 || LinkedTo->Health <= 0) { // +0x6C
		return;
	}
	if (!Is_Powered()) { // slot 24
		TechnoClass * const techno = Techno(LinkedTo);
		// The direction word plus the turn times 256 (the padding word of
		// the DirStruct is a stack word the executable never set; 0 here).
		unsigned const now = techno->PrimaryFacing.Current().Raw; // +0x388; 0x4C93D0
		DirStruct turned;
		turned.Raw = static_cast<unsigned short>(now + (static_cast<unsigned>(unknown_54) << 8));
		turned.Padding = 0;
		techno->PrimaryFacing.SetCurrent(turned); // 0x4C9300
		// The turn eases toward 0 by one a frame.
		int const turn = unknown_54;
		int step = turn < 0 ? -turn : turn;
		if (step >= 1) {
			step = 1;
		}
		unknown_54 = turn < 0 ? turn + step : turn - step;
		return;
	}
	unknown_bool_53 = false;
	CoordStruct const where = LinkedTo->Location; // +0x9C
	MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y})->ActivateVeins(); // 0x565730, 0x486920
}

// gamemd 0x4CF940 FlyLocomotionClass::Shadow_Point()
Point2D OPENYR_SYSTEM_CALL FlyLocomotionClass::Shadow_Point()
{
	return Point2D{0, 0};
}

// gamemd 0x4CF950 FlyLocomotionClass::Take_Off() (?)
void FlyLocomotionClass::Take_Off()
{
	TechnoClass * const techno = Techno(LinkedTo);
	if (techno->IsUnderEMP() || techno->IsParalyzed() || techno->IsBeingWarpedOut() || techno->IsWarpingIn()) { // slots 223, 224, 117, 118
		return;
	}
	IsLanding = false;
	IsTakingOff = true;
	CellStruct last;
	CellStruct const * const lastCell = techno->GetLastFlightMapCoords(&last); // slot 189
	if (lastCell->X == InitialValues::g_8b3c58 && lastCell->Y == InitialValues::g_8b3c5a) {
		AircraftTrackerClass::Instance.Add(techno); // 0x887888; 0x4134A0
	}
	FlightLevel = techno->GetTechnoType()->GetFlightLevel(); // slot 33; TechnoTypeClass slot 47
	if (techno->GetHeight() == 0) { // slot 114
		DirStruct wanted;
		techno->SecondaryFacing.GetDesired(&wanted); // +0x3A0; 0x4C9470
		techno->PrimaryFacing.SetCurrent(wanted);    // +0x388; 0x4C9300
	}
	CoordStruct const where = techno->Location;
	VocClass::PlayAt(techno->GetTechnoType()->AuxSound1, where, nullptr); // +0x52C; 0x7509E0
}

// gamemd 0x4CFA70 FlyLocomotionClass::Land() (?)
void FlyLocomotionClass::Land()
{
	TechnoClass * const techno = Techno(LinkedTo);
	// TryNextPlanningTokenNode through its thunk at 0x705D60.
	if (techno->GetCurrentMission() != Mission::Enter && techno->TryNextPlanningTokenNode()) { // slot 97; 0x6385C0
		return;
	}
	if (techno->WhatAmI() == AbstractType::Aircraft && static_cast<AircraftClass *>(techno)->Type->AirportBound) { // +0x6C4, +0xE0D
		BuildingClass * const building = static_cast<BuildingClass *>(techno->GetCell()->GetBuilding()); // slot 111; 0x47C520
		if (!techno->ContainsLink(building)) { // 0x65AD50
			techno->EnterIdleMode(false, true); // slot 289
			return;
		}
	}
	IsTakingOff = false;
	IsLanding = true;
	WasLanding = false;
	FlightLevel = 0;
}

// gamemd 0x4CFC10 FlyLocomotionClass::Do_Turn(DirStruct)
void OPENYR_SYSTEM_CALL FlyLocomotionClass::Do_Turn(DirStruct facing)
{
	Techno(LinkedTo)->SecondaryFacing.SetCurrent(facing); // +0x3A0; 0x4C9300
}

// gamemd 0x4CFC40 FlyLocomotionClass::Is_Clear_Of_Ground() const (?)
bool FlyLocomotionClass::Is_Clear_Of_Ground() const
{
	if (IsLanding) {
		return false;
	}
	if (IsTakingOff && LinkedTo->GetHeight() < FlightLevel / 2) { // slot 114
		return false;
	}
	return true;
}

// gamemd 0x4CFCF0 FlyLocomotionClass::In_Which_Layer()
Layer OPENYR_SYSTEM_CALL FlyLocomotionClass::In_Which_Layer()
{
	return LinkedTo->GetHeight() > 0 ? Layer::Top : Layer::Ground; // slot 114
}

// gamemd 0x4CFD20 FlyLocomotionClass::Power_Off()
bool OPENYR_SYSTEM_CALL FlyLocomotionClass::Power_Off()
{
	if (Is_Moving()) { // slot 4
		unknown_bool_53 = true;
		unknown_54 = DriftTurn();
		Stop_Moving(); // slot 18
		unknown_58 = 0;
	}
	return LocomotionClass::Power_Off(); // 0x55A910
}

// gamemd 0x4CFD90 FlyLocomotionClass::Is_Powered()
bool OPENYR_SYSTEM_CALL FlyLocomotionClass::Is_Powered()
{
	return LocomotionClass::Is_Powered(); // 0x55A930
}

// gamemd 0x4CFDA0 FlyLocomotionClass::Is_Ion_Sensitive()
bool OPENYR_SYSTEM_CALL FlyLocomotionClass::Is_Ion_Sensitive()
{
	return !LinkedTo->GetTechnoType()->HunterSeeker; // slot 33; +0xD27
}

// gamemd 0x4CFDD0 FlyLocomotionClass::Start_Drift() (?)
void FlyLocomotionClass::Start_Drift()
{
	unknown_bool_53 = true;
	unknown_54 = DriftTurn();
}

// gamemd 0x4CFE20 FlyLocomotionClass::Apparent_Speed()
int OPENYR_SYSTEM_CALL FlyLocomotionClass::Apparent_Speed()
{
	// LIBRARY Delta3 (Phobos 0.3): the speed modifiers too.
	return FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(Library::Points
			? Library::Delta3::Modified_Speed(static_cast<FootClass *>(LinkedTo), LinkedTo->GetTechnoType()->Speed)
			: LinkedTo->GetTechnoType()->Speed), CurrentSpeed)); // +0x678
}

// gamemd 0x4CFE50 FlyLocomotionClass::Get_Status()
int OPENYR_SYSTEM_CALL FlyLocomotionClass::Get_Status()
{
	if (IsLanding) {
		return 1;
	}
	if (IsTakingOff) {
		return 0;
	}
	return Is_Moving() ? 2 : 3; // slot 4
}

void FlyLocomotionClass::Pack_Image(unsigned char * image) const
{
	Pack_Base(image, 0x7E8AC0u, 0x7E89F4u);
	image[0x18] = AirportBound ? 1 : 0;
	PutCoord(image, 0x1C, MovingDestination);
	PutCoord(image, 0x28, XYZ2);
	image[0x34] = HasMoveOrder ? 1 : 0;
	Put32(image, 0x38, static_cast<unsigned>(FlightLevel));
	PutDouble(image, 0x40, TargetSpeed);
	PutDouble(image, 0x48, CurrentSpeed);
	image[0x50] = IsTakingOff ? 1 : 0;
	image[0x51] = IsLanding ? 1 : 0;
	image[0x52] = WasLanding ? 1 : 0;
	image[0x53] = unknown_bool_53 ? 1 : 0;
	Put32(image, 0x54, static_cast<unsigned>(unknown_54));
	Put32(image, 0x58, static_cast<unsigned>(unknown_58));
	image[0x5C] = IsElevating ? 1 : 0;
	image[0x5D] = unknown_bool_5D ? 1 : 0;
	image[0x5E] = unknown_bool_5E ? 1 : 0;
	image[0x5F] = unknown_bool_5F ? 1 : 0;
}

void FlyLocomotionClass::Unpack_Image(unsigned char const * image)
{
	LocomotionClass::Unpack_Image(image);
	AirportBound = image[0x18] != 0;
	MovingDestination = GetCoord(image, 0x1C);
	XYZ2 = GetCoord(image, 0x28);
	HasMoveOrder = image[0x34] != 0;
	FlightLevel = static_cast<int>(Get32(image, 0x38));
	TargetSpeed = GetDouble(image, 0x40);
	CurrentSpeed = GetDouble(image, 0x48);
	IsTakingOff = image[0x50] != 0;
	IsLanding = image[0x51] != 0;
	WasLanding = image[0x52] != 0;
	unknown_bool_53 = image[0x53] != 0;
	unknown_54 = static_cast<int>(Get32(image, 0x54));
	unknown_58 = static_cast<int>(Get32(image, 0x58));
	IsElevating = image[0x5C] != 0;
	unknown_bool_5D = image[0x5D] != 0;
	unknown_bool_5E = image[0x5E] != 0;
	unknown_bool_5F = image[0x5F] != 0;
}

#include "game/globals.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "platform/com.h"
#include "runtime/math.h"
#include "session/sessionclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

namespace {

// The turret's (SecondaryFacing's) direction as one of 32, the nearest:
// 0 north, 8 east and so on around.
int Turret32(TechnoClass const * techno)
{
	DirStruct const facing = techno->SecondaryFacing.Current(); // +0x3A0; 0x4C93D0
	return static_cast<int>((((static_cast<unsigned>(facing.Raw) >> 10) + 1) >> 1) & 0x1F);
}

// The turn about Z for one of those directions: none for east, -pi/16 (the
// double at 0x7E4408) per direction; formed on the x87 stack and stored as
// a float.
float TurnOf(int direction)
{
	return FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(direction - 8), -0.19634954084936207));
}

// A double stored as a float argument (fld qword, fstp dword).
float AsFloat(double value)
{
	return FPU::Chop_To_Float(value);
}

// atan2(fromY - toY, toX - fromX) (0x4CAE30) turned into a facing's 16
// bits: less pi / 2 (0x7E2820), times -65536 / (2 pi) (0x7E2818),
// truncated (0x7C5F00). The integer differences are exact in double.
unsigned short FacingRaw(int fromX, int fromY, int toX, int toY)
{
	double const angle = Math::atan2(static_cast<double>(fromY) - static_cast<double>(toY),
		static_cast<double>(toX) - static_cast<double>(fromX));
	double const quarterTurn = 0x1.921fb54442d18p+0;
	double const unitsPerRadian = -0x1.45f07af68ecefp+13;
	return static_cast<unsigned short>(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian)));
}

// Whether a double is other than 0.0 (0x7E2800) when compared on the x87
// stack: a NaN counts as equal.
bool NonZero(double value)
{
	return !(value == 0.0 || value != value);
}

// The IFlyControl id at 0x822410 (the same id as AircraftClass's at
// 0x7E9B40).
ClassID const IFlyControlId{0x820F501Cu, 0x4F39, 0x11D2, {0x9B, 0x70, 0x00, 0x10, 0x4B, 0x97, 0x2F, 0xE8}};

// The executable keeps the object's IFlyControl in a COM smart pointer
// (_com_ptr_t<IFlyControl>, YRpp IFlyControlPtr): one word, the interface
// (AircraftClass's at +0x6C0).
struct FlyControlPtr
{
	IFlyControl * Pointer = nullptr;
};

// gamemd 0x4D0430 _com_ptr_t<IFlyControl>::_Release() (?)
// Releases the interface held, if any (IUnknown slot 2); the word is left
// as it is.
void Release_Fly(FlyControlPtr & pointer)
{
	if (pointer.Pointer != nullptr) {
		pointer.Pointer->Release();
	}
}

// gamemd 0x4D0400 _com_ptr_t<IFlyControl>::operator==(int) (?)
// Whether none is held. Comparing with anything but 0 raises a COM error
// (0x7DC720 with E_POINTER) in the original; no caller does.
bool Is_Null_Fly(FlyControlPtr const & pointer, int null)
{
	(void)null;
	return pointer.Pointer == nullptr;
}

// gamemd 0x4D0490 _com_ptr_t<IFlyControl>::_QueryInterface(IUnknown *) (?)
// The IFlyControl of `object` (slot 0): none held and E_POINTER for no
// object; on a failure the old one is released and none held, the error
// answered; else the old one released and the new one held.
long Query_Fly(FlyControlPtr & pointer, AbstractClass * object)
{
	if (object == nullptr) {
		IFlyControl * const old = pointer.Pointer;
		if (old != nullptr) {
			pointer.Pointer = nullptr;
			old->Release();
		}
		return static_cast<long>(static_cast<int>(0x80004003u)); // E_POINTER
	}
	void * found = nullptr;
	long const result = object->QueryInterface(IFlyControlId, &found);
	if (static_cast<int>(result) < 0) {
		Release_Fly(pointer);
		pointer.Pointer = nullptr;
		return result;
	}
	Release_Fly(pointer);
	pointer.Pointer = static_cast<IFlyControl *>(found);
	return result;
}

} // namespace

// gamemd 0x4CF610 FlyLocomotionClass::Draw_Matrix(VoxelIndexKey *)
// (The angles and the comparisons are from the disassembly.)
Matrix3D OPENYR_SYSTEM_CALL FlyLocomotionClass::Draw_Matrix(VoxelIndexKey * key)
{
	TechnoClass * const techno = Techno(LinkedTo); // +0x0C
	Matrix3D matrix;
	Matrix3D_MakeIdentity(&matrix); // 0x5AE860
	if (key != nullptr) {
		key->Value = static_cast<int>(static_cast<unsigned>(key->Value) | (static_cast<unsigned>(Turret32(techno)) << 3));
	}
	Matrix3D_RotateZ(&matrix, TurnOf(Turret32(techno))); // 0x5AF1A0
	if (techno->GetHeight() <= 0) { // slot 114
		return matrix;
	}
	if (techno->IsCrashing) { // +0x425
		Matrix3D_RotateX(&matrix, techno->AngleRotatedSideways); // +0x328; 0x5AEF60
		// Faster than the type's PitchSpeed (ordered): the forward angle
		// plus PitchAngle, summed on the x87 stack.
		float pitch = techno->AngleRotatedForwards; // +0x32C
		if (CurrentSpeed > techno->GetTechnoType()->PitchSpeed) { // +0x48; +0x3A8
			pitch = AsFloat(FPU::Chop_Add(static_cast<double>(techno->AngleRotatedForwards),
				techno->GetTechnoType()->PitchAngle)); // +0x3B0
		}
		Matrix3D_RotateY(&matrix, pitch); // 0x5AF080
		if (key != nullptr) {
			key->Value = -1;
		}
		return matrix;
	}
	if (!(CurrentSpeed > techno->GetTechnoType()->PitchSpeed)) {
		return matrix;
	}
	if (NonZero(techno->GetTechnoType()->PitchAngle)) {
		if (key != nullptr) {
			key->Value |= 4;
		}
		Matrix3D_RotateY(&matrix, AsFloat(techno->GetTechnoType()->PitchAngle));
	}
	if (!NonZero(techno->GetTechnoType()->RollAngle)) { // +0x3A0
		return matrix;
	}
	if (techno->SecondaryFacing.IsRotatingCW()) { // 0x4C94B0
		if (key != nullptr) {
			key->Value |= 1;
		}
		Matrix3D_RotateX(&matrix, AsFloat(techno->GetTechnoType()->RollAngle));
	} else if (techno->SecondaryFacing.IsRotatingCCW()) { // 0x4C94F0
		if (key != nullptr) {
			key->Value |= 2;
		}
		// fchs before the store: the negated double, stored.
		Matrix3D_RotateX(&matrix, AsFloat(-techno->GetTechnoType()->RollAngle));
	}
	return matrix;
}

// gamemd 0x4CFB00 FlyLocomotionClass::Shadow_Matrix(VoxelIndexKey *)
Matrix3D OPENYR_SYSTEM_CALL FlyLocomotionClass::Shadow_Matrix(VoxelIndexKey * key)
{
	TechnoClass * const techno = Techno(LinkedTo);
	CoordStruct const where = techno->Location; // +0x9C
	CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y}); // 0x565730
	unsigned slope = cell->SlopeIndex; // +0x11C
	if (techno->GetTechnoType()->IsDropship) { // slot 33; +0xC95
		slope = 0;
	}
	Matrix3D matrix;
	CopyVoxelRampMatrix(&matrix, static_cast<int>(slope)); // 0x7559B0
	Matrix3D_RotateZ(&matrix, TurnOf(Turret32(techno)));
	if (key != nullptr && key->Value != -1) {
		key->Value = static_cast<int>(((static_cast<unsigned>(key->Value) << 6) + slope) << 5);
		key->Value |= Turret32(techno);
	}
	return matrix;
}

// gamemd 0x4CF830 FlyLocomotionClass::Draw_Point()
Point2D OPENYR_SYSTEM_CALL FlyLocomotionClass::Draw_Point()
{
	TechnoClass * const techno = Techno(LinkedTo);
	// The IFlyControl, queried inline. A failure other than E_NOINTERFACE
	// raises a COM error (0x7DC720) in the original; here the object then
	// has none.
	FlyControlPtr fly;
	if (techno != nullptr) {
		void * found = nullptr;
		long const result = techno->QueryInterface(IFlyControlId, &found); // slot 0
		Release_Fly(fly);
		fly.Pointer = static_cast<int>(result) < 0 ? nullptr : static_cast<IFlyControl *>(found);
	}
	int const altitude = fly.Pointer != nullptr ? fly.Pointer->Landing_Altitude() : 0; // IFlyControl slot 3
	int bob = 0;
	if (!techno->GetTechnoType()->IsDropship && !IsLanding && !IsTakingOff // +0xC95; +0x51, +0x50
		&& altitude < techno->GetHeight()) { // slot 114
		// pi/10 a frame, 20 frames a turn (0x7E26A0); Math::sin (0x4CACB0),
		// truncated.
		int const phase = Unsorted::CurrentFrame % 20; // 0xA8ED84
		bob = FPU::Ftol(Math::sin(FPU::Chop_Multiply(static_cast<double>(phase), 0.3141592653589793)));
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 FlyNoWobbles= (Phobos 0.5): over IsDropship=.
		int const wobbles = Library::Delta6::Fly_Wobbles(techno->GetTechnoType());
		if (wobbles == 0) {
			bob = 0;
		} else if (wobbles == 1 && techno->GetTechnoType()->IsDropship && !IsLanding && !IsTakingOff
			&& altitude < techno->GetHeight()) {
			int const phase = Unsorted::CurrentFrame % 20;
			bob = FPU::Ftol(Math::sin(FPU::Chop_Multiply(static_cast<double>(phase), 0.3141592653589793)));
		}
	}
	if (fly.Pointer != nullptr) {
		fly.Pointer->Release(); // IUnknown slot 2
	}
	return Point2D{0, bob};
}

// gamemd 0x4D0440 VectorClass<ObjectClass *>::VectorClass(int, ObjectClass * *)
template VectorClass<ObjectClass *>::VectorClass(int, ObjectClass **);

// gamemd 0x4CFE80 FlyLocomotionClass::Acquire_Hunter_Seeker_Target()
// (From the disassembly; the pseudocode loses the two lists.)
void OPENYR_SYSTEM_CALL FlyLocomotionClass::Acquire_Hunter_Seeker_Target()
{
	TechnoClass * const self = Techno(LinkedTo);
	if (self->Target != nullptr) { // +0x2B4
		return;
	}
	// Two lists (VectorClass's constructor 0x4D0440, then Count 0 and a
	// step of 10): the preferred targets and the others.
	DynamicVectorClass<ObjectClass *> others;
	DynamicVectorClass<ObjectClass *> preferred;
	HouseClass * const owner = self->Owner; // +0x21C
	// In a multiplayer game the computer hunts only its chosen enemy
	// house (when it has one).
	bool const enemyOnly = SessionClass::Instance.GameMode != 0 && owner->EnemyHouseIndex != -1 // 0xA8B238; +0x5600
		&& !owner->IsControlledByHuman(); // 0x50B730
	for (int index = TechnoClass::Array.Count - 1; index >= 0; --index) { // 0xA8EC78
		TechnoClass * const techno = TechnoClass::Array.Items[index];
		if (enemyOnly) {
			if (techno->Owner != HouseClass::ArrayItems[owner->EnemyHouseIndex]) { // 0xA8022C
				continue;
			}
		} else if (owner->IsAlliedWith(techno->Owner)) { // 0x4F9A50
			continue;
		}
		if (techno->Health <= 0 || techno->InLimbo || !techno->IsAlive) { // +0x6C, +0x81, +0x90
			continue;
		}
		if (techno->GetTechnoType()->Invisible || !techno->GetTechnoType()->LegalTarget) { // slot 33; +0xC9A, +0x231
			continue;
		}
		if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::HarvesterImmune)) != 0 // 0xA8B230
			&& techno->WhatAmI() == AbstractType::Unit // slot 11
			&& static_cast<UnitClass *>(techno)->Type->Harvester) { // +0x6C4; +0xE0E
			continue;
		}
		AbstractType const kind = techno->WhatAmI();
		bool const first = SessionClass::Instance.GameMode != 0 && owner->IsControlledByHuman()
			&& !techno->Owner->Type->MultiplayPassive // +0x34; +0x1A6
			&& (kind == AbstractType::Unit || kind == AbstractType::Building || kind == AbstractType::Infantry
				|| kind == AbstractType::Aircraft);
		// AddItem inlined; a list that cannot grow drops the object.
		(first ? preferred : others).AddItem(techno);
	}
	// One at random from the preferred, else from the others (the
	// scenario's generator, 0xA8B230 +0x218); none, no target.
	Randomizer & random = ScenarioClass::Instance->Random;
	if (preferred.Count > 0) {
		int const pick = random.RandomRanged(0, preferred.Count - 1); // 0x65C7E0
		self->SetTarget(preferred.Items[pick]); // slot 242
	} else if (others.Count > 0) {
		int const pick = random.RandomRanged(0, others.Count - 1);
		self->SetTarget(others.Items[pick]);
	}
}

namespace {

// The cell of a lepton position as the executable compares them: each
// coordinate divided by 256 toward zero, cut to 16 bits.
bool SameCell(CoordStruct const & a, CoordStruct const & b)
{
	return static_cast<short>(a.X / 256) == static_cast<short>(b.X / 256)
		&& static_cast<short>(a.Y / 256) == static_cast<short>(b.Y / 256);
}

bool IsZero(CoordStruct const & coords)
{
	return coords.X == ZeroCoord.X && coords.Y == ZeroCoord.Y && coords.Z == ZeroCoord.Z;
}

// The object's IFlyControl through the smart pointer, as the executable
// asks for it: nothing for no object. A failure other than E_NOINTERFACE
// raises a COM error (0x7DC720) in the original; here the object then has
// none.
void Ask_Fly(FlyControlPtr & fly, ObjectClass * object)
{
	if (object != nullptr) {
		Query_Fly(fly, object); // 0x4D0490
	}
}

} // namespace

// gamemd 0x4CCC80 FlyLocomotionClass::Move_To(CoordStruct)
// (From the disassembly; the pseudocode loses several blocks.)
void OPENYR_SYSTEM_CALL FlyLocomotionClass::Move_To(CoordStruct to)
{
	// Already landing on that cell: nothing.
	if (SameCell(to, MovingDestination) && IsLanding) { // +0x1C; +0x51
		return;
	}
	TechnoClass * const techno = Techno(LinkedTo); // +0x0C
	if (techno->IsUnderEMP() || techno->IsParalyzed() || techno->IsBeingWarpedOut() || techno->IsWarpingIn()) { // slots 223, 224, 117, 118
		return;
	}
	if (!Is_Powered()) { // slot 24
		return;
	}
	if (IsZero(to)) {
		// Told to stop: land where it is when above the landing altitude
		// or taking off (and not landing already); otherwise no
		// destination.
		FlyControlPtr fly;
		Ask_Fly(fly, techno);
		int const altitude = fly.Pointer != nullptr ? fly.Pointer->Landing_Altitude() : 0; // IFlyControl slot 3
		if ((techno->GetHeight() > altitude || IsTakingOff) && !IsLanding) { // slot 114; +0x50
			MovingDestination = techno->Location; // +0x9C
			Land(); // 0x4CFA70
		} else {
			MovingDestination = ZeroCoord;
		}
		IsElevating = false; // +0x5C
		if (fly.Pointer != nullptr) {
			fly.Pointer->Release(); // IUnknown slot 2
		}
		return;
	}
	MovingDestination = to;
	// Attacking with ammo: at the flight level over the ground there.
	if (techno->Target != nullptr && techno->Ammo != 0) { // +0x2B4, +0x2FC
		TechnoTypeClass * const type = techno->GetTechnoType(); // slot 33
		int const ground = MapClass::Instance.GetZPos(to); // 0x578080
		MovingDestination.Z = ground + type->GetFlightLevel(); // type slot 47
	}
	FlyControlPtr fly;
	Ask_Fly(fly, techno);
	int const altitude = fly.Pointer != nullptr ? fly.Pointer->Landing_Altitude() : 0;
	HasMoveOrder = true; // +0x34
	if (techno->Health > 0 && !IsTakingOff && (IsLanding || techno->GetHeight() <= altitude)) { // +0x6C
		Take_Off(); // 0x4CF950
	}
	// Climbing: the destination over 0x78 leptons above its ground, or an
	// attack with ammo, or a locked aircraft (IFlyControl slot 8); and any
	// aircraft that cannot land.
	bool elevating;
	if (MovingDestination.Z > MapClass::Instance.GetZPos(MovingDestination) + 0x78) {
		elevating = true;
	} else if (techno->Target != nullptr && techno->Ammo != 0) {
		elevating = true;
	} else {
		FlyControlPtr locked;
		Ask_Fly(locked, techno);
		// The executable tests the pointer for null twice (0x4D0400, then
		// a COM error for none, never raised).
		elevating = !Is_Null_Fly(locked, 0) && locked.Pointer->Is_Locked() != 0; // 0x4D0400; IFlyControl slot 8
		Release_Fly(locked); // 0x4D0430
	}
	IsElevating = elevating;
	if (techno->WhatAmI() == AbstractType::Aircraft && !static_cast<AircraftClass *>(techno)->Type->Landable) { // slot 11; +0x6C4; +0xE0A
		IsElevating = true;
	}
	if (fly.Pointer != nullptr) {
		fly.Pointer->Release();
	}
}

// gamemd 0x4CCB40 FlyLocomotionClass::Process()
bool OPENYR_SYSTEM_CALL FlyLocomotionClass::Process()
{
	TechnoClass * const techno = Techno(LinkedTo); // +0x0C
	// At full speed (TargetSpeed against 1.0 at 0x7E1718 on the x87 stack:
	// a NaN is not) with no flight level yet: the type's.
	if (!IsLanding && !IsTakingOff && TargetSpeed >= 1.0 && FlightLevel == 0) { // +0x51, +0x50, +0x40, +0x38
		FlightLevel = techno->GetTechnoType()->GetFlightLevel(); // slot 33; type slot 47
	}
	if (techno->Health > 0 && !IsLanding && !IsTakingOff) { // +0x6C
		if (techno->ReadyToNextMission()) { // slot 128
			techno->NextMission(); // slot 123
		}
	}
	Drift(); // 0x4CE5A0
	Update_Flight(); // 0x4CD600
	if (!Is_Powered()) { // slot 24
		return false;
	}
	if (!techno->IsAlive) { // +0x90
		return false;
	}
	if (techno->Health > 0 && !IsZero(MovingDestination) && !IsLanding && !IsTakingOff
		&& techno->GetHeight() > 0) { // slot 114
		Fly_Toward(1, MovingDestination); // 0x4CEFB0
	}
	if (techno->Health > 0) {
		Process_Landing_Takeoff(); // 0x4CD2A0
	}
	Check_Off_Map(); // 0x4CD510
	return Is_Moving(); // slot 4
}

// gamemd 0x4CD2A0 FlyLocomotionClass::Process_Landing_Takeoff() (?)
// (From the disassembly; the pseudocode loses the arguments.)
bool FlyLocomotionClass::Process_Landing_Takeoff()
{
	TechnoClass * const techno = Techno(LinkedTo); // +0x0C
	if (techno != nullptr && techno->WhatAmI() == AbstractType::Aircraft // slot 11
		&& !static_cast<AircraftClass *>(techno)->Type->Landable) { // +0x6C4; +0xE0A
		IsElevating = true; // +0x5C
		IsLanding = false;
		IsTakingOff = false;
		FlightLevel = techno->GetTechnoType()->GetFlightLevel(); // slot 33; type slot 47
		return false;
	}
	if (techno->Health <= 0 || (!IsLanding && !IsTakingOff)) { // +0x6C; +0x51, +0x50
		return false;
	}
	Layer const before = techno->InWhichLayer(); // slot 30
	techno->Mark(MarkType::Up); // slot 73
	DisplayClass::Instance.Remove(techno); // 0x87F7E8; 0x4A9770
	if (IsLanding) {
		Landing_Step(); // 0x4CE840
	}
	if (IsTakingOff) {
		Takeoff_Step(); // 0x4CE680
	}
	if (before != techno->InWhichLayer()) {
		bool retook = false;
		if (techno->InWhichLayer() == Layer::Ground && !IsTakingOff) {
			CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{techno->Location.X, techno->Location.Y}); // 0x565730
			if (!static_cast<FootClass *>(techno)->IsLandZoneClear(cell)) { // slot 340
				// No room to land: up again.
				IsTakingOff = true;
				techno->OnBridge = false; // +0x8C
				techno->Mark(MarkType::Up);
				techno->SetHeight(techno->GetHeight() + 10); // slots 114, 115
				techno->Mark(MarkType::Down);
				retook = true;
			}
		}
		if (!retook) {
			if (techno->InWhichLayer() == Layer::Ground) {
				techno->SetDestination(nullptr, true); // slot 288
				techno->SendToFirstLink(RadioCommand::RequestTether); // slot 157
				techno->vt_entry_48C(false, false, false, nullptr); // slot 291
				techno->UpdateSight(false, false, false, nullptr, 0); // slot 290
				CoordStruct const where = techno->Location; // +0x9C
				int const range = techno->LastSightRange; // +0x260
				MapClass::Instance.RevealArea3(&where, range - 3, range + 3, false); // 0x567DA0
			} else {
				techno->SendToFirstLink(RadioCommand::RequestUntether);
				if (techno->HasAnyLink() && static_cast<FootClass *>(techno)->Destination != nullptr // 0x65AE30; +0x5A4
					&& static_cast<FootClass *>(techno)->Destination != techno->GetNthLink(0)) { // 0x65AD30
					techno->SendToFirstLink(RadioCommand::NotifyUnlink);
				}
			}
		}
	}
	DisplayClass::Instance.Submit(techno); // 0x4A9720
	techno->Mark(MarkType::Down);
	return false;
}

// gamemd 0x4CE680 FlyLocomotionClass::Takeoff_Step() (?)
// (From the disassembly.)
bool FlyLocomotionClass::Takeoff_Step()
{
	TechnoClass * const techno = Techno(LinkedTo);
	int height = techno->GetHeight(); // slot 114
	if (!techno->OnBridge) { // +0x8C
		CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{techno->Location.X, techno->Location.Y}); // 0x565730
		if ((cell->Flags & 0x100u) != 0 && height >= InitialValues::g_8b3cac) { // +0x140; 0x8B3CAC
			height -= InitialValues::g_8b3cac;
		}
	}
	FlyControlPtr fly;
	Ask_Fly(fly, techno);
	int const altitude = fly.Pointer != nullptr ? fly.Pointer->Landing_Altitude() : 0; // IFlyControl slot 3
	height -= altitude;
	int const span = FlightLevel - altitude; // +0x38
	IsTakingOff = false; // +0x50
	IsLanding = false;   // +0x51
	if (height > span - span / 3) {
		DirStruct desired;
		techno->SecondaryFacing.SetDesired(*techno->PrimaryFacing.GetDesired(&desired)); // +0x3A0, +0x388; 0x4C9220, 0x4C9470
	} else if (height > span / 2) {
		CoordStruct here;
		techno->GetCoords(&here); // slot 18
		DirStruct toward{};
		toward.Raw = FacingRaw(here.X, here.Y, MovingDestination.X, MovingDestination.Y); // +0x1C
		techno->PrimaryFacing.SetDesired(toward);
		TargetSpeed = 1.0; // +0x40
	}
	if (fly.Pointer != nullptr) {
		fly.Pointer->Release(); // IUnknown slot 2
	}
	return true;
}

namespace {

// The cell of a lepton position as the executable forms it: each
// coordinate divided by 256 toward zero, cut to 16 bits.
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

// The landing count (CellClass +0x122) of the eight cells around `centre`
// (the offsets at 0x89F688) changed by `by`, wrapping as a byte.
void CountAround(CellStruct const & centre, int by)
{
	for (int direction = 0; direction < 8; ++direction) {
		CellStruct const & step = Unsorted::AdjacentCell[direction & 7]; // 0x89F688
		CellStruct const cell{static_cast<short>(centre.X + step.X), static_cast<short>(centre.Y + step.Y)};
		CellClass * const around = MapClass::Instance.GetCellAt(cell); // 0x5657A0
		around->BlockedNeighbours = static_cast<unsigned char>(around->BlockedNeighbours + by); // +0x122
	}
}

} // namespace

// gamemd 0x4CE840 FlyLocomotionClass::Landing_Step() (?)
// (From the disassembly; the pseudocode loses the C4 block.)
bool FlyLocomotionClass::Landing_Step()
{
	if (!IsLanding) { // +0x51
		return true;
	}
	TechnoClass * const techno = Techno(LinkedTo); // +0x0C
	bool landed = false;
	// The height counts from a bridge under it.
	int height = techno->GetHeight(); // slot 114
	CellClass const * const under = MapClass::Instance.GetTargetCell(Point2D{techno->Location.X, techno->Location.Y}); // 0x565730
	if ((under->Flags & 0x100u) != 0 && height >= InitialValues::g_8b3cac) { // +0x140; 0x8B3CAC
		height -= InitialValues::g_8b3cac;
	}
	// No speed wanted; a dropship on the ground levels its pitch by 0.02
	// (0x7E89E8) a frame, not under 0.
	if (techno->GetTechnoType()->IsDropship && height == 0 && techno->PitchAngle > 0.0f) { // slot 33; +0xC95; +0x2E8
		double pitch = FPU::Chop_Subtract(static_cast<double>(techno->PitchAngle), 0.02);
		if (pitch < 0.0) {
			pitch = 0.0;
		}
		techno->PitchAngle = FPU::Chop_To_Float(pitch);
	}
	TargetSpeed = 0.0; // +0x40
	FlyControlPtr fly;
	Ask_Fly(fly, techno);
	int const altitude = fly.Pointer != nullptr ? fly.Pointer->Landing_Altitude() : 0; // IFlyControl slot 3
	// No room where it is to land: up again, toward a free cell near it
	// (afloat-or-air speed 1, MovementZone 9); none at all, and it is
	// destroyed by all of its health as C4 damage (the Health field
	// itself passed as the damage; kept), the destination dropped.
	CellClass * const destination = MapClass::Instance.GetTargetCell(Point2D{MovingDestination.X, MovingDestination.Y}); // +0x1C
	bool blocked;
	if (AirportBound) { // +0x18
		blocked = !techno->ContainsLink(static_cast<BuildingClass *>(destination->GetBuilding())); // 0x47C520; 0x65AD50
	} else {
		blocked = techno->IsCellOccupied(destination, static_cast<FacingType>(-1), -1, nullptr, true) != 0; // slot 107
	}
	if (blocked) {
		Take_Off(); // 0x4CF950
		CellStruct const where = CellOf(techno->Location);
		CellStruct const closeTo{0, 0};
		CellStruct found;
		MapClass::Instance.NearByLocation(found, where, 1, -1, static_cast<MovementZone>(9), false, 1, 1, false, false,
			false, true, closeTo, false, false); // 0x56DC20
		if (found.X == InitialValues::g_8b3c58 && found.Y == InitialValues::g_8b3c5a) { // 0x8B3C58
			techno->ReceiveDamage(&techno->Health, 0, RulesClass::Instance->C4Warhead, nullptr, true, true, nullptr); // slot 91; +0x6C; +0xFA8
			MovingDestination = ZeroCoord;
			Release_Fly(fly);
			return false;
		}
		CoordStruct to{found.X * 256 + 0x80, found.Y * 256 + 0x80, 0};
		to.Z = MapClass::Instance.GetZPos(to); // 0x578080
		if ((MapClass::Instance.GetCellAt(found)->Flags & 0x100u) != 0) { // 0x5657A0
			to.Z += InitialValues::g_8b3cac;
		}
		Move_To(to); // slot 17
	}
	if (!WasLanding && height < 300) { // +0x52
		// Low enough: the landing dust once (DROPLAND for a dropship,
		// CARYLAND for a Carryall aircraft) on the ground under it, and
		// the type's AuxSound2 while alive.
		CoordStruct ground = techno->Location;
		ground.Z = MapClass::Instance.GetZPos(ground);
		WasLanding = true;
		char const * dust = nullptr;
		if (techno->GetTechnoType()->IsDropship) {
			dust = "DROPLAND"; // 0x82242C
		} else if (techno->WhatAmI() == AbstractType::Aircraft
			&& static_cast<AircraftClass *>(techno)->Type->Carryall) { // slot 11; +0x6C4; +0xDFC
			dust = "CARYLAND"; // 0x822420
		}
		if (dust != nullptr) {
			// The executable allocates the animation before it looks the
			// type up, and indexes the array with the answer unchecked: a
			// missing type reads the word before the array (memory-unsafe);
			// no animation here then.
			int const index = AnimTypeClass::FindIndex(dust); // 0x427CB0
			if (index >= 0) {
				GameNew<AnimClass>(AnimTypeClass::ArrayItems[index], ground, 0, 1, 0x600u, 0, false); // 0x8B4154; 0x421EA0
			}
		}
		if (techno->Health > 0) { // +0x6C
			VocClass::PlayAt(techno->GetTechnoType()->AuxSound2, ground, nullptr); // +0x530; 0x7509E0
		}
	}
	if (height <= altitude && !(techno->PitchAngle > 0.0f)) {
		// Down (and level): onto a bridge when its ground is the bridge's,
		// at the landing altitude, neither landing nor taking off, off the
		// tracker, no speed. The landing count of the eight cells around
		// moves from the cell it last stood on to this one.
		CoordStruct const here = techno->Location;
		CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{here.X, here.Y});
		if ((cell->Flags & 0x100u) != 0 && here.Z >= MapClass::Instance.GetZPos(here) + InitialValues::g_8b3cac) {
			techno->OnBridge = true; // +0x8C
		}
		techno->SetHeight(altitude); // slot 115
		IsLanding = false;
		IsTakingOff = false; // +0x50
		landed = true;
		AircraftTrackerClass::Instance.Remove(techno); // 0x887888; 0x4135D0
		FootClass * const foot = static_cast<FootClass *>(techno);
		foot->SetSpeedPercentage(0.0); // slot 337
		CurrentSpeed = 0.0; // +0x48
		TargetSpeed = 0.0;
		if (foot->LastMapCoords.X != 0 || foot->LastMapCoords.Y != 0) { // +0x55C
			CountAround(foot->LastMapCoords, -1);
		}
		foot->GetMapCoords(&foot->LastMapCoords); // slot 110
		CountAround(foot->LastMapCoords, 1);
		// On the destination's cell, or on its own dock's: the move is
		// over (no destination, slot 288).
		CoordStruct centre;
		techno->GetCoords(&centre); // slot 18
		bool over = SameCell(centre, MovingDestination);
		if (!over) {
			BuildingClass * const dock = static_cast<BuildingClass *>(MapClass::Instance.GetCellAt(CellOf(MovingDestination))->GetBuilding()); // 0x47C520
			over = dock == techno->GetNthLink(0); // 0x65AD30
		}
		if (over) {
			HasMoveOrder = false; // +0x34
			Move_To(ZeroCoord);
			techno->SetDestination(nullptr, true); // slot 288
		}
	}
	Release_Fly(fly);
	return landed;
}

namespace {

// Slot 311 (+0x4DC, YRpp FootClass::IsLeavingMap) of the linked object:
// AircraftClass's body (0x41B890) for an aircraft, FootClass's (0x4DC790,
// which UnitClass and InfantryClass keep) otherwise.
bool IsLeavingMap(TechnoClass * techno)
{
	return static_cast<FootClass *>(techno)->IsLeavingMap(); // slot 311
}

// One step of `step` leptons from (x, y) along a facing's 16 bits: the
// angle ((short)raw - 0x3FFF) * -2pi/65536 (0x7E2810), y less sin times
// the step and x plus cos times the step, each truncated (0x7C5F00); the
// x87 chops every product and sum to double.
CoordStruct StepAlong(int x, int y, int z, unsigned short raw, double step)
{
	double const angle = FPU::Chop_Multiply(static_cast<double>(static_cast<short>(raw) - 0x3FFF), -0x1.9222d989f5e57p-14);
	int const newY = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(y), FPU::Chop_Multiply(Math::sin(angle), step))); // 0x4CACB0
	int const newX = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), step), static_cast<double>(x))); // 0x4CAD00
	return CoordStruct{newX, newY, z};
}

} // namespace

// gamemd 0x4CD600 FlyLocomotionClass::Update_Flight() (?)
// (From the disassembly; the pseudocode loses the x87 work.)
void FlyLocomotionClass::Update_Flight()
{
	TechnoClass * const techno = Techno(LinkedTo); // +0x0C
	FootClass * const foot = static_cast<FootClass *>(techno);
	// A new cell while moving: the aircraft tracker told.
	CellStruct cell;
	techno->GetMapCoords(&cell); // slot 110
	if ((cell.X != foot->LastFlightMapCoords.X || cell.Y != foot->LastFlightMapCoords.Y) && Is_Moving_Now()) { // +0x560; slot 32
		AircraftTrackerClass::Instance.Update(techno, foot->LastFlightMapCoords, cell); // 0x887888; 0x4138C0
	}
	if (techno->GetCurrentMission() == Mission::Enter && IsElevating) { // slot 97; +0x5C
		IsElevating = false;
	}
	if (!(Is_Powered() && techno->Health != 0) && techno->GetHeight() != 0) { // slot 24; +0x6C; slot 114
		// Without power, or dead, in the air: falling, 1 lepton a frame
		// faster when dead and 3 when not (+0x58 adds up).
		unknown_58 += techno->Health == 0 ? 1 : 3;
		CoordStruct const before = techno->Location; // +0x9C
		CoordStruct lowered = before;
		lowered.Z -= unknown_58;
		// Both answers are dropped.
		MapClass::Instance.GetZPos(lowered); // 0x578080
		MapClass::Instance.GetTargetCell(Point2D{lowered.X, lowered.Y}); // 0x565730
		CellStruct const under = CellOf(lowered);
		bool const legal = MapClass::Instance.CoordinatesLegal(under); // 0x568300
		if (legal) {
			DisplayClass::Instance.Remove(techno); // 0x4A9770
			techno->Mark(MarkType::Up); // slot 73
			techno->SetLocation(lowered); // slot 109
			techno->Mark(MarkType::Down);
			DisplayClass::Instance.Submit(techno); // 0x4A9720
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta6 (Phobos 0.5's fix): dead over a cell that is
			// not legal (off the map), where it is never lowered and so
			// never comes down: gone now, off the tracker (no death weapon
			// or impact sound off the map, modelled); gamemd leaves it in
			// the air for good, still its house's (factories, limits).
			if (!legal && techno->Health == 0 && Library::Delta6::In_Series()) {
				AircraftTrackerClass::Instance.Remove(techno); // 0x4135D0
				techno->UnInit(); // slot 62
				return;
			}
		}
		if (techno->GetHeight() <= 0) {
			// Down: off the tracker, on the ground.
			AircraftTrackerClass::Instance.Remove(techno); // 0x4135D0
			techno->SetHeight(0); // slot 115
			int const health = techno->Health;
			if (health == 0) {
				// Dead: its death weapon, the impact sound for the land
				// under it (the type's, else the rules'), and gone.
				techno->FireDeathWeapon(0); // 0x70D690
				TechnoTypeClass const * const type = techno->GetTechnoType(); // slot 33
				int sound;
				if (MapClass::Instance.GetCellAt(under)->Land == LandType::Water) { // 0x5657A0; +0xEC
					sound = type->ImpactWaterSound; // +0x53C
					if (sound == -1) {
						sound = RulesClass::Instance->ImpactWaterSound; // 0x8871E0 +0x200
					}
				} else {
					sound = type->ImpactLandSound; // +0x540
					if (sound == -1) {
						sound = RulesClass::Instance->ImpactLandSound; // +0x204
					}
				}
				if (sound != -1) {
					CoordStruct const where = techno->Location;
					VocClass::PlayAt(sound, where, nullptr); // 0x7509E0
				}
				techno->UnInit(); // slot 62
				return;
			}
			// Alive: all of its health as C4 damage. The executable passes
			// the Health field itself as the damage (`damage` and the
			// health are one int during the call); kept.
			WarheadTypeClass * const c4 = RulesClass::Instance->C4Warhead; // +0xFA8
			techno->ReceiveDamage(&techno->Health, 0, c4, nullptr, true, true, nullptr); // slot 91
			// The explosion where it fell: the animation for the damage
			// over the land there (chosen from where it was before the
			// fall), the flash and the blast; the executable allocates the
			// animation before it chooses one.
			LandType const land = MapClass::Instance.GetCellAt(under)->Land;
			GameNew<AnimClass>(MapClass::SelectDamageAnimation(health, c4, land, before), lowered, 0, 1, 0x2600u,
				Game::GetExplosionZAdjust(lowered), false); // 0x48A4F0; 0x48ACE0; 0x421EA0
			MapClass::FlashbangWarheadAt(health, c4, lowered, false, 0u); // 0x48A620
			MapClass::DamageArea(lowered, health, nullptr, c4, true, nullptr); // 0x489280
			return;
		}
	} else if (techno->Health > 0 && foot->Destination != nullptr && techno->GetCurrentMission() == Mission::Guard // +0x5A4
		&& techno->QueuedMission == Mission::None && !AirportBound) { // +0xB4; +0x18
		// Guarding with somewhere to go: a move queued.
		techno->QueueMission(Mission::Move, false); // slot 122
	}
	if (!Is_Moving()) { // slot 4
		return;
	}

	TechnoTypeClass const * const type = techno->GetTechnoType(); // slot 33
	bool const dropship = type->IsDropship; // +0xC95
	techno->Mark(MarkType::Up);
	// Forward at the apparent speed along the body's facing.
	CoordStruct coords = techno->Location;
	DirStruct const facing = techno->PrimaryFacing.Current(); // +0x388; 0x4C93D0
	int const speed = Apparent_Speed(); // slot 33
	if (speed > 0) {
		coords = StepAlong(coords.X, coords.Y, coords.Z, facing.Raw, static_cast<double>(speed)); // 0x41C230
		MapClass::Instance.CoordinatesLegal(CellOf(coords)); // 0x42D470, 0x568300; the answer is dropped
	}
	bool place = MapClass::Instance.CoordinatesLegal(CellOf(coords));
	if (!place) {
		// Off the map: kept going when not leaving it (slot 311), or for a
		// FlyBy aircraft. Otherwise nudged half a cell back toward the
		// middle (the visible column against half of MapCoordBounds'
		// Right, +0x12C), or else to a random spot within 0x40 leptons.
		if (!IsLeavingMap(techno)) {
			place = true;
		} else if (techno->WhatAmI() == AbstractType::Aircraft && static_cast<AircraftClass *>(techno)->Type->FlyBy) { // slot 11; +0x6C4; +0xE0B
			place = true;
		} else {
			CellStruct const here = CellOf(coords);
			CellStruct visible;
			MapClass::Instance.GetVisibleCoordsFromCell(&visible, &here); // 0x565660
			if (visible.X < MapClass::Instance.MapCoordBounds.Right / 2) { // 0x87F914
				coords.X += 0x80;
			} else {
				coords.X -= 0x80;
			}
			if (MapClass::Instance.CoordinatesLegal(CellOf(coords))) {
				place = true;
			} else {
				CoordStruct near;
				coords = *MapClass::GetRandomCoordsNear(near, coords, 0x40, false); // 0x49F420
				place = MapClass::Instance.CoordinatesLegal(CellOf(coords));
			}
		}
	}
	if (place) {
		techno->SetLocation(coords); // slot 109
	}

	// The height counts from a bridge under it.
	int bridge = 0;
	int height = techno->GetHeight(); // slot 114
	if (!techno->OnBridge && height >= InitialValues::g_8b3cac) { // +0x8C; 0x8B3CAC
		CellClass const * const under = MapClass::Instance.GetTargetCell(Point2D{techno->Location.X, techno->Location.Y}); // 0x565730
		if ((under->Flags & 0x100u) != 0) { // +0x140
			height -= InitialValues::g_8b3cac;
			bridge = InitialValues::g_8b3cac;
		}
	}
	// How far the destination is (0x4CAC40, truncated).
	double const dx = static_cast<double>(MovingDestination.X - techno->Location.X); // +0x1C
	double const dy = static_cast<double>(MovingDestination.Y - techno->Location.Y);
	int const distance = FPU::Ftol(Math::sqrt(FPU::Chop_Add(FPU::Chop_Multiply(dx, dx), FPU::Chop_Multiply(dy, dy))));

	if constexpr (Library::Points) {
		// LIBRARY Alpha8 IsNormalPlane= DescendProximity= (1.10): a
		// plane that may come down where it flies glides in.
		if (Library::Alpha8::Is_Normal_Plane(type)) {
			bool const gliding = !IsLanding && !IsTakingOff && Can_Descend();
			FlightLevel = Library::Alpha8::Plane_Flight_Level(type, FlightLevel, distance, gliding);
		}
		// LIBRARY Gamma6 HunterSeeker.DescendProximity= (Ares 0.7): a
		// hunter dives at its target.
		FlightLevel = Library::Gamma6::Hunter_Flight_Level(type, FlightLevel, distance, !IsLanding && !IsTakingOff);
	}
	if (height < FlightLevel && techno->Health > 0) { // +0x38
		// Climbing: 16 leptons a frame for a dropship; 20 for others, 10
		// when loaded (IFlyControl slot 5).
		bool loaded = false;
		FlyControlPtr fly;
		Ask_Fly(fly, techno);
		if (fly.Pointer != nullptr) {
			loaded = fly.Pointer->Is_Loaded() != 0;
		}
		int climb = FlightLevel - height;
		int const most = dropship ? 16 : (loaded ? 10 : 20);
		if (climb > most) {
			climb = most;
		}
		if constexpr (Library::Points) {
			// LIBRARY Alpha8 AscentSpeed= (1.10).
			climb = Library::Alpha8::Plane_Climb(type, FlightLevel - height, climb);
			// LIBRARY Gamma6 HunterSeeker.EmergeSpeed= and .AscentSpeed=
			// (Ares 0.7).
			climb = Library::Gamma6::Hunter_Climb(type, FlightLevel - height, climb, IsTakingOff);
		}
		techno->SetHeight(height + climb + bridge); // slot 115
		techno->OnBridge = false;
		Release_Fly(fly); // 0x4D0430
	}
	if (height > FlightLevel || techno->Health == 0) {
		// Coming down (the height before any climb).
		int drop = height - FlightLevel;
		if (dropship) {
			if (IsLanding) { // +0x51
				int const most = drop / 20 + 10;
				if (drop > (most < 0x30 ? most : 0x30)) {
					drop = most < 0x30 ? most : 0x30;
				}
			} else {
				// Not landing: by the whole height (not the difference)
				// up to 16 at the type's flight level (type slot 47), up
				// to 6 at any other; kept.
				int const most = FlightLevel == techno->GetTechnoType()->GetFlightLevel() ? 16 : 6;
				drop = height > most ? most : height;
			}
		} else {
			if (drop / 20 < drop) {
				drop = drop / 20;
			}
			if (drop >= 50) {
				drop = 50;
			} else if (drop <= 20) {
				drop = 20;
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma6 HunterSeeker.DescentSpeed= (Ares 0.7).
			drop = Library::Gamma6::Hunter_Descent(type, height - FlightLevel, drop);
		}
		int lowered = height - drop;
		if (techno->Health == 0 && lowered <= 1) {
			lowered = 1;
		} else {
			if (lowered < 0) {
				lowered = 0;
			}
			if (lowered == 0 && bridge > 0) {
				// Down on the bridge.
				techno->OnBridge = true;
				bridge = 0;
			}
		}
		techno->SetHeight(lowered + bridge);
		if (techno->Health > 0 && !IsZero(MovingDestination)) {
			// Drawn 5 leptons (0x7E3568) toward the centre of the
			// destination's cell, unless entering a building with a
			// helipad.
			bool helipad = false;
			if (techno->GetCurrentMission() == Mission::Enter && foot->Destination != nullptr // slot 97; +0x5A4
				&& foot->Destination->WhatAmI() == AbstractType::Building) { // slot 11
				helipad = static_cast<BuildingClass *>(foot->Destination)->Type->Helipad; // +0x520; +0x16CB
			}
			if (!helipad) {
				CellStruct const target = CellOf(MovingDestination);
				int const centreX = target.X * 256 + 0x80;
				int const centreY = target.Y * 256 + 0x80;
				CoordStruct const here = techno->Location;
				unsigned short const raw = FacingRaw(here.X, here.Y, centreX, centreY); // 0x4CAE30
				techno->SetLocation(StepAlong(here.X, here.Y, here.Z, raw, 5.0));
			}
		}
	}

	if (techno->Health > 0 && !IsLanding && (!IsTakingOff || techno->GetHeight() >= FlightLevel / 2) // +0x50
		&& !IsZero(MovingDestination)) {
		// The speed wanted: full while it may not come down (0x4D0180); a
		// HunterSeeker full with a target when not taking off, else none;
		// otherwise the share of SlowdownDistance (+0x2F8) left, at most
		// 1.0. Under 0.1: 0.1 more than 0x55 leptons away, else none and
		// the speed halved. The speed never above the distance, and 0.05
		// when both are none short of the destination. (The executable
		// holds the IFlyControl over this and does not use it.)
		FlyControlPtr fly;
		Ask_Fly(fly, techno);
		if (!Can_Descend()) {
			TargetSpeed = 1.0; // +0x40
		} else if (techno->GetTechnoType()->HunterSeeker) { // +0xD27
			TargetSpeed = !IsTakingOff && techno->Target != nullptr ? 1.0 : 0.0; // +0x2B4
		} else {
			double share = FPU::Chop_Divide(static_cast<double>(distance), static_cast<double>(type->SlowdownDistance));
			if (!(share <= 1.0)) { // 0x7E1718; a NaN counts as over
				share = 1.0;
			}
			TargetSpeed = share;
			if (!(share >= 0.1)) { // 0x7E3860
				if (distance > 0x55) {
					TargetSpeed = 0.1;
				} else {
					TargetSpeed = 0.0;
					CurrentSpeed = FPU::Chop_Multiply(CurrentSpeed, 0.5); // +0x48; 0x7E1738
				}
			}
			if (!(static_cast<double>(distance) >= CurrentSpeed)) {
				CurrentSpeed = static_cast<double>(distance);
			}
			if (!NonZero(TargetSpeed) && !NonZero(CurrentSpeed) && distance > 0) {
				CurrentSpeed = 0x1.999999999999ap-5; // 0.05
			}
		}
		Release_Fly(fly);
	}

	if (dropship && techno->Health > 0 && CurrentSpeed > 0.0 && !IsTakingOff && distance < type->SlowdownDistance) {
		// A dropship pitches up over the last 40% of SlowdownDistance:
		// 1 - (distance - 0.6 x slowdown) / (0.4 x slowdown) of the type's
		// PitchAngle (+0x3B0), at most all of it, into the object's
		// (+0x2E8, a float).
		double const slowdown = static_cast<double>(type->SlowdownDistance);
		double const share = FPU::Chop_Subtract(1.0, FPU::Chop_Divide(
			FPU::Chop_Subtract(static_cast<double>(distance), FPU::Chop_Multiply(slowdown, 0.6)), // 0x7E3558
			FPU::Chop_Multiply(slowdown, 0.4))); // 0x7E3550
		double const most = techno->GetTechnoType()->PitchAngle;
		double const pitch = FPU::Chop_Multiply(share, techno->GetTechnoType()->PitchAngle);
		if (pitch > most) {
			techno->PitchAngle = FPU::Chop_To_Float(techno->GetTechnoType()->PitchAngle);
		} else {
			techno->PitchAngle = FPU::Chop_To_Float(FPU::Chop_Multiply(share, techno->GetTechnoType()->PitchAngle));
		}
	}

	if (!IsElevating && techno->Health > 0 && !IsLanding && !IsTakingOff) {
		// Over the destination's cell with no speed wanted and nothing to
		// shoot: down.
		CellStruct const target = CellOf(MovingDestination);
		CellStruct now;
		techno->GetMapCoords(&now); // slot 110
		if (now.X == target.X && now.Y == target.Y && !NonZero(TargetSpeed)
			&& (techno->Target == nullptr || techno->Ammo == 0)) { // +0x2FC
			Land(); // 0x4CFA70
		}
	}

	if (techno->Health > 0) {
		// The speed eased toward the speed wanted by 0.1 (0x7E3860) a
		// frame (unordered compares as under on the way up and leaves it
		// on the way down).
		if (!(CurrentSpeed >= TargetSpeed)) {
			double const faster = FPU::Chop_Add(CurrentSpeed, 0.1);
			CurrentSpeed = !(faster >= TargetSpeed) ? faster : TargetSpeed;
		} else if (CurrentSpeed > TargetSpeed) {
			double const slower = FPU::Chop_Subtract(CurrentSpeed, 0.1);
			CurrentSpeed = slower > TargetSpeed ? slower : TargetSpeed;
		}
	}
	techno->Mark(MarkType::Down);
}

namespace {

// The zero cell (0x8B3C58 / 0x8B3C5A).
bool IsZeroCell(CellStruct const & cell)
{
	return cell.X == InitialValues::g_8b3c58 && cell.Y == InitialValues::g_8b3c5a;
}

// The object destroys itself: its whole health as C4Warhead damage (the
// rules' +0xFA8), no attacker, defenses ignored, no passenger escaping
// (slot 91).
void Destroy(TechnoClass * techno)
{
	techno->ReceiveDamage(&techno->Health, 0, RulesClass::Instance->C4Warhead, nullptr, true, true, nullptr); // +0x6C
}

} // namespace

// gamemd 0x4CCFD0 FlyLocomotionClass::Stop_Moving()
// (From the disassembly; the pseudocode loses the arguments.)
void OPENYR_SYSTEM_CALL FlyLocomotionClass::Stop_Moving()
{
	if (!Is_Moving()) { // slot 4
		return;
	}
	TechnoClass * const techno = Techno(LinkedTo);
	// The cell under it (a division by 256 toward zero, cut to 16 bits).
	CellStruct cell = CellOf(techno->Location); // +0x9C
	if (!techno->Spawned // +0x3D4
		&& !MapClass::Instance.IsWithinUsableArea(cell, true) // 0x578460
		&& !IsLeavingMap(techno)) { // slot 311
		CellStruct edge;
		cell = *MapClass::Instance.PickEdgeCell(&edge, &cell, true); // 0x586AC0
	}
	// The original tests the object for null only here, after reading it.
	if (techno != nullptr && techno->WhatAmI() == AbstractType::Aircraft) { // slot 11
		AircraftClass * const aircraft = static_cast<AircraftClass *>(techno);
		if (IsZeroCell(cell)) {
			Destroy(techno);
			MovingDestination = ZeroCoord; // +0x1C
			return;
		}
		if (techno->GetCurrentMission() == Mission::Attack) { // slot 97
			techno->SetDestination(aircraft->Nearby_Dock_Spot(), true); // 0x41A160; slot 288
			return;
		}
		techno->SetDestination(aircraft->Good_Landing_Spot(MapClass::Instance.GetCellAt(cell)), true); // 0x5657A0, 0x418E20
		return;
	}
	// Anything else: a free cell near it in the flying zone.
	CellStruct found;
	MapClass::Instance.NearByLocation(found, cell, 1, -1, MovementZone::Fly, false, 1, 1, false, false, false, true,
		CellStruct{0, 0}, false, false); // 0x56DC20
	if (!IsZeroCell(found)) {
		CoordStruct spot{found.X * 256 + 128, found.Y * 256 + 128, 0};
		spot.Z = MapClass::Instance.GetZPos(spot); // 0x578080
		if ((MapClass::Instance.GetCellAt(found)->Flags & 0x100u) != 0) { // 0x5657A0; +0x140, the bridge bit
			spot.Z += InitialValues::g_8b3cac; // the bridge's height
		}
		// Quirk kept: the same destination twice, unless landing (the
		// height above is computed and not used: the cell is what is
		// handed over).
		techno->SetDestination(MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y}), true); // 0x565730; slot 288
		if (IsLanding) { // +0x51
			return;
		}
		techno->SetDestination(MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y}), true);
		return;
	}
	if (techno->Health <= 0) {
		return;
	}
	Destroy(techno);
	MovingDestination = ZeroCoord;
}

namespace {

// gamemd 0x4D03D0 Is_Turn_Within(DirStruct const &, DirStruct const &) (?)
// Whether `turn` is no wider than `limit`: the magnitudes of both raw
// values taken as signed 16 bits (a thiscall on `limit` in the
// executable). Named by behavior.
bool Is_Turn_Within(DirStruct const & limit, DirStruct const & turn)
{
	int const wide = static_cast<short>(limit.Raw);
	int const asked = static_cast<short>(turn.Raw);
	return (wide < 0 ? -wide : wide) >= (asked < 0 ? -asked : asked);
}

// The facing from `from` to `to` (::Direction_Between, 0x4265B0). The
// executable leaves a stack word in the padding; 0 here.
DirStruct DirectionBetween(CoordStruct const & from, CoordStruct const & to)
{
	DirStruct result{0, 0};
	::Direction_Between(&result, from, to); // 0x4265B0
	return result;
}

} // namespace

// gamemd 0x4CEFB0 FlyLocomotionClass::Fly_Toward(int, CoordStruct) (?)
// (From the disassembly; the pseudocode loses the arguments.)
int FlyLocomotionClass::Fly_Toward(int unknown, CoordStruct to)
{
	TechnoClass * const techno = Techno(LinkedTo); // +0x0C
	CellStruct ignored;
	techno->GetMapCoords(&ignored); // slot 110; the answer is dropped
	// The low byte of `unknown`: whether the approach sets the speed
	// wanted and turns the turret. Not for a strafer attacking with ammo
	// (IFlyControl slot 6), nor a FlyBy aircraft.
	bool approach = (unknown & 0xFF) != 0;
	FlyControlPtr fly;
	Ask_Fly(fly, techno);
	if (fly.Pointer != nullptr && techno->Target != nullptr && techno->Ammo != 0 // +0x2B4, +0x2FC
		&& fly.Pointer->Is_Strafe() != 0) {
		approach = false;
	}
	if (techno != nullptr && techno->WhatAmI() == AbstractType::Aircraft // slot 11
		&& static_cast<AircraftClass *>(techno)->Type->FlyBy) { // +0x6C4; +0xE0B
		approach = false;
	}
	// The distance is measured to the dock when a building stands at `to`:
	// the docking point of a building it is linked to, else for an
	// aircraft the good landing spot there (none: the zero coordinate).
	// Not for a HunterSeeker. The facing still points at `to`.
	CoordStruct goal = to;
	BuildingClass * const building = static_cast<BuildingClass *>(MapClass::Instance.GetCellAt(CellOf(to))->GetBuilding()); // 0x5657A0; 0x47C520
	if (building != nullptr && !techno->GetTechnoType()->HunterSeeker) { // slot 33; +0xD27
		if (techno->ContainsLink(building)) { // 0x65AD50
			building->GetDockCoords(&goal, techno); // slot 42
		} else if (techno->WhatAmI() == AbstractType::Aircraft) {
			AbstractClass * const spot = static_cast<AircraftClass *>(techno)->Good_Landing_Spot(building); // 0x418E20
			if (spot == nullptr) {
				goal = ZeroCoord;
			} else {
				spot->GetCoords(&goal); // slot 18
			}
		}
	}
	techno->GetZ(); // slot 116; the answer is dropped
	CoordStruct here;
	techno->GetCoords(&here);
	int const distance = Magnitude(Point2D{here.X - goal.X, here.Y - goal.Y}); // 0x4C1B50
	if (fly.Pointer == nullptr || fly.Pointer->Is_Locked() == 0) { // IFlyControl slot 8
		// The body toward `to`; a strafer within 0x300 leptons turns only
		// when the turn is no wider than 0x2000 (45 degrees).
		DirStruct const toward = DirectionBetween(here, to);
		bool turn = true;
		if (fly.Pointer != nullptr && fly.Pointer->Is_Strafe() != 0) {
			CoordStruct now;
			techno->GetCoords(&now);
			if (Magnitude(Point2D{now.X - to.X, now.Y - to.Y}) <= 0x300) {
				DirStruct const limit{0x2000, 0};
				DirStruct turnBy{0, 0};
				turnBy.Raw = static_cast<unsigned short>(toward.Raw - techno->PrimaryFacing.Current().Raw); // +0x388; 0x4C93D0
				turn = Is_Turn_Within(limit, turnBy); // 0x4D03D0
			}
		}
		if (turn) {
			CoordStruct again;
			techno->GetCoords(&again);
			techno->PrimaryFacing.SetDesired(DirectionBetween(again, to)); // 0x4C9220
		}
	}
	// The turret: within a cell on the approach (not a HunterSeeker) at
	// the target when attacking with ammo, else to the landing direction
	// (IFlyControl slot 4, eighths); otherwise toward `to`. Not while
	// locked.
	bool const locked = fly.Pointer != nullptr && fly.Pointer->Is_Locked() != 0;
	if (distance < 0x100 && approach && !techno->GetTechnoType()->HunterSeeker) {
		bool const strafe = fly.Pointer != nullptr && fly.Pointer->Is_Strafe() != 0;
		if (techno->Target != nullptr && techno->Ammo != 0 && !strafe) {
			if (fly.Pointer == nullptr || !locked) {
				DirStruct at{0, 0};
				techno->GetTargetDirection(&at, techno->Target); // 0x5F3DB0
				techno->SecondaryFacing.SetDesired(at); // +0x3A0
			}
		} else {
			DirStruct landing{0, 0};
			if (fly.Pointer != nullptr) {
				// LIBRARY Delta4 LandingDir=, AircraftDockingDir(N)= (Phobos 0.4).
				landing.Raw = static_cast<unsigned short>(Library::Points
						? Library::Delta4::Landing_Facing(techno, fly.Pointer->Landing_Direction())
						: fly.Pointer->Landing_Direction() << 13);
			}
			if (!locked) {
				techno->SecondaryFacing.SetDesired(landing);
			}
		}
	} else if (!locked) {
		CoordStruct now;
		techno->GetCoords(&now);
		DirStruct away{0, 0};
		away.Raw = FacingRaw(now.X, now.Y, to.X, to.Y); // 0x4CAE30
		techno->SecondaryFacing.SetDesired(away);
	}
	// The flight level: climbing near the destination, its own height
	// over the ground there; a dropship inside SlowdownDistance a third of
	// its type's (the share is an integer quotient, 0 there; kept);
	// otherwise the type's (type slot 47).
	if (IsElevating && distance < 0x300) { // +0x5C
		// LIBRARY Delta4 (Phobos 0.4): over a bridge's deck, the height
		// over the deck (Update_Flight counts from it there).
		FlightLevel = MovingDestination.Z - MapClass::Instance.GetZPos(MovingDestination) // +0x38; +0x1C; 0x578080
			- (Library::Points ? Library::Delta4::Deck_Under(MovingDestination) : 0);
	} else if (techno->GetTechnoType()->IsDropship && distance < techno->GetTechnoType()->SlowdownDistance) { // +0xC95; +0x2F8
		TechnoTypeClass * const type = techno->GetTechnoType();
		float const share = FPU::Chop_To_Float(static_cast<double>(distance / type->SlowdownDistance));
		int const third = techno->GetTechnoType()->GetFlightLevel() / 3;
		float const low = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(third),
			FPU::Chop_Subtract(1.0, static_cast<double>(share)))); // 0x7E2AC8
		FlightLevel = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(type->GetFlightLevel()),
			static_cast<double>(share)), static_cast<double>(low)));
	} else {
		FlightLevel = techno->GetTechnoType()->GetFlightLevel();
	}
	// Slowing on the approach (when it may come down, not a
	// HunterSeeker): none within 0x80 leptons, landing there under 0.05
	// (0x7E8AE8) when not climbing; half within 0x200; three quarters
	// within 0x300.
	if (!techno->GetTechnoType()->HunterSeeker && Can_Descend()) { // 0x4D0180
		if (distance < 0x80) {
			if (approach) {
				TargetSpeed = 0.0; // +0x40
			}
			if (!IsElevating && !(CurrentSpeed >= 0.05)) { // +0x48
				Land(); // 0x4CFA70
			}
		} else if (distance < 0x200) {
			if (approach) {
				TargetSpeed = 0.5;
			}
		} else if (distance < 0x300) {
			if (approach) {
				TargetSpeed = 0.75;
			}
		}
	}
	// Out of the player's sight: deselected (when it is not the
	// player's).
	if (techno->IsSelected && !techno->Owner->IsControlledByCurrentPlayer()) { // +0x83; +0x21C; 0x50B6F0
		CoordStruct const where = techno->Location;
		if (MapClass::Instance.IsLocationShrouded(where) // 0x586360
			|| ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0 // 0xA8B230
				&& MapClass::Instance.IsLocationFogged(where))) { // 0x5865E0
			techno->Deselect(); // slot 84
		}
	}
	Release_Fly(fly);
	return distance;
}

namespace {

// gamemd 0x413CD0 Is_Civilian_Evacuee(FootClass const *) (?)
// Infantry of a Civilian type that is not a technician (InfantryClass
// +0x6D9); false for nothing or anything else. Named by behavior.
bool Is_Civilian_Evacuee(FootClass const * foot)
{
	if (foot == nullptr) {
		return false;
	}
	if (foot->WhatAmI() != AbstractType::Infantry) { // slot 11
		return false;
	}
	InfantryClass const * const infantry = static_cast<InfantryClass const *>(foot);
	if (!infantry->Type->Civilian) { // +0x6C0; +0xEC1
		return false;
	}
	return !infantry->Technician; // +0x6D9
}

} // namespace

// gamemd 0x4CD510 FlyLocomotionClass::Check_Off_Map() (?)
bool FlyLocomotionClass::Check_Off_Map()
{
	TechnoClass * const techno = Techno(LinkedTo);
	CoordStruct const where = techno->Location; // +0x9C
	if (MapClass::Instance.IsWithinUsableArea(where)) { // 0x5785F0
		techno->IsInPlayfield = true; // +0x3D5
		return false;
	}
	if (techno->GetCurrentMission() != Mission::Retreat) { // slot 97
		return false;
	}
	// Gone off the map on a retreat: the passengers go with it.
	while (techno->Passengers.FirstPassenger != nullptr) { // +0x118
		FootClass * const passenger = techno->Passengers.RemoveFirstPassenger(); // +0x114; 0x473430
		if (Is_Civilian_Evacuee(passenger)) { // 0x413CD0
			passenger->Owner->CiviliansEvacuated = true; // +0x21C; +0x1F9
		}
		if (passenger->Team != nullptr) { // +0x5D4
			passenger->Team->IsLeavingMap = true; // +0x82
		}
		if (passenger != nullptr) {
			delete passenger; // slot 8 with 1, the deleting destructor
		}
	}
	FootClass * const foot = static_cast<FootClass *>(techno);
	if (foot->Team != nullptr) {
		foot->Team->IsLeavingMap = true;
	}
	techno->Stun(); // slot 232
	techno->UnInit(); // slot 62
	return true;
}

// gamemd 0x4CE4B0 FlyLocomotionClass::Step_Ahead(CoordStruct *, DirStruct) (?)
// (From the disassembly; the pseudocode loses the coordinate's pointer.)
int FlyLocomotionClass::Step_Ahead(CoordStruct * coord, DirStruct facing)
{
	int const speed = Apparent_Speed(); // ILocomotion slot 33 (+0x84)
	if (speed <= 0) {
		return 0;
	}
	// movsx: the facing word signed, less 0x3FFF, times -2 pi / 65534
	// (0x7E2810).
	double const angle = FPU::Chop_Multiply(static_cast<double>(static_cast<short>(facing.Raw) - 0x3FFF),
		-0x1.9222d989f5e57p-14);
	double const distance = static_cast<double>(speed);
	int const z = coord->Z;
	int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(coord->Y),
		FPU::Chop_Multiply(Math::sin(angle), distance))); // 0x4CACB0; fsubr
	int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), distance),
		static_cast<double>(coord->X))); // 0x4CAD00; fiadd
	coord->X = x;
	coord->Y = y;
	coord->Z = z;
	// Each coordinate over 256 toward zero, cut to a word.
	CellStruct const cell{static_cast<short>(x / 256), static_cast<short>(y / 256)};
	return MapClass::Instance.CoordinatesLegal(cell) ? 1 : 2; // 0x568300
}

// gamemd 0x4D02B0 FlyLocomotionClass::Should_Elevate() (?)
bool FlyLocomotionClass::Should_Elevate()
{
	if (MovingDestination.Z > MapClass::Instance.GetZPos(MovingDestination) + 0x78) { // +0x24; 0x578080
		return true;
	}
	// Quirk kept: the linked object (+0x0C) is read before its null test.
	auto * const techno = static_cast<TechnoClass *>(LinkedTo);
	if (techno->Target != nullptr && techno->Ammo != 0) { // +0x2B4, +0x2FC
		return true;
	}
	if (techno == nullptr) {
		return false;
	}
	// _com_ptr_t's QueryInterface in line (a COM error for a failure
	// other than E_NOINTERFACE is none here, as in Ask_Fly).
	FlyControlPtr locked;
	Ask_Fly(locked, techno);
	bool const answer = locked.Pointer != nullptr && locked.Pointer->Is_Locked() != 0; // IFlyControl slot 8
	Release_Fly(locked); // IUnknown slot 2
	return answer;
}

// gamemd 0x4D0180 FlyLocomotionClass::Can_Descend() (?)
// (From the disassembly.)
bool FlyLocomotionClass::Can_Descend()
{
	TechnoClass * const techno = Techno(LinkedTo);
	AircraftClass * aircraft = nullptr;
	if (techno != nullptr) {
		if (techno->WhatAmI() == AbstractType::Aircraft) { // slot 11
			aircraft = static_cast<AircraftClass *>(techno);
			// IFlyControl slot 8 through the interface at +0x6C0.
			if (aircraft->Is_Locked() != 0) {
				return false;
			}
		}
	}
	if (IsLanding || !IsElevating) { // +0x51, +0x5C
		return true;
	}
	if (aircraft != nullptr && aircraft->Type->FlyBy) { // +0x6C4; +0xE0B
		return false;
	}
	FlyControlPtr fly;
	Ask_Fly(fly, techno); // 0x4D0490 inlined; a COM error for a failure other than E_NOINTERFACE is none here
	// A strafer (IFlyControl slot 6) or a fighter (slot 7), or no
	// IFlyControl at all, stays up while it has ammunition. (A second null
	// test of the pointer raises a COM error in the original; never.)
	bool const armed = fly.Pointer == nullptr || fly.Pointer->Is_Strafe() != 0 || fly.Pointer->Is_Fighter() != 0;
	bool const answer = !(armed && techno->Ammo != 0); // +0x2FC
	if (fly.Pointer != nullptr) {
		fly.Pointer->Release(); // IUnknown slot 2
	}
	return answer;
}
