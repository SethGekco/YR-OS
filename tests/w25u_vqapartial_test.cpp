// The VQA library's partial-frame drawers (movie/vqadrawers.cpp), reached
// only through the drawer pointers SetupBlocks and VQAClass set. Each
// draws a small word stream into a small buffer; the expected pixels are
// worked out by hand from the pseudocode and the disassembly, quirks
// included (the odd-width row step of kinds 5 and 6, the interlaced
// drawers' rows, the first block of a 0x4000 run, the odd colour run that
// counts a block it does not draw).
// VERIFIES 0x7C39C0
// VERIFIES 0x7483B0
// VERIFIES 0x748750
// VERIFIES 0x7C3EB0
// VERIFIES 0x7C43A0
// VERIFIES 0x748C30
// VERIFIES 0x7C4730
// VERIFIES 0x7C4B80
// VERIFIES 0x7C4F30
// VERIFIES 0x7C4F90
// VERIFIES 0x7C53A0
// VERIFIES 0x7C57D0
#include "movie/vqalibrary.h"

#include <cstdint>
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

// A 16-bit codebook: entry e's pixel i is 0x100 * (e + 1) + i, except that
// entry 2 has bit 15 on its odd pixels and entry 3 is 0x8000 on its odd
// pixels (0x8000 | i would be kept by the exact test).
std::vector<std::uint16_t> Book16(int entries, int pixels)
{
	std::vector<std::uint16_t> book(static_cast<std::size_t>(entries) * pixels);
	for (int e = 0; e < entries; ++e) {
		for (int i = 0; i < pixels; ++i) {
			std::uint16_t value = static_cast<std::uint16_t>(0x100 * (e + 1) + i);
			if (e == 2 && (i & 1) != 0) {
				value |= 0x8000;
			}
			if (e == 3 && (i & 1) != 0) {
				value = 0x8000;
			}
			book[static_cast<std::size_t>(e) * pixels + i] = value;
		}
	}
	return book;
}

std::uint16_t Pixel(int e, int i)
{
	return static_cast<std::uint16_t>(0x100 * (e + 1) + i);
}

// A stream of bytes from words and single bytes (the 0xA000 and 0xC000
// counts and the 0x4000 entries are bytes).
struct Stream
{
	std::vector<unsigned char> Bytes;
	Stream & W(unsigned word)
	{
		Bytes.push_back(static_cast<unsigned char>(word));
		Bytes.push_back(static_cast<unsigned char>(word >> 8));
		return *this;
	}
	Stream & B(unsigned byte)
	{
		Bytes.push_back(static_cast<unsigned char>(byte));
		return *this;
	}
};

