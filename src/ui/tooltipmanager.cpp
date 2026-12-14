#include "ui/tooltipmanager.h"

ToolTipManager * ToolTipManager::GameInstance = nullptr; // 0x887368

// gamemd 0x724520 ToolTipManager::SetTimerDelay(int milliseconds)
void ToolTipManager::SetTimerDelay(int milliseconds)
{
	ToolTipDelay = milliseconds;
}

// gamemd 0x724530 ToolTipManager::SaveTimerDelay()
void ToolTipManager::SaveTimerDelay()
{
	LastToolTipDelay = ToolTipDelay;
}

// gamemd 0x724540 ToolTipManager::RestoreTimeDelay()
void ToolTipManager::RestoreTimeDelay()
{
	ToolTipDelay = LastToolTipDelay;
}

// gamemd 0x724C00 ToolTipManager::IsToolTipShowing() const
bool ToolTipManager::IsToolTipShowing() const
{
	return CurrentToolTip != nullptr;
}

// gamemd 0x724510 ToolTipManager::GetTimerDelay()
int ToolTipManager::GetTimerDelay() const
{
	return ToolTipDelay;
}

// gamemd 0x724550 ToolTipManager::GetLifeTime()
int ToolTipManager::GetLifeTime() const
{
	return ToolTipLifeTime;
}

// gamemd 0x724560 ToolTipManager::SetLifeTime(int)
void ToolTipManager::SetLifeTime(int milliseconds)
{
	ToolTipLifeTime = milliseconds;
}

// gamemd 0x724570 ToolTipManager::GetToolTipCount()
int ToolTipManager::GetToolTipCount() const
{
	return ToolTips.Count;
}

#include "library/delta1.h"
#include "library/library.h"
#include "text/stringtable.h"

// gamemd 0x6D1810 ToolTip::ToolTip()
ToolTip::ToolTip()
	: GadgetID(0), Bounds{0, 0, 0, 0}, Text(nullptr), Unknown_18(false)
{
}

// Slot 1; vtable-only body in the original.
// gamemd 0x724AA0 ToolTipManager::Update(ToolTipManagerData&) (?)
bool ToolTipManager::Update(ToolTipManagerData & from)
{
	(void)from;
	return true;
}

// Slot 2.
// gamemd 0x724AB0 ToolTipManager::MarkToRedraw(ToolTipManagerData&) (?)
// The argument is not looked at: the manager's own rectangle is zeroed (the
// text stays) and the tip forgotten.
void ToolTipManager::MarkToRedraw(ToolTipManagerData & from)
{
	(void)from;
	CurrentToolTipData.Dimension.X = 0;
	CurrentToolTipData.Dimension.Y = 0;
	CurrentToolTipData.Dimension.Width = 0;
	CurrentToolTipData.Dimension.Height = 0;
	CurrentToolTip = nullptr;
}

// Slot 3.
// gamemd 0x724B80 ToolTipManager::Draw(bool) (?)
// The flag is compared with 1, not tested for nonzero.
void ToolTipManager::Draw(bool onSidebar)
{
	if (onSidebar) {
		Process();
	}
	if (CurrentToolTip != nullptr) {
		DrawText(CurrentToolTipData);
	}
}

// Slot 4.
// gamemd 0x724BB0 ToolTipManager::DrawText(ToolTipManagerData&) (?)
// Only the compiled-out debug print "ToolTip: %s" of the text (0x4068E0, a
// bare ret) is here.
void ToolTipManager::DrawText(ToolTipManagerData & from)
{
	(void)from;
}

// Slot 5.
// gamemd 0x724BD0 ToolTipManager::GetToolTipText(unsigned int) (?)
WideChar const * ToolTipManager::GetToolTipText(unsigned id)
{
	(void)id;
	return nullptr;
}

// gamemd 0x724A30 ToolTipManager::FindFromPosition(Point2D&)
ToolTip * ToolTipManager::FindFromPosition(Point2D const & point) const
{
	for (int i = 0; i < ToolTips.Count; ++i) {
		ToolTip const * tip = ToolTips.Items[i];
		if (tip->Bounds.X <= point.X && point.X <= tip->Bounds.Width + tip->Bounds.X
			&& tip->Bounds.Y <= point.Y && point.Y <= tip->Bounds.Height + tip->Bounds.Y) {
			return ToolTips.Items[i];
		}
	}
	return nullptr;
}

