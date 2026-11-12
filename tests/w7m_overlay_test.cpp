// VERIFIES 0x5FDCC0 (OverlayClass::GetDrawOffset)
// Expected values by hand, from the disassembly: 0 or -12, less one for
// Railroad land (9), less one for index 0x7E.
#include "fakes.h"

#include "cell/cellclass.h"
#include "overlay/overlayclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "w12a_typerules.h"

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

// The offset of type `index`, with the answer checked to be the result.
int OffsetY(int index)
{
	Point2D result{77, 77};
	Point2D * const answer = OverlayClass::GetDrawOffset(&result, index);
	Check("the answer is the result, X is 0", answer == &result && result.X == 0);
	return result.Y;
}

void TestGetDrawOffset()
{
	// 0x80 types, each listed at its own index and ordinary to begin with.
	std::vector<std::unique_ptr<OverlayTypeClass>> types;
	int const countBefore = OverlayTypeClass::Array.Count;
	for (int i = 0; i < 0x80; ++i) {
		types.push_back(std::make_unique<OverlayTypeClass>());
		types.back()->ArrayIndex = countBefore + i;
		OverlayTypeClass::Array.AddItem(types.back().get());
	}
	Check("the list was empty", countBefore == 0);

	Check("an ordinary type: 0", OffsetY(3) == 0);
	types[4]->Tiberium = true;
	Check("Tiberium: -12", OffsetY(4) == -12);
	types[5]->Wall = true;
	Check("a wall: -12", OffsetY(5) == -12);
	types[6]->Crate = true;
	Check("a crate: -12", OffsetY(6) == -12);
	types[7]->CrateTrigger = true;
	Check("a crate trigger alone: 0", OffsetY(7) == 0);
	types[8]->Tiberium = true;
	types[8]->Wall = true;
	types[8]->Crate = true;
	Check("all three: still -12", OffsetY(8) == -12);

	// Railroad land: one more, with or without the twelve.
	types[9]->Land = LandType::Railroad;
	Check("railroad: -1", OffsetY(9) == -1);
	types[10]->Land = LandType::Railroad;
	types[10]->Wall = true;
	Check("a railroad wall: -13", OffsetY(10) == -13);
	types[11]->Land = LandType::Road;
	Check("a road: 0", OffsetY(11) == 0);
	types[12]->Land = LandType::Tunnel;
	Check("a tunnel: 0", OffsetY(12) == 0);

	// Index 0x7E: the type's own index gives the twelve, the argument one
	// more.
	Check("type 0x7E at its place: -13", OffsetY(0x7E) == -13);
	types[0x7E]->Land = LandType::Railroad;
	Check("type 0x7E on railroad: -14", OffsetY(0x7E) == -14);
	types[0x7E]->Land = LandType::Clear;
	types[0x7E]->ArrayIndex = 5; // listed at 0x7E under another number
	Check("the argument alone: -1", OffsetY(0x7E) == -1);
	types[0x7D]->ArrayIndex = 0x7E; // listed elsewhere under number 0x7E
	Check("the type's number alone: -12", OffsetY(0x7D) == -12);
	Check("the next one: 0", OffsetY(0x7F) == 0);

	OverlayTypeClass::Array.Clear();
}

} // namespace

int main()
{
	RulesToTheEnd(); // the overlay types' destructors tell the rules (w12a_typerules.h)
	TestGetDrawOffset();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