void TestRuns()
{
	auto const book = Book16(4, 16);
	// Width 8 (two blocks across), one block row: kind 3 (entry 2, the
	// pixels with bit 15 left), then a solid run of one block.
	{
		std::vector<std::uint16_t> buffer(8 * 4, 0x1111);
		Stream s;
		s.W(0x3001).W(2).W(0x0001).W(0x0ABC);
		VQA::DrawRuns4x4(book.data(), s.Bytes.data(), buffer.data(), 2, 1, 8);
		bool ok = true;
		for (int row = 0; row < 4; ++row) {
			for (int column = 0; column < 4; ++column) {
				int const i = row * 4 + column;
				std::uint16_t const want = (i & 1) != 0 ? 0x1111 : Pixel(2, i);
				ok = ok && buffer[row * 8 + column] == want && buffer[row * 8 + 4 + column] == 0x0ABC;
			}
		}
		Check("runs: kind 3 leaves bit 15, kind 0 fills", ok);
	}
	// Two block rows: skip, entry 0 (kind 6), then two solid blocks of
	// their own colour (kind 5) in the second row.
	{
		std::vector<std::uint16_t> buffer(8 * 8, 0x1111);
		Stream s;
		s.W(0x1001).W(0x6001).W(0).W(0x5002).W(0x0005).W(0x0006);
		VQA::DrawRuns4x4(book.data(), s.Bytes.data(), buffer.data(), 2, 2, 8);
		bool ok = true;
		for (int row = 0; row < 4; ++row) {
			for (int column = 0; column < 4; ++column) {
				ok = ok && buffer[row * 8 + column] == 0x1111;
				ok = ok && buffer[row * 8 + 4 + column] == Pixel(0, row * 4 + column);
				ok = ok && buffer[(row + 4) * 8 + column] == 5 && buffer[(row + 4) * 8 + 4 + column] == 6;
			}
		}
		Check("runs: kind 1 skips, 6 copies, 5 colours each block", ok);
	}
	// Kind 2 repeats entry 1 over two blocks; kind 7 copies entry 3
	// leaving its pixels with bit 15.
	{
		std::vector<std::uint16_t> buffer(12 * 4, 0x1111);
		Stream s;
		s.W(0x2002).W(1).W(0x7001).W(3);
		VQA::DrawRuns4x4(book.data(), s.Bytes.data(), buffer.data(), 3, 1, 12);
		bool ok = true;
		for (int row = 0; row < 4; ++row) {
			for (int column = 0; column < 4; ++column) {
				int const i = row * 4 + column;
				ok = ok && buffer[row * 12 + column] == Pixel(1, i) && buffer[row * 12 + 4 + column] == Pixel(1, i);
				ok = ok && buffer[row * 12 + 8 + column] == ((i & 1) != 0 ? 0x1111 : Pixel(3, i));
			}
		}
		Check("runs: kind 2 repeats, kind 7 leaves bit 15", ok);
	}
	// An odd width: kind 5 steps its rows by 16 bytes, not 18 (row 1 of
	// the block lands on pixels 8 to 11 of the buffer).
	{
		std::vector<std::uint16_t> buffer(9 * 4, 0x1111);
		Stream s;
		s.W(0x5001).W(0x0007).W(0x1001);
		VQA::DrawRuns4x4(book.data(), s.Bytes.data(), buffer.data(), 2, 1, 9);
		Check("runs: odd width, row 1 at pixel 8", buffer[8] == 7 && buffer[11] == 7 && buffer[12] == 0x1111);
		Check("runs: odd width, row 0", buffer[0] == 7 && buffer[3] == 7 && buffer[4] == 0x1111);
	}
	// Kinds 4 and 8 to 15 take their word and move nothing.
	{
		std::vector<std::uint16_t> buffer(4 * 4, 0x1111);
		Stream s;
		s.W(0x4003).W(0x9003).W(0x0001).W(0x0022);
		VQA::DrawRuns4x4(book.data(), s.Bytes.data(), buffer.data(), 1, 1, 4);
		Check("runs: kinds 4 and 9 move nothing", buffer[0] == 0x22 && buffer[15] == 0x22);
	}
}

