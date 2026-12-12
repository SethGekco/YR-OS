// VERIFIES 0x5865F0 (MapClass::RevealCheck)
// Expected values by hand, from the pseudocode and the disassembly. Step k
// (0 to 6) looks at the cell k further in X and Y and counts when its
// Level is 2k - 1 to 2k + 1. The radar pixels: with the radar's column
// offset 20, row offset 0 and two pixels per radar coordinate, the cell
// (10 + k, 10 + k) is radar column 20 - (10 + k) + (10 + k) = 20, row
// (10 + k) + (10 + k) = 20 + 2k, two wide and one tall, so pixels
// 2 * 20 - 1 = 39 to 2 * 22 + 1 = 45 (exclusive) by 2 * (20 + 2k) - 1 =
// 39 + 4k to 2 * (21 + 2k) + 1 = 43 + 4k (exclusive): 6 * 4 = 24 pixels a
// cell, the rows of different steps apart. The 16-bit step: 0x7FFA + 6 =
// 0x8000 is -32768 as a short.
#include "fakes.h"

#include "cell/cellclass.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "radar/radarclass.h"
#include "techno/technoclass.h"

#include <cstddef>
#include <cstdio>
#include <memory>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The TechnoClass constructor appends to TechnoClass::Array and nothing
// takes a techno out again: each test drops its own.
struct TechnoArrayGuard
{
	int Count = TechnoClass::Array.Count;
	~TechnoArrayGuard()
	{
		while (TechnoClass::Array.Count > Count) {
			TechnoClass::Array.RemoveItem(TechnoClass::Array.Count - 1);
		}
	}
};

// A 0x40000-entry map with cells only where the test puts them; the cell
// that stands for the ones off the map is put back as it was.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(12)
	{
		OldItems = MapClass::Instance.Cells.Items;
		OldCapacity = MapClass::Instance.Cells.Capacity;
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = OldItems;
		MapClass::Instance.Cells.Capacity = OldCapacity;
		MapClass::InvalidCell.MapCoords = OldInvalidCoords;
		MapClass::InvalidCell.Level = OldInvalidLevel;
		MapClass::InvalidCell.FirstObject = OldInvalidFirst;
	}
	CellClass & Put(short x, short y, char level)
	{
		CellClass & cell = Storage[Used++]; // never more than the twelve made
		cell.MapCoords = CellStruct{x, y};
		cell.Level = level;
		Cells[y * 0x200 + x] = &cell;
		return cell;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
	CellClass ** OldItems;
	int OldCapacity;
	CellStruct OldInvalidCoords = MapClass::InvalidCell.MapCoords;
	char OldInvalidLevel = MapClass::InvalidCell.Level;
	ObjectClass * OldInvalidFirst = MapClass::InvalidCell.FirstObject;
};

// The map object's radar layer with a surface and a bit array of the
// test's, put back at the end.
struct RadarRig
{
	RadarRig() : Screen(256, 256), Bits(static_cast<std::size_t>(256 * 256 / 8 + 1), 0)
	{
		RadarClass & radar = RadarClass::Instance;
		OldSurface = radar.unknown_121C;
		OldBits = radar.unknown_1274;
		OldIncrement = radar.unknown_points_125C.CapacityIncrement;
		OldCount = radar.unknown_points_125C.Count;
		OldWidth = radar.unknown_1240;
		OldHeight = radar.unknown_1244;
		OldFactor = radar.RadarSizeFactor;
		OldColumn = radar.unknown_1490;
		OldRow = radar.unknown_1498;
		OldDirty = radar.unknown_bool_14D9;
		OldVisible = MapClass::Instance.VisibleRect;
		radar.unknown_121C = &Screen;
		radar.unknown_1274 = Bits.data();
		radar.unknown_points_125C.CapacityIncrement = 64;
		radar.unknown_1240 = 100;
		radar.unknown_1244 = 100;
		radar.RadarSizeFactor = 2.0f;
		radar.unknown_1490 = 20;
		radar.unknown_1498 = 0;
		radar.unknown_bool_14D9 = false;
		MapClass::Instance.VisibleRect = RectangleStruct{0, 0, 100, 100};
	}
	~RadarRig()
	{
		RadarClass & radar = RadarClass::Instance;
		radar.unknown_121C = OldSurface;
		radar.unknown_1274 = OldBits;
		radar.unknown_points_125C.Count = OldCount;
		radar.unknown_points_125C.CapacityIncrement = OldIncrement;
		radar.unknown_1240 = OldWidth;
		radar.unknown_1244 = OldHeight;
		radar.RadarSizeFactor = OldFactor;
		radar.unknown_1490 = OldColumn;
		radar.unknown_1498 = OldRow;
		radar.unknown_bool_14D9 = OldDirty;
		MapClass::Instance.VisibleRect = OldVisible;
	}
	int Queued() const { return RadarClass::Instance.unknown_points_125C.Count - OldCount; }
	bool Has(int x, int y) const
	{
		DynamicVectorClass<RadarClass::Pixel> const & points = RadarClass::Instance.unknown_points_125C;
		for (int i = OldCount; i < points.Count; ++i) {
			if (points.Items[i].X == x && points.Items[i].Y == y) {
				return true;
			}
		}
		return false;
	}
	// Whether the pixels of step k's cell (see the top of the file) are queued.
	bool HasStep(int k) const { return Has(40, 40 + 4 * k); }
	BSurface Screen;
	std::vector<unsigned char> Bits;
	Surface * OldSurface;
	unsigned char * OldBits;
	int OldIncrement;
	int OldCount;
	int OldWidth;
	int OldHeight;
	float OldFactor;
	int OldColumn;
	int OldRow;
	bool OldDirty;
	RectangleStruct OldVisible;
};

