// Dial8Class's constructor and direction (wave 27b, batch 10). Expected
// values from a small Python model of the disassembly (/tmp/w27b10_dial8.py
// at the time of writing):
// - the constructor (0x4A53B0): ControlClass's (0x48E520) with flags 7,
//   sticky; the centre X + Width / 2, Y + Height / 2 (cdq, sub, sar:
//   toward zero); the direction stored and its facing (the low byte made
//   the high byte of a word, >> 12, + 1, >> 1, & 7) as Facing and
//   ShownFacing; the dots at Height * 8 / 2 / 10, Width * 56 / 2 / 100,
//   Height * 56 / 2 / 100 and Width * 8 / 2 / 10 from the centre (north
//   first, clockwise), the needle's ends with 6 and 42 in place of 8 and
//   56 (each division toward zero, the halving first);
// - Get_Direction (0x4A5950): the stored dword;
// - Set_Direction (0x4A5960): the dword stored, its facing both facings,
//   then slot 18 (MarkRedraw, +0x48).
// VERIFIES 0x4A53B0
// VERIFIES 0x4A5950
// VERIFIES 0x4A5960
#include "ui/dial8class.h"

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

// A dial whose MarkRedraw (slot 18) is counted.
class Probe : public Dial8Class
{
public:
	using Dial8Class::Dial8Class;
	void MarkRedraw() override { ++Redraws; }
	int Redraws = 0;
};

struct P
{
	int X;
	int Y;
};

bool Points(Point2D const (&got)[8], P const (&want)[8])
{
	for (int i = 0; i < 8; ++i) {
		if (got[i].X != want[i].X || got[i].Y != want[i].Y) {
			std::printf("  point %d: %d,%d want %d,%d\n", i, got[i].X, got[i].Y, want[i].X, want[i].Y);
			return false;
		}
	}
	return true;
}

void TestConstructor()
{
	Dial8Class dial(9, 10, 20, 41, 33, 0x40);
	Check("ctor: the control", dial.ID == 9 && dial.X == 10 && dial.Y == 20 && dial.Width == 41 && dial.Height == 33
		&& dial.Flags == 7 && dial.IsSticky && dial.SendTo == nullptr);
	Check("ctor: the centre", dial.Centre.X == 30 && dial.Centre.Y == 36);
	Check("ctor: direction and facings", dial.Direction == 0x40 && dial.Facing == 2 && dial.ShownFacing == 2);
	Check("ctor: the dots", Points(dial.Dots, {{30, 23}, {41, 27}, {46, 36}, {41, 45}, {30, 49}, {19, 45}, {14, 36},
		{19, 27}}));
	Check("ctor: the ends", Points(dial.Ends, {{30, 27}, {38, 30}, {42, 36}, {38, 42}, {30, 45}, {22, 42}, {18, 36},
		{22, 30}}));

	// Negative sizes: every division toward zero; only the low byte of the
	// direction counts for the facing, the dword is kept.
	Dial8Class odd(1, -3, 5, -7, -13, 0x1F0);
	Check("ctor odd: the centre", odd.Centre.X == -6 && odd.Centre.Y == -1);
	Check("ctor odd: direction kept, facing 0", odd.Direction == 0x1F0 && odd.Facing == 0 && odd.ShownFacing == 0);
	Check("ctor odd: the dots", Points(odd.Dots, {{-6, 4}, {-7, 2}, {-8, -1}, {-7, -4}, {-6, -6}, {-5, -4}, {-4, -1},
		{-5, 2}}));
	Check("ctor odd: the ends", Points(odd.Ends, {{-6, 2}, {-7, 1}, {-8, -1}, {-7, -3}, {-6, -4}, {-5, -3}, {-4, -1},
		{-5, 1}}));

	Dial8Class big(2, 0, 0, 99, 101, 0x10);
	Check("ctor big: centre and facing", big.Centre.X == 49 && big.Centre.Y == 50 && big.Facing == 1);
	Check("ctor big: the dots", Points(big.Dots, {{49, 10}, {76, 22}, {88, 50}, {76, 78}, {49, 90}, {22, 78}, {10, 50},
		{22, 22}}));
	Check("ctor big: the ends", Points(big.Ends, {{49, 20}, {69, 29}, {78, 50}, {69, 71}, {49, 80}, {29, 71}, {20, 50},
		{29, 29}}));
}

void TestDirection()
{
	Probe dial(3, 0, 0, 10, 10, 0);
	struct Case
	{
		int Direction;
		int Facing;
	};
	Case const cases[] = {{0, 0}, {0x0F, 0}, {0x10, 1}, {0x30, 2}, {0x40, 2}, {0x6F, 3}, {0x70, 4}, {0x90, 5},
		{0xB0, 6}, {0xD0, 7}, {0xEF, 7}, {0xF0, 0}, {0x1F0, 0}, {-1, 0}, {0x12345690, 5}};
	int redraws = 0;
	for (Case const & c : cases) {
		dial.ShownFacing = 99;
		dial.Set_Direction(c.Direction);
		++redraws;
		bool const ok = dial.Direction == c.Direction && dial.Facing == c.Facing && dial.ShownFacing == c.Facing
			&& dial.Redraws == redraws && dial.Get_Direction() == c.Direction;
		if (!ok) {
			std::printf("  direction %#x: facing %d shown %d redraws %d\n", static_cast<unsigned>(c.Direction),
				dial.Facing, dial.ShownFacing, dial.Redraws);
		}
		Check("set/get direction", ok);
	}
	dial.Direction = 0x7777;
	Check("get direction: the field", dial.Dial8Class::Get_Direction() == 0x7777);
}

} // namespace

int main()
{
	TestConstructor();
	TestDirection();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
