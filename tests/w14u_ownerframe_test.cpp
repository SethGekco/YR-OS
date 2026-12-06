// VERIFIES 0x72EB50
// VERIFIES 0x72E2D0
// VERIFIES 0x72E450
// VERIFIES 0x72E730
// VERIFIES 0x72E820
// VERIFIES 0x778210
//
// Wave 14b, upper: the dialog frame's painters and Draw_Picture_File;
// wave 23b adds the frame's reload and the two framed screens (their
// VERIFIES lines are on their test functions).
// Expected values by hand from the disassembly. The frame shapes are drawn
// through the converted CC_Draw_Shape with ConvertClasses whose blitters
// record where each pixel went (as w13u_healthbar_test does); the loading
// branch reads shape and palette files the test writes into a directory of
// its own (so it cannot meet w13u_loadframe_test's files of the same
// names), laid out by the verified LayoutFrame. The picture is a PCX file
// the test writes, read by the verified Read_PCX_File.
#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "file/rawfileclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/blitters.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "mix/mixfileclass.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Same(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

// ---- recorded shapes ---------------------------------------------------------

constexpr int Frames = 11;
constexpr int PixelBase = 0x200;
constexpr int Wide = 1000;
constexpr int High = 700;

// A shape of 11 one-pixel frames, each frame's pixel at its own offset.
struct TestShape
{
	TestShape()
	{
		SHPStruct * const shape = Shape();
		shape->Type = 0;
		shape->Width = 1;
		shape->Height = 1;
		shape->Frames = Frames;
		for (int i = 0; i < Frames; ++i) {
			SHPFrame * const frame = SHPStruct::FrameHeader(shape, i);
			frame->Left = 0;
			frame->Top = 0;
			frame->Width = 1;
			frame->Height = 1;
			frame->Flags = 0;
			frame->Offset = PixelBase + i;
			Bytes[PixelBase + i] = static_cast<unsigned char>(i + 1);
		}
	}
	SHPStruct * Shape() { return reinterpret_cast<SHPStruct *>(Bytes); }
	alignas(8) unsigned char Bytes[PixelBase + Frames] = {};
};

// 0 side top, 1 button background, 2 button animation, 3 side bottom,
// 4 lower small, 5 lower large, 6 main small, 7 main large.
TestShape shapes[8];

struct Draw
{
	int Shape;
	int Frame;
	int X;
	int Y;
	int Convert;
};

std::vector<Draw> draws;
BSurface * screen = nullptr;

struct Recorder final : Blitter
{
	explicit Recorder(int convert) : Convert(convert) {}
	void Note(void * dst, unsigned char * src)
	{
		unsigned char * const base = static_cast<unsigned char *>(screen->Buffer.Block);
		int const at = static_cast<int>(static_cast<unsigned char *>(dst) - base);
		for (int s = 0; s < 8; ++s) {
			int const frame = static_cast<int>(src - shapes[s].Bytes) - PixelBase;
			if (frame >= 0 && frame < Frames) {
				draws.push_back(Draw{s, frame, at % Wide, at / Wide, Convert});
				return;
			}
		}
		draws.push_back(Draw{-1, -1, at % Wide, at / Wide, Convert});
	}
	void Blit_Copy(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int, int) override
	{
		Note(dst, src);
	}
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int, int,
		unsigned short) override
	{
		Note(dst, src);
	}
	void Blit_Move(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int) override
	{
		Note(dst, src);
	}
	void Blit_Move_Tinted(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int,
		unsigned short) override
	{
		Note(dst, src);
	}
	int Convert;
};

// A ConvertClass whose blitters are all one recorder.
struct Palette
{
	explicit Palette(int id) : Blit(id), Convert(BytePalette{}, BytePalette{}, &Screen, 1, true)
	{
		for (Blitter *& entry : Convert.Blitters) {
			entry = &Blit;
		}
		for (RLEBlitter *& entry : Convert.RLEBlitters) {
			entry = nullptr;
		}
	}
	~Palette()
	{
		for (Blitter *& entry : Convert.Blitters) {
			entry = nullptr;
		}
	}
	Recorder Blit;
	BSurface Screen{1, 1, 1, nullptr};
	ConvertClass Convert;
};

