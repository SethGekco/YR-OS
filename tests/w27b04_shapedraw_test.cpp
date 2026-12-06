// Drawing::BitBlitRLEWhole (0x4379A0). Expected values by hand from the
// disassembly: a __fastcall (dest in ECX, destRect in EDX, seven stack
// words, `ret 0x1C`); the source's GetRect (slot 30) is asked first into
// one local, the destination's into another, and their ANSWERS (EAX) are
// handed on: BitBlitRLE (0x437A10) gets dest, the dest's answer, destRect,
// source, the source's answer, sourceRect, the blitter, zAdjust,
// zGradient, brightness, the ninth word, then 0, 0, 0, 0 (no depth shape,
// no offsets, tint 0); its answer is returned. The rows below are worked
// out from BitBlitRLE's disassembly (separately verified): rectangles
// relative to the clip's corner, a line's first word its length, the run
// handed line + 2, the dither 0, 3, 0 without an alpha buffer.
#include "w10a_world.h"

#include "drawing/shapedraw.h"
#include "graphics/blitters.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace W10a;

namespace {

std::string Asked; // whose GetRect was asked, in order

// A surface whose GetRect answers a rectangle of its own (not the
// caller's buffer, which gets a poisoned one).
class Probe : public BSurface
{
public:
	Probe(int width, int height, char name, RectangleStruct whole)
		: BSurface(width, height, 1, nullptr), Name(name), Whole(whole) {}
	RectangleStruct * GetRect(RectangleStruct * rect) const override
	{
		Asked.push_back(Name);
		*rect = RectangleStruct{-50, -50, 1, 1};
		return &Whole;
	}
	char Name;
	mutable RectangleStruct Whole;
};

struct Run
{
	int Slot;
	void * Dst;
	unsigned char * Src;
	int Len;
	int Line;
	int Z;
	unsigned short * ZBuf;
	unsigned short * ABuf;
	int Alvl;
	int Warp;
	unsigned char * ZAdjust;
	unsigned short Tint;
	bool operator==(Run const & o) const
	{
		return Slot == o.Slot && Dst == o.Dst && Src == o.Src && Len == o.Len && Line == o.Line && Z == o.Z
			&& ZBuf == o.ZBuf && ABuf == o.ABuf && Alvl == o.Alvl && Warp == o.Warp && ZAdjust == o.ZAdjust
			&& Tint == o.Tint;
	}
};

struct RLERecorder final : RLEBlitter
{
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		Runs.push_back(Run{1, dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust, 0});
	}
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust, unsigned short tint) override
	{
		Runs.push_back(Run{2, dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust, tint});
	}
	std::vector<Run> Runs;
};

unsigned char * Pixels(BSurface & surface)
{
	return static_cast<unsigned char *>(surface.Buffer.Block);
}

// Three RLE lines of six bytes (the length word, four bytes).
void FillLines(Probe & source)
{
	unsigned char * p = Pixels(source);
	for (int i = 0; i < 3; ++i) {
		p[i * 6] = 6;
		p[i * 6 + 1] = 0;
		std::memset(p + i * 6 + 2, 0x40 + i, 4);
	}
}

bool Rows(RLERecorder const & rle, Probe & dest, Probe & source, int start, int len, int alvl)
{
	if (rle.Runs.size() != 3) {
		return false;
	}
	for (int i = 0; i < 3; ++i) {
		Run const & r = rle.Runs[static_cast<std::size_t>(i)];
		if (!(r.Slot == 1 && r.Dst == Pixels(dest) + start + 10 * i && r.Src == Pixels(source) + 2 + 6 * i
				&& r.Len == len && r.Line == 0 && r.Z == 0 && r.ZBuf == nullptr && r.ABuf == nullptr && r.Alvl == alvl
				&& r.Warp == (i == 1 ? 3 : 0) && r.ZAdjust == nullptr)) {
			return false;
		}
	}
	return true;
}

