// The display mode switch and its checks of the DirectDraw surfaces (wave
// 15b, lower range).
#include "drawing/videomodeset.h"
#include "drawing/direct3d.h"

#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/ddrawmode.h"
#include "platform/window.h"
#include "runtime/fixes.h"
#include "runtime/qsort.h"
#include "runtime/vectorclass.h"

#include <cstdio>
#include <cstring>

namespace Drawing {

int RenderBitsPerPixel = 0;                          // 0x8A00AC
bool OverlappedBlitsWork = true;                     // 0x8205D5
void (*DirectDrawErrorHandler)(int error) = nullptr; // 0x8A00B0

} // namespace Drawing

void Report_DirectDraw_Error(int error)
{
	if (Drawing::DirectDrawErrorHandler != nullptr) {
		Drawing::DirectDrawErrorHandler(error);
		return;
	}
	char text[80];
	std::snprintf(text, sizeof(text), "DDRAW.DLL Error code = %08X", static_cast<unsigned>(error)); // 0x7C8EF4
	Platform::Message_Box(Game::hWnd, text, "Direct X", 0x30); // 0xB73550; 0x7E1460
}

// gamemd 0x4A3DD0 Report_DirectDraw_Result(HRESULT, bool) (?)
void Report_DirectDraw_Result(int result, bool reportSuccess)
{
	if (result != Platform::DD_OK) {
		Report_DirectDraw_Error(result); // the handler (0x8A00B0) or the box, as in line elsewhere
		return;
	}
	if (reportSuccess) {
		Platform::Message_Box(Game::hWnd, "Direct Draw operation processed without error", "Note", 0); // 0xB73550; 0x7E1460
	}
}

// gamemd 0x4A4620 Video_Hardware_Caps() (?)
int Video_Hardware_Caps()
{
	if (Platform::DirectDraw == nullptr) { // 0x8A0094
		return 0;
	}
	Platform::DDCaps caps{}; // rep stos, 0x4F words
	caps.Size = 0x13C;
	int const asked = Platform::DirectDraw->GetCaps(&caps, nullptr); // +0x2C
	if (asked != Platform::DD_OK) {
		Report_DirectDraw_Error(asked);
		return 0;
	}
	int bits = 0;
	if ((caps.Caps & 0x40) != 0) { // +0x04 dwCaps
		bits = 1;
	}
	if ((caps.Caps & 0x80) != 0) {
		bits |= 2;
	}
	if ((caps.Caps & 0x10000) != 0) {
		bits |= 4;
	}
	if ((caps.Caps & 0x8000000) != 0) {
		bits |= 8;
	}
	if ((caps.Caps & 0x4000000) != 0) {
		bits |= 0x10;
	}
	if ((caps.Caps & 0x2000000) != 0) {
		bits |= 0x20;
	}
	if ((caps.Caps & 0x200) != 0) {
		bits |= 0x40;
	}
	return bits;
}

// gamemd 0x4A4AC0 Report_Video_Check(char const *, ...) (?)
void Report_Video_Check(char const * format, ...)
{
	(void)format;
}

// gamemd 0x4A3E40 Check_Video_Capabilities() (?)
void Check_Video_Capabilities()
{
	DSurface surface(64, 64, false, false); // 0x4BA5A0; the destructor 0x4BA6B0 at the end

	// "Checking hardware region fill capability" (0x4068E0, dropped).
	DSurface::AllowSoftwareBlitFills = true; // 0x8205D4
	surface.XSurface::Fill(0); // 0x7BBAB0
	Point2D point{5, 5};
	if (surface.XSurface::GetPixel(&point) != 0) { // 0x7BAE60
		DSurface::AllowSoftwareBlitFills = false;
	} else {
		surface.XSurface::Fill(1);
		point = Point2D{5, 5};
		if (surface.XSurface::GetPixel(&point) != 1) {
			DSurface::AllowSoftwareBlitFills = false;
		}
	}
	Report_Video_Check("%s\n", DSurface::AllowSoftwareBlitFills ? "OK" : "Failed!");

	// "Checking overlapped blit capability" (dropped).
	Drawing::OverlappedBlitsWork = true;
	surface.XSurface::Fill(0);
	point = Point2D{0, 0};
	surface.XSurface::SetPixel(&point, 0xFF); // 0x7BAEB0
	RectangleStruct from{0, 0, 64, 63};
	RectangleStruct to{0, 1, 64, 63};
	surface.DSurface::CopyFromPart(&to, &surface, &from, false, false); // 0x4BB080
	point = Point2D{0, 5};
	if (surface.XSurface::GetPixel(&point) != 0) {
		Report_Video_Check("Failed!\n");
		Drawing::OverlappedBlitsWork = false;
		return;
	}
	Report_Video_Check("OK\n");
}

