#include "locomotion/hoverlocomotionclass.h"

#include "foot/footclass.h"
#include "game/initialvalues.h"
#include "object/objectclass.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"

#include <cmath>

namespace {

// The zero coordinate at 0xA8F180 (three constant zeros).
const CoordStruct ZeroCoord{InitialValues::g_a8f180, InitialValues::g_a8f184, InitialValues::g_a8f188};

// This file's copy of the height of a level in leptons (0xA8F1C0, 104 once
// the startup code has run).
int & LevelHeightCopy = InitialValues::g_a8f1c0;

bool Same(CoordStruct const & left, CoordStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Z == right.Z;
}

// (?) The kick of Power_Off and Shove, written out in both.
void Kick(HoverLocomotionClass * hover)
{
	hover->unknown_bool_68 = true;
	hover->unknown_int_6C = ScenarioClass::Instance->Random.RandomRanged(20, 30);
	if (ScenarioClass::Instance->Random.RandomRanged(0, 99) < 50) {
		hover->unknown_int_6C = -hover->unknown_int_6C;
	}
}

} // namespace

// gamemd 0x5172C0 HoverLocomotionClass::~HoverLocomotionClass()
HoverLocomotionClass::~HoverLocomotionClass()
{
}

// gamemd 0x517070 HoverLocomotionClass::GetClassID(CLSID *)
long HoverLocomotionClass::GetClassID(ClassID * id)
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 4A582742, 11D19839, A00009B7, D1AFDD24.
	*id = ClassID{0x4A582742u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x514C30 HoverLocomotionClass::Is_Moving()
bool HoverLocomotionClass::Is_Moving()
{
	return !(Same(MovingDestination, ZeroCoord) && Same(HeadToCoord, ZeroCoord));
}

// gamemd 0x514CB0 HoverLocomotionClass::Destination()
CoordStruct HoverLocomotionClass::Destination()
{
	if (Same(MovingDestination, ZeroCoord)) {
		return ZeroCoord;
	}
	return MovingDestination;
}

// gamemd 0x514D10 HoverLocomotionClass::Head_To_Coord()
CoordStruct HoverLocomotionClass::Head_To_Coord()
{
	if (Same(HeadToCoord, ZeroCoord)) {
		return LinkedTo->Location;
	}
	return HeadToCoord;
}

// gamemd 0x5142A0 HoverLocomotionClass::Shadow_Matrix(VoxelIndexKey*)
Matrix3D HoverLocomotionClass::Shadow_Matrix(VoxelIndexKey * key)
{
	TechnoClass const * const techno = static_cast<TechnoClass const *>(LinkedTo);
	// Each angle as a float against the double 0.005 (0x7E44E8); the
	// forward angle is only looked at when the sideways one is small.
	if ((std::fabs(static_cast<double>(techno->AngleRotatedSideways)) >= 0.005
			|| std::fabs(static_cast<double>(techno->AngleRotatedForwards)) >= 0.005)
		&& key != nullptr) {
		key->Value = -1;
	}
	return LocomotionClass::Shadow_Matrix(key); // 0x55A7D0, not through the vtable
}

// gamemd 0x516370 HoverLocomotionClass::Do_Turn(DirStruct)
void HoverLocomotionClass::Do_Turn(DirStruct facing)
{
	static_cast<TechnoClass *>(LinkedTo)->PrimaryFacing.SetDesired(facing);
}

// gamemd 0x516320 HoverLocomotionClass::Stop_Moving()
void HoverLocomotionClass::Stop_Moving()
{
	// HeadToCoord is left as it is either way.
	if (!Same(MovingDestination, HeadToCoord)) {
		MovingDestination = ZeroCoord; // 0xA8F180
		static_cast<FootClass *>(LinkedTo)->PathDirections[0] = -1; // +0x5E0
	}
}

// gamemd 0x516BF0 HoverLocomotionClass::Power_Off()
bool HoverLocomotionClass::Power_Off()
{
	if (Is_Powered()) { // slot 24
		Mission const mission = static_cast<FootClass const *>(LinkedTo)->CurrentMission;
		if (mission != Mission::Sleep && mission != Mission::Enter) {
			Kick(this);
		}
	}
	if (Is_Moving()) { // slot 4
		Stop_Moving(); // slot 18
	}
	return LocomotionClass::Power_Off(); // 0x55A910, not through the vtable
}

// gamemd 0x516C70 HoverLocomotionClass::Is_Powered()
bool HoverLocomotionClass::Is_Powered()
{
	if (!LocomotionClass::Is_Powered()) { // 0x55A930, not through the vtable
		if (LinkedTo->GetHeight() <= 0) { // slot 114
			return false;
		}
	}
	return true;
}

// gamemd 0x516FC0 HoverLocomotionClass::Shove(DirStruct)
bool HoverLocomotionClass::Shove(DirStruct direction)
{
	if (Push(direction)) { // slot 26
		Kick(this);
		return true;
	}
	return false;
}

// gamemd 0x514C80 HoverLocomotionClass::Is_Moving_Now()
bool HoverLocomotionClass::Is_Moving_Now()
{
	return Is_Moving() && MaxSpeed != 0.0; // slot 4
}

// gamemd 0x5171C0 HoverLocomotionClass::Mark_All_Occupation_Bits(MarkType)
void HoverLocomotionClass::Mark_All_Occupation_Bits(MarkType mark)
{
	if (mark == MarkType::Up) {
		CoordStruct const head = Head_To_Coord(); // slot 6
		LinkedTo->UnmarkAllOccupationBits(head);  // slot 61
	}
}

// gamemd 0x517210 HoverLocomotionClass::Is_Moving_Here(CoordStruct)
bool HoverLocomotionClass::Is_Moving_Here(CoordStruct to)
{
	CoordStruct const head = Head_To_Coord(); // slot 6
	// Leptons to cells, dividing toward zero; the cell numbers are compared
	// as 16-bit values.
	if (static_cast<short>(head.X / 256) != static_cast<short>(to.X / 256)
		|| static_cast<short>(head.Y / 256) != static_cast<short>(to.Y / 256)) {
		return false;
	}
	// The difference wraps as 32-bit arithmetic does.
	int difference = static_cast<int>(static_cast<unsigned>(head.Z) - static_cast<unsigned>(to.Z));
	if (difference < 0) {
		difference = static_cast<int>(0u - static_cast<unsigned>(difference));
	}
	return difference <= LevelHeightCopy;
}
