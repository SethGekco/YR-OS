// The image list drag shim (platform/dragimage.h).

#include "platform/dragimage.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <commctrl.h>
#endif

namespace Platform {

int (*BeginDragHandler)(void * images, int index, int x, int y) = nullptr;
int (*DragEnterHandler)(void * window, int x, int y) = nullptr;
int (*DragShowHandler)(int show) = nullptr;
int (*DragMoveHandler)(int x, int y) = nullptr;
void (*EndDragHandler)() = nullptr;
int (*ImageListDestroyHandler)(void * images) = nullptr;
void * (*ChildFromPointHandler)(void * parent, Point2D point) = nullptr;

int Image_List_Begin_Drag(void * images, int index, int x, int y)
{
	if (BeginDragHandler != nullptr) {
		return BeginDragHandler(images, index, x, y);
	}
#ifdef _WIN32
	return ::ImageList_BeginDrag(static_cast<HIMAGELIST>(images), index, x, y); // 0x7E1038
#else
	return 0;
#endif
}

int Image_List_Drag_Enter(void * window, int x, int y)
{
	if (DragEnterHandler != nullptr) {
		return DragEnterHandler(window, x, y);
	}
#ifdef _WIN32
	return ::ImageList_DragEnter(static_cast<HWND>(window), x, y); // 0x7E1034
#else
	return 0;
#endif
}

int Image_List_Drag_Show_Nolock(int show)
{
	if (DragShowHandler != nullptr) {
		return DragShowHandler(show);
	}
#ifdef _WIN32
	return ::ImageList_DragShowNolock(show); // 0x7E1028
#else
	return 0;
#endif
}

int Image_List_Drag_Move(int x, int y)
{
	if (DragMoveHandler != nullptr) {
		return DragMoveHandler(x, y);
	}
#ifdef _WIN32
	return ::ImageList_DragMove(x, y); // 0x7E1030
#else
	return 0;
#endif
}

void Image_List_End_Drag()
{
	if (EndDragHandler != nullptr) {
		EndDragHandler();
		return;
	}
#ifdef _WIN32
	::ImageList_EndDrag(); // 0x7E1040
#endif
}

int Image_List_Destroy(void * images)
{
	if (ImageListDestroyHandler != nullptr) {
		return ImageListDestroyHandler(images);
	}
#ifdef _WIN32
	return ::ImageList_Destroy(static_cast<HIMAGELIST>(images)); // 0x7E103C
#else
	return 0;
#endif
}

void * Child_Window_From_Point(void * parent, Point2D point)
{
	if (ChildFromPointHandler != nullptr) {
		return ChildFromPointHandler(parent, point);
	}
#ifdef _WIN32
	return ::ChildWindowFromPoint(static_cast<HWND>(parent), POINT{point.X, point.Y}); // 0x7E1438
#else
	return nullptr;
#endif
}

} // namespace Platform
