// The planning mode's frame step, its teardown and the node functions they
// call (wave 17b, upper range) on the wave 10a world. Expected values by
// hand from the disassembly: a path's nodes whose order no longer aims at
// an object are taken off from its end, the node after each queued and the
// queued nodes' branches made again (0x637270); a node's branch is the
// first branch with members aiming where the order at the node before
// aims, else a new one (0x634CC0, 0x634E10); the loop members are those
// whose StepsToClosedLoop is the node's index (0x6349B0); the teardown
// deletes every token and clears the mode's lists and flags but not
// PendingNodes (0x6370B0).
// VERIFIES 0x6370B0
// VERIFIES 0x6370A0
// VERIFIES 0x636120
// VERIFIES 0x637640
// VERIFIES 0x63EBD0
// VERIFIES 0x636B50
// VERIFIES 0x634CC0
// VERIFIES 0x634E10
// VERIFIES 0x6349B0
// VERIFIES 0x634400
// VERIFIES 0x634B20
// VERIFIES 0x638E60
// VERIFIES 0x63A230
// VERIFIES 0x637270
// VERIFIES 0x63A120
// VERIFIES 0x63A1B0
// VERIFIES 0x639BC0
// VERIFIES 0x639CB0
// VERIFIES 0x639FD0
// VERIFIES 0x63A0D0
// VERIFIES 0x63A4B0
// VERIFIES 0x638120
// VERIFIES 0x639740
// VERIFIES 0x639800
// VERIFIES 0x637E00
// VERIFIES 0x63EB80
// VERIFIES 0x63DEC0
// VERIFIES 0x63E1D0
// VERIFIES 0x63AD50
// VERIFIES 0x63A5A0
// VERIFIES 0x63A8E0
#include "w10a_world.h"

#include "bitfont/bitfont.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "fakes.h"
#include "house/houseclass.h"
#include "messagelist/messagelistclass.h"
#include "object/objectclass.h"
#include "library/library.h"
#include "planning/planningtokenclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "target/targetclass.h"
#include "target/targetindex.h"
#include "text/stringtable.h"
#include "ui/textlabelclass.h"
#include "ui/wwmouseclass.h"
#include "w15a_ownedfont.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W10a;

namespace {

bool SameText(WideChar const * left, char const * right)
{
	if (left == nullptr) {
		return false;
	}
	while (*left != 0 && *left == static_cast<WideChar>(*right)) {
		++left;
		++right;
	}
	return *left == static_cast<WideChar>(*right);
}

// The message lines (as in tests/w16a_clicks_test.cpp): a font whose every
// character is glyph 1, no string table.
struct Lines
{
	Lines()
	{
		static std::vector<unsigned short> symbols(0x10000, 1);
		static unsigned char bitmaps[32] = {4};
		static BitFont::InternalData data{};
		data.SymbolDataSize = 1;
		data.SymbolTable = symbols.data();
		data.Bitmaps = bitmaps;
		W15aFont::Own(font, data, sizeof bitmaps);
		font.DefaultGlyph = nullptr;
		font.LineHeight = 10;
		font.TabWidth = 8;
		font.CharSpacing = 1;
		savedFont = BitFont::Instance;
		BitFont::Instance = &font;
		savedLabels = StringTable::Labels;
		savedCount = StringTable::LabelCount;
		StringTable::Labels = &noLabel;
		StringTable::LabelCount = 0;
		Clear();
	}
	~Lines()
	{
		Clear();
		BitFont::Instance = savedFont;
		StringTable::Labels = savedLabels;
		StringTable::LabelCount = savedCount;
	}
	static void Clear() { MessageListClass::Instance.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 400); }
	static TextLabelClass * Line(int index)
	{
		TextLabelClass * label = MessageListClass::Instance.MessageList;
		while (label != nullptr && index-- > 0) {
			label = static_cast<TextLabelClass *>(label->GetNext());
		}
		return label;
	}
	static int Count()
	{
		int count = 0;
		while (Line(count) != nullptr) {
			++count;
		}
		return count;
	}
	// The text of the newest line.
	static bool Newest(char const * text)
	{
		int const count = Count();
		return count != 0 && SameText(Line(count - 1)->Text, text);
	}

	BitFont font;
	BitFont * savedFont = nullptr;
	CSFLabel noLabel{};
	CSFLabel * savedLabels = nullptr;
	int savedCount = 0;
};

class TestMouse final : public WWMouseClass
{
public:
	int GetX() const override { return X; }
	int GetY() const override { return Y; }
	int X = 0;
	int Y = 0;
};

// A techno that counts the two questions the branch dump asks.
class Asked final : public FakeTechno
{
public:
	ObjectTypeClass * GetType() const override
	{
		++Types;
		return nullptr;
	}
	CellStruct * GetMapCoords(CellStruct * result) const override
	{
		++Cells;
		*result = CellStruct{0, 0};
		return result;
	}
	bool CanAttackOnTheMove() const override { return AttackMove; }
	mutable int Types = 0;
	mutable int Cells = 0;
	bool AttackMove = false;
};

EventTarget CellTarget(int x, int y)
{
	TargetClass const target(CellStruct{static_cast<short>(x), static_cast<short>(y)});
	return EventTarget{target.m_ID, target.m_RTTI};
}

// A packet as the planning mode keeps it (operator new, freed with
// operator delete): a MegaMission aiming at cell (x, y), or of `type` with
// no target.
EventClass * NewPacket(EventType type, int x = -1, int y = -1)
{
	void * const block = ::operator new(sizeof(EventClass));
	std::memset(block, 0, sizeof(EventClass)); // the constructor leaves the payload as it finds it
	EventClass * const packet = new (block) EventClass(0, type);
	if (x >= 0) {
		packet->MegaMission.Target = CellTarget(x, y);
	}
	return packet;
}

PlanningMemberClass * NewMember(TechnoClass * owner, EventClass * packet)
{
	PlanningMemberClass * const member = new PlanningMemberClass;
	member->Owner = owner;
	member->Packet = packet;
	return member;
}

void CopyPacket(unsigned char * bytes, EventClass const * packet)
{
	std::memcpy(bytes, static_cast<void const *>(packet), sizeof(EventClass));
}

PlanningBranchClass * NewBranch(int members, int x, int y)
{
	PlanningBranchClass * const branch = new PlanningBranchClass;
	EventClass * const packet = NewPacket(EventType::MegaMission, x, y);
	CopyPacket(branch->Packet, packet);
	::operator delete(packet);
	branch->MemberCount = members;
	return branch;
}

struct Cast
{
	Cast()
	{
		savedMode = SessionClass::Instance.GameMode;
		savedPlayer = HouseClass::CurrentPlayer;
		SessionClass::Instance.GameMode = 3; // only the player's own house is controlled
		HouseClass::CurrentPlayer = nullptr;
		house.ArrayIndex = 2;
		other.ArrayIndex = 3;
		for (Asked * techno : {&a, &b}) {
			techno->Owner = &house;
		}
	}
	~Cast()
	{
		SessionClass::Instance.GameMode = savedMode;
		HouseClass::CurrentPlayer = savedPlayer;
	}

	int savedMode = 0;
	HouseClass * savedPlayer = nullptr;
	HouseClass house;
	HouseClass other;
	Asked a;
	Asked b;
};

Cast * cast = nullptr;

void ResetLists()
{
	PlanningTokenClass::Array.Clear();
	PlanningTokenClass::PlannedTechnos.Clear();
	PlanningNodeClass::PendingNodes.Clear();
	PlanningNodeClass::Unknown1.Clear();
	PlanningNodeClass::Unknown2.Clear();
	for (int & planned : PlanningTokenClass::PlannedCount) {
		planned = 0;
	}
	PlanningNodeClass::unknown_AC4CCC = nullptr;
	PlanningNodeClass::unknown_AC4C38 = nullptr;
	PlanningNodeClass::unknown_AC4BF0 = nullptr;
	PlanningNodeClass::RefusedHover = nullptr;
	Planning::PendingRefusal = -1;
	Planning::WarningShown = false;
	Planning::RightButtonIsDown = false;
	ObjectClass::CurrentObjects.Clear();
}

void TestUnlist()
{
	ResetLists();
	PlanningNodeClass * const node = new PlanningNodeClass;
	PlanningNodeClass other;
	for (DynamicVectorClass<PlanningNodeClass *> * list :
	     {&PlanningNodeClass::PendingNodes, &PlanningNodeClass::Unknown1, &PlanningNodeClass::Unknown2}) {
		list->AddItem(&other);
		list->AddItem(node);
	}
	PlanningNodeClass::unknown_AC4CCC = node;
	PlanningNodeClass::unknown_AC4C38 = &other;
	PlanningNodeClass::unknown_AC4BF0 = node;
	node->Unlist();
	Check("unlist: out of the three lists, the others kept", PlanningNodeClass::PendingNodes.Count == 1
		&& PlanningNodeClass::Unknown1.Count == 1 && PlanningNodeClass::Unknown2.Count == 1
		&& PlanningNodeClass::PendingNodes.Items[0] == &other && PlanningNodeClass::Unknown2.Items[0] == &other);
	Check("unlist: out of the pointers that held it", PlanningNodeClass::unknown_AC4CCC == nullptr
		&& PlanningNodeClass::unknown_AC4C38 == &other && PlanningNodeClass::unknown_AC4BF0 == nullptr);
	node->Unlist(); // not listed: nothing
	Check("unlist: again, nothing", PlanningNodeClass::PendingNodes.Count == 1);
	delete node;
	ResetLists();

	// The token list's removal by value.
	PlanningTokenClass * const first = reinterpret_cast<PlanningTokenClass *>(0x10);
	PlanningTokenClass * const second = reinterpret_cast<PlanningTokenClass *>(0x20);
	PlanningTokenClass * const absent = reinterpret_cast<PlanningTokenClass *>(0x30);
	DynamicVectorClass<PlanningTokenClass *> tokens;
	tokens.AddItem(first);
	tokens.AddItem(second);
	Check("remove token: listed", Planning::RemoveToken(tokens, first) && tokens.Count == 1 && tokens.Items[0] == second);
	Check("remove token: not listed", !Planning::RemoveToken(tokens, absent) && tokens.Count == 1);
}

