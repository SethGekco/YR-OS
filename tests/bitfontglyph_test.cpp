// VERIFIES 0x4346C0 (BitFont::GetCharacterBitmap), VERIFIES 0x433CA0
// (BitFont::SetBounds) and VERIFIES 0x434990 (BitFont::UnLock). Expected
// values worked out by hand from the pseudocode.
#include "bitfont/bitfont.h"

#include "graphics/surface.h"
#include "w15a_ownedfont.h"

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

class TestSurface : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override
	{
		++Unlocks;
		return Result;
	}
	int Unlocks = 0;
	bool Result = true;
};

} // namespace

int main()
{
	unsigned short table[128] = {};
	table['A'] = 1;
	table['C'] = 3;
	unsigned char bitmaps[4 * 5] = {};
	BitFont::InternalData data{};
	data.SymbolDataSize = 5;
	data.SymbolTable = table;
	data.Bitmaps = bitmaps;

	BitFont font;
	Check("no font: no glyph", font.GetCharacterBitmap(u'A') == nullptr);
	// Data of its own (the destructor frees it): a copy of the table and the glyphs.
	unsigned char const * const glyphs = W15aFont::Own(font, data, sizeof bitmaps, 128)->Bitmaps;
	Check("first glyph", font.GetCharacterBitmap(u'A') == glyphs);
	Check("third glyph", font.GetCharacterBitmap(u'C') == glyphs + 10);
	Check("unlisted character", font.GetCharacterBitmap(u'B') == nullptr);

	LTRBStruct const bounds{1, 2, 3, 4};
	font.SetBounds(&bounds);
	Check("bounds set", font.Bounds.Left == 1 && font.Bounds.Top == 2 && font.Bounds.Right == 3 && font.Bounds.Bottom == 4);
	font.SetBounds(nullptr);
	Check("bounds cleared", font.Bounds.Left == 0 && font.Bounds.Top == 0 && font.Bounds.Right == 0 && font.Bounds.Bottom == 0);

	TestSurface surface;
	short pixels[4];
	font.pGraphBuffer = pixels;
	font.PitchDiv2 = 320;
	Check("unlock returns the surface's answer", font.UnLock(&surface) && surface.Unlocks == 1);
	Check("unlock forgets the pixels", font.pGraphBuffer == nullptr && font.PitchDiv2 == 0);
	surface.Result = false;
	Check("unlock passes a failure on", !font.UnLock(&surface) && surface.Unlocks == 2);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
