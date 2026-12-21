#include "planning/planningtokenclass.h"

#include <cstring>

#include "audio/vocclass.h"
#include "event/eventclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "rules/rulesclass.h"
#include "techno/technoclass.h"
#include "text/stringtable.h"
#include "trigger/printmessage.h"

// The vectors' own functions as the executable holds them for the planning
// types: byte for byte the template bodies of runtime/vectorclass.h.
// (TechnoClass::Array's; the TechnoClass destructor 0x6F4500 calls it.)
// gamemd 0x63F000 DynamicVectorClass<TechnoClass *>::RemoveItem(int)
template bool DynamicVectorClass<TechnoClass *>::RemoveItem(int);
// gamemd 0x63EF70 DynamicVectorClass<PlanningMemberClass *>::RemoveItem(int)
template bool DynamicVectorClass<PlanningMemberClass *>::RemoveItem(int);
// gamemd 0x63F040 DynamicVectorClass<PlanningTokenClass *>::RemoveItem(int)
template bool DynamicVectorClass<PlanningTokenClass *>::RemoveItem(int);
// gamemd 0x63E590 DynamicVectorClass<PlanningNodeClass *>::RemoveItem(int)
template bool DynamicVectorClass<PlanningNodeClass *>::RemoveItem(int);
// gamemd 0x63E540 DynamicVectorClass<PlanningNodeClass *>::AddItem(PlanningNodeClass * const &)
template bool DynamicVectorClass<PlanningNodeClass *>::AddItem(PlanningNodeClass * const &);
// Four more whose bodies equal the reference named in their line (objdump
// compared by hand, only jump targets and vtables differ; wave 17b): the
// token list's and TakenPackets' AddItem, the node's two vectors' builders.
// gamemd 0x63EB80 DynamicVectorClass<PlanningTokenClass *>::AddItem(PlanningTokenClass * const &) (as 0x477EC0)
template bool DynamicVectorClass<PlanningTokenClass *>::AddItem(PlanningTokenClass * const &);
// gamemd 0x63E880 DynamicVectorClass<EventClass *>::AddItem(EventClass * const &) (as 0x477EC0)
template bool DynamicVectorClass<EventClass *>::AddItem(EventClass * const &);
// gamemd 0x63DEC0 DynamicVectorClass<PlanningMemberClass *>::DynamicVectorClass(int, PlanningMemberClass * *) (as 0x477DB0)
template DynamicVectorClass<PlanningMemberClass *>::DynamicVectorClass(int, PlanningMemberClass * *);
// gamemd 0x63E1D0 DynamicVectorClass<PlanningBranchClass *>::DynamicVectorClass(int, PlanningBranchClass * *) (as 0x477DB0)
template DynamicVectorClass<PlanningBranchClass *>::DynamicVectorClass(int, PlanningBranchClass * *);
// gamemd 0x63E140 VectorClass<PlanningBranchClass *>::Clear()
template void VectorClass<PlanningBranchClass *>::Clear();
// gamemd 0x63DE30 VectorClass<PlanningMemberClass *>::Clear()
template void VectorClass<PlanningMemberClass *>::Clear();

DynamicVectorClass<PlanningNodeClass *> & PlanningNodeClass::Unknown1 = InitialValues::PlanningNodeClass_Unknown1;
DynamicVectorClass<PlanningNodeClass *> & PlanningNodeClass::Unknown2 = InitialValues::PlanningNodeClass_Unknown2;
DynamicVectorClass<PlanningNodeClass *> & PlanningNodeClass::PendingNodes = InitialValues::PlanningNodeClass_Unknown3;
PlanningNodeClass * PlanningNodeClass::unknown_AC4CCC = nullptr;
PlanningNodeClass * PlanningNodeClass::unknown_AC4C38 = nullptr;
PlanningNodeClass * PlanningNodeClass::unknown_AC4BF0 = nullptr;
PlanningNodeClass * PlanningNodeClass::RefusedHover = nullptr;
bool PlanningNodeClass::PlanningModeActive = false;

DynamicVectorClass<PlanningTokenClass *> & PlanningTokenClass::Array = InitialValues::PlanningTokenClass_Array;
bool PlanningTokenClass::ArrayClearing = false;
bool PlanningNodeClass::SelectingMembers = false;
DynamicVectorClass<TechnoClass *> & PlanningTokenClass::PlannedTechnos = InitialValues::g_ac4c40;
int PlanningTokenClass::PlannedCount[24] = {};
DynamicVectorClass<EventClass *> & PlanningTokenClass::TakenPackets = InitialValues::g_ac4b48;

