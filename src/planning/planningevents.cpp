#include "planning/planningtokenclass.h"

#include "abstract/abstractclass.h"
#include "audio/vocclass.h"
#include "core/basicstructures.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "object/objectclass.h"
#include "rules/rulesclass.h"
#include "target/targetclass.h"
#include "techno/technoclass.h"

// The planning mode's orders and events (wave 17b): an order added to a
// path, the loops closed and joined, and the planning events carried out.

namespace {

// A TargetClass holding the five bytes of an event's target.
TargetClass HeldTarget(EventTarget const & target)
{
	TargetClass held(static_cast<AbstractClass *>(nullptr));
	held.m_ID = target.ID;
	held.m_RTTI = target.RTTI;
	return held;
}

// The token of `techno`, made when it has none: a new PlanningTokenClass
// (0x9C bytes) listed in PlanningTokenClass::Array (0xAC4C78) and stored
// with SetPlanningToken; in line in 0x637E00 and 0x638120.
PlanningTokenClass * TokenOf(TechnoClass * techno)
{
	PlanningTokenClass * token = techno->GetPlanningToken(); // 0x705D20
	if (token == nullptr) {
		token = new PlanningTokenClass(techno); // 0x7C8E17; 0x635F20
		PlanningTokenClass::Array.AddItem(token); // 0x63EB80
		techno->SetPlanningToken(token); // 0x705D10
	}
	return token;
}

// The house controlling `techno` as TechnoClass::GetControllingHouse
// (0x6339B0) answers it, in line in 0x637E00.
int ControllingHouseOf(TechnoClass const * techno)
{
	HouseClass const * const house = techno->Owner; // +0x21C
	int index = house->ArrayIndex; // +0x30
	if (house->IsControlledByCurrentPlayer() && HouseClass::CurrentPlayer != nullptr) { // 0x50B6F0; 0xA83D4C
		index = HouseClass::CurrentPlayer->ArrayIndex;
	}
	return index;
}

// Once a frame (`done`), for a techno of a house the current player
// controls: the members of the path's last node selected (slot 83) or
// deselected (slot 84). The path's last node is GetNode's body in line with
// the last index; an empty path is read through null in the original
// (nothing done here).
void ToggleLastMembers(TechnoClass const * techno, PlanningTokenClass const * token, bool & done, bool select)
{
	if (done || !techno->Owner->IsControlledByCurrentPlayer()) { // +0x21C; 0x50B6F0
		return;
	}
	done = true;
	int const last = token->PlanningNodes.Count - 1; // +0x14
	if (last < 0) {
		return; // read through null in the original
	}
	PlanningNodeClass const * const node = token->PlanningNodes.Items[last];
	int const count = node->PlanningMembers.Count; // +0x10, read once
	for (int i = 0; i < count; ++i) {
		TechnoClass * const owner = node->PlanningMembers.Items[i]->Owner;
		if (select) {
			if (!owner->IsSelected) { // +0x83
				owner->Select(); // slot 83; its answer is dropped
			}
		} else if (owner->IsSelected) {
			owner->Deselect(); // slot 84
		}
	}
}

} // namespace

