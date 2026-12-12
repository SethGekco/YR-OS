// VERIFIES 0x4135A0 (FootClass::Jumpjet_LocationClear), VERIFIES 0x4E00B0
// (Jumpjet_OccupyCell), VERIFIES 0x4DE710 (RemoveFirstPassenger) and
// VERIFIES 0x4733A0 (PassengersClass::AddPassenger), plus the vtable-only
// SetSpeedPercentage (0x4D3710). Expected states worked out by hand from the
// pseudocode and the disassembly.
#include "fakes.h"

#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
#include <cstdio>
#include "w12a_typerules.h"

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // unit types die announcing themselves to the rules (0x748190)
	static CellClass * cellTable[0x40000] = {};
	MapClass::Instance.Cells.Items = cellTable;
	MapClass::Instance.Cells.Capacity = 0x40000;
	CellClass cellA;
	cellA.MapCoords = CellStruct{3, 4};
	cellTable[4 * 0x200 + 3] = &cellA;

	// Jumpjet_OccupyCell.
	FakeFoot jumpjet;
	FakeFoot other;
	Check("no cell yet", jumpjet.CurrentJumpjetMapCoords.X == 0 && jumpjet.CurrentJumpjetMapCoords.Y == 0
		&& Jumpjet_NoCell.X == 0 && Jumpjet_NoCell.Y == 0);
	jumpjet.Jumpjet_OccupyCell(CellStruct{3, 4});
	Check("from no cell: just recorded", jumpjet.CurrentJumpjetMapCoords.X == 3 && jumpjet.CurrentJumpjetMapCoords.Y == 4
		&& cellA.Jumpjet == nullptr);
	cellA.Jumpjet = &jumpjet;
	jumpjet.Jumpjet_OccupyCell(CellStruct{5, 6});
	Check("moving on releases the old cell", cellA.Jumpjet == nullptr && jumpjet.CurrentJumpjetMapCoords.X == 5
		&& jumpjet.CurrentJumpjetMapCoords.Y == 6);
	cellA.Jumpjet = &other;
	jumpjet.Jumpjet_OccupyCell(CellStruct{3, 4});
	jumpjet.Jumpjet_OccupyCell(CellStruct{7, 7});
	Check("another jumpjet's claim is left alone", cellA.Jumpjet == &other);
	jumpjet.Jumpjet_OccupyCell(CellStruct{3, 4});
	cellA.Jumpjet = &jumpjet;
	jumpjet.Jumpjet_OccupyCell(Jumpjet_NoCell);
	Check("leaving for no cell does not release", cellA.Jumpjet == &jumpjet && jumpjet.CurrentJumpjetMapCoords.X == 0);

	// Jumpjet_LocationClear: true when another jumpjet holds the cell.
	jumpjet.Location = CoordStruct{3 * 256 + 128, 4 * 256 + 128, 0};
	cellA.Jumpjet = nullptr;
	Check("empty cell: false", !jumpjet.Jumpjet_LocationClear());
	cellA.Jumpjet = &jumpjet;
	Check("own claim: false", !jumpjet.Jumpjet_LocationClear());
	cellA.Jumpjet = &other;
	Check("another's claim: true", jumpjet.Jumpjet_LocationClear());

	// SetSpeedPercentage.
	jumpjet.SetSpeedPercentage(0.5);
	Check("half", jumpjet.SpeedPercentage == 0.5);
	jumpjet.SetSpeedPercentage(1.0);
	Check("one", jumpjet.SpeedPercentage == 1.0);
	jumpjet.SetSpeedPercentage(7.0);
	Check("over one: one", jumpjet.SpeedPercentage == 1.0);
	jumpjet.SetSpeedPercentage(0.0);
	Check("zero", jumpjet.SpeedPercentage == 0.0);
	jumpjet.SetSpeedPercentage(0.25);
	jumpjet.SetSpeedPercentage(-2.0);
	Check("negative: zero", jumpjet.SpeedPercentage == 0.0);
	jumpjet.SetSpeedPercentage(0.25);
	jumpjet.SetSpeedPercentage(std::nan(""));
	Check("a NaN: zero", jumpjet.SpeedPercentage == 0.0);

	// RemoveFirstPassenger with a gunner.
	UnitTypeClass type;
	FakeFoot transport;
	transport.TypePtr = &type;
	FakeFoot p1;
	FakeFoot p2;
	p1.NextObject = &p2;
	transport.Passengers.FirstPassenger = &p1;
	transport.Passengers.NumPassengers = 2;
	Check("no Gunner: plain removal", transport.RemoveFirstPassenger() == &p1 && transport.Passengers.NumPassengers == 1
		&& transport.GunnersRemoved == 0);
	Check("the last one too", transport.RemoveFirstPassenger() == &p2 && transport.Passengers.NumPassengers == 0
		&& transport.GunnersRemoved == 0);
	type.Gunner = true;
	p1.NextObject = &p2;
	p2.NextObject = nullptr;
	transport.Passengers.FirstPassenger = &p1;
	transport.Passengers.NumPassengers = 2;
	Check("Gunner, one left: no gunner removal yet", transport.RemoveFirstPassenger() == &p1 && transport.GunnersRemoved == 0);
	Check("Gunner, none left: the gunner goes", transport.RemoveFirstPassenger() == &p2 && transport.GunnersRemoved == 1
		&& transport.LastGunnerRemoved == &p2);
	Check("empty: null, and the gunner goes again", transport.RemoveFirstPassenger() == nullptr && transport.GunnersRemoved == 2
		&& transport.LastGunnerRemoved == nullptr);

	// AddPassenger.
	auto const foot = static_cast<unsigned char>(AbstractFlag::Foot) | static_cast<unsigned char>(AbstractFlag::Object);
	FakeFoot a;
	FakeFoot b;
	FakeFoot c;
	FakeFoot d;
	FakeFoot e;
	FakeObject notAFoot(AbstractType::Terrain);
	a.AbstractFlags = b.AbstractFlags = c.AbstractFlags = d.AbstractFlags = e.AbstractFlags = foot;
	notAFoot.AbstractFlags = static_cast<unsigned char>(AbstractFlag::Object);
	PassengersClass passengers;
	passengers.AddPassenger(nullptr);
	Check("null: nothing", passengers.NumPassengers == 0 && passengers.FirstPassenger == nullptr);
	passengers.AddPassenger(&a);
	Check("first passenger", passengers.FirstPassenger == &a && passengers.NumPassengers == 1 && a.NextObject == nullptr && a.Limbos == 1);
	passengers.AddPassenger(&b);
	Check("pushed in front", passengers.FirstPassenger == &b && b.NextObject == &a && passengers.NumPassengers == 2 && b.Limbos == 1);
	c.NextObject = &d;
	passengers.AddPassenger(&c);
	Check("a chain of feet is hung in front", passengers.FirstPassenger == &c && c.NextObject == &d && d.NextObject == &b
		&& passengers.NumPassengers == 4);
	e.NextObject = &notAFoot;
	passengers.AddPassenger(&e);
	Check("quirk: a chain into a non-foot is dropped", passengers.FirstPassenger == &e && e.NextObject == &c
		&& passengers.NumPassengers == 5);
	// The recount stops at the first non-foot link.
	b.NextObject = &notAFoot;
	notAFoot.NextObject = &a;
	FakeFoot f;
	f.AbstractFlags = foot;
	passengers.AddPassenger(&f);
	Check("the count stops at a non-foot", passengers.NumPassengers == 5 && passengers.FirstPassenger == &f);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