// gamemd 0x4A42F0 Set_Video_Mode(HWND, int, int, int) (?)
bool Set_Video_Mode(void * window, int width, int height, int bits)
{
	(void)window; // ECX, never read
	// "Prep direct draw" (0x4068E0, dropped).
	if (Platform::DirectDraw == nullptr) { // 0x8A0094
		int const made = Platform::DirectDrawCreate(&Platform::DirectDraw); // 0x7C89D4
		if (made != Platform::DD_OK) {
			Report_DirectDraw_Error(made);
			// "DirectDrawCreate failed" (dropped).
		} else {
			unsigned const level = DSurface::WindowedMode // 0x89F978
				? Platform::DDSCL_NORMAL
				: Platform::DDSCL_EXCLUSIVE | Platform::DDSCL_FULLSCREEN;
			int const set = Platform::SetCooperativeLevel(Platform::DirectDraw, Game::hWnd, level); // +0x50
			if (set != Platform::DD_OK) {
				Report_DirectDraw_Error(set);
			}
		}
	}
	// With no DirectDraw object SetDisplayMode is called through the null
	// object (its vtable read: a fault).
	if constexpr (Fixes::Enabled) {
		// FIX VideoModeNoDirectDraw: the executable calls SetDisplayMode
		// through the null DirectDraw object when DirectDrawCreate failed
		// (a fault); this answers false then.
		if (Platform::DirectDraw == nullptr) {
			return false;
		}
	}
	// "SetDisplayMode: %dx%dx%d" (dropped).
	if (Platform::SetDisplayMode(Platform::DirectDraw, width, height, bits) != Platform::DD_OK) { // +0x54
		// "SetDisplayMode failed" (dropped).
		return false;
	}
	Drawing::RenderWidth = width;         // 0x8A00A4
	Drawing::RenderHeight = height;       // 0x8A00A8
	Drawing::RenderBitsPerPixel = bits;   // 0x8A00AC
	if (bits == 8) {
		// "CreatePalette" (dropped).
		int const made = Platform::CreatePalette(Platform::DirectDraw, Platform::DDPCAPS_8BIT | Platform::DDPCAPS_ALLOW256,
			Platform::PaletteEntries, &Platform::Palette, nullptr); // +0x14; 0x89FC94, 0x89FC90
		if (made != Platform::DD_OK) {
			Report_DirectDraw_Error(made);
			// "CreatePalette failed" (dropped).
			return false;
		}
	}
	Check_Video_Capabilities(); // 0x4A3E40
	// "Display mode set" (dropped).
	return true;
}

bool DirectDrawWrap::Disposed = false; // 0xB0BCF5

// gamemd 0x6BB8E0 DirectDrawWrap::DisposeOfStuff()
void DirectDrawWrap::DisposeOfStuff()
{
	if (DSurface::AllowDirect3D) { // 0x8A0DEF
		Direct3D::Shutdown(); // 0x4C19B0
	}
	if (Disposed) { // 0xB0BCF5
		return;
	}
	Surface ** const surfaces[] = {
		&DSurface::Hidden,    // 0x88730C
		&DSurface::Alternate, // 0x887310
		&Game::TileSurface,   // 0x8872FC
		&DSurface::Sidebar,   // 0x887300
		&DSurface::Composite, // 0x88731C
		&DSurface::Primary,   // 0x887308
	};
	for (Surface ** const surface : surfaces) {
		if (*surface != nullptr) {
			delete *surface; // slot 0 with 1
			*surface = nullptr;
		}
	}
	Restore(); // 0x4A44F0
	Disposed = true;
}

// gamemd 0x4A44F0 DirectDrawWrap::Restore()
void DirectDrawWrap::Restore()
{
	if (Platform::DirectDraw == nullptr) { // 0x8A0094
		return;
	}
	int const restored = Platform::RestoreDisplayMode(Platform::DirectDraw); // +0x4C
	if (restored != Platform::DD_OK) {
		Report_DirectDraw_Error(restored); // the handler (0x8A00B0) or the box, in line
	}
	Drawing::RenderWidth = 0;        // 0x8A00A4
	Drawing::RenderHeight = 0;       // 0x8A00A8
	Drawing::RenderBitsPerPixel = 0; // 0x8A00AC
	// Release (+0x08) answers the references left; any is reported.
	auto const left = static_cast<int>(Platform::ReleaseDirectDraw(Platform::DirectDraw));
	if (left != 0) {
		Report_DirectDraw_Error(left);
	}
	Platform::DirectDraw = nullptr;
}

