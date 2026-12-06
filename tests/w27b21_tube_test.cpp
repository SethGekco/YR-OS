// Wave 27, batch 21: the tube's destructor and the tubes checked against
// the map, on the wave 10a world. Expected values by hand from the
// disassembly:
//  - ~TubeClass (0x7280D0): the tube announced (0x7258D0); the map cell at
//    EnterCell (+0x24; 0x5657A0) loses its TubeIndex (+0x116, -1) only when
//    that index (sign-extended) equals the tube's place in Array (an
//    inline search, -1 when absent); then Array's slot 4 finds the tube
//    and the items after it move down; AbstractClass's destructor last;
//  - Validate_All (0x728200): the count read once into a local; for each
//    i, Items[i] (read again), its entrance cell; when the cell is not a
//    tunnel (Tile_Is_Tunnel 0x484AB0: TubeIndex in 0 .. ArrayCount - 1, read
//    now, and Land Tunnel) the tube is deleted (slot 8 with 1), the count
//    and i go down by one and the cell's TubeIndex becomes -1; otherwise
//    the cell takes the next number from 0. So a later tube whose cell
//    still holds an index at or past the shrunk count is deleted too.
// VERIFIES 0x7280D0
// VERIFIES 0x728200
#include "w10a_world.h"

#include "tube/tubeclass.h"

#include <string>

using namespace W10a;

namespace {

void Expect(std::string const & what, bool ok)
{
	Check(what.c_str(), ok);
}

TubeClass * Make(int x, int y)
{
	CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
	return new TubeClass(&cell, 2);
}

void Clear()
{
	while (TubeClass::ArrayCount > 0) {
		delete TubeClass::ArrayItems[TubeClass::ArrayCount - 1];
	}
}

void TestDestructor(World & world)
{
	world.Reset();
	TubeClass * const a = Make(5, 5);
	TubeClass * const b = Make(6, 5);
	TubeClass * const c = Make(7, 5);
	Expect("made: numbered", TubeClass::ArrayCount == 3 && world.At(5, 5).TubeIndex == 0 && world.At(6, 5).TubeIndex == 1
		&& world.At(7, 5).TubeIndex == 2);
	delete b;
	Expect("dtor: its cell cleared", world.At(6, 5).TubeIndex == -1);
	Expect("dtor: the rest move down", TubeClass::ArrayCount == 2 && TubeClass::ArrayItems[0] == a && TubeClass::ArrayItems[1] == c);
	Expect("dtor: the others' cells as they were", world.At(5, 5).TubeIndex == 0 && world.At(7, 5).TubeIndex == 2);
	// c is now at 1, its cell still says 2: not cleared.
	delete c;
	Expect("dtor: a stale index is kept", world.At(7, 5).TubeIndex == 2 && TubeClass::ArrayCount == 1);
	// An index other than the tube's place: kept.
	world.At(5, 5).TubeIndex = 7;
	delete a;
	Expect("dtor: another index kept", world.At(5, 5).TubeIndex == 7 && TubeClass::ArrayCount == 0);
	// A tube no longer listed searches to -1: its cell's 0 is kept.
	TubeClass * const d = Make(8, 5);
	TubeClass::Array.RemoveItem(0);
	world.At(8, 5).TubeIndex = 0;
	delete d;
	Expect("dtor: unlisted, the cell's 0 kept", world.At(8, 5).TubeIndex == 0 && TubeClass::ArrayCount == 0);
	world.Reset();
}

void TestValidateAll(World & world)
{
	world.Reset();
	// Nothing to check: nothing happens.
	TubeClass::Validate_All();
	Expect("validate: empty", TubeClass::ArrayCount == 0);

	// Three tunnels: kept, numbered 0, 1, 2.
	TubeClass * const a = Make(5, 5);
	TubeClass * const b = Make(6, 5);
	TubeClass * const c = Make(7, 5);
	for (int x = 5; x <= 7; ++x) {
		world.At(x, 5).Land = LandType::Tunnel;
	}
	// Swapped numbers are put right in Array's order.
	world.At(5, 5).TubeIndex = 1;
	world.At(6, 5).TubeIndex = 0;
	TubeClass::Validate_All();
	Expect("validate: all kept", TubeClass::ArrayCount == 3 && TubeClass::ArrayItems[0] == a && TubeClass::ArrayItems[1] == b
		&& TubeClass::ArrayItems[2] == c);
	Expect("validate: renumbered", world.At(5, 5).TubeIndex == 0 && world.At(6, 5).TubeIndex == 1 && world.At(7, 5).TubeIndex == 2);

	// The first cell is no tunnel: its tube goes; the second is numbered 0;
	// the third's cell still says 2, at the shrunk count: it goes too.
	world.At(5, 5).Land = LandType::Clear;
	TubeClass::Validate_All();
	Expect("validate: two deleted", TubeClass::ArrayCount == 1 && TubeClass::ArrayItems[0] == b);
	Expect("validate: the cells", world.At(5, 5).TubeIndex == -1 && world.At(6, 5).TubeIndex == 0
		&& world.At(7, 5).TubeIndex == -1);
	Clear();

	// The last tube's cell is no tunnel: the loop ends with it.
	world.Reset();
	TubeClass * const e = Make(5, 6);
	TubeClass * const f = Make(6, 6);
	world.At(5, 6).Land = LandType::Tunnel;
	TubeClass::Validate_All();
	Expect("validate: the last deleted", TubeClass::ArrayCount == 1 && TubeClass::ArrayItems[0] == e
		&& world.At(5, 6).TubeIndex == 0 && world.At(6, 6).TubeIndex == -1);
	static_cast<void>(f);
	Clear();
	world.Reset();
}

} // namespace

int main()
{
	World world;
	TestDestructor(world);
	TestValidateAll(world);
	if (failures == 0) {
		std::printf("w27b21 tube: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
