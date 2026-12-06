// The shell's art loaders (wave 23b, upper range): OwnerDraw::LoadAllArt
// (the dialogs' shapes and palettes, then the frame once) and the FS art's
// loader and unloader with their two halves. The files are written into
// the test's own directory (the neutral archives are empty, so the loose
// files are read from disk into the archives' cache, MixFileClass::
// Retrieve: no shape counts as allocated by a loader). Expected values by
// hand from the disassembly; the rectangles are LayoutFrame's for the
// shapes' sizes at 640 by 480 (as tests/w13u_loadframe_test.cpp).
#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "file/rawfileclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "mix/mixfileclass.h"
#include "ui/ownerdraw.h"

#include <sys/stat.h>
#include <unistd.h>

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

bool Is(RectangleStruct const * rect, int x, int y, int width, int height)
{
	return rect != nullptr && rect->X == x && rect->Y == y && rect->Width == width && rect->Height == height;
}

struct ShapeFile
{
	char const * Name;
	short Width;
	short Height;
};

ShapeFile const frameShapes[10] = {
	{"SDBTNANM.SHP", 40, 20}, {"SDMPBTN.SHP", 30, 25}, {"SDWRNTMP.SHP", 168, 70}, {"MNSCRNS.SHP", 472, 448},
	{"MNSCRNL.SHP", 632, 568}, {"SDTP.SHP", 168, 100}, {"SDBTNBKGD.SHP", 168, 50}, {"SDBTM.SHP", 168, 9},
	{"LWSCRNS.SHP", 470, 31}, {"LWSCRNL.SHP", 630, 33}};

void Write(char const * name, void const * bytes, int count)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(bytes, count);
	file.Close();
}

void Write_Shape(char const * name, short width, short height)
{
	short const header[4] = {0, width, height, 1};
	Write(name, header, sizeof(header));
}

// 768 bytes of 6-bit components: entry 1 is (red, 2, 3).
void Write_Palette(char const * name, unsigned char red)
{
	unsigned char bytes[768] = {};
	bytes[3] = red;
	bytes[4] = 2;
	bytes[5] = 3;
	Write(name, bytes, sizeof(bytes));
}

// VERIFIES 0x72AA40
void TestLoadAllArt()
{
	using namespace OwnerDraw;
	for (ShapeFile const & shape : frameShapes) {
		Write_Shape(shape.Name, shape.Width, shape.Height);
	}
	Write_Shape("PUDLGBGN.SHP", 11, 12);
	Write_Shape("MNBTTN.SHP", 13, 14);
	Write_Palette("SHELL.PAL", 1);
	Write_Palette("SHELL2.PAL", 2);
	Write_Palette("SDBTNANM.PAL", 3);
	Write_Palette("DIALOG.PAL", 4);
	Write_Palette("DIALOGN.PAL", 5);
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;

	FrameLoaded = false;
	LoadAllArt();
	Check("all: the dialogs' shapes (the ones there are)", DialogBackgroundShapes[0] != nullptr
		&& DialogBackgroundShapes[0]->Width == 11 && DialogBackgroundShapes[1] == nullptr
		&& DialogBackgroundShapes[3] == nullptr && MainButtonShape != nullptr && MainButtonShape->Height == 14);
	Check("all: the dialogs' palettes (DIALOG, DIALOGN; no DIALOGY or MAINBTTN)", DialogPalette != nullptr
		&& DialogPalette->Entries[1].R == 16 && DialogConvert != nullptr && DialogNPalette != nullptr
		&& DialogNPalette->Entries[1].R == 20 && DialogNConvert != nullptr && DialogYPalette == nullptr
		&& DialogYConvert == nullptr && MainButtonPalette == nullptr);
	SHPStruct * const loaded[10] = {SmallButtonAnimShape, MapButtonShape, WarningTemplateShape, MainScreenSmallShape,
		MainScreenLargeShape, SideTopShape, ButtonBackgroundShape, SideBottomShape, LowerScreenSmallShape,
		LowerScreenLargeShape};
	bool all = true;
	for (int i = 0; i < 10; ++i) {
		all = all && loaded[i] != nullptr && loaded[i]->Width == frameShapes[i].Width
			&& loaded[i]->Height == frameShapes[i].Height && !FrameShapeAllocated[i];
	}
	Check("all: the frame's ten shapes", all);
	Check("all: the frame's palettes", ShellPalette != nullptr && ShellPalette->Entries[1].R == 4 && Shell2Convert != nullptr
		&& SmallButtonAnimPalette != nullptr && SmallButtonAnimPalette->Entries[1].R == 12);
	Check("all: the neutral archives opened", MixFileClass::NeutralMD != nullptr && MixFileClass::Neutral != nullptr);
	Check("all: laid out for 640 by 480", Is(MainScreenRect, 0, 0, 472, 448) && Is(SideTopRect, 472, 0, 168, 100)
		&& Is(ButtonBackgroundRect, 472, 100, 168, 50) && ButtonBackgroundCount == 7
		&& Is(LowerScreenRect, 0, 449, 470, 31));
	Check("all: the frame loaded", FrameLoaded);

	// Again with the frame loaded: the dialogs' art read again (new
	// palettes and converts; the earlier ones are not freed, as in the
	// executable), the frame left alone.
	ConvertClass * const firstDialog = DialogConvert;
	ConvertClass * const firstShell = ShellConvert;
	RectangleStruct * const mainRect = MainScreenRect;
	Drawing::RenderWidth = 1280;
	LoadAllArt();
	Check("again: a new DIALOG.PAL convert", DialogConvert != nullptr && DialogConvert != firstDialog);
	Check("again: the frame untouched", ShellConvert == firstShell && MainScreenRect == mainRect
		&& MainScreenRect->Width == 472);
	delete firstDialog;

	UnloadFrame();
	ReleaseDialogShapes();
	ReleaseDialogPalettes();
	MixFileClass::ReleaseNeutral();
}

