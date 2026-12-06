// The GDI shims' Windows paths (wave 28b): platform/gdi.h, gdistate.h,
// gdiwindow.h and the device context reads and brush of
// ui/ownerdrawshims.h. On Windows each default is checked against what
// the API answers directly or the effect it leaves (a context's state,
// pixels drawn into this test's own DIB section, a painted window), all
// let go; on the host the host's answers. Expected values by hand (MulDiv's
// from its rule: rounded to the nearest, halves away from zero).
#include "platform/gdi.h"
#include "platform/gdistate.h"
#include "platform/gdiwindow.h"
#include "ui/ownerdrawshims.h"

#include <cstdio>
#include <cstring>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void * Fake_DC(void *)
{
	return reinterpret_cast<void *>(0x44);
}

void TestHandlersFirst()
{
	Platform::GetDCHandler = Fake_DC;
	Check("handlers: GetDC's", Platform::Get_DC(nullptr) == reinterpret_cast<void *>(0x44));
	Platform::GetDCHandler = nullptr;
}

// MulDiv: the same on both (Windows' own, the host's rule).
void TestMulDiv()
{
	Check("MulDiv: 7 x 3 / 2 rounds away", Platform::Mul_Div(7, 3, 2) == 11);
	Check("MulDiv: negative rounds away", Platform::Mul_Div(-7, 3, 2) == -11);
	Check("MulDiv: 12 points at 96 dpi", Platform::Mul_Div(12, 96, 72) == 16);
	Check("MulDiv: a zero denominator", Platform::Mul_Div(1, 1, 0) == -1);
	Check("MulDiv: out of range", Platform::Mul_Div(0x40000000, 4, 1) == -1);
}

#ifdef _WIN32

void TestContextState(HDC memory)
{
	void * const dc = memory;
	Check("SetBkMode: the one before", Platform::Set_Bk_Mode(dc, TRANSPARENT) == OPAQUE);
	Check("GetBkMode", Platform::Get_Bk_Mode(dc) == TRANSPARENT && ::GetBkMode(memory) == TRANSPARENT);
	Platform::Set_Bk_Mode(dc, OPAQUE);
	Check("SetBkColor: white before", Platform::Set_Bk_Color(dc, 0x00112233) == 0x00FFFFFF);
	Check("GetBkColor", Platform::Get_Bk_Color(dc) == 0x00112233 && ::GetBkColor(memory) == 0x00112233);
	Check("SetTextColor: black before", Platform::Set_Text_Color(dc, 0x00FFFFFF) == 0);
	Check("GetTextColor", Platform::Get_Text_Color(dc) == 0x00FFFFFF && ::GetTextColor(memory) == 0x00FFFFFF);
	Check("GetDeviceCaps", Platform::Get_Device_Caps(dc, LOGPIXELSY) == ::GetDeviceCaps(memory, LOGPIXELSY)
		&& Platform::Get_Device_Caps(dc, LOGPIXELSY) > 0);

	int const level = Platform::Save_DC(dc);
	Check("SaveDC: a level", level >= 1);
	Check("SetGraphicsMode: compatible before", Platform::Set_Graphics_Mode(dc, GM_ADVANCED) == GM_COMPATIBLE);
	XFORM const twice{2.0f, 0.0f, 0.0f, 2.0f, 0.0f, 0.0f};
	Check("ModifyWorldTransform", Platform::Modify_World_Transform(dc, &twice, MWT_LEFTMULTIPLY) != 0);
	XFORM now{};
	::GetWorldTransform(memory, &now);
	Check("ModifyWorldTransform: doubled", now.eM11 == 2.0f && now.eM22 == 2.0f);
	Point2D old{9, 9};
	Check("SetViewportOrgEx", Platform::Set_Viewport_Org(dc, 10, 20, &old) != 0 && old.X == 0 && old.Y == 0);
	POINT origin{};
	::GetViewportOrgEx(memory, &origin);
	Check("SetViewportOrgEx: moved", origin.x == 10 && origin.y == 20);
	Check("SetWindowOrgEx", Platform::Set_Window_Org(dc, 3, 4, nullptr) != 0 && ::GetWindowOrgEx(memory, &origin)
		&& origin.x == 3 && origin.y == 4);
	Point2D points[1] = {{30, 40}};
	POINT direct[1] = {{30, 40}};
	::DPtoLP(memory, direct, 1);
	Check("DPtoLP", Platform::DP_To_LP(dc, points, 1) != 0 && points[0].X == direct[0].x && points[0].Y == direct[0].y
		&& points[0].X != 30);
	Check("RestoreDC", Platform::Restore_DC(dc, -1) != 0 && ::GetViewportOrgEx(memory, &origin) && origin.x == 0
		&& ::GetGraphicsMode(memory) == GM_COMPATIBLE);
}

