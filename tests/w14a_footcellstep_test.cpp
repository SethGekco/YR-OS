// FootClass slot 108 (vt_entry_1B0), the level check of a step from one
// cell into the next, run by its qualified name on the wave 10a ground
// (the cell behind the destination is looked up there when no source is
// given). Expected values by hand from the disassembly.
// VERIFIES 0x4D9C60
#include "w12n_common.h"

#include "runtime/fixes.h"

#include <cstdio>

using namespace W12n;

namespace {

World * world = nullptr;

unsigned const Head = static_cast<unsigned>(CellFlag::BridgeHead);   // 0x100
unsigned const Extra = static_cast<unsigned>(CellFlag::Unknown_200); // 0x200

struct Step
{
	int Answer;
	int Level;
	bool Flag;
};

Step Ask(FakeUnit const & unit, CellClass * destination, FacingType facing, int level, CellClass * source)
{
	Step s{0, level, false};
	s.Answer = unit.FootClass::vt_entry_1B0(destination, facing, &s.Level, &s.Flag, source);
	return s;
}

void TestFacingNone(FakeUnit const & unit)
{
	CellClass & d = world->At(5, 5);
	d.Level = 2;
	d.Flags = Head;
	Step s = Ask(unit, &d, static_cast<FacingType>(-1), -1, nullptr);
	Check("facing -1: bridge head fills the level", s.Answer == 0 && s.Level == 6 && !s.Flag);
	s = Ask(unit, &d, static_cast<FacingType>(-1), 3, nullptr);
	Check("facing -1: a known level stays", s.Answer == 0 && s.Level == 3);
	d.Flags = 0;
	s = Ask(unit, &d, static_cast<FacingType>(-1), -1, &world->At(4, 4));
	Check("facing -1: no head, no level", s.Answer == 0 && s.Level == -1);
	world->Reset();
}

void TestNullCells(FakeUnit const & unit)
{
	if constexpr (Fixes::Enabled) {
		// FIX FootStepNoCell: the executable reads the null destination.
		Step s = Ask(unit, nullptr, FacingType::North, -1, &world->At(5, 5));
		Check("null destination answers 0", s.Answer == 0 && s.Level == -1);
	} else {
		(void)unit;
	}
}

void TestBehind(FakeUnit const & unit)
{
	// Facing east: the cell behind (5, 5) is (4, 5). The destination is
	// at level 1, the level given 0: one level, the lower cell (the
	// source) must slope.
	CellClass & d = world->At(5, 5);
	d.Level = 1;
	Step s = Ask(unit, &d, FacingType::East, 0, nullptr);
	Check("behind: flat source one below answers 7", s.Answer == 7);
	world->At(4, 5).SlopeIndex = 3;
	s = Ask(unit, &d, FacingType::East, 0, nullptr);
	Check("behind: sloped (4, 5) answers 0", s.Answer == 0);
	// Facing north: the cell behind is (5, 6), flat.
	s = Ask(unit, &d, FacingType::North, 0, nullptr);
	Check("behind: north looks at (5, 6)", s.Answer == 7);
	world->Reset();
}

void TestSourceHead(FakeUnit const & unit)
{
	CellClass & d = world->At(5, 5);
	CellClass & src = world->At(4, 5);
	src.Flags = Head;
	src.Level = 2;
	d.Level = 2;
	// The source's head fills the level; a destination without 0x200 is
	// refused at once.
	Step s = Ask(unit, &d, FacingType::East, -1, &src);
	Check("source head: level filled, no 0x200 answers 7", s.Answer == 7 && s.Level == 6);
	// With 0x200 the levels compare (2 against 2): the filled level is
	// not the destination's.
	d.Flags = Extra;
	s = Ask(unit, &d, FacingType::East, -1, &src);
	Check("source head: same level, other known level answers 7", s.Answer == 7 && s.Level == 6);
	// Both heads with 0x200: 0.
	d.Flags = Head | Extra;
	s = Ask(unit, &d, FacingType::East, -1, &src);
	Check("source head: both heads answer 0", s.Answer == 0 && s.Level == 6);
	// A known level equal to the destination's: 0.
	d.Flags = 0;
	s = Ask(unit, &d, FacingType::East, 2, &src);
	Check("source head: known level matches answers 0", s.Answer == 0 && s.Level == 2);
	world->Reset();
}

void TestLevels(FakeUnit const & unit)
{
	CellClass & d = world->At(5, 5);
	CellClass & src = world->At(4, 5);
	d.Level = 2;
	// The level given equals the destination's: 0.
	Check("same: equal level answers 0", Ask(unit, &d, FacingType::East, 2, &src).Answer == 0);
	// The level given (3) one above the destination's: the destination
	// is the lower cell and must slope.
	Check("one: flat destination answers 7", Ask(unit, &d, FacingType::East, 3, &src).Answer == 7);
	d.SlopeIndex = 5;
	Check("one: sloped destination answers 0", Ask(unit, &d, FacingType::East, 3, &src).Answer == 0);
	d.SlopeIndex = 0;
	// Two apart, and three (the level unknown, -1, against 2): 7.
	Check("two apart answers 7", Ask(unit, &d, FacingType::East, 4, &src).Answer == 7);
	Check("three apart answers 7", Ask(unit, &d, FacingType::East, -1, &src).Answer == 7);
	world->Reset();
}

void TestBridgeLevels(FakeUnit const & unit)
{
	CellClass & d = world->At(5, 5);
	CellClass & src = world->At(4, 5);

	// Down from a bridge: the source head four above the destination; the
	// destination must be a head with 0x200, then the flag is set.
	src.Flags = Head;
	src.Level = 4;
	d.Level = 0;
	Step s = Ask(unit, &d, FacingType::East, 8, &src);
	Check("down: plain destination answers 7", s.Answer == 7 && !s.Flag);
	d.Flags = Head;
	s = Ask(unit, &d, FacingType::East, 8, &src);
	Check("down: head without 0x200 answers 7", s.Answer == 7 && !s.Flag);
	d.Flags = Head | Extra;
	s = Ask(unit, &d, FacingType::East, 8, &src);
	Check("down: head with 0x200 sets the flag", s.Answer == 0 && s.Flag);

	// Four apart by the given level, the source itself at another level:
	// 0, the flag untouched.
	src.Flags = 0;
	src.Level = 1;
	s = Ask(unit, &d, FacingType::East, 4, &src);
	Check("four by level: answers 0", s.Answer == 0 && !s.Flag);

	// Up onto a bridge: the source head four below the destination; the
	// level must be the destination's.
	world->Reset();
	src.Flags = Head;
	src.Level = 0;
	d.Level = 4;
	s = Ask(unit, &d, FacingType::East, 4, &src);
	Check("up: level at the destination answers 0", s.Answer == 0 && !s.Flag);
	s = Ask(unit, &d, FacingType::East, 5, &src);
	Check("up: other level answers 7", s.Answer == 7);
	// The level unknown: filled from the head (0 + 4), then the
	// destination needs 0x200.
	s = Ask(unit, &d, FacingType::East, -1, &src);
	Check("up: unknown level, no 0x200 answers 7", s.Answer == 7 && s.Level == 4);
	d.Flags = Extra;
	s = Ask(unit, &d, FacingType::East, -1, &src);
	Check("up: unknown level, 0x200 answers 0", s.Answer == 0 && s.Level == 4);
	// Without a head the source's level does not count: the given level
	// 0 is four below, and the source is not four below.
	src.Flags = 0;
	src.Level = 3;
	s = Ask(unit, &d, FacingType::East, 0, &src);
	Check("up: no head, level four below answers 0", s.Answer == 0);
	// The source four below without a head: refused.
	src.Level = 0;
	s = Ask(unit, &d, FacingType::East, 0, &src);
	Check("up: source four below without a head answers 7", s.Answer == 7);
	world->Reset();
}

} // namespace

int main()
{
	static World w;
	world = &w;
	{
		UnitTypeClass type;
		FakeUnit unit;
		unit.Type = &type;
		TestFacingNone(unit);
		TestNullCells(unit);
		TestBehind(unit);
		TestSourceHead(unit);
		TestLevels(unit);
		TestBridgeLevels(unit);
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
