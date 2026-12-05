#include "ui/treeviewhelpers.h"

#include "platform/window.h"
#include "runtime/fixes.h"
#include "text/strtrim.h"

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
