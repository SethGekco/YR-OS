// The VQA library's frame drawers (see movie/vqalibrary.h): the codebook
// entries the frame's pointers name, copied block by block into the draw
// buffer. Wave 16b, middle range.

#include "movie/vqalibrary.h"

#include "runtime/pending.h"

#include <cstddef>
#include <cstring>

using namespace VQA;

namespace {

// The executable's loop over a byte-table frame: rows of `across` blocks,
// each block's code the low byte from the first table and the high byte
// from the second (`across` x `down` bytes after the first). `block` gets
// the block row, the block column and the code. Changed: the executable
// draws one row even when `down` is 0, and counts `across` down from 0
// (four billion blocks) when it is 0; no blocks here either way.
template<typename Block>
void EachCode(void const * pointers, int across, int down, Block block)
{
	if (across <= 0 || down <= 0) {
		return;
	}
	auto const * low = static_cast<unsigned char const *>(pointers);
	std::size_t const count = static_cast<std::size_t>(across) * static_cast<std::size_t>(down);
	unsigned char const * high = low + count;
	std::size_t index = 0;
	for (int row = 0; row < down; ++row) {
		for (int column = 0; column < across; ++column, ++index) {
			block(row, column, static_cast<unsigned>(low[index]) | (static_cast<unsigned>(high[index]) << 8));
		}
	}
}

// `rows` rows of `bytes` bytes from `source` (rows `step` bytes apart) to
// `at` (rows `pitch` bytes apart).
void CopyRows(unsigned char * at, std::size_t pitch, unsigned char const * source, std::size_t step, int rows, std::size_t bytes)
{
	for (int row = 0; row < rows; ++row) {
		std::memcpy(at + row * pitch, source + row * step, bytes);
	}
}

// `rows` rows of `bytes` bytes of the color `color`.
void FillRows(unsigned char * at, std::size_t pitch, unsigned char color, int rows, std::size_t bytes)
{
	for (int row = 0; row < rows; ++row) {
		std::memset(at + row * pitch, color, bytes);
	}
}

// The same with 16-bit pixels (`pixels` per row).
void FillRows16(unsigned char * at, std::size_t pitch, unsigned short color, int rows, int pixels)
{
	for (int row = 0; row < rows; ++row) {
		for (int pixel = 0; pixel < pixels; ++pixel) {
			std::memcpy(at + row * pitch + pixel * 2, &color, 2);
		}
	}
}

// An 8-bit drawer of whole `Width` x `Height` blocks: codebook entries of
// `Width` x `Height` bytes, row by row; a code with the high byte 0xFF is
// the low byte's color.
template<int Width, int Height>
void DrawBytes(void const * codebook, void const * pointers, void * buffer, int across, int down, int width)
{
	auto * const out = static_cast<unsigned char *>(buffer);
	auto const * const book = static_cast<unsigned char const *>(codebook);
	std::size_t const pitch = static_cast<std::size_t>(width);
	EachCode(pointers, across, down, [&](int row, int column, unsigned code) {
		unsigned char * const at = out + static_cast<std::size_t>(row) * Height * pitch + static_cast<std::size_t>(column) * Width;
		if ((code >> 8) == 0xFF) {
			FillRows(at, pitch, static_cast<unsigned char>(code), Height, Width);
		} else {
			CopyRows(at, pitch, book + static_cast<std::size_t>(code) * (Width * Height), Width, Height, Width);
		}
	});
}

// The 4x4 entries drawn at half size: of each entry the bytes 0 and 2 of
// its rows 0 and 2 make a 2x2 block. `Entry` is the entry size the
// executable steps by (16; 0x7C6F2E steps by 8, so its blocks read into
// the next entry, as kept).
template<int Entry>
void DrawHalf(void const * codebook, void const * pointers, void * buffer, int across, int down, int width)
{
	auto * const out = static_cast<unsigned char *>(buffer);
	auto const * const book = static_cast<unsigned char const *>(codebook);
	std::size_t const pitch = static_cast<std::size_t>(width);
	EachCode(pointers, across, down, [&](int row, int column, unsigned code) {
		unsigned char * const at = out + static_cast<std::size_t>(row) * 2 * pitch + static_cast<std::size_t>(column) * 2;
		if ((code >> 8) == 0xFF) {
			FillRows(at, pitch, static_cast<unsigned char>(code), 2, 2);
		} else {
			unsigned char const * const entry = book + static_cast<std::size_t>(code) * Entry;
			at[0] = entry[0];
			at[1] = entry[2];
			at[pitch] = entry[8];
			at[pitch + 1] = entry[0xA];
		}
	});
}

// How a 16-bit drawer colors a solid block (a code with bit 15): through
// the color table (0xB1D14C) or the code's low 15 bits themselves.
enum class Solid { Table, Raw };

unsigned short SolidColor(Solid solid, unsigned code)
{
	unsigned const color = code & 0x7FFF;
	if (solid == Solid::Raw) {
		return static_cast<unsigned short>(color);
	}
	return ColorTable[color];
}

// A 16-bit drawer of whole 4 x `Height` blocks: entries of 4 x `Height`
// pixels row by row. `Rows` of the block's rows are drawn, `Gap` rows
// apart, from the entry's rows `Gap` apart (1 and 1 draw the whole block;
// 0x7C6C79 draws its rows 0 and 2 only).
template<int Height, int Rows, int Gap, Solid Kind>
void DrawWords(void const * codebook, void const * pointers, void * buffer, int across, int down, int width)
{
	auto * const out = static_cast<unsigned char *>(buffer);
	auto const * const book = static_cast<unsigned char const *>(codebook);
	std::size_t const pitch = static_cast<std::size_t>(width) * 2;
	EachCode(pointers, across, down, [&](int row, int column, unsigned code) {
		unsigned char * const at = out + static_cast<std::size_t>(row) * Height * pitch + static_cast<std::size_t>(column) * 8;
		if ((code & 0x8000) != 0) {
			// Changed: without a color table (BuildColorTable never ran)
			// the executable reads through a null pointer; the block is
			// left as it was here.
			if (Kind == Solid::Table && ColorTable == nullptr) {
				return;
			}
			FillRows16(at, pitch * Gap, SolidColor(Kind, code), Rows, 4);
		} else {
			CopyRows(at, pitch * Gap, book + static_cast<std::size_t>(code) * (8 * Height), 8 * Gap, Rows, 8);
		}
	});
}

// How a word-stream drawer finds the pixels to leave: 0x8000 exactly
// (0x7C3D60, 0x7C4260) or any with bit 15 (0x748AF0).
enum class Clear { Exact, HighBit };

// The word-stream drawers: 16-bit 4 x `Height` blocks, one word per block
// (see DrawWords4x4 in the header), `Rows` of the block's rows drawn `Gap`
// rows apart from the entry's rows `Gap` apart. The blocks are drawn row
// by row until the drawing place reaches the end of the buffer's `down`
// block rows.
// Changed: with no blocks across, the executable never finds a row's end
// and runs on along the buffer; with none down it reads one word. Nothing
// is drawn here either way. Like the executable, the drawer trusts the
// stream to hold a word for every block (words of other kinds move
// nothing).
template<int Height, int Rows, int Gap, Clear Kind>
void DrawStream(void const * codebook, void const * pointers, void * buffer, int across, int down, int width)
{
	if (across <= 0 || down <= 0) {
		return;
	}
	auto * const out = static_cast<unsigned char *>(buffer);
	auto const * const book = static_cast<unsigned char const *>(codebook);
	auto const * words = static_cast<unsigned char const *>(pointers);
	std::size_t const pitch = static_cast<std::size_t>(width) * 2;
	std::size_t const blockRow = pitch * Height;
	unsigned char * const end = out + blockRow * static_cast<std::size_t>(down);
	unsigned char * rowStart = out;
	unsigned char * rowEnd = rowStart + static_cast<std::size_t>(across) * 8;
	unsigned char * at = out;
	while (at < end) {
		unsigned short word;
		std::memcpy(&word, words, 2);
		words += 2;
		unsigned const kind = word & 0xE000u;
		unsigned char const * const entry = book + static_cast<std::size_t>(word & 0x1FFFu) * (8 * Height);
		if (kind == 0) {
			CopyRows(at, pitch * Gap, entry, 8 * Gap, Rows, 8);
			at += 8;
		} else if (kind == 0x2000) {
			for (int row = 0; row < Rows; ++row) {
				for (int pixel = 0; pixel < 4; ++pixel) {
					unsigned short color;
					std::memcpy(&color, entry + row * Gap * 8 + pixel * 2, 2);
					bool const clear = Kind == Clear::Exact ? color == 0x8000 : (color & 0x8000) != 0;
					if (!clear) {
						std::memcpy(at + row * Gap * pitch + pixel * 2, &color, 2);
					}
				}
			}
			at += 8;
		} else if (kind == 0x4000) {
			at += 8;
		}
		if (at == rowEnd) {
			rowStart += blockRow;
			rowEnd = rowStart + static_cast<std::size_t>(across) * 8;
			at = rowStart;
		}
	}
}

} // namespace