void TestClearPath()
{
	Cast & c = *cast;
	ResetLists();
	// a's path: n1 (shared with b), n2 (a's alone).
	PlanningTokenClass * const token = new PlanningTokenClass(&c.a);
	c.a.SetPlanningToken(token);
	PlanningNodeClass * const n1 = new PlanningNodeClass;
	PlanningNodeClass * const n2 = new PlanningNodeClass;
	PlanningMemberClass * const stays = NewMember(&c.b, NewPacket(EventType::MegaMission, 5, 5));
	n1->PlanningMembers.AddItem(stays);
	n1->PlanningMembers.AddItem(NewMember(&c.a, NewPacket(EventType::MegaMission, 5, 5)));
	n2->PlanningMembers.AddItem(NewMember(&c.a, NewPacket(EventType::MegaMission, 6, 6)));
	token->AddNode(n1);
	token->AddNode(n2);
	token->field_8C = 1;
	token->ClosedLoopNodeCount = 2;
	token->StepsToClosedLoop = 0;
	token->field_98 = true;
	token->field_99 = true;
	PlanningTokenClass::PlannedTechnos.AddItem(&c.b);
	PlanningTokenClass::PlannedTechnos.AddItem(&c.a);
	PlanningTokenClass::PlannedCount[2] = 3;
	PlanningNodeClass::unknown_AC4C38 = n2; // nulled when n2 dies

	token->ClearPath();
	Check("clear path: the path forgotten", token->PlanningNodes.Count == 0 && token->field_8C == -1
		&& token->ClosedLoopNodeCount == -1 && token->StepsToClosedLoop == -1 && !token->field_98 && !token->field_99);
	Check("clear path: the shared node keeps the other member", n1->PlanningMembers.Count == 1
		&& n1->PlanningMembers.Items[0] == stays);
	Check("clear path: the node of a alone deleted", PlanningNodeClass::unknown_AC4C38 == nullptr);
	Check("clear path: a out of the planned technos, its house's count lowered",
		PlanningTokenClass::PlannedTechnos.Count == 1 && PlanningTokenClass::PlannedTechnos.Items[0] == &c.b
		&& PlanningTokenClass::PlannedCount[2] == 2);
	Check("clear path: the owner kept", token->OwnerUnit == &c.a && c.a.GetPlanningToken() == token);
	// An empty path: nothing counted.
	token->ClearPath();
	Check("clear path: empty, nothing lowered", PlanningTokenClass::PlannedCount[2] == 2);

	c.a.SetPlanningToken(nullptr);
	delete token;
	n1->RemoveMember(&c.b); // deletes n1
	ResetLists();
}

void TestRemoveNodeAt()
{
	Cast & c = *cast;
	ResetLists();
	PlanningTokenClass * const token = new PlanningTokenClass(&c.a);
	c.a.SetPlanningToken(token);
	PlanningNodeClass * nodes[4];
	for (PlanningNodeClass *& node : nodes) {
		node = new PlanningNodeClass;
		node->PlanningMembers.AddItem(NewMember(&c.a, NewPacket(EventType::MegaMission, 5, 5)));
		token->AddNode(node);
	}
	// The last node is shared with b: it survives a's leaving.
	PlanningMemberClass * const stays = NewMember(&c.b, NewPacket(EventType::MegaMission, 5, 5));
	nodes[3]->PlanningMembers.AddItem(stays);
	token->field_8C = 2;
	token->StepsToClosedLoop = 1;
	token->ClosedLoopNodeCount = 3;
	PlanningNodeClass::unknown_AC4C38 = nodes[0];

	token->RemoveNodeAt(0);
	Check("remove at 0: the next node and the loop start move down", token->field_8C == 1
		&& token->StepsToClosedLoop == 0 && token->ClosedLoopNodeCount == 3);
	Check("remove at 0: the node gone from the path and deleted", token->PlanningNodes.Count == 3
		&& token->PlanningNodes.Items[0] == nodes[1] && PlanningNodeClass::unknown_AC4C38 == nullptr);
	token->RemoveNodeAt(2);
	Check("remove at 2: in the loop, the loop below 3 nodes opened", token->field_8C == 1
		&& token->StepsToClosedLoop == -1 && token->ClosedLoopNodeCount == 0);
	Check("remove at 2: the shared node kept with b alone", token->PlanningNodes.Count == 2
		&& nodes[3]->PlanningMembers.Count == 1 && nodes[3]->PlanningMembers.Items[0] == stays);
	token->RemoveNodeAt(1);
	Check("remove at 1: the next node (1) not after it, kept", token->field_8C == 1 && token->PlanningNodes.Count == 1
		&& token->PlanningNodes.Items[0] == nodes[1]);
	token->RemoveNodeAt(0);
	Check("remove the last: no next node", token->field_8C == -1 && token->PlanningNodes.Count == 0);
	// A loop that stays 3 long: only the count drops.
	PlanningNodeClass * more[5];
	for (PlanningNodeClass *& node : more) {
		node = new PlanningNodeClass;
		node->PlanningMembers.AddItem(NewMember(&c.a, NewPacket(EventType::MegaMission, 5, 5)));
		token->AddNode(node);
	}
	token->field_8C = 0;
	token->StepsToClosedLoop = 1;
	token->ClosedLoopNodeCount = 4;
	token->RemoveNodeAt(3);
	Check("remove in a loop of 4: 3 left, still a loop; a next node at 0 kept", token->StepsToClosedLoop == 1
		&& token->ClosedLoopNodeCount == 3 && token->field_8C == 0 && token->PlanningNodes.Count == 4);

	c.a.SetPlanningToken(nullptr);
	token->ClearPath();
	delete token;
	nodes[3]->RemoveMember(&c.b);
	ResetLists();
}

// a's path p, q (and b's path q alone in some checks).
struct TwoNodes
{
	TwoNodes()
	{
		Cast & c = *cast;
		token = new PlanningTokenClass(&c.a);
		c.a.SetPlanningToken(token);
		p = new PlanningNodeClass;
		q = new PlanningNodeClass;
		atP = NewMember(&c.a, NewPacket(EventType::MegaMission, 5, 5));
		atQ = NewMember(&c.a, NewPacket(EventType::MegaMission, 6, 6));
		p->PlanningMembers.AddItem(atP);
		q->PlanningMembers.AddItem(atQ);
		token->AddNode(p);
		token->AddNode(q);
	}
	~TwoNodes()
	{
		cast->a.SetPlanningToken(nullptr);
		token->ClearPath();
		delete token;
	}

	PlanningTokenClass * token = nullptr;
	PlanningNodeClass * p = nullptr;
	PlanningNodeClass * q = nullptr;
	PlanningMemberClass * atP = nullptr;
	PlanningMemberClass * atQ = nullptr;
};

