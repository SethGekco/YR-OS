#include "locomotion/flylocomotionclass.h"

#include "aircraft/aircraftclass.h"
#include "aircraft/aircrafttrackerclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "foot/footclass.h"
#include "game/initialvalues.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "pending/seams_flight.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "team/teamclass.h"
#include "runtime/fpu.h"
#include "runtime/randomizer.h"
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

// gamemd 0x4D03A0 FlyLocomotionClass::~FlyLocomotionClass()
FlyLocomotionClass::~FlyLocomotionClass()
{
}

// gamemd 0x4CFC80 FlyLocomotionClass::GetClassID(CLSID *)
long FlyLocomotionClass::GetClassID(ClassID * id)
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 4A582746, 11D19839, A00009B7, D1AFDD24.
	*id = ClassID{0x4A582746u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x4CFCC0 FlyLocomotionClass::Load(IStream *)
long FlyLocomotionClass::Load(IStream * stream)
{
	// The executable stores the two vtables again after a load that
	// succeeded; nothing else.
	return Load_Image(stream); // 0x55AAC0
}

// gamemd 0x4CCA20 FlyLocomotionClass::Link_To_Object(void *)
int FlyLocomotionClass::Link_To_Object(void * object)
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
bool FlyLocomotionClass::Is_Moving()
{
	// PitchAngle over 0.0f (0x7E1748); a NaN is not.
	return HasMoveOrder || Techno(LinkedTo)->PitchAngle > 0.0f; // +0x2E8
}

// gamemd 0x4CCAC0 FlyLocomotionClass::Is_Moving_Now()
bool FlyLocomotionClass::Is_Moving_Now()
{
	// Compared with 0.0 (0x7E2800); unordered counts as equal.
	return !(CurrentSpeed == 0.0 || CurrentSpeed != CurrentSpeed);
}

// gamemd 0x4CCAE0 FlyLocomotionClass::Destination()
CoordStruct FlyLocomotionClass::Destination()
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
Point2D FlyLocomotionClass::Shadow_Point()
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
void FlyLocomotionClass::Do_Turn(DirStruct facing)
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
Layer FlyLocomotionClass::In_Which_Layer()
{
	return LinkedTo->GetHeight() > 0 ? Layer::Top : Layer::Ground; // slot 114
}

// gamemd 0x4CFD20 FlyLocomotionClass::Power_Off()
bool FlyLocomotionClass::Power_Off()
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
bool FlyLocomotionClass::Is_Powered()
{
	return LocomotionClass::Is_Powered(); // 0x55A930
}

// gamemd 0x4CFDA0 FlyLocomotionClass::Is_Ion_Sensitive()
bool FlyLocomotionClass::Is_Ion_Sensitive()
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
int FlyLocomotionClass::Apparent_Speed()
{
	return FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(LinkedTo->GetTechnoType()->Speed), CurrentSpeed)); // +0x678
}

// gamemd 0x4CFE50 FlyLocomotionClass::Get_Status()
int FlyLocomotionClass::Get_Status()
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
// (_com_ptr_t<IFlyControl>, YRpp IFlyControlPtr): one word. The interface
// is the aircraft itself here (AircraftClass::QueryInterface).
struct FlyControlPtr
{
	AircraftClass * Pointer = nullptr;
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
		AircraftClass * const old = pointer.Pointer;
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
	pointer.Pointer = static_cast<AircraftClass *>(found);
	return result;
}

} // namespace

// gamemd 0x4CF610 FlyLocomotionClass::Draw_Matrix(VoxelIndexKey *)
// (The angles and the comparisons are from the disassembly.)
Matrix3D FlyLocomotionClass::Draw_Matrix(VoxelIndexKey * key)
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
Matrix3D FlyLocomotionClass::Shadow_Matrix(VoxelIndexKey * key)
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
Point2D FlyLocomotionClass::Draw_Point()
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
		fly.Pointer = static_cast<int>(result) < 0 ? nullptr : static_cast<AircraftClass *>(found);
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
	if (fly.Pointer != nullptr) {
		fly.Pointer->Release(); // IUnknown slot 2
	}
	return Point2D{0, bob};
}

// gamemd 0x4D0440 VectorClass<ObjectClass *>::VectorClass(int, ObjectClass * *)
template VectorClass<ObjectClass *>::VectorClass(int, ObjectClass **);

// gamemd 0x4CFE80 FlyLocomotionClass::Acquire_Hunter_Seeker_Target()
// (From the disassembly; the pseudocode loses the two lists.)
void FlyLocomotionClass::Acquire_Hunter_Seeker_Target()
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
void FlyLocomotionClass::Move_To(CoordStruct to)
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
bool FlyLocomotionClass::Process()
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
			if (!Seam::FootClass_IsLandZoneClear(static_cast<FootClass *>(techno), cell)) { // slot 340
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

// pending 0x4CE840 FlyLocomotionClass::Landing_Step() (?)
bool FlyLocomotionClass::Landing_Step()
{
	return Pending::Call<bool>(0x4CE840, this);
}

// pending 0x4CD600 FlyLocomotionClass::Update_Flight() (?)
void FlyLocomotionClass::Update_Flight()
{
	Pending::Call<void>(0x4CD600, this);
}

// pending 0x4CEFB0 FlyLocomotionClass::Fly_Toward(int, CoordStruct) (?)
int FlyLocomotionClass::Fly_Toward(int unknown, CoordStruct to)
{
	return Pending::Call<int>(0x4CEFB0, this, unknown, to);
}

namespace {

// InfantryTypeClass +0xEC1, YRpp's Civilian: not declared by the type yet
// (MERGE: the read becomes direct once it is); false meanwhile, the
// constructor's value.
template<class Type>
bool CivilianOf(Type const * type)
{
	if constexpr (requires { type->Civilian; }) {
		return type->Civilian;
	} else {
		(void)type;
		return false;
	}
}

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
	if (!CivilianOf(infantry->Type)) { // +0x6C0; +0xEC1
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
