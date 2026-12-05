#include "ui/treeviewhelpers.h"

#include "platform/dragimage.h"
#include "platform/mainwindowshims.h"
#include "platform/mouse.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "runtime/fixes.h"
#include "runtime/structures.h"
#include "text/strtrim.h"

#include <cstdint>
#include <cstring>

void * TreeView::EditTree = nullptr;   // 0xB730A0
char * TreeView::EditBuffer = nullptr; // 0xB73080

// gamemd 0x776750 TreeView::Item_Expanding(void *, Notify const *, int, int) (?)
bool TreeView::Item_Expanding(void * tree, Notify const * notify, int collapsed, int expanded)
{
	// Modelling: the fields the mask leaves out are the stack's in the
	// executable; Windows does not read them.
	Item item;
	item.Mask = 0x32; // TVIF_HANDLE | TVIF_IMAGE | TVIF_SELECTEDIMAGE
	item.Handle = notify->New.Handle; // +0x3C
	if constexpr (Fixes::Enabled) {
		// FIX TreeExpandImageGarbage: the executable sends the two images
		// as the stack left them for an action other than 1 or 2; 0 here.
		item.Image = 0;
		item.SelectedImage = 0;
	}
	bool expanding = false;
	if (notify->Action == 1) { // +0x0C, TVE_COLLAPSE
		expanding = false;
		item.Image = collapsed;
		item.SelectedImage = collapsed;
	} else if (notify->Action == 2) { // TVE_EXPAND
		expanding = true;
		item.Image = expanded;
		item.SelectedImage = expanded;
	}
	Platform::Send_Message(tree, SetItemMessage, 0, reinterpret_cast<std::intptr_t>(&item)); // 0x7E14A4
	return expanding;
}

// gamemd 0x7767B0 TreeView::Begin_Label_Edit(void *, char *, unsigned) (?)
void TreeView::Begin_Label_Edit(void * tree, char * buffer, unsigned limit)
{
	void * const edit = reinterpret_cast<void *>(Platform::Send_Message(tree, GetEditControlMessage, 0, 0)); // 0x7E14A4
	if (edit != nullptr) {
		Platform::Send_Message(edit, LimitTextMessage, limit, 0);
		EditBuffer = buffer;
		EditTree = tree;
	}
}

// gamemd 0x7767F0 TreeView::End_Label_Edit(DisplayInfo const *) (?)
int TreeView::End_Label_Edit(DisplayInfo const * info)
{
	char * const text = info->Info.Text; // +0x1C
	if (text == nullptr) {
		return 0;
	}
	strtrim(text); // 0x727CF0
	std::strcpy(EditBuffer, text); // inline (repnz scasb, rep movs): unbounded
	// Modelling: the fields the mask leaves out are the stack's in the
	// executable; Windows does not read them.
	Item item{};
	item.Mask = 1; // TVIF_TEXT
	item.Handle = info->Info.Handle; // +0x10
	item.Text = EditBuffer;
	Platform::Send_Message(EditTree, SetItemMessage, 0, reinterpret_cast<std::intptr_t>(&item)); // 0x7E14A4
	return static_cast<int>(std::strlen(EditBuffer));
}

// ---- The drag (wave 26, w26b13).

bool TreeView::Dragging = false;     // 0xB7309C
void * TreeView::DragItem = nullptr;   // 0xB730A4
void * TreeView::DragImages = nullptr; // 0xB730A8

namespace {

constexpr int OwnerIndex = -8;       // GWL_HWNDPARENT
constexpr unsigned ArrowCursor = 0x7F00; // IDC_ARROW
constexpr unsigned NoCursor = 0x7F88;    // IDC_NO

// The part Drag_Move and End_Drag share (in line in both): the image
// hidden, the owner under the point asked about a drop, the cursor set,
// the image shown again and moved; the owner's answer.
bool Move_Image(std::uintptr_t lParam)
{
	Platform::Image_List_Drag_Show_Nolock(0); // 0x7E1028
	TreeView::DragInfo info = TreeView::Drag_Info(lParam); // 0x776490
	bool const allowed = Platform::Send_Message(info.Owner, TreeView::DropQueryMessage,
		reinterpret_cast<std::uintptr_t>(&info), static_cast<std::intptr_t>(lParam)) != 0; // 0x7E14A4
	Platform::Set_Cursor(Platform::Load_Cursor(nullptr, allowed ? ArrowCursor : NoCursor)); // 0x7E143C, 0x7E1440
	Platform::Image_List_Drag_Show_Nolock(1);
	// Modelling: zeroed; the executable's rectangle is the stack's when
	// GetWindowRect fails.
	LTRBStruct rect{};
	Platform::Get_Window_Rect(info.Owner, &rect); // 0x7E13BC
	Platform::Image_List_Drag_Move(info.ScreenX - rect.Left, info.ScreenY - rect.Top); // 0x7E1030
	return allowed;
}

} // namespace

