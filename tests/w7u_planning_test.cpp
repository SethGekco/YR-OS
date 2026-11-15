// VERIFIES 0x63F000 (DynamicVectorClass<TechnoClass *>::RemoveItem)
// VERIFIES 0x63EF70 (DynamicVectorClass<PlanningMemberClass *>::RemoveItem)
// VERIFIES 0x63F040 (DynamicVectorClass<PlanningTokenClass *>::RemoveItem)
// VERIFIES 0x63E590 (DynamicVectorClass<PlanningNodeClass *>::RemoveItem)
// VERIFIES 0x63E540 (DynamicVectorClass<PlanningNodeClass *>::AddItem)
// VERIFIES 0x63E140 (VectorClass<PlanningBranchClass *>::Clear)
// VERIFIES 0x63DE30 (VectorClass<PlanningMemberClass *>::Clear)
// VERIFIES 0x63E900 (Planning::RemoveTechno)
// VERIFIES 0x63E5D0 (Planning::RemoveNode)
// VERIFIES 0x63DFD0 (Planning::RemoveMember)
// VERIFIES 0x639F80 (Planning::DecrementPlannedCount)
// VERIFIES 0x637070 (Planning::ResetState)
// VERIFIES 0x637AA0 (Planning::IsActive)
// VERIFIES 0x637DB0 (Planning::AllowsAction)
// VERIFIES 0x63AC60 (Planning::GetUnknownNode_AC4BF0)
// VERIFIES 0x63AAC0 (Planning::RightButtonDown)
// VERIFIES 0x63AB00 (Planning::RightButtonUp)
// VERIFIES 0x637060 (Planning::SetUnknown_AC4B80)
// VERIFIES 0x633AC0 (PlanningBranchClass::PlanningBranchClass)
// VERIFIES 0x634290 (PlanningNodeClass::FindMemberIndex)
// VERIFIES 0x6346B0 (PlanningNodeClass::FindMember)
// VERIFIES 0x6342D0 (PlanningNodeClass::GetMemberOwner)
// VERIFIES 0x6342E0 (PlanningNodeClass::GetMemberPacket)
// VERIFIES 0x634310 (PlanningNodeClass::GetPacketOf)
// VERIFIES 0x634770 (PlanningNodeClass::GetSelectedOwner)
// VERIFIES 0x6347B0 (PlanningNodeClass::GetBranchOf)
// VERIFIES 0x633E70 (PlanningNodeClass::IndexInTokenOf)
// VERIFIES 0x6351A0 (PlanningNodeClass::IsLoopStartOf)
// VERIFIES 0x6351E0 (PlanningNodeClass::DeselectMember)
// VERIFIES 0x635060 (PlanningNodeClass::DetachMember)
// VERIFIES 0x635120 (PlanningNodeClass::ClearBranches)
// VERIFIES 0x635DB0 (PlanningNodeClass::ResetCurrent)
// VERIFIES 0x635310 (PlanningNodeClass::DeselectOwners)
// VERIFIES 0x6340B0 (PlanningNodeClass::RemoveMember)
// VERIFIES 0x63D9C0 (PlanningNodeClass::~PlanningNodeClass)
// VERIFIES 0x635F20 (PlanningTokenClass::PlanningTokenClass)
// VERIFIES 0x636570 (PlanningTokenClass::HasNodes)
// VERIFIES 0x636DC0 (PlanningTokenClass::GetNodeCount)
// VERIFIES 0x636E00 (PlanningTokenClass::AddNode)
// VERIFIES 0x636E60 (PlanningTokenClass::GetNode)
// VERIFIES 0x636EB0 (PlanningTokenClass::GetLastNode)
// VERIFIES 0x636310 (PlanningTokenClass::Destroy)
// VERIFIES 0x636590 (PlanningTokenClass::TakeNextPacket)
// VERIFIES 0x6385C0 (TechnoClass::TryNextPlanningTokenNode)
// VERIFIES 0x6386E0 (TechnoClass::ClearPlanningTokens)
// VERIFIES 0x709A40 (TechnoClass::EnterIdleMode)
// Expected values by hand from the pseudocode and the disassembly.
#include "fakes.h"
#include "event/eventclass.h"
#include "house/houseclass.h"
#include "planning/planningtokenclass.h"
#include "runtime/noticesink.h"
#include "session/sessionclass.h"
#include "temporal/temporalclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

template<class T>
T * Fake(int n)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(0x1000 + n * 0x100));
}

EventClass * NewPacket(unsigned char seed)
{
	unsigned char * const bytes = static_cast<unsigned char *>(::operator new(sizeof(EventClass)));
	for (unsigned i = 0; i < sizeof(EventClass); ++i) {
		bytes[i] = static_cast<unsigned char>(seed + i);
	}
	return reinterpret_cast<EventClass *>(bytes);
}

PlanningMemberClass * NewMember(TechnoClass * owner, unsigned char seed)
{
	PlanningMemberClass * const member = new PlanningMemberClass;
	member->Owner = owner;
	member->Packet = NewPacket(seed);
	return member;
}

