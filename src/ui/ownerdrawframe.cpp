#include "ui/ownerdraw.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "drawing/shapedraw.h"
#include "file/filesystem.h"
#include "graphics/surface.h"
#include "graphics/shpstruct.h"
#include "mix/mixfileclass.h"
#include "runtime/fixes.h"

#include <new>

namespace OwnerDraw {

SHPStruct * SmallButtonAnimShape = nullptr;
SHPStruct * MapButtonShape = nullptr;
SHPStruct * WarningTemplateShape = nullptr;
SHPStruct * MainScreenSmallShape = nullptr;
SHPStruct * MainScreenLargeShape = nullptr;
SHPStruct * SideTopShape = nullptr;
SHPStruct * ButtonBackgroundShape = nullptr;
SHPStruct * SideBottomShape = nullptr;
SHPStruct * LowerScreenSmallShape = nullptr;
SHPStruct * LowerScreenLargeShape = nullptr;
bool FrameShapeAllocated[10] = {};

BytePalette * ShellPalette = nullptr;
ConvertClass * ShellConvert = nullptr;
BytePalette * Shell2Palette = nullptr;
ConvertClass * Shell2Convert = nullptr;
BytePalette * SmallButtonAnimPalette = nullptr;
ConvertClass * SmallButtonAnimConvert = nullptr;

bool FrameLoaded = false;

RectangleStruct * SmallButtonAnimRect = nullptr;
RectangleStruct * MapButtonRect = nullptr;
RectangleStruct * WarningTemplateRect = nullptr;
RectangleStruct * MainScreenRect = nullptr;
RectangleStruct * SideTopRect = nullptr;
RectangleStruct * ButtonBackgroundRect = nullptr;
RectangleStruct * SideBottomRect = nullptr;
RectangleStruct * LowerScreenRect = nullptr;

int ButtonBackgroundCount = 0;

namespace {

// operator new(0x10) (0x7C8E17) and the four stores: the executable keeps
// a null answer, so the stores and the reads further on go through null.
RectangleStruct * New_Rect(int x, int y, int width, int height)
{
	RectangleStruct * const rect = static_cast<RectangleStruct *>(::operator new(sizeof(RectangleStruct), std::nothrow));
	if constexpr (Fixes::Enabled) {
		// FIX FrameRectNotMade: the executable stores the four values into a
		// frame rectangle operator new could not make (null: a fault);
		// this skips the stores and answers the null (the reads further on
		// still go through it).
		if (rect == nullptr) {
			return nullptr;
		}
	}
	rect->X = x;
	rect->Y = y;
	rect->Width = width;
	rect->Height = height;
	return rect;
}

// One shape of the frame: destroyed and freed when the loader allocated
// it (0x69E500, 0x7C8B3D), its flag cleared when set; the pointer is
// cleared either way.
void Release_Shape(SHPStruct *& shape, bool & allocated)
{
	SHPStruct * const held = shape;
	if (allocated) {
		if (held != nullptr) {
			held->~SHPStruct();
			::operator delete(held);
		}
		allocated = false;
	}
	shape = nullptr;
}

// One palette and its ConvertClass: the palette freed (0x7C8B3D), the
// ConvertClass deleted through slot 0 with 1, each pointer cleared.
void Release_Palette(BytePalette *& palette, ConvertClass *& convert)
{
	if (palette != nullptr) {
		::operator delete(palette);
		palette = nullptr;
	}
	if (convert != nullptr) {
		delete convert;
		convert = nullptr;
	}
}

} // namespace

// The eight rectangles freed (0x7C8B3D, null or not) and cleared, in the
// executable's order (0xB0FC10..0xB0FC2C).
// gamemd 0x72F1D0 OwnerDraw::FreeFrameRects() (?)
void FreeFrameRects()
{
	RectangleStruct ** const rects[] = {&SmallButtonAnimRect, &MapButtonRect, &WarningTemplateRect, &MainScreenRect,
		&SideTopRect, &ButtonBackgroundRect, &SideBottomRect, &LowerScreenRect};
	for (RectangleStruct ** rect : rects) {
		delete *rect;
		*rect = nullptr;
	}
}

// gamemd 0x72EC70 OwnerDraw::LayoutFrame(int, int) (?)
void LayoutFrame(int width, int height)
{
	// The frame's left edge and right end: an 800-wide frame centred on a
	// screen of 1024 or more (the halves divided toward zero).
	int left = 0;
	int right = width;
	if (width >= 0x400) {
		left = (width - 800) / 2;
		right = width - left;
	}
	// Its top, its bottom, and the bottom less the top margin twice.
	int top = 0;
	int inner = height;
	int bottom = height;
	if (height >= 0x300) {
		top = (height - 600) / 2;
		bottom = height - top;
		inner = height - top * 2;
	}
	// SHPStruct Width +0x02, Height +0x04 throughout.
	SHPStruct const * const main = width != 640 ? MainScreenLargeShape : MainScreenSmallShape;
	short const mainWidth = main->Width;
	short const mainHeight = (height != 480 ? MainScreenLargeShape : MainScreenSmallShape)->Height;
	MainScreenRect = New_Rect(left, top, mainWidth, mainHeight);

	int const sideWidth = SideTopShape->Width;
	int const sideLeft = right - sideWidth;
	SideTopRect = New_Rect(sideLeft, top, sideWidth, SideTopShape->Height);
	WarningTemplateRect = New_Rect(sideLeft, top, sideWidth, WarningTemplateShape->Height);
	ButtonBackgroundRect = New_Rect(sideLeft, SideTopRect->Height + top, sideWidth, ButtonBackgroundShape->Height);

	short const animWidth = SmallButtonAnimShape->Width;
	SmallButtonAnimRect = New_Rect(ButtonBackgroundRect->Width - animWidth + ButtonBackgroundRect->X,
		ButtonBackgroundRect->Y, animWidth, SmallButtonAnimShape->Height);

	short const mapWidth = MapButtonShape->Width;
	short const mapHeight = MapButtonShape->Height;
	MapButtonRect = New_Rect(right - mapWidth, ButtonBackgroundRect->Height + ButtonBackgroundRect->Y - mapHeight,
		mapWidth, mapHeight);

	// idiv: a button background of height 0 faults the executable.
	ButtonBackgroundCount = (inner - SideTopRect->Height) / ButtonBackgroundRect->Height;
	int const buttons = ButtonBackgroundRect->Height * ButtonBackgroundCount;
	short const bottomWidth = SideBottomShape->Width;
	SideBottomRect = New_Rect(right - bottomWidth, ButtonBackgroundRect->Y + buttons, bottomWidth,
		inner - (SideTopRect->Height + buttons));

	short const lowerWidth = (width != 640 ? LowerScreenLargeShape : LowerScreenSmallShape)->Width;
	short const lowerHeight = (height != 480 ? LowerScreenLargeShape : LowerScreenSmallShape)->Height;
	LowerScreenRect = New_Rect(left, bottom - lowerHeight, lowerWidth, lowerHeight);
}

// gamemd 0x72E1B0 OwnerDraw::RelayoutFrame(int, int) (?)
void RelayoutFrame(int width, int height)
{
	FreeFrameRects(); // 0x72F1D0's steps, in line
	LayoutFrame(width, height); // a tail jump
}

// gamemd 0x72EF60 OwnerDraw::ReleaseFrameShapes() (?)
void ReleaseFrameShapes()
{
	Release_Shape(SmallButtonAnimShape, FrameShapeAllocated[0]);
	Release_Shape(MapButtonShape, FrameShapeAllocated[1]);
	Release_Shape(WarningTemplateShape, FrameShapeAllocated[2]);
	Release_Shape(MainScreenSmallShape, FrameShapeAllocated[3]);
	Release_Shape(MainScreenLargeShape, FrameShapeAllocated[4]);
	Release_Shape(SideTopShape, FrameShapeAllocated[5]);
	Release_Shape(ButtonBackgroundShape, FrameShapeAllocated[6]);
	Release_Shape(SideBottomShape, FrameShapeAllocated[7]);
	Release_Shape(LowerScreenSmallShape, FrameShapeAllocated[8]);
	Release_Shape(LowerScreenLargeShape, FrameShapeAllocated[9]);
}

// gamemd 0x72F140 OwnerDraw::ReleaseFramePalettes() (?)
void ReleaseFramePalettes()
{
	Release_Palette(ShellPalette, ShellConvert);
	Release_Palette(Shell2Palette, Shell2Convert);
	Release_Palette(SmallButtonAnimPalette, SmallButtonAnimConvert);
}

// gamemd 0x72DDB0 OwnerDraw::LoadFrame() (?)
void LoadFrame()
{
	if (FrameLoaded) { // 0xB0FBE0
		return;
	}
	MixFileClass::LoadNeutral(); // 0x534E50; the answer is not looked at
	// The file names are the pointers at 0x844CD4..0x844CF8 (the shapes)
	// and 0x844BE4..0x844BEC (the palettes); each load hands the
	// allocated flag (EDX) and the name (ECX) to the __fastcall loader.
	SmallButtonAnimShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("SDBTNANM.SHP", FrameShapeAllocated[0]));
	MapButtonShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("SDMPBTN.SHP", FrameShapeAllocated[1]));
	WarningTemplateShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("SDWRNTMP.SHP", FrameShapeAllocated[2]));
	MainScreenSmallShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("MNSCRNS.SHP", FrameShapeAllocated[3]));
	MainScreenLargeShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("MNSCRNL.SHP", FrameShapeAllocated[4]));
	SideTopShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("SDTP.SHP", FrameShapeAllocated[5]));
	ButtonBackgroundShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("SDBTNBKGD.SHP", FrameShapeAllocated[6]));
	SideBottomShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("SDBTM.SHP", FrameShapeAllocated[7]));
	LowerScreenSmallShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("LWSCRNS.SHP", FrameShapeAllocated[8]));
	LowerScreenLargeShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("LWSCRNL.SHP", FrameShapeAllocated[9]));
	ConvertClass::CreateFromFile("SHELL.PAL", ShellPalette, ShellConvert); // 0x72ADE0
	ConvertClass::CreateFromFile("SHELL2.PAL", Shell2Palette, Shell2Convert);
	ConvertClass::CreateFromFile("SDBTNANM.PAL", SmallButtonAnimPalette, SmallButtonAnimConvert);
	// The layout reads the shapes' sizes unchecked: a missing shape faults
	// the executable here, and so it does here.
	LayoutFrame(Drawing::RenderWidth, Drawing::RenderHeight); // 0x8A00A4, 0x8A00A8
	FrameLoaded = true;
}