void TestBranches()
{
	Cast & c = *cast;
	ResetLists();
	{
		TwoNodes path;
		PlanningNodeClass & q = *path.q;
		Check("branch for: q without branches", q.FindBranchFor(&c.a) == -1);
		// Branch 0 aims where a's order at p does but has no members; branch
		// 1 has members but aims elsewhere; branch 2 matches.
		q.PlanningBranches.AddItem(NewBranch(0, 5, 5));
		q.PlanningBranches.AddItem(NewBranch(1, 6, 6));
		q.PlanningBranches.AddItem(NewBranch(2, 5, 5));
		Check("branch for: the first matching branch with members", q.FindBranchFor(&c.a) == 2);
		// The node before p is q, the path's last: no branch.
		path.p->PlanningBranches.AddItem(NewBranch(1, 6, 6));
		Check("branch for: the first node (the one before is the last)", path.p->FindBranchFor(&c.a) == -1);

		// Assigned to the matching branch.
		q.PlanningBranches.Items[2]->unknown_74 = 9;
		q.unknown_B4 = 7;
		q.AssignBranch(path.atQ);
		Check("assign: to the matching branch", path.atQ->Branch == 2 && q.PlanningBranches.Items[2]->MemberCount == 3
			&& q.PlanningBranches.Items[2]->unknown_74 == -1 && q.unknown_B4 == -1 && q.PlanningBranches.Count == 3);
		// On the first node: none.
		path.atP->Branch = 4;
		path.p->AssignBranch(path.atP);
		Check("assign: on the first node, none", path.atP->Branch == -1 && path.p->PlanningBranches.Count == 1);

		// No match: a new branch of a's order at p; with loop members and
		// no loop branch yet, the loop branch is looked for.
		q.ClearBranches();
		q.PlanningBranches.AddItem(NewBranch(1, 7, 7));
		q.SelectedCount = 1;
		q.unknown_B0 = -1;
		EventClass * const loopOrder = NewPacket(EventType::MegaMission, 5, 5);
		CopyPacket(q.unknown_38, loopOrder);
		::operator delete(loopOrder);
		q.unknown_B4 = 7;
		q.AssignBranch(path.atQ);
		PlanningBranchClass const * const made = q.PlanningBranches.Count == 2 ? q.PlanningBranches.Items[1] : nullptr;
		Check("assign: a new branch at the end", made != nullptr && path.atQ->Branch == 1 && made->MemberCount == 1
			&& made->unknown_74 == -1 && std::memcmp(made->Packet, path.atP->Packet, sizeof(EventClass)) == 0);
		Check("assign: the loop branch found, the current one forgotten", q.unknown_B0 == 1 && q.unknown_B4 == -1);
		// A loop branch already known is kept.
		q.unknown_B0 = 0;
		path.atQ->Branch = -1;
		q.PlanningBranches.Items[1]->MemberCount = 0; // passed over: a fresh one again
		q.AssignBranch(path.atQ);
		Check("assign: a known loop branch kept", q.unknown_B0 == 0 && path.atQ->Branch == 2
			&& q.PlanningBranches.Count == 3);
	}
	ResetLists();

	// A path of one node: the node is its own node before and the last.
	PlanningTokenClass * const single = new PlanningTokenClass(&c.b);
	c.b.SetPlanningToken(single);
	PlanningNodeClass * const only = new PlanningNodeClass;
	PlanningMemberClass * const atOnly = NewMember(&c.b, NewPacket(EventType::MegaMission, 5, 5));
	only->PlanningMembers.AddItem(atOnly);
	single->AddNode(only);
	only->PlanningBranches.AddItem(NewBranch(1, 5, 5));
	Check("branch for: a path of one node", only->FindBranchFor(&c.b) == -1);
	only->AssignBranch(atOnly);
	Check("assign: a path of one node, none", atOnly->Branch == -1 && only->PlanningBranches.Count == 1);
	c.b.SetPlanningToken(nullptr);
	single->ClearPath();
	delete single;
	ResetLists();
}

void TestLoopMembers()
{
	Cast & c = *cast;
	ResetLists();
	TwoNodes path;
	PlanningNodeClass & q = *path.q;
	q.PlanningBranches.AddItem(NewBranch(0, 5, 5));
	q.PlanningBranches.AddItem(NewBranch(0, 6, 6));
	// b has a path that does not hold q and no loop: its member is selected
	// all the same (index -1 is StepsToClosedLoop -1).
	PlanningTokenClass * const other = new PlanningTokenClass(&c.b);
	c.b.SetPlanningToken(other);
	PlanningMemberClass * const atQ2 = NewMember(&c.b, NewPacket(EventType::MegaMission, 7, 7));
	q.PlanningMembers.AddItem(atQ2);

	path.token->StepsToClosedLoop = 0; // a's loop starts at p, not q
	q.unknown_B0 = 5;
	q.GatherLoopMembers();
	Check("loop: b's member selected by the -1 quirk, a's not", atQ2->Selected && !path.atQ->Selected
		&& q.SelectedCount == 1);
	// b's path has no last node: nothing copied (read through null in the
	// original); no branch aims at cell 7, 7.
	Check("loop: no branch aims at the loop order", q.unknown_B0 == -1);

	q.ClearBranches();
	q.PlanningBranches.AddItem(NewBranch(0, 5, 5));
	q.PlanningBranches.AddItem(NewBranch(0, 6, 6));
	path.token->StepsToClosedLoop = 1; // a's loop starts at q
	other->StepsToClosedLoop = 3;      // b's member not here
	q.GatherLoopMembers();
	Check("loop: a's member selected", path.atQ->Selected && !atQ2->Selected && q.SelectedCount == 1);
	Check("loop: the loop order is a's at its last node (q)", std::memcmp(q.unknown_38, path.atQ->Packet,
		sizeof(EventClass)) == 0);
	Check("loop: the branch aiming there", q.unknown_B0 == 1);

	q.ClearBranches();
	path.token->StepsToClosedLoop = 0;
	q.unknown_B0 = 4;
	q.GatherLoopMembers();
	Check("loop: none, no branch", q.SelectedCount == 0 && q.unknown_B0 == -1);

	q.RemoveMember(&c.b);
	c.b.SetPlanningToken(nullptr);
	delete other;
}

void TestScreenAndDump(World & world)
{
	Cast & c = *cast;
	ResetLists();
	TwoNodes path;
	Point2D point{-1, -1};
	CoordStruct centre;
	world.At(5, 5).GetCenterCoords(&centre);
	Point2D expected{};
	Planning::ScreenPoint(&expected, &centre);
	Check("screen point: returns its result", path.p->GetScreenPoint(&point) == &point);
	Check("screen point: where the first member's order aims", point.X == expected.X && point.Y == expected.Y);

	PlanningNodeClass & q = *path.q;
	PlanningMemberClass * const atQ2 = NewMember(&c.b, NewPacket(EventType::MegaMission, 7, 7));
	q.PlanningMembers.AddItem(atQ2);
	q.PlanningBranches.AddItem(NewBranch(1, 5, 5));
	q.PlanningBranches.AddItem(NewBranch(1, 6, 6));
	path.atQ->Branch = 1;
	atQ2->Branch = 1;
	c.a.Types = c.a.Cells = c.b.Types = c.b.Cells = 0;
	q.DumpBranches();
	Check("dump: each member of a branch asked once", c.a.Types == 1 && c.a.Cells == 1 && c.b.Types == 1
		&& c.b.Cells == 1);
	atQ2->Selected = true;
	q.SelectedCount = 1;
	q.DumpBranches();
	Check("dump: a loop member asked again", c.a.Types == 2 && c.b.Types == 3 && c.b.Cells == 3);
	q.ClearBranches();
	q.RemoveMember(&c.b);
}

void TestHover(World & world)
{
	Cast & c = *cast;
	ResetLists();
	TestMouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	TwoNodes path;
	PlanningNodeClass * const q = path.q;
	PlanningNodeClass * const p = path.p;
	PlanningNodeClass::Unknown2.AddItem(p);
	PlanningNodeClass::Unknown2.AddItem(q);
	Point2D at{};
	q->GetScreenPoint(&at);
	Point2D atP{};
	p->GetScreenPoint(&atP);
	Check("hover: the two nodes far apart", atP.X + 16 <= at.X || at.X + 16 <= atP.X || atP.Y + 16 <= at.Y
		|| at.Y + 16 <= atP.Y);
	HouseClass::CurrentPlayer = &c.house;

	// The square of 8 grown by 4: from 8 left/up of the point to 7
	// right/down of it.
	mouse.X = at.X - 8;
	mouse.Y = at.Y + 7;
	c.a.Types = 0;
	Planning::UpdateHoveredNode();
	Check("hover: the node taken, its branches dumped", PlanningNodeClass::unknown_AC4CCC == q
		&& PlanningNodeClass::RefusedHover == nullptr && c.a.Types == 0);
	mouse.X = at.X + 8;
	Planning::UpdateHoveredNode();
	Check("hover: just outside, none", PlanningNodeClass::unknown_AC4CCC == nullptr);
	// The same node as before: nothing at all.
	mouse.X = at.X + 7;
	mouse.Y = at.Y - 8;
	Planning::UpdateHoveredNode();
	PlanningNodeClass::RefusedHover = p;
	Planning::UpdateHoveredNode();
	Check("hover: unchanged node, nothing reset", PlanningNodeClass::unknown_AC4CCC == q
		&& PlanningNodeClass::RefusedHover == p);
	// The right button down: nothing.
	mouse.X = 0;
	mouse.Y = 0;
	Planning::RightButtonIsDown = true;
	Planning::UpdateHoveredNode();
	Check("hover: the right button down, nothing", PlanningNodeClass::unknown_AC4CCC == q);
	Planning::RightButtonIsDown = false;
	// Another house's node: refused.
	mouse.X = at.X;
	mouse.Y = at.Y;
	PlanningNodeClass::unknown_AC4CCC = nullptr;
	HouseClass::CurrentPlayer = &c.other;
	Planning::UpdateHoveredNode();
	Check("hover: another house's node refused", PlanningNodeClass::unknown_AC4CCC == nullptr
		&& PlanningNodeClass::RefusedHover == q);
	HouseClass::CurrentPlayer = &c.house;
	// While another node is edited: refused.
	PlanningNodeClass::unknown_AC4C38 = p;
	Planning::UpdateHoveredNode();
	Check("hover: another node edited, refused", PlanningNodeClass::unknown_AC4CCC == nullptr
		&& PlanningNodeClass::RefusedHover == q);
	PlanningNodeClass::unknown_AC4C38 = q;
	Planning::UpdateHoveredNode();
	Check("hover: the node edited itself, taken", PlanningNodeClass::unknown_AC4CCC == q
		&& PlanningNodeClass::RefusedHover == nullptr);
	PlanningNodeClass::unknown_AC4C38 = nullptr;
	// A selected techno whose path stands against the node: refused.
	PlanningNodeClass::unknown_AC4CCC = nullptr;
	ObjectClass::CurrentObjects.AddItem(&c.a); // q is the last node of its path: 2
	Planning::UpdateHoveredNode();
	Check("hover: the selection's path stands against it", PlanningNodeClass::unknown_AC4CCC == nullptr
		&& PlanningNodeClass::RefusedHover == q);
	ObjectClass::CurrentObjects.Clear();

	HouseClass::CurrentPlayer = nullptr;
	WWMouseClass::Instance = savedMouse;
	(void)world;
}

