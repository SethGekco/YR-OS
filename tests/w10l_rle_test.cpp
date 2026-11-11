// The run-length blitters without the alpha buffer (wave 10b, lower range):
// for each of the 33 classes its deleting destructor, Blit_Copy and
// Blit_Copy_Tinted, in the order of graphics/rleblitters.h.
// VERIFIES 0x499D80
// VERIFIES 0x491820
// VERIFIES 0x4918A0
// VERIFIES 0x49A760
// VERIFIES 0x4960A0
// VERIFIES 0x496130
// VERIFIES 0x499DC0
// VERIFIES 0x4918E0
// VERIFIES 0x491970
// VERIFIES 0x49A780
// VERIFIES 0x496170
// VERIFIES 0x496210
// VERIFIES 0x49A7A0
// VERIFIES 0x496250
// VERIFIES 0x4962D0
// VERIFIES 0x49A7C0
// VERIFIES 0x496310
// VERIFIES 0x4963B0
// VERIFIES 0x49A7E0
// VERIFIES 0x4963F0
// VERIFIES 0x496490
// VERIFIES 0x49A800
// VERIFIES 0x4964D0
// VERIFIES 0x496570
// VERIFIES 0x499DE0
// VERIFIES 0x4919B0
// VERIFIES 0x491A30
// VERIFIES 0x499E00
// VERIFIES 0x491A70
// VERIFIES 0x491B00
// VERIFIES 0x499E20
// VERIFIES 0x491B40
// VERIFIES 0x491C10
// VERIFIES 0x49A820
// VERIFIES 0x4965B0
// VERIFIES 0x496690
// VERIFIES 0x499E40
// VERIFIES 0x491C50
// VERIFIES 0x491D50
// VERIFIES 0x49A840
// VERIFIES 0x4966D0
// VERIFIES 0x4967E0
// VERIFIES 0x49A860
// VERIFIES 0x496820
// VERIFIES 0x4968F0
// VERIFIES 0x49A880
// VERIFIES 0x496930
// VERIFIES 0x496A40
// VERIFIES 0x49A8A0
// VERIFIES 0x496A80
// VERIFIES 0x496B80
// VERIFIES 0x49A8C0
// VERIFIES 0x496BC0
// VERIFIES 0x496CD0
// VERIFIES 0x499E60
// VERIFIES 0x491D90
// VERIFIES 0x491E60
// VERIFIES 0x499E80
// VERIFIES 0x491EA0
// VERIFIES 0x491F90
// VERIFIES 0x49A8E0
// VERIFIES 0x496D10
// VERIFIES 0x496E20
// VERIFIES 0x49A900
// VERIFIES 0x496E60
// VERIFIES 0x496F70
// VERIFIES 0x49A920
// VERIFIES 0x496FB0
// VERIFIES 0x4970C0
// VERIFIES 0x499EA0
// VERIFIES 0x491FD0
// VERIFIES 0x4920C0
// VERIFIES 0x49A940
// VERIFIES 0x497100
// VERIFIES 0x4971F0
// VERIFIES 0x499EC0
// VERIFIES 0x492100
// VERIFIES 0x492210
// VERIFIES 0x49A960
// VERIFIES 0x497230
// VERIFIES 0x497350
// VERIFIES 0x49A980
// VERIFIES 0x497390
// VERIFIES 0x497470
// VERIFIES 0x49A9A0
// VERIFIES 0x4974B0
// VERIFIES 0x4975D0
// VERIFIES 0x49A9C0
// VERIFIES 0x497610
// VERIFIES 0x497720
// VERIFIES 0x49A9E0
// VERIFIES 0x497760
// VERIFIES 0x497880
// VERIFIES 0x499EE0
// VERIFIES 0x492250
// VERIFIES 0x492330
// VERIFIES 0x499F00
// VERIFIES 0x492370
// VERIFIES 0x492480
//
// Expected values from a small Python model written from the pseudocode
// (kept with the header's generator in re/briefs/w10l-tools/): three calls
// per class over one compressed line (transparent runs and pixels), with
// and without pixels passed over at the start (one of them overshooting),
// on a depth ring of 16 words entered near its end so that the pointer
// wraps.
#include "graphics/rleblitters.h"

#include <cstdio>
#include <cstring>
#include <memory>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using Byte = unsigned char;
using Word = unsigned short;

