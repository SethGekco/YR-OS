// Drawing::BitBlit (0x437350) hands BitBlitClip (0x4373B0) the rectangles
// the surfaces' GetRect (slot 30, +0x78) ANSWER, not the locals it gave
// them. Expected by hand from the disassembly: the source is asked first
// (into [esp+0x24]); its answer (EAX) is pushed as BitBlitClip's source
// bounds; the destination is asked next (into [esp+0x40]) and its answer
// goes in EDX as the destination clip. A surface whose GetRect fills the
// caller's buffer with a rectangle that draws nothing and answers one of
// its own shows which is used. (Wave 27b's BitBlitRLEWhole check, 0x4379A0,
// found the same pattern.)
#include "w10a_world.h"

#include "drawing/shapedraw.h"
#include "graphics/blitters.h"
#include "graphics/surface.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace W10a;

namespace {

std::string Asked;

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

struct Recorder final : Blitter
{
	void Blit_Copy(void * dst, unsigned char * src, int len, int, unsigned short *, unsigned short *, int,
		int) override
	{
		Runs.push_back({dst, src, len});
	}
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int, unsigned short *, unsigned short *, int,
		int, unsigned short) override
	{
		Runs.push_back({dst, src, len});
	}
	void Blit_Move(void * dst, unsigned char * src, int len, int, unsigned short *, unsigned short *,
		int) override
	{
		Runs.push_back({dst, src, len});
	}
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int, unsigned short *, unsigned short *, int,
		unsigned short) override
	{
		Runs.push_back({dst, src, len});
	}
	struct Run
	{
		void * Dst;
		unsigned char * Src;
		int Len;
	};
	std::vector<Run> Runs;
};

unsigned char * Pixels(BSurface & surface)
{
	return static_cast<unsigned char *>(surface.Buffer.Block);
}

void TestAnswers()
{
	Probe dest(10, 6, 'D', RectangleStruct{0, 0, 10, 6});
	Probe source(6, 4, 'S', RectangleStruct{0, 0, 6, 4});
	RectangleStruct const destRect{2, 1, 3, 2};
	RectangleStruct const sourceRect{0, 0, 3, 2};
	Recorder blitter;

	// Both answers whole: two rows of three at (2, 1), the source first.
	bool drawn = Drawing::BitBlit(&dest, &destRect, &source, &sourceRect, &blitter, 0, 0, 1000, 0);
	Check("answers: drawn, the source asked first", drawn && Asked == "SD");
	Check("answers: two rows of three at (2, 1)", blitter.Runs.size() == 2
		&& blitter.Runs[0].Dst == Pixels(dest) + 12 && blitter.Runs[1].Dst == Pixels(dest) + 22
		&& blitter.Runs[0].Src == Pixels(source) && blitter.Runs[1].Src == Pixels(source) + 6
		&& blitter.Runs[0].Len == 3);

	// The destination's answer is the clip: corner (1, 1) moves the rows
	// to (3, 2); a width of 4 cuts them to two pixels.
	blitter.Runs.clear();
	dest.Whole = RectangleStruct{1, 1, 4, 5};
	Drawing::BitBlit(&dest, &destRect, &source, &sourceRect, &blitter, 0, 0, 1000, 0);
	Check("answers: clipped by the destination's answer", blitter.Runs.size() == 2
		&& blitter.Runs[0].Dst == Pixels(dest) + 23 && blitter.Runs[0].Len == 2);
	dest.Whole = RectangleStruct{0, 0, 10, 6};

	// The source's answer bounds the source: a width of 2 cuts the rows.
	blitter.Runs.clear();
	source.Whole = RectangleStruct{0, 0, 2, 4};
	Drawing::BitBlit(&dest, &destRect, &source, &sourceRect, &blitter, 0, 0, 1000, 0);
	Check("answers: bounded by the source's answer", blitter.Runs.size() == 2 && blitter.Runs[0].Len == 2);
}

} // namespace

int main()
{
	// VERIFIES 0x437350
	TestAnswers();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
