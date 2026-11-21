// The debug window's GDI shim (platform/gdiwindow.h).

#include "platform/gdiwindow.h"

namespace Platform {

int (*DeviceCapsHandler)(void * dc, int index) = nullptr;
void * (*CreateFontIndirectHandler)(LogFont const * font) = nullptr;
int (*TextMetricsHandler)(void * dc, TextMetric * metrics) = nullptr;
unsigned (*SysColorHandler)(int index) = nullptr;
int (*AdjustWindowRectPlainHandler)(LTRBStruct * rect, unsigned style, int menu) = nullptr;
void * (*BeginPaintHandler)(void * window, PaintStruct * paint) = nullptr;
int (*EndPaintHandler)(void * window, PaintStruct const * paint) = nullptr;

int Get_Device_Caps(void * dc, int index)
{
	return DeviceCapsHandler != nullptr ? DeviceCapsHandler(dc, index) : 0;
}

int Mul_Div(int number, int numerator, int denominator)
{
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
}

void * Create_Font_Indirect(LogFont const * font)
{
	return CreateFontIndirectHandler != nullptr ? CreateFontIndirectHandler(font) : nullptr;
}

int Get_Text_Metrics(void * dc, TextMetric * metrics)
{
	return TextMetricsHandler != nullptr ? TextMetricsHandler(dc, metrics) : 0;
}

unsigned Get_Sys_Color(int index)
{
	return SysColorHandler != nullptr ? SysColorHandler(index) : 0;
}

int Adjust_Window_Rect(LTRBStruct * rect, unsigned style, int menu)
{
	return AdjustWindowRectPlainHandler != nullptr ? AdjustWindowRectPlainHandler(rect, style, menu) : 0;
}

void * Begin_Paint(void * window, PaintStruct * paint)
{
	return BeginPaintHandler != nullptr ? BeginPaintHandler(window, paint) : nullptr;
}

int End_Paint(void * window, PaintStruct const * paint)
{
	return EndPaintHandler != nullptr ? EndPaintHandler(window, paint) : 0;
}

} // namespace Platform
