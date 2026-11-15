// The repair station a damaged unit heads for (wave 18b, lower range).
#include "building/buildingclass.h"

#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

// gamemd 0x455DD0 BuildingClass::FindRepairStation(HouseClass *, TechnoClass *) (?)
BuildingClass * BuildingClass::FindRepairStation(HouseClass * house, TechnoClass * techno)
{
	// A function-local static (guard bit 0 of 0x89C828, value at
	// 0x89C7F0): the cell diagonal (0x89C820, sqrt(131072)) times 20.0
	// (0x7E44C8), chopped.
	static int const range = FPU::Ftol(FPU::Chop_Multiply(InitialValues::g_89c820, 20.0)); // 0x7C5F00
	BuildingClass * found = nullptr;
	int nearest = 0x7FFFFFFF;
	DynamicVectorClass<BuildingClass *> const & stations = house->UnitRepairStations; // +0x80
	int const count = stations.Count; // +0x90, read once
	for (int i = 0; i < count; ++i) {
		BuildingClass * const station = stations.Items[i]; // +0x84
		if (techno->SendCommand(RadioCommand::QueryCanEnter, station) == static_cast<RadioCommand>(0)) { // slot 158
			continue;
		}
		// The station's location less the techno's (+0x9C), squared and
		// summed on the x87 in the order x, z, y.
		double const dx = static_cast<double>(station->Location.X - techno->Location.X);
		double const dy = static_cast<double>(station->Location.Y - techno->Location.Y);
		double const dz = static_cast<double>(station->Location.Z - techno->Location.Z);
		double const sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(dx, dx), FPU::Chop_Multiply(dz, dz)),
			FPU::Chop_Multiply(dy, dy));
		int const distance = FPU::Ftol(Math::sqrt(sum)); // 0x4CAC40
		if (distance < nearest && distance < range) {
			found = station;
			nearest = distance;
		}
	}
	return found;
}