namespace Planning {

INoticeSink * unknown_AC4B80 = nullptr;
int RightDownX = 0;
int RightDownY = 0;
bool RightButtonIsDown = false;
bool WarningShown = false;
int HintCounts[5] = {};
int PendingRefusal = 0; // 0 in the image; Clear_All (WinMain, Clear_Scenario) sets -1 before a frame runs
bool unknown_AC4CC8 = false;
bool unknown_AC4CD0 = false;

namespace {

// The removal by value the three functions below share: the index through
// the vtable (FindItemIndex), then RemoveItem's body inline. Unlike
// RemoveItem it refuses -1.
template<class T>
bool RemoveByValue(DynamicVectorClass<T> & list, T const & item)
{
	int const index = list.FindItemIndex(item); // slot 4
	if (index == -1 || index >= list.Count) {
		return false;
	}
	--list.Count;
	for (int i = index; i < list.Count; ++i) {
		list.Items[i] = list.Items[i + 1];
	}
	return true;
}

} // namespace

// gamemd 0x63E900 DynamicVectorClass<TechnoClass *>::Remove(TechnoClass * const &) (?)
// A member of the vector in the original; a free function here (the
// template of runtime/vectorclass.h has no removal by value).
bool RemoveTechno(DynamicVectorClass<TechnoClass *> & list, TechnoClass * const & techno)
{
	return RemoveByValue(list, techno);
}

// gamemd 0x63E5D0 DynamicVectorClass<PlanningNodeClass *>::Remove(PlanningNodeClass * const &) (?)
bool RemoveNode(DynamicVectorClass<PlanningNodeClass *> & list, PlanningNodeClass * const & node)
{
	return RemoveByValue(list, node);
}

// gamemd 0x63DFD0 DynamicVectorClass<PlanningMemberClass *>::Remove(PlanningMemberClass * const &) (?)
bool RemoveMember(DynamicVectorClass<PlanningMemberClass *> & list, PlanningMemberClass * const & member)
{
	return RemoveByValue(list, member);
}

// gamemd 0x63EBD0 DynamicVectorClass<PlanningTokenClass *>::Remove(PlanningTokenClass * const &) (?)
bool RemoveToken(DynamicVectorClass<PlanningTokenClass *> & list, PlanningTokenClass * const & token)
{
	return RemoveByValue(list, token);
}

// gamemd 0x639F80 Planning::DecrementPlannedCount(int) (?)
void DecrementPlannedCount(int houseIndex)
{
	// A __fastcall with the index in ECX.
	if (houseIndex >= 0 && houseIndex < 24) {
		int const lowered = PlanningTokenClass::PlannedCount[houseIndex] - 1;
		PlanningTokenClass::PlannedCount[houseIndex] = lowered < 0 ? 0 : lowered;
	}
}

// gamemd 0x637070 Planning::ResetState() (?)
void ResetState()
{
	PlanningNodeClass::PlanningModeActive = false;
	PlanningTokenClass::ArrayClearing = false;
	PlanningNodeClass::unknown_AC4CCC = nullptr;
	PlanningNodeClass::unknown_AC4C38 = nullptr;
	PlanningNodeClass::unknown_AC4BF0 = nullptr;
	RightDownX = 0;
	RightDownY = 0;
	RightButtonIsDown = false;
}

// gamemd 0x637AA0 Planning::IsActive() (?)
bool IsActive()
{
	return PlanningNodeClass::PlanningModeActive;
}

// gamemd 0x637DB0 Planning::AllowsAction(int) (?)
bool AllowsAction(int action)
{
	// A __fastcall with the action in ECX.
	if (PlanningNodeClass::PlanningModeActive && action == 4) {
		return false;
	}
	return true;
}

// gamemd 0x639DA0 Planning::SelectionMode() (?)
int SelectionMode()
{
	int const count = ObjectClass::CurrentObjects.Count; // 0xA8ECC8, read once
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = ObjectClass::CurrentObjects.Items[i]; // 0xA8ECBC
		if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) { // +0x14
			return 2;
		}
		TechnoClass * const techno = static_cast<TechnoClass *>(object);
		if (techno->CanUseWaypoint()) { // slot 303
			continue;
		}
		AbstractType const kind = techno->WhatAmI(); // slot 11, asked twice
		if (kind == AbstractType::Aircraft) {
			return 0;
		}
		if (techno->WhatAmI() == AbstractType::Building) {
			return 1;
		}
		return 2;
	}
	return -1;
}

// gamemd 0x63A230 Planning::WarnOnce(char const *) (?)
void WarnOnce(char const * label)
{
	// A __fastcall with the label in ECX.
	if (!WarningShown) { // 0xAC4C08
		WarningShown = true;
		PrintMessage(StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\PlanMgr.cpp", 0xCA1), 0x1E0); // 0x734E60, 0x730A90
		VocClass::PlayGlobal(RulesClass::Instance->ScoldSound, 0x2000, 1.0f, nullptr); // +0x700; 0x750920
	}
}

namespace {

// The refusal both checks below share: WarnOnce's body (0x63A230) inline
// in both.
bool Refuse(char const * label)
{
	WarnOnce(label);
	return false;
}

} // namespace

// gamemd 0x639040 Planning::IsSelectionHomogeneous() (?)
bool IsSelectionHomogeneous()
{
	if (!PlanningNodeClass::PlanningModeActive) { // 0xAC4CF4
		return true;
	}
	int const count = ObjectClass::CurrentObjects.Count; // 0xA8ECC8, read once
	if (count == 0) {
		return true;
	}
	// The first selected techno's path is the one to match.
	TechnoClass * first = nullptr;
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = ObjectClass::CurrentObjects.Items[i]; // 0xA8ECBC
		if (object != nullptr && (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) { // +0x14
			first = static_cast<TechnoClass *>(object);
			break;
		}
	}
	if (first == nullptr) {
		return false; // no techno at all: refused, nothing told
	}
	PlanningTokenClass const * const path = first->GetPlanningToken(); // 0x705D20
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = ObjectClass::CurrentObjects.Items[i];
		if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0
			|| !PlanningTokenClass::EndTogether(path, static_cast<TechnoClass *>(object)->GetPlanningToken())) { // 0x639E30
			return Refuse("MSG:PlanningModeHeteroSel"); // 0x836C50
		}
	}
	return true;
}

// gamemd 0x639130 Planning::IsWithinPlannerMaximum() (?)
bool IsWithinPlannerMaximum()
{
	if (!PlanningNodeClass::PlanningModeActive) {
		return true;
	}
	int const house = HouseClass::CurrentPlayer->ArrayIndex; // 0xA83D4C; +0x30
	int const planned = (house >= 0 && house < 24) ? PlanningTokenClass::PlannedCount[house] : 0; // 0xAC4B84
	int const count = ObjectClass::CurrentObjects.Count; // read once
	int fresh = 0;
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = ObjectClass::CurrentObjects.Items[i];
		if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
			continue;
		}
		PlanningTokenClass const * const token = static_cast<TechnoClass *>(object)->GetPlanningToken();
		if (token == nullptr || token->PlanningNodes.Count == 0) { // +0x14
			++fresh;
		}
	}
	// LIBRARY Delta6 (Phobos 0.6): 256 units in a planning order, not 128.
	if (planned + fresh > (Library::Points ? Library::Delta6::Planner_Maximum() : 0x80)) {
		return Refuse("MSG:PlannerMaximum"); // 0x836C6C
	}
	return true;
}

