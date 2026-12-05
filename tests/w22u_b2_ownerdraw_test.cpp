// VERIFIES 0x603DB0
// VERIFIES 0x603E40
// VERIFIES 0x60CBA0
// VERIFIES 0x60CC00
// VERIFIES 0x603F60
// VERIFIES 0x604060
// VERIFIES 0x6247D0
// VERIFIES 0x624460
// VERIFIES 0x6244E0
// VERIFIES 0x624810
// VERIFIES 0x6248A0
//
// Small owner-draw helpers (wave 22u, fork B2): message 0x4E5 with a flag;
// a dialog entry's TooltipVariant and HasTopPanelAnimation set by window
// (the dictionary lookup inline; nothing for a window not there); the
// dialog's own tooltip (message 0x4E9 with {control, -1, text}) and the
// string table's (GetTooltipStringLabel, then LoadString, empty without a
// label); a list cell's copy and destruction; and the row's cell array
// cleared, grown (twice the count, at least 10, zeroed) and shrunk (half
// the capacity, at least 10, while the count is at most a third). Expected
// values by hand from the disassembly.
#include "platform/dialogcontrol.h"
#include "platform/window.h"
#include "text/stringtable.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "w26d01_unstage.h"

#include <cstdint>
#include <cstdio>
#include <map>
#include <new>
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

using Dict = Dictionary<void *, OwnerDrawDialogElement>;

unsigned Hash(void * const & key)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(key) >> 4);
}

alignas(16) char Windows[16 * 16];

void * Window(int index)
{
	return &Windows[index * 16];
}

Dict::Node Nodes[4];
Dict::Node * Buckets[4];
int NodesUsed = 0;

OwnerDrawDialogElement & Add(void * window)
{
	Dict::Node & node = Nodes[NodesUsed++];
	node.Key = window;
	unsigned const bucket = Hash(window) & 3u;
	node.Next = Buckets[bucket];
	Buckets[bucket] = &node;
	++OwnerDraw::Dialogs.Count;
	return node.Value;
}

std::map<void *, int> ControlIds;

int ControlId(void * window)
{
	auto const found = ControlIds.find(window);
	return found != ControlIds.end() ? found->second : 0;
}

struct Sent
{
	void * Window;
	unsigned Id;
	std::uintptr_t WParam;
	std::intptr_t LParam;
};
std::vector<Sent> Messages;
// What the dialog answers message 0x4E9 with (nothing when null).
char16_t const * DialogTip = nullptr;
void * QueriedControl = nullptr;
int QueriedValue = 0;

std::intptr_t Handler(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	Messages.push_back(Sent{window, message, wParam, lParam});
	if (message == 0x4E9) {
		auto * const query = reinterpret_cast<OwnerDraw::TooltipQuery *>(lParam);
		QueriedControl = query->Control;
		QueriedValue = query->Value;
		if (DialogTip != nullptr) {
			query->Text = WideWstring(DialogTip);
		}
	}
	return 0;
}

bool Is(WideWstring const & text, char16_t const * expected)
{
	return text.Buffer != nullptr && std::u16string(text.Buffer) == expected;
}

void TestMessages()
{
	Messages.clear();
	OwnerDraw::SendFlag4E5(Window(9), true);
	OwnerDraw::SendFlag4E5(Window(9), false);
	Check("4E5: two messages, the flag as lParam", Messages.size() == 2
		&& Messages[0].Window == Window(9) && Messages[0].Id == 0x4E5 && Messages[0].WParam == 0 && Messages[0].LParam == 1
		&& Messages[1].LParam == 0);

	Messages.clear();
	DialogTip = u"Custom";
	WideWstring tip = OwnerDraw::GetDialogTooltip(Window(0), Window(8));
	Check("4E9: the dialog's text", Is(tip, u"Custom"));
	Check("4E9: sent to the dialog, wParam 0, {control, -1}", Messages.size() == 1 && Messages[0].Window == Window(0)
		&& Messages[0].Id == 0x4E9 && Messages[0].WParam == 0 && QueriedControl == Window(8) && QueriedValue == -1);
	DialogTip = nullptr;
	tip = OwnerDraw::GetDialogTooltip(Window(0), Window(8));
	Check("4E9: nothing answered, an empty text", Is(tip, u""));
}