// gamemd 0x4A3BF0 Video_Check_Stub(bool) (?)
bool Video_Check_Stub(bool unused)
{
	(void)unused; // CL, never read
	return true;
}

// gamemd 0x4A3C00 Video_Description_Stub(char *) (?)
void Video_Description_Stub(char * buffer)
{
	buffer[0] = '\0'; // ECX, unchecked
}

// gamemd 0x4A3FD0 Prep_Direct_Draw() (?)
void Prep_Direct_Draw()
{
	// "Prep direct draw" (0x4068E0, dropped).
	if (Platform::DirectDraw != nullptr) { // 0x8A0094
		return;
	}
	int const made = Platform::DirectDrawCreate(&Platform::DirectDraw); // 0x7C89D4
	if (made != Platform::DD_OK) {
		Report_DirectDraw_Error(made); // the handler (0x8A00B0) or the box, in line
		// "Leaving Prep_Direct_Draw" (dropped).
		return;
	}
	unsigned const level = DSurface::WindowedMode // 0x89F978
		? Platform::DDSCL_NORMAL
		: Platform::DDSCL_EXCLUSIVE | Platform::DDSCL_FULLSCREEN;
	int const set = Platform::SetCooperativeLevel(Platform::DirectDraw, Game::hWnd, level); // +0x50; 0xB73550
	if (set != Platform::DD_OK) {
		Report_DirectDraw_Error(set);
	}
}

// gamemd 0x4A40C0 Release_Direct_Draw() (?)
void Release_Direct_Draw()
{
	if (Platform::DirectDraw == nullptr) { // 0x8A0094
		return;
	}
	auto const left = static_cast<int>(Platform::ReleaseDirectDraw(Platform::DirectDraw)); // +0x08
	if (left != 0) {
		Report_DirectDraw_Error(left);
	}
	Platform::DirectDraw = nullptr;
}

// gamemd 0x4A4130 Video_Memory_Size() (?)
unsigned Video_Memory_Size()
{
	bool made = false;
	if (Platform::DirectDraw == nullptr) { // 0x8A0094
		int const created = Platform::DirectDrawCreate(&Platform::DirectDraw); // 0x7C89D4
		if (created == Platform::DD_OK) {
			made = true;
		} else {
			Report_DirectDraw_Error(created); // the handler (0x8A00B0) or the box, in line
			Platform::DirectDraw = nullptr;
		}
	}
	unsigned size = 0;
	if (Platform::DirectDraw != nullptr) {
		Platform::DDCaps caps{};
		caps.Size = 0x13C;
		if (Platform::DirectDraw->GetCaps(&caps, nullptr) == Platform::DD_OK) { // +0x2C
			size = caps.VidMemTotal; // +0x3C
			// "DDraw returnded actual VRAM of %d (%dMb)" (0x4068E0, dropped).
			Platform::DDSurfaceDesc desc{};
			desc.Size = 0x6C;
			if (Platform::GetDisplayMode(Platform::DirectDraw, &desc) == Platform::DD_OK) { // +0x30
				// "Current display size is %dx%dx%d, pitch %d" (dropped).
				// The screen's own bytes are added back.
				size += (desc.PixelFormat.RGBBitCount >> 3) * desc.Width * desc.Height; // +0x54, +0x0C, +0x08
			}
			// Rounded to whole megabytes, up from 0xE0000 past one.
			size = (size + 0x20000) & 0xFFF00000u;
			// "Adjusted VRAM size is %d bytes (%dMb)" (dropped).
		}
	}
	if (made && Platform::DirectDraw != nullptr) {
		auto const left = static_cast<int>(Platform::ReleaseDirectDraw(Platform::DirectDraw)); // +0x08
		if (left != 0) {
			// Quirk kept: the references left reported as an error code.
			Report_DirectDraw_Error(left);
		}
		Platform::DirectDraw = nullptr;
	}
	return size;
}

// gamemd 0x4A4850 Collect_Display_Mode(DDSurfaceDesc *, void *) (?)
int Collect_Display_Mode(Platform::DDSurfaceDesc * desc, void * context)
{
	auto * const copy = static_cast<Platform::DDSurfaceDesc *>(::operator new(sizeof(Platform::DDSurfaceDesc))); // 0x7C8E17 with 0x6C
	*copy = *desc; // 0x1B dwords
	auto * const modes = static_cast<DynamicVectorClass<Platform::DDSurfaceDesc *> *>(context);
	// Quirk kept: when the vector cannot take it, the copy is not freed.
	modes->AddItem(copy); // in line
	return 1;
}

