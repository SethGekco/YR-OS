// The low bridges' end and head cells (wave 11b, middle range).
// VERIFIES 0x574600 (MapClass::IsBridgeEndCell)
// VERIFIES 0x5746C0 (MapClass::IsBridgeStartCell)
//
// Expected values by hand from the disassembly. The bridge tile numbers
// are set to distinct test values and put back.
#include "cell/cellclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

using Tiles = IsometricTileTypeClass;

struct SavedTiles
{
	int Values[10] = {Tiles::BridgeBottomRight1, Tiles::BridgeBottomRight2, Tiles::BridgeBottomLeft1,
		Tiles::BridgeBottomLeft2, Tiles::BridgeTopRight1, Tiles::BridgeTopRight2, Tiles::BridgeTopLeft1,
		Tiles::BridgeTopLeft2, Tiles::BridgeMiddle1, Tiles::BridgeMiddle2};
	~SavedTiles()
	{
		Tiles::BridgeBottomRight1 = Values[0];
		Tiles::BridgeBottomRight2 = Values[1];
		Tiles::BridgeBottomLeft1 = Values[2];
		Tiles::BridgeBottomLeft2 = Values[3];
		Tiles::BridgeTopRight1 = Values[4];
		Tiles::BridgeTopRight2 = Values[5];
		Tiles::BridgeTopLeft1 = Values[6];
		Tiles::BridgeTopLeft2 = Values[7];
		Tiles::BridgeMiddle1 = Values[8];
		Tiles::BridgeMiddle2 = Values[9];
	}
};

CellClass & Cell(int number)
{
	static CellClass cell;
	cell.SubTileIndex = static_cast<char>(number); // +0x11A, the cell's number within its tile
	return cell;
}

bool End(int tile, int direction, int number)
{
	return MapClass::IsBridgeEndCell(tile, direction, &Cell(number));
}

bool Start(int tile, int number)
{
	return MapClass::IsBridgeStartCell(tile, &Cell(number));
}

void Test()
{
	SavedTiles saved;
	Tiles::BridgeBottomRight1 = 101;
	Tiles::BridgeBottomRight2 = 102;
	Tiles::BridgeBottomLeft1 = 103;
	Tiles::BridgeBottomLeft2 = 104;
	Tiles::BridgeTopRight1 = 105;
	Tiles::BridgeTopRight2 = 106;
	Tiles::BridgeTopLeft1 = 107;
	Tiles::BridgeTopLeft2 = 108;
	Tiles::BridgeMiddle1 = 200;
	Tiles::BridgeMiddle2 = 300;

	// Direction 2: the bottom-right ends and the first middles, at cell 4.
	Check("end 2: bottom right, cell 4", End(101, 2, 4) && End(102, 2, 4));
	Check("end 2: other cells refused", !End(101, 2, 2) && !End(102, 2, 12) && !End(101, 2, 0));
	Check("end 2: middles 1, all four", End(200, 2, 4) && End(201, 2, 4) && End(202, 2, 4) && End(203, 2, 4));
	Check("end 2: past the four", !End(199, 2, 4) && !End(204, 2, 4));
	Check("end 2: not the other side's tiles", !End(103, 2, 4) && !End(300, 2, 4) && !End(300, 2, 2) && !End(105, 2, 4));
	Check("end 2: middle 1 at cell 2", !End(200, 2, 2));

	// Direction 4: the bottom-left ends and the second middles, at cell 2.
	Check("end 4: bottom left, cell 2", End(103, 4, 2) && End(104, 4, 2));
	Check("end 4: other cells refused", !End(103, 4, 4) && !End(104, 4, 8));
	Check("end 4: middles 2, all four", End(300, 4, 2) && End(301, 4, 2) && End(302, 4, 2) && End(303, 4, 2));
	Check("end 4: past the four", !End(299, 4, 2) && !End(304, 4, 2));
	Check("end 4: not the other side's tiles", !End(101, 4, 2) && !End(200, 4, 2) && !End(200, 4, 4));

	// Any other direction: never.
	Check("end: other directions", !End(101, 0, 4) && !End(103, 6, 2) && !End(200, 3, 4) && !End(300, -2, 2)
		&& !End(101, 1, 4));

	// The heads.
	Check("start: top right at cell 12", Start(105, 12) && Start(106, 12) && !Start(105, 4) && !Start(106, 8));
	Check("start: middles 1 at cell 4", Start(200, 4) && Start(201, 4) && Start(202, 4) && Start(203, 4)
		&& !Start(204, 4) && !Start(200, 12));
	Check("start: top left at cell 8", Start(107, 8) && Start(108, 8) && !Start(107, 12) && !Start(108, 2));
	Check("start: middles 2 at cell 2", Start(300, 2) && Start(301, 2) && Start(302, 2) && Start(303, 2)
		&& !Start(304, 2) && !Start(300, 4));
	Check("start: the ends are not heads", !Start(101, 4) && !Start(103, 2) && !Start(102, 12));

	// A tile number shared by two kinds answers for both cells.
	Tiles::BridgeTopLeft1 = 105;
	Check("start: shared number", Start(105, 12) && Start(105, 8) && !Start(105, 2));
}

} // namespace

int main()
{
	Test();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
