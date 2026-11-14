#pragma once

#include "runtime/structures.h"

class BitFont;
class ConvertClass;
class SHPStruct;
class Surface;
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

// (?) Loads the frame once (nothing when FrameLoaded is set): the neutral
// mix archives (MixFileClass::LoadNeutral), the ten shapes through
// FileSystem::LoadWholeFileEx (each with its allocated flag), the three
// palettes through ConvertClass::CreateFromFile, then the layout for the
// render size (RenderWidth x RenderHeight). Named by behavior
// (TActionClass::PlayMovie calls it before a movie).
void LoadFrame();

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

// ---- The owner-drawn dialogs' painting (wave 13a, surface pass;
// src/ui/ownerdrawpaint.cpp). Colours named COLORREF are Win32's
// 0x00BBGGRR; the bodies turn them into pixels with the Drawing shifts
// (0xFFFFFFFF stays as it is: "none").

// The masks of the three channels in a 16-bit pixel (YRpp's names,
// ColorShift*), set by InitUIColorShifts from the Drawing shifts.
extern unsigned short ColorShiftRed;   // 0xAC48B8
extern unsigned short ColorShiftGreen; // 0xAC48BA
extern unsigned short ColorShiftBlue;  // 0xAC48BC

// The weights of the last blended pixel (out of 255): the colour's and
// the old pixel's. The blending bodies store them for every pixel.
// MERGE: also written by 0x4C3E30 and 0x6214B0 (not converted).
extern int BlendAlpha;   // 0xB78834
extern int BlendInverse; // 0xB78838

// COLORREFs of the dialog style (YRpp's names; zero until the style is
// set up, which is not converted).
extern unsigned DefaultBorderColor; // 0xAC4624
extern unsigned BevelLightColor;    // 0xAC1B98
extern unsigned BevelShadowColor;   // 0xAC1B94

// The tooltip's saved background (YRpp OwnerDrawTooltipBlitState, 0x120
// bytes; all zero from its initializer 0x6107A0).
struct TooltipBlitStateStruct
{
	RectangleStruct Rect;        // +0x00  where the tooltip is on the screen
	Surface * BackingSurface;    // +0x10  what was under it
	WideChar Text[0x80];         // +0x14
	int Active;                  // +0x114
	int BackgroundRestored;      // +0x118
	void * OwnerHwnd;            // +0x11C  HWND
};
extern TooltipBlitStateStruct TooltipBlitState; // 0xAC1CB8

// Converts that the art loader sets (not converted): YRpp's getters
// answer them.
extern ConvertClass * CloseButtonConvert; // 0xB0FB78
extern ConvertClass * SideButtonConvert;  // 0xB0FBE8
ConvertClass * GetCloseButtonConvert();
ConvertClass * GetSideButtonConvert();

// What the IME's last composition answered (not converted), and its
// getter (YRpp's name).
extern int IMEResult; // 0xB73570
int GetIMEResult();

// (?) Halves the pixels (each channel shifted down by one) of two bands
// of `rect` on `surface` (a __fastcall: `rect` in ECX, `surface` in EDX):
// the `left` columns from its left edge over its whole height, then the
// `top` rows from its top edge to the right of those columns. Nothing when
// the surface cannot be locked. Named by behavior.
void DimBands(RectangleStruct const * rect, Surface * surface, int left, int top);

// (?) Blends `color` (a pixel) into every pixel of `rect` on `surface` at
// `alpha` (its low byte) out of 255 (a __fastcall like DimBands). Named
// by behavior.
void BlendRect(RectangleStruct const * rect, Surface * surface, unsigned short color, int alpha);

// `color` (a pixel) over the first `widthScale` / 65536 of each row of
// `rect` on `surface` (at least one pixel; nothing for a negative share),
// a __fastcall like DimBands: the middle half of the rows plainly, the
// quarters above and below blended in from the left, pixel n (from 0) at
// 255 (n + 1) / Width (its low byte) out of 255. Deliberate guard: the
// executable divides by the rectangle's width for a blended pixel and
// faults on 0; here the drawing stops there.
void BlendGradientRect(RectangleStruct * rect, Surface * surface, unsigned short color, int widthScale);