void TestUpdate()
{
	Cast & c = *cast;
	ResetLists();
	TestMouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	mouse.X = mouse.Y = -1000; // over no node

	// a's path p (aims at a cell: kept), q (not a MegaMission), r (a
	// MegaMission without a target); b's path holds q too.
	PlanningTokenClass * const token = new PlanningTokenClass(&c.a);
	c.a.SetPlanningToken(token);
	PlanningTokenClass::Array.AddItem(token);
	PlanningTokenClass::Array.AddItem(nullptr); // passed over
	PlanningNodeClass * const p = new PlanningNodeClass;
	PlanningNodeClass * const q = new PlanningNodeClass;
	PlanningNodeClass * const r = new PlanningNodeClass;
	PlanningMemberClass * const atP = NewMember(&c.a, NewPacket(EventType::MegaMission, 5, 5));
	p->PlanningMembers.AddItem(atP);
	q->PlanningMembers.AddItem(NewMember(&c.a, NewPacket(EventType::MegaMissionF, 5, 5)));
	PlanningMemberClass * const bAtQ = NewMember(&c.b, NewPacket(EventType::MegaMission, 6, 6));
	q->PlanningMembers.AddItem(bAtQ);
	r->PlanningMembers.AddItem(NewMember(&c.a, NewPacket(EventType::MegaMission)));
	token->AddNode(p);
	token->AddNode(q);
	token->AddNode(r);
	p->PlanningBranches.AddItem(NewBranch(4, 9, 9));
	p->SelectedCount = 3;
	PlanningNodeClass::unknown_AC4C38 = r; // nulled when r dies

	Planning::PendingRefusal = 1;
	Planning::WarningShown = false;
	Lines::Clear();
	Planning::unknown_AC4CC8 = true;
	Planning::unknown_AC4CD0 = true;
	Planning::Update();
	Check("update: the two nodes without an object taken off from the end", token->PlanningNodes.Count == 1
		&& token->PlanningNodes.Items[0] == p);
	Check("update: r deleted, q kept for b", PlanningNodeClass::unknown_AC4C38 == nullptr
		&& q->PlanningMembers.Count == 1 && q->PlanningMembers.Items[0] == bAtQ);
	Check("update: p (the node after r, wrapping) queued and rebuilt: no branch on a path of one",
		!p->IsPending && p->PlanningBranches.Count == 0 && atP->Branch == -1 && p->SelectedCount == 0
		&& p->unknown_B0 == -1);
	Check("update: the queue emptied, its storage freed", PlanningNodeClass::PendingNodes.Count == 0
		&& PlanningNodeClass::PendingNodes.Items == nullptr && PlanningNodeClass::PendingNodes.Capacity == 0);
	Check("update: the refusal told and forgotten", Lines::Count() == 1
		&& Lines::Newest("MISSING:'MSG:PostContinualCommand'") && Planning::PendingRefusal == -1);
	Check("update: the frame's flags cleared", !Planning::WarningShown && !Planning::unknown_AC4CC8
		&& !Planning::unknown_AC4CD0);

	// The other refusals; one told already this frame is not told again.
	Planning::PendingRefusal = 0;
	Planning::Update();
	Check("update: refusal 0", Lines::Count() == 2 && Lines::Newest("MISSING:'MSG:PostTerminatingCommand'"));
	Planning::PendingRefusal = 2;
	Planning::Update();
	Check("update: refusal 2", Lines::Count() == 3 && Lines::Newest("MISSING:'MSG:NodeMaximum'"));
	Planning::PendingRefusal = 2;
	Planning::WarningShown = true;
	Planning::Update();
	Check("update: told already, not again", Lines::Count() == 3 && Planning::PendingRefusal == -1);
	Planning::PendingRefusal = 7;
	Planning::Update();
	Check("update: an unknown refusal, nothing told", Lines::Count() == 3 && Planning::PendingRefusal == -1);

	// A node a selected object makes the mode forget (unknown_AC4BF0).
	FakeObject thing(AbstractType::Terrain);
	PlanningNodeClass::unknown_AC4BF0 = q;
	Planning::Update();
	Check("update: the node kept while nothing is selected", PlanningNodeClass::unknown_AC4BF0 == q);
	ObjectClass::CurrentObjects.AddItem(&thing);
	Planning::Update();
	Check("update: the node forgotten with a selection", PlanningNodeClass::unknown_AC4BF0 == nullptr);
	ObjectClass::CurrentObjects.Clear();
	Check("update: a's kept node stays", token->PlanningNodes.Count == 1);

	c.a.SetPlanningToken(nullptr);
	token->ClearPath();
	delete token;
	q->RemoveMember(&c.b);
	Lines::Clear();
	WWMouseClass::Instance = savedMouse;
	ResetLists();
}

void TestUpdateQueuesNext()
{
	Cast & c = *cast;
	ResetLists();
	TestMouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	mouse.X = mouse.Y = -1000;
	// a's path p, q, s: q loses its order; s (after it) is queued and its
	// branch made from the order at the node before it, now p.
	PlanningTokenClass * const token = new PlanningTokenClass(&c.a);
	c.a.SetPlanningToken(token);
	PlanningTokenClass::Array.AddItem(token);
	PlanningNodeClass * const p = new PlanningNodeClass;
	PlanningNodeClass * const q = new PlanningNodeClass;
	PlanningNodeClass * const s = new PlanningNodeClass;
	PlanningMemberClass * const atP = NewMember(&c.a, NewPacket(EventType::MegaMission, 5, 5));
	PlanningMemberClass * const atS = NewMember(&c.a, NewPacket(EventType::MegaMission, 6, 6));
	p->PlanningMembers.AddItem(atP);
	q->PlanningMembers.AddItem(NewMember(&c.a, NewPacket(EventType::Idle)));
	s->PlanningMembers.AddItem(atS);
	token->AddNode(p);
	token->AddNode(q);
	token->AddNode(s);
	token->field_8C = 2;
	Planning::PendingRefusal = -1;
	Planning::Update();
	Check("update: q taken off, the next node index moved", token->PlanningNodes.Count == 2
		&& token->PlanningNodes.Items[0] == p && token->PlanningNodes.Items[1] == s && token->field_8C == 1);
	Check("update: s rebuilt: a branch of a's order at p", !s->IsPending && s->PlanningBranches.Count == 1
		&& atS->Branch == 0 && s->PlanningBranches.Items[0]->MemberCount == 1
		&& std::memcmp(s->PlanningBranches.Items[0]->Packet, atP->Packet, sizeof(EventClass)) == 0);
	Check("update: p not queued, untouched", p->PlanningBranches.Count == 0 && atP->Branch == -1);

	c.a.SetPlanningToken(nullptr);
	token->ClearPath();
	delete token;
	WWMouseClass::Instance = savedMouse;
	ResetLists();
}

void TestClearAll()
{
	Cast & c = *cast;
	ResetLists();
	PlanningTokenClass * const first = new PlanningTokenClass(&c.a);
	PlanningTokenClass * const second = new PlanningTokenClass(&c.b);
	c.a.SetPlanningToken(first);
	c.b.SetPlanningToken(second);
	PlanningNodeClass * const shared = new PlanningNodeClass;
	PlanningNodeClass * const alone = new PlanningNodeClass;
	shared->PlanningMembers.AddItem(NewMember(&c.a, NewPacket(EventType::MegaMission, 5, 5)));
	shared->PlanningMembers.AddItem(NewMember(&c.b, NewPacket(EventType::MegaMission, 5, 5)));
	alone->PlanningMembers.AddItem(NewMember(&c.a, NewPacket(EventType::MegaMission, 6, 6)));
	first->AddNode(shared);
	first->AddNode(alone);
	second->AddNode(shared);
	PlanningTokenClass::Array.AddItem(first);
	PlanningTokenClass::Array.AddItem(nullptr);
	PlanningTokenClass::Array.AddItem(second);
	PlanningTokenClass::PlannedTechnos.AddItem(&c.a);
	PlanningTokenClass::PlannedTechnos.AddItem(&c.b);
	PlanningTokenClass::PlannedCount[2] = 2;
	PlanningTokenClass::PlannedCount[23] = 5;
	// The node pointers Clear_All leaves to the nodes' deaths.
	PlanningNodeClass::unknown_AC4C38 = alone;
	PlanningNodeClass::unknown_AC4BF0 = shared;
	PlanningNodeClass kept;
	PlanningNodeClass::PendingNodes.AddItem(&kept);
	PlanningNodeClass::Unknown1.AddItem(&kept);
	PlanningNodeClass::Unknown2.AddItem(&kept);
	PlanningNodeClass::unknown_AC4CCC = &kept;
	PlanningNodeClass::RefusedHover = &kept;
	PlanningNodeClass::PlanningModeActive = true;
	PlanningNodeClass::SelectingMembers = true;
	for (int & shown : Planning::HintCounts) {
		shown = 4;
	}
	Planning::unknown_AC4CC8 = true;
	Planning::unknown_AC4CD0 = true;
	Planning::WarningShown = true;
	Planning::PendingRefusal = 1;

	PlanningTokenClass::Clear_All();
	Check("clear all: the owners forget their tokens", c.a.GetPlanningToken() == nullptr
		&& c.b.GetPlanningToken() == nullptr);
	Check("clear all: the nodes deleted", PlanningNodeClass::unknown_AC4C38 == nullptr
		&& PlanningNodeClass::unknown_AC4BF0 == nullptr);
	Check("clear all: the lists emptied, their storage freed", PlanningTokenClass::Array.Count == 0
		&& PlanningTokenClass::Array.Items == nullptr && PlanningTokenClass::PlannedTechnos.Count == 0
		&& PlanningTokenClass::PlannedTechnos.Items == nullptr && PlanningNodeClass::Unknown1.Count == 0
		&& PlanningNodeClass::Unknown1.Items == nullptr && PlanningNodeClass::Unknown2.Count == 0
		&& PlanningNodeClass::Unknown2.Capacity == 0);
	Check("clear all: the pending nodes left as they are", PlanningNodeClass::PendingNodes.Count == 1
		&& PlanningNodeClass::PendingNodes.Items[0] == &kept);
	bool counts = true;
	for (int planned : PlanningTokenClass::PlannedCount) {
		counts = counts && planned == 0;
	}
	for (int shown : Planning::HintCounts) {
		counts = counts && shown == 0;
	}
	Check("clear all: every count zero", counts);
	Check("clear all: the mode off, the flags cleared", !PlanningNodeClass::PlanningModeActive
		&& !PlanningNodeClass::SelectingMembers && !PlanningTokenClass::ArrayClearing && !Planning::WarningShown
		&& !Planning::unknown_AC4CC8 && !Planning::unknown_AC4CD0 && Planning::PendingRefusal == -1);
	Check("clear all: the hovered and refused nodes forgotten", PlanningNodeClass::unknown_AC4CCC == nullptr
		&& PlanningNodeClass::RefusedHover == nullptr);
	ResetLists();
}

