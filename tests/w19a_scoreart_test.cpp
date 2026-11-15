// The score screens' art (wave 19a, foundation pass): the side's shapes,
// the closing screen's shape, and the two loaders and unloaders around
// them.
// VERIFIES 0x72D460
// VERIFIES 0x72D830
// VERIFIES 0x72D300
// VERIFIES 0x72D350
// VERIFIES 0x72D730
// VERIFIES 0x72D780
//
// Expected values by hand from the disassembly and the name tables at
// 0x844C58 and 0x844CA0 (read from the executable's data). Each shape file
// is 16 bytes written here: Type 0, Width its number in Files below plus
// 1, Height 5, Frames 1, so the width says which file was read; loose
// files come through the mix cache (MixFileClass::Retrieve reads and keeps
// them), so no block is the loader's own. ASCRTSM.SHP is left out. The palette files are 768
// bytes: byte 0 a tag (10 + side for ?SCORE.PAL, 20 + side for
// MP?SCRN.PAL; entry 0's red is the tag times 4), the rest 0.
#include "ui/ownerdraw.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <new>
#include <string>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what.c_str());
		++failures;
	}
}

class FakeSurface : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
};

char const * const Files[] = {
	"ASCRBKSM.SHP", "ASCRBKMD.SHP", "ASCRTSM.SHP", "ASCRTMD.SHP", "ASCRASM.SHP", "ASCRAMD.SHP",       // 0-5
	"SSCRBKSM.SHP", "SSCRBKMD.SHP", "SSCRTSM.SHP", "SSCRTMD.SHP", "SSCRASM.SHP", "SSCRAMD.SHP",       // 6-11
	"SYCRBKMD.SHP", "SYCRTMD.SHP", "SYCRAMD.SHP",                                                     // 12-14
	"MPASCRNS.SHP", "MPASCRNL.SHP", "MPSSCRNS.SHP", "MPSSCRNL.SHP", "MPYSCRNL.SHP",                   // 15-19
};
int const FileCount = sizeof(Files) / sizeof(Files[0]);

char const * const Palettes[] = {"ASCORE.PAL", "SSCORE.PAL", "YSCORE.PAL", "MPASCRN.PAL", "MPSSCRN.PAL", "MPYSCRN.PAL"};

void Write(char const * name, unsigned char const * data, std::size_t size)
{
	std::FILE * const out = std::fopen(name, "wb");
	Check(std::string("written ") + name, out != nullptr && std::fwrite(data, 1, size, out) == size);
	if (out != nullptr) {
		std::fclose(out);
	}
}

void WritePalette(int index)
{
	unsigned char data[768] = {};
	data[0] = static_cast<unsigned char>(index < 3 ? 10 + index : 20 + index - 3);
	Write(Palettes[index], data, sizeof(data));
}

// Which file a shape was read from: its width less 1; -1 for none.
int FileOf(SHPStruct const * shape)
{
	return shape == nullptr ? -1 : shape->Width - 1;
}

int Tag(BytePalette const * palette)
{
	return palette == nullptr ? -1 : palette->Entries[0].R / 4;
}

std::string Shapes()
{
	return std::to_string(FileOf(OwnerDraw::ScreenBackgroundShape)) + " "
		+ std::to_string(FileOf(OwnerDraw::ScreenTopShape)) + " " + std::to_string(FileOf(OwnerDraw::ScreenAnimShape));
}

bool NoneOwned()
{
	return !OwnerDraw::ScreenBackgroundAllocated && !OwnerDraw::ScreenTopAllocated && !OwnerDraw::ScreenAnimAllocated;
}

bool ScoreEmpty()
{
	using namespace OwnerDraw;
	return !ScoreArtLoaded && ScreenBackgroundShape == nullptr && ScreenTopShape == nullptr
		&& ScreenAnimShape == nullptr && NoneOwned() && ScorePalette == nullptr && ScreenAnimConvert == nullptr;
}

bool EndEmpty()
{
	using namespace OwnerDraw;
	return !EndScoreArtLoaded && MPScreenShape == nullptr && !MPScreenAllocated && EndScorePalette == nullptr
		&& MPScreenConvert == nullptr;
}

void ClearShapes()
{
	using namespace OwnerDraw;
	ScreenBackgroundShape = nullptr;
	ScreenTopShape = nullptr;
	ScreenAnimShape = nullptr;
	MPScreenShape = nullptr;
}

