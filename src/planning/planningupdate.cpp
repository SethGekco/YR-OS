#include "planning/planningtokenclass.h"

#include <cstring>

#include "core/basicstructures.h"
#include "event/eventclass.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "object/objectclass.h"
#include "tactical/tacticalclass.h"
#include "target/targetclass.h"
#include "techno/technoclass.h"
#include "text/stringtable.h"
#include "trigger/printmessage.h"
#include "ui/wwmouseclass.h"

// The planning mode's frame step (Game::MainLoop calls it at the end of each
// frame), the mode's teardown and the node functions they call (wave 17b).

namespace {

// Where the order held as `packet` (an EventClass's 0x6F bytes) aims
// (Planning::EventCoords 0x633BC0 on a copy of it).
CoordStruct PacketCoords(void const * packet)
{
	CoordStruct coords;
	Planning::EventCoords(&coords, static_cast<EventClass const *>(packet));
	return coords;
}

// The object an event's target names (TargetClass::As_Abstract 0x6E6E20 on
// the five bytes in the event).
AbstractClass * TargetObject(EventTarget const & target)
{
	TargetClass held(static_cast<AbstractClass *>(nullptr));
	held.m_ID = target.ID;
	held.m_RTTI = target.RTTI;
	return held.As_Abstract();
}

// The node before `node` on `token`'s path as 0x634CC0 and 0x634E10 have it
// in line: null when the node is not on the path; the node itself on a path
// of one; else the one before it, the last for the first (GetNode 0x636E60).
PlanningNodeClass * NodeBefore(PlanningTokenClass * token, PlanningNodeClass * node)
{
	PlanningNodeClass * wanted = node;
	int index = token->PlanningNodes.FindItemIndex(wanted); // slot 4
	if (index == -1) {
		return nullptr;
	}
	int const count = token->PlanningNodes.Count; // +0x14
	if (count == 1) {
		return node;
	}
	if (--index < 0) {
		index = count - 1;
	}
	return token->GetNode(index);
}

// The node after `node` on `token`'s path as 0x637270 has it in line: null
// when the node is not on the path; the node itself on a path of one; else
// the next one, the first after the last (GetNode 0x636E60).
PlanningNodeClass * NodeAfter(PlanningTokenClass * token, PlanningNodeClass * node)
{
	PlanningNodeClass * wanted = node;
	int index = token->PlanningNodes.FindItemIndex(wanted); // slot 4
	if (index == -1) {
		return nullptr;
	}
	int const count = token->PlanningNodes.Count;
	if (count == 1) {
		return node;
	}
	if (++index >= count) {
		index = 0;
	}
	return token->GetNode(index);
}

// Whether the order still aims at an object (0x637270 in line): a
// MegaMission whose Target, else whose Destination, has a kind and names an
// object that is there. Follow is not looked at.
bool AimsAtObject(EventClass const & event)
{
	if (event.Type != EventType::MegaMission) {
		return false;
	}
	EventClass::MEGAMISSION const & mega = event.MegaMission;
	EventTarget const * const target = mega.Target.RTTI != 0 ? &mega.Target // +0x12
		: mega.Destination.RTTI != 0 ? &mega.Destination                    // +0x17
		: nullptr;
	return target != nullptr && TargetObject(*target) != nullptr;
}

// One of the planning mode's lines, shown for 480 frames.
void Tell(char const * label)
{
	PrintMessage(StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\PlanMgr.cpp", 0xCA1), 0x1E0); // 0x734E60, 0x730A90
}

} // namespace

// gamemd 0x637640 PlanningNodeClass::Unlist() (?)
void PlanningNodeClass::Unlist()
{
	// Each removal by value in line: FindItemIndex (slot 4), then the
	// items after it moved down.
	PlanningNodeClass * self = this;
	Planning::RemoveNode(PendingNodes, self); // 0xAC4C98
	Planning::RemoveNode(Unknown1, self);     // 0xAC4B30
	Planning::RemoveNode(Unknown2, self);     // 0xAC4C18
	if (unknown_AC4CCC == this) {
		unknown_AC4CCC = nullptr;
	}
	if (unknown_AC4C38 == this) {
		unknown_AC4C38 = nullptr;
	}
	if (unknown_AC4BF0 == this) {
		unknown_AC4BF0 = nullptr;
	}
}

// gamemd 0x634CC0 PlanningNodeClass::FindBranchFor(TechnoClass *) (?)
int PlanningNodeClass::FindBranchFor(TechnoClass * techno)
{
	PlanningTokenClass * const token = techno->GetPlanningToken(); // 0x705D20
	if (token == nullptr) {
		// Read through null in the original; no branch here.
		return -1;
	}
	PlanningNodeClass * const before = NodeBefore(token, this);
	if (before == techno->GetPlanningToken()->GetLastNode()) { // asked again; the last node in line
		return -1;
	}
	// The node before holds the techno's order. A node that is not on the
	// path (no node before) or a node before without the techno's member is
	// read through null in the original; no branch here.
	if (before == nullptr) {
		return -1;
	}
	int const index = before->FindMemberIndex(techno); // 0x634290
	if (index == -1) {
		return -1;
	}
	unsigned char packet[sizeof(EventClass)];
	std::memcpy(packet, before->PlanningMembers.Items[index]->Packet, sizeof(packet));
	int const count = PlanningBranches.Count; // +0x30, read once
	if (count == 0) {
		return -1;
	}
	CoordStruct const wanted = PacketCoords(packet);
	for (int i = 0; i < count; ++i) {
		PlanningBranchClass const * const branch = PlanningBranches.Items[i];
		// A branch without members is passed over; the comparison in line.
		if (branch->MemberCount != 0 && PacketCoords(branch->Packet) == wanted) { // +0x70
			return i;
		}
	}
	return -1;
}

// gamemd 0x634E10 PlanningNodeClass::AssignBranch(PlanningMemberClass *) (?)
void PlanningNodeClass::AssignBranch(PlanningMemberClass * member)
{
	TechnoClass * const owner = member->Owner;
	int const found = FindBranchFor(owner);
	if (found != -1) {
		PlanningBranchClass * const branch = PlanningBranches.Items[found];
		branch->unknown_74 = -1;
		unknown_B4 = -1;
		++branch->MemberCount;
		member->Branch = found;
		return;
	}
	PlanningTokenClass * const token = owner->GetPlanningToken(); // 0x705D20
	if (token == nullptr) {
		// Read through null in the original; no branch here.
		member->Branch = -1;
		return;
	}
	PlanningNodeClass * const before = NodeBefore(token, this);
	if (before == owner->GetPlanningToken()->GetLastNode()) { // asked again; in line
		member->Branch = -1;
		return;
	}
	// A node that is not on the path, or a node before without the owner's
	// member, is read through null in the original; no branch here.
	PlanningMemberClass const * const held = before != nullptr ? before->FindMember(owner) : nullptr; // 0x6346B0
	if (held == nullptr) {
		member->Branch = -1;
		return;
	}
	// A new branch (its constructor in line: no members, type byte 0,
	// unknown_74 -1) with the order at the node before copied over it.
	PlanningBranchClass * const branch = new PlanningBranchClass; // operator new 0x78
	std::memcpy(branch->Packet, held->Packet, sizeof(EventClass));
	++branch->MemberCount;
	// DynamicVectorClass::AddItem in line. Quirk kept: a branch the vector
	// cannot take still gives its index (the last one). The original leaks
	// that branch; it is freed here.
	if (!PlanningBranches.AddItem(branch)) {
		delete branch;
	}
	int const index = PlanningBranches.Count - 1;
	if (SelectedCount > 0 && unknown_B0 == -1) { // +0xA8, +0xB0
		// The loop's branch: the first whose order aims where the loop
		// order (unknown_38) does.
		CoordStruct const loop = PacketCoords(unknown_38);
		int const count = PlanningBranches.Count; // read once
		for (int i = 0; i < count; ++i) {
			if (PacketCoords(PlanningBranches.Items[i]->Packet) == loop) { // 0x459F60
				unknown_B0 = i;
				break;
			}
		}
	}
	unknown_B4 = -1;
	member->Branch = index;
}

// gamemd 0x6349B0 PlanningNodeClass::GatherLoopMembers() (?)
void PlanningNodeClass::GatherLoopMembers()
{
	int const count = PlanningMembers.Count; // +0x10, read once
	for (int i = 0; i < count; ++i) {
		PlanningMemberClass * const member = PlanningMembers.Items[i];
		TechnoClass * const owner = member->Owner;
		PlanningTokenClass * const token = owner->GetPlanningToken(); // 0x705D20
		if (token == nullptr) {
			continue; // read through null in the original
		}
		PlanningNodeClass * self = this;
		// Quirk kept: a path without a loop (StepsToClosedLoop -1) matches
		// a node that is not on it; a member already selected is counted
		// again.
		if (token->PlanningNodes.FindItemIndex(self) != token->StepsToClosedLoop) { // slot 4; +0x94
			continue;
		}
		member->Selected = true;
		if (++SelectedCount == 1) {
			// The first one gives the loop order: its order at its path's
			// last node (in line). No last node, or no member there, is
			// read through null in the original; nothing is copied here.
			PlanningNodeClass const * const last = owner->GetPlanningToken()->GetLastNode();
			int const at = last != nullptr ? last->FindMemberIndex(owner) : -1; // 0x634290
			if (at != -1) {
				std::memcpy(unknown_38, last->PlanningMembers.Items[at]->Packet, sizeof(EventClass));
			}
		}
	}
	unknown_B0 = -1;
	if (SelectedCount != 0) {
		int const branches = PlanningBranches.Count; // read once
		CoordStruct const loop = PacketCoords(unknown_38);
		for (int i = 0; i < branches; ++i) {
			// The comparison in line.
			if (PacketCoords(PlanningBranches.Items[i]->Packet) == loop) {
				unknown_B0 = i;
				return;
			}
		}
	}
}

// gamemd 0x634400 PlanningNodeClass::GetScreenPoint(Point2D *) const (?)
Point2D * PlanningNodeClass::GetScreenPoint(Point2D * result) const
{
	// The first member's order, unchecked.
	CoordStruct coords;
	Planning::EventCoords(&coords, PlanningMembers.Items[0]->Packet); // 0x633BC0
	Point2D client;
	TacticalClass::Instance->CoordsToClient(&coords, &client); // 0x887324; 0x6D2140
	result->X = client.X + DSurface::ViewBounds.X; // 0x886FA0
	result->Y = client.Y + DSurface::ViewBounds.Y; // 0x886FA4
	return result;
}

// gamemd 0x634B20 PlanningNodeClass::DumpBranches() const (?)
void PlanningNodeClass::DumpBranches() const
{
	// Each line went to the compiled-out print 0x4068E0 ("Branch %d: Member
	// count %d...", "Member %s: Cell location...", "Loop Branch..."); the
	// questions asked for them stay.
	int const branches = PlanningBranches.Count; // +0x30, read once
	for (int i = 0; i < branches; ++i) {
		PacketCoords(PlanningBranches.Items[i]->Packet);
		int const members = PlanningMembers.Count; // read once per branch
		for (int j = 0; j < members; ++j) {
			PlanningMemberClass const * const member = PlanningMembers.Items[j];
			if (member->Branch == i) {
				TechnoClass * const owner = member->Owner;
				owner->GetType(); // slot 34: its ID printed
				CellStruct cell;
				owner->GetMapCoords(&cell); // slot 110
			}
		}
	}
	if (SelectedCount > 0) { // +0xA8
		PacketCoords(unknown_38);
		int const members = PlanningMembers.Count; // read once
		for (int j = 0; j < members; ++j) {
			PlanningMemberClass const * const member = PlanningMembers.Items[j];
			if (member->Selected) {
				TechnoClass * const owner = member->Owner;
				owner->GetType();
				CellStruct cell;
				owner->GetMapCoords(&cell);
			}
		}
	}
}

// gamemd 0x636120 PlanningTokenClass::ClearPath() (?)
void PlanningTokenClass::ClearPath()
{
	int const count = PlanningNodes.Count; // +0x14, read once
	for (int i = 0; i < count; ++i) {
		// PlanningNodeClass::RemoveMember's body (0x6340B0) in line; a node
		// left without members is deleted (ClearBranches, Unlist 0x637640,
		// its vectors, its memory).
		PlanningNodes.Items[i]->RemoveMember(OwnerUnit);
	}
	if (count != 0) {
		// TechnoClass::GetControllingHouse, DecrementPlannedCount and the
		// removal from PlannedTechnos (slot 4) in line.
		Planning::DecrementPlannedCount(OwnerUnit->GetControllingHouse());
		Planning::RemoveTechno(PlannedTechnos, OwnerUnit);
	}
	PlanningNodes.Clear(); // slot 3
	field_8C = -1;
	ClosedLoopNodeCount = -1;
	StepsToClosedLoop = -1;
	field_98 = false;
	field_99 = false;
}

// gamemd 0x636B50 PlanningTokenClass::RemoveNodeAt(int) (?)
void PlanningTokenClass::RemoveNodeAt(int index)
{
	if (PlanningNodes.Count == 1) {
		field_8C = -1;
	} else if (field_8C > 0 && index < field_8C) {
		--field_8C;
	}
	if (StepsToClosedLoop >= 0) {
		if (index < StepsToClosedLoop) {
			--StepsToClosedLoop;
		} else if (--ClosedLoopNodeCount < 3) {
			// A loop of fewer than 3 nodes is no loop.
			StepsToClosedLoop = -1;
			ClosedLoopNodeCount = 0;
		}
	}
	// Node `index`, unchecked; RemoveMember's body (0x6340B0) in line.
	PlanningNodes.Items[index]->RemoveMember(OwnerUnit);
	PlanningNodes.RemoveItem(index); // in line
}

// gamemd 0x6370B0 PlanningTokenClass::Clear_All() (?)
// gamemd 0x6370A0 PlanningTokenClass::Clear_All() (?) (a jump to it)
void PlanningTokenClass::Clear_All()
{
	// A __thiscall whose `this` is not read.
	ArrayClearing = true;                            // 0xAC4CF5
	PlanningNodeClass::PlanningModeActive = false;   // 0xAC4CF4
	PlanningNodeClass::SelectingMembers = false;     // 0xAC4CF6
	int const count = Array.Count; // read once
	for (int i = 0; i < count; ++i) {
		PlanningTokenClass * const token = Array.Items[i];
		if (token != nullptr) {
			// The destructor in line: the owner forgets the token (0x705D10);
			// with ArrayClearing set the token is not taken out of Array
			// (0x63EBD0); ClearPath (0x636120); the node vector's storage;
			// the memory.
			delete token;
		}
	}
	// DynamicVectorClass::Clear in line on each list (PlannedCount is
	// zeroed between PlannedTechnos' Count and its storage). PendingNodes
	// is left as it is: a deleted node took itself out of it.
	PlannedTechnos.Clear(); // 0xAC4C40
	for (int & planned : PlannedCount) { // 0xAC4B84
		planned = 0;
	}
	Array.Clear();                         // 0xAC4C78
	PlanningNodeClass::Unknown1.Clear();   // 0xAC4B30
	PlanningNodeClass::Unknown2.Clear();   // 0xAC4C18
	for (int & shown : Planning::HintCounts) { // 0xAC4BF4 .. 0xAC4C04
		shown = 0;
	}
	PlanningNodeClass::unknown_AC4CCC = nullptr;
	Planning::unknown_AC4CD0 = false;
	Planning::unknown_AC4CC8 = false;
	PlanningNodeClass::RefusedHover = nullptr; // 0xAC4C3C
	Planning::WarningShown = false;            // 0xAC4C08
	ArrayClearing = false;
	Planning::PendingRefusal = -1;             // 0xAC4C90
}

// gamemd 0x638E60 Planning::UpdateHoveredNode() (?)
void Planning::UpdateHoveredNode()
{
	if (RightButtonIsDown) { // 0xAC4CB0
		return;
	}
	int const x = WWMouseClass::Instance->GetX(); // 0x887640; slot 11
	int const y = WWMouseClass::Instance->GetY(); // slot 12
	DynamicVectorClass<PlanningNodeClass *> & shown = PlanningNodeClass::Unknown2; // 0xAC4C18
	int const count = shown.Count; // read once
	PlanningNodeClass * hovered = nullptr;
	for (int i = 0; i < count; ++i) {
		PlanningNodeClass * const node = shown.Items[i];
		Point2D point;
		node->GetScreenPoint(&point); // 0x634400
		RectangleStruct rect;
		SquareAround(&rect, 8, point.X, point.Y); // 0x634510
		Inflate(&rect, 4);                         // 0x6357D0
		if (rect.X <= x && x < rect.X + rect.Width && rect.Y <= y && y < rect.Y + rect.Height) {
			hovered = node;
			break;
		}
	}
	if (hovered == PlanningNodeClass::unknown_AC4CCC) {
		return;
	}
	PlanningNodeClass::RefusedHover = nullptr; // 0xAC4C3C
	PlanningNodeClass * taken = hovered;
	if (hovered != nullptr) {
		// The first member's owner's house (unchecked) must be the
		// player's; while a node is being edited (unknown_AC4C38) only that
		// one; and the selection's paths must not stand against it.
		HouseClass const * const house = hovered->PlanningMembers.Items[0]->Owner->Owner; // +0x21C
		if (house != HouseClass::CurrentPlayer // 0xA83D4C
		    || (PlanningNodeClass::unknown_AC4C38 != nullptr && PlanningNodeClass::unknown_AC4C38 != hovered)
		    || NodeStanding(hovered) != -1) { // 0x63AC70
			PlanningNodeClass::RefusedHover = hovered;
			taken = nullptr;
		}
	}
	PlanningNodeClass::unknown_AC4CCC = taken;
	if (taken != nullptr) {
		taken->DumpBranches(); // 0x634B20
	}
}

// gamemd 0x637270 Planning::Update() (?)
void Planning::Update()
{
	UpdateHoveredNode(); // 0x638E60
	if (PlanningNodeClass::unknown_AC4BF0 != nullptr && ObjectClass::CurrentObjects.Count > 0) { // 0xA8ECC8
		PlanningNodeClass::unknown_AC4BF0 = nullptr;
	}

	// Every path loses, from its end, the nodes whose order no longer aims
	// at an object; the node after each (on the owner's path) is queued.
	DynamicVectorClass<PlanningTokenClass *> & tokens = PlanningTokenClass::Array; // 0xAC4C78
	int const count = tokens.Count; // read once
	for (int t = 0; t < count; ++t) {
		PlanningTokenClass * const token = tokens.Items[t];
		if (token == nullptr) {
			continue; // read through null in the original
		}
		TechnoClass * const owner = token->OwnerUnit; // read once per token
		for (int i = token->PlanningNodes.Count - 1; i >= 0; --i) {
			PlanningNodeClass * const node = token->PlanningNodes.Items[i];
			int const index = node->FindMemberIndex(token->OwnerUnit); // 0x634290
			// A node without the owner's member is read through null in the
			// original; an empty order (taken off) here.
			unsigned char packet[sizeof(EventClass)] = {};
			if (index != -1) {
				std::memcpy(packet, node->PlanningMembers.Items[index]->Packet, sizeof(packet));
			}
			if (AimsAtObject(*reinterpret_cast<EventClass const *>(packet))) {
				continue;
			}
			PlanningNodeClass * const at = token->GetNode(i); // in line
			PlanningTokenClass * const path = owner->GetPlanningToken(); // 0x705D20
			PlanningNodeClass * const next = path != nullptr ? NodeAfter(path, at) : nullptr;
			if (next != nullptr && !next->IsPending) {
				next->IsPending = true;
				PlanningNodeClass * queued = next;
				PlanningNodeClass::PendingNodes.AddItem(queued); // 0x63E540
			}
			token->RemoveNodeAt(i); // 0x636B50
		}
	}

	// The queued nodes' branches are made again.
	DynamicVectorClass<PlanningNodeClass *> & pending = PlanningNodeClass::PendingNodes; // 0xAC4C98
	int const pendingCount = pending.Count; // read once
	for (int i = 0; i < pendingCount; ++i) {
		PlanningNodeClass * const node = pending.Items[i];
		node->ClearBranches(); // 0x635120
		int const members = node->PlanningMembers.Count; // read once
		for (int j = 0; j < members; ++j) {
			node->AssignBranch(node->PlanningMembers.Items[j]); // 0x634E10
		}
		node->GatherLoopMembers(); // 0x6349B0
		node->IsPending = false;
	}
	pending.Count = 0;
	pending.VectorClass<PlanningNodeClass *>::Clear(); // 0x63E400

	// The frame's refusal.
	int const refusal = PendingRefusal; // 0xAC4C90
	if (refusal != -1) {
		TacticalClass::Instance->UnselectAll(); // 0x6DA740
		if (refusal == 0) {
			WarnOnce("MSG:PostTerminatingCommand"); // 0x836BB8; WarnOnce's body in line
		} else if (refusal == 1) {
			WarnOnce("MSG:PostContinualCommand"); // 0x836B9C; in line
		} else if (refusal == 2) {
			WarnOnce("MSG:NodeMaximum"); // 0x836B8C; 0x63A230
		}
		PendingRefusal = -1;
	}
	unknown_AC4CD0 = false;
	unknown_AC4CC8 = false;
	WarningShown = false; // 0xAC4C08
}

// gamemd 0x63A120 Planning::ShowIntro(bool, bool) (?)
void Planning::ShowIntro(bool button, bool intro1)
{
	// A __fastcall: `button` in CL, `intro1` in DL.
	int const index = intro1 ? (button ? 0 : 1) : 2;
	// With `button` the limit is one above the count: always shown (the
	// sum wraps in 32 bits, as in the original).
	int const limit = button ? static_cast<int>(static_cast<unsigned>(HintCounts[index]) + 1u) : 1;
	if (HintCounts[index] < limit) { // 0xAC4BF4
		Tell(intro1 ? (button ? "MSG:PlanningModeIntro1Button" // 0x836CD0
		                      : "MSG:PlanningModeIntro1Key")   // 0x836CB4
		            : "MSG:PlanningModeIntro3");               // 0x836C9C
		++HintCounts[index];
	}
}

// gamemd 0x63A1B0 Planning::ShowHint(int) (?)
void Planning::ShowHint(int index)
{
	// A __fastcall with the index in ECX, unchecked (3 or 4 from its one
	// caller).
	if (HintCounts[index] < 1) {
		if (index == 3) {
			Tell("MSG:PlanningModeLoopHelp"); // 0x836D0C
		} else if (index == 4) {
			Tell("MSG:PlanningModeDeleteHelp"); // 0x836CF0
		}
		++HintCounts[index];
	}
}