// gamemd 0x724AD0 ToolTipManager::Process()
bool ToolTipManager::Process()
{
	ToolTip * tip = CurrentToolTip;
	if (tip == nullptr) {
		return false;
	}
	WideChar const * text;
	if (tip->Text == nullptr) {
		text = GetToolTipText(tip->GadgetID);
	} else {
		text = StringTable::LoadString(tip->Text, nullptr, "D:\\ra2mdpost\\ToolTip.cpp", 0x233);
	}
	// wcslen(text) != 0.
	if (text != nullptr && text[0] != 0) {
		// wcsncpy(HelpText, text, 0x100): up to 256 units, zero-padded; a
		// longer text is left without its terminator, as in the original.
		int i = 0;
		for (; i < 0x100 && text[i] != 0; ++i) {
			CurrentToolTipData.HelpText[i] = text[i];
		}
		for (; i < 0x100; ++i) {
			CurrentToolTipData.HelpText[i] = 0;
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta1 (Phobos 0.1): the whole of a long tip kept.
			Library::Delta1::Keep_Tip(text);
		}
		// The tip goes where the mouse is; the size is left as it was.
		CurrentToolTipData.Dimension.Y = CurrentMousePosition.Y;
		CurrentToolTipData.Dimension.X = CurrentMousePosition.X;
		if (!Update(CurrentToolTipData)) {
			CurrentToolTipData.Dimension.X = 0;
			CurrentToolTipData.Dimension.Y = 0;
			CurrentToolTipData.Dimension.Width = 0;
			CurrentToolTipData.Dimension.Height = 0;
			CurrentToolTip = nullptr;
			return false;
		}
		return CurrentToolTip != nullptr;
	}
	CurrentToolTipData.Dimension.X = 0;
	CurrentToolTipData.Dimension.Y = 0;
	CurrentToolTipData.Dimension.Width = 0;
	CurrentToolTipData.Dimension.Height = 0;
	CurrentToolTip = nullptr;
	return false;
}

// gamemd 0x724BE0 ToolTipManager::Hide()
void ToolTipManager::Hide()
{
	if (CurrentToolTip != nullptr) {
		MarkToRedraw(CurrentToolTipData);
	}
}

#include "platform/wintimer.h"

bool ToolTipManager::DebugCellTips = false; // 0xA8F7D8

// gamemd 0x724000 ToolTipManager::ToolTipManager(HWND)
// LastToolTipDelay (+0x22C), CurrentMousePosition and CurrentToolTipData are
// not written.
ToolTipManager::ToolTipManager(void * window)
	: CurrentToolTip(nullptr) // +0x04
	, hWnd(window)            // +0x08
	, IsActive(false)         // +0x0C
	, ToolTipDelay(1000)      // +0x228
	, ToolTipLifeTime(10000)  // +0x230
{
	// ToolTips (+0x234: no storage, CapacityIncrement 10) and ToolTipIndex
	// (+0x24C, all zero) are built inline, then emptied again: ToolTips'
	// Clear through its slot 3 and the index table freed and zeroed, as
	// the inlined IndexClass::Clear does. Nothing changes on a new manager.
	ToolTips.Clear();
	::operator delete(ToolTipIndex.IndexTable); // 0x7C8B3D
	ToolTipIndex.IndexTable = nullptr;
	ToolTipIndex.IndexCount = 0;
	ToolTipIndex.IndexSize = 0;
	ToolTipIndex.IsSorted = false;
	ToolTipIndex.Archive = nullptr;
}