// Copies the tooltip's saved background back onto DSurface::Primary when
// a tooltip is up, has a background and it was not restored yet; answers
// whether it did.
bool RestoreTooltipBackground();

// `text` in `font` (BitFont::Instance for null) within `rect` on `surface`
// (DSurface::Alternate for null), in `color` (a COLORREF), a __fastcall
// with `color` in ECX and `font` in EDX: placed by `horizontalAlign` (1
// centred, 2 centred on rect's left edge, 3 ending left of it, 4 ending at
// its right edge; else from its left) and `verticalAlign` (1 centred, 2
// centred on its top edge, 3 ending above it; else from its top), the
// font's bounds set to the rectangle's edges (right and bottom one past)
// and BitText::Print given `length` and `animPos`. Answers the width
// printed; 0 at once when the game window has not the focus.
int PrintTextFixedLength(unsigned color, BitFont * font, RectangleStruct * rect, WideChar const * text, int length,
	int horizontalAlign, int verticalAlign, Surface * surface, int animPos);

// A border `thickness` pixels wide around `rect` on `surface` (a
// __fastcall: `surface` in ECX, `rect` in EDX), drawn as `thickness`
// rectangles of four lines (slot 12) from the outside in. `color` is a
// pixel; -1 takes DefaultBorderColor (unless that is -1 too). A border two
// wide is bevelled instead: the outer ring light on its top and left and
// shadowed on its bottom and right, the inner ring the other way round,
// each ring's two remaining corners (slot 9) in the light and shadow
// colours' average.
void DrawBeveledBorder(Surface * surface, RectangleStruct * rect, int thickness, int color);

// (?) A line from `start` to `end` on `surface` (a __fastcall: `surface`
// in ECX, `start` in EDX), not clipped: drawn from its left end (`start`
// when both are in one column), the surface locked there (slot 23; false
// when it cannot be). On a surface of one byte a pixel the colour's low
// byte is written; on any other `color` (its low word, a pixel) is blended
// into each pixel at `alpha` (its low byte) out of 255, BlendAlpha and
// BlendInverse set for each. A level or upright line covers both ends; any
// other is stepped Bresenham-style along its longer axis and stops one
// pixel short of the right end (a run as long as that axis). True once
// drawn (the surface unlocked, slot 24). Named by behavior.
bool DrawBlendedLine(Surface * surface, Point2D const * start, Point2D const * end, unsigned color, int alpha);

// (?) A bevel `thickness` pixels wide just inside `rect` on `surface` (a
// __fastcall: `surface` in ECX, `rect` in EDX), ring by ring from the
// outside in, each ring four DrawBlendedLine lines: the top (to two short
// of the right edge), the bottom (to the right edge), the left (from one
// below the top) and the right (from the top to two above the bottom), in
// that order. Raised: the top and left white (0xFFFF), the bottom and
// right black; otherwise the other way round. Each side has its own
// alpha. Named by behavior.
void DrawBlendedBevel(Surface * surface, RectangleStruct const * rect, bool raised, int thickness, int leftAlpha,
	int topAlpha, int rightAlpha, int bottomAlpha);

} // namespace OwnerDraw

// Sets OwnerDraw's channel masks from the Drawing shifts: each mask is
// 0xFF shifted right by the channel's right shift and left by its left
// shift, in 16 bits.
void InitUIColorShifts();

class WideWstring;

// What the owner-drawn dialogs keep for each window (YRpp
// OwnerDrawDialogElement, 0x200 bytes; the value of the table at 0xAC1B00
// keyed by HWND). Only the fields the constructor and the destructor
// touch are named; the byte arrays stand for the rest of the layout
// (their names give the offset).
struct OwnerDrawDialogElement
{
	// A node of the type-specific list at +0x34 (its next pointer first;
	// the rest is the control type's).
	struct ListNode
	{
		ListNode * Next; // +0x00
	};