void TestRunsTable()
{
	auto const book = Book16(4, 16);
	std::vector<unsigned short> table(0x10000);
	for (std::size_t i = 0; i < table.size(); ++i) {
		table[i] = static_cast<unsigned short>(i ^ 0x5A5A);
	}
	unsigned short * const old = VQA::ColorTable;
	VQA::ColorTable = table.data();
	{
		std::vector<std::uint16_t> buffer(8 * 4, 0x1111);
		Stream s;
		s.W(0x0001).W(0x0005).W(0x5001).W(0x0006);
		VQA::DrawRuns4x4Table(book.data(), s.Bytes.data(), buffer.data(), 2, 1, 8);
		Check("table runs: kind 0 through the table", buffer[0] == (5 ^ 0x5A5A) && buffer[3 * 8 + 3] == (5 ^ 0x5A5A));
		Check("table runs: kind 5 through the table", buffer[4] == (6 ^ 0x5A5A) && buffer[3 * 8 + 7] == (6 ^ 0x5A5A));
	}
	// Interlaced: rows 0 and 2 only; kind 6 from the entry's rows 0 and 2,
	// kind 7 from its rows 0 and 1, kind 0 through the table.
	{
		std::vector<std::uint16_t> buffer(12 * 4, 0x1111);
		Stream s;
		s.W(0x6001).W(1).W(0x7001).W(0).W(0x0001).W(0x0009);
		VQA::DrawRuns4x4TableInterlaced(book.data(), s.Bytes.data(), buffer.data(), 3, 1, 12);
		bool ok = true;
		for (int column = 0; column < 4; ++column) {
			ok = ok && buffer[column] == Pixel(1, column) && buffer[2 * 12 + column] == Pixel(1, 8 + column);
			ok = ok && buffer[4 + column] == Pixel(0, column) && buffer[2 * 12 + 4 + column] == Pixel(0, 4 + column);
			ok = ok && buffer[8 + column] == (9 ^ 0x5A5A) && buffer[2 * 12 + 8 + column] == (9 ^ 0x5A5A);
			ok = ok && buffer[12 + column] == 0x1111 && buffer[3 * 12 + 8 + column] == 0x1111;
		}
		Check("interlaced runs: rows 0 and 2", ok);
	}
	VQA::ColorTable = old;
}

void TestCodes()
{
	auto const book = Book16(4, 16);
	// 4x4: an entry (0x6000), an entry leaving its pixels of 0x8000
	// exactly (0x8000, entry 3), then in the second row the low byte's
	// entry repeated 2 blocks (0x2000, bits 8-12 0).
	{
		std::vector<std::uint16_t> buffer(8 * 8, 0x1111);
		Stream s;
		s.W(0x6001).W(0x8003).W(0x2000 | 0x0002);
		VQA::DrawCodes4x4(book.data(), s.Bytes.data(), buffer.data(), 2, 2, 8);
		bool ok = true;
		for (int row = 0; row < 4; ++row) {
			for (int column = 0; column < 4; ++column) {
				int const i = row * 4 + column;
				ok = ok && buffer[row * 8 + column] == Pixel(1, i);
				ok = ok && buffer[row * 8 + 4 + column] == ((i & 1) != 0 ? 0x1111 : Pixel(3, i));
				ok = ok && buffer[(row + 4) * 8 + column] == static_cast<std::uint16_t>(Pixel(2, i) | ((i & 1) != 0 ? 0x8000 : 0));
				ok = ok && buffer[(row + 4) * 8 + 4 + column] == buffer[(row + 4) * 8 + column];
			}
		}
		Check("codes 4x4: 0x6000, 0x8000, 0x2000", ok);
	}
	// 0xA000 with a count byte (the next word then starts on an odd
	// byte), 0xC000 leaving entry 3's pixels of 0x8000, 0x4000 (the low
	// byte's entry and two more, one per byte), a skip to the row's end.
	{
		std::vector<std::uint16_t> buffer(28 * 4, 0x1111);
		Stream s;
		s.W(0xA000 | 1).B(2).W(0xC000 | 3).B(1).W(0x4000 | 0).B(2).B(1).W(0x0001);
		VQA::DrawCodes4x4(book.data(), s.Bytes.data(), buffer.data(), 7, 1, 28);
		bool ok = true;
		for (int row = 0; row < 4; ++row) {
			for (int column = 0; column < 4; ++column) {
				int const i = row * 4 + column;
				std::uint16_t const * line = &buffer[row * 28];
				std::uint16_t const e2 = static_cast<std::uint16_t>(Pixel(2, i) | ((i & 1) != 0 ? 0x8000 : 0));
				ok = ok && line[column] == Pixel(1, i) && line[4 + column] == Pixel(1, i);
				ok = ok && line[8 + column] == ((i & 1) != 0 ? 0x1111 : Pixel(3, i));
				ok = ok && line[12 + column] == Pixel(0, i) && line[16 + column] == e2;
				ok = ok && line[20 + column] == Pixel(1, i) && line[24 + column] == 0x1111;
			}
		}
		Check("codes 4x4: 0xA000, 0xC000, 0x4000", ok);
	}
	// 4x2: 0x10-byte entries, two rows per block; the second block row
	// two rows down, entry 3 leaving its pixels of 0x8000.
	{
		auto const small = Book16(4, 8);
		std::vector<std::uint16_t> buffer(4 * 4, 0x1111);
		Stream s;
		s.W(0x6002).W(0x8003);
		VQA::DrawCodes4x2(small.data(), s.Bytes.data(), buffer.data(), 1, 2, 4);
		bool ok = true;
		for (int i = 0; i < 8; ++i) {
			std::uint16_t const e2 = static_cast<std::uint16_t>((0x300 + i) | ((i & 1) != 0 ? 0x8000 : 0));
			ok = ok && buffer[i] == e2 && buffer[8 + i] == ((i & 1) != 0 ? 0x1111 : 0x400 + i);
		}
		Check("codes 4x2: two-row blocks", ok);
	}
}

