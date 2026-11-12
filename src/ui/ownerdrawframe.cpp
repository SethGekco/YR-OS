#include "ui/ownerdraw.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "graphics/shpstruct.h"
#include "mix/mixfileclass.h"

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
// a null answer and reads through it further on; here the allocation does
// not fail.
RectangleStruct * New_Rect(int x, int y, int width, int height)
{
	return new RectangleStruct{x, y, width, height};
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

// The eight rectangles freed (0x7C8B3D) and cleared, in the executable's
// order.
void Free_Rects()
{
	RectangleStruct ** const rects[] = {&SmallButtonAnimRect, &MapButtonRect, &WarningTemplateRect, &MainScreenRect,
		&SideTopRect, &ButtonBackgroundRect, &SideBottomRect, &LowerScreenRect};
	for (RectangleStruct ** rect : rects) {
		delete *rect;
		*rect = nullptr;
	}
}

} // namespace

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
	Free_Rects();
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

// gamemd 0x72DEF0 OwnerDraw::UnloadFrame() (?)
void UnloadFrame()
{
	if (!FrameLoaded) {
		return;
	}
	FrameLoaded = false;
	ReleaseFrameShapes();
	ReleaseFramePalettes();
	Free_Rects();
	MixFileClass::ReleaseNeutral(); // 0x534DE0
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

} // namespace OwnerDraw