void TestVectors()
{
	{
		DynamicVectorClass<TechnoClass *> list;
		for (int i = 0; i < 4; ++i) {
			list.AddItem(Fake<TechnoClass>(i));
		}
		Check("techno RemoveItem past the end", !list.RemoveItem(4) && list.Count == 4);
		Check("techno RemoveItem", list.RemoveItem(1) && list.Count == 3 && list.Items[0] == Fake<TechnoClass>(0) &&
			list.Items[1] == Fake<TechnoClass>(2) && list.Items[2] == Fake<TechnoClass>(3));
		Check("RemoveTechno of a stranger", !Planning::RemoveTechno(list, Fake<TechnoClass>(1)) && list.Count == 3);
		Check("RemoveTechno", Planning::RemoveTechno(list, Fake<TechnoClass>(0)) && list.Count == 2 &&
			list.Items[0] == Fake<TechnoClass>(2) && list.Items[1] == Fake<TechnoClass>(3));
		Check("RemoveTechno of the last", Planning::RemoveTechno(list, Fake<TechnoClass>(3)) && list.Count == 1 &&
			list.Items[0] == Fake<TechnoClass>(2));
	}
	{
		DynamicVectorClass<PlanningMemberClass *> list;
		for (int i = 0; i < 3; ++i) {
			list.AddItem(Fake<PlanningMemberClass>(i));
		}
		Check("member RemoveItem", list.RemoveItem(0) && list.Count == 2 && list.Items[0] == Fake<PlanningMemberClass>(1) &&
			list.Items[1] == Fake<PlanningMemberClass>(2));
		Check("member RemoveItem at the count", !list.RemoveItem(2) && list.Count == 2);
		Check("RemoveMember", Planning::RemoveMember(list, Fake<PlanningMemberClass>(2)) && list.Count == 1 &&
			list.Items[0] == Fake<PlanningMemberClass>(1));
		Check("RemoveMember of a stranger", !Planning::RemoveMember(list, Fake<PlanningMemberClass>(2)) && list.Count == 1);
		VectorClass<PlanningMemberClass *> & base = list;
		base.VectorClass<PlanningMemberClass *>::Clear();
		// The base body: the storage goes, the count is the derived class's.
		Check("member vector Clear", list.Items == nullptr && list.Capacity == 0 && !list.IsAllocated && list.Count == 1);
		list.Count = 0;
	}
	{
		DynamicVectorClass<PlanningTokenClass *> list;
		for (int i = 0; i < 3; ++i) {
			list.AddItem(Fake<PlanningTokenClass>(i));
		}
		Check("token RemoveItem", list.RemoveItem(2) && list.Count == 2 && list.Items[0] == Fake<PlanningTokenClass>(0) &&
			list.Items[1] == Fake<PlanningTokenClass>(1));
	}
	{
		DynamicVectorClass<PlanningNodeClass *> list;
		list.CapacityIncrement = 2;
		bool added = true;
		for (int i = 0; i < 5; ++i) {
			added = added && list.AddItem(Fake<PlanningNodeClass>(i));
		}
		Check("node AddItem grows by the increment", added && list.Count == 5 && list.Capacity == 6 &&
			list.Items[4] == Fake<PlanningNodeClass>(4));
		list.CapacityIncrement = 0;
		list.AddItem(Fake<PlanningNodeClass>(5));
		Check("node AddItem refuses a full vector without increment",
			!list.AddItem(Fake<PlanningNodeClass>(6)) && list.Count == 6);
		Check("node RemoveItem", list.RemoveItem(3) && list.Count == 5 && list.Items[3] == Fake<PlanningNodeClass>(4) &&
			list.Items[4] == Fake<PlanningNodeClass>(5));
		Check("RemoveNode", Planning::RemoveNode(list, Fake<PlanningNodeClass>(0)) && list.Count == 4 &&
			list.Items[0] == Fake<PlanningNodeClass>(1));
		Check("RemoveNode of a stranger", !Planning::RemoveNode(list, Fake<PlanningNodeClass>(0)) && list.Count == 4);
	}
	{
		// A caller's block is not freed and stays in Items (the quirk of
		// the template body).
		PlanningBranchClass * block[2] = {};
		VectorClass<PlanningBranchClass *> borrowed(2, block);
		borrowed.Clear();
		Check("branch vector Clear keeps a borrowed block", borrowed.Items == block && borrowed.Capacity == 0 && !borrowed.IsAllocated);
		VectorClass<PlanningBranchClass *> owned(3, nullptr);
		Check("branch vector owns its block", owned.IsAllocated && owned.Capacity == 3);
		owned.Clear();
		Check("branch vector Clear", owned.Items == nullptr && owned.Capacity == 0 && !owned.IsAllocated);
	}
}

void TestState()
{
	PlanningTokenClass::PlannedCount[3] = 2;
	PlanningTokenClass::PlannedCount[23] = 1;
	Planning::DecrementPlannedCount(3);
	Check("count lowered", PlanningTokenClass::PlannedCount[3] == 1);
	Planning::DecrementPlannedCount(3);
	Planning::DecrementPlannedCount(3);
	Check("count stops at 0", PlanningTokenClass::PlannedCount[3] == 0);
	Planning::DecrementPlannedCount(24);
	Planning::DecrementPlannedCount(-1);
	Check("out of range leaves the table", PlanningTokenClass::PlannedCount[23] == 1 && PlanningTokenClass::PlannedCount[0] == 0);
	Planning::DecrementPlannedCount(23);
	Check("last index", PlanningTokenClass::PlannedCount[23] == 0);

	int const savedSelected = ObjectClass::CurrentObjects.Count;
	ObjectClass::CurrentObjects.Count = 0;
	PlanningNodeClass * const node = Fake<PlanningNodeClass>(7);
	PlanningNodeClass::PlanningModeActive = true;
	Check("active", Planning::IsActive());
	Check("action 4 refused while planning", !Planning::AllowsAction(4) && Planning::AllowsAction(3) && Planning::AllowsAction(5));
	PlanningNodeClass::unknown_AC4BF0 = node;
	Check("node read back", Planning::GetUnknownNode_AC4BF0() == node);
	Planning::RightButtonDown(100, 200);
	Check("press remembered", Planning::RightDownX == 100 && Planning::RightDownY == 200 && Planning::RightButtonIsDown);
	Planning::RightButtonUp(104, 200);
	Check("release 4 away keeps the node", PlanningNodeClass::unknown_AC4BF0 == node && !Planning::RightButtonIsDown);
	Planning::RightButtonUp(103, 197);
	Check("release 3 away drops the node", PlanningNodeClass::unknown_AC4BF0 == nullptr);
	PlanningNodeClass::unknown_AC4BF0 = node;
	Planning::RightButtonUp(100, 204);
	Check("release 4 below keeps the node", PlanningNodeClass::unknown_AC4BF0 == node);
	ObjectClass::CurrentObjects.Count = 1;
	Planning::RightButtonDown(50, 60);
	Check("press with a selection is not tracked", Planning::RightDownX == -1 && Planning::RightDownY == -1 && Planning::RightButtonIsDown);
	Planning::RightButtonUp(-1, -1);
	Check("release with a selection keeps the node", PlanningNodeClass::unknown_AC4BF0 == node);
	ObjectClass::CurrentObjects.Count = 0;
	PlanningNodeClass::PlanningModeActive = false;
	Check("action 4 allowed outside planning", Planning::AllowsAction(4) && !Planning::IsActive());
	Planning::RightButtonDown(50, 60);
	Check("press outside planning is not tracked", Planning::RightDownX == -1 && Planning::RightDownY == -1);
	Planning::RightButtonUp(-1, -1);
	Check("release outside planning keeps the node", PlanningNodeClass::unknown_AC4BF0 == node);

	PlanningNodeClass::PlanningModeActive = true;
	PlanningTokenClass::ArrayClearing = true;
	PlanningNodeClass::unknown_AC4CCC = node;
	PlanningNodeClass::unknown_AC4C38 = node;
	Planning::RightDownX = 5;
	Planning::RightDownY = 6;
	Planning::RightButtonIsDown = true;
	Planning::ResetState();
	Check("ResetState", !PlanningNodeClass::PlanningModeActive && !PlanningTokenClass::ArrayClearing &&
		PlanningNodeClass::unknown_AC4CCC == nullptr && PlanningNodeClass::unknown_AC4C38 == nullptr &&
		PlanningNodeClass::unknown_AC4BF0 == nullptr && Planning::RightDownX == 0 && Planning::RightDownY == 0 &&
		!Planning::RightButtonIsDown);
	struct Marker : INoticeSink
	{
	} marker;
	Planning::SetUnknown_AC4B80(&marker);
	Check("0xAC4B80 set", Planning::unknown_AC4B80 == &marker);
	Planning::SetUnknown_AC4B80(nullptr);
	ObjectClass::CurrentObjects.Count = savedSelected;
}