// gamemd 0x7240B0 ToolTipManager::~ToolTipManager()
// gamemd 0x724C10 ToolTipManager::~ToolTipManager() (deleting)
ToolTipManager::~ToolTipManager()
{
	// The vtable is ToolTipManager's again (0x7F57AC) before anything, so
	// slot 2 below is the class's own MarkToRedraw in a CCToolTip too.
	Platform::Timer_Kill(hWnd, TimerID); // KillTimer (0x7E148C); +0x08
	if (CurrentToolTip != nullptr) { // +0x04
		MarkToRedraw(CurrentToolTipData); // slot 2; +0x18
	}
	// IndexClass::Clear in line.
	::operator delete(ToolTipIndex.IndexTable); // 0x7C8B3D; +0x24C
	ToolTipIndex.IndexTable = nullptr;
	ToolTipIndex.IndexCount = 0;
	ToolTipIndex.IndexSize = 0;
	ToolTipIndex.IsSorted = false;
	ToolTipIndex.Archive = nullptr;
	for (int i = 0; i < ToolTips.Count; ++i) { // +0x244
		if (ToolTips.Items[i] != nullptr) { // +0x238
			delete ToolTips.Items[i]; // 0x7C8B3D
		}
	}
	ToolTips.Clear(); // slot 3
	// The members' destructors follow: the index's (the same Clear again:
	// nothing to free now) and ToolTips' (VectorClass's, vtable 0x7F57E8:
	// its storage freed when it is its own).
}

// gamemd 0x7241A0 ToolTipManager::SetState(bool)
void ToolTipManager::SetState(bool active)
{
	if (IsActive == active) {
		return;
	}
	IsActive = active;
	if (!active) {
		Platform::Timer_Kill(hWnd, TimerID); // KillTimer
		if (CurrentToolTip != nullptr) {
			MarkToRedraw(CurrentToolTipData); // slot 2
		}
	}
	// "Tooltips are %s" with "on" or "off" (0x8394E8 / 0x8394E4): the
	// compiled-out debug print 0x4068E0.
}

// gamemd 0x724200 ToolTipManager::ProcessMessage(MSG*)
void ToolTipManager::ProcessMessage(WindowMessage const * message)
{
	if (IsActive != true) { // cmp byte, 1
		return;
	}
	switch (message->Message) {
	case 0x113: // WM_TIMER
		if (message->WParam != TimerID) {
			return;
		}
		Platform::Timer_Kill(hWnd, TimerID);
		if (CurrentToolTip != nullptr) {
			// The tip's life time is over.
			MarkToRedraw(CurrentToolTipData);
			return;
		}
		break;
	case 0x200: // WM_MOUSEMOVE
		if (ToolTipDelay != 0 && !DebugCellTips) {
			Platform::Timer_Kill(hWnd, TimerID);
			Platform::Timer_Set(hWnd, TimerID, static_cast<unsigned>(ToolTipDelay));
			if (CurrentToolTip != nullptr) {
				MarkToRedraw(CurrentToolTipData);
			}
			return;
		}
		break;
	case 0x201: // WM_LBUTTONDOWN
	case 0x202: // WM_LBUTTONUP
	case 0x204: // WM_RBUTTONDOWN
	case 0x205: // WM_RBUTTONUP
	case 0x207: // WM_MBUTTONDOWN
	case 0x208: // WM_MBUTTONUP
		Platform::Timer_Kill(hWnd, TimerID);
		if (CurrentToolTip != nullptr) {
			MarkToRedraw(CurrentToolTipData);
		}
		return;
	default:
		return;
	}
	// GetCursorPos into CurrentMousePosition, ScreenToClient(hWnd), then
	// FindFromPosition's loop, inlined twice in the original.
	CurrentMousePosition = Platform::Cursor_ClientPosition(hWnd);
	CurrentToolTip = FindFromPosition(CurrentMousePosition);
	if (Process()) {
		Platform::Timer_Set(hWnd, TimerID, static_cast<unsigned>(ToolTipLifeTime));
	}
}

#include "runtime/qsort.h"

#include <new>

ToolTipIndexClass::~ToolTipIndexClass()
{
	::operator delete(IndexTable);
}

// gamemd 0x725040 ToolTipIndexClass::Compare(void const *, void const *) (?)
int ToolTipIndexClass::Compare(void const * left, void const * right)
{
	// Signed, where the searches below compare unsigned: see the header.
	int const a = static_cast<int>(static_cast<Node const *>(left)->ID);
	int const b = static_cast<int>(static_cast<Node const *>(right)->ID);
	if (a == b) {
		return 0;
	}
	return a >= b ? 1 : -1;
}

// gamemd 0x724FA0 ToolTipIndexClass::Is_Archive_Same(unsigned const &) const (?)
bool ToolTipIndexClass::Is_Archive_Same(unsigned const & id) const
{
	return Archive != nullptr && Archive->ID == id;
}

