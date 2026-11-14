#pragma once

// The display mode switch and its checks of the DirectDraw surfaces (wave
// 15b, lower range): free functions at 0x4A3E40 to 0x4A4AC0 of the
// executable, named by behavior after their log lines.

namespace Drawing {

// YRpp Drawing::RenderBitsPerPixel: the display mode's colour depth,
// stored by Set_Video_Mode. Zero until a mode is set.
extern int RenderBitsPerPixel; // 0x8A00AC

// (?) Whether a blit that overlaps itself moves the pixels as one block
// (the check in Check_Video_Capabilities, "Checking overlapped blit
// capability"). Nothing converted reads it. Named by behavior.
extern bool OverlappedBlitsWork; // 0x8205D5

// (?) A __fastcall handler (the error in ECX) the DirectDraw calls report
// a failure to instead of the message box. Nothing in the executable
// stores one: null. Named by behavior.
extern void (*DirectDrawErrorHandler)(int error); // 0x8A00B0

} // namespace Drawing

// (?) A failed DirectDraw call `error` reported: to
// Drawing::DirectDrawErrorHandler when there is one, else in a message box
// over the game window ("DDRAW.DLL Error code = %08X", caption "Direct X",
// MB_ICONEXCLAMATION). In line in each DirectDraw call of the executable;
// named by behavior.
void Report_DirectDraw_Error(int error);

// (?) Set_Video_Mode: a __fastcall with the window in ECX (never read: the
// game window, Game::hWnd, is used) and the width in EDX. When there is
// no DirectDraw object one is made (DirectDrawCreate) and given its
// cooperative level for the game window: normal when windowed (8), else
// exclusive and full screen (0x11); either failure is reported
// (Report_DirectDraw_Error) and the code goes on. The display mode is set
// to width x height x `bits` (SetDisplayMode): false when that fails.
// Then Drawing::RenderWidth, RenderHeight and RenderBitsPerPixel are
// stored; an 8-bit mode makes the DirectDraw palette over
// Platform::PaletteEntries (CreatePalette, 8-bit with 256 entries: a
// failure is reported and answers false). Last the surfaces are checked
// (Check_Video_Capabilities): true. The log lines are dropped. Deliberate
// change: when no DirectDraw object could be made the original calls
// through the null object and faults; here the answer is false.
bool Set_Video_Mode(void * window, int width, int height, int bits);

// (?) Checks what the DirectDraw surfaces can do on a 64 x 64 off-screen
// DSurface: whether DirectDraw fills work (DSurface::AllowSoftwareBlitFills
// set, the surface filled with 0, then with 1, pixel (5, 5) read after
// each: cleared unless it reads 0, then 1), and whether a blit onto
// itself one row down keeps its pixels (Drawing::OverlappedBlitsWork:
// pixel (0, 0) set to 0xFF on a surface of 0, rows 0 to 62 copied to rows
// 1 to 63 (DSurface::CopyFromPart), cleared unless pixel (0, 5) still
// reads 0). XSurface's Fill, GetPixel and SetPixel are called directly.
// Each result goes to Report_Video_Check ("OK" or "Failed!").
void Check_Video_Capabilities();

// (?) The report of a check's result: an empty function in the executable
// (its log is compiled out). Named by behavior.
void Report_Video_Check(char const * format, ...);
