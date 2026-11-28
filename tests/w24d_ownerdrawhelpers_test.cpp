// The subclassed controls' helpers (wave 24d, dialogs): the tab order,
// DefaultHandler's message table (its key, hash, Remove, Expand, KeyHash
// and shrink), a static's animation step, the edit's text, the scroll
// arrows, the unchecked copy of a dialog element, the small arrays, a
// list row's copy, a dialog node's deleting destructor and a rectangle's
// inset. Expected values by hand from the pseudocode and the disassembly.
// VERIFIES 0x600C70
// VERIFIES 0x600670
// VERIFIES 0x600680
// VERIFIES 0x625090
// VERIFIES 0x6252F0
// VERIFIES 0x625390
// VERIFIES 0x6258E0
// VERIFIES 0x6033F0
// VERIFIES 0x6149B0
// VERIFIES 0x620720
// VERIFIES 0x623730
// VERIFIES 0x6253B0
// VERIFIES 0x625440
// VERIFIES 0x6254D0
// VERIFIES 0x625990
// VERIFIES 0x625A20
// VERIFIES 0x6255F0
// VERIFIES 0x625560
// VERIFIES 0x72AA10
#include "ui/ownerdraw.h"

#include "graphics/surface.h"
#include "platform/dialogcontrol.h"
#include "platform/ime.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "runtime/wstring.h"
#include "ui/dialogshims.h"
#include "ui/netshare.h"
#include "ui/pcx.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace {

// The blocks freed while Counting is set (the global operator delete is
// replaced below; operator new is the library's, malloc).
bool Counting = false;
void * FreedBlocks[32];
int FreedCount = 0;

void Note_Free(void * block)
{
	if (Counting && block != nullptr && FreedCount < 32) {
		FreedBlocks[FreedCount++] = block;
	}
}

bool Was_Freed(void const * block)
{
	for (int i = 0; i < FreedCount; ++i) {
		if (FreedBlocks[i] == block) {
			return true;
		}
	}
	return false;
}

} // namespace