void TestTips()
{
	Lines::Clear();
	for (int & shown : Planning::HintCounts) {
		shown = 0;
	}
	Planning::ShowIntro(true, true);
	Planning::ShowIntro(true, true);
	Check("intro: the button tip every time", Lines::Count() == 2 && Planning::HintCounts[0] == 2
		&& Lines::Newest("MISSING:'MSG:PlanningModeIntro1Button'"));
	Planning::ShowIntro(false, true);
	Planning::ShowIntro(false, true);
	Check("intro: the key tip once", Lines::Count() == 3 && Planning::HintCounts[1] == 1
		&& Lines::Newest("MISSING:'MSG:PlanningModeIntro1Key'"));
	Lines::Clear(); // three lines at most
	Planning::ShowIntro(false, false);
	Planning::ShowIntro(false, false);
	Check("intro: the third tip once", Lines::Count() == 1 && Planning::HintCounts[2] == 1
		&& Lines::Newest("MISSING:'MSG:PlanningModeIntro3'"));
	Planning::ShowIntro(true, false);
	Check("intro: the third tip with the button: again", Lines::Count() == 2 && Planning::HintCounts[2] == 2
		&& Lines::Newest("MISSING:'MSG:PlanningModeIntro3'"));
	Lines::Clear();
	Planning::ShowHint(3);
	Planning::ShowHint(3);
	Check("hint: the loop help once", Lines::Count() == 1 && Planning::HintCounts[3] == 1
		&& Lines::Newest("MISSING:'MSG:PlanningModeLoopHelp'"));
	Planning::ShowHint(4);
	Check("hint: the delete help", Lines::Count() == 2 && Planning::HintCounts[4] == 1
		&& Lines::Newest("MISSING:'MSG:PlanningModeDeleteHelp'"));
	Planning::HintCounts[1] = 0;
	Planning::ShowHint(1);
	Planning::ShowHint(1);
	Check("hint: another index counted once, nothing shown", Lines::Count() == 2 && Planning::HintCounts[1] == 1);
	Lines::Clear();

	// The refusal told once.
	Planning::WarningShown = false;
	Planning::WarnOnce("MSG:Test");
	Planning::WarnOnce("MSG:Other");
	Check("warn: told once", Lines::Count() == 1 && Lines::Newest("MISSING:'MSG:Test'") && Planning::WarningShown);
	Planning::WarningShown = false;
	Lines::Clear();

	// The fixed refusals.
	Planning::WarnNoGuardArea();
	Planning::WarnNoGuardArea();
	Check("no guard area: told once", Lines::Count() == 1
		&& Lines::Newest("MISSING:'MSG:PlanningModeNoGuardArea'") && Planning::WarningShown);
	Lines::Clear();
	struct Kind
	{
		EventType Type;
		char const * Text;
	};
	for (Kind const kind : {Kind{EventType::Deploy, "MISSING:'MSG:PlanningModeNoDeploy'"},
		     Kind{EventType::Idle, "MISSING:'MSG:PlanningModeNoStop'"},
		     Kind{EventType::Scatter, "MISSING:'MSG:PlanningModeNoScatter'"}}) {
		Planning::WarningShown = false;
		EventClass * const event = NewPacket(kind.Type);
		Planning::WarnEventKind(event);
		Planning::WarnEventKind(event);
		Check("event kind: told once", Lines::Count() == 1 && Lines::Newest(kind.Text));
		::operator delete(event);
		Lines::Clear();
	}
	Planning::WarningShown = false;
	EventClass * const other = NewPacket(EventType::MegaMission);
	Planning::WarnEventKind(other);
	Check("event kind: another, nothing told", Lines::Count() == 0 && !Planning::WarningShown);
	::operator delete(other);
	char const * const refusals[3] = {"MISSING:'MSG:PostTerminatingCommand'", "MISSING:'MSG:PostContinualCommand'",
		"MISSING:'MSG:NodeMaximum'"};
	for (int kind = 0; kind < 3; ++kind) {
		Planning::WarningShown = false;
		Planning::TellRefusal(kind);
		Check("refusal: told", Lines::Count() == 1 && Lines::Newest(refusals[kind]));
		Lines::Clear();
	}
	Planning::WarningShown = false;
	Planning::TellRefusal(3);
	Check("refusal: another, nothing told", Lines::Count() == 0 && !Planning::WarningShown);
	Lines::Clear();
}

void TestDeleteNode()
{
	Cast & c = *cast;
	ResetLists();
	Planning::DeleteNode(nullptr); // nothing
	{
		TwoNodes path;
		// b's path is q alone.
		PlanningTokenClass * const tokenB = new PlanningTokenClass(&c.b);
		c.b.SetPlanningToken(tokenB);
		path.q->PlanningMembers.AddItem(NewMember(&c.b, NewPacket(EventType::MegaMission, 6, 6)));
		tokenB->AddNode(path.q);
		path.p->IsPending = true;
		Planning::DeleteNode(path.q);
		Check("delete node: off both paths", path.token->PlanningNodes.Count == 1
			&& path.token->PlanningNodes.Items[0] == path.p && tokenB->PlanningNodes.Count == 0);
		Check("delete node: the node after it (wrapping) rebuilt", !path.p->IsPending);
		c.b.SetPlanningToken(nullptr);
		delete tokenB;
		// A path of one: the node goes, nothing rebuilt.
		path.p->IsPending = true;
		PlanningNodeClass * const p = path.p;
		PlanningNodeClass::unknown_AC4C38 = p; // nulled when p dies
		Planning::DeleteNode(p);
		Check("delete node: a path of one", path.token->PlanningNodes.Count == 0
			&& PlanningNodeClass::unknown_AC4C38 == nullptr);
	}
	ResetLists();
}

void TestAttackMoves()
{
	Cast & c = *cast;
	ResetLists();
	TwoNodes path;
	EventClass * const atP = path.atP->Packet;
	EventClass * const atQ = path.atQ->Packet;
	auto set = [&](Mission p, Mission q) {
		atP->MegaMission.Mission = static_cast<unsigned char>(p);
		atQ->MegaMission.Mission = static_cast<unsigned char>(q);
	};
	auto is = [&](Mission p, Mission q) {
		return atP->MegaMission.Mission == static_cast<unsigned char>(p)
			&& atQ->MegaMission.Mission == static_cast<unsigned char>(q);
	};
	set(Mission::Move, Mission::Move);
	path.token->StepsToClosedLoop = 0;
	c.a.AttackMove = false;
	Planning::MakeAttackMoves(&c.a);
	Check("attack moves: the first node's members cannot", is(Mission::Move, Mission::Move));
	c.a.AttackMove = true;
	Planning::MakeAttackMoves(&c.a);
	Check("attack moves: every node from the loop's start", is(Mission::AttackMove, Mission::AttackMove));
	set(Mission::Move, Mission::Attack);
	path.token->StepsToClosedLoop = 1;
	Planning::MakeAttackMoves(&c.a);
	Check("attack moves: from node 1, moves only", is(Mission::Move, Mission::Attack));
	set(Mission::Move, Mission::Move);
	path.token->StepsToClosedLoop = -1;
	Planning::MakeAttackMoves(&c.a);
	Check("attack moves: no loop, nothing", is(Mission::Move, Mission::Move));
	path.token->StepsToClosedLoop = -1;
	c.a.AttackMove = false;
	ResetLists();
}

