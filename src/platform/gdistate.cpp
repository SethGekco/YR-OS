// The device context state shim (platform/gdistate.h).

#include "platform/gdistate.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

int (*SaveDCHandler)(void * dc) = nullptr;
int (*RestoreDCHandler)(void * dc, int level) = nullptr;
int (*GraphicsModeHandler)(void * dc, int mode) = nullptr;
int (*WorldTransformHandler)(void * dc, void const * xform, unsigned mode) = nullptr;
int (*ViewportOrgHandler)(void * dc, int x, int y, Point2D * old) = nullptr;
int (*WindowOrgHandler)(void * dc, int x, int y, Point2D * old) = nullptr;
int (*DPToLPHandler)(void * dc, Point2D * points, int count) = nullptr;

int Save_DC(void * dc)
{
	if (SaveDCHandler != nullptr) {
		return SaveDCHandler(dc);
	}
#ifdef _WIN32
	return ::SaveDC(static_cast<HDC>(dc)); // 0x7E10A4
#else
	return 0;
#endif
}

int Restore_DC(void * dc, int level)
{
	if (RestoreDCHandler != nullptr) {
		return RestoreDCHandler(dc, level);
	}
#ifdef _WIN32
	return ::RestoreDC(static_cast<HDC>(dc), level); // 0x7E108C
#else
	return 0;
#endif
}

int Set_Graphics_Mode(void * dc, int mode)
{
	if (GraphicsModeHandler != nullptr) {
		return GraphicsModeHandler(dc, mode);
	}
#ifdef _WIN32
	return ::SetGraphicsMode(static_cast<HDC>(dc), mode); // 0x7E10A8
#else
	return 0;
#endif
}

int Modify_World_Transform(void * dc, void const * xform, unsigned mode)
{
	if (WorldTransformHandler != nullptr) {
		return WorldTransformHandler(dc, xform, mode);
	}
#ifdef _WIN32
	return ::ModifyWorldTransform(static_cast<HDC>(dc), static_cast<XFORM const *>(xform), mode); // 0x7E109C
#else
	return 0;
#endif
}

int Set_Viewport_Org(void * dc, int x, int y, Point2D * old)
{
	if (ViewportOrgHandler != nullptr) {
		return ViewportOrgHandler(dc, x, y, old);
	}
#ifdef _WIN32
	return ::SetViewportOrgEx(static_cast<HDC>(dc), x, y, reinterpret_cast<POINT *>(old)); // 0x7E1098
#else
	return 0;
#endif
}

int Set_Window_Org(void * dc, int x, int y, Point2D * old)
{
	if (WindowOrgHandler != nullptr) {
		return WindowOrgHandler(dc, x, y, old);
	}
#ifdef _WIN32
	return ::SetWindowOrgEx(static_cast<HDC>(dc), x, y, reinterpret_cast<POINT *>(old)); // 0x7E10A0
#else
	return 0;
#endif
}

int DP_To_LP(void * dc, Point2D * points, int count)
{
	if (DPToLPHandler != nullptr) {
		return DPToLPHandler(dc, points, count);
	}
#ifdef _WIN32
	return ::DPtoLP(static_cast<HDC>(dc), reinterpret_cast<POINT *>(points), count); // 0x7E1090
#else
	return 0;
#endif
}

} // namespace Platform