namespace Planning {

// gamemd 0x638120 Planning::AddOrder(TechnoClass *, EventClass const *) (?)
bool AddOrder(TechnoClass * techno, EventClass const * event)
{
	if (techno == nullptr) {
		return false;
	}
	// The current player's house is not checked for null.
	bool const players = static_cast<signed char>(event->HouseIndex) == HouseClass::CurrentPlayer->ArrayIndex; // +0x02; 0xA83D4C
	CoordStruct coords;
	EventCoords(&coords, event); // 0x633BC0
	if (coords.X == -1 && coords.Y == -1 && coords.Z == -1) {
		return false;
	}
	int const frame = static_cast<int>(event->Frame); // +0x03
	int const house = static_cast<signed char>(event->HouseIndex);
	PlanningNodeClass * node = nullptr;
	DynamicVectorClass<PlanningNodeClass *> const & nodes = PlanningNodeClass::Unknown1; // 0xAC4B30
	int const count = nodes.Count; // read once
	for (int i = 0; i < count; ++i) {
		PlanningNodeClass * const candidate = nodes.Items[i];
		if (!candidate->IsAt(coords.X, coords.Y, coords.Z)) { // 0x634550
			continue;
		}
		if (frame != -1 && frame != candidate->field_18) { // +0x18
			continue;
		}
		int const controller = candidate->GetMemberOwner(0)->GetControllingHouse(); // 0x6342D0; 0x6339B0
		if (house == -1 || house == controller) {
			node = candidate;
			break;
		}
	}
	if (node != nullptr && node->FindMemberIndex(techno) != -1) { // 0x634290
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): its own order to go in.
			Library::Delta4::Own_Entering_Order(node, techno, event);
		}
		return true;
	}

	int const end = PathEndOrder(techno, event); // 0x638CE0
	if (end != -1) {
		if (!players) {
			return false;
		}
		if (end == 0) {
			if (event->Type == EventType::Deploy) {
				WarnOnce("MSG:PlanningModeNoDeploy"); // 0x836C34; 0x63A230
			} else if (event->Type == EventType::Idle) {
				WarnOnce("MSG:PlanningModeNoStop"); // 0x836C1C
			} else if (event->Type == EventType::Scatter) {
				WarnOnce("MSG:PlanningModeNoScatter"); // 0x836C00
			}
		} else if (end == 1) {
			WarnOnce("MSG:PostTerminatingCommand"); // 0x836BB8; WarnOnce's body in line
		} else if (end == 2) {
			WarnOnce("MSG:PostContinualCommand"); // 0x836B9C; in line
		}
		return false;
	}

	PlanningTokenClass * const token = TokenOf(techno);
	if (players) {
		EventClass::MEGAMISSION const & mega = event->MegaMission;
		// The mission byte is read signed (movsx).
		Mission const mission = static_cast<Mission>(static_cast<signed char>(mega.Mission)); // +0x0C
		if (mission == Mission::Enter || mission == Mission::Capture || mission == Mission::Eaten
			|| IsCellOrder(mission, HeldTarget(mega.Target))) { // +0x0E; 0x638C40
			PendingRefusal = 0; // 0xAC4C90
		} else if (token->PlanningNodes.Count
			== (Library::Points ? Library::Delta6::Planning_Node_Limit() - 1 : 15)) { // +0x14; LIBRARY Delta6 (below)
			PendingRefusal = 2;
		}
	}
	if (token->StepsToClosedLoop >= 0) { // +0x94
		if (players) {
			WarnOnce("MSG:PostLoop"); // 0x836BF0; in line
		}
		return false;
	}
	int const length = token->PlanningNodes.Count;
	if (length == 0) {
		TechnoClass * const listed = techno;
		PlanningTokenClass::PlannedTechnos.AddItem(listed); // 0xAC4C40, AddItem in line
		if (house >= 0 && house < 24) {
			++PlanningTokenClass::PlannedCount[house]; // 0xAC4B84
		}
	} else if (length == (Library::Points ? Library::Delta6::Planning_Node_Limit() : 16)) {
		// LIBRARY Delta6 (Phobos 0.6): 256 nodes a path, not 16.
		if (players) {
			WarnOnce("MSG:NodeMaximum"); // 0x836B8C; in line
		}
		return false;
	}
	if (node == nullptr) {
		// 0xB8 bytes (0x7C8E17): the two vectors (0x63DEC0, 0x63E1D0), the
		// order's Frame, not pending, the branch at +0x38 (0x633AC0), -1 in
		// unknown_B0 and unknown_B4.
		node = new PlanningNodeClass;
		node->field_18 = frame; // +0x18
		PlanningNodeClass * const added = node;
		PlanningNodeClass::Unknown1.AddItem(added); // 0x63E540
	}
	PlanningNodeClass const * const last = token->GetLastNode(); // 0x636EB0
	if (last != nullptr) {
		JoinMembers(node, last, *event); // 0x639A50
	} else {
		node->AddMember(techno, event); // 0x633FA0
	}
	if (players) {
		VocClass::PlayGlobal(RulesClass::Instance->AddPlanningModeCommandSound, 0x2000, 1.0f, nullptr); // 0x8871E0 +0x1D8; 0x750920
	}
	return true;
}