// A planned order of house `house` for cell (x, y): a MegaMission of
// `mission` with Frame `frame`.
EventClass Order(int house, int x, int y, Mission mission = Mission::Move, int frame = -1)
{
	EventClass * const packet = NewPacket(EventType::MegaMission, x, y);
	packet->HouseIndex = static_cast<char>(house);
	packet->Frame = static_cast<unsigned>(frame);
	packet->MegaMission.Mission = static_cast<unsigned char>(mission);
	EventClass const order = *packet;
	::operator delete(packet);
	return order;
}

// `order` aimed at `techno` (MegaMission.Whom).
EventClass AimedAt(EventClass order, TechnoClass * techno)
{
	TargetClass const whom(techno);
	order.MegaMission.Whom = EventTarget{whom.m_ID, whom.m_RTTI};
	return order;
}

bool SamePacket(EventClass const * packet, EventClass const & expected)
{
	return std::memcmp(static_cast<void const *>(packet), static_cast<void const *>(&expected), sizeof(EventClass)) == 0;
}

// A techno that counts its selections (slots 83 and 84) and stands at (0, 0).
class Picked final : public FakeTechno
{
public:
	CellStruct * GetMapCoords(CellStruct * result) const override
	{
		*result = CellStruct{0, 0};
		return result;
	}
	bool Select() override
	{
		++Selects;
		return true;
	}
	void Deselect() override { ++Deselects; }
	bool CanAttackOnTheMove() const override { return false; }
	int Selects = 0;
	int Deselects = 0;
};

// Tears down every path the planning mode made (Clear_All).
void ClearPlans()
{
	PlanningTokenClass::Clear_All();
	PlanningTokenClass::ArrayClearing = false;
	ResetLists();
}

void TestAddOrder()
{
	Cast & c = *cast;
	ResetLists();
	Lines::Clear();
	HouseClass::CurrentPlayer = &c.house; // index 2
	EventClass const toFive = Order(2, 5, 5);
	Check("add order: no techno", !Planning::AddOrder(nullptr, &toFive));
	EventClass const nowhere = Order(2, -1, -1);
	Check("add order: no place", !Planning::AddOrder(&c.a, &nowhere) && c.a.GetPlanningToken() == nullptr);

	// a's first order: a token, a node, the path's first node.
	Check("add order: the first", Planning::AddOrder(&c.a, &toFive));
	PlanningTokenClass * const ta = c.a.GetPlanningToken();
	Check("add order: a token, listed", ta != nullptr && ta->OwnerUnit == &c.a && PlanningTokenClass::Array.Count == 1
		&& PlanningTokenClass::Array.Items[0] == ta);
	Check("add order: planned", PlanningTokenClass::PlannedTechnos.Count == 1
		&& PlanningTokenClass::PlannedTechnos.Items[0] == &c.a && PlanningTokenClass::PlannedCount[2] == 1);
	PlanningNodeClass * const n1 = PlanningNodeClass::Unknown1.Count == 1 ? PlanningNodeClass::Unknown1.Items[0] : nullptr;
	Check("add order: the node", n1 != nullptr && n1->field_18 == -1 && !n1->IsPending && n1->unknown_B0 == -1
		&& n1->unknown_B4 == -1 && n1->unknown_AC == -1 && ta->PlanningNodes.Count == 1 && ta->PlanningNodes.Items[0] == n1
		&& n1->PlanningMembers.Count == 1 && n1->PlanningMembers.Items[0]->Owner == &c.a
		&& SamePacket(n1->PlanningMembers.Items[0]->Packet, toFive));
	Check("add order: a move, no refusal", Planning::PendingRefusal == -1 && Lines::Count() == 0);
	Check("add order: already there", Planning::AddOrder(&c.a, &toFive) && PlanningNodeClass::Unknown1.Count == 1
		&& n1->PlanningMembers.Count == 1 && ta->PlanningNodes.Count == 1);

	// b to the same place: the same node, a path of its own.
	Check("add order: b", Planning::AddOrder(&c.b, &toFive));
	PlanningTokenClass * const tb = c.b.GetPlanningToken();
	Check("add order: b at the node", PlanningNodeClass::Unknown1.Count == 1 && n1->PlanningMembers.Count == 2
		&& n1->PlanningMembers.Items[1]->Owner == &c.b && tb != nullptr && tb->PlanningNodes.Count == 1
		&& PlanningTokenClass::Array.Count == 2 && PlanningTokenClass::PlannedCount[2] == 2);

	// Another frame at the place: a new node, which every member of a's last
	// node joins with the order aimed at it.
	EventClass const framed = Order(2, 5, 5, Mission::Move, 7);
	Check("add order: another frame", Planning::AddOrder(&c.a, &framed) && PlanningNodeClass::Unknown1.Count == 2);
	PlanningNodeClass * const n2 = PlanningNodeClass::Unknown1.Items[1];
	Check("add order: the group joins", n2->field_18 == 7 && n2->PlanningMembers.Count == 2
		&& n2->PlanningMembers.Items[0]->Owner == &c.a && n2->PlanningMembers.Items[1]->Owner == &c.b
		&& SamePacket(n2->PlanningMembers.Items[0]->Packet, AimedAt(framed, &c.a))
		&& SamePacket(n2->PlanningMembers.Items[1]->Packet, AimedAt(framed, &c.b)) && ta->PlanningNodes.Count == 2
		&& tb->PlanningNodes.Count == 2 && tb->PlanningNodes.Items[1] == n2 && PlanningTokenClass::PlannedCount[2] == 2);

	// A closed loop refuses: told to the current player only; the refusal
	// of the frame is set first.
	EventClass const toSix = Order(2, 6, 6);
	ta->StepsToClosedLoop = 0;
	Check("add order: a loop", !Planning::AddOrder(&c.a, &toSix) && Lines::Count() == 1
		&& Lines::Newest("MISSING:'MSG:PostLoop'") && PlanningNodeClass::Unknown1.Count == 2);
	Planning::WarningShown = false;
	Lines::Clear();
	EventClass const theirs = Order(3, 6, 6);
	Check("add order: a loop, another house: nothing told", !Planning::AddOrder(&c.a, &theirs) && Lines::Count() == 0);
	EventClass const capture = Order(2, 6, 6, Mission::Capture);
	Planning::AddOrder(&c.a, &capture);
	Check("add order: a capture, refusal 0", Planning::PendingRefusal == 0);
	Planning::PendingRefusal = -1;
	EventClass const attackCell = Order(2, 6, 6, Mission::Attack);
	Planning::AddOrder(&c.a, &attackCell);
	Check("add order: a cell order, refusal 0", Planning::PendingRefusal == 0);
	Planning::PendingRefusal = -1;
	for (int i = 0; i < 13; ++i) {
		ta->PlanningNodes.AddItem(n2); // 15 nodes
	}
	Planning::AddOrder(&c.a, &toSix);
	Check("add order: 15 nodes, refusal 2", Planning::PendingRefusal == 2);
	ta->StepsToClosedLoop = -1;
	ta->PlanningNodes.AddItem(n2); // 16
	Planning::WarningShown = false;
	Lines::Clear();
	Check("add order: 16 nodes", !Planning::AddOrder(&c.a, &toSix) && Lines::Newest("MISSING:'MSG:NodeMaximum'")
		&& PlanningNodeClass::Unknown1.Count == 2);
	ta->PlanningNodes.Count = 2;
	Planning::PendingRefusal = -1;

	// A path ending in an order that cannot be followed.
	EventClass * const last = n2->PlanningMembers.Items[0]->Packet; // a's at n2
	last->MegaMission.Mission = static_cast<unsigned char>(Mission::Enter);
	Planning::WarningShown = false;
	Lines::Clear();
	Check("add order: after an entry", !Planning::AddOrder(&c.a, &toSix)
		&& Lines::Newest("MISSING:'MSG:PostTerminatingCommand'"));
	last->MegaMission.Mission = static_cast<unsigned char>(Mission::Attack);
	Planning::WarningShown = false;
	Lines::Clear();
	Check("add order: after a cell attack", !Planning::AddOrder(&c.a, &toSix)
		&& Lines::Newest("MISSING:'MSG:PostContinualCommand'"));
	Planning::WarningShown = false;
	Lines::Clear();
	Check("add order: after a cell attack, another house", !Planning::AddOrder(&c.a, &theirs) && Lines::Count() == 0);
	last->MegaMission.Mission = static_cast<unsigned char>(Mission::Move);
	Check("add order: nothing added by the refusals", ta->PlanningNodes.Count == 2 && PlanningNodeClass::Unknown1.Count == 2);
	Planning::WarningShown = false;
	Lines::Clear();

	// LIBRARY Delta6 (Phobos 0.6): 256 nodes a path; the refusal of the
	// frame at 255.
	Library::Select(Library::Id::Delta6);
	Planning::PendingRefusal = -1;
	while (ta->PlanningNodes.Count < 16) {
		ta->PlanningNodes.AddItem(n2);
	}
	EventClass const toEight = Order(2, 8, 8);
	Check("delta6 add order: a 17th node", Planning::AddOrder(&c.a, &toEight) && ta->PlanningNodes.Count == 17
		&& Planning::PendingRefusal == -1 && Lines::Count() == 0);
	while (ta->PlanningNodes.Count < 255) {
		ta->PlanningNodes.AddItem(n2);
	}
	EventClass const toNine = Order(2, 9, 9);
	Check("delta6 add order: 255 nodes, taken, refusal 2", Planning::AddOrder(&c.a, &toNine)
		&& Planning::PendingRefusal == 2 && ta->PlanningNodes.Count == 256);
	Planning::PendingRefusal = -1;
	Planning::WarningShown = false;
	Lines::Clear();
	EventClass const toTen = Order(2, 10, 10);
	Check("delta6 add order: 256 nodes, refused", !Planning::AddOrder(&c.a, &toTen)
		&& Lines::Newest("MISSING:'MSG:NodeMaximum'"));
	Library::Clear();
	Planning::PendingRefusal = -1;
	Planning::WarningShown = false;
	Lines::Clear();
	ClearPlans();
	HouseClass::CurrentPlayer = nullptr;
}

