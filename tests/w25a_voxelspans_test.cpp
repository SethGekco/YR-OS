// The Split span drawers (wave 25a): entries 16 to 31 of the span drawer
// table at 0x846840, which DrawSection never reaches (its index is at most
// 15). U and V step apart in 16 bits, no depth test; plain voxels write
// one pixel, shaded ones that pixel and the next, one-byte (color) ones
// that pixel and the one at its index | 1.
// VERIFIES 0x756DD0
// VERIFIES 0x756F80
// VERIFIES 0x7575A0
// VERIFIES 0x757790
// VERIFIES 0x757E70
// VERIFIES 0x758030
//
// Expected values by hand from the disassembly, worked in the comments.
// Buffer positions are 8.8 fixed point, pixel = row * 256 + column from
// the high bytes of V and U. The table's expected entries were read from
// the executable (0x846840: 16 0x756DD0, 17 0x756F80, 18 0x757120, 19
// 0x757360, 20 0x7575A0, 21 0x757790, 22 0x757980, 23 0x757BF0, 24 and
// 28 0x757E70, 25 and 29 0x758030, 26 and 30 0x7581F0, 27 and 31
// 0x758430).
#include "graphics/voxeldraw.h"

#include <cstdio>
#include <cstring>

using namespace VoxelDraw;

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void PutInt(unsigned char * at, int value)
{
	std::memcpy(at, &value, sizeof value);
}

void Fill(unsigned char value)
{
	std::memset(Pixels, value, sizeof Pixels);
	std::memset(Depths, 0, sizeof Depths);
}

int Drawn()
{
	int count = 0;
	for (unsigned char pixel : Pixels) {
		count += pixel != 0 ? 1 : 0;
	}
	return count;
}

bool NoDepths()
{
	for (unsigned char depth : Depths) {
		if (depth != 0) {
			return false;
		}
	}
	return true;
}

bool Row7(int a, int b, int c)
{
	return Pixels[0x706] == a && Pixels[0x707] == b && Pixels[0x708] == c;
}

// One column (1 x 1), four voxels high: skip 1, two voxels, skip 1.
//   two-byte: 1 2 (11, 0) (12, 1) 2 | 1 0 0, ends at byte 9
//   one-byte: 1 2 21 22 2 | 1 0 0, ends at byte 7
// From U 0x0500, V 0x0700; a voxel 0x100 in U.
struct Column
{
	unsigned char two[10] = {1, 2, 11, 0, 12, 1, 2, 1, 0, 0};
	unsigned char one[8] = {1, 2, 21, 22, 2, 1, 0, 0};
	unsigned char starts[4] = {};
	unsigned char twoEnds[4] = {};
	unsigned char oneEnds[4] = {};

	Column()
	{
		PutInt(starts, 0);
		PutInt(twoEnds, 9);
		PutInt(oneEnds, 7);
	}

	SpanParams Params(bool oneByte)
	{
		SpanParams p;
		p.Starts = starts;
		p.Ends = oneByte ? oneEnds : twoEnds;
		p.Data = oneByte ? one : two;
		p.Index = 0;
		p.ColumnStep = 1;
		p.RowStep = 1;
		p.U = 0x0500;
		p.V = 0x0700;
		p.Z = 0x1000;
		p.StepU = 0x0100;
		p.StepZ = 0x0100;
		p.SizeX = 1;
		p.SizeY = 1;
		p.SizeZ = 4;
		return p;
	}
};