// The order of the display modes (0x4A48C0, a __cdecl qsort comparison):
// by width, then by height, ascending.
// gamemd 0x4A48C0 Compare_Display_Modes(void const *, void const *) (?)
int Compare_Display_Modes(void const * left, void const * right)
{
	int const * const a = static_cast<int const *>(left);
	int const * const b = static_cast<int const *>(right);
	if (b[0] > a[0]) {
		return -1;
	}
	if (b[0] < a[0]) {
		return 1;
	}
	if (a[1] < b[1]) {
		return -1;
	}
	return b[1] < a[1] ? 1 : 0;
}

// gamemd 0x4A4900 Get_Display_Modes(int, int, int, int, int) (?)
int * Get_Display_Modes(int minWidth, int minHeight, int maxWidth, int maxHeight, int bits)
{
	if (Platform::DirectDraw == nullptr) { // 0x8A0094
		return nullptr;
	}
	DynamicVectorClass<Platform::DDSurfaceDesc *> modes(0, nullptr); // 0x4A4E30; growth 10
	int const listed = Platform::EnumDisplayModes(Platform::DirectDraw, 0, nullptr, &modes, &Collect_Display_Mode); // +0x20; 0x4A4850
	if (listed != Platform::DD_OK || modes.Count == 0) {
		return nullptr;
	}
	std::size_t const bytes = static_cast<std::size_t>(modes.Count) * 8 + 4;
	auto * const sizes = static_cast<int *>(::operator new(bytes)); // 0x7C8E17
	std::memset(sizes, 0, bytes);
	int * out = sizes;
	int found = 0;
	for (int i = 0; i < modes.Count; ++i) {
		Platform::DDSurfaceDesc const * const mode = modes.Items[i];
		// Unsigned compares, as in the executable.
		unsigned const width = mode->Width;   // +0x0C
		unsigned const height = mode->Height; // +0x08
		if (width <= static_cast<unsigned>(maxWidth) && height <= static_cast<unsigned>(maxHeight)
			&& width >= static_cast<unsigned>(minWidth) && height >= static_cast<unsigned>(minHeight)
			&& mode->PixelFormat.RGBBitCount == static_cast<unsigned>(bits)) { // +0x54
			*out++ = static_cast<int>(width);
			*out++ = static_cast<int>(height);
			++found;
		}
		::operator delete(modes.Items[i]); // 0x7C8B3D
	}
	if (out == sizes) {
		::operator delete(sizes);
		return nullptr;
	}
	CRT_qsort(sizes, static_cast<std::size_t>(found), 8, &Compare_Display_Modes); // 0x7C8B48; 0x4A48C0
	return sizes;
}

bool CanVblankSync = true; // 0x81FC6C

// gamemd 0x4A45C0 Get_Free_Video_Memory()
unsigned Get_Free_Video_Memory()
{
	if (Platform::DirectDraw == nullptr) { // 0x8A0094
		return 0;
	}
	Platform::DDCaps caps{};
	caps.Size = 0x13C;
	if (Platform::DirectDraw->GetCaps(&caps, nullptr) != Platform::DD_OK) { // +0x2C
		return 0;
	}
	// "In Get_Free_Video_Memory. About to return %d bytes" (0x81FE6C) into
	// a 268-byte stack buffer (sprintf, 0x7C8EF4), not used.
	return caps.VidMemFree; // +0x40
}

// gamemd 0x4A4700 Wait_Vert_Blank() (?)
void Wait_Vert_Blank()
{
	if (!CanVblankSync) { // 0x81FC6C
		return;
	}
	if constexpr (Fixes::Enabled) {
		// FIX WaitVertBlankNoDirectDraw: the executable asks the DirectDraw
		// object (0x8A0094) unchecked, a fault before one is made; this
		// does nothing then.
		if (Platform::DirectDraw == nullptr) {
			return;
		}
	}
	int const result = Platform::DirectDraw->WaitForVerticalBlank(1, nullptr); // +0x58
	if (result == static_cast<int>(0x80004001u)) { // E_NOTIMPL (DDERR_UNSUPPORTED)
		CanVblankSync = false;
		return;
	}
	if (result != Platform::DD_OK) {
		Report_DirectDraw_Error(result); // the handler (0x8A00B0) or the box, in line
	}
}