void operator delete(void * block) noexcept
{
	Note_Free(block);
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	Note_Free(block);
	std::free(block);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void * Window(std::uintptr_t value)
{
	return reinterpret_cast<void *>(value);
}

bool Same(WideChar const * text, char16_t const * expected)
{
	return text != nullptr && std::u16string(reinterpret_cast<char16_t const *>(text)) == expected;
}

// ---- 0x600C70.

std::vector<std::intptr_t> TabCalls;
std::vector<void *> Focused;
void * NextAnswer = nullptr;

void TestFocus()
{
	Platform::ParentHandler = [](void * window) { return Window(reinterpret_cast<std::uintptr_t>(window) + 0x100); };
	Platform::NextDialogTabItemHandler = [](void * dialog, void * control, int previous) {
		TabCalls.push_back(reinterpret_cast<std::intptr_t>(dialog));
		TabCalls.push_back(reinterpret_cast<std::intptr_t>(control));
		TabCalls.push_back(previous);
		return NextAnswer;
	};
	Platform::FocusHandler = [](void * window) -> void * {
		Focused.push_back(window);
		return nullptr;
	};
	NextAnswer = Window(0x22);
	Check("focus: another control, true", OwnerDraw::Focus_Next_Tab_Item(Window(0x11), true));
	Check("focus: the parent, the control, previous 1", TabCalls == std::vector<std::intptr_t>{0x111, 0x11, 1});
	Check("focus: the next one focused", Focused == std::vector<void *>{Window(0x22)});
	TabCalls.clear();
	Focused.clear();
	NextAnswer = Window(0x11);
	Check("focus: itself, false", !OwnerDraw::Focus_Next_Tab_Item(Window(0x11), false));
	Check("focus: previous 0", TabCalls.size() == 3 && TabCalls[2] == 0);
	Check("focus: nothing focused", Focused.empty());
	Platform::ParentHandler = nullptr;
	Platform::NextDialogTabItemHandler = nullptr;
	Platform::FocusHandler = nullptr;
}

// ---- 0x600670, 0x600680 and the table's members.

void TestMessageTable()
{
	using OwnerDraw::MessageKey;
	MessageKey const a{3, Window(0x10)};
	Check("key hash: window times message", OwnerDraw::Hash_Message_Key(a) == 0x30);
	MessageKey const b{0x201, Window(0x123456)};
	Check("key hash: 32-bit product", OwnerDraw::Hash_Message_Key(b) == static_cast<unsigned>(0x123456u * 0x201u));
	Check("key ==: both", a == MessageKey{3, Window(0x10)});
	Check("key ==: another message", !(a == MessageKey{4, Window(0x10)}));
	Check("key ==: another window", !(a == MessageKey{3, Window(0x11)}));

	// 8 buckets (TableBits 3); MinTableSize lowered to 2 so the table may
	// shrink.
	Dictionary<MessageKey, bool> table(8, &OwnerDraw::Hash_Message_Key);
	table.MinTableSize = 2;
	Check("key hash: masked to the table", table.KeyHash(MessageKey{3, Window(0x7)}) == (21u & 7u));
	table.Insert(MessageKey{1, Window(1)}, true);  // bucket 1
	table.Insert(MessageKey{1, Window(9)}, false); // bucket 1, at the head
	table.Insert(MessageKey{2, Window(1)}, true);  // bucket 2
	Check("insert: three", table.Count == 3);
	bool value = true;
	Check("remove: a missing key", !table.Remove(MessageKey{5, Window(1)}, &value) && value && table.Count == 3);
	// The load before the removal, (3 - 1) / 8 = 0.25, is above 0.2: no
	// shrink.
	Check("remove: the second of its bucket", table.Remove(MessageKey{1, Window(1)}, &value) && value);
	Check("remove: count", table.Count == 2 && table.TableSize == 8);
	// (2 - 1) / 8 = 0.125: halved to 4 buckets.
	Check("remove: the head", table.Remove(MessageKey{1, Window(9)}, &value) && !value);
	Check("remove: shrunk", table.Count == 1 && table.TableSize == 4 && table.TableBits == 2);
	Check("remove: the rest found", table.Find(MessageKey{2, Window(1)}) != nullptr);
	// A key that is not there but whose bucket is empty answers false at
	// once.
	Check("remove: an empty bucket, false", !table.Remove(MessageKey{7, Window(3)}, &value) && table.TableSize == 4);
	// Quirk kept: a key that is not there, its bucket not empty, still
	// shrinks a light table ({2, 5} shares the bucket of {2, 1}).
	Check("remove: missing, false", !table.Remove(MessageKey{2, Window(5)}, &value));
	Check("remove: shrunk anyway", table.TableSize == 2 && table.TableBits == 1);
	// Expand: 2 keys in 2 buckets reach 0.8.
	table.Insert(MessageKey{3, Window(1)}, true);
	Check("expand: doubled", table.TableSize == 4 && table.TableBits == 2 && table.Count == 2);
	table.KeepSize = true;
	table.Expand();
	Check("expand: KeepSize, nothing", table.TableSize == 4);
	table.KeepSize = false;
	table.Expand();
	Check("expand: doubled again", table.TableSize == 8 && table.Find(MessageKey{3, Window(1)}) != nullptr
		&& table.Find(MessageKey{2, Window(1)}) != nullptr);
	// 0x6258E0: halves while above MinTableSize and not KeepSize.
	OwnerDraw::Shrink_Message_Keys(table);
	Check("shrink: halved", table.TableSize == 4 && table.Find(MessageKey{3, Window(1)}) != nullptr);
	table.KeepSize = true;
	OwnerDraw::Shrink_Message_Keys(table);
	Check("shrink: KeepSize, nothing", table.TableSize == 4);
	table.KeepSize = false;
	table.MinTableSize = 4;
	OwnerDraw::Shrink_Message_Keys(table);
	Check("shrink: at MinTableSize, nothing", table.TableSize == 4);
	table.Remove(MessageKey{3, Window(1)}, &value);
	table.Remove(MessageKey{2, Window(1)}, &value);
	::operator delete(table.Table);
}

// ---- 0x6033F0.

void TestAnimationInterval()
{
	Platform::DialogControlIdHandler = [](void * window) {
		return static_cast<int>(reinterpret_cast<std::uintptr_t>(window) - 0x10000);
	};
	void * const dialog = Window(0x5000);
	auto interval = [dialog](int dialogId, int id) {
		OwnerDraw::Dialogs.Find(dialog)->DialogID = dialogId;
		return OwnerDraw::Static_Animation_Interval(dialog, Window(0x10000 + static_cast<unsigned>(id)));
	};
	Check("interval: no entry, 0", OwnerDraw::Static_Animation_Interval(dialog, Window(0x1071C)) == 0);
	OwnerDraw::Dialogs.Insert(dialog, OwnerDrawDialogElement{});
	Check("interval: 0x94 0x71C", interval(0x94, 0x71C) == 100);
	Check("interval: 0x94 0x6EA", interval(0x94, 0x6EA) == 100);
	Check("interval: 0x94 0x6EB", interval(0x94, 0x6EB) == 100);
	Check("interval: 0x94 0x6EC", interval(0x94, 0x6EC) == 100);
	Check("interval: 0x94 another", interval(0x94, 0x6ED) == 0);
	Check("interval: 0xD8 0x71C", interval(0xD8, 0x71C) == 100);
	Check("interval: 0x2BC 0x71C", interval(0x2BC, 0x71C) == 100);
	Check("interval: 0xBC6 0x71C", interval(0xBC6, 0x71C) == 100);
	Check("interval: 0xD8 0x72B", interval(0xD8, 0x72B) == 0);
	Check("interval: 0x103 0x72B", interval(0x103, 0x72B) == 100);
	Check("interval: 0x103 0x71C", interval(0x103, 0x71C) == 0);
	Check("interval: 0xBC7 0x72B", interval(0xBC7, 0x72B) == 100);
	Check("interval: 0xBC7 0x71C", interval(0xBC7, 0x71C) == 100);
	Check("interval: 0xC4 0x7A9", interval(0xC4, 0x7A9) == 0x32);
	Check("interval: 0xC4 0x71C", interval(0xC4, 0x71C) == 0);
	Check("interval: 0xBB 0x7A9", interval(0xBB, 0x7A9) == 0);
	OwnerDrawDialogElement gone;
	OwnerDraw::Dialogs.Remove(dialog, &gone);
	Platform::DialogControlIdHandler = nullptr;
}

// ---- 0x6149B0.

std::string EditText;
unsigned Selection = 0;
std::vector<unsigned> EditCalls;

void TestEditText()
{
	void * const edit = Window(0x7000);
	OwnerDraw::DialogProcs.Insert(edit, 0x1234);
	Platform::CallWindowProcHandler = [](std::uintptr_t procedure, void *, unsigned message, std::uintptr_t wParam,
										  std::intptr_t lParam) -> std::intptr_t {
		EditCalls.push_back(static_cast<unsigned>(procedure));
		EditCalls.push_back(message);
		if (message == 0xD) {
			Check("edit: 0x400 bytes asked", wParam == 0x400);
			std::strcpy(reinterpret_cast<char *>(lParam), EditText.c_str());
		}
		return message == 0xB0 ? static_cast<std::intptr_t>(Selection) : 0;
	};
	WideChar out[32];
	int caret = -1;
	EditText = "ab\r\ncd\n";
	Selection = (5u << 16) | 2u;
	Check("edit: CR and LF out, CR LF at the end", OwnerDraw::Edit_Text(edit, out, 32, &caret) == 6 && Same(out, u"abcd\r\n"));
	Check("edit: the caret the selection's end", caret == 5);
	Check("edit: its own procedure, WM_GETTEXT then EM_GETSEL", EditCalls == std::vector<unsigned>{0x1234, 0xD, 0x1234, 0xB0});
	EditCalls.clear();
	EditText = "plain";
	Check("edit: no CR or LF, as it is", OwnerDraw::Edit_Text(edit, out, 32, nullptr) == 5 && Same(out, u"plain"));
	Check("edit: no caret, no EM_GETSEL", EditCalls == std::vector<unsigned>{0x1234, 0xD});
	EditText = "abcdef";
	Selection = 9u << 16;
	caret = -1;
	Check("edit: cut to the size, the last unit cleared", OwnerDraw::Edit_Text(edit, out, 4, &caret) == 3 && Same(out, u"abc"));
	Check("edit: the caret at most the text", caret == 6);
	EditCalls.clear();
	Check("edit: no procedure, 0", OwnerDraw::Edit_Text(Window(0x7001), out, 32, nullptr) == 6 && EditCalls[0] == 0);
	std::uintptr_t gone = 0;
	OwnerDraw::DialogProcs.Remove(edit, &gone);
	Platform::CallWindowProcHandler = nullptr;
}

// ---- 0x620720.

struct Canvas : Surface
{
	Canvas() : Surface(64, 64) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool unknown1,
		bool unknown2) override
	{
		To = *toRect;
		From = *fromRect;
		Source = source;
		Flags = (unknown1 ? 2 : 0) | (unknown2 ? 1 : 0);
		++Copies;
		return true;
	}
	RectangleStruct To{};
	RectangleStruct From{};
	Surface * Source = nullptr;
	int Flags = -1;
	int Copies = 0;
};

