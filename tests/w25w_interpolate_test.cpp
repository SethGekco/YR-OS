// The 8-bit picture doubler (drawing/interpolate.h, wave 25a): hand-written
// assembly without source, tested over small buffers. Expected values come
// from a Python model of the instructions (register by register: the dword
// read, the rotations, the do-while counters; and the table builder's byte
// sums, signed byte differences and `ja` search), with the table filled as
// Table[i] = (i * 7 + (i >> 8) * 13 + 3) & 0xFF for the doublers and a
// palette of colour k = (37k, 91k + 17, 53k + 200) (each & 0xFF) for the
// builder. Covered: one row doubled (an even and an odd width: the odd
// one's last pixel is left out, the last byte 0), two rows blended, the
// interlaced doubler (the source read on without a gap, the lines between
// left alone), the doubled one (each row twice, half the pitch apart, the
// copy kept in RowMid), the interpolated one (the blends between, the last
// line the row after the last), and the table built from a palette (eight
// entries). Under Fixes: no rows, a narrow or too wide row, no palette, and
// the interpolated doubler's last line.
// VERIFIES 0x7E0001
// VERIFIES 0x7E00A6
// VERIFIES 0x7E0170
// VERIFIES 0x7E01D2
// VERIFIES 0x7E01FB
// VERIFIES 0x7E02CB
#include "drawing/interpolate.h"

#include "runtime/fixes.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned char const Source[32] = {0x10, 0x20, 0x31, 0x42, 0x53, 0x64, 0x75, 0x86, 0x97, 0xA8, 0xB9, 0xCA, 0xDB,
	0xEC, 0xFD, 0x0E, 0x1F, 0x2A, 0x3B, 0x4C, 0x5D, 0x6E, 0x7F, 0x80, 0x91, 0xA2, 0xB3, 0xC4, 0xD5, 0xE6, 0xF7,
	0x08};

unsigned char Out[256];

void Fresh()
{
	for (unsigned i = 0; i < 0x10000; ++i) {
		Interpolate::Table[i] = static_cast<unsigned char>((i * 7 + (i >> 8) * 13 + 3) & 0xFF);
	}
	std::memset(Out, 0xEE, sizeof Out);
	std::memset(Interpolate::RowA, 0, sizeof Interpolate::RowA);
	std::memset(Interpolate::RowB, 0, sizeof Interpolate::RowB);
	std::memset(Interpolate::RowMid, 0, sizeof Interpolate::RowMid);
}

bool Same(unsigned char const * got, std::vector<unsigned char> const & want)
{
	return std::memcmp(got, want.data(), want.size()) == 0;
}

std::vector<unsigned char> const RowE0 = {0x10, 0x13, 0x20, 0x60, 0x31, 0xB4, 0x42, 0x08, 0x53, 0x5C, 0x64, 0x00};
std::vector<unsigned char> const RowE1 = {0x75, 0x04, 0x86, 0x58, 0x97, 0xAC, 0xA8, 0x00, 0xB9, 0x54, 0xCA, 0x00};
std::vector<unsigned char> const RowE2 = {0xDB, 0xFC, 0xEC, 0x50, 0xFD, 0xA4, 0x0E, 0xF8, 0x1F, 0xFE, 0x2A, 0x00};
std::vector<unsigned char> const RowE3 = {0x3B, 0x7C, 0x4C, 0xD0, 0x5D, 0x24, 0x6E, 0x78, 0x7F, 0xFC, 0x80, 0x00};
std::vector<unsigned char> const Gap = {0xEE, 0xEE, 0xEE, 0xEE};

void TestRows()
{
	Fresh();
	Interpolate::Scale_Row_2X(Source, Out, 6);
	Check("row of 6: twelve bytes, the last 0", Same(Out, RowE0) && Same(Out + 12, {0xEE, 0xEE}));
	Fresh();
	Interpolate::Scale_Row_2X(Source, Out, 7);
	Check("row of 7: as 6, the seventh pixel left out", Same(Out, RowE0) && Same(Out + 12, {0xEE, 0xEE}));

	Fresh();
	Interpolate::Blend_Rows(Source, Source + 8, Out, 3);
	Check("blend of 3: six bytes", Same(Out, {0x1E, 0x6B, 0xBF, 0x13, 0x67, 0xBB, 0xEE, 0xEE}));
}

