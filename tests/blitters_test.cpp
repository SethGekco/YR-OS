// VERIFIES 0x7BC640 (BlitPlain<unsigned char>::~BlitPlain)
// VERIFIES 0x7BC660 (BlitPlain<unsigned short>::~BlitPlain)
// VERIFIES 0x7BC680 (BlitTrans<unsigned char>::~BlitTrans)
// VERIFIES 0x7BC6A0 (BlitTrans<unsigned short>::~BlitTrans)
// VERIFIES 0x7BC750 (BlitPlain<unsigned char>::Blit_Copy)
// VERIFIES 0x7BC7A0 (BlitPlain<unsigned char>::Blit_Copy_Tinted)
// VERIFIES 0x7BC780 (BlitPlain<unsigned char>::Blit_Move)
// VERIFIES 0x7BC7D0 (BlitPlain<unsigned char>::Blit_Move_Tinted)
// VERIFIES 0x7BC7F0 (BlitPlain<unsigned short>::Blit_Copy)
// VERIFIES 0x7BC840 (BlitPlain<unsigned short>::Blit_Copy_Tinted)
// VERIFIES 0x7BC820 (BlitPlain<unsigned short>::Blit_Move)
// VERIFIES 0x7BC870 (BlitPlain<unsigned short>::Blit_Move_Tinted)
// VERIFIES 0x7BC610 (BlitTrans<unsigned char>::Blit_Copy)
// VERIFIES 0x7BC6F0 (BlitTrans<unsigned char>::Blit_Copy_Tinted)
// VERIFIES 0x7BC6C0 (BlitTrans<unsigned char>::Blit_Move)
// VERIFIES 0x7BC720 (BlitTrans<unsigned char>::Blit_Move_Tinted)
// VERIFIES 0x7BC890 (BlitTrans<unsigned short>::Blit_Copy)
// VERIFIES 0x7BC8F0 (BlitTrans<unsigned short>::Blit_Copy_Tinted)
// VERIFIES 0x7BC8C0 (BlitTrans<unsigned short>::Blit_Move)
// VERIFIES 0x7BC920 (BlitTrans<unsigned short>::Blit_Move_Tinted)
// Expected values by hand: every pixel copied by the plain blitters (the
// forward copy repeating its own output when the destination is four bytes
// ahead of the source, the move not), only the pixels that are not zero by
// the transparent ones.
#include "graphics/blitters.h"

#include <cstdio>
#include <cstring>
#include <memory>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// Calls slot `slot` (1 to 4) of `blitter` for a run of `len` pixels.
void Run(Blitter & blitter, int slot, void * dst, void * src, int len)
{
	unsigned char * const from = static_cast<unsigned char *>(src);
	switch (slot) {
	case 1: blitter.Blit_Copy(dst, from, len, 9, nullptr, nullptr, 3, 7); break;
	case 2: blitter.Blit_Copy_Tinted(dst, from, len, 9, nullptr, nullptr, 3, 7, 0x1234); break;
	case 3: blitter.Blit_Move(dst, from, len, 9, nullptr, nullptr, 3); break;
	default: blitter.Blit_Move_Tinted(dst, from, len, 9, nullptr, nullptr, 3, 0x1234); break;
	}
}

template <typename T>
void Plain(char const * name)
{
	char what[96];
	for (int slot = 1; slot <= 4; ++slot) {
		std::unique_ptr<Blitter> blitter(new BlitPlain<T>());
		// Seven pixels: an odd count, so bytes are left after the dwords.
		T src[7] = {1, 0, 3, 0, 5, 6, 7};
		T dst[9];
		for (T & pixel : dst) {
			pixel = 0x55;
		}
		Run(*blitter, slot, dst + 1, src, 7);
		bool same = dst[0] == 0x55 && dst[8] == 0x55;
		for (int i = 0; i < 7; ++i) {
			same = same && dst[i + 1] == src[i];
		}
		std::snprintf(what, sizeof what, "%s slot %d copies every pixel", name, slot);
		Check(what, same);

		// Nothing for a zero or negative length.
		T untouched[2] = {0x21, 0x22};
		Run(*blitter, slot, untouched, src, 0);
		Run(*blitter, slot, untouched, src, -3);
		std::snprintf(what, sizeof what, "%s slot %d empty run", name, slot);
		Check(what, untouched[0] == 0x21 && untouched[1] == 0x22);

		// Overlap: the destination four bytes ahead of the source, twelve
		// bytes copied. The forward copy (slots 1 and 2) repeats the first
		// dword; the move (slots 3 and 4) shifts the run.
		unsigned char bytes[16];
		for (int i = 0; i < 16; ++i) {
			bytes[i] = static_cast<unsigned char>(i + 1);
		}
		Run(*blitter, slot, bytes + 4, bytes, static_cast<int>(12 / sizeof(T)));
		unsigned char want[16];
		for (int i = 0; i < 16; ++i) {
			if (i < 4) {
				want[i] = static_cast<unsigned char>(i + 1);
			} else if (slot <= 2) {
				want[i] = static_cast<unsigned char>(i % 4 + 1);
			} else {
				want[i] = static_cast<unsigned char>(i - 4 + 1);
			}
		}
		std::snprintf(what, sizeof what, "%s slot %d overlap", name, slot);
		Check(what, std::memcmp(bytes, want, 16) == 0);
	}
}

template <typename T>
void Trans(char const * name)
{
	char what[96];
	for (int slot = 1; slot <= 4; ++slot) {
		std::unique_ptr<Blitter> blitter(new BlitTrans<T>());
		T src[7] = {1, 0, 3, 0, 0, 6, static_cast<T>(~T(0))};
		T dst[9];
		for (T & pixel : dst) {
			pixel = 0x55;
		}
		Run(*blitter, slot, dst + 1, src, 7);
		T const want[9] = {0x55, 1, 0x55, 3, 0x55, 0x55, 6, static_cast<T>(~T(0)), 0x55};
		std::snprintf(what, sizeof what, "%s slot %d skips zero pixels", name, slot);
		Check(what, std::memcmp(dst, want, sizeof want) == 0);

		T untouched[2] = {0x21, 0x22};
		Run(*blitter, slot, untouched, src, 0);
		Run(*blitter, slot, untouched, src, -3);
		std::snprintf(what, sizeof what, "%s slot %d empty run", name, slot);
		Check(what, untouched[0] == 0x21 && untouched[1] == 0x22);
	}
}

} // namespace

int main()
{
	Plain<unsigned char>("BlitPlain<unsigned char>");
	Plain<unsigned short>("BlitPlain<unsigned short>");
	Trans<unsigned char>("BlitTrans<unsigned char>");
	Trans<unsigned short>("BlitTrans<unsigned short>");

	// A 16-bit pixel whose low byte alone is zero is not transparent.
	{
		BlitTrans<unsigned short> blitter;
		unsigned short src[2] = {0x0100, 0x0001};
		unsigned short dst[2] = {0x7777, 0x7777};
		blitter.Blit_Copy(dst, reinterpret_cast<unsigned char *>(src), 2, 0, nullptr, nullptr, 0, 0);
		Check("BlitTrans<unsigned short> whole pixel tested", dst[0] == 0x0100 && dst[1] == 0x0001);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
