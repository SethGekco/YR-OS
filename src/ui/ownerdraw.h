#pragma once

#include "runtime/structures.h"

#include <cstdint>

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

// ---- Drawing the frame (wave 14b, upper). Each is a __fastcall (the
// surface in ECX, the bounds in EDX); `bounds` is the part of the surface
// the frame is drawn on. The shapes are drawn with flag 0x400 and
// brightness 1000 within `bounds` cut at the frame's right and bottom
// ends: a width above 800 becomes (width - 800) / 2 + 800, a height above
// 600 (height - 600) / 2 + 600, each half divided toward zero.

// (?) Loads the ten frame shapes as LoadFrame does (FileSystem::
// LoadWholeFileEx with each allocated flag). Named by behavior.
void LoadFrameShapes();

// (?) On a screen 1024 or more wide (RenderWidth; the height is not
// asked) fills the margins around the frame with colour 0, each within
// `bounds` (slot 4): the three strips above it, the right strip from the
// top and from the bottom (both 600 high), the two strips below it and the
// left strip from the top (600 high). The frame's edges are the main
// screen's corner, the side top's right end and the lower screen's bottom
// end; the right margins are as wide as the left one. Named by behavior.
void FillFrameMargins(Surface * surface, RectangleStruct const * bounds);

// (?) Loads the frame first when it is not loaded (the neutral archives,
// LoadFrameShapes, the three palettes, the layout, FrameLoaded) and
// fills its margins, then draws the side top (SHELL.PAL), one button
// background (SHELL2.PAL) per ButtonBackgroundCount down from the button
// background rectangle, unless `withoutButtons` frame 10 of the button
// animation shape (SDBTNANM.PAL) as many times down from its rectangle,
// the side bottom and the lower screen (the small shape at RenderWidth
// 640; SHELL.PAL). Named by behavior.
void DrawFrame(Surface * surface, RectangleStruct const * bounds, bool withoutButtons);

// (?) Draws `small` (at RenderWidth 640) or `large` with `convert` at
// the main screen rectangle's corner. Named by behavior.
void DrawMainScreen(Surface * surface, RectangleStruct const * bounds, ConvertClass * convert, SHPStruct * small,
	SHPStruct * large);

// (?) DrawFrame, then DrawMainScreen with SHELL.PAL and the two main
// screen shapes. Named by behavior.
void DrawFrameAndScreen(Surface * surface, RectangleStruct const * bounds, bool withoutButtons);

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

// (?) The drawer the art loader (0x72F350, not converted) makes from
// YRII.PAL, and its getter (0x72F4D0): the observer's strip draws the Yuri
// country's flag through it. Named by behavior.
extern ConvertClass * YuriFlagConvert; // 0xB0FC08
ConvertClass * GetYuriFlagConvert();

// What the IME's last composition answered (not converted), and its
// getter (YRpp's name).
extern int IMEResult; // 0xB73570
int GetIMEResult();

// ---- The input method's composition (wave 14a, dialog pass;
// src/ui/ownerdrawime.cpp). YRpp's names.
extern WideChar IMECompositionString[0x101]; // 0xB73318
extern int IMECompositionStringLength;       // 0xB73564
extern int IMECompositionCursorPos;          // 0xB73568
extern int IMEComposing;                     // 0xB7356C
// (?) The text of the last finished composition (ServiceIMEMessage
// 0x778030 fills it); CancelIMEComposition empties it. The size is not
// known: 0x116 characters lie between it and IMECompositionString.
extern WideChar IMEResultString[0x116];      // 0xB730EC

// The composition is dropped: the string, its length, the cursor, the
// composing flag and IMEResultString emptied, and the input method told to
// cancel (ImmNotifyIME NI_COMPOSITIONSTR, CPS_CANCEL) when there is a
// context (Unsorted::hIMC).
void CancelIMEComposition();

// The composition string is read again: emptied, then with a context and
// a composition (ImmGetCompositionStringA GCS_COMPSTR, at most 0x200
// bytes) widened into IMECompositionString (at most 0x100 units, then the
// length counted with wcslen) and the cursor (GCS_CURSORPOS, its low word)
// turned from bytes into characters (_mbsnbcnt; single-byte here) and kept
// between 0 and the length.
void UpdateIMECompositionString();