// gamemd 0x776230 TreeView::Begin_Drag(HWND, HWND, NMTREEVIEWA const *) (?)
bool TreeView::Begin_Drag(void * dialog, void * tree, Notify const * notify)
{
	if (notify->New.Param != 0) { // +0x5C
		if (Platform::Send_Message(dialog, DragQueryMessage, reinterpret_cast<std::uintptr_t>(tree),
				reinterpret_cast<std::intptr_t>(notify->New.Handle)) == 0) { // +0x3C
			return false;
		}
		DragItem = notify->New.Handle;
		Platform::Send_Message(tree, SelectItemMessage, 9, 0); // TVGN_CARET
		DragImages = reinterpret_cast<void *>(Platform::Send_Message(tree, CreateDragImageMessage, 0,
			reinterpret_cast<std::intptr_t>(notify->New.Handle)));
		// TVM_GETITEMRECT reads the item from the rectangle's first word
		// (Modelling: the first two here, a 64-bit handle).
		LTRBStruct rect{};
		void * const item = notify->New.Handle;
		std::memcpy(&rect, &item, sizeof(item) < sizeof(rect) ? sizeof(item) : sizeof(rect));
		Platform::Send_Message(tree, GetItemRectMessage, 0, reinterpret_cast<std::intptr_t>(&rect));
		int const indent = static_cast<int>(Platform::Send_Message(tree, GetIndentMessage, 0, 0));
		int const x = notify->DragX - indent - rect.Left; // +0x60
		int const y = notify->DragY - rect.Top;           // +0x64
		Platform::Mouse_SetCapture(dialog);                   // 0x7E13FC
		Platform::Image_List_Begin_Drag(DragImages, 0, x, y); // 0x7E1038
		Platform::Image_List_Drag_Enter(dialog, 0, 0);        // 0x7E1034
		Platform::Timer_Set(dialog, 1, 1);                    // 0x7E1494
		Dragging = true;
		EditTree = tree;
	}
	return Dragging;
}

// gamemd 0x776320 TreeView::End_Drag(LPARAM) (?)
bool TreeView::End_Drag(std::uintptr_t lParam)
{
	if (!Dragging) {
		return false;
	}
	bool const allowed = Move_Image(lParam);
	Platform::Image_List_End_Drag();          // 0x7E1040
	Platform::Mouse_ReleaseCapture();         // 0x7E13F8
	Platform::Image_List_Destroy(DragImages); // 0x7E103C
	DragImages = nullptr;
	Dragging = false;
	DragInfo drop = Drag_Info(lParam);
	if (allowed) {
		Platform::Send_Message(drop.Owner, DropMessage, reinterpret_cast<std::uintptr_t>(&drop),
			static_cast<std::intptr_t>(lParam));
	}
	Platform::Timer_Kill(drop.Owner, 1);               // 0x7E148C
	Platform::Send_Message(EditTree, SelectItemMessage, 8, 0); // TVGN_DROPHILITE, none
	return true;
}

// gamemd 0x776490 TreeView::Drag_Info(LPARAM) (?)
TreeView::DragInfo TreeView::Drag_Info(std::uintptr_t lParam)
{
	auto const word = static_cast<std::uint32_t>(lParam);
	int const x = static_cast<int>(word & 0xFFFF); // unsigned: no sign
	int const y = static_cast<int>(word >> 16);
	void * const parent = reinterpret_cast<void *>(Platform::Get_Window_Long(EditTree, OwnerIndex)); // 0x7E1474
	void * const under = Platform::Child_Window_From_Point(parent, Point2D(x, y)); // 0x7E1438
	void * owner = reinterpret_cast<void *>(Platform::Get_Window_Long(under, OwnerIndex));
	if (under == reinterpret_cast<void *>(Platform::Get_Window_Long(EditTree, OwnerIndex))) {
		owner = under;
	}
	Point2D screen(x, y);
	Platform::Client_To_Screen(owner, &screen); // 0x7E14B8
	// Modelling: zeroed (the stack's when GetWindowRect fails).
	LTRBStruct rect{};
	Platform::Get_Window_Rect(under, &rect); // 0x7E13BC
	DragInfo info;
	info.Under = under;
	info.Owner = owner;
	info.Tree = EditTree;
	info.Item = DragItem;
	info.ScreenX = screen.X;
	info.ScreenY = screen.Y;
	info.X = x;
	info.Y = y;
	info.OffsetX = screen.X - rect.Left;
	info.OffsetY = screen.Y - rect.Top;
	return info;
}

// gamemd 0x776570 TreeView::Drag_Scroll(unsigned) (?)
void TreeView::Drag_Scroll(unsigned timer)
{
	if (timer != 1 || !Dragging) {
		return;
	}
	Point2D cursor;
	Platform::Get_Cursor_Pos(&cursor); // 0x7E13C0
	LTRBStruct rect{};                 // Modelling: zeroed, as above
	Platform::Get_Window_Rect(EditTree, &rect);
	int const above = rect.Top - cursor.Y;
	int const below = cursor.Y - rect.Bottom;
	int distance = below;
	if (above > below) {
		distance = above;
	}
	if (distance <= 0) {
		return;
	}
	int delay = static_cast<int>(500u - static_cast<unsigned>(distance) * 40u);
	if (delay <= 5) {
		delay = 5;
	}
	Platform::Timer_Set(reinterpret_cast<void *>(Platform::Get_Window_Long(EditTree, OwnerIndex)), 1,
		static_cast<unsigned>(delay)); // 0x7E1494
	std::intptr_t const first = Platform::Send_Message(EditTree, GetNextItemMessage, 5, 0); // TVGN_FIRSTVISIBLE
	std::intptr_t const next = Platform::Send_Message(EditTree, GetNextItemMessage,
		above > 0 ? 7u : 6u, first); // TVGN_PREVIOUSVISIBLE, TVGN_NEXTVISIBLE
	Platform::Image_List_Drag_Show_Nolock(0);
	Platform::Send_Message(EditTree, SelectItemMessage, 5, next); // made the first visible
	Platform::Image_List_Drag_Show_Nolock(1);
}

// gamemd 0x776670 TreeView::Drag_Move(LPARAM) (?)
bool TreeView::Drag_Move(std::uintptr_t lParam)
{
	if (!Dragging) {
		return false;
	}
	return Move_Image(lParam);
}
