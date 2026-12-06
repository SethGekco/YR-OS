// The GDI shim (platform/gdi.h).

#include "platform/gdi.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

void * (*GetDCHandler)(void * window) = nullptr;
int (*ReleaseDCHandler)(void * window, void * dc) = nullptr;
int (*SetBkModeHandler)(void * dc, int mode) = nullptr;
unsigned (*SetBkColorHandler)(void * dc, unsigned color) = nullptr;
unsigned (*SetTextColorHandler)(void * dc, unsigned color) = nullptr;
void * (*SelectObjectHandler)(void * dc, void * object) = nullptr;
int (*TextOutHandler)(void * dc, int x, int y, char const * text, int count) = nullptr;
int (*DeleteObjectHandler)(void * object) = nullptr;

void * Get_DC(void * window)
{
	if (GetDCHandler != nullptr) {
		return GetDCHandler(window);
	}
#ifdef _WIN32
	return ::GetDC(static_cast<HWND>(window)); // 0x7E13A4
#else
	return nullptr;
#endif
}

int Release_DC(void * window, void * dc)
{
	if (ReleaseDCHandler != nullptr) {
		return ReleaseDCHandler(window, dc);
	}
#ifdef _WIN32
	return ::ReleaseDC(static_cast<HWND>(window), static_cast<HDC>(dc)); // 0x7E1464
#else
	return 0;
#endif
}

int Set_Bk_Mode(void * dc, int mode)
{
	if (SetBkModeHandler != nullptr) {
		return SetBkModeHandler(dc, mode);
	}
#ifdef _WIN32
	return ::SetBkMode(static_cast<HDC>(dc), mode); // 0x7E1074
#else
	return 0;
#endif
}

unsigned Set_Bk_Color(void * dc, unsigned color)
{
	if (SetBkColorHandler != nullptr) {
		return SetBkColorHandler(dc, color);
	}
#ifdef _WIN32
	return ::SetBkColor(static_cast<HDC>(dc), color); // 0x7E107C
#else
	return 0;
#endif
}

unsigned Set_Text_Color(void * dc, unsigned color)
{
	if (SetTextColorHandler != nullptr) {
		return SetTextColorHandler(dc, color);
	}
#ifdef _WIN32
	return ::SetTextColor(static_cast<HDC>(dc), color); // 0x7E106C
#else
	return 0;
#endif
}

void * Select_Object(void * dc, void * object)
{
	if (SelectObjectHandler != nullptr) {
		return SelectObjectHandler(dc, object);
	}
#ifdef _WIN32
	return ::SelectObject(static_cast<HDC>(dc), static_cast<HGDIOBJ>(object)); // 0x7E105C
#else
	return nullptr;
#endif
}

int Text_Out(void * dc, int x, int y, char const * text, int count)
{
	if (TextOutHandler != nullptr) {
		return TextOutHandler(dc, x, y, text, count);
	}
#ifdef _WIN32
	return ::TextOutA(static_cast<HDC>(dc), x, y, text, count); // 0x7E1068
#else
	return 0;
#endif
}

int Delete_Object(void * object)
{
	if (DeleteObjectHandler != nullptr) {
		return DeleteObjectHandler(object);
	}
#ifdef _WIN32
	return ::DeleteObject(static_cast<HGDIOBJ>(object)); // 0x7E10AC
#else
	return 0;
#endif
}

} // namespace Platform

namespace Platform {

void * (*CreateDIBSectionHandler)(void * dc, void const * info, unsigned usage, void ** bits, void * section,
	unsigned offset) = nullptr;

void * Create_DIB_Section(void * dc, void const * info, unsigned usage, void ** bits, void * section, unsigned offset)
{
	if (CreateDIBSectionHandler != nullptr) {
		return CreateDIBSectionHandler(dc, info, usage, bits, section, offset);
	}
#ifdef _WIN32
	return ::CreateDIBSection(static_cast<HDC>(dc), static_cast<BITMAPINFO const *>(info), usage, bits, static_cast<HANDLE>(section),
		offset); // 0x7E1058
#else
	return nullptr;
#endif
}

} // namespace Platform