// gamemd 0x72DEF0 OwnerDraw::UnloadFrame() (?)
void UnloadFrame()
{
	if (!FrameLoaded) {
		return;
	}
	FrameLoaded = false;
	ReleaseFrameShapes();
	ReleaseFramePalettes();
	FreeFrameRects(); // 0x72F1D0's steps, in line
	MixFileClass::ReleaseNeutral(); // 0x534DE0
}

// gamemd 0x72DFB0 OwnerDraw::ReloadFrame() (?)
void ReloadFrame()
{
	// UnloadFrame's steps in line (FrameLoaded cleared first), then
	// LoadFrame's, whose test of FrameLoaded can no longer stop it.
	UnloadFrame();
	LoadFrame();
}

// gamemd 0x72E260 OwnerDraw::IsFrameLoaded() (?)
bool IsFrameLoaded()
{
	return FrameLoaded;
}

// gamemd 0x72E280 OwnerDraw::GetShellConvert() (?)
ConvertClass * GetShellConvert()
{
	return ShellConvert;
}

// gamemd 0x72E2A0 OwnerDraw::GetShell2Convert() (?)
ConvertClass * GetShell2Convert()
{
	return Shell2Convert;
}

// gamemd 0x72E2C0 OwnerDraw::GetSmallButtonAnimConvert()
ConvertClass * GetSmallButtonAnimConvert()
{
	return SmallButtonAnimConvert;
}

