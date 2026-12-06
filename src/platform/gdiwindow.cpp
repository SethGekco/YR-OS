// The debug window's GDI shim (platform/gdiwindow.h).

#include "platform/gdiwindow.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

#ifdef _WIN32
static_assert(sizeof(LogFont) == sizeof(LOGFONTA) && sizeof(TextMetric) == sizeof(TEXTMETRICA)
		&& sizeof(PaintStruct) == sizeof(PAINTSTRUCT),
	"LOGFONTA, TEXTMETRICA and PAINTSTRUCT layouts");
#endif

int (*DeviceCapsHandler)(void * dc, int index) = nullptr;
void * (*CreateFontIndirectHandler)(LogFont const * font) = nullptr;
int (*TextMetricsHandler)(void * dc, TextMetric * metrics) = nullptr;
unsigned (*SysColorHandler)(int index) = nullptr;
int (*AdjustWindowRectPlainHandler)(LTRBStruct * rect, unsigned style, int menu) = nullptr;
void * (*BeginPaintHandler)(void * window, PaintStruct * paint) = nullptr;
int (*EndPaintHandler)(void * window, PaintStruct const * paint) = nullptr;

int Get_Device_Caps(void * dc, int index)
{
	if (DeviceCapsHandler != nullptr) {
		return DeviceCapsHandler(dc, index);
	}
#ifdef _WIN32
	return ::GetDeviceCaps(static_cast<HDC>(dc), index); // 0x7E1070
#else
	return 0;
#endif
}

int Mul_Div(int number, int numerator, int denominator)
{
#ifdef _WIN32
	return ::MulDiv(number, numerator, denominator); // 0x7E110C
#else
	if (denominator == 0) {
		return -1;
	}
	long long const product = static_cast<long long>(number) * numerator;
	long long const magnitude = product < 0 ? -product : product;
	long long const divisor = denominator < 0 ? -static_cast<long long>(denominator) : denominator;
	long long quotient = (magnitude + divisor / 2) / divisor;
	if ((product < 0) != (denominator < 0)) {
		quotient = -quotient;
	}
	if (quotient > 0x7FFFFFFFLL || quotient < -0x7FFFFFFFLL) {
		return -1;
	}
	return static_cast<int>(quotient);
#endif
}

void * Create_Font_Indirect(LogFont const * font)
{
	if (CreateFontIndirectHandler != nullptr) {
		return CreateFontIndirectHandler(font);
	}
#ifdef _WIN32
	return ::CreateFontIndirectA(reinterpret_cast<LOGFONTA const *>(font)); // 0x7E1060
#else
	return nullptr;
#endif
}

int Get_Text_Metrics(void * dc, TextMetric * metrics)
{
	if (TextMetricsHandler != nullptr) {
		return TextMetricsHandler(dc, metrics);
	}
#ifdef _WIN32
	return ::GetTextMetricsA(static_cast<HDC>(dc), reinterpret_cast<TEXTMETRICA *>(metrics)); // 0x7E1064
#else
	return 0;
#endif
}

unsigned Get_Sys_Color(int index)
{
	if (SysColorHandler != nullptr) {
		return SysColorHandler(index);
	}
#ifdef _WIN32
	return ::GetSysColor(index); // 0x7E140C
#else
	return 0;
#endif
}

int Adjust_Window_Rect(LTRBStruct * rect, unsigned style, int menu)
{
	if (AdjustWindowRectPlainHandler != nullptr) {
		return AdjustWindowRectPlainHandler(rect, style, menu);
	}
#ifdef _WIN32
	return ::AdjustWindowRect(reinterpret_cast<RECT *>(rect), style, menu); // 0x7E1408
#else
	return 0;
#endif
}

void * Begin_Paint(void * window, PaintStruct * paint)
{
	if (BeginPaintHandler != nullptr) {
		return BeginPaintHandler(window, paint);
	}
#ifdef _WIN32
	return ::BeginPaint(static_cast<HWND>(window), reinterpret_cast<PAINTSTRUCT *>(paint)); // 0x7E1500
#else
	return nullptr;
#endif
}

int End_Paint(void * window, PaintStruct const * paint)
{
	if (EndPaintHandler != nullptr) {
		return EndPaintHandler(window, paint);
	}
#ifdef _WIN32
	return ::EndPaint(static_cast<HWND>(window), reinterpret_cast<PAINTSTRUCT const *>(paint)); // 0x7E1504
#else
	return 0;
#endif
}

} // namespace Platform