// The character code `code` of a WM_CHAR / WM_IME_CHAR (a lead byte in its
// second byte when there is one) widened through the ANSI code page: the
// unit, or 0 when it does not give exactly one. `unused` (lParam) is not
// read. A __fastcall.
WideChar ConvertIMECharToWide(unsigned code, long unused);

// Whether the online lobby's web browser is up: WebBrowser::Instance with
// its browser object and IsShown set.
bool IsWebBrowserVisible();

// (?) The list CollectChildHwndProc appends to: a count, a capacity and
// the windows in storage from operator new. Named by behavior.
struct ChildWindowList
{
	int Count;      // +0x00
	int Capacity;   // +0x04
	void ** Items;  // +0x08
};

// An EnumChildWindows callback (stdcall): appends `window` to the
// ChildWindowList `list` points to (LPARAM), growing it to twice its
// count (at least 10) when full; TRUE (1) always, also for no list.
int CollectChildHwndProc(void * window, ChildWindowList * list);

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

// COLORREFs of the dialog style (YRpp's names; zero until the style is
// set up, which is not converted): the text, and the tooltip's background
// (-1: the fill is given the pixel 0xFFFFFFFF as it is).
extern unsigned PrimaryTextColor;       // 0xAC18A4
extern unsigned TooltipBackgroundColor; // 0xAC48B0

// Draws the tooltip when one is up (TooltipBlitState.Active; false
// otherwise). With `captureBackground` (CL) the old saved background is
// deleted and what DSurface::Primary has under the tooltip's rectangle is
// copied into a new two-byte BSurface of its size. Then: not restored yet
// (BackgroundRestored 0), the rectangle filled with TooltipBackgroundColor
// (the primary locked at 0, 0 around it), its left 8 columns and top 4
// rows dimmed (DimBands), the text printed centred both ways in
// PrimaryTextColor and the default font, and a border of one pixel in the
// default colour just inside the rectangle. True. A __fastcall.
bool DrawTooltip(bool captureBackground);

// `text` in `font` on `surface` in the box `rect` (left, top, right,
// bottom), a __fastcall (`surface` in ECX, `text` in EDX): with style bit
// 4 its top is moved down to centre the text's height (GetTextDimension
// wrapped at the box's width; the half rounded toward zero); the font's
// field_41 set, its bounds the box, its colour `color` (a COLORREF made a
// pixel), then BitText::DrawText from the box's left and that top with the
// box's size, `style` (its low byte) for the flags, `backgroundMode` and
// `colorAdjust` for the last two. `verticalAlign` and `unused8` are not
// read. Answers 0.
int DrawWideText(Surface * surface, WideChar const * text, LTRBStruct * rect, BitFont * font, unsigned color,
	int style, int verticalAlign, int unused8, int backgroundMode, int colorAdjust);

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

// YRpp OwnerDrawLayoutSize: the screen size a dialog's controls were laid
// out for (Game::ChangeVideoMode hands the old one to
// UpdateControlPosition).
struct OwnerDrawLayoutSize
{
	int Width = 0;  // +0x00
	int Height = 0; // +0x04
};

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

	// YRpp's names for more of the bytes of Unknown_094, read and written
	// as TooltipVariant is (wave 14a): LayoutBand (+0xB0, an int: which
	// band of the screen the dialog is laid out in, 1 or 2) and five flags
	// (one byte each): HasOpenAnimation (+0xBD), HasTopPanelAnimation
	// (+0xD5), HasButtonAnimation (+0xD6), HasMainScreenAnimation (+0xD7)
	// and FlagD8 (+0xD8).
	int LayoutBand() const;
	void SetLayoutBand(int band);
	bool HasOpenAnimation() const { return Unknown_094[0xBD - 0x94] != 0; }
	void SetHasOpenAnimation(bool value) { Unknown_094[0xBD - 0x94] = value ? 1 : 0; }
	bool HasTopPanelAnimation() const { return Unknown_094[0xD5 - 0x94] != 0; }
	void SetHasTopPanelAnimation(bool value) { Unknown_094[0xD5 - 0x94] = value ? 1 : 0; }
	bool HasButtonAnimation() const { return Unknown_094[0xD6 - 0x94] != 0; }
	void SetHasButtonAnimation(bool value) { Unknown_094[0xD6 - 0x94] = value ? 1 : 0; }
	bool HasMainScreenAnimation() const { return Unknown_094[0xD7 - 0x94] != 0; }
	void SetHasMainScreenAnimation(bool value) { Unknown_094[0xD7 - 0x94] = value ? 1 : 0; }
	bool FlagD8() const { return Unknown_094[0xD8 - 0x94] != 0; }
	void SetFlagD8(bool value) { Unknown_094[0xD8 - 0x94] = value ? 1 : 0; }

	unsigned char Unknown_000[0x10] = {};     // +0x00
	// YRpp's name: the picture the painting code keeps of a dialog (a
	// 16-bit BSurface of its client area, made by 0x6214B0 and 0x621E90,
	// each counted in OwnerDraw::CacheSurfaceCount).
	Surface * CacheSurface = nullptr;         // +0x10
	// YRpp's name: the picture a static control in PCX mode shows
	// (SetStaticPCX stores it).
	Surface * ControlImage = nullptr;         // +0x14
	unsigned char Unknown_018[0x10] = {};     // +0x18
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
	// YRpp's name: how a static control draws itself (YRpp
	// WWUIStaticDrawMode: 0 text, 1 typewriter text, 2 PCX picture, 3
	// shape, 4 animated shape).
	int StaticDrawMode = 0;                   // +0x70
	unsigned char Unknown_074[0x1C] = {};     // +0x74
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

