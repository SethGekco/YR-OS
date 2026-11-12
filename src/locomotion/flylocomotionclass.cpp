#include "locomotion/flylocomotionclass.h"

#include "aircraft/aircraftclass.h"
#include "aircraft/aircrafttrackerclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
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