void TestWhole()
{
	Probe dest(10, 6, 'D', RectangleStruct{0, 0, 10, 6});
	Probe source(6, 3, 'S', RectangleStruct{0, 0, 4, 3});
	FillLines(source);
	RLERecorder rle;
	RectangleStruct const destRect{2, 1, 4, 3};
	RectangleStruct const sourceRect{0, 0, 4, 3};

	// Three rows of four at (2, 1); the ninth word is not the tint.
	Asked.clear();
	bool drawn = Drawing::BitBlitRLEWhole(&dest, &destRect, &source, &sourceRect, &rle, 0, 0, 700, 0x10005);
	Check("whole: drawn", drawn);
	Check("whole: the source asked first, then the destination", Asked == "SD");
	Check("whole: three plain rows of four at (2, 1)", Rows(rle, dest, source, 12, 4, 700));
	Check("whole: unlocked", dest.LockLevel == 0 && source.LockLevel == 0);

	// The destination's answer is the clip: its corner (1, 1) moves the
	// rows to (3, 2), its width of 5 cuts them to three.
	rle.Runs.clear();
	dest.Whole = RectangleStruct{1, 1, 5, 5};
	Drawing::BitBlitRLEWhole(&dest, &destRect, &source, &sourceRect, &rle, 0, 0, 900, 0);
	Check("whole: clipped by the destination's answer", Rows(rle, dest, source, 23, 3, 900));

	// The source's answer bounds the source: a width of 3 cuts the rows.
	rle.Runs.clear();
	dest.Whole = RectangleStruct{0, 0, 10, 6};
	source.Whole = RectangleStruct{0, 0, 3, 3};
	Drawing::BitBlitRLEWhole(&dest, &destRect, &source, &sourceRect, &rle, 0, 0, 1000, 0);
	Check("whole: bounded by the source's answer", Rows(rle, dest, source, 12, 3, 1000));
	source.Whole = RectangleStruct{0, 0, 4, 3};

	// Nothing to draw: BitBlitRLE's false, after both questions.
	rle.Runs.clear();
	Asked.clear();
	RectangleStruct const empty{2, 1, 0, 3};
	RectangleStruct const emptySource{0, 0, 0, 3};
	drawn = Drawing::BitBlitRLEWhole(&dest, &empty, &source, &emptySource, &rle, 0, 0, 1000, 0);
	Check("whole: empty: false, nothing drawn", !drawn && rle.Runs.empty() && Asked == "SD");

	// With a depth buffer: zAdjust and zGradient handed on in their
	// places, as the direct call with the argument list read above.
	ZBuffer depth(RectangleStruct{0, 0, 10, 6});
	ZBuffer::Instance = &depth;
	rle.Runs.clear();
	Drawing::BitBlitRLEWhole(&dest, &destRect, &source, &sourceRect, &rle, 3, 2, 800, 0x1234);
	std::vector<Run> const whole = rle.Runs;
	RectangleStruct const destAnswer = dest.Whole;
	RectangleStruct const sourceAnswer = source.Whole;
	RLERecorder direct;
	Drawing::BitBlitRLE(&dest, &destAnswer, &destRect, &source, &sourceAnswer, &sourceRect, &direct, 3, 2, 800,
		0x1234, nullptr, 0, 0, 0);
	RLERecorder swapped;
	Drawing::BitBlitRLE(&dest, &destAnswer, &destRect, &source, &sourceAnswer, &sourceRect, &swapped, 2, 3, 800,
		0x1234, nullptr, 0, 0, 0);
	Check("whole depth: three rows with a depth row", whole.size() == 3 && whole[0].ZBuf != nullptr);
	Check("whole depth: as the direct call", whole == direct.Runs);
	Check("whole depth: (the swapped words would differ)", !(whole == swapped.Runs));
	ZBuffer::Instance = nullptr;
	depth.ReleaseSurface();
}

} // namespace

int main()
{
	// VERIFIES 0x4379A0
	TestWhole();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