void TestScrollArrow()
{
	BSurface up(5, 3);
	BSurface down(7, 4);
	PCX::Entry entry;
	entry.Surface = &up;
	PCX::Instance.Pictures.Insert(Wstring("guparrowp.pcx"), entry);
	entry.Surface = &down;
	PCX::Instance.Pictures.Insert(Wstring("dnarrowr.pcx"), entry);
	Canvas canvas;
	RectangleStruct const rect{10, 20, 99, 99};
	OwnerDraw::Draw_Scroll_Arrow(&canvas, &rect, true, true, true);
	Check("arrow: guparrowp.pcx copied", canvas.Copies == 1 && canvas.Source == &up);
	Check("arrow: at the corner with the picture's size", canvas.To.X == 10 && canvas.To.Y == 20
		&& canvas.To.Width == 5 && canvas.To.Height == 3);
	Check("arrow: the whole picture", canvas.From.X == 0 && canvas.From.Y == 0 && canvas.From.Width == 5
		&& canvas.From.Height == 3);
	Check("arrow: 0 and 1", canvas.Flags == 1);
	OwnerDraw::Draw_Scroll_Arrow(&canvas, &rect, false, false, false);
	Check("arrow: dnarrowr.pcx without its g", canvas.Copies == 2 && canvas.Source == &down && canvas.To.Width == 7);
	OwnerDraw::Draw_Scroll_Arrow(&canvas, &rect, false, true, true);
	Check("arrow: no picture, nothing", canvas.Copies == 2);
	OwnerDraw::Draw_Scroll_Arrow(nullptr, &rect, true, true, true);
	PCX::Entry gone;
	PCX::Instance.Pictures.Remove(Wstring("guparrowp.pcx"), &gone);
	PCX::Instance.Pictures.Remove(Wstring("dnarrowr.pcx"), &gone);
}

