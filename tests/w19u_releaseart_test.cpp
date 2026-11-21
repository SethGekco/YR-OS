// The release of all the shell's art at the game's end (wave 19b, upper
// range): OwnerDraw::ReleaseAllArt. Expected values by hand from the
// disassembly (0x72AC40): the dialog shapes and palettes; the frame's
// shapes, palettes and eight rectangles only while FrameLoaded is set (the
// flag cleared); the side shapes, palettes and sixteen rectangles either
// way; the command bar's art-loaded flag (0xB0FC0C) cleared. The shapes
// here are not allocated, so each is only forgotten; the palettes and
// rectangles are the test's own blocks.
// VERIFIES 0x72AC40
#include "convert/bytepalette.h"
#include "display/displayclass.h"
#include "graphics/shpstruct.h"
#include "sidebar/sidebarclass.h"
#include "ui/ownerdraw.h"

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

SHPStruct shape; // never freed: no allocated flag is set

void Fill()
{
	using namespace OwnerDraw;
	for (int i = 0; i < 4; ++i) {
		DialogBackgroundShapes[i] = &shape;
		DialogShapeAllocated[i] = false;
	}
	MainButtonShape = &shape;
	DialogShapeAllocated[4] = false;
	DialogPalette = new BytePalette;
	DialogYPalette = new BytePalette;
	MainButtonPalette = new BytePalette;

	SideTopShape = &shape;
	LowerScreenLargeShape = &shape;
	for (bool & flag : FrameShapeAllocated) {
		flag = false;
	}
	ShellPalette = new BytePalette;
	MainScreenRect = new RectangleStruct{0, 0, 632, 568};
	LowerScreenRect = new RectangleStruct{0, 568, 632, 32};
	SmallButtonAnimRect = new RectangleStruct{1, 2, 3, 4};

	Side1Shape = &shape;
	SideButtonShape = &shape;
	for (bool & flag : SideShapeAllocated) {
		flag = false;
	}
	RadarPalette = new BytePalette;
	SideBackgroundPalette = new BytePalette;
	CreditsRect = new RectangleStruct{632, 0, 168, 16};
	DisplayClass::BottomStripRect = new RectangleStruct{0, 568, 632, 32};
	TabClass::unknown_B0FC6C = new RectangleStruct{612, 568, 20, 32};
	TabClass::unknown_B0FC0C = true;
}

bool SideReleased()
{
	using namespace OwnerDraw;
	return Side1Shape == nullptr && SideButtonShape == nullptr && RadarPalette == nullptr
		&& SideBackgroundPalette == nullptr && CreditsRect == nullptr && DisplayClass::BottomStripRect == nullptr
		&& TabClass::unknown_B0FC6C == nullptr && !TabClass::unknown_B0FC0C;
}

bool DialogReleased()
{
	using namespace OwnerDraw;
	return DialogBackgroundShapes[0] == nullptr && DialogBackgroundShapes[3] == nullptr && MainButtonShape == nullptr
		&& DialogPalette == nullptr && DialogYPalette == nullptr && MainButtonPalette == nullptr;
}

void TestLoaded()
{
	using namespace OwnerDraw;
	Fill();
	FrameLoaded = true;
	ReleaseAllArt();
	Check("loaded: the dialog art released", DialogReleased());
	Check("loaded: the frame unloaded", !FrameLoaded && SideTopShape == nullptr && LowerScreenLargeShape == nullptr
		&& ShellPalette == nullptr);
	Check("loaded: the frame's rectangles freed", MainScreenRect == nullptr && LowerScreenRect == nullptr
		&& SmallButtonAnimRect == nullptr);
	Check("loaded: the side art released, the art flag cleared", SideReleased());
}

void TestNotLoaded()
{
	using namespace OwnerDraw;
	Fill();
	FrameLoaded = false;
	RectangleStruct * const main = MainScreenRect;
	ReleaseAllArt();
	Check("not loaded: the dialog art released", DialogReleased());
	Check("not loaded: the frame left as it is", !FrameLoaded && SideTopShape == &shape && ShellPalette != nullptr
		&& MainScreenRect == main && LowerScreenRect != nullptr && SmallButtonAnimRect != nullptr);
	Check("not loaded: the side art released all the same", SideReleased());
	// Leave nothing behind.
	FrameLoaded = true;
	UnloadFrame();
}

} // namespace

int main()
{
	TestLoaded();
	TestNotLoaded();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
