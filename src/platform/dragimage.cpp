// The image list drag shim (platform/dragimage.h).

#include "platform/dragimage.h"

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
	return BeginDragHandler != nullptr ? BeginDragHandler(images, index, x, y) : 0;
}

int Image_List_Drag_Enter(void * window, int x, int y)
{
	return DragEnterHandler != nullptr ? DragEnterHandler(window, x, y) : 0;
}

int Image_List_Drag_Show_Nolock(int show)
{
	return DragShowHandler != nullptr ? DragShowHandler(show) : 0;
}

int Image_List_Drag_Move(int x, int y)
{
	return DragMoveHandler != nullptr ? DragMoveHandler(x, y) : 0;
}

void Image_List_End_Drag()
{
	if (EndDragHandler != nullptr) {
		EndDragHandler();
	}
}

int Image_List_Destroy(void * images)
{
	return ImageListDestroyHandler != nullptr ? ImageListDestroyHandler(images) : 0;
}

void * Child_Window_From_Point(void * parent, Point2D point)
{
	return ChildFromPointHandler != nullptr ? ChildFromPointHandler(parent, point) : nullptr;
}

} // namespace Platform