Byte Source[32] = {3, 0, 2, 7, 9, 0, 3, 200, 1, 0, 1, 5, 6, 0, 2, 8, 9, 10, 11, 12, 0, 3, 13, 14, 15, 16, 0, 9, 17, 18, 0, 40};
Word const Ring[16] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
Byte Adjust[40] = {0, 1, 254, 3, 252, 5, 0, 255, 2, 253, 4, 0, 6, 250, 1, 255, 0, 2, 254, 3, 253, 4, 252, 5, 251, 6, 250, 7, 249, 8, 248, 9, 247, 0, 1, 2, 3, 4, 5, 6};

constexpr int Pixels = 28;
constexpr int Margin = 2; // the destination starts two pixels in (a negative warp reads before it)

Word Palette16[256];
Byte Palette8[256];
Byte Remap[256];
Byte RemapBytes[256];
Byte * RemapPointer = Remap;
constexpr Word Half = 0x7BEF;
constexpr Word Quarter = 0x39E7;

template <typename T>
T Start_Pixel(int i)
{
	return sizeof(T) == 2 ? static_cast<T>(i * 0x1111 + 0x0F0F) : static_cast<T>(i * 13 + 5);
}

struct Call
{
	int Len;
	int Line;
	int ZBase;
	int ZStart;
	int Warp;
};
Call const Calls[3] = {{12, 0, 100, 13, 0}, {12, 2, 100, 3, 1}, {9, 5, 101, 14, -1}};

// One class, one call: Blit_Copy against the model's pixels and depth
// words, then Blit_Copy_Tinted from the same start against the same.
template <typename T>
void Run(char const * name, RLEBlitter & blitter, int call, T const * pixels, Word const * depths)
{
	Call const & c = Calls[call];
	for (int pass = 0; pass < 2; ++pass) {
		T out[Pixels + 2 * Margin];
		for (int i = 0; i < Pixels + 2 * Margin; ++i) {
			out[i] = Start_Pixel<T>(i);
		}
		Word ring[16];
		std::memcpy(ring, Ring, sizeof(ring));
		ZBuffer depth{};
		depth.BufferTail = ring + 16;
		depth.BufferSize = sizeof(ring);
		ZBuffer * const saved = ZBuffer::Instance;
		ZBuffer::Instance = &depth;
		if (pass == 0) {
			blitter.Blit_Copy(out + Margin, Source, c.Len, c.Line, c.ZBase, ring + c.ZStart, nullptr, 0, c.Warp, Adjust);
		} else {
			blitter.Blit_Copy_Tinted(out + Margin, Source, c.Len, c.Line, c.ZBase, ring + c.ZStart, nullptr, 0, c.Warp,
				Adjust, 0x1234);
		}
		ZBuffer::Instance = saved;
		bool same = true;
		for (int i = 0; i < Pixels + 2 * Margin; ++i) {
			same = same && out[i] == pixels[i];
		}
		bool sameDepth = true;
		for (int i = 0; i < 16; ++i) {
			sameDepth = sameDepth && ring[i] == depths[i];
		}
		if (!same || !sameDepth) {
			std::printf("FAIL %s call %d %s:%s%s\n", name, call, pass == 0 ? "Blit_Copy" : "Blit_Copy_Tinted",
				same ? "" : " pixels", sameDepth ? "" : " depth");
			++failures;
		}
	}
}

} // namespace