// (?) How many dialog pictures (OwnerDrawDialogElement::CacheSurface) the
// painting code has made and not freed. Named by behavior.
extern int CacheSurfaceCount; // 0xAC48B4

// YRpp OwnerDraw::UpdateControlPosition (a __fastcall, the window in ECX,
// `baseSize` in EDX): `window` moved to (0, 0) and sized to
// Drawing::RenderWidth x RenderHeight (MoveWindow, no repaint), noted in
// PositionedDialog, and each of its child windows laid out again from
// `baseSize`, the screen size it was laid out for (EnumChildWindows with
// UpdateControlPositionProc and `baseSize` as the parameter).
// Game::ChangeVideoMode calls it for every dialog on the dialog stack.
void UpdateControlPosition(void * window, OwnerDrawLayoutSize * baseSize);

// (?) UpdateControlPosition's EnumChildWindows callback (0x60C0C0,
// __stdcall): a child `control` of PositionedDialog laid out again for the
// new screen size from the OwnerDrawLayoutSize `baseSize` points at; 1 (go
// on). Not converted yet: a seam. Named by behavior.
int UpdateControlPositionProc(void * control, std::intptr_t baseSize);

// (?) The dialog UpdateControlPosition is laying out, which its callback
// compares each child's parent with. Named by behavior.
extern void * PositionedDialog; // 0xAC48A8

// (?) Frees the picture `dialog` keeps (its CacheSurface, deleted through
// its deleting destructor, slot 0) and counts it off CacheSurfaceCount;
// nothing for a dialog not in Dialogs or without one. The dictionary
// lookup is inline. A __fastcall. Named by behavior.
void FreeCacheSurface(void * dialog);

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

// (?) Makes the static control `window` show `picture` (a PCX surface):
// when the window is in Dialogs, its StaticDrawMode becomes 2 (PCX) and
// its ControlImage `picture`, and the whole window is invalidated
// (InvalidateRect with erase); nothing otherwise. A __fastcall (`window`
// in ECX, `picture` in EDX). Named by behavior.
void SetStaticPCX(void * window, Surface * picture);

// ---- The dialogs' layout flags (wave 14a, dialog pass;
// src/ui/ownerdrawlayout.cpp). Each is a __fastcall with the dialog's
// window in ECX and looks its entry up in Dialogs; nothing (false) for a
// window that is not there.

// The dialogs laid out in band 1: their LayoutBand becomes 1 and
// HasOpenAnimation is set (true); false for any other DialogID, which
// keeps its fields.
bool TrySetDialogLayoutBand1(void * window);
// The dialogs laid out in band 2: their LayoutBand becomes 2 (true);
// false for any other DialogID.
bool TrySetDialogLayoutBand2(void * window);
// HasButtonAnimation, HasTopPanelAnimation, HasMainScreenAnimation and
// FlagD8 become whether the dialog's DialogID is one of those that have
// it; the answer is the new value.
bool UpdateButtonAnimationFlag(void * window);
bool UpdateTopPanelAnimationFlag(void * window);
bool UpdateMainScreenAnimationFlag(void * window);
bool UpdateFlagD8FromDialogID(void * window);
// Stores `dialogID` (EDX) as the window's DialogID.
void SetDialogID(void * window, int dialogID);