bool Is(Draw const & draw, int shape, int frame, int x, int y, int convert)
{
	return draw.Shape == shape && draw.Frame == frame && draw.X == x && draw.Y == y && draw.Convert == convert;
}

// ---- the margins -------------------------------------------------------------

struct FillCall
{
	RectangleStruct Clip;
	RectangleStruct Rect;
	unsigned Color;
};

struct FillRecorder : Surface
{
	FillRecorder() : Surface(0, 0) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool FillRectEx(RectangleStruct const & clip, RectangleStruct const & rect, unsigned color) override
	{
		Fills.push_back(FillCall{clip, rect, color});
		return true;
	}
	std::vector<FillCall> Fills;
};

RectangleStruct mainRect;
RectangleStruct sideTopRect;
RectangleStruct buttonRect;
RectangleStruct animRect;
RectangleStruct sideBottomRect;
RectangleStruct lowerRect;

void UseTestFrame()
{
	using namespace OwnerDraw;
	MainScreenRect = &mainRect;
	SideTopRect = &sideTopRect;
	ButtonBackgroundRect = &buttonRect;
	SmallButtonAnimRect = &animRect;
	SideBottomRect = &sideBottomRect;
	LowerScreenRect = &lowerRect;
	SideTopShape = shapes[0].Shape();
	ButtonBackgroundShape = shapes[1].Shape();
	SmallButtonAnimShape = shapes[2].Shape();
	SideBottomShape = shapes[3].Shape();
	LowerScreenSmallShape = shapes[4].Shape();
	LowerScreenLargeShape = shapes[5].Shape();
	MainScreenSmallShape = shapes[6].Shape();
	MainScreenLargeShape = shapes[7].Shape();
	FrameLoaded = true;
}

void DropTestFrame()
{
	using namespace OwnerDraw;
	MainScreenRect = nullptr;
	SideTopRect = nullptr;
	ButtonBackgroundRect = nullptr;
	SmallButtonAnimRect = nullptr;
	SideBottomRect = nullptr;
	LowerScreenRect = nullptr;
	SideTopShape = nullptr;
	ButtonBackgroundShape = nullptr;
	SmallButtonAnimShape = nullptr;
	SideBottomShape = nullptr;
	LowerScreenSmallShape = nullptr;
	LowerScreenLargeShape = nullptr;
	MainScreenSmallShape = nullptr;
	MainScreenLargeShape = nullptr;
	ShellConvert = nullptr;
	Shell2Convert = nullptr;
	SmallButtonAnimConvert = nullptr;
	FrameLoaded = false;
}

void TestMargins()
{
	using namespace OwnerDraw;
	UseTestFrame();
	// The frame of a 1024 x 768 screen: left 112, top 84, right 912,
	// bottom 685.
	mainRect = RectangleStruct{112, 84, 632, 568};
	sideTopRect = RectangleStruct{744, 84, 168, 100};
	lowerRect = RectangleStruct{112, 652, 630, 33};
	RectangleStruct const bounds{5, 6, 1024, 768};
	FillRecorder surface;
	Drawing::RenderWidth = 1023;
	FillFrameMargins(&surface, &bounds);
	Check("margins: none below 1024", surface.Fills.empty());
	Drawing::RenderWidth = 1024;
	Drawing::RenderHeight = 100; // not asked
	FillFrameMargins(&surface, &bounds);
	RectangleStruct const expected[8] = {{0, 0, 112, 84}, {112, 0, 800, 84}, {912, 0, 112, 84}, {912, 84, 112, 600},
		{912, 685, 112, 600}, {112, 685, 800, 84}, {0, 685, 112, 84}, {0, 84, 112, 600}};
	Check("margins: eight", surface.Fills.size() == 8);
	if (surface.Fills.size() == 8) {
		for (int i = 0; i < 8; ++i) {
			FillCall const & fill = surface.Fills[i];
			Check("margins: the strip, within the bounds, black", Same(fill.Clip, expected[i].X, expected[i].Y,
				expected[i].Width, expected[i].Height) && Same(fill.Rect, 5, 6, 1024, 768) && fill.Color == 0);
		}
	}
	DropTestFrame();
}

