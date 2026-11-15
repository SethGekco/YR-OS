// VERIFIES 0x449540
// BuildingClass::ClearFactoryBib (wave 17b, lower range), run by its
// qualified name on the wave 10a ground. The units record what they are
// told to scatter toward (slot 93). Expected values by hand from the
// disassembly.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

struct Scattered : FakeUnit
{
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastScatter = coords;
		LastIgnoreMission = ignoreMission;
		LastIgnoreDestination = ignoreDestination;
	}
	int Scatters = 0;
	CoordStruct LastScatter{-1, -1, -1};
	bool LastIgnoreMission = false;
	bool LastIgnoreDestination = false;
};

CellClass * CellAt(int x, int y)
{
	return MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

void Run()
{
	static BuildingTypeClass type;
	static FakeBuilding building;
	building.Type = &type;
	building.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};
	// Entry 10 is (2, 1): the bib is (6 + 2 - 1, 6 + 1) = (7, 7).
	static CellStruct outside[12] = {{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},
		{2, 1}, {0x7FFF, 0x7FFF}};
	type.FoundationOutside = outside;
	UnitTypeClass unitType("W17LBIB");
	Scattered onBib;
	onBib.Type = &unitType;
	Place(onBib, Centre(7, 7));
	Scattered beside;
	beside.Type = &unitType;
	Place(beside, Centre(8, 7));
	Scattered far;
	far.Type = &unitType;
	Place(far, Centre(9, 7));
	CoordStruct const bibCentre = Centre(7, 7);

	auto ready = [&]() {
		for (int y = 5; y < 10; ++y) {
			for (int x = 5; x < 11; ++x) {
				CellAt(x, y)->FirstObject = nullptr;
			}
		}
		for (Scattered * unit : {&onBib, &beside, &far}) {
			unit->Scatters = 0;
			unit->NextObject = nullptr;
			unit->LastScatter = CoordStruct{-1, -1, -1};
		}
		building.NextObject = nullptr;
		type.WeaponsFactory = true;
	};

	// A unit on the bib (behind the building itself on that cell, which is
	// skipped): it scatters toward (0, 0, 0); a neighbour's toward the
	// bib's centre; one two cells away is left.
	ready();
	CellAt(7, 7)->FirstObject = &building;
	building.NextObject = &onBib;
	CellAt(8, 7)->FirstObject = &beside;
	CellAt(9, 7)->FirstObject = &far;
	Check("cleared", building.BuildingClass::ClearFactoryBib());
	Check("the bib's unit: toward (0, 0, 0), mission and destination ignored", onBib.Scatters == 1
		&& Same(onBib.LastScatter, CoordStruct{0, 0, 0}) && onBib.LastIgnoreMission && onBib.LastIgnoreDestination);
	Check("the neighbour: toward the bib's centre", beside.Scatters == 1 && Same(beside.LastScatter, bibCentre)
		&& beside.LastIgnoreMission && beside.LastIgnoreDestination);
	Check("two cells away: left", far.Scatters == 0);

	// Nothing on the bib (the building alone does not count): false, the
	// neighbours left too.
	ready();
	CellAt(7, 7)->FirstObject = &building;
	CellAt(8, 7)->FirstObject = &beside;
	Check("empty bib: false", !building.BuildingClass::ClearFactoryBib());
	Check("empty bib: nobody moves", beside.Scatters == 0);

	// Not a weapons factory: false.
	ready();
	CellAt(7, 7)->FirstObject = &onBib;
	type.WeaponsFactory = false;
	Check("not a weapons factory: false", !building.BuildingClass::ClearFactoryBib() && onBib.Scatters == 0);

	ready();
	for (Scattered * unit : {&onBib, &beside, &far}) {
		unit->InLimbo = true;
		unit->IsOnMap = false;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // the types die announcing themselves to the rules
	static World w;
	Run();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
