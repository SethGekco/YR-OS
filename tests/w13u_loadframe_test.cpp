// OwnerDraw::LoadFrame (wave 13b, upper range): the ten frame shapes and
// three shell palettes read from files the test writes into the working
// directory, laid out for the render size, once. The neutral archives
// (MixFileClass::LoadNeutral, converted) are not there: nothing is
// mounted and the loose files are read from disk into the archives' file
// cache (MixFileClass::Retrieve), so no shape counts as allocated by the
// loader. Expected values by hand
// from the disassembly; the rectangles are LayoutFrame's (0x72EC70,
// separately verified) for the shapes' sizes at 640 by 480.
// VERIFIES 0x72DDB0
#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "file/rawfileclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "mix/mixfileclass.h"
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

// The sizes w12u_ownerdraw_test lays out by hand, in the loader's order.
ShapeFile const shapes[10] = {
	{"SDBTNANM.SHP", 40, 20}, {"SDMPBTN.SHP", 30, 25}, {"SDWRNTMP.SHP", 168, 70}, {"MNSCRNS.SHP", 472, 448},
	{"MNSCRNL.SHP", 632, 568}, {"SDTP.SHP", 168, 100}, {"SDBTNBKGD.SHP", 168, 50}, {"SDBTM.SHP", 168, 9},
	{"LWSCRNS.SHP", 470, 31}, {"LWSCRNL.SHP", 630, 33}};
char const * const palettes[3] = {"SHELL.PAL", "SHELL2.PAL", "SDBTNANM.PAL"};

void Write(char const * name, void const * bytes, int count)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(bytes, count);
	file.Close();
}

void Remove(char const * name)
{
	RawFileClass file(name);
	file.DeleteFile();
}

void WriteFiles()
{
	for (ShapeFile const & shape : shapes) {
		// The shape header: type 0, the size, one frame.
		short const header[4] = {0, shape.Width, shape.Height, 1};
		Write(shape.Name, header, sizeof(header));
	}
	for (int p = 0; p < 3; ++p) {
		// 768 bytes of 6-bit components: entry 1 is (p + 1, 2, 3).
		unsigned char bytes[768] = {};
		bytes[3] = static_cast<unsigned char>(p + 1);
		bytes[4] = 2;
		bytes[5] = 3;
		Write(palettes[p], bytes, sizeof(bytes));
	}
}

void RemoveFiles()
{
	for (ShapeFile const & shape : shapes) {
		Remove(shape.Name);
	}
	for (char const * name : palettes) {
		Remove(name);
	}
}

void Test()
{
	using namespace OwnerDraw;
	WriteFiles();
	BSurface alternate(8, 8);
	Surface * const savedAlternate = ScreenSurface::Alternate;
	ScreenSurface::Alternate = &alternate;
	int const savedWidth = Drawing::RenderWidth;
	int const savedHeight = Drawing::RenderHeight;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;

	FrameLoaded = false;
	LoadFrame();
	SHPStruct * const loaded[10] = {SmallButtonAnimShape, MapButtonShape, WarningTemplateShape, MainScreenSmallShape,
		MainScreenLargeShape, SideTopShape, ButtonBackgroundShape, SideBottomShape, LowerScreenSmallShape,
		LowerScreenLargeShape};
	bool all = true;
	for (int i = 0; i < 10; ++i) {
		all = all && loaded[i] != nullptr && loaded[i]->Width == shapes[i].Width && loaded[i]->Height == shapes[i].Height
			&& !FrameShapeAllocated[i];
	}
	Check("load: the ten shapes from disk, in order, the archives' cache's", all);
	Check("load: the palettes", ShellPalette != nullptr && Shell2Palette != nullptr && SmallButtonAnimPalette != nullptr
		&& ShellPalette->Entries[1].R == 4 && Shell2Palette->Entries[1].R == 8 && SmallButtonAnimPalette->Entries[1].R == 12
		&& ShellPalette->Entries[1].G == 8 && ShellPalette->Entries[1].B == 12);
	Check("load: the drawers", ShellConvert != nullptr && Shell2Convert != nullptr && SmallButtonAnimConvert != nullptr);
	Check("load: the neutral archives opened (empty)", MixFileClass::NeutralMD != nullptr && MixFileClass::Neutral != nullptr);
	Check("load: laid out for 640 by 480", Is(MainScreenRect, 0, 0, 472, 448) && Is(SideTopRect, 472, 0, 168, 100)
		&& Is(WarningTemplateRect, 472, 0, 168, 70) && Is(ButtonBackgroundRect, 472, 100, 168, 50)
		&& Is(SmallButtonAnimRect, 600, 100, 40, 20) && Is(MapButtonRect, 610, 125, 30, 25) && ButtonBackgroundCount == 7
		&& Is(SideBottomRect, 472, 450, 168, 30) && Is(LowerScreenRect, 0, 449, 470, 31));
	Check("load: loaded", FrameLoaded);

	// Loaded already: nothing again (the same shapes, rectangles and
	// archives).
	RectangleStruct * const mainRect = MainScreenRect;
	MixFileClass * const neutral = MixFileClass::Neutral;
	Drawing::RenderWidth = 1280;
	LoadFrame();
	Check("again: nothing", SmallButtonAnimShape == loaded[0] && MainScreenRect == mainRect && MixFileClass::Neutral == neutral
		&& MainScreenRect->Width == 472);

	UnloadFrame();
	Check("unloaded", !FrameLoaded && SmallButtonAnimShape == nullptr && ShellPalette == nullptr);
	MixFileClass::ReleaseNeutral();
	RemoveFiles();
	Drawing::RenderWidth = savedWidth;
	Drawing::RenderHeight = savedHeight;
	ScreenSurface::Alternate = savedAlternate;
}

} // namespace

int main()
{
	// The archives' CD check (CD::ForceAvailable) asks for no disc, as
	// Bootstrap has it for the game's own archives.
	Game::RequiredCD = -2;
	Test();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