void TestDrawFrame()
{
	using namespace OwnerDraw;
	static BSurface surface(Wide, High, 1, nullptr);
	screen = &surface;
	Palette shell(1);
	Palette shell2(2);
	Palette anim(3);
	UseTestFrame();
	ShellConvert = &shell.Convert;
	Shell2Convert = &shell2.Convert;
	SmallButtonAnimConvert = &anim.Convert;
	ButtonBackgroundCount = 2;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	// The bounds are cut to 900 x 650 ((1000 - 800) / 2 + 800,
	// (700 - 600) / 2 + 600).
	RectangleStruct const bounds{0, 0, Wide, High};
	sideTopRect = RectangleStruct{899, 0, 1, 1};
	buttonRect = RectangleStruct{300, 10, 1, 7};
	animRect = RectangleStruct{310, 20, 1, 5};
	sideBottomRect = RectangleStruct{899, 649, 1, 1};
	lowerRect = RectangleStruct{10, 649, 1, 1};
	mainRect = RectangleStruct{40, 50, 1, 1};
	draws.clear();
	DrawFrame(&surface, &bounds, false);
	Check("frame: seven shapes", draws.size() == 7);
	if (draws.size() == 7) {
		Check("frame: the side top (SHELL.PAL)", Is(draws[0], 0, 0, 899, 0, 1));
		Check("frame: two button backgrounds down (SHELL2.PAL)", Is(draws[1], 1, 0, 300, 10, 2)
			&& Is(draws[2], 1, 0, 300, 17, 2));
		Check("frame: two button animations, frame 10 (SDBTNANM.PAL)", Is(draws[3], 2, 10, 310, 20, 3)
			&& Is(draws[4], 2, 10, 310, 25, 3));
		Check("frame: the side bottom", Is(draws[5], 3, 0, 899, 649, 1));
		Check("frame: the small lower screen at 640", Is(draws[6], 4, 0, 10, 649, 1));
	}

	// Without the buttons' animation, at 800: the large lower screen; the
	// side top and bottom one past the cut bounds.
	Drawing::RenderWidth = 800;
	sideTopRect = RectangleStruct{900, 0, 1, 1};
	sideBottomRect = RectangleStruct{899, 650, 1, 1};
	ButtonBackgroundCount = 1;
	draws.clear();
	DrawFrame(&surface, &bounds, true);
	Check("frame without buttons: a background and the large lower screen", draws.size() == 2
		&& Is(draws[0], 1, 0, 300, 10, 2) && Is(draws[1], 5, 0, 10, 649, 1));

	// The main screen: small at 640, large otherwise, with the convert
	// given.
	draws.clear();
	DrawMainScreen(&surface, &bounds, &anim.Convert, shapes[6].Shape(), shapes[7].Shape());
	Drawing::RenderWidth = 640;
	DrawMainScreen(&surface, &bounds, &shell2.Convert, shapes[6].Shape(), shapes[7].Shape());
	mainRect = RectangleStruct{40, 650, 1, 1};
	DrawMainScreen(&surface, &bounds, &shell2.Convert, shapes[6].Shape(), shapes[7].Shape());
	Check("main screen: large at 800, small at 640, cut at 650", draws.size() == 2 && Is(draws[0], 7, 0, 40, 50, 3)
		&& Is(draws[1], 6, 0, 40, 50, 2));

	// Both: the frame, then the main screen through SHELL.PAL.
	mainRect = RectangleStruct{40, 50, 1, 1};
	sideTopRect = RectangleStruct{899, 0, 1, 1};
	ButtonBackgroundCount = 0;
	draws.clear();
	DrawFrameAndScreen(&surface, &bounds, false);
	// (No buttons; the side bottom still past the cut.)
	Check("frame and screen", draws.size() == 3 && Is(draws[0], 0, 0, 899, 0, 1) && Is(draws[1], 4, 0, 10, 649, 1)
		&& Is(draws[2], 6, 0, 40, 50, 1));
	DropTestFrame();
	screen = nullptr;
}