void TestNode()
{
	TechnoClass * const t1 = Fake<TechnoClass>(1);
	TechnoClass * const t2 = Fake<TechnoClass>(2);
	TechnoClass * const t3 = Fake<TechnoClass>(3);
	TechnoClass * const t4 = Fake<TechnoClass>(4);

	PlanningBranchClass fresh;
	Check("branch starts empty", fresh.Packet[0] == 0 && fresh.MemberCount == 0 && fresh.unknown_74 == -1);

	PlanningNodeClass * const node = new PlanningNodeClass;
	PlanningMemberClass * const m1 = NewMember(t1, 10);
	PlanningMemberClass * const m2 = NewMember(t2, 20);
	PlanningMemberClass * const m3 = NewMember(t3, 30);
	node->PlanningMembers.AddItem(m1);
	node->PlanningMembers.AddItem(m2);
	node->PlanningMembers.AddItem(m3);
	PlanningBranchClass * const b0 = new PlanningBranchClass;
	PlanningBranchClass * const b1 = new PlanningBranchClass;
	node->PlanningBranches.AddItem(b0);
	node->PlanningBranches.AddItem(b1);
	m1->Branch = 0;
	m2->Branch = 0;
	m3->Branch = 1;
	b0->MemberCount = 2;
	b1->MemberCount = 1;
	m2->Selected = true;
	m3->Selected = true;
	node->SelectedCount = 2;

	Check("FindMemberIndex", node->FindMemberIndex(t1) == 0 && node->FindMemberIndex(t3) == 2 && node->FindMemberIndex(t4) == -1);
	Check("FindMember", node->FindMember(t2) == m2 && node->FindMember(t4) == nullptr);
	Check("GetMemberOwner", node->GetMemberOwner(0) == t1 && node->GetMemberOwner(2) == t3);
	Check("GetSelectedOwner", node->GetSelectedOwner() == t2);
	Check("GetBranchOf", node->GetBranchOf(t1) == b0 && node->GetBranchOf(t3) == b1 && node->GetBranchOf(t4) == nullptr);

	unsigned char out[sizeof(EventClass) + 1];
	std::memset(out, 0xEE, sizeof(out));
	node->GetMemberPacket(reinterpret_cast<EventClass *>(out), 1);
	Check("GetMemberPacket copies 0x6F bytes", out[0] == 20 && out[0x6E] == static_cast<unsigned char>(20 + 0x6E) && out[0x6F] == 0xEE);
	std::memset(out, 0xEE, sizeof(out));
	node->GetPacketOf(reinterpret_cast<EventClass *>(out), t3);
	Check("GetPacketOf copies 0x6F bytes", out[0] == 30 && out[0x6E] == static_cast<unsigned char>(30 + 0x6E) && out[0x6F] == 0xEE);
	std::memset(out, 0xEE, sizeof(out));
	node->GetPacketOf(reinterpret_cast<EventClass *>(out), t4);
	Check("GetPacketOf of a stranger copies nothing", out[0] == 0xEE);

	// DeselectMember.
	node->unknown_B0 = 5;
	node->DeselectMember(m2);
	Check("DeselectMember", !m2->Selected && node->SelectedCount == 1 && node->unknown_B0 == 5);
	// Unconditional: an unselected member lowers the count as well.
	node->DeselectMember(m1);
	Check("DeselectMember of an unselected member", node->SelectedCount == 0 && node->unknown_B0 == -1);
	node->SelectedCount = 1;
	node->unknown_B0 = 5;

	// DetachMember: m3 is selected and alone on branch 1.
	b1->unknown_74 = 7;
	node->unknown_B4 = 9;
	int const pendingBefore = PlanningNodeClass::PendingNodes.Count;
	node->DetachMember(m3);
	Check("DetachMember deselects", !m3->Selected && node->SelectedCount == 0 && node->unknown_B0 == -1);
	Check("DetachMember leaves the branch", m3->Branch == -1 && b1->MemberCount == 0 && b1->unknown_74 == -1 && node->unknown_B4 == -1);
	Check("DetachMember queues the node", node->IsPending && PlanningNodeClass::PendingNodes.Count == pendingBefore + 1 &&
		PlanningNodeClass::PendingNodes.Items[pendingBefore] == node);
	b0->unknown_74 = 3;
	node->unknown_B4 = 4;
	node->DetachMember(m1);
	Check("DetachMember with company on the branch", m1->Branch == -1 && b0->MemberCount == 1 && b0->unknown_74 == -1 &&
		node->unknown_B4 == -1 && PlanningNodeClass::PendingNodes.Count == pendingBefore + 1 && node->SelectedCount == 0);
	// A pending node is not queued twice.
	node->DetachMember(m2);
	Check("DetachMember does not queue twice", b0->MemberCount == 0 && PlanningNodeClass::PendingNodes.Count == pendingBefore + 1);
	node->unknown_B4 = 4;
	node->DetachMember(m2);
	Check("DetachMember without a branch", node->unknown_B4 == 4 && m2->Branch == -1);

	// ResetCurrent.
	b0->unknown_74 = 1;
	b1->unknown_74 = 2;
	node->unknown_AC = 6;
	node->unknown_B4 = 8;
	node->ResetCurrent(false);
	Check("ResetCurrent", node->unknown_B4 == -1 && b0->unknown_74 == 1 && b1->unknown_74 == 2 && node->unknown_AC == 6);
	node->unknown_B4 = 8;
	node->ResetCurrent(true);
	Check("ResetCurrent of all", node->unknown_B4 == -1 && b0->unknown_74 == -1 && b1->unknown_74 == -1 && node->unknown_AC == -1);

	// ClearBranches.
	m1->Branch = 0;
	m2->Branch = 1;
	m2->Selected = true;
	node->SelectedCount = 1;
	node->unknown_B0 = 2;
	node->ClearBranches();
	Check("ClearBranches drops the branches", node->PlanningBranches.Count == 0 && node->PlanningBranches.Capacity == 0 &&
		node->PlanningBranches.Items == nullptr);
	Check("ClearBranches resets the members", m1->Branch == -1 && m2->Branch == -1 && !m2->Selected && node->SelectedCount == 0 &&
		node->unknown_B0 == -1);

	// RemoveMember: the node stays while it has members and deletes itself
	// with the last one.
	int const list1Before = PlanningNodeClass::Unknown1.Count;
	int const list2Before = PlanningNodeClass::Unknown2.Count;
	PlanningNodeClass::Unknown1.AddItem(node);
	PlanningNodeClass::Unknown2.AddItem(node);
	PlanningNodeClass::unknown_AC4CCC = node;
	PlanningNodeClass::unknown_AC4C38 = Fake<PlanningNodeClass>(9);
	PlanningNodeClass::unknown_AC4BF0 = node;
	node->RemoveMember(t4);
	Check("RemoveMember of a stranger", node->PlanningMembers.Count == 3);
	// With a branch: the branch empties and the node is already pending.
	PlanningBranchClass * const b2 = new PlanningBranchClass;
	node->PlanningBranches.AddItem(b2);
	b2->MemberCount = 1;
	b2->unknown_74 = 5;
	m2->Branch = 0;
	m2->Selected = true;
	node->SelectedCount = 1;
	node->unknown_B0 = 3;
	node->unknown_B4 = 3;
	node->RemoveMember(t2);
	Check("RemoveMember takes the member out", node->PlanningMembers.Count == 2 && node->PlanningMembers.Items[0] == m1 &&
		node->PlanningMembers.Items[1] == m3);
	Check("RemoveMember detaches it", node->SelectedCount == 0 && node->unknown_B0 == -1 && node->unknown_B4 == -1 &&
		b2->MemberCount == 0 && b2->unknown_74 == -1 && PlanningNodeClass::PendingNodes.Count == pendingBefore + 1);
	node->RemoveMember(t1);
	Check("node alive with one member", node->PlanningMembers.Count == 1 && PlanningNodeClass::Unknown1.Count == list1Before + 1);
	node->RemoveMember(t3);
	Check("empty node leaves the lists", PlanningNodeClass::Unknown1.Count == list1Before &&
		PlanningNodeClass::Unknown2.Count == list2Before && PlanningNodeClass::PendingNodes.Count == pendingBefore);
	Check("empty node leaves the pointers it was in", PlanningNodeClass::unknown_AC4CCC == nullptr &&
		PlanningNodeClass::unknown_AC4C38 == Fake<PlanningNodeClass>(9) && PlanningNodeClass::unknown_AC4BF0 == nullptr);

	// The destructor alone.
	PlanningNodeClass * const second = new PlanningNodeClass;
	second->PlanningBranches.AddItem(new PlanningBranchClass);
	PlanningNodeClass::PendingNodes.AddItem(second);
	PlanningNodeClass::Unknown2.AddItem(second);
	PlanningNodeClass::unknown_AC4C38 = second;
	PlanningNodeClass::unknown_AC4CCC = Fake<PlanningNodeClass>(9);
	delete second;
	Check("destructor leaves the lists", PlanningNodeClass::PendingNodes.Count == pendingBefore &&
		PlanningNodeClass::Unknown2.Count == list2Before && PlanningNodeClass::Unknown1.Count == list1Before);
	Check("destructor clears its pointer only", PlanningNodeClass::unknown_AC4C38 == nullptr &&
		PlanningNodeClass::unknown_AC4CCC == Fake<PlanningNodeClass>(9));
	PlanningNodeClass::unknown_AC4CCC = nullptr;
}

