// The dialogs' tree-view drag (wave 26, w26b13): Drag_Info's windows,
// points and offsets (the lParam's words unsigned; the owner the window
// under the point itself when that is the tree's owner); Begin_Drag's
// refusals and its start (the item in the rectangle's first word, the hot
// spot, capture, image, timer); Drag_Move's query, cursor and image move;
// Drag_Scroll's timer and scroll above and below the tree; End_Drag's end
// with and without the drop. Expected values by hand from the
// disassembly.
// VERIFIES 0x776230
// VERIFIES 0x776320
// VERIFIES 0x776490
// VERIFIES 0x776570
// VERIFIES 0x776670
#include "platform/dragimage.h"
#include "platform/mainwindowshims.h"
#include "platform/mouse.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "runtime/structures.h"
#include "ui/treeviewhelpers.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void * Window(std::intptr_t value)
{
	return reinterpret_cast<void *>(value);
}

void * const Dialog = Window(0xD1A);
void * const Tree = Window(0x7EE);
void * const Under = Window(0xC1D);
void * const UnderOwner = Window(0xA0E);
void * const Item = Window(0x17E);
void * const Images = Window(0x1A6);

struct Sent
{
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;
	TreeView::DragInfo Info; // for the drag's own messages
	bool ItemInRect;         // TVM_GETITEMRECT: the item in the first word
};

std::vector<Sent> Messages;
std::vector<std::string> Log;
void * ChildAnswer = nullptr;
Point2D ChildPoint;
void * ChildParent = nullptr;
std::intptr_t QueryAnswer = 1;
std::intptr_t DropQueryAnswer = 1;

void Install()
{
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam,
								   std::intptr_t lParam) -> std::intptr_t {
		Sent sent{window, message, wParam, lParam, {}, false};
		if (message == TreeView::DropQueryMessage || message == TreeView::DropMessage) {
			sent.Info = *reinterpret_cast<TreeView::DragInfo const *>(wParam);
		}
		if (message == TreeView::GetItemRectMessage) {
			auto * const rect = reinterpret_cast<LTRBStruct *>(lParam);
			void * item = nullptr;
			std::memcpy(&item, rect, sizeof(item));
			sent.ItemInRect = item == Item;
			*rect = LTRBStruct{5, 6, 80, 22};
		}
		Messages.push_back(sent);
		switch (message) {
		case TreeView::DragQueryMessage:
			return QueryAnswer;
		case TreeView::CreateDragImageMessage:
			return reinterpret_cast<std::intptr_t>(Images);
		case TreeView::GetIndentMessage:
			return 19;
		case TreeView::DropQueryMessage:
			return DropQueryAnswer;
		case TreeView::GetNextItemMessage:
			return wParam == 5 ? 0xF1 : static_cast<std::intptr_t>(0xF0 + wParam);
		default:
			return 0;
		}
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		if (index != -8) {
			return 0;
		}
		if (window == Tree) {
			return reinterpret_cast<std::intptr_t>(Dialog);
		}
		if (window == Under) {
			return reinterpret_cast<std::intptr_t>(UnderOwner);
		}
		return 0;
	};
	Platform::ChildFromPointHandler = [](void * parent, Point2D point) {
		ChildParent = parent;
		ChildPoint = point;
		return ChildAnswer;
	};
	Platform::ClientToScreenHandler = [](void * window, Point2D * point) {
		Log.push_back(window == UnderOwner ? "screen in owner" : window == Dialog ? "screen in dialog" : "screen?");
		point->X += 100;
		point->Y += 200;
		return 1;
	};
	Platform::WindowRectHandler = [](void * window, LTRBStruct * rect) {
		if (window == Under) {
			*rect = LTRBStruct{10, 20, 300, 400};
		} else if (window == UnderOwner) {
			*rect = LTRBStruct{1000, 2000, 1300, 2400};
		} else if (window == Dialog) {
			*rect = LTRBStruct{3, 4, 500, 600};
		} else if (window == Tree) {
			*rect = LTRBStruct{0, 100, 200, 300};
		}
		return 1;
	};
	Platform::LoadCursorHandler = [](void * instance, unsigned id) {
		return instance == nullptr ? Window(id) : nullptr;
	};
	Platform::SetCursorHandler = [](void * cursor) -> void * {
		Log.push_back("cursor " + std::to_string(reinterpret_cast<std::intptr_t>(cursor)));
		return nullptr;
	};
	Platform::DragShowHandler = [](int show) {
		Log.push_back("show " + std::to_string(show));
		return 1;
	};
	Platform::DragMoveHandler = [](int x, int y) {
		Log.push_back("move " + std::to_string(x) + " " + std::to_string(y));
		return 1;
	};
	Platform::BeginDragHandler = [](void * images, int index, int x, int y) {
		Log.push_back(std::string("begin ") + (images == Images ? "images " : "? ") + std::to_string(index) + " "
			+ std::to_string(x) + " " + std::to_string(y));
		return 1;
	};
	Platform::DragEnterHandler = [](void * window, int x, int y) {
		Log.push_back(std::string("enter ") + (window == Dialog ? "dialog " : "? ") + std::to_string(x) + " "
			+ std::to_string(y));
		return 1;
	};
	Platform::EndDragHandler = []() { Log.push_back("end"); };
	Platform::ImageListDestroyHandler = [](void * images) {
		Log.push_back(images == Images ? "destroy images" : "destroy ?");
		return 1;
	};
}