int main()
{
	for (int i = 0; i < 256; ++i) {
		Palette16[i] = static_cast<Word>(i * 0x0123 + 0x4567);
		Palette8[i] = static_cast<Byte>(i * 7 + 3);
		Remap[i] = static_cast<Byte>(i * 5 + 1);
		RemapBytes[i] = static_cast<Byte>(i * 11 + 2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransXlat<unsigned char>(Palette8));
		static Byte const pixels0[] = {5, 18, 24, 44, 57, 52, 66, 96, 109, 122, 123, 10, 161, 38, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransXlat<unsigned char>", *blitter, 0, pixels0, depths0);
		static Byte const pixels1[] = {5, 18, 31, 52, 66, 70, 83, 96, 123, 10, 135, 38, 45, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransXlat<unsigned char>", *blitter, 1, pixels1, depths1);
		static Byte const pixels2[] = {5, 18, 31, 44, 57, 123, 10, 96, 38, 45, 135, 148, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransXlat<unsigned char>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransXlat<unsigned short>(Palette16));
		static Word const pixels0[] = {3855, 8224, 18640, 16962, 21331, 19804, 20386, 34438, 38807, 43176, 10431, 18058, 56283, 19222, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransXlat<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 19804, 20386, 25700, 30069, 34438, 10431, 18058, 47545, 19222, 19513, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransXlat<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 10431, 18058, 34438, 19222, 19513, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransXlat<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransZRemapXlat<unsigned char>(&RemapPointer, Palette8));
		static Byte const pixels0[] = {5, 18, 115, 44, 57, 255, 69, 96, 109, 122, 98, 45, 161, 185, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransZRemapXlat<unsigned char>", *blitter, 0, pixels0, depths0);
		static Byte const pixels1[] = {5, 18, 31, 255, 69, 70, 83, 96, 98, 45, 135, 185, 220, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransZRemapXlat<unsigned char>", *blitter, 1, pixels1, depths1);
		static Byte const pixels2[] = {5, 18, 31, 44, 57, 98, 45, 96, 185, 220, 135, 148, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransZRemapXlat<unsigned char>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransZRemapXlat<unsigned short>(&RemapPointer, Palette16));
		static Word const pixels0[] = {3855, 8224, 22423, 16962, 21331, 28243, 31153, 34438, 38807, 43176, 20034, 19513, 56283, 25333, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransZRemapXlat<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 28243, 31153, 25700, 30069, 34438, 20034, 19513, 47545, 25333, 26788, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransZRemapXlat<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 20034, 19513, 34438, 25333, 26788, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransZRemapXlat<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransDarken<unsigned short>(Half));
		static Word const pixels0[] = {3855, 8224, 6280, 16962, 21331, 12834, 15018, 34438, 38807, 43176, 22732, 24933, 56283, 29286, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransDarken<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 8481, 10665, 25700, 30069, 34438, 19403, 20548, 47545, 24933, 27117, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransDarken<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 12834, 15018, 34438, 19403, 20548, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransDarken<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransLucent75<unsigned short>(Palette16, Quarter));
		static Word const pixels0[] = {3855, 8224, 10480, 16962, 21331, 23626, 23983, 34438, 38807, 43176, 33113, 41864, 56283, 48174, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent75<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 17095, 17452, 25700, 30069, 34438, 28118, 35336, 47545, 41643, 41912, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent75<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 21290, 23921, 34438, 30324, 35180, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent75<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransLucent50<unsigned short>(Palette16, Half));
		static Word const pixels0[] = {3855, 8224, 14576, 16962, 21331, 21712, 24171, 34438, 38807, 43176, 26907, 33962, 56283, 37873, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent50<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 17359, 19818, 25700, 30069, 34438, 23578, 29577, 47545, 33520, 35833, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent50<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 17009, 24047, 34438, 27990, 29264, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent50<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransLucent25<unsigned short>(Palette16, Quarter));
		static Word const pixels0[] = {3855, 8224, 14512, 16962, 21331, 19670, 20197, 34438, 38807, 43176, 16603, 25992, 56283, 27506, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent25<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 17493, 18020, 25700, 30069, 34438, 14938, 23816, 47545, 25329, 25592, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent25<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 12662, 20011, 34438, 21556, 23348, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent25<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransRemapDest<unsigned char>(RemapBytes));
		static Byte const pixels0[] = {5, 18, 87, 44, 57, 4, 147, 96, 109, 122, 207, 94, 161, 124, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransRemapDest<unsigned char>", *blitter, 0, pixels0, depths0);
		static Byte const pixels1[] = {5, 18, 31, 230, 117, 70, 83, 96, 177, 64, 135, 94, 237, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransRemapDest<unsigned char>", *blitter, 1, pixels1, depths1);
		static Byte const pixels2[] = {5, 18, 31, 44, 57, 4, 147, 96, 177, 64, 135, 148, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransRemapDest<unsigned char>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransRemapXlat<unsigned char>(RemapBytes, Palette8));
		static Byte const pixels0[] = {5, 18, 248, 44, 57, 44, 198, 96, 109, 122, 57, 94, 161, 146, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransRemapXlat<unsigned char>", *blitter, 0, pixels0, depths0);
		static Byte const pixels1[] = {5, 18, 31, 44, 198, 70, 83, 96, 57, 94, 135, 146, 223, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransRemapXlat<unsigned char>", *blitter, 1, pixels1, depths1);
		static Byte const pixels2[] = {5, 18, 31, 44, 57, 57, 94, 96, 146, 223, 135, 148, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransRemapXlat<unsigned char>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransXlatZRead<unsigned char>(Palette8));
		static Byte const pixels0[] = {5, 18, 31, 44, 57, 70, 66, 96, 109, 122, 123, 148, 161, 38, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransXlatZRead<unsigned char>", *blitter, 0, pixels0, depths0);
		static Byte const pixels1[] = {5, 18, 31, 44, 66, 70, 83, 96, 109, 10, 135, 38, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransXlatZRead<unsigned char>", *blitter, 1, pixels1, depths1);
		static Byte const pixels2[] = {5, 18, 31, 44, 57, 123, 83, 96, 109, 45, 135, 148, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransXlatZRead<unsigned char>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransXlatZRead<unsigned short>(Palette16));
		static Word const pixels0[] = {3855, 8224, 12593, 16962, 21331, 25700, 20386, 34438, 38807, 43176, 10431, 51914, 56283, 19222, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransXlatZRead<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 16962, 20386, 25700, 30069, 34438, 38807, 18058, 47545, 19222, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransXlatZRead<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 10431, 30069, 34438, 38807, 19513, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransXlatZRead<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransZRemapXlatZRead<unsigned char>(&RemapPointer, Palette8));
		static Byte const pixels0[] = {5, 18, 31, 44, 57, 70, 69, 96, 109, 122, 98, 148, 161, 185, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransZRemapXlatZRead<unsigned char>", *blitter, 0, pixels0, depths0);
		static Byte const pixels1[] = {5, 18, 31, 44, 69, 70, 83, 96, 109, 45, 135, 185, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransZRemapXlatZRead<unsigned char>", *blitter, 1, pixels1, depths1);
		static Byte const pixels2[] = {5, 18, 31, 44, 57, 98, 83, 96, 109, 220, 135, 148, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransZRemapXlatZRead<unsigned char>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransZRemapXlatZRead<unsigned short>(&RemapPointer, Palette16));
		static Word const pixels0[] = {3855, 8224, 12593, 16962, 21331, 25700, 31153, 34438, 38807, 43176, 20034, 51914, 56283, 25333, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransZRemapXlatZRead<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 16962, 31153, 25700, 30069, 34438, 38807, 19513, 47545, 25333, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransZRemapXlatZRead<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 20034, 30069, 34438, 38807, 26788, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransZRemapXlatZRead<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransDarkenZRead<unsigned short>(Half));
		static Word const pixels0[] = {3855, 8224, 12593, 16962, 21331, 25700, 15018, 34438, 38807, 43176, 22732, 51914, 56283, 29286, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransDarkenZRead<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 16962, 10665, 25700, 30069, 34438, 38807, 20548, 47545, 24933, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransDarkenZRead<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 12834, 30069, 34438, 38807, 20548, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransDarkenZRead<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransLucent75ZRead<unsigned short>(Palette16, Quarter));
		static Word const pixels0[] = {3855, 8224, 12593, 16962, 21331, 25700, 23983, 34438, 38807, 43176, 33113, 51914, 56283, 48174, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent75ZRead<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 16962, 17452, 25700, 30069, 34438, 38807, 35336, 47545, 41643, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent75ZRead<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 21290, 30069, 34438, 38807, 35180, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent75ZRead<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransLucent50ZRead<unsigned short>(Palette16, Half));
		static Word const pixels0[] = {3855, 8224, 12593, 16962, 21331, 25700, 24171, 34438, 38807, 43176, 26907, 51914, 56283, 37873, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent50ZRead<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 16962, 19818, 25700, 30069, 34438, 38807, 29577, 47545, 33520, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent50ZRead<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 17009, 30069, 34438, 38807, 29264, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent50ZRead<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransLucent25ZRead<unsigned short>(Palette16, Quarter));
		static Word const pixels0[] = {3855, 8224, 12593, 16962, 21331, 25700, 20197, 34438, 38807, 43176, 16603, 51914, 56283, 27506, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent25ZRead<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 16962, 18020, 25700, 30069, 34438, 38807, 23816, 47545, 25329, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent25ZRead<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 12662, 30069, 34438, 38807, 23348, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent25ZRead<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransRemapDestZRead<unsigned char>(RemapBytes));
		static Byte const pixels0[] = {5, 18, 31, 44, 57, 70, 147, 96, 109, 122, 207, 148, 161, 124, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransRemapDestZRead<unsigned char>", *blitter, 0, pixels0, depths0);
		static Byte const pixels1[] = {5, 18, 31, 44, 117, 70, 83, 96, 109, 64, 135, 94, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransRemapDestZRead<unsigned char>", *blitter, 1, pixels1, depths1);
		static Byte const pixels2[] = {5, 18, 31, 44, 57, 4, 83, 96, 109, 64, 135, 148, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransRemapDestZRead<unsigned char>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransRemapXlatZRead<unsigned char>(RemapBytes, Palette8));
		static Byte const pixels0[] = {5, 18, 31, 44, 57, 70, 198, 96, 109, 122, 57, 148, 161, 146, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransRemapXlatZRead<unsigned char>", *blitter, 0, pixels0, depths0);
		static Byte const pixels1[] = {5, 18, 31, 44, 198, 70, 83, 96, 109, 94, 135, 146, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransRemapXlatZRead<unsigned char>", *blitter, 1, pixels1, depths1);
		static Byte const pixels2[] = {5, 18, 31, 44, 57, 57, 83, 96, 109, 223, 135, 148, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransRemapXlatZRead<unsigned char>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransLucent75ZReadWarp<unsigned short>(Palette16, Quarter));
		static Word const pixels0[] = {3855, 8224, 12593, 16962, 21331, 25700, 23983, 34438, 38807, 43176, 33113, 51914, 56283, 48174, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent75ZReadWarp<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 16962, 23779, 25700, 30069, 34438, 38807, 35540, 47545, 41847, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent75ZReadWarp<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 14963, 30069, 34438, 38807, 30389, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent75ZReadWarp<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransLucent50ZReadWarp<unsigned short>(Palette16, Half));
		static Word const pixels0[] = {3855, 8224, 12593, 16962, 21331, 25700, 24171, 34438, 38807, 43176, 26907, 51914, 56283, 37873, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent50ZReadWarp<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 16962, 21987, 25700, 30069, 34438, 38807, 31761, 47545, 35704, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent50ZReadWarp<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 14840, 30069, 34438, 38807, 28119, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent50ZReadWarp<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransLucent25ZReadWarp<unsigned short>(Palette16, Quarter));
		static Word const pixels0[] = {3855, 8224, 12593, 16962, 21331, 25700, 20197, 34438, 38807, 43176, 16603, 51914, 56283, 27506, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent25ZReadWarp<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 16962, 20129, 25700, 30069, 34438, 38807, 23884, 47545, 25397, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent25ZReadWarp<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 10553, 30069, 34438, 38807, 21751, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 105, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent25ZReadWarp<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransXlatZReadWrite<unsigned char>(Palette8));
		static Byte const pixels0[] = {5, 18, 31, 44, 57, 70, 66, 96, 109, 122, 123, 148, 161, 38, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths0[] = {95, 104, 100, 101, 99, 98, 80, 100, 100, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransXlatZReadWrite<unsigned char>", *blitter, 0, pixels0, depths0);
		static Byte const pixels1[] = {5, 18, 31, 44, 66, 70, 83, 96, 109, 10, 135, 38, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths1[] = {95, 105, 100, 101, 99, 99, 80, 100, 110, 90, 100, 98, 98, 97, 103, 96};
		Run<Byte>("RLEBlitTransXlatZReadWrite<unsigned char>", *blitter, 1, pixels1, depths1);
		static Byte const pixels2[] = {5, 18, 31, 44, 57, 123, 83, 96, 109, 45, 135, 148, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths2[] = {95, 98, 100, 101, 99, 102, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransXlatZReadWrite<unsigned char>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransXlatZReadWrite<unsigned short>(Palette16));
		static Word const pixels0[] = {3855, 8224, 12593, 16962, 21331, 25700, 20386, 34438, 38807, 43176, 10431, 51914, 56283, 19222, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 104, 100, 101, 99, 98, 80, 100, 100, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransXlatZReadWrite<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 16962, 20386, 25700, 30069, 34438, 38807, 18058, 47545, 19222, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 99, 80, 100, 110, 90, 100, 98, 98, 97, 103, 96};
		Run<Word>("RLEBlitTransXlatZReadWrite<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 10431, 30069, 34438, 38807, 19513, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 98, 100, 101, 99, 102, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransXlatZReadWrite<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransZRemapXlatZReadWrite<unsigned char>(&RemapPointer, Palette8));
		static Byte const pixels0[] = {5, 18, 31, 44, 57, 70, 69, 96, 109, 122, 98, 148, 161, 185, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths0[] = {95, 101, 100, 101, 99, 94, 80, 100, 98, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransZRemapXlatZReadWrite<unsigned char>", *blitter, 0, pixels0, depths0);
		static Byte const pixels1[] = {5, 18, 31, 44, 69, 70, 83, 96, 109, 122, 135, 185, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths1[] = {95, 105, 100, 101, 99, 97, 80, 100, 110, 90, 102, 98, 106, 97, 103, 96};
		Run<Byte>("RLEBlitTransZRemapXlatZReadWrite<unsigned char>", *blitter, 1, pixels1, depths1);
		static Byte const pixels2[] = {5, 18, 31, 44, 57, 98, 45, 96, 109, 220, 135, 148, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths2[] = {95, 105, 101, 101, 99, 101, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransZRemapXlatZReadWrite<unsigned char>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransZRemapXlatZReadWrite<unsigned short>(&RemapPointer, Palette16));
		static Word const pixels0[] = {3855, 8224, 12593, 16962, 21331, 25700, 31153, 34438, 38807, 43176, 20034, 51914, 56283, 25333, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 101, 100, 101, 99, 94, 80, 100, 98, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransZRemapXlatZReadWrite<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 16962, 31153, 25700, 30069, 34438, 38807, 43176, 47545, 25333, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 97, 80, 100, 110, 90, 102, 98, 106, 97, 103, 96};
		Run<Word>("RLEBlitTransZRemapXlatZReadWrite<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 20034, 19513, 34438, 38807, 26788, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 105, 101, 101, 99, 101, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransZRemapXlatZReadWrite<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransDarkenZReadWrite<unsigned short>(Half));
		static Word const pixels0[] = {3855, 8224, 12593, 16962, 21331, 25700, 15018, 34438, 38807, 43176, 22732, 51914, 56283, 29286, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 104, 100, 101, 99, 98, 80, 100, 100, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransDarkenZReadWrite<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 16962, 10665, 25700, 30069, 34438, 38807, 20548, 47545, 24933, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 99, 80, 100, 110, 90, 100, 98, 98, 97, 103, 96};
		Run<Word>("RLEBlitTransDarkenZReadWrite<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 12834, 30069, 34438, 38807, 20548, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 98, 100, 101, 99, 102, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransDarkenZReadWrite<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransLucent75ZReadWrite<unsigned short>(Palette16, Quarter));
		static Word const pixels0[] = {3855, 8224, 12593, 16962, 21331, 23626, 30069, 34438, 38807, 43176, 47545, 41864, 56283, 48174, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 104, 95, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 99, 96};
		Run<Word>("RLEBlitTransLucent75ZReadWrite<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 16962, 17452, 25700, 30069, 34438, 38807, 35336, 47545, 41643, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 99, 80, 97, 104, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent75ZReadWrite<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 21290, 30069, 34438, 38807, 35180, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 98, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 101, 96};
		Run<Word>("RLEBlitTransLucent75ZReadWrite<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransLucent50ZReadWrite<unsigned short>(Palette16, Half));
		static Word const pixels0[] = {3855, 8224, 12593, 16962, 21331, 25700, 24171, 34438, 38807, 43176, 26907, 51914, 56283, 37873, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 104, 100, 101, 99, 98, 80, 100, 100, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent50ZReadWrite<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 16962, 19818, 25700, 30069, 34438, 38807, 29577, 47545, 33520, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 99, 80, 100, 110, 90, 100, 98, 98, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent50ZReadWrite<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 17009, 30069, 34438, 38807, 29264, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 98, 100, 101, 99, 102, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent50ZReadWrite<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransLucent25ZReadWrite<unsigned short>(Palette16, Quarter));
		static Word const pixels0[] = {3855, 8224, 12593, 16962, 21331, 19670, 30069, 34438, 38807, 43176, 47545, 25992, 56283, 27506, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths0[] = {95, 104, 95, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 99, 96};
		Run<Word>("RLEBlitTransLucent25ZReadWrite<unsigned short>", *blitter, 0, pixels0, depths0);
		static Word const pixels1[] = {3855, 8224, 12593, 16962, 18020, 25700, 30069, 34438, 38807, 23816, 47545, 25329, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths1[] = {95, 105, 100, 101, 99, 99, 80, 97, 104, 90, 102, 98, 100, 97, 103, 96};
		Run<Word>("RLEBlitTransLucent25ZReadWrite<unsigned short>", *blitter, 1, pixels1, depths1);
		static Word const pixels2[] = {3855, 8224, 12593, 16962, 21331, 12662, 30069, 34438, 38807, 23348, 47545, 51914, 56283, 60652, 65021, 3854, 8223, 12592, 16961, 21330, 25699, 30068, 34437, 38806, 43175, 47544, 51913, 56282, 60651, 65020, 3853, 8222};
		static Word const depths2[] = {95, 98, 100, 101, 99, 120, 80, 100, 110, 90, 102, 98, 100, 97, 101, 96};
		Run<Word>("RLEBlitTransLucent25ZReadWrite<unsigned short>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransRemapDestZReadWrite<unsigned char>(RemapBytes));
		static Byte const pixels0[] = {5, 18, 31, 44, 57, 70, 147, 96, 109, 122, 207, 148, 161, 124, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths0[] = {95, 101, 100, 101, 99, 94, 80, 100, 98, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransRemapDestZReadWrite<unsigned char>", *blitter, 0, pixels0, depths0);
		static Byte const pixels1[] = {5, 18, 31, 44, 117, 70, 83, 96, 109, 122, 135, 94, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths1[] = {95, 105, 100, 101, 99, 97, 80, 100, 110, 90, 102, 98, 106, 97, 103, 96};
		Run<Byte>("RLEBlitTransRemapDestZReadWrite<unsigned char>", *blitter, 1, pixels1, depths1);
		static Byte const pixels2[] = {5, 18, 31, 44, 57, 4, 147, 96, 109, 64, 135, 148, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths2[] = {95, 105, 101, 101, 99, 101, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransRemapDestZReadWrite<unsigned char>", *blitter, 2, pixels2, depths2);
	}
	{
		std::unique_ptr<RLEBlitter> blitter(new RLEBlitTransRemapXlatZReadWrite<unsigned char>(RemapBytes, Palette8));
		static Byte const pixels0[] = {5, 18, 31, 44, 57, 70, 198, 96, 109, 122, 57, 148, 161, 146, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths0[] = {95, 104, 100, 101, 99, 98, 80, 100, 100, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransRemapXlatZReadWrite<unsigned char>", *blitter, 0, pixels0, depths0);
		static Byte const pixels1[] = {5, 18, 31, 44, 198, 70, 83, 96, 109, 94, 135, 146, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths1[] = {95, 105, 100, 101, 99, 99, 80, 100, 110, 90, 100, 98, 98, 97, 103, 96};
		Run<Byte>("RLEBlitTransRemapXlatZReadWrite<unsigned char>", *blitter, 1, pixels1, depths1);
		static Byte const pixels2[] = {5, 18, 31, 44, 57, 57, 83, 96, 109, 223, 135, 148, 161, 174, 187, 200, 213, 226, 239, 252, 9, 22, 35, 48, 61, 74, 87, 100, 113, 126, 139, 152};
		static Word const depths2[] = {95, 98, 100, 101, 99, 102, 80, 100, 110, 90, 102, 98, 100, 97, 103, 96};
		Run<Byte>("RLEBlitTransRemapXlatZReadWrite<unsigned char>", *blitter, 2, pixels2, depths2);
	}
	// The destructor through the base (slot 0): nothing to see but that it
	// runs (every `blitter` above went that way).
	Check("classes run", true);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