// gamemd 0x72E270 OwnerDraw::GetShellPalette() (?)
BytePalette * GetShellPalette()
{
	return ShellPalette;
}

// gamemd 0x72E290 OwnerDraw::GetShell2Palette() (?)
BytePalette * GetShell2Palette()
{
	return Shell2Palette;
}

// gamemd 0x72E2B0 OwnerDraw::GetSmallButtonAnimPalette() (?)
BytePalette * GetSmallButtonAnimPalette()
{
	return SmallButtonAnimPalette;
}

// The names are the pointers at 0x844BE4, 0x844BE8 and 0x844BEC.
// gamemd 0x72EC30 OwnerDraw::LoadFramePalettes() (?)
void LoadFramePalettes()
{
	ConvertClass::CreateFromFile("SHELL.PAL", ShellPalette, ShellConvert); // 0x72ADE0; 0xB0FBC8, 0xB0FBCC
	ConvertClass::CreateFromFile("SHELL2.PAL", Shell2Palette, Shell2Convert);                     // 0xB0FBD0, 0xB0FBD4
	ConvertClass::CreateFromFile("SDBTNANM.PAL", SmallButtonAnimPalette, SmallButtonAnimConvert); // 0xB0FBD8, 0xB0FBDC
}

namespace {

// The bounds cut at the frame's right and bottom ends (inlined in both
// painters).
RectangleStruct Frame_Clip(RectangleStruct const & bounds)
{
	RectangleStruct clip{bounds.X, bounds.Y, bounds.Width, bounds.Height};
	if (clip.Width > 800) {
		clip.Width = (clip.Width - 800) / 2 + 800;
	}
	if (clip.Height > 600) {
		clip.Height = (clip.Height - 600) / 2 + 600;
	}
	return clip;
}

// One frame shape: flag 0x400, brightness 1000, nothing else.
void Frame_Shape(Surface * surface, ConvertClass * convert, SHPStruct * shape, int frame, Point2D const & where,
	RectangleStruct const & clip)
{
	CC_Draw_Shape(surface, convert, shape, frame, &where, &clip, 0x400, nullptr, 0, 0, 1000, 0, nullptr, 0, 0, 0); // 0x4AED70
}

} // namespace