// ---- 0x623730.

void TestAssign()
{
	OwnerDrawDialogElement from;
	from.DialogID = 0x113;
	from.ControlType = 3;
	from.SetTextBuffer(u"hi");
	WideChar text[] = u"node";
	OwnerDrawDialogElement::ListNode node{nullptr, 5, text, 7};
	from.CopyList(&node);
	OwnerDrawDialogElement to;
	WideWstring * const edit = to.NewEditText;
	to.SetTextBuffer(u"old");
	to.Assign_Unchecked(from);
	Check("assign: the bytes copied", to.DialogID == 0x113 && to.ControlType == 3);
	Check("assign: its own copy of the text", to.TextBuffer != from.TextBuffer && Same(to.TextBuffer, u"hi"));
	Check("assign: its own list", to.List != nullptr && to.List != from.List && to.List->Value == 5
		&& to.List->Data == 7 && Same(to.List->Text, u"node") && to.List->Next == nullptr);
	Check("assign: its own edit text kept", to.NewEditText == edit);
	OwnerDrawDialogElement empty;
	to.Assign_Unchecked(empty);
	Check("assign: no text, none", to.TextBuffer == nullptr && to.List == nullptr && to.NewEditText == edit);
}

// ---- The arrays.

void TestArrays()
{
	OwnerDraw::CountedArray<int> ints{0, 0, nullptr};
	Check("int grow: from nothing, 10", ints.Grow() && ints.Capacity == 10 && ints.Items != nullptr && ints.Items[9] == 0);
	Check("int grow: room left, false", !ints.Grow() && ints.Capacity == 10);
	for (int i = 0; i < 10; ++i) {
		ints.Items[i] = i + 1;
	}
	ints.Count = 10;
	Check("int grow: full, twice the count", ints.Grow() && ints.Capacity == 20 && ints.Items[9] == 10 && ints.Items[10] == 0
		&& ints.Items[19] == 0);
	ints.Count = 7;
	Check("int shrink: 21 above 20, false", !ints.Shrink() && ints.Capacity == 20);
	ints.Count = 2;
	Check("int shrink: halved", ints.Shrink() && ints.Capacity == 10 && ints.Items[0] == 1 && ints.Items[1] == 2);
	Check("int shrink: 10 is not below 10, false", !ints.Shrink() && ints.Capacity == 10);
	::operator delete(ints.Items);
	ints.Items = nullptr;
	ints.Count = 0;
	ints.Capacity = 0;

	OwnerDraw::CountedArray<void *> windows{0, 0, nullptr};
	Check("window grow: 10", windows.Grow() && windows.Capacity == 10 && windows.Items[0] == nullptr);
	windows.Items[0] = Window(0x42);
	windows.Count = 10;
	Check("window grow: 20, kept", windows.Grow() && windows.Capacity == 20 && windows.Items[0] == Window(0x42));
	::operator delete(windows.Items);

	OwnerDraw::CountedArray<OwnerDraw::ListRow> rows{0, 0, nullptr};
	Check("row grow: 10 zeroed", rows.Grow() && rows.Capacity == 10 && rows.Items[3].Item == 0 && rows.Items[3].Cells.Items == nullptr);
	rows.Items[0].Item = 9;
	rows.Count = 10;
	Check("row grow: 20", rows.Grow() && rows.Capacity == 20 && rows.Items[0].Item == 9);
	rows.Count = 1;
	Check("row shrink: 10", rows.Shrink() && rows.Capacity == 10 && rows.Items[0].Item == 9);
	rows.Count = 4;
	rows.Capacity = 11;
	Check("row shrink: 12 above 11, false", !rows.Shrink());
	::operator delete(rows.Items);
}