// gamemd 0x639740 Planning::CloseLoopAt(TechnoClass *, PlanningNodeClass *) (?)
void CloseLoopAt(TechnoClass * techno, PlanningNodeClass * node)
{
	PlanningNodeClass * const self = node;
	int const index = techno->GetPlanningToken()->PlanningNodes.FindItemIndex(self); // 0x705D20; the vector's slot 4
	PlanningTokenClass * const token = techno->GetPlanningToken();
	token->StepsToClosedLoop = index; // +0x94
	token->field_98 = true; // +0x98
	token->ClosedLoopNodeCount = token->PlanningNodes.Count - index; // +0x90
	if (!unknown_AC4CC8) { // 0xAC4CC8
		ToggleLastMembers(techno, token, unknown_AC4CC8, false);
		MakeAttackMoves(techno); // 0x639CB0
	}
	node->GatherLoopMembers(); // 0x6349B0
}

// gamemd 0x639800 Planning::JoinLoopAt(TechnoClass *, PlanningNodeClass *) (?)
void JoinLoopAt(TechnoClass * techno, PlanningNodeClass * node)
{
	TechnoClass * const first = node->PlanningMembers.Items[0]->Owner;
	PlanningNodeClass * const self = node;
	int const index = first->GetPlanningToken()->PlanningNodes.FindItemIndex(self); // 0x705D20; slot 4
	PlanningTokenClass * const path = first->GetPlanningToken();
	path->ShareNodes(techno, index, path->PlanningNodes.Count - index); // 0x6367B0
	PlanningTokenClass * const own = techno->GetPlanningToken();
	if (own == nullptr) {
		return; // read through null in the original
	}
	int steps = -1;
	int loopCount = -1;
	PlanningNodeClass * start = nullptr;
	int const loop = path->StepsToClosedLoop; // +0x94
	if (loop >= 0) {
		loopCount = path->ClosedLoopNodeCount; // +0x90
		if (loop > 0 && index < loop) {
			// The loop starts after the node: its first node.
			start = path->GetNode(loop); // in line
		} else {
			// The nodes from the loop's start up to the node come after.
			for (int i = loop; i < index; ++i) {
				PlanningNodeClass * const at = path->PlanningNodes.Items[i]; // +0x08
				EventClass packet = *at->FindMember(path->OwnerUnit)->Packet; // 0x6346B0
				TargetClass const whom(techno); // 0x6E6AB0
				packet.MegaMission.Whom = EventTarget{whom.m_ID, whom.m_RTTI}; // +0x07
				at->AddMember(techno, &packet); // 0x633FA0
			}
			start = node;
		}
		steps = own->PlanningNodes.FindItemIndex(start);
	}
	own->ClosedLoopNodeCount = loopCount; // +0x90
	own->StepsToClosedLoop = steps; // +0x94
	own->field_98 = true; // +0x98
	if (start != nullptr) {
		start->GatherLoopMembers(); // 0x6349B0
	}
	ToggleLastMembers(techno, own, unknown_AC4CD0, start == nullptr); // 0xAC4CD0
}

