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
// (Check_Video_Capabilities): true. The log lines are dropped. When no
// DirectDraw object could be made SetDisplayMode is called through the
// null object (a fault); FIX VideoModeNoDirectDraw in the body answers
// false then.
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
	// then Restore, and Disposed set. Game::FreeGameData calls it. First,
	// when DSurface::AllowDirect3D (0x8A0DEF) is set, the Direct3D layer
	// is torn down (Direct3D::Shutdown, 0x4C19B0; drawing/direct3d.h),
	// even when Disposed is set; nothing sets that flag.
	static void DisposeOfStuff();

	// (?) Set once DisposeOfStuff has run (its only reader and writer).
	// Named by behavior.
	static bool Disposed; // 0xB0BCF5
};

// (?) The video check WinMain makes before the window (0x4A3BF0, a
// __fastcall with a bool in CL that is never read): `mov al, 1` (its body
// is compiled out). True. Named by behavior.
bool Video_Check_Stub(bool unused);

// (?) The video card's description the system information dialog
// (0x531A00, the middle range's) shows after the MMX line: the buffer in
// ECX (a __fastcall) becomes the empty text, unchecked (its body is
// compiled out: `mov byte [ecx], 0`). Named by behavior.
void Video_Description_Stub(char * buffer);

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

namespace Platform {
struct DDSurfaceDesc;
}

// (?) The display modes of the screen (0x4A4900; wave 24a), for the
// options dialogs (0x55FDB0, 0x5613F0; not converted): a __fastcall with
// `minWidth` in ECX and `minHeight` in EDX. Null without a DirectDraw
// object. Every mode is listed (EnumDisplayModes with no description, the
// copies kept by Collect_Display_Mode in a DynamicVectorClass of growth
// 10): null when that fails or lists none. Otherwise the modes from
// minWidth x minHeight to maxWidth x maxHeight (both sides, inclusive) of
// `bits` bits (the pixel format's RGBBitCount) as (width, height) pairs,
// sorted by width then height (CRT_qsort), followed by a 0: a new block
// of 8 x (the modes listed) + 4 bytes, zeroed (::operator new; the caller
// frees it with ::operator delete), or null when none matches (the block
// freed again). The copies are freed as they are looked at; when the
// enumeration fails, those it made are lost (quirk kept: only the
// vector's storage goes). Named by behavior.
int * Get_Display_Modes(int minWidth, int minHeight, int maxWidth, int maxHeight, int bits);

// (?) The callback of Get_Display_Modes (0x4A4850, a __stdcall
// LPDDENUMMODESCALLBACK): a copy of `desc` (0x6C bytes, ::operator new
// unchecked) added to the DynamicVectorClass<DDSurfaceDesc *> `context`
// points at (AddItem in line; when the vector cannot grow the copy is
// lost: quirk kept). 1 always: the enumeration goes on. Named by behavior.
int Collect_Display_Mode(Platform::DDSurfaceDesc * desc, void * context);

// (?) 0x81FC6C: whether Wait_Vert_Blank asks DirectDraw (true until
// DirectDraw answers that it cannot wait). Named by behavior.
extern bool CanVblankSync;

// The free video memory DirectDraw reports (GetCaps, a 0x13C-byte DDCAPS:
// VidMemFree); 0 without a DirectDraw object or when GetCaps fails. The
// line "In Get_Free_Video_Memory. About to return %d bytes" is formatted
// and not used. No caller in the executable. Named by that line.
unsigned Get_Free_Video_Memory();

// (?) While CanVblankSync: DirectDraw (unchecked) waits for the vertical
// blank's start (WaitForVerticalBlank, 1); E_NOTIMPL (0x80004001) clears
// CanVblankSync; another failure goes to DirectDrawErrorHandler or the
// "DDRAW.DLL Error code" box. No caller in the executable. Named by
// behavior.
void Wait_Vert_Blank();

// The order of the display modes for Get_Display_Modes' qsort (a __cdecl
// comparison of {width, height} pairs): by width, then by height,
// ascending.
int Compare_Display_Modes(void const * left, void const * right);
