#pragma once

#include "runtime/structures.h"

// Platform shim, not a conversion: the GDI and window calls the debug
// pages' window is made and painted with (game/debugpages.cpp, wave 20b).
// There is no GDI on the host: each call goes to the handler a test
// installs; without one it answers what Windows answers for a device or
// window that does not exist (0 or null) and writes nothing. MulDiv is
// arithmetic and is computed here.
// Wave 28b: on Windows (_WIN32), without a handler, each call is the real
// one with the executable's arguments; what is said below of no handler
// is the host's. MulDiv is Windows' own there.
namespace Platform {

// A LOGFONTA (0x3C bytes), what CreateFontIndirectA reads.
struct LogFont
{
	int Height = 0;                     // +0x00
	int Width = 0;                      // +0x04
	int Escapement = 0;                 // +0x08
	int Orientation = 0;                // +0x0C
	int Weight = 0;                     // +0x10
	unsigned char Italic = 0;           // +0x14
	unsigned char Underline = 0;        // +0x15
	unsigned char StrikeOut = 0;        // +0x16
	unsigned char CharSet = 0;          // +0x17
	unsigned char OutPrecision = 0;     // +0x18
	unsigned char ClipPrecision = 0;    // +0x19
	unsigned char Quality = 0;          // +0x1A
	unsigned char PitchAndFamily = 0;   // +0x1B
	char FaceName[32] = {};             // +0x1C
};
static_assert(sizeof(LogFont) == 0x3C, "LogFont is LOGFONTA's 0x3C bytes");

// A TEXTMETRICA (0x38 bytes), what GetTextMetricsA writes.
struct TextMetric
{
	int Height = 0;                     // +0x00
	int Ascent = 0;                     // +0x04
	int Descent = 0;                    // +0x08
	int InternalLeading = 0;            // +0x0C
	int ExternalLeading = 0;            // +0x10
	int AveCharWidth = 0;               // +0x14
	int MaxCharWidth = 0;               // +0x18
	int Weight = 0;                     // +0x1C
	int Overhang = 0;                   // +0x20
	int DigitizedAspectX = 0;           // +0x24
	int DigitizedAspectY = 0;           // +0x28
	unsigned char FirstChar = 0;        // +0x2C
	unsigned char LastChar = 0;         // +0x2D
	unsigned char DefaultChar = 0;      // +0x2E
	unsigned char BreakChar = 0;        // +0x2F
	unsigned char Italic = 0;           // +0x30
	unsigned char Underlined = 0;       // +0x31
	unsigned char StruckOut = 0;        // +0x32
	unsigned char PitchAndFamily = 0;   // +0x33
	unsigned char CharSet = 0;          // +0x34
};
static_assert(sizeof(TextMetric) == 0x38, "TextMetric is TEXTMETRICA's 0x38 bytes");

// A PAINTSTRUCT (0x40 bytes in the executable): what BeginPaint fills.
struct PaintStruct
{
	void * DC = nullptr;
	int Erase = 0;
	LTRBStruct Paint = {};
	int Restore = 0;
	int IncUpdate = 0;
	unsigned char Reserved[32] = {};
};

// GetDeviceCaps (0x7E1070): the device's capability `index` (0x5A is
// LOGPIXELSY, the dots per inch upwards).
int Get_Device_Caps(void * dc, int index);
extern int (*DeviceCapsHandler)(void * dc, int index);

// MulDiv (0x7E110C): number x numerator / denominator in 64 bits, rounded
// to the nearest, halves away from zero; -1 for a denominator of 0 or a
// result outside the 32-bit range.
int Mul_Div(int number, int numerator, int denominator);

// CreateFontIndirectA (0x7E1060): a font made from `font`; null on failure
// (and without a handler).
void * Create_Font_Indirect(LogFont const * font);
extern void * (*CreateFontIndirectHandler)(LogFont const * font);

// GetTextMetricsA (0x7E1064): the selected font's metrics into `metrics`;
// nonzero on success, without a handler 0 and nothing written.
int Get_Text_Metrics(void * dc, TextMetric * metrics);
extern int (*TextMetricsHandler)(void * dc, TextMetric * metrics);

// GetSysColor (0x7E140C): the system colour `index` (a COLORREF; 8
// COLOR_WINDOWTEXT, 15 COLOR_BTNFACE); 0 without a handler.
unsigned Get_Sys_Color(int index);
extern unsigned (*SysColorHandler)(int index);

// AdjustWindowRect (0x7E1408): `rect`, a client area, grown to the window
// rectangle for `style` (with a menu when `menu`); nonzero on success,
// without a handler 0 and the rectangle left.
int Adjust_Window_Rect(LTRBStruct * rect, unsigned style, int menu);
extern int (*AdjustWindowRectPlainHandler)(LTRBStruct * rect, unsigned style, int menu);

// BeginPaint (0x7E1500) and EndPaint (0x7E1504): the window's painting
// started (its device context, null without a handler) and ended (nonzero;
// 0 without a handler).
void * Begin_Paint(void * window, PaintStruct * paint);
extern void * (*BeginPaintHandler)(void * window, PaintStruct * paint);
int End_Paint(void * window, PaintStruct const * paint);
extern int (*EndPaintHandler)(void * window, PaintStruct const * paint);

} // namespace Platform