// Wave 23b: the frame with a screen's background (0x72E9F0) or the
// multiplayer score screen (0x72EAD0) on it.
// VERIFIES 0x72E9F0
// VERIFIES 0x72EAD0
void TestBackgroundFrames()
{
	using namespace OwnerDraw;
	static BSurface surface(Wide, High, 1, nullptr);
	screen = &surface;
	Palette shell(1);
	Palette shell2(2);
	Palette anim(3);
	Palette background(4);
	Palette score(5);
	UseTestFrame();
	ShellConvert = &shell.Convert;
	Shell2Convert = &shell2.Convert;
	SmallButtonAnimConvert = &anim.Convert;
	ScreenAnimConvert = &background.Convert;
	ScreenBackgroundShape = shapes[6].Shape();
	MPScreenConvert = &score.Convert;
	MPScreenShape = shapes[7].Shape();
	ButtonBackgroundCount = 1;
	Drawing::RenderWidth = 640; // no margins below 1024
	Drawing::RenderHeight = 480;
	RectangleStruct const bounds{0, 0, Wide, High};
	sideTopRect = RectangleStruct{899, 0, 1, 1};
	buttonRect = RectangleStruct{300, 10, 1, 7};
	animRect = RectangleStruct{310, 20, 1, 5};
	sideBottomRect = RectangleStruct{899, 649, 1, 1};
	lowerRect = RectangleStruct{10, 649, 1, 1};
	// Past the frame's cut bounds (900 x 650) but inside the bounds given:
	// the screen's shape is clipped to the bounds as they are.
	mainRect = RectangleStruct{950, 680, 1, 1};
	draws.clear();
	DrawBackgroundFrame(&surface, &bounds);
	Check("background frame: the frame with its buttons, then the background", draws.size() == 6
		&& Is(draws[0], 0, 0, 899, 0, 1) && Is(draws[1], 1, 0, 300, 10, 2) && Is(draws[2], 2, 10, 310, 20, 3)
		&& Is(draws[3], 3, 0, 899, 649, 1) && Is(draws[4], 4, 0, 10, 649, 1) && Is(draws[5], 6, 0, 950, 680, 4));
	draws.clear();
	DrawScoreFrame(&surface, &bounds);
	Check("score frame: the frame, then the score screen", draws.size() == 6 && Is(draws[2], 2, 10, 310, 20, 3)
		&& Is(draws[5], 7, 0, 950, 680, 5));

	// The margins first at 1024 and more (on a surface that records them):
	// eight from the call 0x72E2D0, eight more from DrawFrame's own.
	FillRecorder fills;
	Drawing::RenderWidth = 1024;
	draws.clear();
	DrawScoreFrame(&fills, &bounds);
	Check("score frame: the margins filled twice", fills.Fills.size() == 16
		&& Same(fills.Fills[0].Rect, 0, 0, Wide, High) && Same(fills.Fills[8].Rect, 0, 0, Wide, High));
	ScreenAnimConvert = nullptr;
	ScreenBackgroundShape = nullptr;
	MPScreenConvert = nullptr;
	MPScreenShape = nullptr;
	DropTestFrame();
	screen = nullptr;
}

// ---- files of the test's own ---------------------------------------------------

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

struct ShapeFile
{
	char const * Name;
	short Width;
	short Height;
};

// The sizes w13u_loadframe_test lays out, in the loader's order.
ShapeFile const shapeFiles[10] = {
	{"SDBTNANM.SHP", 40, 20}, {"SDMPBTN.SHP", 30, 25}, {"SDWRNTMP.SHP", 168, 70}, {"MNSCRNS.SHP", 472, 448},
	{"MNSCRNL.SHP", 632, 568}, {"SDTP.SHP", 168, 100}, {"SDBTNBKGD.SHP", 168, 50}, {"SDBTM.SHP", 168, 9},
	{"LWSCRNS.SHP", 470, 31}, {"LWSCRNL.SHP", 630, 33}};
char const * const paletteFiles[3] = {"SHELL.PAL", "SHELL2.PAL", "SDBTNANM.PAL"};

