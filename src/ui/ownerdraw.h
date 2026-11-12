#pragma once

#include "runtime/structures.h"

class ConvertClass;
class SHPStruct;
struct BytePalette;

// The art of the owner-drawn shell dialogs (YRpp OwnerDraw.h). Only the
// frame the in-game dialogs are drawn in is declared so far: ten shapes,
// three palettes and the eight rectangles laid out from the shapes' sizes.
// YRpp names one of the shapes (SmallButtonAnimShape) and the getter of
// one palette (GetSmallButtonAnimConvert); the other names are chosen by
// the file each one holds and carry (?) at their functions.
namespace OwnerDraw {

// The frame's shapes, each with whether the loader allocated it (the
// flag FileSystem::LoadWholeFileEx sets; a shape read from a mix archive
// is not freed).
extern SHPStruct * SmallButtonAnimShape;  // 0xB0FAC4  SDBTNANM.SHP
extern SHPStruct * MapButtonShape;        // 0xB0F9DC  SDMPBTN.SHP
extern SHPStruct * WarningTemplateShape;  // 0xB0FAC0  SDWRNTMP.SHP
extern SHPStruct * MainScreenSmallShape;  // 0xB0FB50  MNSCRNS.SHP (640 wide)
extern SHPStruct * MainScreenLargeShape;  // 0xB0FA04  MNSCRNL.SHP
extern SHPStruct * SideTopShape;          // 0xB0FAF8  SDTP.SHP
extern SHPStruct * ButtonBackgroundShape; // 0xB0FA74  SDBTNBKGD.SHP
extern SHPStruct * SideBottomShape;       // 0xB0FA38  SDBTM.SHP
extern SHPStruct * LowerScreenSmallShape; // 0xB0FAE8  LWSCRNS.SHP
extern SHPStruct * LowerScreenLargeShape; // 0xB0FA54  LWSCRNL.SHP
extern bool FrameShapeAllocated[10];      // 0xB0FC95  in the order above

// The frame's palettes as ConvertClass::CreateFromFile makes them.
extern BytePalette * ShellPalette;           // 0xB0FBC8  SHELL.PAL
extern ConvertClass * ShellConvert;          // 0xB0FBCC
extern BytePalette * Shell2Palette;          // 0xB0FBD0  SHELL2.PAL
extern ConvertClass * Shell2Convert;         // 0xB0FBD4
extern BytePalette * SmallButtonAnimPalette; // 0xB0FBD8  SDBTNANM.PAL
extern ConvertClass * SmallButtonAnimConvert; // 0xB0FBDC

// Whether the frame is loaded.
extern bool FrameLoaded; // 0xB0FBE0

// The frame's rectangles (X, Y, Width, Height), each allocated by the
// layout: the small-button animation, the map button, the warning
// template, the main screen, the side top, the button background, the
// side bottom and the lower screen.
extern RectangleStruct * SmallButtonAnimRect;  // 0xB0FC10
extern RectangleStruct * MapButtonRect;        // 0xB0FC14
extern RectangleStruct * WarningTemplateRect;  // 0xB0FC18
extern RectangleStruct * MainScreenRect;       // 0xB0FC1C
extern RectangleStruct * SideTopRect;          // 0xB0FC20
extern RectangleStruct * ButtonBackgroundRect; // 0xB0FC24
extern RectangleStruct * SideBottomRect;       // 0xB0FC28
extern RectangleStruct * LowerScreenRect;      // 0xB0FC2C

// How many button backgrounds fit between the side top and the bottom of
// the screen.
extern int ButtonBackgroundCount; // 0xB0FA20

// (?) Lays the frame out for a screen of `width` by `height` (a
// __fastcall: width in ECX, height in EDX): a screen wider than 1023 or
// taller than 767 centres an 800 by 600 frame; the main and lower screen
// shapes are the small ones at exactly 640 by 480. Allocates the eight
// rectangles (the old ones are not freed). Named by behavior.
void LayoutFrame(int width, int height);

// (?) Frees the eight rectangles, then lays the frame out again for
// `width` by `height` (a __fastcall). Named by behavior.
void RelayoutFrame(int width, int height);

// (?) Frees the shapes the loader allocated and clears all ten. Named by
// behavior.
void ReleaseFrameShapes();

// (?) Frees the three palettes and deletes their ConvertClasses. Named by
// behavior.
void ReleaseFramePalettes();

// (?) Unloads a loaded frame: its shapes, its palettes, its rectangles,
// then the neutral mix archives (MixFileClass::ReleaseNeutral). Named by
// behavior (TActionClass::PlayMovie calls it after a movie).
void UnloadFrame();

// (?) Small accessors, named by behavior: whether the frame is loaded,
// the SHELL.PAL and SHELL2.PAL converts; GetSmallButtonAnimConvert is
// YRpp's.
bool IsFrameLoaded();
ConvertClass * GetShellConvert();
ConvertClass * GetShell2Convert();
ConvertClass * GetSmallButtonAnimConvert();

} // namespace OwnerDraw