void Reset()
{
	Messages.clear();
	Log.clear();
}

std::uintptr_t Param(int x, int y)
{
	return (static_cast<std::uintptr_t>(static_cast<unsigned>(y)) << 16) | static_cast<unsigned>(x);
}

void TestInfo()
{
	Reset();
	TreeView::EditTree = Tree;
	TreeView::DragItem = Item;
	ChildAnswer = Under;
	TreeView::DragInfo const info = TreeView::Drag_Info(Param(0x8005, 40));
	Check("info: the tree's owner asked at the point (unsigned words)", ChildParent == Dialog
		&& ChildPoint.X == 0x8005 && ChildPoint.Y == 40);
	Check("info: under and its owner", info.Under == Under && info.Owner == UnderOwner && Log.size() == 1
		&& Log[0] == "screen in owner");
	Check("info: tree and item", info.Tree == Tree && info.Item == Item);
	Check("info: the points", info.ScreenX == 0x8005 + 100 && info.ScreenY == 240 && info.X == 0x8005 && info.Y == 40);
	Check("info: the offsets from under's corner", info.OffsetX == 0x8005 + 100 - 10 && info.OffsetY == 220);

	Reset();
	ChildAnswer = Dialog; // no child there: the owner itself
	TreeView::DragInfo const self = TreeView::Drag_Info(Param(7, 9));
	Check("info: the owner itself", self.Under == Dialog && self.Owner == Dialog && Log.size() == 1
		&& Log[0] == "screen in dialog" && self.OffsetX == 107 - 3 && self.OffsetY == 209 - 4);
}

TreeView::Notify Notify(std::intptr_t param)
{
	TreeView::Notify notify{};
	notify.New.Handle = Item;
	notify.New.Param = param;
	notify.DragX = 50;
	notify.DragY = 30;
	return notify;
}

void TestBegin()
{
	TreeView::Dragging = false;
	TreeView::DragItem = nullptr;
	TreeView::EditTree = nullptr;
	Platform::Mouse_CaptureWindow = nullptr;
	Platform::Timer_Running = false;
	Reset();
	TreeView::Notify notify = Notify(0);
	Check("begin: lParam 0, nothing", !TreeView::Begin_Drag(Dialog, Tree, &notify) && Messages.empty()
		&& Log.empty());

	notify = Notify(1);
	QueryAnswer = 0;
	Check("begin: the dialog says no", !TreeView::Begin_Drag(Dialog, Tree, &notify) && Messages.size() == 1
		&& Messages[0].Window == Dialog && Messages[0].Message == 0x4C9 && Messages[0].WParam == reinterpret_cast<std::uintptr_t>(Tree)
		&& Messages[0].LParam == reinterpret_cast<std::intptr_t>(Item) && TreeView::DragItem == nullptr);

	Reset();
	QueryAnswer = 1;
	Check("begin: started", TreeView::Begin_Drag(Dialog, Tree, &notify));
	Check("begin: the messages", Messages.size() == 5 && Messages[1].Window == Tree && Messages[1].Message == 0x110B
		&& Messages[1].WParam == 9 && Messages[2].Message == 0x1112 && Messages[2].LParam == reinterpret_cast<std::intptr_t>(Item)
		&& Messages[3].Message == 0x1104 && Messages[3].WParam == 0 && Messages[3].ItemInRect
		&& Messages[4].Message == 0x1106);
	// 50 - 19 - 5, 30 - 6.
	std::vector<std::string> const expected = {"begin images 0 26 24", "enter dialog 0 0"};
	Check("begin: image, hot spot, enter", Log == expected);
	Check("begin: state", TreeView::Dragging && TreeView::DragItem == Item && TreeView::DragImages == Images
		&& TreeView::EditTree == Tree && Platform::Mouse_CaptureWindow == Dialog);
	Check("begin: a 1 ms timer on the dialog", Platform::Timer_Running && Platform::Timer_Window == Dialog
		&& Platform::Timer_ID == 1 && Platform::Timer_Delay == 1);

	Reset();
	notify = Notify(0);
	Check("begin: lParam 0 while dragging answers Dragging", TreeView::Begin_Drag(Dialog, Tree, &notify)
		&& Messages.empty());
}