void WriteFrameFiles()
{
	for (ShapeFile const & file : shapeFiles) {
		// One frame of one pixel at the corner.
		TestShape shape;
		shape.Shape()->Width = file.Width;
		shape.Shape()->Height = file.Height;
		Write(file.Name, shape.Bytes, sizeof(shape.Bytes));
	}
	for (char const * name : paletteFiles) {
		unsigned char bytes[768] = {};
		bytes[3] = 1;
		Write(name, bytes, sizeof(bytes));
	}
}

void RemoveFrameFiles()
{
	for (ShapeFile const & file : shapeFiles) {
		Remove(file.Name);
	}
	for (char const * name : paletteFiles) {
		Remove(name);
	}
}

void TestLoadingFrame()
{
	// Not loaded: loaded first (LoadFrameShapes for the shapes), laid out
	// for 640 x 480, then drawn (outside the 64 x 64 surface here).
	using namespace OwnerDraw;
	WriteFrameFiles();
	BSurface alternate(8, 8);
	Surface * const savedAlternate = ScreenSurface::Alternate;
	ScreenSurface::Alternate = &alternate;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	BSurface surface(64, 64);
	RectangleStruct const bounds{0, 0, 64, 64};
	FrameLoaded = false;
	DrawFrame(&surface, &bounds, false);
	SHPStruct * const loaded[10] = {SmallButtonAnimShape, MapButtonShape, WarningTemplateShape, MainScreenSmallShape,
		MainScreenLargeShape, SideTopShape, ButtonBackgroundShape, SideBottomShape, LowerScreenSmallShape,
		LowerScreenLargeShape};
	bool all = true;
	for (int i = 0; i < 10; ++i) {
		all = all && loaded[i] != nullptr && loaded[i]->Width == shapeFiles[i].Width
			&& loaded[i]->Height == shapeFiles[i].Height && !FrameShapeAllocated[i];
	}
	Check("loading: the ten shapes, in order", all);
	Check("loading: the three palettes and their converts", ShellPalette != nullptr && Shell2Palette != nullptr
		&& SmallButtonAnimPalette != nullptr && ShellConvert != nullptr && Shell2Convert != nullptr
		&& SmallButtonAnimConvert != nullptr);
	Check("loading: laid out for 640 x 480, loaded", FrameLoaded && MainScreenRect != nullptr
		&& Same(*SideTopRect, 472, 0, 168, 100) && Same(*LowerScreenRect, 0, 449, 470, 31) && ButtonBackgroundCount == 7);

	// LoadFrameShapes alone: the same files again (from the archives'
	// cache, so not allocated).
	SHPStruct * const before = SideTopShape;
	LoadFrameShapes();
	Check("load shapes: read again", SideTopShape != nullptr && SideTopShape->Width == 168
		&& MapButtonShape != nullptr && MapButtonShape->Height == 25 && !FrameShapeAllocated[5]);
	(void)before;

	UnloadFrame();
	ScreenSurface::Alternate = savedAlternate;
	RemoveFrameFiles();
}

// Wave 23b: the frame loaded afresh (0x72DFB0): not loaded, just loaded;
// loaded, unloaded and loaded again for
// the render size now, as UnloadFrame and LoadFrame make it.
// VERIFIES 0x72DFB0
void TestReloadFrame()
{
	using namespace OwnerDraw;
	WriteFrameFiles();
	BSurface alternate(8, 8);
	Surface * const savedAlternate = ScreenSurface::Alternate;
	ScreenSurface::Alternate = &alternate;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	FrameLoaded = false;
	ReloadFrame();
	Check("reload, not loaded: loaded", FrameLoaded && SideTopShape != nullptr && SideTopShape->Width == 168
		&& ShellConvert != nullptr && MixFileClass::NeutralMD != nullptr && Same(*SideTopRect, 472, 0, 168, 100));

	// The layout LoadFrame makes at 800 x 600, for comparison.
	Drawing::RenderWidth = 800;
	Drawing::RenderHeight = 600;
	UnloadFrame();
	Check("unload: the rectangles freed", !FrameLoaded && MainScreenRect == nullptr);
	LoadFrame();
	RectangleStruct const side = *SideTopRect;
	RectangleStruct const lower = *LowerScreenRect;
	int const buttons = ButtonBackgroundCount;
	UnloadFrame();

	// Loaded at 640, then reloaded at 800.
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	LoadFrame();
	Drawing::RenderWidth = 800;
	Drawing::RenderHeight = 600;
	ReloadFrame();
	Check("reload, loaded: laid out again for 800 x 600", FrameLoaded && SideTopRect != nullptr
		&& Same(*SideTopRect, side.X, side.Y, side.Width, side.Height)
		&& Same(*LowerScreenRect, lower.X, lower.Y, lower.Width, lower.Height) && ButtonBackgroundCount == buttons
		&& !Same(side, 472, 0, 168, 100));
	Check("reload, loaded: the shapes and palettes again", SideTopShape != nullptr && ShellConvert != nullptr
		&& Shell2Convert != nullptr && SmallButtonAnimConvert != nullptr && MixFileClass::NeutralMD != nullptr);

	UnloadFrame();
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	ScreenSurface::Alternate = savedAlternate;
	RemoveFrameFiles();
}