void TestLoops()
{
	Cast & c = *cast;
	ResetLists();
	HouseClass::CurrentPlayer = &c.house;
	Picked owner;
	Picked f;
	Picked g;
	Picked h;
	for (Picked * techno : {&owner, &f, &g, &h}) {
		techno->Owner = &c.house;
	}
	// owner's path m0 .. m3, its loop m2, m3.
	PlanningNodeClass * m[4] = {};
	for (int i = 0; i < 4; ++i) {
		EventClass const order = Order(2, 5 + i, 5);
		Planning::AddOrder(&owner, &order);
		m[i] = PlanningNodeClass::Unknown1.Items[i];
	}
	PlanningTokenClass * const path = owner.GetPlanningToken();
	Check("loops: the path", path->PlanningNodes.Count == 4 && path->PlanningNodes.Items[3] == m[3]);

	// Closing owner's loop at m2: once a frame, the selected members of the
	// last node deselected.
	owner.IsSelected = true;
	Planning::unknown_AC4CC8 = false;
	Planning::CloseLoopAt(&owner, m[2]);
	Check("close loop: at m2", path->StepsToClosedLoop == 2 && path->ClosedLoopNodeCount == 2 && path->field_98
		&& Planning::unknown_AC4CC8 && owner.Deselects == 1);
	Planning::CloseLoopAt(&owner, m[2]);
	Check("close loop: once a frame", owner.Deselects == 1);
	owner.IsSelected = false;

	// f joins at m1, before the loop: m1 .. m3 shared, the loop starts at
	// m2 on f's path; the last node's selected members deselected.
	EventClass const fOrder = Order(2, 9, 9);
	Planning::AddOrder(&f, &fOrder); // f gets a token (and a node of its own)
	PlanningNodeClass * const own = PlanningNodeClass::Unknown1.Items[4];
	f.IsSelected = true;
	Planning::unknown_AC4CD0 = false;
	Planning::JoinLoopAt(&f, m[1]);
	PlanningTokenClass const * const fp = f.GetPlanningToken();
	Check("join loop: before the loop", fp->PlanningNodes.Count == 4 && fp->PlanningNodes.Items[0] == own
		&& fp->PlanningNodes.Items[1] == m[1] && fp->PlanningNodes.Items[3] == m[3] && fp->StepsToClosedLoop == 2
		&& fp->ClosedLoopNodeCount == 2 && fp->field_98);
	Check("join loop: f's order at m1 aimed at f", m[1]->PlanningMembers.Count == 2
		&& m[1]->PlanningMembers.Items[1]->Owner == &f);
	Check("join loop: deselected once a frame", Planning::unknown_AC4CD0 && f.Deselects == 1 && owner.Deselects == 1);
	f.IsSelected = false;

	// g joins at m3, after the loop's start: m3, then m2 (owner's order
	// aimed at g); g's loop starts at m3.
	EventClass const gOrder = Order(2, 9, 10);
	Planning::AddOrder(&g, &gOrder);
	Planning::unknown_AC4CD0 = false;
	Planning::JoinLoopAt(&g, m[3]);
	PlanningTokenClass const * const gp = g.GetPlanningToken();
	PlanningMemberClass const * const gAtM2 = m[2]->FindMember(&g);
	EventClass const ownersAtM2 = *m[2]->FindMember(&owner)->Packet;
	Check("join loop: after the start", gp->PlanningNodes.Count == 3 && gp->PlanningNodes.Items[1] == m[3]
		&& gp->PlanningNodes.Items[2] == m[2] && gp->StepsToClosedLoop == 1 && gp->ClosedLoopNodeCount == 2
		&& gAtM2 != nullptr && SamePacket(gAtM2->Packet, AimedAt(ownersAtM2, &g)));

	// h joins a path without a loop: no loop, and the last node's members
	// not selected are selected.
	path->StepsToClosedLoop = -1;
	path->ClosedLoopNodeCount = -1;
	EventClass const hOrder = Order(2, 9, 11);
	Planning::AddOrder(&h, &hOrder);
	Planning::unknown_AC4CD0 = false;
	int const selects = owner.Selects + f.Selects + g.Selects + h.Selects;
	Planning::JoinLoopAt(&h, m[2]);
	PlanningTokenClass const * const hp = h.GetPlanningToken();
	Check("join loop: no loop", hp->PlanningNodes.Count == 3 && hp->StepsToClosedLoop == -1
		&& hp->ClosedLoopNodeCount == -1 && hp->field_98);
	// m3's members: owner, f, g (joined at m3) and h.
	Check("join loop: no loop, the last node's members selected",
		owner.Selects + f.Selects + g.Selects + h.Selects == selects + 4 && h.Selects == 1);
	Planning::unknown_AC4CC8 = false;
	Planning::unknown_AC4CD0 = false;
	ClearPlans();
	HouseClass::CurrentPlayer = nullptr;
}

void TestExecuteEvent(World & world)
{
	Cast & c = *cast;
	ResetLists();
	Lines::Clear();
	HouseClass::CurrentPlayer = &c.house;
	c.a.UniqueID = 0x1001; // ids of their own for TargetIndex
	c.b.UniqueID = 0x1002;
	TargetIndex.Add_Index(c.a.Fetch_ID(), &c.a);
	TargetIndex.Add_Index(c.b.Fetch_ID(), &c.b);

	// Any other kind: an order for the techno Whom names.
	EventClass const toFive = AimedAt(Order(2, 5, 5), &c.a);
	Planning::ExecuteEvent(&toFive);
	PlanningTokenClass * const ta = c.a.GetPlanningToken();
	Check("execute: an order", ta != nullptr && ta->PlanningNodes.Count == 1);
	EventClass const toSix = AimedAt(Order(2, 6, 6), &c.a);
	Planning::ExecuteEvent(&toSix);
	EventClass const toSeven = AimedAt(Order(2, 7, 7), &c.a);
	Planning::ExecuteEvent(&toSeven);
	PlanningNodeClass * const n5 = ta->PlanningNodes.Items[0];
	PlanningNodeClass * const n6 = ta->PlanningNodes.Items[1];
	PlanningNodeClass * const n7 = ta->PlanningNodes.Items[2];
	Check("execute: three nodes", ta->PlanningNodes.Count == 3);

	// PlanCommit: the house's paths forget their chosen branches.
	n6->unknown_B4 = 5;
	ta->field_8C = 1;
	EventClass const commitOther(3, EventType::PlanCommit);
	Planning::ExecuteEvent(&commitOther);
	Check("execute: commit, another house: nothing", n6->unknown_B4 == 5 && ta->field_8C == 1);
	bool const listed = TechnoClass::Array.FindItemIndex(&c.a) != -1;
	if (!listed) {
		TechnoClass::Array.AddItem(&c.a);
	}
	EventClass const commit(2, EventType::PlanCommit);
	Planning::ExecuteEvent(&commit);
	Check("execute: commit", n6->unknown_B4 == -1 && ta->field_8C == -1);
	if (!listed) {
		TechnoClass::Array.RemoveItem(TechnoClass::Array.FindItemIndex(&c.a));
	}

	// PlanNodeDelete: the node at the cell's place goes; the one after it on
	// the path becomes unknown_AC4BF0 for the current player.
	TargetClass const five(CellStruct{5, 5});
	EventClass const deleteFive(2, EventType::PlanNodeDelete, five.m_ID, five.m_RTTI);
	PlanningNodeClass::unknown_AC4BF0 = nullptr;
	Planning::ExecuteEvent(&deleteFive);
	Check("execute: delete", ta->PlanningNodes.Count == 2 && ta->PlanningNodes.Items[0] == n6
		&& PlanningNodeClass::unknown_AC4BF0 == n6);
	TargetClass const seven(CellStruct{7, 7});
	EventClass const deleteSevenOther(3, EventType::PlanNodeDelete, seven.m_ID, seven.m_RTTI);
	Planning::ExecuteEvent(&deleteSevenOther);
	Check("execute: delete, another house's node: nothing", ta->PlanningNodes.Count == 2);
	PlanningNodeClass::unknown_AC4BF0 = nullptr;
	EventClass deleteSeven(2, EventType::PlanNodeDelete, seven.m_ID, seven.m_RTTI);
	deleteSeven.HouseIndex = -1; // the constructors make no event for -1
	Planning::ExecuteEvent(&deleteSeven);
	Check("execute: delete, any house; nothing after it", ta->PlanningNodes.Count == 1
		&& PlanningNodeClass::unknown_AC4BF0 == nullptr);
	(void)n7;

	// PlanConnect: b, without a path, joins at a's node; a closes its loop
	// at its own node.
	EventClass const toEight = AimedAt(Order(2, 8, 8), &c.a);
	Planning::ExecuteEvent(&toEight); // a: n6, n8
	TargetClass const whomB(&c.b);
	TargetClass const six(CellStruct{6, 6});
	EventClass const connectB(2, EventType::PlanConnect, whomB, six);
	Planning::unknown_AC4CD0 = true; // no selections made (Asked selects for real)
	Planning::ExecuteEvent(&connectB);
	PlanningTokenClass const * const tb = c.b.GetPlanningToken();
	Check("execute: connect, joined", tb != nullptr && tb->PlanningNodes.Count == 2 && tb->PlanningNodes.Items[0] == n6
		&& tb->StepsToClosedLoop == -1 && tb->field_98);
	TargetClass const whomA(&c.a);
	EventClass const connectA(2, EventType::PlanConnect, whomA, six);
	Planning::unknown_AC4CC8 = false;
	Planning::ExecuteEvent(&connectA);
	Check("execute: connect, the loop closed", ta->StepsToClosedLoop == 0 && ta->ClosedLoopNodeCount == 2
		&& ta->field_98 && Planning::unknown_AC4CC8);
	TargetClass const nine(CellStruct{9, 9});
	EventClass const connectNowhere(2, EventType::PlanConnect, whomA, nine);
	ta->StepsToClosedLoop = -1;
	Planning::ExecuteEvent(&connectNowhere);
	Check("execute: connect, no node there: nothing", ta->StepsToClosedLoop == -1);
	(void)world;

	Planning::unknown_AC4CC8 = false;
	Planning::unknown_AC4CD0 = false;
	Planning::WarningShown = false;
	Lines::Clear();
	ClearPlans();
	TargetIndex.Clear();
	c.a.UniqueID = -1;
	c.b.UniqueID = -1;
	HouseClass::CurrentPlayer = nullptr;
}

