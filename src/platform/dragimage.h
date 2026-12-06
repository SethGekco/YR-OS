#pragma once

#include "core/basicstructures.h"

// Platform shim, not a conversion: the image list drag calls (comctl32)
// and ChildWindowFromPoint, which the dialogs' tree-view drag code imports
// (0x776230 to 0x776670, wave 26). There are no image lists or windows on
// the host: each call goes to the handler a test installs; without one it
// does nothing and answers 0 (or null).
// Wave 28b: on Windows (_WIN32), without a handler, each call is the real
// one with the executable's arguments; what is said below of no handler
// is the host's.
namespace Platform {

// ImageList_BeginDrag (0x7E1038): a drag of image `index` of `images`
// starts, the hot spot (x, y) into the image; nonzero on success.
int Image_List_Begin_Drag(void * images, int index, int x, int y);
extern int (*BeginDragHandler)(void * images, int index, int x, int y);

// ImageList_DragEnter (0x7E1034): the drag image shown over `window` (its
// window rectangle's corner the origin) at (x, y); nonzero on success.
int Image_List_Drag_Enter(void * window, int x, int y);
extern int (*DragEnterHandler)(void * window, int x, int y);

// ImageList_DragShowNolock (0x7E1028): the drag image shown or hidden
// without locking the window; nonzero on success.
int Image_List_Drag_Show_Nolock(int show);
extern int (*DragShowHandler)(int show);

// ImageList_DragMove (0x7E1030): the drag image moved to (x, y); nonzero
// on success.
int Image_List_Drag_Move(int x, int y);
extern int (*DragMoveHandler)(int x, int y);

// ImageList_EndDrag (0x7E1040): the drag ended. Nothing without a handler.
void Image_List_End_Drag();
extern void (*EndDragHandler)();

// ImageList_Destroy (0x7E103C): `images` freed; nonzero on success.
int Image_List_Destroy(void * images);
extern int (*ImageListDestroyHandler)(void * images);

// ChildWindowFromPoint (0x7E1438): the child of `parent` under `point` (in
// `parent`'s client area), `parent` itself when no child is there, null
// when the point is outside it (and without a handler).
void * Child_Window_From_Point(void * parent, Point2D point);
extern void * (*ChildFromPointHandler)(void * parent, Point2D point);

} // namespace Platform
