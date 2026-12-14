// Library Gamma 2 (Ares 0.2): [VehicleType] WaterImage= in place of
// Gamma 1's WaterVoxel=.

#include "w10a_world.h"
#include "fakes.h"

#include "cell/cellclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

void TestWaterImage()
{
	UnitTypeClass & boat = *new UnitTypeClass("G2WBOAT"); // kept: types outlive the arrays
	UnitTypeClass & swimmer = *new UnitTypeClass("G2WSWIM");
	UnitTypeClass & shape = *new UnitTypeClass("G2WSHAPE");
	UnitTypeClass & unknown = *new UnitTypeClass("G2WUNKNOWN");
	boat.Voxel = true;
	swimmer.Voxel = true;
	shape.Voxel = false;
	unknown.Voxel = true;
	CCINIClass ini;
	ini.WriteString("G2WBOAT", "WaterImage", "g2wswim");
	ini.WriteString("G2WSHAPE", "WaterImage", "G2WSWIM");
	ini.WriteString("G2WUNKNOWN", "WaterImage", "G2WNOSUCH");
	CellClass * const sea = MapClass::Instance.GetCellAt(CellStruct{5, 5});
	CellClass * const land = MapClass::Instance.GetCellAt(CellStruct{6, 5});
	LandType const oldSea = sea->Land;
	sea->Land = LandType::Water;
	land->Land = LandType::Clear;
	FakeUnit unit;
	unit.Type = &boat;
	unit.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	unit.IsAlive = true;
	unit.InLimbo = false;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	for (UnitTypeClass * type : {&boat, &shape, &unknown}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Check("gamma1: no water image", Library::Gamma2::Water_Image(&unit) == nullptr);

	Library::Select(Library::Id::Gamma2);
	for (UnitTypeClass * type : {&boat, &shape, &unknown}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Check("on water: the named type", Library::Gamma2::Water_Image(&unit) == &swimmer);
	Check("gamma2: WaterVoxel= no longer read", !Library::Gamma1::Water_Voxel(&boat));
	unit.OnBridge = true;
	Check("on a bridge: its own", Library::Gamma2::Water_Image(&unit) == nullptr);
	unit.OnBridge = false;
	unit.Location = CoordStruct{6 * 256 + 128, 5 * 256 + 128, 0};
	Check("on land: its own", Library::Gamma2::Water_Image(&unit) == nullptr);
	unit.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	unit.Type = &shape;
	Check("a shape unit, a voxel image: its own", Library::Gamma2::Water_Image(&unit) == nullptr);
	unit.Type = &unknown;
	Check("an unknown name: none", Library::Gamma2::Water_Image(&unit) == nullptr);
	unit.Type = &boat;
	CCINIClass map;
	map.WriteString("G2WBOAT", "Strength", "300");
	Library::Read_Techno_Type(&boat, &map);
	Check("a later read without the key keeps it", Library::Gamma2::Water_Image(&unit) == &swimmer);
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Check("cleared: none", Library::Gamma2::Water_Image(&unit) == nullptr);
	Library::Clear();
	sea->Land = oldSea;
}

} // namespace

int main()
{
	static World world;
	TestWaterImage();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