// A techno that counts who found it.
class Probe : public FakeTechno
{
public:
	bool DiscoveredBy(HouseClass * house) override
	{
		++Heard;
		LastHouse = house;
		return true;
	}
	// At `x`, `y` leptons into the cell.
	void StandIn(CellClass & cell, int x, int y)
	{
		Location = CoordStruct{cell.MapCoords.X * 256 + x, cell.MapCoords.Y * 256 + y, 0};
	}
	bool HeardOnce(HouseClass * house)
	{
		bool const ok = Heard == 1 && LastHouse == house;
		Heard = 0;
		LastHouse = nullptr;
		return ok;
	}
	int Heard = 0;
	HouseClass * LastHouse = nullptr;
};

void TestRevealCheck()
{
	TechnoArrayGuard technos;
	Board board;
	RadarRig radar;
	std::unique_ptr<HouseClass> const house = std::make_unique<HouseClass>();
	MapClass & map = MapClass::Instance;

	// Step 0, levels -1 to 1: an object that is no techno ahead of the
	// techno in the cell's list is passed over.
	CellClass & cell0 = board.Put(10, 10, 0);
	FakeObject crate(AbstractType::Anim);
	Probe probe0;
	probe0.StandIn(cell0, 128, 128);
	cell0.FirstObject = &crate;
	crate.NextObject = &probe0;

	// Step 1, levels 1 to 3: level 0 is too low.
	CellClass & cell1 = board.Put(11, 11, 0);
	Probe probe1;
	probe1.StandIn(cell1, 128, 128);
	cell1.FirstObject = &probe1;

	// Step 2, levels 3 to 5: the top of the window. Of two technos the one
	// nearer the cell's corner hears.
	CellClass & cell2 = board.Put(12, 12, 5);
	Probe farProbe;
	Probe nearProbe;
	farProbe.StandIn(cell2, 200, 200);
	nearProbe.StandIn(cell2, 10, 10);
	cell2.FirstObject = &farProbe;
	farProbe.NextObject = &nearProbe;

	// Step 3, levels 5 to 7: the bottom of the window; a techno on the
	// bridge is not looked for.
	CellClass & cell3 = board.Put(13, 13, 5);
	Probe bridgeProbe;
	bridgeProbe.StandIn(cell3, 128, 128);
	cell3.AltObject = &bridgeProbe;

	// Step 4, levels 7 to 9: level 10 is too high.
	CellClass & cell4 = board.Put(14, 14, 10);
	Probe probe4;
	probe4.StandIn(cell4, 128, 128);
	cell4.FirstObject = &probe4;

	// Step 5, levels 9 to 11: no cell at (15, 15), so the stand-in is
	// looked at, with whatever stands in it.
	Probe strayProbe;
	strayProbe.Location = CoordStruct{128, 128, 0};
	MapClass::InvalidCell.Level = 10;
	MapClass::InvalidCell.FirstObject = &strayProbe;
	MapClass::InvalidCell.MapCoords = CellStruct{-1, -1};

	// Step 6, levels 11 to 13.
	CellClass & cell6 = board.Put(16, 16, 13);
	Probe probe6;
	probe6.StandIn(cell6, 128, 128);
	cell6.FirstObject = &probe6;

	// A seventh step is not taken.
	CellClass & cell7 = board.Put(17, 17, 14);
	Probe probe7;
	probe7.StandIn(cell7, 128, 128);
	cell7.FirstObject = &probe7;

	// Without the radar.
	map.RevealCheck(&cell0, house.get(), false);
	Check("reveal: step 0, past the non-techno", probe0.HeardOnce(house.get()));
	Check("reveal: step 1 too low", probe1.Heard == 0);
	Check("reveal: step 2, the nearer techno only", nearProbe.HeardOnce(house.get()) && farProbe.Heard == 0);
	Check("reveal: step 3, not the bridge's techno", bridgeProbe.Heard == 0);
	Check("reveal: step 4 too high", probe4.Heard == 0);
	Check("reveal: step 5, the stand-in cell", strayProbe.HeardOnce(house.get()));
	Check("reveal: the stand-in got the coordinates", MapClass::InvalidCell.MapCoords.X == 15
		&& MapClass::InvalidCell.MapCoords.Y == 15);
	Check("reveal: step 6", probe6.HeardOnce(house.get()));
	Check("reveal: no step 7", probe7.Heard == 0);
	Check("reveal: the radar is left alone", radar.Queued() == 0 && !RadarClass::Instance.unknown_bool_14D9);

	// With the radar: every cell that counts is refreshed, with or
	// without a techno in it (step 3), the stand-in at its new coordinates.
	MapClass::InvalidCell.MapCoords = CellStruct{-1, -1};
	map.RevealCheck(&cell0, nullptr, true);
	Check("reveal: radar pixel count", radar.Queued() == 5 * 24);
	Check("reveal: radar cells", radar.HasStep(0) && !radar.HasStep(1) && radar.HasStep(2) && radar.HasStep(3)
		&& !radar.HasStep(4) && radar.HasStep(5) && radar.HasStep(6) && !radar.HasStep(7));
	Check("reveal: radar corners of step 0", radar.Has(39, 39) && radar.Has(44, 42) && !radar.Has(38, 39)
		&& !radar.Has(45, 42) && !radar.Has(39, 38));
	Check("reveal: radar flagged", RadarClass::Instance.unknown_bool_14D9);
	Check("reveal: the house is handed on as it is", probe0.HeardOnce(nullptr) && nearProbe.HeardOnce(nullptr)
		&& strayProbe.HeardOnce(nullptr) && probe6.HeardOnce(nullptr));
	Check("reveal: the others still unheard", probe1.Heard == 0 && farProbe.Heard == 0 && bridgeProbe.Heard == 0
		&& probe4.Heard == 0 && probe7.Heard == 0);

	// Started one cell further: the windows move with the steps (cell1 is
	// step 0 now, cell2 step 1 with levels 1 to 3, cell3 step 2, ...).
	map.RevealCheck(&cell1, house.get(), false);
	Check("reveal: from the next cell", probe1.HeardOnce(house.get()) && nearProbe.Heard == 0
		&& strayProbe.Heard == 0 && probe6.Heard == 0 && probe7.Heard == 0 && probe0.Heard == 0);

	// The steps are 16-bit: from X 0x7FFA the last one is at -32768. No
	// cell is there, and the stand-in (level 0, nothing in it) is told so.
	MapClass::InvalidCell.Level = 0;
	MapClass::InvalidCell.FirstObject = nullptr;
	CellClass edge;
	edge.MapCoords = CellStruct{0x7FFA, 3};
	map.RevealCheck(&edge, house.get(), false);
	Check("reveal: the 16-bit step", MapClass::InvalidCell.MapCoords.X == -32768
		&& MapClass::InvalidCell.MapCoords.Y == 9);

	// Unhook the cells before the objects go.
	cell0.FirstObject = nullptr;
	cell1.FirstObject = nullptr;
	cell2.FirstObject = nullptr;
	cell3.AltObject = nullptr;
	cell4.FirstObject = nullptr;
	cell6.FirstObject = nullptr;
	cell7.FirstObject = nullptr;
	crate.NextObject = nullptr;
	farProbe.NextObject = nullptr;
}

} // namespace

int main()
{
	TestRevealCheck();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
