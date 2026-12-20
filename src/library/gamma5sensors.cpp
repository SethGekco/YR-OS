#include "library/gamma5.h"

#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/beta4.h"
#include "library/gamma11.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>
#include <unordered_set>

// Not game functions: library Gamma 5, Ares 0.5; the sensor arrays
// (new/cloak/sensorarray; gamma5.h).

namespace Library {
namespace Gamma5 {

namespace {

// A sensor array's sensors: on, for which house and how far.
struct Sensor
{
	bool Active = false;
	unsigned House = 0;
	int Range = 0;
};

std::unordered_map<TechnoClass const *, Sensor> Sensors; // sensor arrays
std::unordered_set<TechnoTypeClass const *> Quiet; // SensorArray.Warn=no

// On when alive on the map, powered (gamemd's activation test), not being
// warped out and owned.
bool Wanted(BuildingClass const * building)
{
	return building->IsAlive && building->IsOnMap && !building->InLimbo && building->Owner != nullptr
		&& building->IsPowerOnline() && !building->IsBeingWarpedOut();
}

} // namespace

void Read_Sensor_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Quiet.erase(type);
	}
	char value[0x10];
	if (ini->ReadString(type->ID, "SensorArray.Warn", "", value, sizeof(value)) == 0) {
		return;
	}
	if (ini->ReadBool(type->ID, "SensorArray.Warn", true)) {
		Quiet.erase(type);
	} else {
		Quiet.insert(type);
	}
}

bool Sensor_Start(BuildingClass const * building, unsigned * house, int * range)
{
	if (building == nullptr || house == nullptr || range == nullptr) {
		return false;
	}
	Sensor & sensor = Sensors[building];
	// gamemd's test (power) and the series' (alive, not warped); the place
	// on the map is not asked: Place activates before it is set.
	if (sensor.Active || building->Owner == nullptr || !building->IsPowerOnline() || building->IsBeingWarpedOut()) {
		return false;
	}
	sensor.Active = true;
	sensor.House = static_cast<unsigned>(building->Owner->ArrayIndex);
	sensor.Range = building->Type->SensorsSight;
	*house = sensor.House;
	*range = sensor.Range;
	return true;
}

bool Sensor_Stop(BuildingClass const * building, unsigned * house, int * range)
{
	if (building == nullptr || house == nullptr || range == nullptr) {
		return false;
	}
	auto const found = Sensors.find(building);
	if (found == Sensors.end() || !found->second.Active) {
		return false;
	}
	found->second.Active = false;
	*house = found->second.House;
	*range = found->second.Range;
	return true;
}

bool Sensors_Tracked()
{
	return In_Series() || Beta4::Fix(12);
}

void Update_Sensor(BuildingClass * building)
{
	if (!Sensors_Tracked() || building == nullptr || building->Type == nullptr || !building->Type->SensorArray) {
		return;
	}
	bool const wanted = Wanted(building);
	auto const found = Sensors.find(building);
	if (found == Sensors.end()) {
		// Not seen since the game started (a loaded game): taken as the
		// save left it, on when wanted, with no cell touched.
		Sensor & sensor = Sensors[building];
		sensor.Active = wanted;
		sensor.House = building->Owner != nullptr ? static_cast<unsigned>(building->Owner->ArrayIndex) : 0;
		sensor.Range = building->Type->SensorsSight;
		return;
	}
	Sensor const & sensor = found->second;
	if (sensor.Active && (!wanted || sensor.House != static_cast<unsigned>(building->Owner->ArrayIndex))) {
		building->SensorArrayDeactivate(CellStruct{0, 0});
	}
	if (!found->second.Active && wanted) {
		building->SensorArrayActivate(CellStruct{0, 0});
	}
}

int Sensor_Radius(BuildingTypeClass const * type)
{
	return In_Series() && type != nullptr && type->SensorArray ? type->SensorsSight : -1;
}

bool Sensor_Warns(TechnoClass const * techno)
{
	return !In_Series() || techno == nullptr || Quiet.empty() || Quiet.count(techno->GetTechnoType()) == 0;
}

void Sensor_Eva(int detection)
{
	// Gamma 11 (Ares 2.0): StealthSpeakDelay=, SubterraneanSpeakDelay=.
	if (!In_Series() || !Gamma11::Detection_Speaks(detection)) {
		return;
	}
	VoxClass::Play(detection == 2 ? "EVA_SubterraneanUnitDetected" : "EVA_CloakedUnitDetected");
}

bool Sensor_Active(BuildingClass const * building)
{
	auto const found = Sensors.find(building);
	return found != Sensors.end() && found->second.Active;
}

void Forget_Sensor(TechnoClass const * techno)
{
	if (!Sensors.empty()) {
		Sensors.erase(techno);
	}
}

void Sensors_Cleared()
{
	Sensors.clear();
}

void Reset_Sensors()
{
	Sensors.clear();
	Quiet.clear();
}

} // namespace Gamma5
} // namespace Library
