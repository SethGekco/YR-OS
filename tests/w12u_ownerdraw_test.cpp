// OwnerDraw's dialog frame (layout, release, unload, accessors) and
// TacticalClass::ViewBounds (wave 12b, upper range).
// VERIFIES 0x72EC70
// VERIFIES 0x72E1B0
// VERIFIES 0x72EF60
// VERIFIES 0x72F140
// VERIFIES 0x72DEF0
// VERIFIES 0x72E260
// VERIFIES 0x72E280
// VERIFIES 0x72E2A0
// VERIFIES 0x72E2C0
// VERIFIES 0x72AD20
//
// Expected values by hand from the pseudocode and the disassembly.
#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "tactical/tacticalclass.h"
#include "ui/ownerdraw.h"

#include <cstdio>
#include <new>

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

// A surface of which only the pixel size matters (for a ConvertClass).
class FakeSurface : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
};

// Shapes that are not the loader's (never freed by the release).
SHPStruct Anim{0, 40, 20, 1};
SHPStruct Map{0, 30, 25, 1};
SHPStruct Warning{0, 168, 70, 1};
SHPStruct MainSmall{0, 472, 448, 1};
SHPStruct MainLarge{0, 632, 568, 1};
SHPStruct Top{0, 168, 100, 1};
SHPStruct Background{0, 168, 50, 1};
SHPStruct Bottom{0, 168, 9, 1};
SHPStruct LowerSmall{0, 470, 31, 1};
SHPStruct LowerLarge{0, 630, 33, 1};

void Install_Shapes()
{
	using namespace OwnerDraw;
	SmallButtonAnimShape = &Anim;
	MapButtonShape = &Map;
	WarningTemplateShape = &Warning;
	MainScreenSmallShape = &MainSmall;
	MainScreenLargeShape = &MainLarge;
	SideTopShape = &Top;
	ButtonBackgroundShape = &Background;
	SideBottomShape = &Bottom;
	LowerScreenSmallShape = &LowerSmall;
	LowerScreenLargeShape = &LowerLarge;
}

// A shape as the loader allocates one (a plain block of the file).
SHPStruct * Allocated_Shape()
{
	return new (::operator new(sizeof(SHPStruct))) SHPStruct{0, 8, 8, 1};
}

// The rectangles freed as the release does, so each layout starts clean.
void Free_Rects()
{
	using namespace OwnerDraw;
	RectangleStruct ** const rects[] = {&SmallButtonAnimRect, &MapButtonRect, &WarningTemplateRect, &MainScreenRect,
		&SideTopRect, &ButtonBackgroundRect, &SideBottomRect, &LowerScreenRect};
	for (RectangleStruct ** rect : rects) {
		delete *rect;
		*rect = nullptr;
	}
}

void TestLayout()
{
	using namespace OwnerDraw;
	Install_Shapes();

	// 640 by 480: the small main and lower screens, no margins.
	LayoutFrame(640, 480);
	Check("640: main", Is(MainScreenRect, 0, 0, 472, 448));
	Check("640: side top at the right", Is(SideTopRect, 472, 0, 168, 100));
	Check("640: warning over the side top", Is(WarningTemplateRect, 472, 0, 168, 70));
	Check("640: button background under the top", Is(ButtonBackgroundRect, 472, 100, 168, 50));
	Check("640: animation at the background's right", Is(SmallButtonAnimRect, 600, 100, 40, 20));
	Check("640: map button at the background's bottom right", Is(MapButtonRect, 610, 125, 30, 25));
	Check("640: 380 / 50 backgrounds, down", ButtonBackgroundCount == 7);
	Check("640: side bottom fills the rest", Is(SideBottomRect, 472, 450, 168, 30));
	Check("640: lower screen at the bottom", Is(LowerScreenRect, 0, 449, 470, 31));
	Free_Rects();

	// 1280 by 1024: an 800 by 600 frame centred, the large screens.
	LayoutFrame(1280, 1024);
	Check("1280: main", Is(MainScreenRect, 240, 212, 632, 568));
	Check("1280: side top", Is(SideTopRect, 872, 212, 168, 100));
	Check("1280: button background", Is(ButtonBackgroundRect, 872, 312, 168, 50));
	Check("1280: animation", Is(SmallButtonAnimRect, 1000, 312, 40, 20));
	Check("1280: map button", Is(MapButtonRect, 1010, 337, 30, 25));
	Check("1280: ten backgrounds", ButtonBackgroundCount == 10);
	Check("1280: side bottom of height 0", Is(SideBottomRect, 872, 812, 168, 0));
	Check("1280: lower screen above the bottom margin", Is(LowerScreenRect, 240, 779, 630, 33));
	Free_Rects();

	// 640 by 600: widths of the small shapes, heights of the large ones.
	LayoutFrame(640, 600);
	Check("640x600: main mixed", Is(MainScreenRect, 0, 0, 472, 568));
	Check("640x600: lower mixed", Is(LowerScreenRect, 0, 567, 470, 33));
	Check("640x600: ten backgrounds", ButtonBackgroundCount == 10);
	Free_Rects();

	// 1025 wide: the margin (225 / 2) rounds down.
	LayoutFrame(1025, 600);
	Check("1025: left margin 112", MainScreenRect->X == 112 && SideTopRect->X == 913 - 168);

	// The relayout frees the old rectangles and lays out again.
	RelayoutFrame(800, 600);
	Check("relayout: main", Is(MainScreenRect, 0, 0, 632, 568));
	Check("relayout: side top", Is(SideTopRect, 632, 0, 168, 100));
	Check("relayout: lower", Is(LowerScreenRect, 0, 567, 630, 33));
	Free_Rects();
}