// gamemd 0x63AC60 Planning::GetUnknownNode_AC4BF0() (?)
PlanningNodeClass * GetUnknownNode_AC4BF0()
{
	return PlanningNodeClass::unknown_AC4BF0;
}

// gamemd 0x63AAC0 Planning::RightButtonDown(int, int) (?)
void RightButtonDown(int x, int y)
{
	RightDownX = -1;
	RightButtonIsDown = true;
	RightDownY = -1;
	// The press is remembered only in planning mode with nothing selected.
	if (PlanningNodeClass::PlanningModeActive && ObjectClass::CurrentObjects.Count < 1) {
		RightDownX = x;
		RightDownY = y;
	}
}

// gamemd 0x63AB00 Game::PlanningManager_WM_RBUTTONUP_63AB00(Point2D)
// (the point arrives as two stack words; RightButtonUp here)
void RightButtonUp(int x, int y)
{
	RightButtonIsDown = false;
	if (PlanningNodeClass::PlanningModeActive && ObjectClass::CurrentObjects.Count < 1 &&
	    PlanningNodeClass::unknown_AC4BF0 != nullptr) {
		// A release less than 4 pixels from the press on both axes drops
		// the node.
		int dx = x - RightDownX;
		if (dx < 0) {
			dx = -dx;
		}
		if (dx < 4) {
			int dy = y - RightDownY;
			if (dy < 0) {
				dy = -dy;
			}
			if (dy < 4) {
				PlanningNodeClass::unknown_AC4BF0 = nullptr;
			}
		}
	}
}

// gamemd 0x637060 Planning::SetUnknown_AC4B80(INoticeSink *) (?)
void SetUnknown_AC4B80(INoticeSink * value)
{
	// A __fastcall with the value in ECX.
	unknown_AC4B80 = value;
}

} // namespace Planning

// gamemd 0x633AC0 PlanningBranchClass::PlanningBranchClass() (?)
PlanningBranchClass::PlanningBranchClass()
{
	// Only the packet's type byte is cleared in the original; the rest of
	// the 0x6F bytes stays as the heap gave it (zeroed here).
	Packet[0] = 0;
	MemberCount = 0;
	unknown_74 = -1;
}

