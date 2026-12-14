// Library Gamma 5 (Ares 0.5), part C: the sensor arrays. On once over
// SensorsSight= and off over the same cells (gamemd switches off over
// CloakRadiusInCells), off without power, while warped out, over to a new
// owner, the radial indicator's ring and SensorArray.Warn=. The EVA lines
// and the radar event are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

void TestSensors(World & world)
{
	LentRules lent;
	static BuildingTypeClass type;
	std::strcpy(type.ID, "G5SENSOR");
	type.SensorArray = true;
	type.SensorsSight = 3;
	type.CloakRadiusInCells = 1;
	HouseClass & first = *new HouseClass; // kept
	first.ArrayIndex = 3;
	HouseClass & second = *new HouseClass; // kept
	second.ArrayIndex = 4;
	FakeBuilding & array = *new FakeBuilding; // kept
	array.Type = &type;
	array.Owner = &first;
	array.HasPower = true;
	Place(array, Centre(6, 6));
	CoordStruct where;
	array.GetCoords(&where);
	int const cx = where.X / 256;
	int const cy = where.Y / 256;
	CellClass & centre = world.At(cx, cy);
	CellClass & edge = world.At(cx + 2, cy); // within 3, not 1
	auto const sensed = [&](unsigned house, int middle, int side) {
		return centre.SensorsOfHouses[house] == middle && edge.SensorsOfHouses[house] == side;
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma4);
	array.SensorArrayActivate(CellStruct{0, 0});
	array.SensorArrayDeactivate(CellStruct{0, 0});
	Check("gamma4: off over the cloak radius: the edge stays sensed", sensed(3, 0, 1));
	Check("gamma4: gamemd's ring", Library::Gamma5::Sensor_Radius(&type) == -1);
	edge.SensorsOfHouses[3] = 0;

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	array.SensorArrayActivate(CellStruct{0, 0});
	array.SensorArrayActivate(CellStruct{0, 0});
	Check("gamma5: on once over SensorsSight", sensed(3, 1, 1) && Library::Gamma5::Sensor_Active(&array));
	array.SensorArrayDeactivate(CellStruct{0, 0});
	Check("gamma5: off over the same cells", sensed(3, 0, 0) && !Library::Gamma5::Sensor_Active(&array));
	Library::Gamma5::Update_Sensor(&array);
	Check("gamma5: on again when wanted", sensed(3, 1, 1));
	array.HasPower = false;
	Library::Gamma5::Update_Sensor(&array);
	Check("gamma5: off without power", sensed(3, 0, 0));
	array.HasPower = true;
	Library::Gamma5::Update_Sensor(&array);
	array.Owner = &second;
	Library::Gamma5::Update_Sensor(&array);
	Check("gamma5: over to the new owner", sensed(3, 0, 0) && sensed(4, 1, 1));
	array.BeingWarpedOut = true;
	Library::Gamma5::Update_Sensor(&array);
	Check("gamma5: off while warped out", sensed(4, 0, 0));
	array.BeingWarpedOut = false;
	Library::Gamma5::Update_Sensor(&array);
	Check("gamma5: back after the warp", sensed(4, 1, 1));
	Check("gamma5: the ring is SensorsSight", Library::Gamma5::Sensor_Radius(&type) == 3);

	// A loaded game: an array not seen yet is taken as on, no cell touched.
	Library::Gamma5::Sensors_Cleared();
	Library::Gamma5::Update_Sensor(&array);
	Check("gamma5: a loaded array taken as on", sensed(4, 1, 1) && Library::Gamma5::Sensor_Active(&array));
	array.SensorArrayDeactivate(CellStruct{0, 0});
	Check("gamma5: and switched off as such", sensed(4, 0, 0));
	Library::Gamma5::Forget_Sensor(&array);
	Check("gamma5: forgotten", !Library::Gamma5::Sensor_Active(&array));

	// SensorArray.Warn=.
	static UnitTypeClass quiet;
	std::strcpy(quiet.ID, "G5QUIET");
	CCINIClass ini;
	ini.WriteString("G5QUIET", "SensorArray.Warn", "no");
	Library::Read_Techno_Type(&quiet, &ini);
	FakeUnit hidden;
	hidden.Type = &quiet;
	FakeUnit loud;
	static UnitTypeClass plain;
	std::strcpy(plain.ID, "G5LOUD");
	loud.Type = &plain;
	Check("gamma5: SensorArray.Warn=no is quiet", !Library::Gamma5::Sensor_Warns(&hidden) && Library::Gamma5::Sensor_Warns(&loud));
	Library::Clear();
	Check("not chosen: warns", Library::Gamma5::Sensor_Warns(&hidden));
}

} // namespace

int main()
{
	World & world = *new World; // kept
	TestSensors(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