void TestColumn()
{
	Column column;
	Shades[0] = 3;
	Shades[1] = 5;
	Remap[3][11] = 99;
	Remap[5][12] = 77;

	// Plain, forward: skip 1 (U 0x0600), 11 at 0x706, 12 at 0x707; one
	// pixel each. Steps filled for SizeZ: 1 to 3, 4 kept.
	SpanParams p = column.Params(false);
	Fill(0xEE);
	Steps[4] = 0x12345678;
	SplitSpans(&p);
	Check("plain: 11, 12", Row7(11, 12, 0xEE));
	Check("plain: steps for 4", Steps[0] == 0 && Steps[1] == 0x100 && Steps[3] == 0x300 && Steps[4] == 0x12345678);
	Check("plain: U and V not written, the next row's index", p.U == 0x0500 && p.V == 0x0700 && p.Index == 1);
	Check("plain: no depth", NoDepths());

	// Plain, reversed from byte 9: no voxels, skip 1 (byte 7), then 12
	// (byte 4) at 0x706 and 11 (byte 2) at 0x707.
	p = column.Params(false);
	Fill(0xEE);
	SplitSpansReversed(&p);
	Check("plain reversed: 12, 11", Row7(12, 11, 0xEE));
	Check("plain reversed: the next row's index", p.Index == 1);

	// Shaded: Remap[Shades[normal]][color], that pixel and the next.
	// Forward: 99 at 0x706 / 0x707, then 77 at 0x707 / 0x708.
	p = column.Params(false);
	Fill(0xEE);
	SplitShadedSpans(&p);
	Check("shaded: 99, 77, 77", Row7(99, 77, 77));
	// Reversed: 77 at 0x706 / 0x707, then 99 at 0x707 / 0x708.
	p = column.Params(false);
	Fill(0xEE);
	SplitShadedSpansReversed(&p);
	Check("shaded reversed: 77, 99, 99", Row7(77, 99, 99));

	// Color (one-byte voxels): the pixel and the one at its index | 1.
	// Forward: 21 at 0x706 and 0x707 (U's high byte 6), then 22 at 0x707
	// twice (U's high byte 7: 0x707 | 1 is 0x707); 0x708 untouched. Steps
	// filled for SizeZ, not 255 - SizeZ.
	p = column.Params(true);
	Fill(0xEE);
	Steps[4] = 0x12345678;
	Steps[251] = 0x12345678;
	SplitColorSpans(&p);
	Check("color: 21, 22, untouched", Row7(21, 22, 0xEE));
	Check("color: steps for 4", Steps[3] == 0x300 && Steps[4] == 0x12345678 && Steps[250] != 0xFA00);
	// Reversed from byte 7: 22 (byte 3) at 0x706 / 0x707, 21 (byte 2) at
	// 0x707.
	p = column.Params(true);
	Fill(0xEE);
	SplitColorSpansReversed(&p);
	Check("color reversed: 22, 21, untouched", Row7(22, 21, 0xEE));
	Check("color: no depth", NoDepths());

	// V stepped too: (0x100, 0x100) a voxel; Steps[2] = 0x0200 | 0x0200 <<
	// 16. Skip 1: (0x600, 0x800): 11 at 0x806; then 12 at 0x907.
	p = column.Params(false);
	p.StepV = 0x0100;
	Fill(0);
	SplitSpans(&p);
	Check("diagonal: 11 at 0x806, 12 at 0x907", Pixels[0x806] == 11 && Pixels[0x907] == 12 && Drawn() == 2);
	Check("diagonal: the steps", Steps[1] == 0x01000100 && Steps[2] == 0x02000200);
}

void TestWraps()
{
	Column column;
	Shades[0] = 3;
	Shades[1] = 5;
	Remap[3][11] = 99;
	Remap[5][12] = 77;

	// U and V apart: from U 0xFE00, V 0xFF00 the skip makes U 0xFF00 (11 at
	// 0xFFFF), then U wraps to 0 in the same row (12 at 0xFF00); nothing
	// carries into V.
	SpanParams p = column.Params(false);
	p.U = 0xFE00;
	p.V = 0xFF00;
	Fill(0);
	SplitSpans(&p);
	Check("plain: U wrapped", Pixels[0xFFFF] == 11 && Pixels[0xFF00] == 12 && Drawn() == 2);

	// Shaded from V 0xFE00: the next pixel after 0xFEFF is 0xFF00, the next
	// row's first (99 at both), then 77 at 0xFE00 and 0xFE01.
	p = column.Params(false);
	p.U = 0xFE00;
	p.V = 0xFE00;
	Fill(0);
	SplitShadedSpans(&p);
	Check("shaded: the next pixel crosses the row", Pixels[0xFEFF] == 99 && Pixels[0xFF00] == 99
		&& Pixels[0xFE00] == 77 && Pixels[0xFE01] == 77 && Drawn() == 4);

	// Color from the same place: index | 1 stays in the row: 21 at 0xFEFF
	// only, then 22 at 0xFE00 and 0xFE01.
	p = column.Params(true);
	p.U = 0xFE00;
	p.V = 0xFE00;
	Fill(0);
	SplitColorSpans(&p);
	Check("color: index | 1 stays in the row", Pixels[0xFEFF] == 21 && Pixels[0xFF00] == 0
		&& Pixels[0xFE00] == 22 && Pixels[0xFE01] == 22 && Drawn() == 3);

	// The column and row steps wrap in 16 bits too: a second column at U
	// 0xFF00 + 0x0200 = 0x0100.
	p = column.Params(false);
	unsigned char starts[8] = {};
	PutInt(starts, 0);
	PutInt(starts + 4, 0);
	p.Starts = starts;
	p.U = 0xFE00;
	p.V = 0x1000;
	p.ColumnU = 0x0200;
	p.SizeX = 2;
	p.SizeZ = 2; // skip 1, one voxel (11), then the column is done
	unsigned char data[] = {1, 1, 11, 0, 1};
	p.Data = data;
	Fill(0);
	SplitSpans(&p);
	// Column 0: skip 1 (U 0xFF00), 11 at 0x10FF. Column 1 from 0x0000:
	// skip 1 (U 0x0100), 11 at 0x1001.
	Check("column step wrapped", Pixels[0x10FF] == 11 && Pixels[0x1001] == 11 && Drawn() == 2);
	Check("column step: index", p.Index == 1); // 0 + 1 + 1, then row 0 + RowStep 1
}