void TestToken()
{
	int const savedMode = SessionClass::Instance.GameMode;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	int const savedSelected = ObjectClass::CurrentObjects.Count;
	SessionClass::Instance.GameMode = 3; // not a campaign: only the player's own house is controlled
	HouseClass::CurrentPlayer = nullptr;

	static HouseClass house;
	static HouseClass player;
	house.ArrayIndex = 3;
	player.ArrayIndex = 5;
	static FakeTechno techno;
	static FakeTechno other;
	techno.Owner = &house;
	other.Owner = &house;

	// The constructor.
	PlanningTokenClass * const token = new PlanningTokenClass(&techno);
	Check("token constructor", token->OwnerUnit == &techno && token->PlanningNodes.Count == 0 && !token->field_1C &&
		token->LastPacket[0] == 0 && token->field_8C == -1 && token->ClosedLoopNodeCount == -1 && token->StepsToClosedLoop == -1 &&
		!token->field_98 && !token->field_99 && token->PlanningNodes.CapacityIncrement == 10);
	Check("empty token", !token->HasNodes() && token->GetNodeCount() == 0 && token->GetNode(0) == nullptr &&
		token->GetLastNode() == nullptr);

	PlanningNodeClass * const n1 = new PlanningNodeClass;
	PlanningNodeClass * const n2 = new PlanningNodeClass;
	PlanningNodeClass * const n3 = new PlanningNodeClass;
	token->AddNode(n1);
	// The first node becomes the current one (index 0), and a current
	// index of 0 answers "no nodes".
	Check("AddNode sets the current node", token->field_8C == 0 && token->GetNodeCount() == 1 && !token->HasNodes());
	token->AddNode(n2);
	token->AddNode(n3);
	Check("AddNode keeps the current node", token->field_8C == 0 && token->GetNodeCount() == 3);
	token->field_8C = 2;
	Check("HasNodes with a current node", token->HasNodes());
	token->field_8C = -1;
	Check("HasNodes with none current", token->HasNodes());
	Check("GetNode", token->GetNode(0) == n1 && token->GetNode(2) == n3 && token->GetNode(-1) == nullptr);
	Check("GetNode past the end without a loop", token->GetNode(3) == nullptr);
	token->StepsToClosedLoop = 1;
	token->ClosedLoopNodeCount = 2;
	// (3 - 1) % 2 + 1 = 1, (4 - 1) % 2 + 1 = 2, (5 - 1) % 2 + 1 = 1.
	Check("GetNode around the loop", token->GetNode(3) == n2 && token->GetNode(4) == n3 && token->GetNode(5) == n2);
	token->StepsToClosedLoop = 0;
	token->ClosedLoopNodeCount = 3;
	Check("GetNode around a loop from the start", token->GetNode(3) == n1 && token->GetNode(7) == n2);
	Check("GetLastNode", token->GetLastNode() == n3);

	// A node's place in the techno's token.
	techno.SetPlanningToken(token);
	token->StepsToClosedLoop = 1;
	Check("IndexInTokenOf", n1->IndexInTokenOf(&techno) == 0 && n3->IndexInTokenOf(&techno) == 2);
	PlanningNodeClass stranger;
	Check("IndexInTokenOf of a foreign node", stranger.IndexInTokenOf(&techno) == -1);
	Check("IsLoopStartOf", n2->IsLoopStartOf(&techno) && !n1->IsLoopStartOf(&techno));
	// A foreign node (-1) matches a token without a loop (-1).
	token->StepsToClosedLoop = -1;
	Check("IsLoopStartOf of a foreign node without a loop", stranger.IsLoopStartOf(&techno));

	// DeselectOwners: only selected owners are deselected.
	n1->PlanningMembers.AddItem(NewMember(&techno, 1));
	n1->PlanningMembers.AddItem(NewMember(&other, 2));
	n2->PlanningMembers.AddItem(NewMember(&techno, 3));
	n3->PlanningMembers.AddItem(NewMember(&other, 4));
	techno.IsSelected = true;
	ObjectClass::CurrentObjects.AddItem(&techno);
	int const selectedBefore = ObjectClass::CurrentObjects.Count;
	n1->DeselectOwners();
	Check("DeselectOwners", !techno.IsSelected && !other.IsSelected && ObjectClass::CurrentObjects.Count == selectedBefore - 1);

	// Destroy: the owner leaves every node; n2 empties and goes; the
	// house's count drops; the token leaves the array.
	int const tokensBefore = PlanningTokenClass::Array.Count;
	PlanningTokenClass::Array.AddItem(token);
	int const list1Before = PlanningNodeClass::Unknown1.Count;
	PlanningNodeClass::Unknown1.AddItem(n2);
	PlanningTokenClass::PlannedTechnos.AddItem(&other);
	PlanningTokenClass::PlannedTechnos.AddItem(&techno);
	int const plannedBefore = PlanningTokenClass::PlannedTechnos.Count;
	PlanningTokenClass::PlannedCount[3] = 2;
	PlanningTokenClass::PlannedCount[5] = 4;
	token->Destroy();
	Check("Destroy takes the owner out of the nodes", n1->PlanningMembers.Count == 1 && n1->PlanningMembers.Items[0]->Owner == &other &&
		n3->PlanningMembers.Count == 1);
	Check("Destroy deletes the emptied node", PlanningNodeClass::Unknown1.Count == list1Before);
	Check("Destroy lowers the owner's house count", PlanningTokenClass::PlannedCount[3] == 1 && PlanningTokenClass::PlannedCount[5] == 4);
	Check("Destroy takes the owner off the planned list", PlanningTokenClass::PlannedTechnos.Count == plannedBefore - 1 &&
		PlanningTokenClass::PlannedTechnos.FindItemIndex(&techno) == -1);
	Check("Destroy takes the token out of the array", PlanningTokenClass::Array.Count == tokensBefore);
	// Quirk: the owner's pointer is left alone.
	Check("Destroy leaves the owner's pointer", techno.GetPlanningToken() == token);
	techno.SetPlanningToken(nullptr);

	// A house the player controls counts under the player's index.
	HouseClass::CurrentPlayer = &house;
	house.ArrayIndex = 5;
	PlanningTokenClass * const mine = new PlanningTokenClass(&other);
	mine->AddNode(n1);
	mine->Destroy();
	Check("Destroy with the player's house", PlanningTokenClass::PlannedCount[5] == 3 &&
		PlanningTokenClass::PlannedTechnos.Count == plannedBefore - 2);
	// n1 emptied and deleted itself; n3 still holds `other`.
	house.ArrayIndex = 3;
	HouseClass::CurrentPlayer = nullptr;

	// The destructor alone (the second half of 0x636310): with nodes it
	// goes through RemoveMember and GetControllingHouse.
	PlanningTokenClass * const last = new PlanningTokenClass(&other);
	other.SetPlanningToken(last);
	last->AddNode(n3);
	PlanningTokenClass::Array.AddItem(last);
	PlanningTokenClass::PlannedTechnos.AddItem(&other);
	int const list2Before = PlanningNodeClass::Unknown2.Count;
	PlanningNodeClass::Unknown2.AddItem(n3);
	PlanningTokenClass::PlannedCount[3] = 1;
	delete last;
	Check("destructor clears the owner's pointer", other.GetPlanningToken() == nullptr);
	Check("destructor empties and deletes the node", PlanningNodeClass::Unknown2.Count == list2Before);
	Check("destructor lowers the count and the lists", PlanningTokenClass::PlannedCount[3] == 0 &&
		PlanningTokenClass::PlannedTechnos.FindItemIndex(&other) == -1 && PlanningTokenClass::Array.Count == tokensBefore);

	// While the array is torn down a token stays in it.
	PlanningTokenClass * const kept = new PlanningTokenClass(nullptr);
	PlanningTokenClass::Array.AddItem(kept);
	PlanningTokenClass::ArrayClearing = true;
	delete kept;
	Check("token stays in the array while it is cleared", PlanningTokenClass::Array.Count == tokensBefore + 1);
	PlanningTokenClass::ArrayClearing = false;
	PlanningTokenClass::Array.Count = tokensBefore;

	ObjectClass::CurrentObjects.Count = savedSelected;
	HouseClass::CurrentPlayer = savedPlayer;
	SessionClass::Instance.GameMode = savedMode;
}