// gamemd 0x637E00 Planning::ExecuteEvent(EventClass const *) (?)
void ExecuteEvent(EventClass const * event)
{
	int const house = static_cast<signed char>(event->HouseIndex); // +0x02
	if (event->Type == EventType::PlanCommit) {
		DynamicVectorClass<TechnoClass *> const & technos = TechnoClass::Array; // 0xA8EC78
		int const count = technos.Count; // read once
		for (int i = 0; i < count; ++i) {
			TechnoClass * const techno = technos.Items[i];
			if (ControllingHouseOf(techno) != house) {
				continue;
			}
			PlanningTokenClass * const token = techno->GetPlanningToken(); // 0x705D20
			if (token == nullptr) {
				continue;
			}
			bool const had = token->HasNodes(); // 0x636570
			token->ResetBranches(); // 0x636CE0
			bool const holds = HoldsCellOrder(techno); // 0x638C70
			if (!had && holds) {
				techno->TryNextPlanningTokenNode(); // 0x6385C0; its answer is dropped
			}
		}
		return;
	}
	if (event->Type == EventType::PlanConnect) {
		TechnoClass * const techno = HeldTarget(event->Archive.Whom1).As_Techno(); // +0x07; 0x6E6F20
		if (techno == nullptr) {
			return;
		}
		AbstractClass * const object = HeldTarget(event->Archive.Whom2).As_Abstract(); // +0x0C; 0x6E6E20
		if (object == nullptr) {
			return;
		}
		CoordStruct centre;
		CoordStruct const place = *object->GetCenterCoords(&centre); // slot 22
		DynamicVectorClass<PlanningNodeClass *> const & nodes = PlanningNodeClass::Unknown1; // 0xAC4B30
		int const count = nodes.Count; // read once
		for (int i = 0; i < count; ++i) {
			PlanningNodeClass * const node = nodes.Items[i];
			CoordStruct at;
			if (!(*node->GetCoords(&at) == place)) { // 0x6343C0; 0x459F60
				continue;
			}
			int const controller = node->GetMemberOwner(0)->GetControllingHouse(); // 0x6342D0; 0x6339B0
			if (house != -1 && house != controller) {
				continue;
			}
			if (node == nullptr) {
				return;
			}
			PlanningNodeClass * const self = node;
			if (TokenOf(techno)->PlanningNodes.FindItemIndex(self) != -1) { // slot 4
				CloseLoopAt(techno, node); // 0x639740
			} else {
				JoinLoopAt(techno, node); // 0x639800
			}
			return;
		}
		return;
	}
	if (event->Type == EventType::PlanNodeDelete) {
		AbstractClass * const object = HeldTarget(event->MegaMission.Whom).As_Abstract(); // +0x07; 0x6E6E20
		if (object == nullptr) {
			return;
		}
		CoordStruct centre;
		CoordStruct const place = *object->GetCenterCoords(&centre); // slot 22
		DynamicVectorClass<PlanningNodeClass *> const & nodes = PlanningNodeClass::Unknown1; // 0xAC4B30
		int const count = nodes.Count; // read once
		for (int i = 0; i < count; ++i) {
			PlanningNodeClass * const node = nodes.Items[i];
			if (!node->IsAt(place.X, place.Y, place.Z)) { // 0x634550
				continue;
			}
			int const controller = node->PlanningMembers.Items[0]->Owner->GetControllingHouse(); // in line; 0x6339B0
			if (house != -1 && house != controller) {
				continue;
			}
			if (node == nullptr) {
				return;
			}
			TechnoClass * const first = node->PlanningMembers.Items[0]->Owner;
			PlanningNodeClass * const self = node;
			int const index = first->GetPlanningToken()->PlanningNodes.FindItemIndex(self); // 0x705D20; slot 4
			PlanningNodeClass * const next = first->GetPlanningToken()->GetNode(index + 1); // 0x636E60
			// The node after a node closing a loop of one onto itself is the
			// node itself, deleted next: the original keeps the freed
			// address; nothing is pointed at here.
			bool const itself = next == self;
			DeleteNode(node); // 0x639BC0
			if (next != nullptr && house == HouseClass::CurrentPlayer->ArrayIndex) { // 0xA83D4C +0x30
				PlanningNodeClass::unknown_AC4BF0 = itself ? nullptr : next;
			}
			return;
		}
		return;
	}
	TechnoClass * const techno = HeldTarget(event->MegaMission.Whom).As_Techno(); // +0x07; 0x6E6F20
	AddOrder(techno, event); // 0x638120; its answer is dropped
}