void TestMove()
{
	ChildAnswer = Under;
	TreeView::Dragging = false;
	Reset();
	Check("move: no drag, false", !TreeView::Drag_Move(Param(3, 4)) && Messages.empty() && Log.empty());

	TreeView::Dragging = true;
	DropQueryAnswer = 1;
	Check("move: a drop allowed", TreeView::Drag_Move(Param(3, 4)));
	Check("move: the query", Messages.size() == 1 && Messages[0].Window == UnderOwner && Messages[0].Message == 0x4C8
		&& Messages[0].LParam == static_cast<std::intptr_t>(Param(3, 4)) && Messages[0].Info.Tree == Tree
		&& Messages[0].Info.ScreenX == 103);
	// The image moved to the screen point less the owner's corner.
	std::vector<std::string> expected = {"show 0", "screen in owner", "cursor 32512", "show 1", "move -897 -1796"};
	Check("move: hidden, arrow, shown, moved", Log == expected);

	Reset();
	DropQueryAnswer = 0;
	Check("move: no drop here", !TreeView::Drag_Move(Param(3, 4)));
	expected = {"show 0", "screen in owner", "cursor 32648", "show 1", "move -897 -1796"};
	Check("move: the slashed circle", Log == expected);
}

void TestScroll()
{
	TreeView::EditTree = Tree;
	TreeView::Dragging = true;
	Platform::Timer_Running = false;
	Platform::Timer_Delay = 0;
	Reset();
	Platform::Cursor_ScreenPosition = Point2D(5, 90);
	TreeView::Drag_Scroll(2);
	Check("scroll: another timer, nothing", Messages.empty() && Log.empty() && !Platform::Timer_Running);
	TreeView::Dragging = false;
	TreeView::Drag_Scroll(1);
	Check("scroll: no drag, nothing", Messages.empty() && Log.empty() && !Platform::Timer_Running);

	TreeView::Dragging = true;
	TreeView::Drag_Scroll(1); // 10 above the top: 500 - 400
	Check("scroll above: the timer", Platform::Timer_Running && Platform::Timer_Window == Dialog
		&& Platform::Timer_ID == 1 && Platform::Timer_Delay == 100);
	Check("scroll above: the previous visible item first", Messages.size() == 3 && Messages[0].Message == 0x110A
		&& Messages[0].WParam == 5 && Messages[1].WParam == 7 && Messages[1].LParam == 0xF1
		&& Messages[2].Message == 0x110B && Messages[2].WParam == 5 && Messages[2].LParam == 0xF7);
	std::vector<std::string> const shown = {"show 0", "show 1"};
	Check("scroll above: the image hidden around it", Log == shown);

	Reset();
	Platform::Cursor_ScreenPosition = Point2D(5, 320); // 20 below: 500 - 800, at least 5
	TreeView::Drag_Scroll(1);
	Check("scroll below: 5 ms, the next visible item", Platform::Timer_Delay == 5 && Messages.size() == 3
		&& Messages[1].WParam == 6 && Messages[2].LParam == 0xF6);

	Reset();
	Platform::Timer_Delay = 0;
	Platform::Cursor_ScreenPosition = Point2D(5, 200); // inside
	TreeView::Drag_Scroll(1);
	Check("scroll inside: nothing", Messages.empty() && Log.empty() && Platform::Timer_Delay == 0);
	Platform::Cursor_ScreenPosition = Point2D(5, 100); // on the top edge: 0
	TreeView::Drag_Scroll(1);
	Check("scroll on the edge: nothing", Messages.empty() && Platform::Timer_Delay == 0);
}

void TestEnd()
{
	ChildAnswer = Under;
	TreeView::Dragging = false;
	Reset();
	Check("end: no drag, false", !TreeView::End_Drag(Param(3, 4)) && Messages.empty() && Log.empty());

	TreeView::Dragging = true;
	TreeView::DragImages = Images;
	TreeView::EditTree = Tree;
	DropQueryAnswer = 1;
	int const releases = Platform::Mouse_CaptureReleases;
	int const kills = Platform::Timer_Kills;
	Check("end: dropped", TreeView::End_Drag(Param(3, 4)));
	std::vector<std::string> const expected = {"show 0", "screen in owner", "cursor 32512", "show 1",
		"move -897 -1796", "end", "destroy images", "screen in owner"};
	Check("end: moved, ended, destroyed", Log == expected);
	Check("end: state", !TreeView::Dragging && TreeView::DragImages == nullptr
		&& Platform::Mouse_CaptureReleases == releases + 1 && Platform::Timer_Kills == kills + 1);
	Check("end: the drop and the highlight cleared", Messages.size() == 3 && Messages[1].Window == UnderOwner
		&& Messages[1].Message == 0x4CA && Messages[1].LParam == static_cast<std::intptr_t>(Param(3, 4))
		&& Messages[1].Info.Under == Under && Messages[2].Window == Tree && Messages[2].Message == 0x110B
		&& Messages[2].WParam == 8 && Messages[2].LParam == 0);

	Reset();
	TreeView::Dragging = true;
	DropQueryAnswer = 0;
	Check("end: refused", TreeView::End_Drag(Param(3, 4)) && Messages.size() == 2 && Messages[0].Message == 0x4C8
		&& Messages[1].Message == 0x110B);
}

} // namespace

int main()
{
	Install();
	TestInfo();
	TestBegin();
	TestMove();
	TestScroll();
	TestEnd();
	TreeView::Dragging = false;
	TreeView::EditTree = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