void TestDoublers()
{
	Fresh();
	Interpolate::Scale_2X_Interlaced(Source, Out, 3, 6, 16);
	Check("interlaced: three rows 16 apart", Same(Out, RowE0) && Same(Out + 12, Gap) && Same(Out + 16, RowE1)
		&& Same(Out + 28, Gap) && Same(Out + 32, RowE2) && Same(Out + 44, Gap));
	Fresh();
	Interpolate::Scale_2X_Interlaced(Source, Out, 2, 7, 16);
	Check("interlaced, odd width: the source read on six bytes a row", Same(Out, RowE0) && Same(Out + 16, RowE1)
		&& Same(Out + 28, Gap));

	Fresh();
	Interpolate::Scale_2X_Doubled(Source, Out, 2, 6, 32);
	Check("doubled: each row twice, 16 apart", Same(Out, RowE0) && Same(Out + 12, Gap) && Same(Out + 16, RowE0)
		&& Same(Out + 28, Gap) && Same(Out + 32, RowE1) && Same(Out + 48, RowE1) && Same(Out + 60, Gap));
	Check("doubled: the last row kept in RowMid", Same(Interpolate::RowMid, RowE1)
		&& Same(Interpolate::RowMid + 12, {0, 0}));

	Fresh();
	Interpolate::Scale_2X_Interpolated(Source, Out, 3, 6, 32);
	std::vector<unsigned char> const mid01 = {0x64, 0xBC, 0xB1, 0x1B, 0x05, 0xAB, 0x59, 0x3B, 0xAD, 0xCB, 0x01, 0x03};
	std::vector<unsigned char> const mid12 = {0x55, 0xEB, 0xA9, 0x7B, 0xFD, 0x0B, 0x51, 0x9B, 0xA5, 0x35, 0xAB, 0x03};
	Check("interpolated: row, blend, row, blend", Same(Out, RowE0) && Same(Out + 12, Gap) && Same(Out + 16, mid01)
		&& Same(Out + 32, RowE1) && Same(Out + 48, mid12) && Same(Out + 60, Gap));
	if constexpr (Fixes::Enabled) {
		Check("interpolated, fixed: the last row's own doubling last", Same(Out + 64, RowE2) && Same(Out + 76, Gap)
			&& Same(Out + 80, std::vector<unsigned char>(16, 0xEE)));
	} else {
		Check("interpolated: the row after the last doubled last", Same(Out + 64, RowE3) && Same(Out + 76, Gap)
			&& Same(Out + 80, std::vector<unsigned char>(16, 0xEE)));
		Check("interpolated: the line buffers", Same(Interpolate::RowA, RowE2) && Same(Interpolate::RowB, RowE3)
			&& Same(Interpolate::RowMid, mid12));
	}
}

void TestTable()
{
	static unsigned char palette[768];
	for (int k = 0; k < 256; ++k) {
		palette[3 * k] = static_cast<unsigned char>(k * 37);
		palette[3 * k + 1] = static_cast<unsigned char>(k * 91 + 17);
		palette[3 * k + 2] = static_cast<unsigned char>(k * 53 + 200);
	}
	std::memset(Interpolate::Table, 0xEE, sizeof Interpolate::Table);
	Interpolate::Palette = palette;
	Interpolate::Build_Table();
	auto const at = [](int i, int j) { return Interpolate::Table[i * 256 + j]; };
	Check("table: eight entries", at(0, 0) == 152 && at(0, 1) == 138 && at(1, 0) == 138 && at(3, 200) == 104
		&& at(255, 254) == 8 && at(17, 129) == 90 && at(128, 128) == 152 && at(100, 7) == 56);
	Interpolate::Palette = nullptr;
}

void TestFixes()
{
	if constexpr (Fixes::Enabled) {
		Fresh();
		Interpolate::Scale_2X_Interlaced(Source, Out, 0, 6, 16);
		Interpolate::Scale_2X_Doubled(Source, Out, 0, 6, 16);
		Interpolate::Scale_2X_Interpolated(Source, Out, 1, 6, 16);
		Interpolate::Scale_Row_2X(Source, Out, 3);
		Interpolate::Scale_Row_2X(Source, Out, 1281);
		Interpolate::Blend_Rows(Source, Source, Out, 0);
		Check("fix: no rows, one row, narrow and wide rows, no bytes: nothing written",
			Same(Out, std::vector<unsigned char>(sizeof Out, 0xEE)));
		Interpolate::Table[5] = 9;
		Interpolate::Build_Table();
		Check("fix: no palette, no table", Interpolate::Table[5] == 9);
	}
}

} // namespace

int main()
{
	TestRows();
	TestDoublers();
	TestTable();
	TestFixes();
	if (failures == 0) {
		std::printf("w25w_interpolate: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