void TestShapes()
{
	using namespace OwnerDraw;
	// 640 wide: the small names; any other width the medium ones.
	struct Case
	{
		int Side;
		int Width;
		char const * Expected;
	};
	Case const cases[] = {
		// ASCRTSM.SHP is not written: null, its flag clear.
		{0, 640, "0 -1 4"}, {0, 800, "1 3 5"},  {0, 1024, "1 3 5"}, {0, 639, "1 3 5"},
		{1, 640, "6 8 10"}, {1, 800, "7 9 11"},
		// Any other side: the Soviet small names at 640 (quirk), SY*MD else.
		{2, 640, "6 8 10"}, {2, 800, "12 13 14"}, {7, 800, "12 13 14"}, {-1, 640, "6 8 10"},
	};
	for (Case const & c : cases) {
		ClearShapes();
		Drawing::RenderWidth = c.Width;
		LoadScoreShapes(c.Side);
		Check("score shapes, side " + std::to_string(c.Side) + " at " + std::to_string(c.Width) + ": " + Shapes(),
			Shapes() == c.Expected && NoneOwned());
	}

	struct EndCase
	{
		int Side;
		int Width;
		int Expected;
	};
	EndCase const endCases[] = {
		{0, 640, 15}, {0, 800, 16}, {1, 640, 17}, {1, 800, 18},
		// Any other side: MPSSCRNS at 640 (quirk), MPYSCRNL else.
		{2, 640, 17}, {2, 800, 19}, {9, 1024, 19},
	};
	for (EndCase const & c : endCases) {
		ClearShapes();
		Drawing::RenderWidth = c.Width;
		LoadEndScoreShape(c.Side);
		Check("end shape, side " + std::to_string(c.Side) + " at " + std::to_string(c.Width),
			FileOf(MPScreenShape) == c.Expected && !MPScreenAllocated);
	}

	ClearShapes();
}

void TestScoreArt()
{
	using namespace OwnerDraw;
	ClearShapes();
	Check("score: starts empty", ScoreEmpty() && GetScreenAnimConvert() == nullptr);

	// Side 1 at 800: the medium Soviet shapes, SSCORE.PAL and its convert.
	Drawing::RenderWidth = 800;
	int const converts = ConvertClass::Array.Count;
	LoadScoreArt(1);
	Check("score: loaded", ScoreArtLoaded);
	Check("score: the side's shapes", Shapes() == "7 9 11" && NoneOwned());
	Check("score: SSCORE.PAL", Tag(ScorePalette) == 11);
	Check("score: its convert", ScreenAnimConvert != nullptr && GetScreenAnimConvert() == ScreenAnimConvert
		&& ConvertClass::Array.Count == converts + 1);

	// Loaded: another side changes nothing.
	BytePalette * const palette = ScorePalette;
	ConvertClass * const convert = ScreenAnimConvert;
	Drawing::RenderWidth = 640;
	LoadScoreArt(0);
	Check("score: reload keeps", Shapes() == "7 9 11" && ScorePalette == palette && ScreenAnimConvert == convert);

	UnloadScoreArt();
	Check("score: unloaded", ScoreEmpty() && ConvertClass::Array.Count == converts);
	UnloadScoreArt();
	Check("score: second unload", ScoreEmpty());

	// Side 0 at 640 and side 2 (YSCORE.PAL).
	LoadScoreArt(0);
	Check("score side 0: the small Allied shapes (one missing), ASCORE.PAL", Shapes() == "0 -1 4"
		&& Tag(ScorePalette) == 10 && NoneOwned());
	UnloadScoreArt();
	LoadScoreArt(5);
	Check("score side 5: the Soviet small shapes, YSCORE.PAL", Shapes() == "6 8 10" && Tag(ScorePalette) == 12);

	// Blocks of the loader's own are freed (flags cleared); a set flag
	// with no block is cleared; a pointer with its flag clear is only
	// cleared.
	ScreenTopShape = static_cast<SHPStruct *>(::operator new(16));
	std::memset(static_cast<void *>(ScreenTopShape), 0, 16);
	ScreenTopAllocated = true;
	ScreenAnimShape = nullptr;
	ScreenAnimAllocated = true;
	UnloadScoreArt();
	Check("score: own blocks freed", ScoreEmpty());

	// Not loaded: the unloader touches nothing.
	SHPStruct stray{};
	ScreenBackgroundShape = &stray;
	ScreenBackgroundAllocated = true;
	auto * const marker = reinterpret_cast<BytePalette *>(&stray);
	ScorePalette = marker;
	UnloadScoreArt();
	Check("score: not loaded keeps", ScreenBackgroundShape == &stray && ScreenBackgroundAllocated
		&& ScorePalette == marker && !ScoreArtLoaded);
	ScreenBackgroundShape = nullptr;
	ScreenBackgroundAllocated = false;
	ScorePalette = nullptr;

	// No palette file: loaded, no palette or convert.
	std::remove(Palettes[1]);
	Drawing::RenderWidth = 800;
	LoadScoreArt(1);
	Check("score without its palette: loaded, shapes, no palette", ScoreArtLoaded && Shapes() == "7 9 11"
		&& ScorePalette == nullptr && ScreenAnimConvert == nullptr);
	UnloadScoreArt();
	Check("score without its palette: unloaded", ScoreEmpty());
	WritePalette(1);
}

