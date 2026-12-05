#pragma once

#include <cstdint>

// Helpers for a tree-view control in a dialog (wave 26, w26b12): the
// notifications a dialog procedure hands on (TVN_ITEMEXPANDING, label
// editing). No caller in the executable reaches them; they sit between the
// tree drag code (0x776230 on, not converted) and UI::Help_Popup.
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

} // namespace TreeView