void TestPickAndRelease()
{
	Cast & c = *cast;
	ResetLists();
	Lines::Clear();
	HouseClass::CurrentPlayer = &c.house;
	c.a.UniqueID = 0x1001;
	c.b.UniqueID = 0x1002;
	bool const savedActive = PlanningNodeClass::PlanningModeActive;
	DisplayClass & display = DisplayClass::Instance;
	for (int & shown : Planning::HintCounts) {
		shown = 0;
	}
	{
		TwoNodes path; // a: p at (5, 5), q at (6, 6)
		PlanningNodeClass * const p = path.p;
		PlanningNodeClass * const q = path.q;
		PlanningNodeClass::Unknown1.AddItem(p);
		PlanningNodeClass::Unknown1.AddItem(q);
		Point2D at{};
		q->GetScreenPoint(&at);
		int const farX = at.X + 1000;

		// Picking.
		PlanningNodeClass::PlanningModeActive = false;
		PlanningNodeClass::unknown_AC4CCC = q;
		Check("pick: the mode off", !Planning::PickNodeAt(at.X, at.Y) && PlanningNodeClass::unknown_AC4C38 == nullptr);
		PlanningNodeClass::PlanningModeActive = true;
		DisplayClass::CursorShown = false;
		display.MouseCursorLastIndex = 9;
		display.MouseCursorIsMini = false;
		Check("pick: the hovered node", Planning::PickNodeAt(at.X - 8, at.Y + 7) && PlanningNodeClass::unknown_AC4C38 == q
			&& display.MouseCursorLastIndex == 0 && display.MouseCursorIsMini);
		display.MouseCursorLastIndex = 9;
		Check("pick: the node edited again: on a free node, true", Planning::PickNodeAt(at.X, at.Y)
			&& PlanningNodeClass::unknown_AC4C38 == q && display.MouseCursorLastIndex == 9 && Lines::Count() == 0);
		ObjectClass::CurrentObjects.AddItem(&c.a); // q ends a's path: it stands against q
		Check("pick: a node the selection stands against", Planning::PickNodeAt(at.X, at.Y) && Lines::Count() == 1
			&& Lines::Newest("MISSING:'MSG:PlanningModeInvalidNodeX'"));
		ObjectClass::CurrentObjects.Clear();
		Planning::WarningShown = false;
		Lines::Clear();
		FakeObject thing;
		ObjectClass::CurrentObjects.AddItem(&thing);
		Check("pick: no node, a selection the mode cannot take", Planning::PickNodeAt(farX, at.Y)
			&& Lines::Newest("MISSING:'MSG:PlanningModeNoUnknowns'"));
		ObjectClass::CurrentObjects.Clear();
		Planning::WarningShown = false;
		Lines::Clear();
		Check("pick: no node, a node edited", Planning::PickNodeAt(farX, at.Y) && Lines::Count() == 0);
		PlanningNodeClass::unknown_AC4C38 = nullptr;
		PlanningNodeClass::unknown_AC4CCC = nullptr;
		Check("pick: nothing", !Planning::PickNodeAt(farX, at.Y));

		// Letting go.
		PlanningNodeClass::PlanningModeActive = false;
		Check("release: the mode off", !Planning::ReleaseNodeAt(at.X, at.Y));
		PlanningNodeClass::PlanningModeActive = true;
		PlanningNodeClass::unknown_AC4CCC = q;
		PlanningNodeClass::unknown_AC4C38 = q;
		PlanningNodeClass::unknown_AC4BF0 = nullptr;
		DisplayClass::CursorShown = false;
		display.MouseCursorLastIndex = 9;
		Check("release: on the node edited, nothing selected", Planning::ReleaseNodeAt(at.X + 7, at.Y - 8)
			&& display.MouseCursorLastIndex == 0 && PlanningNodeClass::unknown_AC4C38 == nullptr
			&& PlanningNodeClass::unknown_AC4BF0 == q && Lines::Newest("MISSING:'MSG:PlanningModeDeleteHelp'"));
		Lines::Clear();
		PlanningNodeClass::unknown_AC4BF0 = nullptr;
		PlanningNodeClass::unknown_AC4C38 = p;
		Check("release: on another node, let go", Planning::ReleaseNodeAt(at.X, at.Y)
			&& PlanningNodeClass::unknown_AC4C38 == nullptr);
		PlanningNodeClass::unknown_AC4CCC = nullptr;
		PlanningNodeClass::unknown_AC4C38 = p;
		ObjectClass::CurrentObjects.AddItem(&c.a);
		Check("release: on a node the selection stands against", Planning::ReleaseNodeAt(at.X, at.Y)
			&& PlanningNodeClass::unknown_AC4C38 == p);
		ObjectClass::CurrentObjects.Clear();
		PlanningNodeClass::unknown_AC4C38 = nullptr;
		Check("release: nothing", !Planning::ReleaseNodeAt(farX, at.Y));

		// The selection connected to the node edited: a (its last node's
		// members: a) and b (no path), each once; the thing is no techno.
		EventClass::OutList.Count = EventClass::OutList.Head = EventClass::OutList.Tail = 0;
		ObjectClass::CurrentObjects.AddItem(&c.a);
		ObjectClass::CurrentObjects.AddItem(&thing);
		ObjectClass::CurrentObjects.AddItem(&c.b);
		ObjectClass::CurrentObjects.AddItem(&c.a);
		PlanningNodeClass::unknown_AC4C38 = q;
		Planning::ConnectSelection();
		TargetClass const six(CellStruct{6, 6});
		auto connects = [&](int index, TechnoClass * techno) {
			EventClass const & event = EventClass::OutList[index];
			TargetClass const whom(techno);
			return event.Type == EventType::PlanConnect && event.HouseIndex == 2
				&& event.Frame == static_cast<unsigned>(Unsorted::CurrentFrame) && event.Archive.Whom1.ID == whom.m_ID
				&& event.Archive.Whom1.RTTI == whom.m_RTTI && event.Archive.Whom2.ID == six.m_ID
				&& event.Archive.Whom2.RTTI == six.m_RTTI;
		};
		Check("connect: a, then b", EventClass::OutList.Count == 2 && connects(0, &c.a) && connects(1, &c.b));
		Check("connect: the node let go, the loop tip", PlanningNodeClass::unknown_AC4C38 == nullptr
			&& Planning::HintCounts[3] == 1 && Lines::Newest("MISSING:'MSG:PlanningModeLoopHelp'"));
		ObjectClass::CurrentObjects.Clear();
		EventClass::OutList.Count = EventClass::OutList.Head = EventClass::OutList.Tail = 0;
		DisplayClass::CursorShown = true;
	}
	Lines::Clear();
	PlanningNodeClass::PlanningModeActive = savedActive;
	c.a.UniqueID = -1;
	c.b.UniqueID = -1;
	HouseClass::CurrentPlayer = nullptr;
	ResetLists();
}

} // namespace

int main()
{
	static World world;
	static Lines lines;
	(void)lines;
	static Cast theCast;
	cast = &theCast;
	TestUnlist();
	TestClearPath();
	TestRemoveNodeAt();
	TestBranches();
	TestLoopMembers();
	TestScreenAndDump(world);
	TestHover(world);
	TestUpdate();
	TestUpdateQueuesNext();
	TestClearAll();
	TestTips();
	TestDeleteNode();
	TestAttackMoves();
	TestAddOrder();
	TestLoops();
	TestExecuteEvent(world);
	TestPickAndRelease();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