namespace {

// The 8 x 8 square around the node's point on the screen, grown by 4
// (GetScreenPoint, SquareAround, Inflate), as 0x63A5A0 and 0x63A8E0 build it.
RectangleStruct NodeSquare(PlanningNodeClass const * node)
{
	Point2D point;
	node->GetScreenPoint(&point); // 0x634400
	RectangleStruct square;
	Planning::SquareAround(&square, 8, point.X, point.Y); // 0x634510
	RectangleStruct grown = square;
	Planning::Inflate(&grown, 4); // 0x6357D0
	return grown;
}

bool Holds(RectangleStruct const & rect, int x, int y)
{
	return x >= rect.X && x < rect.X + rect.Width && y >= rect.Y && y < rect.Y + rect.Height;
}

} // namespace

// gamemd 0x63AD50 Planning::ConnectSelection() (?)
void ConnectSelection()
{
	PlanningNodeClass * const editing = PlanningNodeClass::unknown_AC4C38; // 0xAC4C38
	DynamicVectorClass<ObjectClass *> const & selected = ObjectClass::CurrentObjects; // 0xA8ECB8
	int const count = selected.Count; // read once
	PlanningNodeClass::unknown_AC4C38 = nullptr;
	if (count < 1) {
		PlanningNodeClass::unknown_AC4BF0 = editing; // 0xAC4BF0
		ShowHint(4); // 0x63A1B0
		return;
	}
	// A vector on the stack (0x40BD00; 0x40BA50 at the end).
	DynamicVectorClass<TechnoClass *> technos;
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = selected.Items[i];
		if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) { // +0x14
			continue;
		}
		TechnoClass * const techno = static_cast<TechnoClass *>(object);
		PlanningTokenClass const * const token = techno->GetPlanningToken(); // 0x705D20
		PlanningNodeClass const * last = nullptr;
		if (token != nullptr && token->PlanningNodes.Count - 1 >= 0) { // GetNode's body in line
			last = token->PlanningNodes.Items[token->PlanningNodes.Count - 1];
		}
		if (last == nullptr) {
			TechnoClass * const taken = techno;
			technos.AddItem(taken); // in line
			continue;
		}
		int const members = last->PlanningMembers.Count; // +0x10, read once
		for (int m = 0; m < members; ++m) {
			TechnoClass * const owner = last->PlanningMembers.Items[m]->Owner;
			if (technos.FindItemIndex(owner) == -1) { // the search in line
				technos.AddItem(owner); // in line
			}
		}
	}
	int const total = technos.Count; // read once
	if (editing == nullptr) {
		return; // read through null in the original (each techno's order)
	}
	for (int i = 0; i < total; ++i) {
		TechnoClass * const techno = technos.Items[i];
		alignas(EventClass) unsigned char block[sizeof(EventClass)];
		EventClass * const order = reinterpret_cast<EventClass *>(block);
		editing->GetMemberPacket(order, 0); // 0x6342E0
		AbstractClass * const object = EventTargetObject(order); // 0x63B050
		if (object == nullptr) {
			continue;
		}
		TargetClass const destination(object); // 0x6E6AB0
		TargetClass const source(techno);
		EventClass const event(HouseClass::CurrentPlayer->ArrayIndex, EventType::PlanConnect, source, destination); // 0xA83D4C; 0x4C6780
		EventClass::QueueStamped(event); // 0x6521C0; its answer is dropped
	}
	if (total > 0) {
		ShowHint(3); // 0xAC4C00 and 0x836D0C: ShowHint's body in line
	}
}