void TestCodesInterlaced()
{
	auto const book = Book16(4, 16);
	// 0x2000 (entry 1 repeated twice: rows 0 and 2 from its rows 0 and 2),
	// 0xC000 (entry 2 leaving every pixel with bit 15), one block.
	{
		std::vector<std::uint16_t> buffer(12 * 4, 0x1111);
		Stream s;
		s.W(0x2000 | 1).W(0xC000 | 2).B(1);
		VQA::DrawCodes4x4Interlaced(book.data(), s.Bytes.data(), buffer.data(), 3, 1, 12);
		bool ok = true;
		for (int column = 0; column < 4; ++column) {
			for (int block = 0; block < 2; ++block) {
				ok = ok && buffer[block * 4 + column] == Pixel(1, column);
				ok = ok && buffer[2 * 12 + block * 4 + column] == Pixel(1, 8 + column);
				ok = ok && buffer[12 + block * 4 + column] == 0x1111;
			}
			ok = ok && buffer[8 + column] == ((column & 1) != 0 ? 0x1111 : Pixel(2, column));
			ok = ok && buffer[2 * 12 + 8 + column] == ((column & 1) != 0 ? 0x1111 : Pixel(2, 8 + column));
		}
		Check("interlaced codes: 0x2000 and 0xC000", ok);
	}
	// 0x4000 (two more entries by byte): the first block's rows 0 and 1.
	{
		std::vector<std::uint16_t> buffer(12 * 4, 0x1111);
		Stream s;
		s.W(0x4000 | 1).B(0).B(1);
		VQA::DrawCodes4x4Interlaced(book.data(), s.Bytes.data(), buffer.data(), 3, 1, 12);
		bool ok = true;
		for (int column = 0; column < 4; ++column) {
			ok = ok && buffer[column] == Pixel(1, column) && buffer[12 + column] == Pixel(1, 8 + column);
			ok = ok && buffer[2 * 12 + column] == 0x1111;
			ok = ok && buffer[4 + column] == Pixel(0, column) && buffer[2 * 12 + 4 + column] == Pixel(0, 8 + column);
			ok = ok && buffer[8 + column] == Pixel(1, column) && buffer[2 * 12 + 8 + column] == Pixel(1, 8 + column);
			ok = ok && buffer[12 + 4 + column] == 0x1111;
		}
		Check("interlaced codes: 0x4000's first block rows 0 and 1", ok);
	}
	// 0x6000 draws rows 0, 2, 4 and 6 (two of them in the block row
	// below) from the entry's rows 0 and 2 and the next entry's, and
	// leaves the place a block row down; the next 0x6000 draws there, and
	// skips (the place never meets the first row's end) reach the end.
	{
		std::vector<std::uint16_t> buffer(8 * 12, 0x1111);
		Stream s;
		s.W(0x6000 | 0).W(0x6000 | 2).W(0x0006);
		VQA::DrawCodes4x4Interlaced(book.data(), s.Bytes.data(), buffer.data(), 2, 3, 8);
		bool ok = true;
		for (int column = 0; column < 4; ++column) {
			std::uint16_t const e2a = static_cast<std::uint16_t>(Pixel(2, column) | ((column & 1) != 0 ? 0x8000 : 0));
			std::uint16_t const e2b = static_cast<std::uint16_t>(Pixel(2, 8 + column) | ((column & 1) != 0 ? 0x8000 : 0));
			std::uint16_t const e3 = (column & 1) != 0 ? 0x8000 : Pixel(3, column);
			ok = ok && buffer[column] == Pixel(0, column) && buffer[2 * 8 + column] == Pixel(0, 8 + column);
			ok = ok && buffer[4 * 8 + column] == Pixel(1, column) && buffer[6 * 8 + column] == Pixel(1, 8 + column);
			ok = ok && buffer[8 + column] == 0x1111 && buffer[4 + column] == 0x1111;
			ok = ok && buffer[4 * 8 + 4 + column] == e2a && buffer[6 * 8 + 4 + column] == e2b;
			ok = ok && buffer[8 * 8 + 4 + column] == e3;
		}
		Check("interlaced codes: 0x6000 goes a block row down", ok);
	}
}

