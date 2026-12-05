#pragma once

#include <cstdint>

// Helpers for a tree-view control in a dialog (wave 26, w26b12): the
// notifications a dialog procedure hands on (TVN_ITEMEXPANDING, label
// editing, dragging; the drag code 0x776230 to 0x776670 since w26b13). No
// caller in the executable reaches them; they sit before UI::Help_Popup.
// Named by behavior. The structures are the Windows ones by field (the
// build is 64-bit: never by the executable's offsets).
namespace TreeView {

// TVITEMA (0x28 bytes in the executable).
struct Item
{
	unsigned Mask;         // +0x00  TVIF_*
	void * Handle;         // +0x04  the item (HTREEITEM)
	unsigned State;        // +0x08
	unsigned StateMask;    // +0x0C
	char * Text;           // +0x10
	int TextMax;           // +0x14
	int Image;             // +0x18
	int SelectedImage;     // +0x1C
	int Children;          // +0x20
	std::intptr_t Param;   // +0x24
};

// NMTREEVIEWA: the header (window, id, code), the action, the old and the
// new item and the drag point.
struct Notify
{
	void * From;           // +0x00
	std::uintptr_t Id;     // +0x04
	int Code;              // +0x08
	unsigned Action;       // +0x0C  TVE_COLLAPSE 1, TVE_EXPAND 2
	Item Old;              // +0x10
	Item New;              // +0x38
	int DragX;             // +0x60
	int DragY;             // +0x64
};

// NMTVDISPINFOA: the header and the item.
struct DisplayInfo
{
	void * From;           // +0x00
	std::uintptr_t Id;     // +0x04
	int Code;              // +0x08
	Item Info;             // +0x0C
};

// The messages these send (commctrl.h).
constexpr unsigned SetItemMessage = 0x110D;        // TVM_SETITEMA
constexpr unsigned GetEditControlMessage = 0x110F; // TVM_GETEDITCONTROL
constexpr unsigned LimitTextMessage = 0xC5;        // EM_LIMITTEXT

// (?) The tree being edited (0xB730A0, shared with the drag code) and the
// buffer the edited label goes to (0xB73080). Named by behavior.
extern void * EditTree;   // 0xB730A0
extern char * EditBuffer; // 0xB73080

// (?) TVN_ITEMEXPANDING (0x776750, `tree` ECX, `notify` EDX, two stack
// words): the expanding item's two images (TVM_SETITEMA, mask 0x32:
// handle, image, selected image) become `collapsed` when it collapses
// (action 1, answer false) or `expanded` when it expands (action 2,
// answer true). For any other action the images are sent as the stack
// left them (quirk kept; FIX TreeExpandImageGarbage sends 0) and the
// answer is false.
bool Item_Expanding(void * tree, Notify const * notify, int collapsed, int expanded);

// (?) TVN_BEGINLABELEDIT (0x7767B0, `tree` ECX, `buffer` EDX, one stack
// word): the tree's edit control (TVM_GETEDITCONTROL), when there is one,
// limited to `limit` characters (EM_LIMITTEXT); then the tree and the
// buffer are remembered for the end of the edit. Nothing when there is
// no edit control.
void Begin_Label_Edit(void * tree, char * buffer, unsigned limit);

// (?) TVN_ENDLABELEDIT (0x7767F0, `info` ECX): a cancelled edit (no
// text) answers 0. Otherwise the text is trimmed in place (strtrim) and
// copied to the remembered buffer (unbounded, as strcpy), the remembered
// tree's item takes that text (TVM_SETITEMA, mask 1) and the answer is
// the buffer's length.
int End_Label_Edit(DisplayInfo const * info);

// ---- The drag (wave 26, w26b13). The tree being dragged from is EditTree.

// The messages the drag sends (commctrl.h, and three of the owner's own).
constexpr unsigned GetNextItemMessage = 0x110A;    // TVM_GETNEXTITEM
constexpr unsigned SelectItemMessage = 0x110B;     // TVM_SELECTITEM
constexpr unsigned GetItemRectMessage = 0x1104;    // TVM_GETITEMRECT
constexpr unsigned GetIndentMessage = 0x1106;      // TVM_GETINDENT
constexpr unsigned CreateDragImageMessage = 0x1112; // TVM_CREATEDRAGIMAGE
constexpr unsigned DropQueryMessage = 0x4C8;       // WM_USER + 200: may it drop here?
constexpr unsigned DragQueryMessage = 0x4C9;       // WM_USER + 201: may this item be dragged?
constexpr unsigned DropMessage = 0x4CA;            // WM_USER + 202: dropped

// (?) Whether a drag runs (0xB7309C), the item dragged (0xB730A4) and its
// drag image list (0xB730A8, an HIMAGELIST). Named by behavior.
extern bool Dragging;     // 0xB7309C
extern void * DragItem;   // 0xB730A4
extern void * DragImages; // 0xB730A8

// (?) Where a drag is (ten words, what Drag_Info answers and the owner's
// messages get the address of): the window under the point (Under), the
// window it is measured in (Owner: Under's owner, or Under itself when it
// is the tree's owner), the tree, the item, the point on the screen
// (ClientToScreen in Owner), the point as given and the screen point
// less Under's window corner. Named by behavior.
struct DragInfo
{
	void * Under;  // +0x00
	void * Owner;  // +0x04
	void * Tree;   // +0x08
	void * Item;   // +0x0C
	int ScreenX;   // +0x10
	int ScreenY;   // +0x14
	int X;         // +0x18
	int Y;         // +0x1C
	int OffsetX;   // +0x20
	int OffsetY;   // +0x24
};

// (?) TVN_BEGINDRAG (0x776230, `dialog` ECX, `tree` EDX, `notify` on the
// stack): for an item with a nonzero lParam, when the dialog agrees
// (DragQueryMessage, the tree and the item; 0: false), the item is
// remembered and selected (TVGN_CARET), its drag image made, its rectangle
// (the text's, TVM_GETITEMRECT 0) and the tree's indent read; the dialog
// captures the mouse, the drag starts with the hot spot (DragX - indent -
// left, DragY - top), enters the dialog at (0, 0), a 1 ms timer 1 runs on
// the dialog, Dragging is set and the tree remembered. Answers Dragging
// (as it was, for an item with lParam 0). Named by behavior.
bool Begin_Drag(void * dialog, void * tree, Notify const * notify);

// (?) WM_LBUTTONUP while dragging (0x776320, `lParam` ECX: x in the low
// word, y in the high, both unsigned): the move done as Drag_Move does
// it, then the drag ended (ImageList_EndDrag), the capture released, the
// image list destroyed and forgotten, Dragging cleared; with the drop
// allowed the owner under the point (Drag_Info again) gets DropMessage;
// that owner's timer 1 is killed and the tree's drop highlight cleared
// (TVGN_DROPHILITE, null). True; false when no drag runs. Named by
// behavior.
bool End_Drag(std::uintptr_t lParam);

// (?) Where the drag is (0x776490, `lParam` ECX, the answer by a hidden
// pointer): the child of the tree's owner (GetWindowLongA GWL_HWNDPARENT)
// under the point (ChildWindowFromPoint), see DragInfo. Named by behavior.
DragInfo Drag_Info(std::uintptr_t lParam);

// (?) WM_TIMER while dragging (0x776570, the timer id in ECX): for timer
// 1 with the cursor above the tree's window rectangle or below it, by
// `d` pixels (the larger of the two distances, at least 1), the timer is
// set again on the tree's owner to 500 - 40 d milliseconds (at least 5)
// and the tree scrolled one item (the first visible item's previous one
// above, its next one below, made the first visible with the drag image
// hidden). Nothing otherwise. Named by behavior.
void Drag_Scroll(unsigned timer);

// (?) WM_MOUSEMOVE while dragging (0x776670, `lParam` ECX): the drag
// image hidden, the owner under the point asked whether a drop may happen
// there (DropQueryMessage with the DragInfo and lParam), the cursor the
// arrow (yes) or the slashed circle (no), the image shown again and moved
// to the screen point less the owner's window corner. Answers the owner's
// yes; false when no drag runs. Named by behavior.
bool Drag_Move(std::uintptr_t lParam);

} // namespace TreeView
