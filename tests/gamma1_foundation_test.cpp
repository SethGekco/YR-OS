// Library Gamma 1 (Ares 0.1), part l6: custom building foundations ([Art]
// Foundation=Custom, Foundation.X=, Foundation.Y=, Foundation.#=,
// FoundationOutline.Length=, FoundationOutline.#=).

#include "w12n_common.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "radar/radarclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

bool Is_End(CellStruct const & cell)
{
	return cell.X == 0x7FFF && cell.Y == 0x7FFF;
}

bool Same(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

BuildingTypeClass & Type(char const * id, char const * image)
{
	BuildingTypeClass & type = *new BuildingTypeClass(id); // kept: types outlive the arrays
	std::strcpy(type.ImageFile, image);
	return type;
}

void Write_Square(CCINIClass & art, char const * section, int side, int listed)
{
	char key[0x30];
	char value[0x30];
	art.WriteString(section, "Foundation", "Custom");
	std::snprintf(value, sizeof value, "%d", side);
	art.WriteString(section, "Foundation.X", value);
	art.WriteString(section, "Foundation.Y", value);
	for (int i = 0; i < listed; ++i) {
		std::snprintf(key, sizeof key, "Foundation.%d", i);
		std::snprintf(value, sizeof value, "%d,%d", i % side, i / side);
		art.WriteString(section, key, value);
	}
}

void TestRead()
{
	CCINIClass & art = CCINIClass::INI_Art;
	// An L: three across the top, one below the right end.
	art.WriteString("G1CFLART", "Foundation", "custom");
	art.WriteString("G1CFLART", "Foundation.X", "3");
	art.WriteString("G1CFLART", "Foundation.Y", "2");
	art.WriteString("G1CFLART", "Foundation.0", "0,0");
	art.WriteString("G1CFLART", "Foundation.1", "1,0");
	art.WriteString("G1CFLART", "Foundation.2", "2,0");
	art.WriteString("G1CFLART", "Foundation.3", "2,1");
	art.WriteString("G1CFLART", "FoundationOutline.Length", "3");
	art.WriteString("G1CFLART", "FoundationOutline.0", "-1,-1");
	art.WriteString("G1CFLART", "FoundationOutline.1", "0,-1");
	art.WriteString("G1CFLART", "FoundationOutline.2", "3,2");
	// The type's own section names another shape: that one counts.
	art.WriteString("G1CFOTHER", "Foundation", "2x2");

	BuildingTypeClass & ell = Type("G1CFL", "G1CFLART");
	BuildingTypeClass & other = Type("G1CFOTHER", "G1CFLART");
	BuildingTypeClass & own = Type("G1CFOWN", "G1CFNOART");
	Write_Square(art, "G1CFOWN", 2, 4);
	BuildingTypeClass & big = Type("G1CFBIG", "G1CFBIGART");
	Write_Square(art, "G1CFBIGART", 8, 64);

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	for (BuildingTypeClass * type : {&ell, &other, &own, &big}) {
		Library::Gamma1::Read_Custom_Foundation(type);
	}

	CellStruct const * const cells = ell.FoundationData;
	Check("the footprint's cells, ended", Same(cells[0], 0, 0) && Same(cells[1], 1, 0) && Same(cells[2], 2, 0)
		&& Same(cells[3], 2, 1) && Is_End(cells[4]));
	Check("padded for the preview's 120-cell copy", Is_End(cells[119]));
	CellStruct const * const around = ell.FoundationOutside;
	Check("the outline, ended; the eleventh an end marker", Same(around[0], -1, -1) && Same(around[1], 0, -1)
		&& Same(around[2], 3, 2) && Is_End(around[3]) && Is_End(around[10]));
	Check("its size", ell.GetFoundationWidth() == 3 && ell.GetFoundationHeight(false) == 2);
	ell.Bib = true;
	Check("with the bib, one more row", ell.GetFoundationHeight(true) == 3 && ell.GetFoundationHeight(false) == 2);
	ell.Bib = false;
	CoordStruct size;
	ell.Dimension2(&size);
	Check("Dimension2: its size in leptons", size.X == 3 * 256 && size.Y == 2 * 256);
	Check("not a vehicle", !ell.IsVehicle());

	Check("the type's own section names another shape: not custom", Library::Gamma1::Custom_Width(&other) == 0
		&& other.FoundationData != ell.FoundationData);
	Check("the type's own section says Custom", own.GetFoundationWidth() == 2 && own.GetFoundationHeight(false) == 2
		&& Same(own.FoundationData[3], 1, 1) && Is_End(own.FoundationData[4]));
	Check("49 cells at most", Same(big.FoundationData[48], 0, 6) && Is_End(big.FoundationData[49]));

	// The radar: as gamemd lays out its 3x2 shape (the sixth).
	RadarClass & radar = RadarClass::Instance;
	float const scale = radar.RadarSizeFactor;
	radar.RadarSizeFactor = 2.5f;
	radar.sub_6563B0();
	DynamicVectorClass<Point2D> const * const mine = radar.GetFoundationPixels(&ell);
	DynamicVectorClass<Point2D> const & shape = radar.FoundationTypePixels[5];
	bool same = mine != &shape && mine->Count == shape.Count && shape.Count > 0;
	for (int i = 0; same && i < shape.Count; ++i) {
		same = mine->Items[i].X == shape.Items[i].X && mine->Items[i].Y == shape.Items[i].Y;
	}
	Check("radar: laid out as the shape of its size", same);
	radar.RadarSizeFactor = scale;

	// The map: the cells past the 31 it copies.
	Check("no rest for a small one", Library::Gamma1::Foundation_Rest(nullptr) == nullptr);
	FakeBuilding small;
	small.Type = &ell;
	Check("no rest for 4 cells", Library::Gamma1::Foundation_Rest(&small) == nullptr);
	FakeBuilding huge;
	huge.Type = &big;
	CellStruct const * const rest = Library::Gamma1::Foundation_Rest(&huge);
	Check("the rest from the 32nd cell", rest == big.FoundationData + 31 && Same(rest[0], 7, 3));

	Library::Clear();
	Check("not chosen: the shape's own lists again", ell.FoundationData == BuildingTypeClass::FoundationCells[static_cast<int>(ell.Shape)]
		&& ell.FoundationOutside == BuildingTypeClass::FoundationOutsideCells[static_cast<int>(ell.Shape)]
		&& ell.GetFoundationWidth() != 3);
	Library::Gamma1::Read_Custom_Foundation(&ell);
	Check("not chosen: not read", ell.FoundationData == BuildingTypeClass::FoundationCells[static_cast<int>(ell.Shape)]);
}

void TestMap(World & world)
{
	CCINIClass & art = CCINIClass::INI_Art;
	Write_Square(art, "G1CFSIXART", 6, 36);
	BuildingTypeClass & six = Type("G1CFSIX", "G1CFSIXART");
	six.AllowCellContent = true;
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Read_Custom_Foundation(&six);
	FakeBuilding building;
	building.Type = &six;
	CellStruct const at{2, 2};
	MapClass::Instance.AddContentAt(&at, &building);
	Check("the 32nd cell and on are occupied too", world.At(2 + 1, 2 + 5).FirstObject == &building
		&& world.At(2 + 5, 2 + 5).FirstObject == &building && world.At(2 + 0, 2 + 0).FirstObject == &building);
	MapClass::Instance.RemoveContentAt(&at, &building);
	Check("and left again", world.At(2 + 5, 2 + 5).FirstObject == nullptr && world.At(2, 2).FirstObject == nullptr);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestRead();
	TestMap(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