// gamemd 0x72EB50 OwnerDraw::LoadFrameShapes() (?)
void LoadFrameShapes()
{
	// The names are the pointers at 0x844CD4..0x844CF8, the flags at
	// 0xB0FC95..0xB0FC9E (0x4A38D0 is __fastcall: the name in ECX, the
	// flag in EDX).
	SmallButtonAnimShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("SDBTNANM.SHP", FrameShapeAllocated[0]));
	MapButtonShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("SDMPBTN.SHP", FrameShapeAllocated[1]));
	WarningTemplateShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("SDWRNTMP.SHP", FrameShapeAllocated[2]));
	MainScreenSmallShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("MNSCRNS.SHP", FrameShapeAllocated[3]));
	MainScreenLargeShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("MNSCRNL.SHP", FrameShapeAllocated[4]));
	SideTopShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("SDTP.SHP", FrameShapeAllocated[5]));
	ButtonBackgroundShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("SDBTNBKGD.SHP", FrameShapeAllocated[6]));
	SideBottomShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("SDBTM.SHP", FrameShapeAllocated[7]));
	LowerScreenSmallShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("LWSCRNS.SHP", FrameShapeAllocated[8]));
	LowerScreenLargeShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("LWSCRNL.SHP", FrameShapeAllocated[9]));
}