// ---- the picture ---------------------------------------------------------------

// An 8-bit PCX of 3 x 2 pixels of colour 1 (literal bytes), its palette's
// entry 1 (10, 20, 30).
void WritePicture(char const * name)
{
	unsigned char bytes[0x80 + 6 + 1 + 768] = {};
	bytes[0] = 10;   // ZSoft
	bytes[1] = 5;    // version
	bytes[2] = 1;    // run-length
	bytes[3] = 8;    // bits a pixel
	bytes[8] = 2;    // XMax
	bytes[10] = 1;   // YMax
	bytes[0x41] = 1; // planes
	bytes[0x42] = 3; // bytes a line
	for (int i = 0; i < 6; ++i) {
		bytes[0x80 + i] = 1;
	}
	bytes[0x80 + 6] = 12;
	unsigned char * const palette = bytes + 0x80 + 7;
	palette[3] = 10;
	palette[4] = 20;
	palette[5] = 30;
	Write(name, bytes, sizeof(bytes));
}

struct PictureSurface : BSurface
{
	PictureSurface(int width, int height) : BSurface(width, height) {}
	bool CopyFromWhole(Surface * source, bool unknown1, bool unknown2) override
	{
		++Wholes;
		WholeWidth = source->GetWidth();
		WholeHeight = source->GetHeight();
		WholeBytes = source->GetBytesPerPixel();
		WholeFlags = (unknown1 ? 1 : 0) | (unknown2 ? 2 : 0);
		return true;
	}
	bool CopyFrom(RectangleStruct const * toClip, RectangleStruct const * toRect, Surface * source,
		RectangleStruct const * fromClip, RectangleStruct const * fromRect, bool transparent, bool unknown2) override
	{
		++Copies;
		ToClip = *toClip;
		To = *toRect;
		FromClip = *fromClip;
		From = *fromRect;
		SourceBytes = source->GetBytesPerPixel();
		CopyFlags = (transparent ? 1 : 0) | (unknown2 ? 2 : 0);
		return true;
	}
	unsigned short Pixel(int x, int y) const
	{
		return static_cast<unsigned short const *>(Buffer.Block)[y * Width + x];
	}
	int Wholes = 0;
	int WholeWidth = 0;
	int WholeHeight = 0;
	int WholeBytes = 0;
	int WholeFlags = 0;
	int Copies = 0;
	RectangleStruct ToClip{};
	RectangleStruct To{};
	RectangleStruct FromClip{};
	RectangleStruct From{};
	int SourceBytes = 0;
	int CopyFlags = 0;
};