// gamemd 0x7C6D40 VQA::DrawBlocks4x2(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks4x2(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawBytes<4, 2>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C6DD6 VQA::DrawBlocks4x4(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks4x4(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawBytes<4, 4>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C7174 VQA::DrawBlocks4x8(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks4x8(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawBytes<4, 8>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C726A VQA::DrawBlocks8x4(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks8x4(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawBytes<8, 4>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C6E94 VQA::DrawBlocks4x4Half(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks4x4Half(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawHalf<16>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C6F2E VQA::DrawBlocks4x4HalfOdd(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks4x4HalfOdd(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawHalf<8>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C6B70 VQA::DrawBlocks4x4Table(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks4x4Table(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawWords<4, 4, 1, Solid::Table>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C6C79 VQA::DrawBlocks4x4TableInterlaced(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks4x4TableInterlaced(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawWords<4, 2, 2, Solid::Table>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C6FC8 VQA::DrawBlocks4x4Raw(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks4x4Raw(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawWords<4, 4, 1, Solid::Raw>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C70C4 VQA::DrawBlocks4x2Raw(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks4x2Raw(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawWords<2, 2, 1, Solid::Raw>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C3D60 VQA::DrawWords4x4(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawWords4x4(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawStream<4, 4, 1, Clear::Exact>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C4260 VQA::DrawWords4x2(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawWords4x2(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawStream<2, 2, 1, Clear::Exact>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x748AF0 VQA::DrawWords4x4Interlaced(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawWords4x4Interlaced(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawStream<4, 2, 2, Clear::HighBit>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// pending 0x7C39C0 VQA::Drawer7C39C0(const void *, const void *, void *, int, int, int)
void VQA::Drawer7C39C0(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	Pending::Call<void>(0x7C39C0, codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// pending 0x7C3EB0 VQA::Drawer7C3EB0(const void *, const void *, void *, int, int, int)
void VQA::Drawer7C3EB0(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	Pending::Call<void>(0x7C3EB0, codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// pending 0x7C43A0 VQA::Drawer7C43A0(const void *, const void *, void *, int, int, int)
void VQA::Drawer7C43A0(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	Pending::Call<void>(0x7C43A0, codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// pending 0x7C4730 VQA::Drawer7C4730(const void *, const void *, void *, int, int, int)
void VQA::Drawer7C4730(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	Pending::Call<void>(0x7C4730, codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// pending 0x7C4B80 VQA::Drawer7C4B80(const void *, const void *, void *, int, int, int)
void VQA::Drawer7C4B80(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	Pending::Call<void>(0x7C4B80, codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// pending 0x7C4F90 VQA::Drawer7C4F90(const void *, const void *, void *, int, int, int)
void VQA::Drawer7C4F90(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	Pending::Call<void>(0x7C4F90, codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// pending 0x7C53A0 VQA::Drawer7C53A0(const void *, const void *, void *, int, int, int)
void VQA::Drawer7C53A0(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	Pending::Call<void>(0x7C53A0, codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// pending 0x7C57D0 VQA::Drawer7C57D0(const void *, const void *, void *, int, int, int)
void VQA::Drawer7C57D0(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	Pending::Call<void>(0x7C57D0, codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// pending 0x7483B0 VQA::Drawer7483B0(const void *, const void *, void *, int, int, int)
void VQA::Drawer7483B0(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	Pending::Call<void>(0x7483B0, codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// pending 0x748750 VQA::Drawer748750(const void *, const void *, void *, int, int, int)
void VQA::Drawer748750(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	Pending::Call<void>(0x748750, codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// pending 0x748C30 VQA::Drawer748C30(const void *, const void *, void *, int, int, int)
void VQA::Drawer748C30(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	Pending::Call<void>(0x748C30, codebook, pointers, buffer, blocksAcross, blocksDown, width);
}