// ---- 0x6255F0.

void TestCopyRow()
{
	NetShare::ListCell first{1, WideWstring(u"label"), WideWstring(u"one"), 0x1F, nullptr, 4};
	NetShare::ListCell second{2, WideWstring(), WideWstring(u"two"), -1, nullptr, -1};
	OwnerDraw::ListRow row{3, 4, {0, 0, nullptr}};
	row.Cells.Grow();
	OwnerDraw::Copy_List_Cell(row.Cells.Items + 0, first);
	OwnerDraw::Copy_List_Cell(row.Cells.Items + 1, second);
	row.Cells.Count = 2;
	alignas(OwnerDraw::ListRow) unsigned char storage[sizeof(OwnerDraw::ListRow)];
	std::memset(storage, 0xCD, sizeof storage);
	OwnerDraw::ListRow * const copy = OwnerDraw::Copy_List_Row(storage, row);
	Check("row copy: the storage answered", static_cast<void *>(copy) == storage);
	Check("row copy: item and data", copy->Item == 3 && copy->Data == 4);
	Check("row copy: two cells in a block of 10", copy->Cells.Count == 2 && copy->Cells.Capacity == 10
		&& copy->Cells.Items != row.Cells.Items);
	NetShare::ListCell const & a = copy->Cells.Items[0];
	NetShare::ListCell const & b = copy->Cells.Items[1];
	Check("row copy: the first cell", a.Kind == 1 && a.Label == u"label" && a.Text == u"one" && a.Color == 0x1F && a.Extra == 4);
	Check("row copy: the second cell", b.Kind == 2 && b.Text == u"two" && b.Color == -1 && b.Extra == -1);
	copy->Cells.Clear();
	::operator delete(copy->Cells.Items);
	OwnerDraw::ListRow empty{8, 9, {0, 0, nullptr}};
	std::memset(storage, 0xCD, sizeof storage);
	OwnerDraw::ListRow * const none = OwnerDraw::Copy_List_Row(storage, empty);
	Check("row copy: no cells, no block", none->Item == 8 && none->Data == 9 && none->Cells.Count == 0
		&& none->Cells.Capacity == 0 && none->Cells.Items == nullptr);
	row.Cells.Clear();
	::operator delete(row.Cells.Items);
}