void TestPicture()
{
	using namespace OwnerDraw;
	char const * const name = "W14UPIC.PCX";
	WritePicture(name);
	UseTestFrame();
	mainRect = RectangleStruct{0, 0, 1, 1};
	sideTopRect = RectangleStruct{0, 0, 1, 1};
	buttonRect = RectangleStruct{0, 0, 1, 1};
	animRect = RectangleStruct{0, 0, 1, 1};
	sideBottomRect = RectangleStruct{0, 0, 1, 1};
	lowerRect = RectangleStruct{0, 0, 1, 1};
	ButtonBackgroundCount = 0;
	Drawing::RenderWidth = 640;
	// Frame shapes off: the frame surface is made, drawn on (nothing) and
	// copied whole.
	SideTopShape = nullptr;
	LowerScreenSmallShape = nullptr;
	LowerScreenLargeShape = nullptr;
	MainScreenSmallShape = nullptr;
	MainScreenLargeShape = nullptr;
	SideBottomShape = nullptr;

	// Without a palette: copied as it is, at the corner.
	PictureSurface target(20, 10);
	Draw_Picture_File(name, &target, nullptr);
	Check("picture: the frame copied whole first (16-bit, the target's size, false, true)", target.Wholes == 1
		&& target.WholeWidth == 20 && target.WholeHeight == 10 && target.WholeBytes == 2 && target.WholeFlags == 2);
	Check("picture: copied at the corner, its size, within the target and itself", target.Copies == 1
		&& Same(target.To, 0, 0, 3, 2) && Same(target.ToClip, 0, 0, 20, 10) && Same(target.From, 0, 0, 3, 2)
		&& Same(target.FromClip, 0, 0, 3, 2) && target.SourceBytes == 1 && target.CopyFlags == 2);

	// Wider than 1024: centred in the tactical view (window 1100 x 800,
	// the sidebar on the left: 932 x 768; (932 - 3) / 2, (768 - 2) / 2).
	RectangleStruct const savedWindow = DSurface::WindowBounds;
	DSurface::WindowBounds = RectangleStruct{0, 0, 1100, 800};
	GameOptionsClass::Instance.SidebarMode = false;
	PictureSurface wide(1100, 40);
	Draw_Picture_File(name, &wide, nullptr);
	Check("picture on a wide surface: centred in the view", wide.Copies == 1 && Same(wide.To, 464, 383, 3, 2)
		&& Same(wide.ToClip, 0, 0, 1100, 40));

	// With a palette: the PCX palette read into it, the picture drawn
	// through a ConvertClass of it at (x, y).
	BytePalette palette{};
	PictureSurface drawn(20, 10);
	for (int y = 0; y < 10; ++y) {
		for (int x = 0; x < 20; ++x) {
			static_cast<unsigned short *>(drawn.Buffer.Block)[y * 20 + x] = 0x5A5A;
		}
	}
	Draw_Picture_File(name, &drawn, &palette);
	Check("palette: the picture's", palette.Entries[1].R == 10 && palette.Entries[1].G == 20 && palette.Entries[1].B == 30);
	unsigned short const ink = drawn.Pixel(0, 0);
	bool inside = ink != 0x5A5A;
	for (int y = 0; y < 2; ++y) {
		for (int x = 0; x < 3; ++x) {
			inside = inside && drawn.Pixel(x, y) == ink;
		}
	}
	Check("palette: the 3 x 2 picture drawn at the corner", inside && drawn.Pixel(3, 0) == 0x5A5A
		&& drawn.Pixel(0, 2) == 0x5A5A && drawn.Copies == 0 && drawn.Wholes == 1);

	// No such file: nothing at all.
	PictureSurface none(20, 10);
	Draw_Picture_File("W14UNONE.PCX", &none, nullptr);
	Check("no file: nothing", none.Wholes == 0 && none.Copies == 0);

	DSurface::WindowBounds = savedWindow;
	DropTestFrame();
	Remove(name);
}

} // namespace

int main()
{
	// The archives' CD check (CD::ForceAvailable) asks for no disc, as
	// Bootstrap has it for the game's own archives.
	Game::RequiredCD = -2;
	// A directory of the test's own for the files it writes.
	std::filesystem::path const home = std::filesystem::current_path();
	std::filesystem::path const own = home / "w14u_ownerframe.dir";
	std::filesystem::create_directories(own);
	std::filesystem::current_path(own);
	int const savedWidth = Drawing::RenderWidth;
	int const savedHeight = Drawing::RenderHeight;

	TestMargins();
	TestDrawFrame();
	TestLoadingFrame();
	TestBackgroundFrames();
	TestReloadFrame();
	TestPicture();

	Drawing::RenderWidth = savedWidth;
	Drawing::RenderHeight = savedHeight;
	std::filesystem::current_path(home);
	std::error_code ignored;
	std::filesystem::remove_all(own, ignored);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