// Whether the 0x6F bytes at `bytes` are the pattern NewPacket(seed) wrote.
bool IsPacket(void const * bytes, unsigned char seed)
{
	unsigned char const * const p = static_cast<unsigned char const *>(bytes);
	for (unsigned i = 0; i < sizeof(EventClass); ++i) {
		if (p[i] != static_cast<unsigned char>(seed + i)) {
			return false;
		}
	}
	return true;
}

// A techno whose slots 268 and 308 the test decides.
class IdleTechno : public FakeTechno
{
public:
	bool RefreshMegaMission() override
	{
		++MegaAsked;
		return Mega;
	}
	bool Mega = false;
	int MegaAsked = 0;
};

void TestPackets()
{
	int const savedMode = SessionClass::Instance.GameMode;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	SessionClass::Instance.GameMode = 3; // not a campaign: only the player's own house is controlled
	HouseClass::CurrentPlayer = nullptr;

	static HouseClass house;
	static HouseClass player;
	house.ArrayIndex = 2;
	player.ArrayIndex = 6;
	static IdleTechno techno;
	static IdleTechno other;
	techno.Owner = &house;
	other.Owner = &house;
	int const plannedBefore = PlanningTokenClass::PlannedTechnos.Count;
	int const pendingBefore = PlanningNodeClass::PendingNodes.Count;
	int const list1Before = PlanningNodeClass::Unknown1.Count;

	// --- TakeNextPacket without a loop: three nodes, the first shared.
	{
		PlanningTokenClass * const token = new PlanningTokenClass(&techno);
		techno.SetPlanningToken(token);
		PlanningNodeClass * const n1 = new PlanningNodeClass;
		PlanningNodeClass * const n2 = new PlanningNodeClass;
		PlanningNodeClass * const n3 = new PlanningNodeClass;
		n1->PlanningMembers.AddItem(NewMember(&other, 0x40));
		n1->PlanningMembers.AddItem(NewMember(&techno, 0x10));
		n2->PlanningMembers.AddItem(NewMember(&techno, 0x20));
		n3->PlanningMembers.AddItem(NewMember(&techno, 0x30));
		token->AddNode(n1);
		token->AddNode(n2);
		token->AddNode(n3);
		token->field_8C = 2;
		PlanningNodeClass::Unknown1.AddItem(n2); // to see n2 die
		PlanningNodeClass::Unknown1.AddItem(n3);
		PlanningTokenClass::PlannedTechnos.AddItem(&techno);
		PlanningTokenClass::PlannedCount[2] = 3;
		PlanningTokenClass::PlannedCount[6] = 5;

		unsigned char out[sizeof(EventClass)] = {};
		EventClass * const result = token->TakeNextPacket(reinterpret_cast<EventClass *>(out));
		Check("TakeNextPacket answers its argument", result == reinterpret_cast<EventClass *>(out));
		Check("TakeNextPacket copies the owner's order", IsPacket(out, 0x10) && IsPacket(token->LastPacket, 0x10));
		Check("TakeNextPacket drops the first node", token->PlanningNodes.Count == 2 && token->PlanningNodes.Items[0] == n2 &&
			token->PlanningNodes.Items[1] == n3);
		Check("TakeNextPacket takes the owner out of the node", n1->PlanningMembers.Count == 1 &&
			n1->PlanningMembers.Items[0]->Owner == &other);
		// -1 stays -1 (only a positive count of steps drops); 2 - 1 = 1.
		Check("TakeNextPacket counters, first", token->StepsToClosedLoop == -1 && token->field_8C == 1 && !token->field_99);
		Check("TakeNextPacket keeps the planned lists while nodes remain", PlanningTokenClass::PlannedCount[2] == 3 &&
			PlanningTokenClass::PlannedTechnos.Count == plannedBefore + 1);

		token->TakeNextPacket(reinterpret_cast<EventClass *>(out));
		Check("TakeNextPacket second order", IsPacket(out, 0x20) && IsPacket(token->LastPacket, 0x20) &&
			token->PlanningNodes.Count == 1 && token->PlanningNodes.Items[0] == n3 && token->field_8C == 0);
		Check("TakeNextPacket deletes the emptied node", PlanningNodeClass::Unknown1.Count == list1Before + 1 &&
			PlanningNodeClass::Unknown1.Items[list1Before] == n3);

		token->TakeNextPacket(reinterpret_cast<EventClass *>(out));
		// 0 - 1 = -1; a further step would stay at -1.
		Check("TakeNextPacket last order", IsPacket(out, 0x30) && token->PlanningNodes.Count == 0 && token->field_8C == -1 &&
			PlanningNodeClass::Unknown1.Count == list1Before);
		Check("TakeNextPacket with the path used up", PlanningTokenClass::PlannedCount[2] == 2 &&
			PlanningTokenClass::PlannedCount[6] == 5 && PlanningTokenClass::PlannedTechnos.Count == plannedBefore);
		techno.SetPlanningToken(nullptr);
		delete token;
		// n1 still holds `other`.
		PlanningMemberClass * const left = n1->PlanningMembers.Items[0];
		::operator delete(left->Packet);
		::operator delete(left);
		n1->PlanningMembers.Count = 0;
		delete n1;
	}

	// --- TakeNextPacket with a loop: two steps to it, then round and
	// round. The player's house counts under the player's index.
	{
		HouseClass::CurrentPlayer = &house;
		PlanningTokenClass * const token = new PlanningTokenClass(&techno);
		techno.SetPlanningToken(token);
		PlanningNodeClass * const n1 = new PlanningNodeClass;
		PlanningNodeClass * const n2 = new PlanningNodeClass;
		PlanningNodeClass * const n3 = new PlanningNodeClass;
		n1->PlanningMembers.AddItem(NewMember(&techno, 0x50));
		n2->PlanningMembers.AddItem(NewMember(&techno, 0x60));
		n3->PlanningMembers.AddItem(NewMember(&techno, 0x70));
		token->AddNode(n1);
		token->AddNode(n2);
		token->AddNode(n3);
		token->field_8C = -1;
		token->StepsToClosedLoop = 2;
		token->ClosedLoopNodeCount = 1;
		PlanningTokenClass::PlannedTechnos.AddItem(&techno);
		PlanningTokenClass::PlannedCount[2] = 3;

		unsigned char out[sizeof(EventClass)] = {};
		token->TakeNextPacket(reinterpret_cast<EventClass *>(out));
		Check("loop: first step", IsPacket(out, 0x50) && token->StepsToClosedLoop == 1 && token->PlanningNodes.Count == 2 &&
			token->field_8C == -1);
		token->TakeNextPacket(reinterpret_cast<EventClass *>(out));
		Check("loop: second step", IsPacket(out, 0x60) && token->StepsToClosedLoop == 0 && token->PlanningNodes.Count == 1 &&
			token->PlanningNodes.Items[0] == n3 && !token->field_99);
		// At the loop the node goes back to the end and keeps its member.
		token->TakeNextPacket(reinterpret_cast<EventClass *>(out));
		Check("loop: the node returns to the end", IsPacket(out, 0x70) && token->StepsToClosedLoop == 0 &&
			token->PlanningNodes.Count == 1 && token->PlanningNodes.Items[0] == n3 && token->field_99);
		Check("loop: the member stays", n3->PlanningMembers.Count == 1 && n3->PlanningMembers.Items[0]->Owner == &techno);
		Check("loop: the node is queued once", n3->IsPending && PlanningNodeClass::PendingNodes.Count == pendingBefore + 1 &&
			PlanningNodeClass::PendingNodes.Items[pendingBefore] == n3);
		token->TakeNextPacket(reinterpret_cast<EventClass *>(out));
		Check("loop: round again", IsPacket(out, 0x70) && token->PlanningNodes.Count == 1 &&
			PlanningNodeClass::PendingNodes.Count == pendingBefore + 1);
		Check("loop: the planned lists are kept", PlanningTokenClass::PlannedCount[2] == 3 &&
			PlanningTokenClass::PlannedTechnos.Count == plannedBefore + 1);

		// --- ClearPlanningTokens.
		TechnoClass::ClearPlanningTokens(nullptr, nullptr); // nothing, and no fault
		static IdleTechno bare;
		bare.Owner = &house;
		TechnoClass::ClearPlanningTokens(&bare, nullptr); // no token: nothing

		// A planning event leaves the path alone and only ends the wait.
		unsigned char event[sizeof(EventClass)] = {};
		event[0x1D] = 2;
		token->field_1C = true;
		TechnoClass::ClearPlanningTokens(&techno, reinterpret_cast<EventClass *>(event));
		Check("ClearPlanningTokens for a planning event", !token->field_1C && token->PlanningNodes.Count == 1 &&
			token->StepsToClosedLoop == 0 && token->field_99 && n3->PlanningMembers.Count == 1);

		// Any other event (byte +0x1D zero) clears the path. The house is
		// the player's: its count is the player's index, 2 here.
		event[0x1D] = 0;
		token->field_1C = true;
		token->field_98 = true;
		TechnoClass::ClearPlanningTokens(&techno, reinterpret_cast<EventClass *>(event));
		Check("ClearPlanningTokens empties the path", token->PlanningNodes.Count == 0 && token->field_8C == -1 &&
			token->ClosedLoopNodeCount == -1 && token->StepsToClosedLoop == -1 && !token->field_98 && !token->field_99 &&
			!token->field_1C);
		Check("ClearPlanningTokens deletes the emptied node", PlanningNodeClass::PendingNodes.Count == pendingBefore);
		Check("ClearPlanningTokens lowers the planned lists", PlanningTokenClass::PlannedCount[2] == 2 &&
			PlanningTokenClass::PlannedTechnos.Count == plannedBefore);

		// A token without nodes: only the wait ends, the counters stay.
		token->field_1C = true;
		token->field_8C = 4;
		token->field_98 = true;
		TechnoClass::ClearPlanningTokens(&techno, nullptr);
		Check("ClearPlanningTokens without nodes", !token->field_1C && token->field_8C == 4 && token->field_98 &&
			PlanningTokenClass::PlannedCount[2] == 2);
		token->field_8C = -1;
		token->field_98 = false;

		// Without an event: a shared node survives with the other member.
		PlanningNodeClass * const shared = new PlanningNodeClass;
		PlanningNodeClass * const own = new PlanningNodeClass;
		shared->PlanningMembers.AddItem(NewMember(&techno, 0x11));
		shared->PlanningMembers.AddItem(NewMember(&other, 0x12));
		own->PlanningMembers.AddItem(NewMember(&techno, 0x13));
		PlanningNodeClass::Unknown1.AddItem(own);
		token->AddNode(shared);
		token->AddNode(own);
		PlanningTokenClass::PlannedTechnos.AddItem(&techno);
		HouseClass::CurrentPlayer = &player; // the house is not the player's now
		PlanningTokenClass::PlannedCount[2] = 1;
		PlanningTokenClass::PlannedCount[6] = 5;
		TechnoClass::ClearPlanningTokens(&techno, nullptr);
		Check("ClearPlanningTokens without an event", token->PlanningNodes.Count == 0 && token->field_8C == -1 &&
			shared->PlanningMembers.Count == 1 && shared->PlanningMembers.Items[0]->Owner == &other &&
			PlanningNodeClass::Unknown1.Count == list1Before);
		Check("ClearPlanningTokens counts under the owner's house", PlanningTokenClass::PlannedCount[2] == 0 &&
			PlanningTokenClass::PlannedCount[6] == 5 && PlanningTokenClass::PlannedTechnos.Count == plannedBefore);
		HouseClass::CurrentPlayer = nullptr;

		// --- TryNextPlanningTokenNode.
		int const takenBefore = PlanningTokenClass::TakenPackets.Count;
		Check("TryNext without a token", !bare.TryNextPlanningTokenNode());
		Check("TryNext without nodes", !techno.TryNextPlanningTokenNode() && techno.QueuedMission == Mission::None);
		PlanningNodeClass * const a = new PlanningNodeClass;
		PlanningNodeClass * const b = new PlanningNodeClass;
		a->PlanningMembers.AddItem(NewMember(&techno, 0x04)); // first byte 4: a mega mission
		b->PlanningMembers.AddItem(NewMember(&techno, 0x09));
		token->AddNode(a); // sets field_8C to 0
		token->AddNode(b);
		PlanningTokenClass::PlannedTechnos.AddItem(&techno);
		PlanningTokenClass::PlannedCount[2] = 1;
		Check("TryNext with the count of orders at 0", token->field_8C == 0 && !techno.TryNextPlanningTokenNode() &&
			token->PlanningNodes.Count == 2);
		token->field_8C = -3;
		Check("TryNext with a negative count that is not -1", !techno.TryNextPlanningTokenNode());
		token->field_8C = 2;
		token->field_1C = true;
		Check("TryNext while an order waits", !techno.TryNextPlanningTokenNode() && token->PlanningNodes.Count == 2 &&
			PlanningTokenClass::TakenPackets.Count == takenBefore);
		token->field_1C = false;
		techno.CurrentMission = Mission::Guard;
		techno.QueuedMission = Mission::None;
		// QueueMission(Wait, start): a techno not ready for its next
		// mission (slot 128) keeps it queued; a ready one starts it.
		techno.Ready = false;
		Check("TryNext takes an order", techno.TryNextPlanningTokenNode() && token->field_1C &&
			token->PlanningNodes.Count == 1 && token->field_8C == 1);
		Check("TryNext queues the Wait mission", techno.QueuedMission == Mission::Wait &&
			techno.CurrentMission == Mission::Guard);
		techno.Ready = true;
		Check("TryNext queues a copy", PlanningTokenClass::TakenPackets.Count == takenBefore + 1);
		if (PlanningTokenClass::TakenPackets.Count == takenBefore + 1) {
			// The copy is the order but for the planning mark of a mega
			// mission: byte +0x1D (0x04 + 0x1D = 0x21 in the order) is 2.
			unsigned char * const copy =
				reinterpret_cast<unsigned char *>(PlanningTokenClass::TakenPackets.Items[takenBefore]);
			bool same = copy[0x1D] == 2;
			for (unsigned i = 0; i < sizeof(EventClass); ++i) {
				same = same && (i == 0x1D || copy[i] == static_cast<unsigned char>(0x04 + i));
			}
			Check("TryNext marks a mega mission as planned", same);
			Check("TryNext leaves the token's copy unmarked", IsPacket(token->LastPacket, 0x04));
			::operator delete(copy);
		}
		PlanningTokenClass::TakenPackets.Count = takenBefore;

		// --- EnterIdleMode (slot 289; the fake overrides it, so the
		// TechnoClass body is called by name).
		token->field_1C = false;
		token->field_8C = -1;
		techno.Mega = true;
		techno.MegaAsked = 0;
		Check("EnterIdleMode answers false", !techno.TechnoClass::EnterIdleMode(true, true));
		Check("EnterIdleMode with the mega mission resumed", techno.MegaAsked == 1 && token->PlanningNodes.Count == 1 &&
			!token->field_1C);
		techno.Mega = false;
		techno.WarpingOut = true; // phasing in: slot 268 answers false
		Check("EnterIdleMode while phasing in", !techno.TechnoClass::EnterIdleMode(false, false) &&
			token->PlanningNodes.Count == 1 && !token->field_1C);
		techno.WarpingOut = false;
		// The temporal weapon lets its target go: the last of a chain
		// hands the target to the one before it.
		static TemporalClass weapon;
		static TemporalClass before;
		weapon.Target = &other;
		weapon.PrevTemporal = &before;
		weapon.WarpRemaining = 77;
		before.NextTemporal = &weapon;
		other.TemporalTargetingMe = &weapon;
		techno.TemporalImUsing = &weapon;
		Check("EnterIdleMode takes the next order", !techno.TechnoClass::EnterIdleMode(false, false) &&
			token->PlanningNodes.Count == 0 && token->field_1C && IsPacket(token->LastPacket, 0x09));
		Check("EnterIdleMode lets the temporal target go", weapon.Target == nullptr && other.TemporalTargetingMe == &before &&
			before.NextTemporal == nullptr && before.WarpRemaining == 77);
		Check("EnterIdleMode starts the Wait mission", techno.CurrentMission == Mission::Wait &&
			techno.QueuedMission == Mission::None);
		Check("EnterIdleMode: path used up", PlanningTokenClass::PlannedCount[2] == 0 &&
			PlanningTokenClass::PlannedTechnos.Count == plannedBefore);
		if (PlanningTokenClass::TakenPackets.Count == takenBefore + 1) {
			// Not a mega mission (first byte 9): an exact copy.
			Check("EnterIdleMode queues an exact copy", IsPacket(PlanningTokenClass::TakenPackets.Items[takenBefore], 0x09));
			::operator delete(PlanningTokenClass::TakenPackets.Items[takenBefore]);
		} else {
			Check("EnterIdleMode queues a copy", false);
		}
		PlanningTokenClass::TakenPackets.Count = takenBefore;
		// A weapon without a target is left alone.
		weapon.PrevTemporal = nullptr;
		before.WarpRemaining = 5;
		Check("EnterIdleMode without a temporal target", !techno.TechnoClass::EnterIdleMode(false, false) &&
			before.WarpRemaining == 5);
		techno.TemporalImUsing = nullptr;
		other.TemporalTargetingMe = nullptr;

		techno.SetPlanningToken(nullptr);
		delete token;
		PlanningMemberClass * const left = shared->PlanningMembers.Items[0];
		::operator delete(left->Packet);
		::operator delete(left);
		shared->PlanningMembers.Count = 0;
		delete shared;
	}

	HouseClass::CurrentPlayer = savedPlayer;
	SessionClass::Instance.GameMode = savedMode;
}

} // namespace

int main()
{
	TestVectors();
	TestState();
	TestNode();
	TestToken();
	TestPackets();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