// Two rows of two columns, one voxel high: the table at Index (row-major,
// RowStep 2), the empty column (-1) skipped, U and V started again from
// each column's and row's saved values.
void TestWalk()
{
	unsigned char data[] = {0, 1, 5, 0, 1, 0, 1, 6, 0, 1};
	unsigned char starts[16] = {};
	PutInt(starts + 0, 0);  // index 0: 5
	PutInt(starts + 4, -1); // index 1: empty
	PutInt(starts + 8, 5);  // index 2: 6
	PutInt(starts + 12, 0); // index 3: 5
	SpanParams p;
	p.Starts = starts;
	p.Ends = starts;
	p.Data = data;
	p.Index = 0;
	p.ColumnStep = 1;
	p.RowStep = 2;
	p.U = 0x1000;
	p.V = 0x2000;
	p.ColumnU = 0x0100;
	p.RowV = 0x0100;
	p.SizeX = 2;
	p.SizeY = 2;
	p.SizeZ = 1;
	Fill(0);
	Steps[0] = 0x12345678;
	Steps[1] = 0x12345678;
	SplitSpans(&p);
	// Row 0: 5 at (0x10, 0x20); index 1 empty. Row 1 (V 0x2100, Index 2):
	// 6 at 0x2110, 5 at 0x2111. Index 2 + 2 = 4 at the end.
	Check("walk: three pixels", Pixels[0x2010] == 5 && Pixels[0x2011] == 0 && Pixels[0x2110] == 6
		&& Pixels[0x2111] == 5 && Drawn() == 3);
	Check("walk: the index", p.Index == 4);
	Check("walk: Steps[0] zeroed, no more for one voxel", Steps[0] == 0 && Steps[1] == 0x12345678);

	// No height: Steps[0] zeroed, the columns walked, nothing drawn.
	p.Index = 0;
	p.SizeZ = 0;
	Fill(0);
	Steps[0] = 0x12345678;
	SplitShadedSpans(&p);
	Check("no height: nothing, the index walked", Drawn() == 0 && p.Index == 4 && Steps[0] == 0);
	// No width: nothing, the index only moved by the rows.
	p.Index = 0;
	p.SizeZ = 1;
	p.SizeX = 0;
	SplitColorSpansReversed(&p);
	Check("no width: nothing", Drawn() == 0 && p.Index == 4);
	// No rows: nothing, the index kept.
	p.Index = 0;
	p.SizeX = 2;
	p.SizeY = 0;
	SplitSpansReversed(&p);
	Check("no rows: nothing", Drawn() == 0 && p.Index == 0);
}

void TestTable()
{
	Check("table 0..15 unchanged", SpanDrawers[0] == Spans && SpanDrawers[1] == SpansReversed
		&& SpanDrawers[8] == ColorSpans && SpanDrawers[15] == DepthColorSpansReversed);
	Check("table 16, 17", SpanDrawers[16] == SplitSpans && SpanDrawers[17] == SplitSpansReversed);
	Check("table 18, 19", SpanDrawers[18] == DepthSpans && SpanDrawers[19] == DepthSpansReversed);
	Check("table 20, 21", SpanDrawers[20] == SplitShadedSpans && SpanDrawers[21] == SplitShadedSpansReversed);
	Check("table 22, 23", SpanDrawers[22] == DepthShadedSpans && SpanDrawers[23] == DepthShadedSpansReversed);
	Check("table 24, 25", SpanDrawers[24] == SplitColorSpans && SpanDrawers[25] == SplitColorSpansReversed);
	Check("table 26, 27", SpanDrawers[26] == DepthColorSpans && SpanDrawers[27] == DepthColorSpansReversed);
	Check("table 28, 29", SpanDrawers[28] == SplitColorSpans && SpanDrawers[29] == SplitColorSpansReversed);
	Check("table 30, 31", SpanDrawers[30] == DepthColorSpans && SpanDrawers[31] == DepthColorSpansReversed);
	Check("table: 32 entries", sizeof SpanDrawers / sizeof SpanDrawers[0] == 32);
}

} // namespace

int main()
{
	TestColumn();
	TestWraps();
	TestWalk();
	TestTable();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