// gamemd 0x63A5A0 Planning::PickNodeAt(int, int) (?)
bool PickNodeAt(int x, int y)
{
	if (!PlanningNodeClass::PlanningModeActive) { // 0xAC4CF4
		return false;
	}
	PlanningNodeClass * const editing = PlanningNodeClass::unknown_AC4C38;
	PlanningNodeClass * hit = nullptr;
	Point2D const mouse{x, y};
	if (PlanningNodeClass const * const hovered = PlanningNodeClass::unknown_AC4CCC) {
		RectangleStruct square;
		hovered->GetScreenRect(&square); // 0x6345A0
		RectangleStruct grown = square;
		Inflate(&grown, 4); // 0x6357D0
		if (RectContains(&grown, &mouse)) { // 0x63DB20
			hit = PlanningNodeClass::unknown_AC4CCC;
			if (hit != nullptr && hit != editing) {
				DisplayClass::Instance.SetCursor(0, true); // 0x87F7E8; 0x5BDA80
				PlanningNodeClass::unknown_AC4C38 = hit;
				return true; // editing or hit
			}
		}
	}
	DynamicVectorClass<PlanningNodeClass *> const & nodes = PlanningNodeClass::Unknown1; // 0xAC4B30
	int const count = nodes.Count; // read once
	for (int i = 0; i < count; ++i) {
		PlanningNodeClass * const node = nodes.Items[i];
		RectangleStruct const grown = NodeSquare(node);
		if (!RectContains(&grown, &mouse)) {
			continue;
		}
		if (node != nullptr) {
			if (NodeStanding(node) == -1) { // 0x63AC70
				return editing != nullptr || hit != nullptr;
			}
			WarnOnce("MSG:PlanningModeInvalidNodeX"); // 0x836D7C; WarnOnce's body in line
			return true;
		}
		break;
	}
	switch (SelectionMode()) { // 0x639DA0
	case -1:
		return editing != nullptr || hit != nullptr;
	case 0:
		WarnOnce("MSG:PlanningModeNoAircraft"); // 0x836D60; in line
		return true;
	case 1:
		WarnOnce("MSG:PlanningModeNoBuildings"); // 0x836D44; in line
		return true;
	case 2:
		WarnOnce("MSG:PlanningModeNoUnknowns"); // 0x836D28; in line
		return true;
	default:
		return true;
	}
}

// gamemd 0x63A8E0 Planning::ReleaseNodeAt(int, int) (?)
bool ReleaseNodeAt(int x, int y)
{
	if (!PlanningNodeClass::PlanningModeActive) { // 0xAC4CF4
		return false;
	}
	PlanningNodeClass * const editing = PlanningNodeClass::unknown_AC4C38;
	PlanningNodeClass * hit = nullptr;
	if (PlanningNodeClass const * const hovered = PlanningNodeClass::unknown_AC4CCC) {
		if (Holds(NodeSquare(hovered), x, y)) { // in line
			hit = PlanningNodeClass::unknown_AC4CCC;
			if (hit != nullptr && hit == editing) {
				DisplayClass::Instance.SetCursor(0, true); // 0x87F7E8; 0x5BDA80
				ConnectSelection(); // 0x63AD50
				return true; // editing or hit
			}
		}
	}
	DynamicVectorClass<PlanningNodeClass *> const & nodes = PlanningNodeClass::Unknown1; // 0xAC4B30
	int const count = nodes.Count; // read once
	for (int i = 0; i < count; ++i) {
		PlanningNodeClass * const node = nodes.Items[i];
		if (!Holds(NodeSquare(node), x, y)) { // in line
			continue;
		}
		if (node != nullptr && NodeStanding(node) != -1) { // 0x63AC70
			return true;
		}
		break;
	}
	PlanningNodeClass::unknown_AC4C38 = nullptr;
	return editing != nullptr || hit != nullptr;
}

} // namespace Planning
