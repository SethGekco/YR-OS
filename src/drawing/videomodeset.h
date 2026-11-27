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

// (?) A DirectDraw call's answer `result` reported (a __fastcall:
// `result` in ECX, `reportSuccess` in EDX): a failure as
// Report_DirectDraw_Error reports it (the handler, else the message box);
// DD_OK with `reportSuccess` set in a message box over the game window
// ("Direct Draw operation processed without error", caption "Note",
// MB_OK); else nothing. Named by behavior.
void Report_DirectDraw_Result(int result, bool reportSuccess);

// (?) What the display hardware can do, as bits: 0 without a DirectDraw
// object; else the driver's capabilities are asked (GetCaps with a DDCAPS
// of 0x13C bytes, no emulation capabilities): a failure is reported
// (Report_DirectDraw_Error) and answers 0; otherwise bits of dwCaps give
// 0x40 (DDCAPS_BLT) 1, 0x80 (DDCAPS_BLTQUEUE) 2, 0x10000 4, 0x8000000 8,
// 0x4000000 (DDCAPS_BLTCOLORFILL) 0x10, 0x2000000 0x20 and 0x200
// (DDCAPS_BLTSTRETCH) 0x40. DSurface::Create_Primary reads 0x10 and 0x40.
// Named by behavior.
int Video_Hardware_Caps();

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

// YRpp's DirectDrawWrap (there the DirectDraw object's own class): here
// only its static functions; the object is Platform::DirectDraw.
class DirectDrawWrap
{
public:
	// The display mode given back and the DirectDraw object let go, when
	// there is one: RestoreDisplayMode (a failure reported as
	// Report_DirectDraw_Error reports it), Drawing::RenderWidth,
	// RenderHeight and RenderBitsPerPixel zeroed, Release (a nonzero
	// answer reported the same way: quirk kept, the references still held
	// are reported as an error code), and Platform::DirectDraw set to null
	// either way. Nothing without an object.
	static void Restore();

	// YRpp's name: the screen's surfaces deleted and the display given
	// back, once. Unless Disposed is set: DSurface::Hidden, Alternate,
	// Game::TileSurface, DSurface::Sidebar, Composite and Primary in that
	// order, each that is not null deleted (slot 0 with 1) and cleared,
	// then Restore, and Disposed set. Game::FreeGameData calls it. The
	// executable first tears down the Direct3D device when
	// DSurface::AllowDirect3D (0x8A0DEF) is set (0x4C19B0); that flag is
	// only ever cleared (WinMain, 0x6BB9A0), so the branch is left out.
	static void DisposeOfStuff();

	// (?) Set once DisposeOfStuff has run (its only reader and writer).
	// Named by behavior.
	static bool Disposed; // 0xB0BCF5
};

// (?) The video check WinMain makes before the window (0x4A3BF0, a
// __fastcall with a bool in CL that is never read): `mov al, 1` (its body
// is compiled out). True. Named by behavior.
bool Video_Check_Stub(bool unused);

// (?) DirectDraw made ready for the game window (0x4A3FD0): when there is
// no DirectDraw object one is made (DirectDrawCreate); a failure is
// reported (Report_DirectDraw_Error) and nothing more done; otherwise its
// cooperative level is set for the game window, normal when windowed (8),
// else exclusive and full screen (0x11), a failure reported. Nothing with
// an object already. The log lines ("Prep direct draw", "Leaving
// Prep_Direct_Draw") are dropped. Named by behavior.
void Prep_Direct_Draw();

// (?) The DirectDraw object let go (0x4A40C0): when there is one, Release
// (+0x08) answers the references left; any is reported
// (Report_DirectDraw_Error; quirk kept: a count reported as an error code)
// and Platform::DirectDraw set to null. Unlike DirectDrawWrap::Restore the
// display mode is not given back. Named by behavior.
void Release_Direct_Draw();

// (?) The video memory in bytes (0x4A4130; wave 23b). Without a
// DirectDraw object one is made for the question (DirectDrawCreate; a
// failure is reported, Report_DirectDraw_Error, and answers 0). The
// driver's capabilities (GetCaps, a DDCAPS of 0x13C bytes, no emulation
// capabilities) give dwVidMemTotal; the display mode (GetDisplayMode, a
// DDSURFACEDESC of 0x6C bytes), when it answers, adds width x height x
// bits / 8; the sum + 0x20000 rounded down to a megabyte is the answer. A
// GetCaps failure answers 0. An object made here is released (references
// left reported as an error code, quirk kept) and Platform::DirectDraw
// cleared. WinMain picks the default screen size by it. Named by behavior.
unsigned Video_Memory_Size();
