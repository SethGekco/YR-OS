// The tree-view notification helpers (wave 26, w26b12; no caller in the
// executable): TVN_ITEMEXPANDING's images, the start and the end of a label
// edit. Platform::SendMessageHandler records the messages and the item
// structures they carry. Expected values by hand from the disassembly.
// VERIFIES 0x776750
// VERIFIES 0x7767B0
// VERIFIES 0x7767F0
#include "platform/window.h"
#include "runtime/fixes.h"
#include "ui/treeviewhelpers.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct Sent
{
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	unsigned Mask;
	void * Handle;
	int Image;
	int SelectedImage;
	std::string Text;
};

Sent Log[8];
int Sends = 0;
void * EditControl = nullptr;
int TreeA = 0;
int TreeB = 0;
int Edit = 0;

std::intptr_t Record(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (Sends < 8) {
		Sent & sent = Log[Sends];
		sent = Sent{window, message, wParam, 0, nullptr, -1, -1, std::string()};
		if (message == TreeView::SetItemMessage) {
			TreeView::Item const * const item = reinterpret_cast<TreeView::Item const *>(lParam);
			// Only the fields the mask names are read (as Windows does).
			sent.Mask = item->Mask;
			sent.Handle = item->Handle;
			if ((item->Mask & 2u) != 0) {
				sent.Image = item->Image;
			}
			if ((item->Mask & 0x20u) != 0) {
				sent.SelectedImage = item->SelectedImage;
			}
			if ((item->Mask & 1u) != 0) {
				sent.Text = item->Text;
			}
		}
	}
	++Sends;
	if (message == TreeView::GetEditControlMessage) {
		return reinterpret_cast<std::intptr_t>(EditControl);
	}
	return 0;
}

void TestExpanding()
{
	int itemHandle = 0;
	TreeView::Notify notify{};
	notify.New.Handle = &itemHandle;
	notify.Old.Handle = &TreeB; // not read

	// Collapsing: the first image, false.
	Sends = 0;
	notify.Action = 1;
	bool const collapsed = TreeView::Item_Expanding(&TreeA, &notify, 4, 9);
	Check("expanding: collapse answers false", !collapsed && Sends == 1);
	Check("expanding: collapse sets both images to the first", Log[0].Window == &TreeA
		&& Log[0].Message == 0x110D && Log[0].WParam == 0 && Log[0].Mask == 0x32 && Log[0].Handle == &itemHandle
		&& Log[0].Image == 4 && Log[0].SelectedImage == 4);

	// Expanding: the second image, true.
	Sends = 0;
	notify.Action = 2;
	Check("expanding: expand answers true", TreeView::Item_Expanding(&TreeA, &notify, 4, 9) && Sends == 1);
	Check("expanding: expand sets both images to the second", Log[0].Image == 9 && Log[0].SelectedImage == 9
		&& Log[0].Mask == 0x32);

	// Another action: the executable sends the stack's images; under Fixes 0.
	if constexpr (Fixes::Enabled) {
		Sends = 0;
		notify.Action = 3;
		Check("expanding: other action false (FIX)", !TreeView::Item_Expanding(&TreeA, &notify, 4, 9) && Sends == 1);
		Check("expanding: other action images 0 (FIX)", Log[0].Image == 0 && Log[0].SelectedImage == 0);
	}
}

void TestLabelEdit()
{
	char buffer[32];
	std::memset(buffer, 'z', sizeof buffer);

	// No edit control: nothing remembered.
	TreeView::EditTree = nullptr;
	TreeView::EditBuffer = nullptr;
	EditControl = nullptr;
	Sends = 0;
	TreeView::Begin_Label_Edit(&TreeA, buffer, 20);
	Check("begin: no edit control, nothing remembered", Sends == 1 && Log[0].Window == &TreeA
		&& Log[0].Message == 0x110F && TreeView::EditTree == nullptr && TreeView::EditBuffer == nullptr);

	// With one: limited, the tree and the buffer remembered.
	EditControl = &Edit;
	Sends = 0;
	TreeView::Begin_Label_Edit(&TreeB, buffer, 20);
	Check("begin: the edit limited", Sends == 2 && Log[1].Window == &Edit && Log[1].Message == 0xC5
		&& Log[1].WParam == 20);
	Check("begin: tree and buffer remembered", TreeView::EditTree == &TreeB && TreeView::EditBuffer == buffer);

	// A cancelled edit: 0, nothing sent.
	TreeView::DisplayInfo info{};
	int itemHandle = 0;
	info.Info.Handle = &itemHandle;
	info.Info.Text = nullptr;
	Sends = 0;
	Check("end: cancelled answers 0", TreeView::End_Label_Edit(&info) == 0 && Sends == 0 && buffer[0] == 'z');

	// An edit: trimmed in place, copied, set on the remembered tree.
	char text[] = "  New name \t";
	info.Info.Text = text;
	Sends = 0;
	int const length = TreeView::End_Label_Edit(&info);
	Check("end: the trimmed length", length == 8);
	Check("end: trimmed in place and copied", std::string(text) == "New name" && std::string(buffer) == "New name"
		&& buffer[9] == 'z');
	Check("end: the item's text set on the remembered tree", Sends == 1 && Log[0].Window == &TreeB
		&& Log[0].Message == 0x110D && Log[0].Mask == 1 && Log[0].Handle == &itemHandle && Log[0].Text == "New name");
}

} // namespace

int main()
{
	Platform::SendMessageHandler = Record;
	TestExpanding();
	TestLabelEdit();
	Platform::SendMessageHandler = nullptr;
	TreeView::EditTree = nullptr;
	TreeView::EditBuffer = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