// gamemd 0x634290 PlanningNodeClass::FindMemberIndex(TechnoClass const *) const (?)
int PlanningNodeClass::FindMemberIndex(TechnoClass const * techno) const
{
	for (int i = 0; i < PlanningMembers.Count; ++i) {
		if (PlanningMembers.Items[i]->Owner == techno) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x6346B0 PlanningNodeClass::FindMember(TechnoClass const *) const (?)
PlanningMemberClass * PlanningNodeClass::FindMember(TechnoClass const * techno) const
{
	// FindMemberIndex inline.
	for (int i = 0; i < PlanningMembers.Count; ++i) {
		if (PlanningMembers.Items[i]->Owner == techno) {
			return PlanningMembers.Items[i];
		}
	}
	return nullptr;
}

// gamemd 0x6342D0 PlanningNodeClass::GetMemberOwner(int) const (?)
TechnoClass * PlanningNodeClass::GetMemberOwner(int index) const
{
	return PlanningMembers.Items[index]->Owner;
}

// gamemd 0x6342E0 PlanningNodeClass::GetMemberPacket(EventClass *, int) const (?)
void PlanningNodeClass::GetMemberPacket(EventClass * packet, int index) const
{
	// 0x6F bytes: 27 words, a word and a byte.
	std::memcpy(static_cast<void *>(packet), PlanningMembers.Items[index]->Packet, sizeof(EventClass));
}

// gamemd 0x634310 PlanningNodeClass::GetPacketOf(EventClass *, TechnoClass const *) const (?)
void PlanningNodeClass::GetPacketOf(EventClass * packet, TechnoClass const * techno) const
{
	PlanningMemberClass const * const member = FindMember(techno); // inline
	if (member == nullptr) {
		// The original reads the packet pointer of a null member here and
		// faults; nothing is copied.
		return;
	}
	std::memcpy(static_cast<void *>(packet), member->Packet, sizeof(EventClass));
}

// gamemd 0x634770 PlanningNodeClass::GetSelectedOwner() const (?)
TechnoClass * PlanningNodeClass::GetSelectedOwner() const
{
	for (int i = 0; i < PlanningMembers.Count; ++i) {
		if (PlanningMembers.Items[i]->Selected) {
			return PlanningMembers.Items[i]->Owner;
		}
	}
	return nullptr;
}

// gamemd 0x6347B0 PlanningNodeClass::GetBranchOf(TechnoClass const *) const (?)
PlanningBranchClass * PlanningNodeClass::GetBranchOf(TechnoClass const * techno) const
{
	PlanningMemberClass const * const member = FindMember(techno); // inline
	if (member == nullptr) {
		// The original reads the branch index of a null member and faults.
		return nullptr;
	}
	if (member->Branch == -1) {
		return nullptr;
	}
	return PlanningBranches.Items[member->Branch];
}

// gamemd 0x633E70 PlanningNodeClass::IndexInTokenOf(TechnoClass const *) (?)
int PlanningNodeClass::IndexInTokenOf(TechnoClass const * techno)
{
	// A techno without a token is read through null in the original.
	PlanningNodeClass * self = this;
	return techno->GetPlanningToken()->PlanningNodes.FindItemIndex(self); // slot 4
}

// gamemd 0x6351A0 PlanningNodeClass::IsLoopStartOf(TechnoClass const *) (?)
bool PlanningNodeClass::IsLoopStartOf(TechnoClass const * techno)
{
	PlanningTokenClass * const token = techno->GetPlanningToken();
	PlanningNodeClass * self = this;
	return token->PlanningNodes.FindItemIndex(self) == token->StepsToClosedLoop; // slot 4
}

// gamemd 0x6351E0 PlanningNodeClass::DeselectMember(PlanningMemberClass *) (?)
void PlanningNodeClass::DeselectMember(PlanningMemberClass * member)
{
	// Unconditional: a member that was not selected lowers the count too.
	member->Selected = false;
	if (--SelectedCount == 0) {
		unknown_B0 = -1;
	}
}

// gamemd 0x635060 PlanningNodeClass::DetachMember(PlanningMemberClass *) (?)
void PlanningNodeClass::DetachMember(PlanningMemberClass * member)
{
	if (member->Selected) {
		member->Selected = false;
		if (--SelectedCount == 0) {
			unknown_B0 = -1;
		}
	}
	if (member->Branch != -1) {
		PlanningBranchClass * const branch = PlanningBranches.Items[member->Branch];
		branch->unknown_74 = -1;
		unknown_B4 = -1;
		if (--branch->MemberCount == 0 && !IsPending) {
			IsPending = true;
			PendingNodes.AddItem(this); // inline in the original
		}
	}
	member->Branch = -1;
}

// gamemd 0x635120 PlanningNodeClass::ClearBranches() (?)
void PlanningNodeClass::ClearBranches()
{
	for (int i = 0; i < PlanningBranches.Count; ++i) {
		::operator delete(PlanningBranches.Items[i]);
	}
	PlanningBranches.Clear(); // slot 3
	for (int i = 0; i < PlanningMembers.Count; ++i) {
		PlanningMemberClass * const member = PlanningMembers.Items[i];
		member->Branch = -1;
		member->Selected = false;
	}
	SelectedCount = 0;
	unknown_B0 = -1;
}

// gamemd 0x635DB0 PlanningNodeClass::ResetCurrent(bool) (?)
void PlanningNodeClass::ResetCurrent(bool all)
{
	unknown_B4 = -1;
	if (all) {
		for (int i = 0; i < PlanningBranches.Count; ++i) {
			PlanningBranches.Items[i]->unknown_74 = -1;
		}
		unknown_AC = -1;
	}
}

// gamemd 0x635310 PlanningNodeClass::DeselectOwners() (?)
void PlanningNodeClass::DeselectOwners()
{
	// The count is read once.
	int const count = PlanningMembers.Count;
	for (int i = 0; i < count; ++i) {
		TechnoClass * const owner = PlanningMembers.Items[i]->Owner;
		if (owner->IsSelected) {
			owner->Deselect(); // slot 84
		}
	}
}

// gamemd 0x6340B0 PlanningNodeClass::RemoveMember(TechnoClass *) (?)
void PlanningNodeClass::RemoveMember(TechnoClass * techno)
{
	PlanningMemberClass * member = FindMember(techno); // inline
	if (member == nullptr) {
		return;
	}
	// DetachMember inline, the current branch forgotten through
	// ResetCurrent.
	if (member->Selected) {
		member->Selected = false;
		if (--SelectedCount == 0) {
			unknown_B0 = -1;
		}
	}
	if (member->Branch != -1) {
		PlanningBranchClass * const branch = PlanningBranches.Items[member->Branch];
		branch->unknown_74 = -1;
		ResetCurrent(false);
		if (--branch->MemberCount == 0 && !IsPending) {
			IsPending = true;
			PlanningNodeClass * self = this;
			PendingNodes.AddItem(self);
		}
	}
	member->Branch = -1;
	::operator delete(member->Packet);
	Planning::RemoveMember(PlanningMembers, member); // inline
	::operator delete(member);
	if (PlanningMembers.Count == 0) {
		// The destructor below inline, then the node's memory.
		delete this;
	}
}

// gamemd 0x633D30 PlanningNodeClass::~PlanningNodeClass() (the destructor itself)
// gamemd 0x63D9C0 PlanningNodeClass::~PlanningNodeClass()
// The scalar deleting destructor: the body below, then operator delete when
// bit 0 of its argument is set. 0x633D30 is the same body without the
// delete (TechnoClass::ForgetPlannedPath calls it and frees the block
// itself).
PlanningNodeClass::~PlanningNodeClass()
{
	ClearBranches();
	Unlist(); // its body (0x637640) inline
	// The two vectors give their storage back (their destructors here).
	// Quirk kept: the members themselves and their packets are not freed;
	// the callers delete a node only once it is empty.
}

// gamemd 0x635F20 PlanningTokenClass::PlanningTokenClass(TechnoClass *) (?)
PlanningTokenClass::PlanningTokenClass(TechnoClass * owner)
	: OwnerUnit(owner)
{
	// An EventClass constructed in place: only its type byte is written
	// by the original; the rest is zeroed here.
	std::memset(LastPacket, 0, sizeof(LastPacket));
	field_1C = false;
	field_98 = false;
	field_99 = false;
	field_8C = -1;
	ClosedLoopNodeCount = -1;
	StepsToClosedLoop = -1;
}

// gamemd 0x636570 PlanningTokenClass::HasNodes() const (?)
bool PlanningTokenClass::HasNodes() const
{
	return PlanningNodes.Count > 0 && (field_8C == -1 || field_8C > 0);
}

// gamemd 0x636DC0 PlanningTokenClass::GetNodeCount() const (?)
int PlanningTokenClass::GetNodeCount() const
{
	return PlanningNodes.Count;
}

// gamemd 0x636E00 PlanningTokenClass::AddNode(PlanningNodeClass *) (?)
void PlanningTokenClass::AddNode(PlanningNodeClass * node)
{
	PlanningNodes.AddItem(node); // inline in the original
	// Also when the vector could not grow.
	if (field_8C == -1) {
		field_8C = PlanningNodes.Count - 1;
	}
}

// gamemd 0x636E60 PlanningTokenClass::GetNode(int) const (?)
PlanningNodeClass * PlanningTokenClass::GetNode(int index) const
{
	int const count = PlanningNodes.Count;
	if (count == 0) {
		return nullptr;
	}
	if (count <= index) {
		// Past the end: around the closed loop, which starts at
		// StepsToClosedLoop and is ClosedLoopNodeCount long. No loop (a
		// negative start), no node.
		int const start = StepsToClosedLoop;
		if (start < 0) {
			return nullptr;
		}
		// The original divides by ClosedLoopNodeCount unchecked and
		// faults at 0; no node here.
		if (ClosedLoopNodeCount == 0) {
			return nullptr;
		}
		index = (index - start) % ClosedLoopNodeCount + start;
	}
	if (index >= 0 && index < count) {
		return PlanningNodes.Items[index];
	}
	return nullptr;
}

// gamemd 0x636EB0 PlanningTokenClass::GetLastNode() const (?)
PlanningNodeClass * PlanningTokenClass::GetLastNode() const
{
	int const last = PlanningNodes.Count - 1;
	if (last < 0) {
		return nullptr;
	}
	return PlanningNodes.Items[last];
}

// gamemd 0x639E30 PlanningTokenClass::EndTogether(PlanningTokenClass const *, PlanningTokenClass const *) (?)
bool PlanningTokenClass::EndTogether(PlanningTokenClass const * first, PlanningTokenClass const * second)
{
	if (first == nullptr && second == nullptr) {
		return true;
	}
	int const firstCount = first != nullptr ? first->PlanningNodes.Count : 0; // +0x14
	int const secondCount = second != nullptr ? second->PlanningNodes.Count : 0;
	if (firstCount == 0) {
		return secondCount == 0;
	}
	if (secondCount == 0) {
		return false;
	}
	PlanningNodeClass const * const firstLast = first->GetNode(firstCount - 1); // in line
	PlanningNodeClass const * const secondLast = second->GetNode(secondCount - 1);
	// A path holds no null node; the executable would read through one.
	// Here a missing node ends nothing together.
	if (firstLast == nullptr || secondLast == nullptr) {
		return false;
	}
	// Searches in line, the member count read again each round.
	return firstLast->FindMemberIndex(second->OwnerUnit) != -1 // +0x00
		&& secondLast->FindMemberIndex(first->OwnerUnit) != -1;
}

// gamemd 0x636310 PlanningTokenClass::Destroy() (?)
void PlanningTokenClass::Destroy()
{
	int const count = PlanningNodes.Count;
	for (int i = 0; i < count; ++i) {
		PlanningNodeClass * const node = PlanningNodes.Items[i];
		int const index = node->FindMemberIndex(OwnerUnit);
		PlanningMemberClass * member = index == -1 ? nullptr : node->PlanningMembers.Items[index];
		if (member == nullptr) {
			continue;
		}
		node->DetachMember(member);
		::operator delete(member->Packet);
		int const at = node->PlanningMembers.FindItemIndex(member); // slot 4
		if (at != -1) {
			node->PlanningMembers.RemoveItem(at);
		}
		::operator delete(member);
		if (node->PlanningMembers.Count == 0) {
			delete node; // the scalar deleting destructor 0x63D9C0
		}
	}
	if (count != 0) {
		// TechnoClass::GetControllingHouse inline.
		int house = OwnerUnit->Owner->ArrayIndex;
		if (OwnerUnit->Owner->IsControlledByCurrentPlayer() && HouseClass::CurrentPlayer != nullptr) {
			house = HouseClass::CurrentPlayer->ArrayIndex;
		}
		Planning::DecrementPlannedCount(house);
		Planning::RemoveTechno(PlannedTechnos, OwnerUnit);
	}
	PlanningNodes.Clear(); // slot 3
	field_98 = false;
	field_8C = -1;
	ClosedLoopNodeCount = -1;
	StepsToClosedLoop = -1;
	field_99 = false;
	// Quirk: the owner is forgotten before the destructor asks whether
	// there is one, so the owner's PlanningToken is never cleared here (the
	// TechnoClass destructor does that itself).
	OwnerUnit = nullptr;
	delete this; // the destructor is inline in the original
}

// gamemd 0x636590 PlanningTokenClass::TakeNextPacket(EventClass *) (?)
EventClass * PlanningTokenClass::TakeNextPacket(EventClass * packet)
{
	// The first node, unguarded: the callers ask HasNodes first.
	PlanningNodeClass * const node = PlanningNodes.Items[0];
	int index = node->FindMemberIndex(OwnerUnit);
	PlanningMemberClass * member = index == -1 ? nullptr : node->PlanningMembers.Items[index];
	// The original reads the packet of a missing member through a null
	// pointer (a fault); nothing is copied here then.
	unsigned char taken[sizeof(LastPacket)] = {};
	if (member != nullptr) {
		std::memcpy(taken, member->Packet, sizeof(taken));
	}
	std::memcpy(LastPacket, taken, sizeof(LastPacket));
	PlanningNodes.RemoveItem(0); // inlined in the original

	if (StepsToClosedLoop != 0) {
		// A node before the loop (or no loop at all): the owner is done
		// with it.
		index = node->FindMemberIndex(OwnerUnit);
		member = index == -1 ? nullptr : node->PlanningMembers.Items[index];
		if (member != nullptr) {
			node->DetachMember(member);
			::operator delete(member->Packet);
			Planning::RemoveMember(node->PlanningMembers, member);
			::operator delete(member);
			if (node->PlanningMembers.Count == 0) {
				delete node; // the scalar deleting destructor 0x63D9C0
			}
		}
		if (StepsToClosedLoop > 0) {
			--StepsToClosedLoop;
		}
	} else {
		// The loop's first node goes back to the end of the path
		// (DynamicVectorClass::AddItem inlined) and is queued once.
		field_99 = true;
		PlanningNodes.AddItem(node);
		if (node != nullptr && !node->IsPending) {
			node->IsPending = true;
			PlanningNodeClass::PendingNodes.AddItem(node); // 0x63E540
		}
	}

	field_8C = field_8C - 1 < -1 ? -1 : field_8C - 1;
	if (PlanningNodes.Count == 0) {
		// TechnoClass::GetControllingHouse and DecrementPlannedCount
		// inlined.
		TechnoClass * const owner = OwnerUnit;
		int house = owner->Owner->ArrayIndex;
		if (owner->Owner->IsControlledByCurrentPlayer() && HouseClass::CurrentPlayer != nullptr) {
			house = HouseClass::CurrentPlayer->ArrayIndex;
		}
		Planning::DecrementPlannedCount(house);
		int const at = PlannedTechnos.FindItemIndex(owner); // slot 4
		if (at != -1) {
			PlannedTechnos.RemoveItem(at); // 0x63F000
		}
	}
	std::memcpy(packet, taken, sizeof(taken));
	return packet;
}

// gamemd 0x635F80 PlanningTokenClass::~PlanningTokenClass()
// The destructor itself (nothing calls it by address: wave 25b), and the
// second half of 0x636310, which holds it in line.
PlanningTokenClass::~PlanningTokenClass()
{
	if (OwnerUnit != nullptr) {
		OwnerUnit->SetPlanningToken(nullptr);
	}
	if (!ArrayClearing) {
		PlanningTokenClass * self = this;
		Planning::RemoveToken(Array, self); // 0x63EBD0 (in line in 0x636310)
	}
	ClearPath(); // 0x636120 (in line in 0x636310)
	// The node vector's storage goes with its destructor.
}

// gamemd 0x6352D0 PlanningNodeClass::SelectMembers() (?)
void PlanningNodeClass::SelectMembers()
{
	int const count = PlanningMembers.Count; // +0x10, read once
	for (int i = 0; i < count; ++i) {
		TechnoClass * const owner = PlanningMembers.Items[i]->Owner; // +0x04; +0x00
		if (!owner->IsSelected) { // +0x83
			owner->Select(); // slot 83; the answer is not read
		}
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for PlanningBranchClass *: each is
// a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x63ECF0 VectorClass<PlanningBranchClass *>::~VectorClass() (deleting)
// gamemd 0x63ED40 DynamicVectorClass<PlanningBranchClass *>::~DynamicVectorClass() (deleting)
template VectorClass<PlanningBranchClass *>::~VectorClass();
// gamemd 0x63E050 VectorClass<PlanningBranchClass *>::operator==(VectorClass<PlanningBranchClass *> const &) const
template bool VectorClass<PlanningBranchClass *>::operator==(VectorClass<PlanningBranchClass *> const &) const;
// gamemd 0x63E090 VectorClass<PlanningBranchClass *>::SetCapacity(int, PlanningBranchClass * *)
template bool VectorClass<PlanningBranchClass *>::SetCapacity(int, PlanningBranchClass * *);
// gamemd 0x63E230 DynamicVectorClass<PlanningBranchClass *>::SetCapacity(int, PlanningBranchClass * *)
template bool DynamicVectorClass<PlanningBranchClass *>::SetCapacity(int, PlanningBranchClass * *);
// gamemd 0x63DBC0 DynamicVectorClass<PlanningBranchClass *>::Clear()
template void DynamicVectorClass<PlanningBranchClass *>::Clear();
// gamemd 0x63E170 VectorClass<PlanningBranchClass *>::FindItemIndex(PlanningBranchClass * const &) const
template int VectorClass<PlanningBranchClass *>::FindItemIndex(PlanningBranchClass * const &) const;
// gamemd 0x63E2E0 DynamicVectorClass<PlanningBranchClass *>::FindItemIndex(PlanningBranchClass * const &) const
template int DynamicVectorClass<PlanningBranchClass *>::FindItemIndex(PlanningBranchClass * const &) const;
// gamemd 0x63E1B0 VectorClass<PlanningBranchClass *>::GetItemIndex(PlanningBranchClass * const *) const
// gamemd 0x63DBF0 VectorClass<PlanningBranchClass *>::GetItemIndex(PlanningBranchClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<PlanningBranchClass *>::GetItemIndex(PlanningBranchClass * const *) const;
// gamemd 0x63DC10 VectorClass<PlanningBranchClass *>::GetItem(int) const
template PlanningBranchClass * VectorClass<PlanningBranchClass *>::GetItem(int) const;

// The vector functions the executable holds for PlanningMemberClass *: each is
// a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x63EC50 VectorClass<PlanningMemberClass *>::~VectorClass() (deleting)
// gamemd 0x63ECA0 DynamicVectorClass<PlanningMemberClass *>::~DynamicVectorClass() (deleting)
template VectorClass<PlanningMemberClass *>::~VectorClass();
// gamemd 0x63DD40 VectorClass<PlanningMemberClass *>::operator==(VectorClass<PlanningMemberClass *> const &) const
template bool VectorClass<PlanningMemberClass *>::operator==(VectorClass<PlanningMemberClass *> const &) const;
// gamemd 0x63DD80 VectorClass<PlanningMemberClass *>::SetCapacity(int, PlanningMemberClass * *)
template bool VectorClass<PlanningMemberClass *>::SetCapacity(int, PlanningMemberClass * *);
// gamemd 0x63DF20 DynamicVectorClass<PlanningMemberClass *>::SetCapacity(int, PlanningMemberClass * *)
template bool DynamicVectorClass<PlanningMemberClass *>::SetCapacity(int, PlanningMemberClass * *);
// gamemd 0x63DB60 DynamicVectorClass<PlanningMemberClass *>::Clear()
template void DynamicVectorClass<PlanningMemberClass *>::Clear();
// gamemd 0x63DE60 VectorClass<PlanningMemberClass *>::FindItemIndex(PlanningMemberClass * const &) const
template int VectorClass<PlanningMemberClass *>::FindItemIndex(PlanningMemberClass * const &) const;
// gamemd 0x63E020 DynamicVectorClass<PlanningMemberClass *>::FindItemIndex(PlanningMemberClass * const &) const
template int DynamicVectorClass<PlanningMemberClass *>::FindItemIndex(PlanningMemberClass * const &) const;
// gamemd 0x63DEA0 VectorClass<PlanningMemberClass *>::GetItemIndex(PlanningMemberClass * const *) const
// gamemd 0x63DB90 VectorClass<PlanningMemberClass *>::GetItemIndex(PlanningMemberClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<PlanningMemberClass *>::GetItemIndex(PlanningMemberClass * const *) const;
// gamemd 0x63DBB0 VectorClass<PlanningMemberClass *>::GetItem(int) const
template PlanningMemberClass * VectorClass<PlanningMemberClass *>::GetItem(int) const;

// The vector functions the executable holds for PlanningNodeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x63ED90 VectorClass<PlanningNodeClass *>::~VectorClass() (deleting)
// gamemd 0x63EDE0 DynamicVectorClass<PlanningNodeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<PlanningNodeClass *>::~VectorClass();
// gamemd 0x63E310 VectorClass<PlanningNodeClass *>::operator==(VectorClass<PlanningNodeClass *> const &) const
template bool VectorClass<PlanningNodeClass *>::operator==(VectorClass<PlanningNodeClass *> const &) const;
// gamemd 0x63E350 VectorClass<PlanningNodeClass *>::SetCapacity(int, PlanningNodeClass * *)
template bool VectorClass<PlanningNodeClass *>::SetCapacity(int, PlanningNodeClass * *);
// gamemd 0x63E490 DynamicVectorClass<PlanningNodeClass *>::SetCapacity(int, PlanningNodeClass * *)
template bool DynamicVectorClass<PlanningNodeClass *>::SetCapacity(int, PlanningNodeClass * *);
// gamemd 0x63E400 VectorClass<PlanningNodeClass *>::Clear()
template void VectorClass<PlanningNodeClass *>::Clear();
// gamemd 0x63DC20 DynamicVectorClass<PlanningNodeClass *>::Clear()
template void DynamicVectorClass<PlanningNodeClass *>::Clear();
// gamemd 0x63E430 VectorClass<PlanningNodeClass *>::FindItemIndex(PlanningNodeClass * const &) const
template int VectorClass<PlanningNodeClass *>::FindItemIndex(PlanningNodeClass * const &) const;
// gamemd 0x63E620 DynamicVectorClass<PlanningNodeClass *>::FindItemIndex(PlanningNodeClass * const &) const
template int DynamicVectorClass<PlanningNodeClass *>::FindItemIndex(PlanningNodeClass * const &) const;
// gamemd 0x63E470 VectorClass<PlanningNodeClass *>::GetItemIndex(PlanningNodeClass * const *) const
// gamemd 0x63DC50 VectorClass<PlanningNodeClass *>::GetItemIndex(PlanningNodeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<PlanningNodeClass *>::GetItemIndex(PlanningNodeClass * const *) const;
// gamemd 0x63DC70 VectorClass<PlanningNodeClass *>::GetItem(int) const
template PlanningNodeClass * VectorClass<PlanningNodeClass *>::GetItem(int) const;

// The vector functions the executable holds for PlanningTokenClass *: each is
// a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x63EED0 VectorClass<PlanningTokenClass *>::~VectorClass() (deleting)
// gamemd 0x63EF20 DynamicVectorClass<PlanningTokenClass *>::~DynamicVectorClass() (deleting)
template VectorClass<PlanningTokenClass *>::~VectorClass();
// gamemd 0x63E950 VectorClass<PlanningTokenClass *>::operator==(VectorClass<PlanningTokenClass *> const &) const
template bool VectorClass<PlanningTokenClass *>::operator==(VectorClass<PlanningTokenClass *> const &) const;
// gamemd 0x63E990 VectorClass<PlanningTokenClass *>::SetCapacity(int, PlanningTokenClass * *)
template bool VectorClass<PlanningTokenClass *>::SetCapacity(int, PlanningTokenClass * *);
// gamemd 0x63EAD0 DynamicVectorClass<PlanningTokenClass *>::SetCapacity(int, PlanningTokenClass * *)
template bool DynamicVectorClass<PlanningTokenClass *>::SetCapacity(int, PlanningTokenClass * *);
// gamemd 0x63EA40 VectorClass<PlanningTokenClass *>::Clear()
template void VectorClass<PlanningTokenClass *>::Clear();
// gamemd 0x63DCE0 DynamicVectorClass<PlanningTokenClass *>::Clear()
template void DynamicVectorClass<PlanningTokenClass *>::Clear();
// gamemd 0x63EA70 VectorClass<PlanningTokenClass *>::FindItemIndex(PlanningTokenClass * const &) const
template int VectorClass<PlanningTokenClass *>::FindItemIndex(PlanningTokenClass * const &) const;
// gamemd 0x63EC20 DynamicVectorClass<PlanningTokenClass *>::FindItemIndex(PlanningTokenClass * const &) const
template int DynamicVectorClass<PlanningTokenClass *>::FindItemIndex(PlanningTokenClass * const &) const;
// gamemd 0x63EAB0 VectorClass<PlanningTokenClass *>::GetItemIndex(PlanningTokenClass * const *) const
// gamemd 0x63DD10 VectorClass<PlanningTokenClass *>::GetItemIndex(PlanningTokenClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<PlanningTokenClass *>::GetItemIndex(PlanningTokenClass * const *) const;
// gamemd 0x63DD30 VectorClass<PlanningTokenClass *>::GetItem(int) const
template PlanningTokenClass * VectorClass<PlanningTokenClass *>::GetItem(int) const;

// gamemd 0x6378B0 PlanningNodeClass::MarkPending() (?)
void PlanningNodeClass::MarkPending()
{
	if (IsPending) { // +0x1C
		return;
	}
	IsPending = true;
	PendingNodes.AddItem(this); // inline in the original
}

#include "graphics/surface.h"
#include "tactical/tacticalclass.h"
#include "target/targetclass.h"

// The planning mode's small geometry helpers. Each is a __fastcall
// function of its own in the executable (the result in ecx).

// gamemd 0x634510 Planning::SquareAround(RectangleStruct *, int, int, int) (?)
RectangleStruct * Planning::SquareAround(RectangleStruct * result, int size, int x, int y)
{
	// size / 2 rounds toward zero (cdq; sub; sar).
	int const half = size / 2;
	result->X = x - half;
	result->Y = y - half;
	result->Width = size;
	result->Height = size;
	return result;
}

// gamemd 0x6357D0 Planning::Inflate(RectangleStruct *, int) (?)
void Planning::Inflate(RectangleStruct * rect, int amount)
{
	int const twice = amount * 2;
	// Quirk kept: a shrink empties the rectangle only when the (negative)
	// doubled amount is at least the width or the height, not when the
	// shrink is wider than the rectangle.
	if (twice < 0 && (twice >= rect->Width || twice >= rect->Height)) {
		*rect = RectangleStruct{0, 0, 0, 0};
		return;
	}
	rect->X -= amount;
	rect->Y -= amount;
	rect->Width += twice;
	rect->Height += twice;
}

// gamemd 0x6339E0 Planning::ScreenPoint(Point2D *, CoordStruct const *) (?)
Point2D * Planning::ScreenPoint(Point2D * result, CoordStruct const * coords)
{
	Point2D client;
	TacticalClass::Instance->CoordsToClient(coords, &client); // 0x887324; 0x6D2140
	result->X = client.X + DSurface::ViewBounds.X; // 0x886FA0
	result->Y = client.Y + DSurface::ViewBounds.Y; // 0x886FA4
	return result;
}

namespace {

// The object an event's target names (TargetClass::As_Abstract on the
// five bytes in the event).
AbstractClass * TargetObject(EventTarget const & target)
{
	TargetClass held(static_cast<AbstractClass *>(nullptr));
	held.m_ID = target.ID;
	held.m_RTTI = target.RTTI;
	return held.As_Abstract(); // 0x6E6E20
}

} // namespace

// gamemd 0x633BC0 Planning::EventCoords(CoordStruct *, EventClass const *) (?)
CoordStruct * Planning::EventCoords(CoordStruct * result, EventClass const * event)
{
	if (event->Type == EventType::MegaMission) {
		EventClass::MEGAMISSION const & mega = event->MegaMission;
		// The first target that has a kind: Target (+0x0E), Follow (+0x18),
		// Destination (+0x13); its object's centre (slot 22).
		EventTarget const * const target = mega.Target.RTTI != 0 ? &mega.Target // +0x12
			: mega.Follow.RTTI != 0 ? &mega.Follow                               // +0x1C
			: mega.Destination.RTTI != 0 ? &mega.Destination                     // +0x17
			: nullptr;
		if (target != nullptr) {
			if (AbstractClass const * const object = TargetObject(*target)) {
				CoordStruct centre;
				*result = *object->GetCenterCoords(&centre);
				return result;
			}
		}
	}
	*result = CoordStruct{-1, -1, -1};
	return result;
}

// gamemd 0x63AC70 Planning::NodeStanding(PlanningNodeClass *) (?)
int Planning::NodeStanding(PlanningNodeClass * node)
{
	DynamicVectorClass<ObjectClass *> & selected = ObjectClass::CurrentObjects; // 0xA8ECB8
	int const count = selected.Count; // read once
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = selected.Items[i];
		if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) { // +0x14
			continue;
		}
		PlanningTokenClass const * const token = static_cast<TechnoClass *>(object)->GetPlanningToken(); // 0x705D20
		if (token == nullptr) {
			continue;
		}
		if (token->StepsToClosedLoop >= 0) { // +0x94
			return 1;
		}
		PlanningNodeClass * const wanted = node;
		int const index = token->PlanningNodes.FindItemIndex(wanted); // the vector's slot 4
		if (index == -1) {
			return 5;
		}
		int const nodes = token->PlanningNodes.Count; // +0x14
		if (index == nodes - 1) {
			return 2;
		}
		if (index == nodes - 2) {
			return 3;
		}
	}
	return -1;
}

// gamemd 0x637DD0 Planning::QueuePlannedEvent(EventClass) (?)
void Planning::QueuePlannedEvent(EventClass event)
{
	if (event.Type == EventType::MegaMission) {
		EventClass planned = event; // the copy handed on
		planned.MegaMission.IsPlanningEvent = true; // +0x1D
		EventClass::QueueStamped(planned); // 0x6521C0; its answer is dropped
	}
}