// VERIFIES 0x72D9A0
// VERIFIES 0x72DAA0
// VERIFIES 0x72DC20
// VERIFIES 0x72DCF0
void TestFSArt()
{
	using namespace OwnerDraw;
	Write_Shape("FSASM.SHP", 21, 22);
	Write_Shape("FSSSM.SHP", 23, 24);
	Write_Shape("FSBKGDSM.SHP", 25, 26);
	Write_Shape("FSALG.SHP", 31, 32);
	Write_Palette("FSSCRN.PAL", 6);
	Write_Palette("FSALG.PAL", 7);
	Write_Palette("FSBKGDLG.PAL", 8);

	// 640 wide: the small shapes; FSSSM.SHP twice; the four palettes
	// whatever the size (FSSLG.PAL is not there).
	Drawing::RenderWidth = 640;
	FSShapeAllocated[1] = true; // not one of the loader's flags
	LoadFSArt();
	Check("fs 640: FSASM", FSAShape != nullptr && FSAShape->Width == 21);
	Check("fs 640: FSSSM twice", FSSShape != nullptr && FSSShape->Height == 24 && FSSShapeCopy == FSSShape);
	Check("fs 640: FSBKGDSM", FSBackgroundShape != nullptr && FSBackgroundShape->Width == 25);
	Check("fs 640: none allocated (the archives' cache), +1 untouched", !FSShapeAllocated[0] && FSShapeAllocated[1]
		&& !FSShapeAllocated[2] && !FSShapeAllocated[3] && !FSShapeAllocated[4]);
	Check("fs 640: FSSCRN, FSALG and FSBKGDLG.PAL", FSScreenPalette != nullptr && FSScreenPalette->Entries[1].R == 24
		&& FSScreenConvert != nullptr && FSAPalette != nullptr && FSAPalette->Entries[1].R == 28 && FSAConvert != nullptr
		&& FSBackgroundPalette != nullptr && FSBackgroundPalette->Entries[1].R == 32 && FSBackgroundConvert != nullptr);
	Check("fs 640: no FSSLG.PAL", FSSPalette == nullptr && FSSConvert == nullptr);
	Check("fs 640: the getters", GetFSAConvert() == FSAConvert && GetFSBackgroundConvert() == FSBackgroundConvert);

	// Unloaded: every pointer cleared, the flags of the four shapes
	// cleared (a flag set by hand on a null shape too), +1 kept.
	FSShapeAllocated[3] = true;
	UnloadFSArt();
	Check("fs unload: the shapes", FSAShape == nullptr && FSSShape == nullptr && FSSShapeCopy == nullptr
		&& FSBackgroundShape == nullptr && !FSShapeAllocated[3] && FSShapeAllocated[1]);
	Check("fs unload: the palettes and converts", FSScreenPalette == nullptr && FSScreenConvert == nullptr
		&& FSAPalette == nullptr && FSAConvert == nullptr && FSBackgroundPalette == nullptr
		&& FSBackgroundConvert == nullptr && FSSPalette == nullptr && FSSConvert == nullptr);

	// Another width: the large shapes (only FSALG.SHP is there).
	Drawing::RenderWidth = 800;
	LoadFSArt();
	Check("fs 800: FSALG", FSAShape != nullptr && FSAShape->Width == 31);
	Check("fs 800: no FSSLG or FSBKGDLG", FSSShape == nullptr && FSSShapeCopy == nullptr && FSBackgroundShape == nullptr);
	FreeFSShapes();
	Check("fs free shapes: cleared, palettes kept", FSAShape == nullptr && FSAPalette != nullptr);
	FreeFSPalettes();
	Check("fs free palettes: cleared", FSAPalette == nullptr && FSAConvert == nullptr && FSScreenConvert == nullptr);
	FSShapeAllocated[1] = false;
}

} // namespace

int main()
{
	// The archives' CD check (CD::ForceAvailable) asks for no disc, as
	// Bootstrap has it for the game's own archives.
	Game::RequiredCD = -2;
	mkdir("w23u_artload.d", 0755);
	if (chdir("w23u_artload.d") != 0) {
		std::printf("FAIL own directory\n");
		return 1;
	}
	BSurface alternate(8, 8);
	ScreenSurface::Alternate = &alternate;
	TestLoadAllArt();
	TestFSArt();
	ScreenSurface::Alternate = nullptr;
	if (chdir("..") != 0) {
		++failures;
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w23u_artload: all passed\n");
	return 0;
}