	// All zero, then a control type of 0xB, the bit font
	// (BitFont::Instance), an empty wide string for the edit text (null
	// when it cannot be had) and no sound (-1).
	OwnerDrawDialogElement();

	// Frees the text buffer, every node of the list and the edit text.
	// Quirk: NewEditText is not cleared after it is deleted.
	~OwnerDrawDialogElement();

	OwnerDrawDialogElement(OwnerDrawDialogElement const &) = delete;
	OwnerDrawDialogElement & operator=(OwnerDrawDialogElement const &) = delete;

	// YRpp TooltipVariant (+0xC0): which of its tooltips a control with
	// several gives. Kept in the bytes of Unknown_094 (it lies inside
	// them), read and written as the int there.
	int TooltipVariant() const;
	void SetTooltipVariant(int variant);

	unsigned char Unknown_000[0x28] = {};     // +0x00
	WideChar * TextBuffer = nullptr;          // +0x28  operator new
	int HasText = 0;                          // +0x2C
	int NewEditAsciiOnly = 0;                 // +0x30
	ListNode * List = nullptr;                // +0x34  (?) YRpp: TypeSpecific_034
	int HasFocus = 0;                         // +0x38
	WideWstring * NewEditText = nullptr;      // +0x3C
	int NewEditCaretIndex = 0;                // +0x40
	unsigned char Unknown_044[0x18] = {};     // +0x44
	int StaticLoopMovie = 0;                  // +0x5C
	void * StaticMovieAuxHandle = nullptr;    // +0x60
	BitFont * Font = nullptr;                 // +0x64
	int ControlType = 0;                      // +0x68
	int DialogID = 0;                         // +0x6C
	unsigned char Unknown_070[0x20] = {};     // +0x70
	int StaticSoundIndex = 0;                 // +0x90
	unsigned char Unknown_094[0x16C] = {};    // +0x94  (TooltipVariant at +0xC0)
};

#include "runtime/dictionary.h"

namespace OwnerDraw {

// YRpp OwnerDraw::Dialogs: what the owner-drawn dialogs keep for each
// window, keyed by its HWND. Its start-up constructor (0x600A50: 32
// buckets and the hash function 0x600660) is not converted: empty here
// until it is (tests fill it).
extern Dictionary<void *, OwnerDrawDialogElement> Dialogs; // 0xAC1B00

// The string table label of the tooltip of control `control` (its id from
// GetDlgCtrlID) on dialog `dialog` (its DialogID from Dialogs, 0 when the
// dialog is not there): null for a control without an id (0 or -1) and
// for a pair the game has no tooltip for. A __fastcall (`dialog` in ECX,
// `control` in EDX). Five pairs depend on more: the exit confirmation's
// (dialog 0xB6) two buttons on the control's own TooltipVariant (0x6C9:
// 3 leave-ex, 2 leave, otherwise STT:Empty; 0x712: 4 observe, 5 restart,
// otherwise STT:Empty; a control not in Dialogs STT:Empty), two lobby
// buttons (0xBB's 0x6CD, 0x113's 0x62D) on Game::ObserverMode (observe or
// join) and 0x117's 0x5C0 on an internet game (SessionClass GameMode 4)
// whose unknown_0C is 3 (WOL:WDTMatchBack, otherwise STT:WOLMatchCancel).
char const * GetTooltipStringLabel(void * dialog, void * control);

} // namespace OwnerDraw

namespace Game {

// Stand-in, MERGE: YRpp Game::ObserverMode (a bool there; the code reads
// the dword), set while the player only watches. Declared here until the
// game globals declare it; zero until the lobby code sets it.
extern int ObserverMode; // 0xAC10C8

} // namespace Game