// gamemd 0x72E2D0 OwnerDraw::FillFrameMargins(Surface *, RectangleStruct const *) (?)
void FillFrameMargins(Surface * surface, RectangleStruct const * bounds)
{
	if (Drawing::RenderWidth < 0x400) { // 0x8A00A4
		return;
	}
	int const left = MainScreenRect->X;                            // +0x00
	int const top = MainScreenRect->Y;                             // +0x04
	int const right = SideTopRect->X + SideTopRect->Width;         // +0x00, +0x08
	int const bottom = LowerScreenRect->Y + LowerScreenRect->Height; // +0x04, +0x0C
	// One rectangle on the stack rewritten field by field between the
	// calls; the values each call sees, in order. The two right strips and
	// the left one are 600 high whatever the screen.
	RectangleStruct const margins[] = {
		{0, 0, left, top},
		{left, 0, 800, top},
		{right, 0, left, top},
		{right, top, left, 600},
		{right, bottom, left, 600},
		{left, bottom, 800, top},
		{0, bottom, left, top},
		{0, top, left, 600},
	};
	for (RectangleStruct const & margin : margins) {
		surface->FillRectEx(margin, *bounds, 0); // slot 4
	}
}

// gamemd 0x72E450 OwnerDraw::DrawFrame(Surface *, RectangleStruct const *, bool) (?)
void DrawFrame(Surface * surface, RectangleStruct const * bounds, bool withoutButtons)
{
	if (!FrameLoaded) { // 0xB0FBE0
		// LoadFrame's steps with the shapes through LoadFrameShapes.
		MixFileClass::LoadNeutral(); // 0x534E50; the answer is not looked at
		LoadFrameShapes();           // 0x72EB50
		ConvertClass::CreateFromFile("SHELL.PAL", ShellPalette, ShellConvert); // 0x72ADE0; 0x844BE4
		ConvertClass::CreateFromFile("SHELL2.PAL", Shell2Palette, Shell2Convert);
		ConvertClass::CreateFromFile("SDBTNANM.PAL", SmallButtonAnimPalette, SmallButtonAnimConvert);
		LayoutFrame(Drawing::RenderWidth, Drawing::RenderHeight); // 0x72EC70
		FrameLoaded = true;
	}
	FillFrameMargins(surface, bounds); // 0x72E2D0
	RectangleStruct const clip = Frame_Clip(*bounds);

	Point2D where{SideTopRect->X, SideTopRect->Y};
	Frame_Shape(surface, ShellConvert, SideTopShape, 0, where, clip);

	// The count is read again after each shape; the rectangle's height
	// too.
	where = Point2D{ButtonBackgroundRect->X, ButtonBackgroundRect->Y};
	for (int i = 0; i < ButtonBackgroundCount; ++i) {
		Frame_Shape(surface, Shell2Convert, ButtonBackgroundShape, 0, where, clip);
		where.Y += ButtonBackgroundRect->Height;
	}
	if (!withoutButtons) {
		where = Point2D{SmallButtonAnimRect->X, SmallButtonAnimRect->Y};
		for (int i = 0; i < ButtonBackgroundCount; ++i) {
			Frame_Shape(surface, SmallButtonAnimConvert, SmallButtonAnimShape, 10, where, clip);
			where.Y += SmallButtonAnimRect->Height;
		}
	}

	where = Point2D{SideBottomRect->X, SideBottomRect->Y};
	Frame_Shape(surface, ShellConvert, SideBottomShape, 0, where, clip);

	where = Point2D{LowerScreenRect->X, LowerScreenRect->Y};
	SHPStruct * const lower = Drawing::RenderWidth == 640 ? LowerScreenSmallShape : LowerScreenLargeShape;
	Frame_Shape(surface, ShellConvert, lower, 0, where, clip);
}

