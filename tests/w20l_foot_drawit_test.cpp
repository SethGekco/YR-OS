// FootClass::DrawIt (slot 69, wave 20b, lower range): the executable's
// body is `ret 8` (0x4DB250, by hand from the disassembly); called by its
// qualified name it changes nothing of the foot.
#include "fakes.h"
#include "w10a_world.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

int main()
{
	World * const world = new World; // never deleted
	(void)world;
	FakeFoot * const foot = new FakeFoot; // never deleted
	foot->Location = CoordStruct{1, 2, 3};
	foot->Health = 77;
	Point2D const where{10, 20};
	RectangleStruct const bounds{0, 0, 640, 400};
	unsigned char before[sizeof(FootClass)];
	std::memcpy(before, static_cast<void *>(static_cast<FootClass *>(foot)), sizeof before);
	foot->FootClass::DrawIt(&where, &bounds);
	// VERIFIES 0x4DB250
	Check("DrawIt: nothing of the foot changes",
		std::memcmp(before, static_cast<void *>(static_cast<FootClass *>(foot)), sizeof before) == 0);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