// gamemd 0x724FC0 ToolTipIndexClass::Search_For_Node(unsigned const &) (?)
ToolTipIndexClass::Node * ToolTipIndexClass::Search_For_Node(unsigned const & id)
{
	if (IndexCount == 0) {
		return nullptr;
	}
	if (!IsSorted) {
		CRT_qsort(IndexTable, static_cast<std::size_t>(IndexCount), sizeof(Node), Compare);
		Archive = nullptr;
		IsSorted = true;
	}
	// The binary search is inlined here in the executable.
	return Search_Sorted(IndexTable, IndexCount, id);
}

// gamemd 0x725070 ToolTipIndexClass::Search_Sorted(Node *, int, unsigned const &) (?)
ToolTipIndexClass::Node * ToolTipIndexClass::Search_Sorted(Node * table, int count, unsigned const & id)
{
	Node * base = table;
	int remaining = count;
	while (remaining > 0) {
		int const half = remaining / 2;
		Node * const node = base + half;
		if (node->ID <= id) { // unsigned (jbe)
			if (node->ID == id) {
				return node;
			}
			base = node + 1;
			remaining = remaining - 1 - half;
		} else {
			remaining = half;
		}
	}
	return nullptr;
}

// gamemd 0x7248C0 ToolTipManager::Find(unsigned int, ToolTip *)
bool ToolTipManager::Find(unsigned id, ToolTip * out)
{
	ToolTipIndexClass & index = ToolTipIndex;
	if (index.IndexCount == 0) {
		return false;
	}
	// IndexClass::Is_Present inlined: the archive, or a search that
	// becomes the archive.
	if (!index.Is_Archive_Same(id)) {
		ToolTipIndexClass::Node * const node = index.Search_For_Node(id);
		if (node == nullptr) {
			return false;
		}
		index.Archive = node;
	}
	if (out == nullptr) {
		return true;
	}
	// IndexClass::operator[] inlined: the archive answers. (Its "absent"
	// branch, a static null tip at 0xB78820 that would be read here, is
	// not reachable: the id was just found.) All seven dwords are copied.
	*out = *index.Archive->Data;
	return true;
}

// gamemd 0x724730 ToolTipManager::Remove(unsigned int)
void ToolTipManager::Remove(unsigned id)
{
	ToolTipIndexClass & index = ToolTipIndex;
	if (index.IndexCount == 0) {
		return;
	}
	if (!index.Is_Archive_Same(id)) {
		ToolTipIndexClass::Node * const node = index.Search_For_Node(id);
		if (node == nullptr) {
			return;
		}
		index.Archive = node;
	}
	// operator[] inlined: the archive answers.
	ToolTip * const tip = index.Archive->Data;
	if (CurrentToolTip == tip && CurrentToolTip != nullptr) {
		MarkToRedraw(CurrentToolTipData); // slot 2
	}

	// IndexClass::Remove_Index inlined, with the key read back from the
	// tip itself (Add never stores a null tip; the executable does not
	// check either).
	if (index.IndexCount != 0) {
		if (!index.IsSorted) {
			CRT_qsort(index.IndexTable, static_cast<std::size_t>(index.IndexCount),
				sizeof(ToolTipIndexClass::Node), ToolTipIndexClass::Compare);
			index.Archive = nullptr;
			index.IsSorted = true;
		}
		unsigned const key = tip->GadgetID;
		ToolTipIndexClass::Node * const node
			= ToolTipIndexClass::Search_Sorted(index.IndexTable, index.IndexCount, key);
		if (node != nullptr) {
			int const at = static_cast<int>(node - index.IndexTable);
			for (int i = at + 1; i < index.IndexCount; ++i) {
				index.IndexTable[i - 1] = index.IndexTable[i];
			}
			--index.IndexCount;
			index.IndexTable[index.IndexCount].ID = 0;
			index.IndexTable[index.IndexCount].Data = nullptr;
			index.Archive = nullptr;
		}
	}

	// DynamicVectorClass::RemoveItem by value, inlined.
	int const position = ToolTips.FindItemIndex(tip); // slot 4
	if (position != -1 && position < ToolTips.Count) {
		--ToolTips.Count;
		for (int i = position; i < ToolTips.Count; ++i) {
			ToolTips.Items[i] = ToolTips.Items[i + 1];
		}
	}
	delete tip;
}