// ---- The owner-drawn buttons the layout code picks out (wave 14b,
// upper; src/ui/ownerdrawlayout.cpp). Each of the three is a __fastcall
// with the dialog's window in ECX and the button in EDX: whether the
// button's control id (GetDlgCtrlID) is one of those listed for the
// dialog's DialogID (0 for a dialog not in Dialogs, which lists none).
// ClassifyLayoutBand puts the buttons of A and B in group 1 (2 in game)
// and those of C in group 3.

// (?) Group A: control 0x694 on 49 dialogs, 0x71C on 30, 0x468 on the
// nine with a top panel animation, and a list of its own for 39 dialogs.
// Named by behavior.
bool IsLayoutButtonA(void * dialog, void * control);
// (?) Group B: one control per dialog (0x686 on 26 of them). Named by
// behavior.
bool IsLayoutButtonB(void * dialog, void * control);
// (?) Group C: one to eight controls on each of 22 dialogs (most of
// those laid out in band 2). Named by behavior.
bool IsLayoutButtonC(void * dialog, void * control);

// (?) Whether `dialogID` (ECX) is one of 58 dialogs the frame code
// treats alike (0x6015E0 and three more callers, not converted). Named by
// behavior.
bool IsListedDialogID(int dialogID);

// (?) EnumChildWindows callbacks (__stdcall): a child `control` of
// its parent window counts (LayoutButtonCountA, LayoutButtonCountB one
// more) when its style's low bits are BS_OWNERDRAW (0xB, GetWindowLongA
// GWL_STYLE), it is in Dialogs as a control of type 0, IsLayoutButtonA
// (IsLayoutButtonB) answers true for it on its parent (GetParent) and it
// is visible (IsWindowVisible). Always 1 (go on). Named by behavior.
int CountLayoutButtonA(void * control, std::intptr_t param);
int CountLayoutButtonB(void * control, std::intptr_t param);

// (?) EnumChildWindows callback (__stdcall): the layout band of a child
// `control` that is in Dialogs. An owner-drawn button (style BS_OWNERDRAW)
// of control type 0 that IsLayoutButtonA or IsLayoutButtonB picks out on
// its parent (GetParent) gets band 1, or 2 while the in-game frame is up
// (SessionClass::IsInGameFrameActive); otherwise one IsLayoutButtonC
// picks out (any style or type) gets band 3; the rest keep theirs. Always
// 1 (go on). Named by behavior.
int ClassifyLayoutBand(void * control, std::intptr_t param);
extern int LayoutButtonCountA; // 0xAC1CAC
extern int LayoutButtonCountB; // 0xAC4894

// (?) The text-reveal settings of an owner-drawn static `control` on
// `dialog` (__fastcall, the dialog in ECX): what
// ResetControlDrawModeAndTimerProc (0x60A5B0) stores in the element's
// TextRevealDelay (+0x84), TextRevealStep (+0x88) and ColorAdjust (+0x8C)
// (YRpp's names for those fields). Each looks at the dialog's DialogID (0
// when it is not in Dialogs) and the control's id (GetDlgCtrlID) only:
// the delay is 15, 30 or 60, the step 1 or 3, the colour adjustment 8,
// 0x10, 0x20 or 0x40. Named by behavior.
int GetTextRevealDelay(void * dialog, void * control);
int GetTextRevealStep(void * dialog, void * control);
int GetColorAdjust(void * dialog, void * control);

} // namespace OwnerDraw

namespace Unsorted {

// Stand-in, MERGE: YRpp Unsorted::hIMC, the game window's input method
// context (HIMC); null until the IME code (not converted) sets it.
// Declared here until the game globals declare it.
extern void * hIMC; // 0xB7355C

} // namespace Unsorted

namespace Game {

// Stand-in, MERGE: YRpp Game::ObserverMode (a bool there; the code reads
// the dword), set while the player only watches. Declared here until the
// game globals declare it; zero until the lobby code sets it.
extern int ObserverMode; // 0xAC10C8

} // namespace Game
