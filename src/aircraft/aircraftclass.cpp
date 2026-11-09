#include "aircraft/aircraftclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "locomotion/locomotionclass.h"
#include "mission/missioncontrolclass.h"
#include "types/technotypeclass.h"  // ClassID

// gamemd 0x41C200 AircraftClass::GetType() const
ObjectTypeClass * AircraftClass::GetType() const
{
	return Type;
}

// gamemd 0x41C1D0 AircraftClass::GetUIName() const
// The type's UIName, read without a null check.
WideChar const * AircraftClass::GetUIName() const
{
	return Type->UIName;
}

// gamemd 0x41C190 AircraftClass::GetClassID(ClassID *) const
long AircraftClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0E272DC2, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24.
	*id = ClassID{0x0E272DC2, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x41B870 AircraftClass::NextMission()
bool AircraftClass::NextMission()
{
	if (CurrentMission != Mission::SpyplaneApproach) {
		IsLocked = false;
	}
	return MissionClass::NextMission();
}

// gamemd 0x41B5E0 AircraftClass::ReadyToNextMission() const
bool AircraftClass::ReadyToNextMission() const
{
	Mission const mission = CurrentMission;
	if (mission == Mission::Sticky || mission == Mission::Rescue) {
		return false;
	}
	if (IsLocked && mission != Mission::SpyplaneApproach) {
		return false;
	}
	return IsCarryallNotLanding;
}

// gamemd 0x41A590 AircraftClass::Scatter(CoordStruct const &, bool, bool)
void AircraftClass::Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination)
{
	(void)coords;
	(void)ignoreMission;
	(void)ignoreDestination;
	if (GetMissionControl()->Scatter) {
		EnterIdleMode(false, true);
	}
}

// gamemd 0x41C1E0 AircraftClass::TurretFacing(DirStruct *) const
DirStruct * AircraftClass::TurretFacing(DirStruct * buffer) const
{
	*buffer = SecondaryFacing.Current();
	return buffer;
}

// gamemd 0x41A570 AircraftClass::GetRealFacing(DirStruct *) const
DirStruct * AircraftClass::GetRealFacing(DirStruct * buffer) const
{
	*buffer = SecondaryFacing.Current();
	return buffer;
}

// gamemd 0x41ADC0 AircraftClass::InWhichLayer() const
Layer AircraftClass::InWhichLayer() const
{
	// Deliberate change: the original raises a COM error (E_POINTER) for a
	// missing locomotor; here the object is in the ground layer.
	if (Locomotor == nullptr) {
		return Layer::Ground;
	}
	return Locomotor->In_Which_Layer(); // ILocomotion slot 29
}
