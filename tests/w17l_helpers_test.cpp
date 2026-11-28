// VERIFIES 0x43ADC0
// VERIFIES 0x48DEE0
// Two small helpers (wave 17b, lower range): a Buffer of its own size
// and the foundation list copy. Expected values by hand from the
// disassembly.
#include "display/foundationcopy.h"
#include "runtime/buffer.h"
#include "runtime/fixes.h"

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

bool Is(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

void TestBuffer()
{
	{
		Buffer owned(24);
		Check("buffer: a block of its own", owned.Block != nullptr && owned.Size == 24 && owned.IsAllocated);
	}
	Buffer none(0);
	Check("buffer: size 0, none", none.Block == nullptr && none.Size == 0 && !none.IsAllocated);
	Buffer negative(-5);
	Check("buffer: a negative size is kept, none", negative.Block == nullptr && negative.Size == -5
		&& !negative.IsAllocated);
}

void TestCopy()
{
	CellStruct const end{0x7FFF, 0x7FFF};
	CellStruct const list[4] = {{1, 2}, {-3, 4}, end, {9, 9}};
	CellStruct out[5];
	auto clear = [&out] {
		for (CellStruct & cell : out) {
			cell = CellStruct{55, 55};
		}
	};

	clear();
	Copy_Foundation(list, 5, out);
	Check("copy: up to the terminator", Is(out[0], 1, 2) && Is(out[1], -3, 4) && Is(out[2], 0x7FFF, 0x7FFF)
		&& Is(out[3], 55, 55));
	clear();
	Copy_Foundation(list, 3, out);
	Check("copy: the terminator at the last cell allowed", Is(out[2], 0x7FFF, 0x7FFF) && Is(out[3], 55, 55));
	clear();
	Copy_Foundation(list, 2, out);
	Check("copy: cut, the terminator over the last cell copied", Is(out[0], 1, 2) && Is(out[1], 0x7FFF, 0x7FFF)
		&& Is(out[2], 55, 55));
	clear();
	Copy_Foundation(list, 1, out);
	Check("copy: one cell, cut to the terminator", Is(out[0], 0x7FFF, 0x7FFF) && Is(out[1], 55, 55));

	// Only both halves end the list.
	CellStruct const half[3] = {{0x7FFF, 1}, {2, 0x7FFF}, end};
	clear();
	Copy_Foundation(half, 5, out);
	Check("copy: a half terminator is a cell", Is(out[0], 0x7FFF, 1) && Is(out[1], 2, 0x7FFF)
		&& Is(out[2], 0x7FFF, 0x7FFF) && Is(out[3], 55, 55));

	clear();
	Copy_Foundation(nullptr, 5, out);
	Copy_Foundation(list, 5, nullptr);
	Check("copy: a null side, nothing", Is(out[0], 55, 55));
	clear();
	Copy_Foundation(list, 0, out + 1);
	Copy_Foundation(list, -2, out + 1);
	if constexpr (Fixes::Enabled) {
		// FIX CopyFoundationNoCells: nothing written.
		Check("copy: no cells, nothing (fix)", Is(out[0], 55, 55) && Is(out[1], 55, 55));
	} else {
		Check("copy: no cells, the terminator one cell before the buffer", Is(out[0], 0x7FFF, 0x7FFF)
			&& Is(out[1], 55, 55));
	}
}

} // namespace

int main()
{
	TestBuffer();
	TestCopy();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
