// VERIFIES 0x483480 (CellClass::RevealCellObjects) and VERIFIES 0x47EA90
// (RemoveContent). Expected states worked out by hand from the pseudocode.
#include "fakes.h"

#include "cell/cellclass.h"

#include <cstdio>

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
	CellClass cell;
	cell.MapCoords = CellStruct{3, 4};

	// RevealCellObjects: the ground chain only, each through its Reveal.
	FakeTechno a(AbstractType::Unit);
	FakeTechno b(AbstractType::Unit);
	FakeTechno onBridge(AbstractType::Unit);
	a.NextObject = &b;
	cell.FirstObject = &a;
	cell.AltObject = &onBridge;
	cell.RevealCellObjects();
	Check("both revealed, the bridge's not", a.Uncloaks == 1 && b.Uncloaks == 1 && onBridge.Uncloaks == 0);
	cell.FirstObject = nullptr;
	cell.RevealCellObjects();
	Check("an empty cell", a.Uncloaks == 1);

	// RemoveContent.
	FakeTechno c(AbstractType::Unit);
	a.NextObject = &b;
	b.NextObject = &c;
	c.NextObject = nullptr;
	b.Location = CoordStruct{77, 88, 9};
	cell.FirstObject = &a;
	cell.RemoveContent(&b, false);
	Check("the middle one unlinked", a.NextObject == &c && b.NextObject == nullptr && cell.FirstObject == &a);
	Check("its bits given back under its own position", b.Unmarks == 1 && b.LastUnmarked.X == 77 && b.LastUnmarked.Y == 88
		&& b.LastUnmarked.Z == 9);
	cell.RemoveContent(&a, false);
	Check("the head unlinked", cell.FirstObject == &c && a.NextObject == nullptr && a.Unmarks == 1);
	FakeTechno outsider(AbstractType::Unit);
	outsider.NextObject = &b;
	cell.RemoveContent(&outsider, false);
	Check("an outsider keeps its link but still gives its bits back", outsider.NextObject == &b && outsider.Unmarks == 1
		&& cell.FirstObject == &c);
	cell.RemoveContent(nullptr, false);
	Check("null: nothing", cell.FirstObject == &c);

	// Infantry and moving feet give nothing back.
	FakeTechno soldier(AbstractType::Infantry);
	cell.FirstObject = &soldier;
	cell.RemoveContent(&soldier, false);
	Check("infantry: unlinked, no bits", cell.FirstObject == nullptr && soldier.Unmarks == 0);
	FakeFoot moving;
	moving.FrozenStill = false; // the constructor (0x4D31E0) leaves a new foot frozen still
	cell.FirstObject = &moving;
	cell.RemoveContent(&moving, false);
	Check("a moving foot: no bits", cell.FirstObject == nullptr && moving.Unmarks == 0);
	moving.FrozenStill = true;
	moving.Location = CoordStruct{1, 2, 3};
	cell.FirstObject = &moving;
	cell.RemoveContent(&moving, false);
	Check("a still foot: its bits", moving.Unmarks == 1 && moving.LastUnmarked.X == 1 && moving.LastUnmarked.Z == 3);

	// A building gives back the bits of this cell's centre.
	FakeBuilding building;
	building.Location = CoordStruct{5000, 6000, 7};
	cell.AltObject = &building;
	cell.RemoveContent(&building, true);
	Check("a building on the bridge chain", cell.AltObject == nullptr && building.Unmarks == 1
		&& building.LastUnmarked.X == 3 * 256 + 128 && building.LastUnmarked.Y == 4 * 256 + 128 && building.LastUnmarked.Z == 0);
	Check("the ground chain was not touched", cell.FirstObject == nullptr);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