void TestPartial8()
{
	// Entry e's byte i is 0x10 * e + i + 1, except entry 2, whose odd
	// bytes are 0.
	std::vector<unsigned char> book(4 * 16);
	for (int e = 0; e < 4; ++e) {
		for (int i = 0; i < 16; ++i) {
			book[e * 16 + i] = static_cast<unsigned char>(e == 2 && (i & 1) != 0 ? 0 : 0x10 * e + i + 1);
		}
	}
	// 4x4, color 0 left: entry 1, a block of color 0 (left), then the
	// second row: a colour run of two (9, 5) and the 0xE000 entry 2.
	{
		std::vector<unsigned char> buffer(8 * 8, 0xEE);
		Stream s;
		s.W(0x0001).W(0xF000).W(0xC002).W(0x0905);
		VQA::DrawPartial4x4(book.data(), s.Bytes.data(), buffer.data(), 2, 2, 8);
		bool ok = true;
		for (int row = 0; row < 4; ++row) {
			for (int column = 0; column < 4; ++column) {
				ok = ok && buffer[row * 8 + column] == 0x10 + row * 4 + column + 1;
				ok = ok && buffer[row * 8 + 4 + column] == 0xEE;
				ok = ok && buffer[(row + 4) * 8 + column] == 9 && buffer[(row + 4) * 8 + 4 + column] == 5;
			}
		}
		Check("partial 4x4: entry, colour 0 left, colour run", ok);
	}
	// The same with the opaque drawer: the colour 0 block is drawn; then
	// 0xE000 copies entry 2 whole.
	{
		std::vector<unsigned char> buffer(8 * 8, 0xEE);
		Stream s;
		s.W(0x0001).W(0xF000).W(0xE002).W(0xB100 | 0x07);
		VQA::DrawPartial4x4Opaque(book.data(), s.Bytes.data(), buffer.data(), 2, 2, 8);
		bool ok = true;
		for (int row = 0; row < 4; ++row) {
			for (int column = 0; column < 4; ++column) {
				int const i = row * 4 + column;
				ok = ok && buffer[row * 8 + 4 + column] == 0;
				ok = ok && buffer[(row + 4) * 8 + column] == book[2 * 16 + i];
				ok = ok && buffer[(row + 4) * 8 + 4 + column] == 7;
			}
		}
		Check("partial 4x4 opaque: colour 0 drawn, 0xE000 whole, 0xB000", ok);
	}
	// 0xE000 on the clear drawer leaves entry 2's bytes of 0; 0xA000
	// repeats entry 1 (the next word without bit 15).
	{
		std::vector<unsigned char> buffer(12 * 4, 0xEE);
		Stream s;
		s.W(0xE002).W(0xA002).W(0x0001);
		VQA::DrawPartial4x4(book.data(), s.Bytes.data(), buffer.data(), 3, 1, 12);
		bool ok = true;
		for (int row = 0; row < 4; ++row) {
			for (int column = 0; column < 4; ++column) {
				int const i = row * 4 + column;
				ok = ok && buffer[row * 12 + column] == ((i & 1) != 0 ? 0xEE : book[2 * 16 + i]);
				ok = ok && buffer[row * 12 + 4 + column] == book[16 + i] && buffer[row * 12 + 8 + column] == book[16 + i];
			}
		}
		Check("partial 4x4: 0xE000 leaves 0, 0xA000 repeats an entry", ok);
	}
	// An odd colour run: 3 blocks counted, 2 drawn, so the count reaches
	// the row's 3 with the place one block short; the next word (an
	// entry) is drawn there, in the first row.
	{
		std::vector<unsigned char> buffer(12 * 8, 0xEE);
		Stream s;
		s.W(0xC003).W(0x0102).W(0x0001).W(0xF000).W(0xF000);
		VQA::DrawPartial4x4(book.data(), s.Bytes.data(), buffer.data(), 3, 2, 12);
		bool ok = buffer[0] == 1 && buffer[4] == 2 && buffer[8] == 0xEE;
		// 3 blocks counted: a multiple of 3, so the place goes to the
		// second row, where the entry is drawn.
		ok = ok && buffer[4 * 12] == book[16] && buffer[4 * 12 + 3] == book[16 + 3];
		Check("partial 4x4: an odd colour run counts one block more", ok);
	}
	// Half size: entry 1's bytes 0 and 2 of its rows 0 and 1 (bytes 0, 2,
	// 4 and 6), then 0xB000 with one block of 7.
	{
		std::vector<unsigned char> buffer(4 * 2, 0xEE);
		Stream s;
		s.W(0x0001).W(0xB107);
		VQA::DrawPartial4x4Half(book.data(), s.Bytes.data(), buffer.data(), 2, 1, 4);
		bool ok = buffer[0] == book[16] && buffer[1] == book[18] && buffer[4] == book[20] && buffer[5] == book[22];
		ok = ok && buffer[2] == 7 && buffer[3] == 7 && buffer[6] == 7 && buffer[7] == 7;
		Check("partial half: bytes 0, 2, 4, 6 and a colour block", ok);
	}
	// 4x2: 8-byte entries; 0xA000 with a colour (0x8000 | 0) is left on the
	// clear drawer and drawn on the opaque one.
	{
		std::vector<unsigned char> buffer(12 * 2, 0xEE);
		Stream s;
		s.W(0x0003).W(0xA002).W(0x8000);
		VQA::DrawPartial4x2(book.data(), s.Bytes.data(), buffer.data(), 3, 1, 12);
		bool ok = buffer[0] == book[24] && buffer[3] == book[27] && buffer[12] == book[28] && buffer[15] == book[31];
		ok = ok && buffer[4] == 0xEE && buffer[11] == 0xEE && buffer[23] == 0xEE;
		Check("partial 4x2: 8-byte entries, colour 0 left", ok);
		std::vector<unsigned char> opaque(12 * 2, 0xEE);
		VQA::DrawPartial4x2Opaque(book.data(), s.Bytes.data(), opaque.data(), 3, 1, 12);
		ok = opaque[0] == book[24] && opaque[4] == 0 && opaque[11] == 0 && opaque[23] == 0;
		Check("partial 4x2 opaque: colour 0 drawn", ok);
	}
}

} // namespace

int main()
{
	TestRuns();
	TestRunsTable();
	TestCodes();
	TestCodesInterlaced();
	TestPartial8();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