// ---- 0x625560.

void TestDeleteNode()
{
	using Node = Dictionary<void *, OwnerDrawDialogElement>::Node;
	void * const block = ::operator new(sizeof(Node));
	Node * const node = new (block) Node;
	node->Value.SetTextBuffer(u"text");
	WideChar text[] = u"x";
	OwnerDrawDialogElement::ListNode item{nullptr, 1, text, 2};
	node->Value.CopyList(&item);
	void * const buffer = node->Value.TextBuffer;
	void * const list = node->Value.List;
	void * const edit = node->Value.NewEditText;
	Counting = true;
	FreedCount = 0;
	OwnerDraw::Delete_Dialog_Node(node, 0);
	Counting = false;
	Check("node: its text freed", Was_Freed(buffer));
	Check("node: its list freed", Was_Freed(list));
	Check("node: its edit text freed", edit == nullptr || Was_Freed(edit));
	Check("node: flags 0, the node kept", !Was_Freed(block));
	::operator delete(block);
	Node * const freed = new Node;
	freed->Value.SetTextBuffer(u"y");
	Counting = true;
	FreedCount = 0;
	OwnerDraw::Delete_Dialog_Node(freed, 1);
	Counting = false;
	Check("node: flags 1, the node freed", Was_Freed(freed));
}

// ---- 0x72AA10.

void TestInset()
{
	RectangleStruct rect{10, 20, 100, 50};
	OwnerDraw::Inset_Rect(&rect, 3, 4);
	Check("inset: in by 3 and 4", rect.X == 13 && rect.Y == 24 && rect.Width == 94 && rect.Height == 42);
	OwnerDraw::Inset_Rect(&rect, -1, 0);
	Check("inset: out by 1", rect.X == 12 && rect.Y == 24 && rect.Width == 96 && rect.Height == 42);
}

} // namespace

int main()
{
	TestFocus();
	TestMessageTable();
	TestAnimationInterval();
	TestEditText();
	TestScrollArrow();
	TestAssign();
	TestArrays();
	TestCopyRow();
	TestDeleteNode();
	TestInset();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