void TestDialogFlags()
{
	Dict & dialogs = OwnerDraw::Dialogs;
	dialogs.Table = Buckets;
	Unstage_Dialogs_At_Exit(); // the staged nodes are not freed at exit
	dialogs.TableSize = 4;
	dialogs.TableBits = 2;
	dialogs.HashFunction = &Hash;

	// Empty dictionary: nothing happens (and nothing crashes).
	OwnerDraw::SetTooltipVariant(Window(0), 5);
	OwnerDraw::EnableTopPanelAnimation(Window(0));

	OwnerDrawDialogElement & first = Add(Window(0));
	OwnerDrawDialogElement & second = Add(Window(4)); // the same bucket, found first
	first.DialogID = 0xE2;
	OwnerDraw::SetTooltipVariant(Window(0), 3);
	Check("variant: set on the entry walked to", first.TooltipVariant() == 3 && second.TooltipVariant() == 0);
	OwnerDraw::SetTooltipVariant(Window(4), -2);
	Check("variant: the other entry", second.TooltipVariant() == -2 && first.TooltipVariant() == 3);
	OwnerDraw::SetTooltipVariant(Window(6), 9);
	Check("variant: a window not there changes none", first.TooltipVariant() == 3 && second.TooltipVariant() == -2);

	OwnerDraw::EnableTopPanelAnimation(Window(0));
	Check("top panel: enabled", first.HasTopPanelAnimation() && !second.HasTopPanelAnimation()
		&& !first.HasButtonAnimation() && !first.HasOpenAnimation());
	OwnerDraw::DisableTopPanelAnimation(Window(0));
	Check("top panel: disabled", !first.HasTopPanelAnimation());
	OwnerDraw::DisableTopPanelAnimation(Window(7));
	OwnerDraw::EnableTopPanelAnimation(Window(7));
	Check("top panel: a window not there", !first.HasTopPanelAnimation() && !second.HasTopPanelAnimation());

	// The string table's tooltip: STT:MainButtonSinglePlayer for the main
	// menu's control 0x683 (whatever LoadString answers for it here), an
	// empty text for a control with no label.
	Platform::DialogControlIdHandler = &ControlId;
	ControlIds[Window(8)] = 0x683;
	ControlIds[Window(9)] = 0x123;
	WideWstring const expected(StringTable::LoadString("STT:MainButtonSinglePlayer", nullptr, "", 0));
	WideWstring const text = OwnerDraw::GetTooltipString(Window(0), Window(8));
	Check("tooltip: the label's text", text.Buffer != nullptr && expected.Buffer != nullptr
		&& std::u16string(text.Buffer) == expected.Buffer);
	Check("tooltip: no label, empty", Is(OwnerDraw::GetTooltipString(Window(0), Window(9)), u""));
	Check("tooltip: a dialog not there, empty", Is(OwnerDraw::GetTooltipString(Window(6), Window(8)), u""));
	Platform::DialogControlIdHandler = nullptr;
}

void TestCells()
{
	NetShare::ListCell const source{7, WideWstring(u"Lab"), WideWstring(u"Txt"), 0x55, nullptr, 9};
	alignas(NetShare::ListCell) unsigned char storage[sizeof(NetShare::ListCell)];
	NetShare::ListCell * const copy = OwnerDraw::Copy_List_Cell(storage, source);
	Check("cell: copy answers the storage", static_cast<void *>(copy) == storage);
	Check("cell: copy of every field", copy->Kind == 7 && Is(copy->Label, u"Lab") && Is(copy->Text, u"Txt")
		&& copy->Label.Buffer != source.Label.Buffer && copy->Color == 0x55 && copy->Image == nullptr && copy->Extra == 9);
	OwnerDraw::Destroy_List_Cell(copy);

	// The array: grown while full.
	OwnerDraw::ListCellArray cells{0, 0, nullptr};
	Check("array: grow an empty array", cells.Grow() && cells.Capacity == 10 && cells.Items != nullptr && cells.Count == 0);
	Check("array: grown block zeroed", cells.Items[9].Kind == 0 && cells.Items[9].Text.Buffer == nullptr
		&& cells.Items[9].Extra == 0);
	Check("array: not full, no growth", !cells.Grow() && cells.Capacity == 10);
	for (int i = 0; i < 10; ++i) {
		OwnerDraw::Copy_List_Cell(&cells.Items[i], source);
		cells.Items[i].Kind = i;
		++cells.Count;
	}
	WideChar * const moved = cells.Items[3].Text.Buffer;
	Check("array: full, grows to twice the count", cells.Grow() && cells.Capacity == 20 && cells.Count == 10);
	Check("array: cells moved bytewise", cells.Items[3].Kind == 3 && cells.Items[3].Text.Buffer == moved
		&& Is(cells.Items[9].Label, u"Lab") && cells.Items[15].Kind == 0 && cells.Items[15].Label.Buffer == nullptr);

	// Shrink: not while Count * 3 is above Capacity (30 > 20).
	Check("array: no shrink with 10 of 20", !cells.Shrink() && cells.Capacity == 20);
	cells.Items[9].~ListCell();
	cells.Items[8].~ListCell();
	cells.Items[7].~ListCell();
	cells.Items[6].~ListCell();
	cells.Count = 6; // 18 <= 20; half 10, below 20
	Check("array: shrinks to half", cells.Shrink() && cells.Capacity == 10 && cells.Count == 6
		&& cells.Items[3].Text.Buffer == moved && cells.Items[5].Kind == 5);
	cells.Count = 3; // 9 <= 10; half 5 -> 10, not below 10
	Check("array: no shrink below 10", !cells.Shrink() && cells.Capacity == 10);
	cells.Count = 6;

	cells.Clear();
	Check("array: cleared", cells.Count == 0 && cells.Capacity == 10);
	::operator delete(static_cast<void *>(cells.Items));
}

} // namespace

int main()
{
	Platform::SendMessageHandler = &Handler;
	TestMessages();
	TestDialogFlags();
	TestCells();
	Platform::SendMessageHandler = nullptr;
	if (failures == 0) {
		std::printf("w22u_b2_ownerdraw: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