void TestEndScoreArt()
{
	using namespace OwnerDraw;
	ClearShapes();
	Check("end: starts empty", EndEmpty() && GetMPScreenConvert() == nullptr);

	Drawing::RenderWidth = 800;
	int const converts = ConvertClass::Array.Count;
	LoadEndScoreArt(0);
	Check("end: loaded", EndScoreArtLoaded);
	Check("end: MPASCRNL.SHP", FileOf(MPScreenShape) == 16 && !MPScreenAllocated);
	Check("end: MPASCRN.PAL", Tag(EndScorePalette) == 20);
	Check("end: its convert", MPScreenConvert != nullptr && GetMPScreenConvert() == MPScreenConvert
		&& ConvertClass::Array.Count == converts + 1);
	Check("end: the score art untouched", ScoreEmpty());

	// Loaded: nothing changes.
	ConvertClass * const convert = MPScreenConvert;
	LoadEndScoreArt(1);
	Check("end: reload keeps", FileOf(MPScreenShape) == 16 && MPScreenConvert == convert && Tag(EndScorePalette) == 20);

	UnloadEndScoreArt();
	Check("end: unloaded", EndEmpty() && ConvertClass::Array.Count == converts);
	UnloadEndScoreArt();
	Check("end: second unload", EndEmpty());

	// Side 2 at 640: MPSSCRNS.SHP (quirk) with MPYSCRN.PAL; side 1 at 640.
	Drawing::RenderWidth = 640;
	LoadEndScoreArt(2);
	Check("end side 2 at 640", FileOf(MPScreenShape) == 17 && Tag(EndScorePalette) == 22);
	UnloadEndScoreArt();
	LoadEndScoreArt(1);
	Check("end side 1 at 640", FileOf(MPScreenShape) == 17 && Tag(EndScorePalette) == 21);

	// A block of the loader's own is freed.
	MPScreenShape = static_cast<SHPStruct *>(::operator new(16));
	std::memset(static_cast<void *>(MPScreenShape), 0, 16);
	MPScreenAllocated = true;
	UnloadEndScoreArt();
	Check("end: own block freed", EndEmpty());

	// Not loaded: nothing touched.
	SHPStruct stray{};
	MPScreenShape = &stray;
	MPScreenAllocated = true;
	UnloadEndScoreArt();
	Check("end: not loaded keeps", MPScreenShape == &stray && MPScreenAllocated);
	MPScreenShape = nullptr;
	MPScreenAllocated = false;

	// Both screens' art at once (the closing screen loads both).
	Drawing::RenderWidth = 800;
	LoadScoreArt(1);
	LoadEndScoreArt(1);
	Check("both: loaded apart", ScoreArtLoaded && EndScoreArtLoaded && Tag(ScorePalette) == 11
		&& Tag(EndScorePalette) == 21 && ScreenAnimConvert != MPScreenConvert);
	UnloadEndScoreArt();
	Check("both: the end art alone unloaded", EndEmpty() && ScoreArtLoaded && ScreenAnimConvert != nullptr);
	UnloadScoreArt();
	Check("both: all unloaded", ScoreEmpty() && EndEmpty());
}

} // namespace

int main()
{
	// The files go in a folder of the test's own (the tests run side by
	// side; w19n_scoreshow_test writes the same palettes).
	mkdir("w19a_scoreart.d", 0755);
	if (chdir("w19a_scoreart.d") != 0) {
		std::printf("FAIL cannot enter w19a_scoreart.d\n");
		return 1;
	}
	static FakeSurface alternate;
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	ScreenSurface::Alternate = &alternate;
	for (int i = 0; i < FileCount; ++i) {
		if (i == 2) {
			continue; // ASCRTSM.SHP left out
		}
		unsigned char data[16] = {0, 0, static_cast<unsigned char>(i + 1), 0, 5, 0, 1, 0};
		Write(Files[i], data, sizeof(data));
	}
	for (int i = 0; i < 6; ++i) {
		WritePalette(i);
	}

	TestShapes();
	TestScoreArt();
	TestEndScoreArt();

	for (char const * file : Files) {
		std::remove(file);
	}
	for (char const * palette : Palettes) {
		std::remove(palette);
	}
	ScreenSurface::Alternate = nullptr;
	if (chdir("..") == 0) {
		rmdir("w19a_scoreart.d");
	}
	if (failures == 0) {
		std::printf("w19a_scoreart: all checks passed\n");
	}
	return failures == 0 ? 0 : 1;
}
