// The movement zone two kinds of mover share (wave 11b, middle range).
// VERIFIES 0x5889F0 (MapClass::SharedMovementZone)
//
// Expected values by hand from the disassembly and the executable's table
// at 0x82A594 (MovementAdjustArray; its rows are checked here too).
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

MovementZone Shared(MovementZone a, MovementZone b)
{
	return MapClass::SharedMovementZone(a, b);
}

void Test()
{
	// The rows the cases below read, as the executable has them.
	int const normal[8] = {1, 2, 2, 2, 2, 2, 2, 3};
	int const water[8] = {2, 2, 2, 2, 1, 2, 2, 3};
	int const fly[8] = {1, 1, 1, 1, 1, 1, 1, 3};
	bool rows = true;
	for (int i = 0; i < 8; ++i) {
		rows = rows && MapClass::MovementAdjustArray[0][i] == normal[i] && MapClass::MovementAdjustArray[10][i] == water[i]
			&& MapClass::MovementAdjustArray[9][i] == fly[i];
	}
	Check("table: the rows", rows && MapClass::MovementAdjustArray[2][2] == 1 && MapClass::MovementAdjustArray[12][2] == 1
		&& MapClass::MovementAdjustArray[12][3] == 2);

	using MZ = MovementZone;
	// The same zone twice: itself when no earlier zone does as well.
	Check("same: Normal", Shared(MZ::Normal, MZ::Normal) == MZ::Normal);
	Check("same: Fly (seven columns)", Shared(MZ::Fly, MZ::Fly) == MZ::Fly);
	Check("same: Water", Shared(MZ::Water, MZ::Water) == MZ::Water);
	// Destroyer and CrusherAll have the same row; the first wins, so a
	// CrusherAll pair shares Destroyer.
	Check("same: Destroyer", Shared(MZ::Destroyer, MZ::Destroyer) == MZ::Destroyer);
	Check("same: CrusherAll answers Destroyer", Shared(MZ::CrusherAll, MZ::CrusherAll) == MZ::Destroyer);

	// Mixed pairs.
	Check("Crusher + Infantry: Normal", Shared(MZ::Crusher, MZ::Infantry) == MZ::Normal);
	Check("AmphibiousCrusher + Destroyer: Crusher", Shared(MZ::AmphibiousCrusher, MZ::Destroyer) == MZ::Crusher);
	Check("Amphibious + Water: Water", Shared(MZ::Amphibious, MZ::Water) == MZ::Water);
	Check("either order", Shared(MZ::Water, MZ::Amphibious) == MZ::Water
		&& Shared(MZ::Destroyer, MZ::AmphibiousCrusher) == MZ::Crusher);
	Check("Fly + Normal: Normal", Shared(MZ::Fly, MZ::Normal) == MZ::Normal);
	// Nothing both pass: none.
	Check("Water + Normal: none", Shared(MZ::Water, MZ::Normal) == MZ::None);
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