// gamemd 0x724580 ToolTipManager::Add(ToolTip const &)
bool ToolTipManager::Add(ToolTip const & tip)
{
	ToolTipIndexClass & index = ToolTipIndex;
	unsigned const id = tip.GadgetID;
	if (index.IndexCount != 0) {
		if (index.Is_Archive_Same(id)) {
			return false;
		}
		ToolTipIndexClass::Node * const node = index.Search_For_Node(id);
		if (node != nullptr) {
			index.Archive = node;
			return false;
		}
	}

	// The 0x1C-byte copy: the id, the bounds, the text and the flag byte.
	ToolTip * const copy = new (std::nothrow) ToolTip(tip);
	if (copy == nullptr) {
		return false;
	}
	// DynamicVectorClass::AddItem inlined (grows by CapacityIncrement).
	if (!ToolTips.AddItem(copy)) {
		delete copy;
		return false;
	}

	// IndexClass::Add_Index inlined: the table doubles, or starts at 10
	// pairs. The executable runs the vector constructor (0x4068F0) with
	// the pair's empty constructor (0x724F90) over the new table.
	if (index.IndexSize < index.IndexCount + 1) {
		int grow;
		if (index.IndexSize == 0) {
			grow = 10;
		} else {
			grow = index.IndexSize;
			if (grow < 0) {
				return true; // quirk: registered in ToolTips only
			}
		}
		ToolTipIndexClass::Node * const table = static_cast<ToolTipIndexClass::Node *>(::operator new(
			static_cast<std::size_t>(index.IndexSize + grow) * sizeof(ToolTipIndexClass::Node), std::nothrow));
		if (table == nullptr) {
			return true; // quirk: registered in ToolTips only
		}
		for (int i = 0; i < index.IndexCount; ++i) {
			table[i] = index.IndexTable[i];
		}
		::operator delete(index.IndexTable);
		index.IndexTable = table;
		index.IndexSize += grow;
		index.Archive = nullptr;
	}
	index.IndexTable[index.IndexCount].ID = copy->GadgetID;
	index.IndexTable[index.IndexCount].Data = copy;
	index.IsSorted = false;
	++index.IndexCount;
	return true;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for ToolTip const *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x724EF0 VectorClass<ToolTip const *>::~VectorClass() (deleting)
// gamemd 0x724F40 DynamicVectorClass<ToolTip const *>::~DynamicVectorClass() (deleting)
template VectorClass<ToolTip const *>::~VectorClass();
// gamemd 0x724C90 VectorClass<ToolTip const *>::operator==(VectorClass<ToolTip const *> const &) const
template bool VectorClass<ToolTip const *>::operator==(VectorClass<ToolTip const *> const &) const;
// gamemd 0x724CD0 VectorClass<ToolTip const *>::SetCapacity(int, ToolTip const * *)
template bool VectorClass<ToolTip const *>::SetCapacity(int, ToolTip const * *);
// gamemd 0x724E10 DynamicVectorClass<ToolTip const *>::SetCapacity(int, ToolTip const * *)
template bool DynamicVectorClass<ToolTip const *>::SetCapacity(int, ToolTip const * *);
// gamemd 0x724D80 VectorClass<ToolTip const *>::Clear()
template void VectorClass<ToolTip const *>::Clear();
// gamemd 0x724C30 DynamicVectorClass<ToolTip const *>::Clear()
template void DynamicVectorClass<ToolTip const *>::Clear();
// gamemd 0x724DB0 VectorClass<ToolTip const *>::FindItemIndex(ToolTip const * const &) const
template int VectorClass<ToolTip const *>::FindItemIndex(ToolTip const * const &) const;
// gamemd 0x724EC0 DynamicVectorClass<ToolTip const *>::FindItemIndex(ToolTip const * const &) const
template int DynamicVectorClass<ToolTip const *>::FindItemIndex(ToolTip const * const &) const;
// gamemd 0x724DF0 VectorClass<ToolTip const *>::GetItemIndex(ToolTip const * const *) const
// gamemd 0x724C60 VectorClass<ToolTip const *>::GetItemIndex(ToolTip const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ToolTip const *>::GetItemIndex(ToolTip const * const *) const;
// gamemd 0x724C80 VectorClass<ToolTip const *>::GetItem(int) const
template ToolTip const * VectorClass<ToolTip const *>::GetItem(int) const;
