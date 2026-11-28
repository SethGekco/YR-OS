// VERIFIES 0x76AFC0
// VERIFIES 0x76B0A0
// The World Domination Tour state's destructor and its map grid (wave
// 22u). The destructor frees the three packet blocks and, with a grid,
// each row and the row table; Build_Grid refuses a packet shorter than
// the cells (four a byte) and otherwise unpacks two bits a cell, the low
// bits first, each row from a fresh byte. The program's operator new and
// delete are replaced to count the blocks alive (as w12u_rulesdtor_test
// does). Expected values by hand from the disassembly.
#include "wol/wdt.h"
#include "runtime/fixes.h"

#include <cstdio>
#include <cstdlib>
#include <new>

namespace
{

int failures = 0;
int blocksAlive = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		std::abort();
	}
	++blocksAlive;
	return block;
}

void * operator new(std::size_t size, std::nothrow_t const &) noexcept
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block != nullptr) {
		++blocksAlive;
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (block != nullptr) {
		--blocksAlive;
		std::free(block);
	}
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

namespace
{

void TestDestructor()
{
	int const before = blocksAlive;
	auto * const state = new WDTState;
	state->unknown_08 = static_cast<unsigned char *>(::operator new(4));
	state->unknown_0C = static_cast<unsigned char *>(::operator new(8));
	state->unknown_10 = static_cast<unsigned char *>(::operator new(2));
	state->unknown_20 = 3;
	state->unknown_24 = 3;
	state->Grid = static_cast<unsigned char **>(::operator new(3 * sizeof(unsigned char *)));
	state->Grid[0] = static_cast<unsigned char *>(::operator new(3));
	state->Grid[1] = nullptr; // a null row is skipped
	state->Grid[2] = static_cast<unsigned char *>(::operator new(3));
	Check("dtor: the blocks made", blocksAlive == before + 7);
	delete state;
	Check("dtor: every block freed, the state too", blocksAlive == before);

	// Nothing to free: only the state itself.
	auto * const empty = new WDTState;
	delete empty;
	Check("dtor: an empty state", blocksAlive == before);
}

void TestGrid()
{
	int const before = blocksAlive;
	WDTState state;
	state.unknown_20 = 5; // five cells a row: two bytes, the second part-used
	state.unknown_24 = 2;
	// Row 0 from bytes 0 and 1 (cells 3,2,1,0 then 1; byte 1's rest
	// skipped), row 1 from bytes 2 and 3.
	unsigned char const bits[4] = {0x1B, 0xFD, 0xE4, 0x02};
	Check("grid: 2 bytes for 10 cells, refused", !state.Build_Grid(bits, 2) && state.Grid == nullptr
		&& blocksAlive == before);
	Check("grid: 4 bytes, built", state.Build_Grid(bits, 4) && state.Has_Grid());
	unsigned char const row0[5] = {3, 2, 1, 0, 1};
	unsigned char const row1[5] = {0, 1, 2, 3, 2};
	bool rows = true;
	for (int i = 0; i < 5; ++i) {
		rows = rows && state.Grid[0][i] == row0[i] && state.Grid[1][i] == row1[i];
	}
	Check("grid: two bits a cell, each row on a fresh byte", rows);
	Check("grid: a table and two rows", blocksAlive == before + 3);

	// Exactly enough by the cell count (length 3 * 4 = 12 >= 10) though
	// the rows need four bytes: the executable reads the fourth past the
	// length (here the array's 0x02: cell 2); under FIX
	// WDTGridReadPastLength it reads as 0.
	WDTState shortState;
	shortState.unknown_20 = 5;
	shortState.unknown_24 = 2;
	Check("grid: short by the skipped bytes", shortState.Build_Grid(bits, 3));
	Check("grid: past the length", shortState.Grid[1][0] == 0 && shortState.Grid[1][3] == 3
		&& shortState.Grid[1][4] == (Fixes::Enabled ? 0 : 2));

	// No rows: a table of nothing, true.
	WDTState none;
	none.unknown_20 = 4;
	Check("grid: no rows", none.Build_Grid(bits, 0) && none.Grid != nullptr);
}

} // namespace

int main()
{
	TestDestructor();
	int const before = blocksAlive;
	TestGrid();
	Check("grid: the states freed what they built", blocksAlive == before);
	if (failures == 0) {
		std::printf("w22u_wdtstate: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
