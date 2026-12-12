// Library Alpha 4's warhead changes (RockPatch 1.07, tags_whs.htm), as
// src/library/alpha4warheads.cpp models them, on the wave 10a world:
// EMEffect warheads make gamemd's own EMPulseClass in place of their
// damage, and CellSpread reaches rings up to 100.
#include "w10a_world.h"

#include "empulse/empulseclass.h"
#include "library/alpha4.h"
#include "library/library.h"
#include "map/cellspread.h"
#include "types/warheadtypeclass.h"

#include <cstdlib>
#include <set>
#include <utility>

using namespace W10a;

namespace {

void TestPulse(World & world)
{
	world.Reset();
	Unsorted::CurrentFrame = 300;
	static WarheadTypeClass * const emp = WarheadTypeClass::FindOrAllocate("A4EMPWH");
	static WarheadTypeClass * const plain = WarheadTypeClass::FindOrAllocate("A4HEWH");
	emp->EMEffect = true;
	emp->CellSpread = 3.7f;
	CoordStruct const blast{6 * 256 + 100, 7 * 256 + 20, 0};
	int const before = EMPulseClass::Array.Count;

	Library::Clear();
	Library::Select(Library::Id::Alpha3);
	Check("alpha3: the damage, no pulse", !Library::Alpha4::Pulse(emp, blast, 150, nullptr)
		&& EMPulseClass::Array.Count == before);

	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Check("alpha4, no EMEffect: the damage", !Library::Alpha4::Pulse(plain, blast, 150, nullptr)
		&& EMPulseClass::Array.Count == before);
	Check("alpha4, EMEffect: a pulse in place of the damage", Library::Alpha4::Pulse(emp, blast, 150, nullptr));
	Check("one pulse more", EMPulseClass::Array.Count == before + 1);
	if (EMPulseClass::Array.Count == before + 1) {
		EMPulseClass * const pulse = EMPulseClass::Array.Items[before];
		Check("on the blast's cell", pulse->BaseCoords.X == 6 && pulse->BaseCoords.Y == 7);
		CheckIs("its spread: CellSpread truncated", pulse->Spread, 3);
		CheckIs("its duration: the damage", pulse->Duration, 150);
		CheckIs("made now", pulse->CreationTime, 300);
		delete pulse;
	}
	Check("the pulse gone", EMPulseClass::Array.Count == before);
	Library::Clear();
}

int Ring_Of(int x, int y)
{
	int const a = std::abs(x);
	int const b = std::abs(y);
	return (2 * (a > b ? a : b) + (a > b ? b : a)) / 2;
}

void TestSpread()
{
	int count = 0;
	CellStruct const * cells = nullptr;
	Library::Clear();
	Library::Select(Library::Id::Alpha3);
	Check("alpha3: gamemd's table for ring 12", !Library::Alpha4::Spread_Cells(12, &count, &cells));

	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Check("alpha4: gamemd's table to ring 11", !Library::Alpha4::Spread_Cells(11, &count, &cells));
	Check("alpha4: ring 12 wide", Library::Alpha4::Spread_Cells(12, &count, &cells) && cells != nullptr);
	// 369 of gamemd's (one cell twice), then 65: the 433 cells of ring 12
	// or less but for the 368 distinct ones gamemd has.
	CheckIs("ring 12: 434 cells", count, 434);
	bool same = true;
	for (int i = 0; i < CellSpread::NumCells[11]; ++i) {
		same = same && cells[i].X == Unsorted::CellSpreadTable[i].X && cells[i].Y == Unsorted::CellSpreadTable[i].Y;
	}
	Check("gamemd's 369 first, in its order", same);
	std::set<std::pair<int, int>> seen;
	bool rule = true;
	for (int i = 0; i < count; ++i) {
		seen.insert({cells[i].X, cells[i].Y});
		rule = rule && Ring_Of(cells[i].X, cells[i].Y) <= 12;
	}
	Check("ring 12: every cell of the rule, once (gamemd's double kept)", seen.size() == 433 && rule);
	Check("the cells gamemd's ring 11 lacks are in ring 12", seen.count({2, 10}) == 1 && seen.count({-3, -10}) == 1
		&& seen.count({3, -11}) == 1);
	CellStruct const first = cells[369];
	Check("ring 12 from the top row, from the left", first.Y == -12 && first.X == -1);

	Check("ring 13", Library::Alpha4::Spread_Cells(13, &count, &cells) && count == 506);
	Check("ring 100: 27,070 cells", Library::Alpha4::Spread_Cells(100, &count, &cells) && count == 27070);
	bool ordered = true;
	for (int i = 434; i < count; ++i) {
		int const ring = Ring_Of(cells[i].X, cells[i].Y);
		ordered = ordered && ring >= 13 && ring >= Ring_Of(cells[i - 1].X, cells[i - 1].Y);
	}
	Check("rings 13 to 100 ring by ring", ordered);
	Check("a wider ring takes 100", Library::Alpha4::Spread_Cells(250, &count, &cells) && count == 27070);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestPulse(world);
	TestSpread();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