// gamemd 0x72E730 OwnerDraw::DrawMainScreen(Surface *, RectangleStruct const *, ConvertClass *, SHPStruct *, SHPStruct *) (?)
void DrawMainScreen(Surface * surface, RectangleStruct const * bounds, ConvertClass * convert, SHPStruct * small,
	SHPStruct * large)
{
	RectangleStruct const clip = Frame_Clip(*bounds);
	Point2D const where{MainScreenRect->X, MainScreenRect->Y};
	Frame_Shape(surface, convert, Drawing::RenderWidth == 640 ? small : large, 0, where, clip);
}

// gamemd 0x72E820 OwnerDraw::DrawFrameAndScreen(Surface *, RectangleStruct const *, bool) (?)
void DrawFrameAndScreen(Surface * surface, RectangleStruct const * bounds, bool withoutButtons)
{
	DrawFrame(surface, bounds, withoutButtons);
	// The globals are read after DrawFrame (which may have loaded them).
	DrawMainScreen(surface, bounds, ShellConvert, MainScreenSmallShape, MainScreenLargeShape);
}

namespace {

// The margins, the frame with its buttons, then frame 0 of `shape` in
// `convert` at the main screen rectangle's corner, clipped to `bounds`.
void Draw_Frame_With(Surface * surface, RectangleStruct const * bounds, ConvertClass * convert, SHPStruct * shape)
{
	FillFrameMargins(surface, bounds); // 0x72E2D0
	DrawFrame(surface, bounds, false); // 0x72E450
	// The rectangle is read after DrawFrame (which may have laid it out).
	Point2D const where{MainScreenRect->X, MainScreenRect->Y}; // 0xB0FC1C
	CC_Draw_Shape(surface, convert, shape, 0, &where, bounds, 0x400, nullptr, 0, 0, 1000, 0, nullptr, 0, 0, 0); // 0x4AED70
}

} // namespace

// gamemd 0x72E9F0 OwnerDraw::DrawBackgroundFrame(Surface *, RectangleStruct const *) (?)
void DrawBackgroundFrame(Surface * surface, RectangleStruct const * bounds)
{
	// The executable reads the shape and convert after DrawFrame, which
	// does not change them.
	Draw_Frame_With(surface, bounds, ScreenAnimConvert, ScreenBackgroundShape); // 0xB0FBA8, 0xB0FB34
}

// gamemd 0x72EAD0 OwnerDraw::DrawScoreFrame(Surface *, RectangleStruct const *) (?)
void DrawScoreFrame(Surface * surface, RectangleStruct const * bounds)
{
	Draw_Frame_With(surface, bounds, MPScreenConvert, MPScreenShape); // 0xB0FBB4, 0xB0FB1C
}

// gamemd 0x72E990 OwnerDraw::DrawBackgroundScreen(Surface *, RectangleStruct const *) (?)
void DrawBackgroundScreen(Surface * surface, RectangleStruct const * bounds)
{
	Point2D const where{MainScreenRect->X, MainScreenRect->Y}; // 0xB0FC1C; +0x00, +0x04
	CC_Draw_Shape(surface, ScreenAnimConvert, ScreenBackgroundShape, 0, &where, bounds, 0x400, nullptr, 0, 0, 1000, 0,
		nullptr, 0, 0, 0); // 0x4AED70; 0xB0FBA8, 0xB0FB34
}

// gamemd 0x72EA70 OwnerDraw::DrawScoreScreen(Surface *, RectangleStruct const *) (?)
void DrawScoreScreen(Surface * surface, RectangleStruct const * bounds)
{
	Point2D const where{MainScreenRect->X, MainScreenRect->Y}; // 0xB0FC1C; +0x00, +0x04
	CC_Draw_Shape(surface, MPScreenConvert, MPScreenShape, 0, &where, bounds, 0x400, nullptr, 0, 0, 1000, 0, nullptr,
		0, 0, 0); // 0x4AED70; 0xB0FBB4, 0xB0FB1C
}

} // namespace OwnerDraw
