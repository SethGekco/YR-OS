// VERIFIES 0x433940
// VERIFIES 0x434A40
//
// BitFont's destructor (wave 15a): the default glyph goes back to the
// game's free (seen here as the allocator's bytes in use falling by the
// glyph's block), then the data's symbol table, its glyphs and the block
// itself to operator delete in that order, each only when there is one; the
// deleting form (0x434A40, the vtable's one slot) frees the object last.
// The expected orders and counts are read off the disassembly by hand.
#include "bitfont/bitfont.h"
#include "w15a_ownedfont.h"

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <malloc.h>
#include <new>
#include <type_traits>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// What operator delete was given while recording (a fixed array: the log
// itself must not allocate).
bool recording = false;
void * deleted[16];
int deletedCount = 0;

void Record()
{
	deletedCount = 0;
	recording = true;
}

std::size_t InUse()
{
	return mallinfo2().uordblks;
}

BitFont::InternalData * MakeData(bool table, bool glyphs)
{
	BitFont::InternalData * const data = static_cast<BitFont::InternalData *>(::operator new(sizeof(BitFont::InternalData)));
	*data = BitFont::InternalData{};
	data->SymbolTable = table ? static_cast<unsigned short *>(::operator new(0x10000 * sizeof(unsigned short))) : nullptr;
	data->Bitmaps = glyphs ? static_cast<unsigned char *>(::operator new(16)) : nullptr;
	return data;
}

void TestData()
{
	BitFont::InternalData * const data = MakeData(true, true);
	void * const table = data->SymbolTable;
	void * const glyphs = data->Bitmaps;
	{
		BitFont font;
		font.InternalPTR = data;
		Record();
	}
	recording = false;
	Check("data: the table, the glyphs, the block", deletedCount == 3 && deleted[0] == table && deleted[1] == glyphs
		&& deleted[2] == data);
}

void TestPartialData()
{
	BitFont::InternalData * const data = MakeData(false, true);
	void * const glyphs = data->Bitmaps;
	{
		BitFont font;
		font.InternalPTR = data;
		Record();
	}
	recording = false;
	Check("no table: the glyphs and the block", deletedCount == 2 && deleted[0] == glyphs && deleted[1] == data);

	BitFont::InternalData * const bare = MakeData(false, false);
	{
		BitFont font;
		font.InternalPTR = bare;
		Record();
	}
	recording = false;
	Check("neither: the block alone", deletedCount == 1 && deleted[0] == bare);
}

void TestGlyph()
{
	// A block the size of a big glyph, freed with free: the bytes in use
	// fall by at least its size. Nothing reaches operator delete.
	std::size_t const before = InUse();
	{
		BitFont font;
		font.DefaultGlyph = static_cast<unsigned char *>(std::malloc(4096));
		Check("glyph: allocated", font.DefaultGlyph != nullptr && InUse() >= before + 4096);
		Record();
	}
	recording = false;
	Check("glyph: freed with free", InUse() <= before && deletedCount == 0);

	// Neither glyph nor data: nothing at all.
	std::size_t const quiet = InUse();
	{
		BitFont font;
		Record();
	}
	recording = false;
	Check("empty font: nothing freed", deletedCount == 0 && InUse() == quiet);
}

void TestDeleting()
{
	// The deleting form through the base: the font's frees, then the object.
	BitFont * const font = new BitFont();
	BitFont::InternalData * const data = MakeData(true, true);
	void * const table = data->SymbolTable;
	void * const glyphs = data->Bitmaps;
	font->InternalPTR = data;
	font->DefaultGlyph = static_cast<unsigned char *>(std::malloc(8));
	Record();
	delete font;
	recording = false;
	Check("deleting: the table, the glyphs, the block, the object", deletedCount == 4 && deleted[0] == table
		&& deleted[1] == glyphs && deleted[2] == data && deleted[3] == font);
}

void TestOwned()
{
	// The tests' owned fonts are freed the same way.
	static unsigned short symbols[4] = {0, 1, 2, 0};
	static unsigned char bitmaps[3] = {1, 2, 3};
	BitFont::InternalData shape{};
	shape.SymbolDataSize = 1;
	shape.SymbolTable = symbols;
	shape.Bitmaps = bitmaps;
	BitFont::InternalData * data = nullptr;
	void * table = nullptr;
	void * glyphs = nullptr;
	{
		BitFont font;
		data = W15aFont::Own(font, shape, sizeof bitmaps, 4);
		table = data->SymbolTable;
		glyphs = data->Bitmaps;
		Check("owned: a copy", data->SymbolTable[1] == 1 && data->SymbolTable[0x41] == 0 && data->Bitmaps[2] == 3
			&& font.GetCharacterBitmap(2) == data->Bitmaps + 1);
		Record();
	}
	recording = false;
	Check("owned: freed by the destructor", deletedCount == 3 && deleted[0] == table && deleted[1] == glyphs
		&& deleted[2] == data);
}

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (recording && block != nullptr && deletedCount < 16) {
		deleted[deletedCount++] = block;
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	::operator delete(block);
}

int main()
{
	static_assert(std::has_virtual_destructor<BitFont>::value, "the destructor is the vtable's slot");
	TestData();
	TestPartialData();
	TestGlyph();
	TestDeleting();
	TestOwned();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