void TestDrawing(HDC memory)
{
	struct
	{
		BITMAPINFOHEADER Header;
		RGBQUAD Colors[1];
	} info{};
	info.Header.biSize = sizeof(BITMAPINFOHEADER);
	info.Header.biWidth = 64;
	info.Header.biHeight = -32;
	info.Header.biPlanes = 1;
	info.Header.biBitCount = 32;
	info.Header.biCompression = BI_RGB;
	void * bits = nullptr;
	void * const bitmap = Platform::Create_DIB_Section(memory, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
	Check("CreateDIBSection: made, its pixels", bitmap != nullptr && bits != nullptr);
	if (bitmap == nullptr || bits == nullptr) {
		return;
	}
	std::memset(bits, 0, 64 * 32 * 4);
	void * const before = Platform::Select_Object(memory, bitmap);
	Check("SelectObject: the bitmap before", before != nullptr && ::GetCurrentObject(memory, OBJ_BITMAP) == bitmap);
	Platform::LogFont font;
	font.Height = -16;
	font.Weight = FW_BOLD;
	std::strcpy(font.FaceName, "Arial");
	void * const made = Platform::Create_Font_Indirect(&font);
	LOGFONTA back{};
	Check("CreateFontIndirectA: made as asked", made != nullptr && ::GetObjectA(made, sizeof(back), &back) == sizeof(back)
		&& back.lfHeight == -16 && back.lfWeight == FW_BOLD && std::strcmp(back.lfFaceName, "Arial") == 0);
	void * const oldFont = Platform::Select_Object(memory, made);
	Platform::TextMetric metrics;
	TEXTMETRICA direct{};
	::GetTextMetricsA(memory, &direct);
	Check("GetTextMetricsA", Platform::Get_Text_Metrics(memory, &metrics) != 0 && metrics.Height == direct.tmHeight
		&& metrics.Ascent == direct.tmAscent && metrics.AveCharWidth == direct.tmAveCharWidth && metrics.Height > 0);
	::SetBkMode(memory, TRANSPARENT);
	::SetTextColor(memory, RGB(255, 255, 255));
	Check("TextOutA", Platform::Text_Out(memory, 0, 0, "W28B", 4) != 0);
	unsigned const * const pixels = static_cast<unsigned const *>(bits);
	bool drawn = false;
	for (int i = 0; i < 64 * 32; ++i) {
		drawn = drawn || pixels[i] != 0;
	}
	Check("TextOutA: pixels drawn", drawn);
	Platform::Select_Object(memory, oldFont);
	Platform::Select_Object(memory, before);
	Check("DeleteObject: the font", Platform::Delete_Object(made) != 0 && ::GetObjectType(made) == 0);
	Check("DeleteObject: the bitmap", Platform::Delete_Object(bitmap) != 0);
	void * const brush = Platform::Create_Solid_Brush(0x00123456);
	LOGBRUSH logBrush{};
	Check("CreateSolidBrush", brush != nullptr && ::GetObjectA(brush, sizeof(logBrush), &logBrush) != 0
		&& logBrush.lbColor == 0x00123456 && logBrush.lbStyle == BS_SOLID);
	Platform::Delete_Object(brush);
}

void TestWindowPaint()
{
	HWND const window = ::CreateWindowExA(0, "STATIC", "W28B gdi", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 200, 150,
		nullptr, nullptr, ::GetModuleHandleA(nullptr), nullptr);
	Check("a window to paint", window != nullptr);
	void * const dc = Platform::Get_DC(window);
	Check("GetDC", dc != nullptr && ::WindowFromDC(static_cast<HDC>(dc)) == window);
	Check("ReleaseDC", Platform::Release_DC(window, dc) == 1);
	::InvalidateRect(window, nullptr, TRUE);
	Platform::PaintStruct paint;
	void * const painting = Platform::Begin_Paint(window, &paint);
	Check("BeginPaint: a context, the area", painting != nullptr && paint.DC == painting && paint.Paint.Right > 0);
	Check("EndPaint", Platform::End_Paint(window, &paint) != 0 && !::GetUpdateRect(window, nullptr, FALSE));
	Check("GetSysColor", Platform::Get_Sys_Color(COLOR_BTNFACE) == ::GetSysColor(COLOR_BTNFACE));
	LTRBStruct rect{0, 0, 100, 50};
	RECT direct{0, 0, 100, 50};
	::AdjustWindowRect(&direct, WS_OVERLAPPEDWINDOW, FALSE);
	Check("AdjustWindowRect", Platform::Adjust_Window_Rect(&rect, WS_OVERLAPPEDWINDOW, 0) != 0 && rect.Left == direct.left
		&& rect.Top == direct.top && rect.Right == direct.right && rect.Bottom == direct.bottom && rect.Top < 0);
	::DestroyWindow(window);
}

void TestWindowsPaths()
{
	HDC const memory = ::CreateCompatibleDC(nullptr);
	Check("a memory context", memory != nullptr);
	TestContextState(memory);
	TestDrawing(memory);
	::DeleteDC(memory);
	TestWindowPaint();
}

#else

void TestHostPaths()
{
	int dummy = 0;
	Check("host gdi: no context", Platform::Get_DC(&dummy) == nullptr && Platform::Release_DC(&dummy, &dummy) == 0
		&& Platform::Set_Bk_Mode(&dummy, 1) == 0 && Platform::Set_Bk_Color(&dummy, 1) == 0
		&& Platform::Set_Text_Color(&dummy, 1) == 0 && Platform::Select_Object(&dummy, &dummy) == nullptr
		&& Platform::Text_Out(&dummy, 0, 0, "a", 1) == 0 && Platform::Delete_Object(&dummy) == 0);
	void * bits = &dummy;
	Check("host gdi: no DIB section", Platform::Create_DIB_Section(&dummy, &dummy, 0, &bits, nullptr, 0) == nullptr && bits == &dummy);
	Point2D point{7, 8};
	Check("host gdistate: nothing", Platform::Save_DC(&dummy) == 0 && Platform::Restore_DC(&dummy, -1) == 0
		&& Platform::Set_Graphics_Mode(&dummy, 2) == 0 && Platform::Modify_World_Transform(&dummy, nullptr, 1) == 0
		&& Platform::Set_Viewport_Org(&dummy, 1, 1, &point) == 0 && Platform::Set_Window_Org(&dummy, 1, 1, &point) == 0
		&& Platform::DP_To_LP(&dummy, &point, 1) == 0 && point.X == 7);
	Platform::LogFont font;
	Platform::TextMetric metrics;
	metrics.Height = 5;
	Platform::PaintStruct paint;
	LTRBStruct rect{1, 2, 3, 4};
	Check("host gdiwindow: nothing", Platform::Get_Device_Caps(&dummy, 0x5A) == 0 && Platform::Create_Font_Indirect(&font) == nullptr
		&& Platform::Get_Text_Metrics(&dummy, &metrics) == 0 && metrics.Height == 5 && Platform::Get_Sys_Color(15) == 0
		&& Platform::Adjust_Window_Rect(&rect, 0, 0) == 0 && rect.Left == 1 && Platform::Begin_Paint(&dummy, &paint) == nullptr
		&& Platform::End_Paint(&dummy, &paint) == 0);
	Check("host: a new context's colours", Platform::Get_Bk_Color(&dummy) == 0xFFFFFF && Platform::Get_Bk_Mode(&dummy) == 2
		&& Platform::Get_Text_Color(&dummy) == 0 && Platform::Create_Solid_Brush(1) == nullptr);
}

#endif

} // namespace

int main()
{
	TestHandlersFirst();
	TestMulDiv();
#ifdef _WIN32
	TestWindowsPaths();
#else
	TestHostPaths();
#endif
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w28b_gdi_test: all passed\n");
	return 0;
}