void TestRelease()
{
	using namespace OwnerDraw;
	Install_Shapes();
	SHPStruct * const own = Allocated_Shape();
	SHPStruct * const own2 = Allocated_Shape();
	MapButtonShape = own;
	FrameShapeAllocated[1] = true;
	LowerScreenLargeShape = own2;
	FrameShapeAllocated[9] = true;
	// Allocated but already null: only the flag is cleared.
	SideTopShape = nullptr;
	FrameShapeAllocated[5] = true;
	ReleaseFrameShapes();
	bool allNull = SmallButtonAnimShape == nullptr && MapButtonShape == nullptr && WarningTemplateShape == nullptr
		&& MainScreenSmallShape == nullptr && MainScreenLargeShape == nullptr && SideTopShape == nullptr
		&& ButtonBackgroundShape == nullptr && SideBottomShape == nullptr && LowerScreenSmallShape == nullptr
		&& LowerScreenLargeShape == nullptr;
	bool noFlags = true;
	for (bool flag : FrameShapeAllocated) {
		noFlags = noFlags && !flag;
	}
	Check("shapes: all cleared (the allocated ones freed)", allNull);
	Check("shapes: no flag left", noFlags);
	Check("shapes: the others untouched", Anim.Width == 40 && Map.Width == 30);

	BytePalette const black;
	FakeSurface surface;
	int const listed = ConvertClass::Array.Count;
	ShellPalette = new BytePalette;
	ShellConvert = new ConvertClass(black, black, &surface, 1, true);
	SmallButtonAnimConvert = new ConvertClass(black, black, &surface, 1, true);
	Check("palettes: two converts listed", ConvertClass::Array.Count == listed + 2);
	Check("getter: SHELL.PAL", GetShellConvert() == ShellConvert && GetShell2Convert() == nullptr);
	Check("getter: SDBTNANM.PAL", GetSmallButtonAnimConvert() == SmallButtonAnimConvert);
	ReleaseFramePalettes();
	Check("palettes: all cleared", ShellPalette == nullptr && ShellConvert == nullptr && Shell2Palette == nullptr
		&& Shell2Convert == nullptr && SmallButtonAnimPalette == nullptr && SmallButtonAnimConvert == nullptr);
	Check("palettes: the converts deleted", ConvertClass::Array.Count == listed);
}

void TestUnload()
{
	using namespace OwnerDraw;
	Install_Shapes();
	LayoutFrame(640, 480);
	FrameLoaded = false;
	Check("loaded getter: false", !IsFrameLoaded());
	UnloadFrame();
	Check("unload: not loaded, nothing released", SideTopShape == &Top && MainScreenRect != nullptr);
	FrameLoaded = true;
	Check("loaded getter: true", IsFrameLoaded());
	BytePalette const black;
	FakeSurface surface;
	int const listed = ConvertClass::Array.Count;
	Shell2Palette = new BytePalette;
	Shell2Convert = new ConvertClass(black, black, &surface, 1, true);
	Check("getter: SHELL2.PAL", GetShell2Convert() == Shell2Convert);
	SmallButtonAnimShape = Allocated_Shape();
	FrameShapeAllocated[0] = true;
	UnloadFrame();
	Check("unload: flag cleared", !FrameLoaded);
	Check("unload: shapes cleared", SmallButtonAnimShape == nullptr && SideTopShape == nullptr && !FrameShapeAllocated[0]);
	Check("unload: palettes released", Shell2Palette == nullptr && Shell2Convert == nullptr
		&& ConvertClass::Array.Count == listed);
	Check("unload: rectangles freed", MainScreenRect == nullptr && SideTopRect == nullptr && LowerScreenRect == nullptr
		&& SmallButtonAnimRect == nullptr && MapButtonRect == nullptr && WarningTemplateRect == nullptr
		&& ButtonBackgroundRect == nullptr && SideBottomRect == nullptr);
}

void TestViewBounds()
{
	RectangleStruct const savedWindow = DSurface::WindowBounds;
	bool const savedMode = GameOptionsClass::Instance.SidebarMode;
	bool const savedArmageddon = Unsorted::ArmageddonMode;
	DSurface::WindowBounds = RectangleStruct{5, 7, 1024, 768};
	GameOptionsClass::Instance.SidebarMode = false;
	Unsorted::ArmageddonMode = false;
	RectangleStruct rect{-1, -1, -1, -1};
	Check("view: answers its argument", TacticalClass::ViewBounds(&rect) == &rect);
	Check("view: sidebar on the left", Is(&rect, 168, 0, 856, 736));
	GameOptionsClass::Instance.SidebarMode = true;
	TacticalClass::ViewBounds(&rect);
	Check("view: sidebar on the right", Is(&rect, 0, 0, 856, 736));
	GameOptionsClass::Instance.SidebarMode = false;
	Unsorted::ArmageddonMode = true;
	TacticalClass::ViewBounds(&rect);
	Check("view: Armageddon mode starts at 0", Is(&rect, 0, 0, 856, 736));
	DSurface::WindowBounds = savedWindow;
	GameOptionsClass::Instance.SidebarMode = savedMode;
	Unsorted::ArmageddonMode = savedArmageddon;
}

} // namespace

int main()
{
	TestLayout();
	TestRelease();
	TestUnload();
	TestViewBounds();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
