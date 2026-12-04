// The planning mode's functions nothing in the executable calls (wave 25b,
// upper range, part B): the field accessors of the four planning classes and
// the helpers whose bodies the callers hold in line, on the wave 10a world.
// Expected values by hand from the disassembly: points and rectangles from
// the cells' centres through the converted Planning::ScreenPoint, the clip
// from the converted TacticalClass::ViewBounds, pixels in the 5-6-5 format by
// hand (the same houses as tests/w17u_planhelp_test.cpp).
// VERIFIES 0x633A20
// VERIFIES 0x633A40
// VERIFIES 0x633A50
// VERIFIES 0x633A60
// VERIFIES 0x633A70
// VERIFIES 0x633A80
// VERIFIES 0x633A90
// VERIFIES 0x633AA0
// VERIFIES 0x633AB0
// VERIFIES 0x633AE0
// VERIFIES 0x633B00
// VERIFIES 0x633B10
// VERIFIES 0x633B30
// VERIFIES 0x633B40
// VERIFIES 0x633B50
// VERIFIES 0x633B70
// VERIFIES 0x633B80
// VERIFIES 0x633C60
// VERIFIES 0x633CC0
// VERIFIES 0x633E50
// VERIFIES 0x633E60
// VERIFIES 0x633EA0
// VERIFIES 0x633F20
// VERIFIES 0x634360
// VERIFIES 0x6343B0
// VERIFIES 0x634470
// VERIFIES 0x634630
// VERIFIES 0x634680
// VERIFIES 0x634700
// VERIFIES 0x634710
// VERIFIES 0x634720
// VERIFIES 0x634740
// VERIFIES 0x6347A0
// VERIFIES 0x634800
// VERIFIES 0x634810
// VERIFIES 0x634850
// VERIFIES 0x634880
// VERIFIES 0x6348F0
// VERIFIES 0x634950
// VERIFIES 0x634960
// VERIFIES 0x635210
// VERIFIES 0x635560
// VERIFIES 0x635680
// VERIFIES 0x635DF0
// VERIFIES 0x635E90
// VERIFIES 0x635F80
// VERIFIES 0x636110
// VERIFIES 0x636520
// VERIFIES 0x636530
// VERIFIES 0x636540
// VERIFIES 0x636550
// VERIFIES 0x636980
// VERIFIES 0x636D90
// VERIFIES 0x636DA0
// VERIFIES 0x636DD0
// VERIFIES 0x636DE0
// VERIFIES 0x636EC0
// VERIFIES 0x636EE0
// VERIFIES 0x636F00
// VERIFIES 0x636F60
// VERIFIES 0x636F80
// VERIFIES 0x636FA0
// VERIFIES 0x636FC0
// VERIFIES 0x636FD0
// VERIFIES 0x636FE0
// VERIFIES 0x637000
// VERIFIES 0x637010
// VERIFIES 0x637020
// VERIFIES 0x637030
// VERIFIES 0x637040
// VERIFIES 0x637750
// VERIFIES 0x6377B0
// VERIFIES 0x637920
// VERIFIES 0x637AB0
// VERIFIES 0x638A20
// VERIFIES 0x638B50
// VERIFIES 0x638C20
// VERIFIES 0x638DC0
// VERIFIES 0x638E20
// VERIFIES 0x638F90
// VERIFIES 0x639210
// VERIFIES 0x6392D0
// VERIFIES 0x6393A0
// VERIFIES 0x639470
// VERIFIES 0x6394E0
// VERIFIES 0x6395B0
// VERIFIES 0x639F60
// VERIFIES 0x639FB0
// VERIFIES 0x63A210
// VERIFIES 0x63A280
// VERIFIES 0x63A360
// VERIFIES 0x63A440
// VERIFIES 0x63A4A0
// VERIFIES 0x63AD30
// VERIFIES 0x63AD40
// VERIFIES 0x63B080
// VERIFIES 0x63B090
// VERIFIES 0x63CE40
// VERIFIES 0x63CF10
// VERIFIES 0x63CFC0
// VERIFIES 0x63D2D0
// VERIFIES 0x63D500
// VERIFIES 0x63D520
// VERIFIES 0x63EFB0
#include "w10a_world.h"

#include "bitfont/bitfont.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "event/eventclass.h"
#include "fakes.h"
#include "game/typeselecting.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "messagelist/messagelistclass.h"
#include "mission/missioncontrolclass.h"
#include "planning/planningtokenclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "target/targetclass.h"
#include "target/targetindex.h"
#include "text/stringtable.h"
#include "ui/textlabelclass.h"
#include "w15a_ownedfont.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <vector>

using namespace W10a;

namespace {

EventTarget CellTarget(int x, int y)
{
	TargetClass const target(CellStruct{static_cast<short>(x), static_cast<short>(y)});
	return EventTarget{target.m_ID, target.m_RTTI};
}

// A MegaMission aiming at cell (x, y), or of `type` with no target.
EventClass MakePacket(EventType type, int x = -1, int y = -1)
{
	alignas(EventClass) unsigned char block[sizeof(EventClass)] = {};
	EventClass * const packet = new (block) EventClass(0, type);
	if (x >= 0) {
		packet->MegaMission.Target = CellTarget(x, y);
	}
	return *packet;
}

CoordStruct Centre(World & world, int x, int y)
{
	CoordStruct centre;
	world.At(x, y).GetCenterCoords(&centre);
	return centre;
}

Point2D Screen(CoordStruct const & coords)
{
	Point2D point;
	Planning::ScreenPoint(&point, &coords);
	return point;
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

bool SameRect(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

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

// The message lines (as in tests/w17u_planning_test.cpp): a font whose every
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

// A foot unit at a chosen cell.
class Placed final : public FakeFoot
{
public:
	CellStruct * GetMapCoords(CellStruct * result) const override
	{
		*result = Cell;
		return result;
	}
	CellStruct Cell{};
};

// The composite surface: each rectangle written down.
class Recorder final : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool DrawRectEx(RectangleStruct const * clip, RectangleStruct const * rect, unsigned color) override
	{
		Calls.push_back(Text("rect", *clip, *rect, color));
		return true;
	}
	bool FillRectEx(RectangleStruct const & clip, RectangleStruct const & rect, unsigned color) override
	{
		Calls.push_back(Text("fill", clip, rect, color));
		return true;
	}
	static std::string Text(char const * kind, RectangleStruct const & clip, RectangleStruct const & rect, unsigned color)
	{
		char line[128];
		std::snprintf(line, sizeof line, "%s %d,%d,%d,%d %d,%d,%d,%d %x", kind, clip.X, clip.Y, clip.Width, clip.Height,
			rect.X, rect.Y, rect.Width, rect.Height, color);
		return line;
	}

	std::vector<std::string> Calls;
};

// A unit with a token of its own.
struct Planner
{
	explicit Planner(HouseClass * house)
	{
		unit.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Techno);
		unit.Owner = house;
		token = new PlanningTokenClass(&unit);
		unit.SetPlanningToken(token);
	}
	~Planner()
	{
		if (token != nullptr) {
			token->PlanningNodes.Clear();
			unit.SetPlanningToken(nullptr);
			delete token;
		}
	}
	Placed unit;
	PlanningTokenClass * token = nullptr;
};

PlanningMemberClass * Member(TechnoClass * owner, int branch, bool selected, EventClass const * packet = nullptr)
{
	PlanningMemberClass * const member = new PlanningMemberClass;
	member->Owner = owner;
	member->Branch = branch;
	member->Selected = selected;
	if (packet != nullptr) {
		member->Packet = static_cast<EventClass *>(::operator new(sizeof(EventClass)));
		std::memcpy(static_cast<void *>(member->Packet), packet, sizeof(EventClass));
	}
	return member;
}

PlanningBranchClass * Branch(EventClass const & packet, int members)
{
	PlanningBranchClass * const branch = new PlanningBranchClass;
	std::memcpy(branch->Packet, &packet, sizeof(branch->Packet));
	branch->MemberCount = members;
	return branch;
}

// Frees a node built by hand (members, packets, branches).
void Free(PlanningNodeClass * node)
{
	for (int i = 0; i < node->PlanningMembers.Count; ++i) {
		::operator delete(node->PlanningMembers.Items[i]->Packet);
		delete node->PlanningMembers.Items[i];
	}
	node->PlanningMembers.Clear();
	node->ClearBranches();
	delete node;
}

void TestAccessors()
{
	alignas(PlanningMemberClass) unsigned char raw[sizeof(PlanningMemberClass)];
	std::memset(raw, 0x5A, sizeof(raw));
	PlanningMemberClass & member = *new (raw) PlanningMemberClass;
	Check("member: constructed empty", member.Owner == nullptr && member.Packet == nullptr && member.Branch == -1
		&& !member.Selected);
	Placed unit;
	EventClass packet = MakePacket(EventType::MegaMission, 3, 4);
	member.SetOwner(&unit);
	member.SetPacket(&packet);
	member.SetBranch(7);
	member.SetSelected(true);
	Check("member: set", member.Owner == &unit && member.Packet == &packet && member.Branch == 7 && member.Selected);
	Check("member: read", member.GetOwner() == &unit && member.GetPacket() == &packet && member.GetBranch() == 7
		&& member.IsSelected());

	PlanningBranchClass branch;
	branch.SetPacket(&packet);
	Check("branch: the packet copied in", std::memcmp(branch.Packet, &packet, sizeof(branch.Packet)) == 0);
	alignas(EventClass) unsigned char out[sizeof(EventClass)] = {};
	branch.GetPacket(reinterpret_cast<EventClass *>(out));
	Check("branch: the packet copied out", std::memcmp(out, &packet, sizeof(branch.Packet)) == 0);
	branch.SetMemberCount(3);
	branch.IncrementMemberCount();
	branch.IncrementMemberCount();
	branch.DecrementMemberCount();
	Check("branch: member count", branch.MemberCount == 4 && branch.GetMemberCount() == 4);
	branch.SetUnknown_74(0x1234);
	Check("branch: unknown_74", branch.unknown_74 == 0x1234 && branch.GetUnknown_74() == 0x1234);

	PlanningNodeClass * const node = new PlanningNodeClass(77);
	Check("node: constructed", node->field_18 == 77 && node->GetFrame() == 77 && node->PlanningMembers.Count == 0
		&& node->PlanningBranches.Count == 0 && node->PlanningMembers.CapacityIncrement == 10 && !node->IsPending
		&& node->unknown_38[0] == 0 && node->SelectedCount == 0 && node->unknown_AC == -1 && node->unknown_B0 == -1
		&& node->unknown_B4 == -1);
	HouseClass house;
	house.ArrayIndex = 2;
	Placed a;
	Placed b;
	Placed c;
	a.Owner = &house;
	EventClass move = MakePacket(EventType::MegaMission, 5, 5);
	move.MegaMission.Mission = static_cast<unsigned char>(Mission::Move);
	EventClass guard = MakePacket(EventType::MegaMission, 5, 5);
	guard.MegaMission.Mission = static_cast<unsigned char>(Mission::Guard);
	node->PlanningMembers.AddItem(Member(&a, 1, false, &move));
	node->PlanningMembers.AddItem(Member(&b, 0, false, &guard));
	Check("node: member count", node->GetMemberCount() == 2);
	Check("node: has member", node->HasMember(&a) && node->HasMember(&b) && !node->HasMember(&c));
	Check("node: the first owner's house", node->GetHouse() == &house);
	node->MakeAttackMoves();
	Check("node: moves become attack moves", node->PlanningMembers.Items[0]->Packet->MegaMission.Mission
			== static_cast<unsigned char>(Mission::AttackMove)
		&& node->PlanningMembers.Items[1]->Packet->MegaMission.Mission == static_cast<unsigned char>(Mission::Guard));
	node->PlanningBranches.AddItem(Branch(move, 1));
	node->PlanningBranches.AddItem(Branch(guard, 1));
	Check("node: branches", node->GetBranchCount() == 2 && node->GetBranch(1) == node->PlanningBranches.Items[1]);
	Check("node: first owner on a branch", node->FirstOwnerOnBranch(0) == &b && node->FirstOwnerOnBranch(1) == &a
		&& node->FirstOwnerOnBranch(2) == nullptr);
	Check("node: nobody selected", !node->HasSelected() && !node->HasUnbranchedLoop());
	node->SelectedCount = 1;
	Check("node: selected, no loop branch", node->HasSelected() && node->HasUnbranchedLoop());
	node->unknown_B0 = 0;
	Check("node: selected, a loop branch", node->HasSelected() && !node->HasUnbranchedLoop());
	Check("node: the loop packet", node->GetLoopPacket() == node->unknown_38);
	Check("node: not pending", !node->GetIsPending());
	node->SetPending();
	Check("node: pending", node->IsPending && node->GetIsPending());
	Free(node);

	// The vector constructor of the token's node list (0x63EFB0).
	VectorClass<PlanningNodeClass *> made(3, nullptr);
	Check("vector: own storage", made.Items != nullptr && made.Capacity == 3 && made.IsInitialized && made.IsAllocated);
	PlanningNodeClass * outside[2] = {};
	VectorClass<PlanningNodeClass *> lent(2, outside);
	Check("vector: lent storage", lent.Items == outside && lent.Capacity == 2 && !lent.IsAllocated);
	VectorClass<PlanningNodeClass *> none(0, nullptr);
	Check("vector: none", none.Items == nullptr && none.Capacity == 0 && !none.IsAllocated);
}

void TestPlaces(World & world)
{
	HouseClass house;
	house.ArrayIndex = 2;
	Placed a;
	a.Owner = &house;
	PlanningNodeClass * const node = new PlanningNodeClass(77);
	EventClass const toFive = MakePacket(EventType::MegaMission, 5, 5);
	EventClass const toSix = MakePacket(EventType::MegaMission, 6, 6);
	EventClass const toSeven = MakePacket(EventType::MegaMission, 7, 7);
	node->PlanningMembers.AddItem(Member(&a, 0, false, &toFive));
	node->PlanningBranches.AddItem(Branch(toSix, 1));
	std::memcpy(node->unknown_38, &toSeven, sizeof(EventClass));
	CoordStruct const five = Centre(world, 5, 5);
	CoordStruct const six = Centre(world, 6, 6);
	CoordStruct const seven = Centre(world, 7, 7);
	Point2D const p = Screen(five);

	Point2D point{};
	Check("event point", Planning::EventPointOf(&toFive, &point) == &point && point.X == p.X && point.Y == p.Y);
	CoordStruct coords{};
	Check("branch coords", node->GetBranchCoords(&coords, 0) == &coords && Same(coords, six));
	Check("loop coords", node->GetLoopCoords(&coords) == &coords && Same(coords, seven));
	Point2D const p6 = Screen(six);
	Point2D const p7 = Screen(seven);
	Check("branch point", node->GetBranchScreenPoint(&point, 0) == &point && point.X == p6.X && point.Y == p6.Y);
	Check("loop point", node->GetLoopScreenPoint(&point) == &point && point.X == p7.X && point.Y == p7.Y);

	// The square: 8 by 8 from p - 4, grown by 4: [p - 8, p + 8).
	Check("under point: the corners", node->IsUnderPoint(p.X - 8, p.Y - 8) && node->IsUnderPoint(p.X + 7, p.Y + 7));
	Check("under point: outside", !node->IsUnderPoint(p.X + 8, p.Y) && !node->IsUnderPoint(p.X - 9, p.Y)
		&& !node->IsUnderPoint(p.X, p.Y + 8) && !node->IsUnderPoint(p.X, p.Y - 9));
	RectangleStruct rect{};
	Check("marker rect: 16 by 16", node->GetMarkerRect(&rect) == &rect
		&& SameRect(rect, RectangleStruct{p.X - 8, p.Y - 8, 16, 16}));
	Check("wide rect: 24 by 24", node->GetWideRect(&rect) == &rect
		&& SameRect(rect, RectangleStruct{p.X - 12, p.Y - 12, 24, 24}));

	// The hovered node.
	PlanningNodeClass::unknown_AC4CCC = node;
	Check("hovered: on it", Planning::HoveredNodeAt(p.X - 8, p.Y + 7) == node);
	Check("hovered: off it", Planning::HoveredNodeAt(p.X + 8, p.Y) == nullptr);
	PlanningNodeClass::unknown_AC4CCC = nullptr;
	Check("hovered: none", Planning::HoveredNodeAt(p.X, p.Y) == nullptr);

	// The lists: Unknown1 (the nodes) and Unknown2 (the shown ones).
	PlanningNodeClass::Unknown1.Clear();
	PlanningNodeClass::Unknown2.Clear();
	PlanningNodeClass * const other = new PlanningNodeClass(78);
	other->PlanningMembers.AddItem(Member(&a, 0, false, &toSix));
	Planning::ListNode(other);
	Planning::ListNode(node);
	Planning::ListShown(node);
	Check("listed", PlanningNodeClass::Unknown1.Count == 2 && PlanningNodeClass::Unknown1.Items[1] == node
		&& PlanningNodeClass::Unknown2.Count == 1 && PlanningNodeClass::Unknown2.Items[0] == node);
	Check("node at point", Planning::NodeAtPoint(p.X + 7, p.Y - 8) == node && Planning::NodeAtPoint(p6.X, p6.Y) == other
		&& Planning::NodeAtPoint(p.X + 8, p.Y) == nullptr);
	Check("shown node at point", Planning::ShownNodeAtPoint(p.X, p.Y) == node
		&& Planning::ShownNodeAtPoint(p6.X, p6.Y) == nullptr);
	Check("shown node at", Planning::ShownNodeAt(five.X, five.Y, five.Z) == node
		&& Planning::ShownNodeAt(six.X, six.Y, six.Z) == nullptr);
	// By place, frame and controlling house (no current player: the owner's
	// house index).
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = nullptr;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 3;
	Check("find node: place, frame, house", Planning::FindNode(2, 77, five.X, five.Y, five.Z) == node);
	Check("find node: any frame and house", Planning::FindNode(-1, -1, six.X, six.Y, six.Z) == other);
	Check("find node: another house", Planning::FindNode(3, 77, five.X, five.Y, five.Z) == nullptr);
	Check("find node: another frame", Planning::FindNode(2, 78, five.X, five.Y, five.Z) == nullptr);
	Check("find node: another place", Planning::FindNode(2, 77, five.X + 1, five.Y, five.Z) == nullptr);
	SessionClass::Instance.GameMode = savedMode;
	HouseClass::CurrentPlayer = savedPlayer;
	Planning::ClearShown();
	Check("shown cleared", PlanningNodeClass::Unknown2.Count == 0 && PlanningNodeClass::Unknown2.Items == nullptr
		&& !PlanningNodeClass::Unknown2.IsAllocated && PlanningNodeClass::Unknown2.Capacity == 0);
	PlanningNodeClass::Unknown1.Clear();

	// The loop's branch: the first branch aiming where unknown_38 aims.
	node->PlanningBranches.AddItem(Branch(toSeven, 1));
	node->SelectedCount = 0;
	node->unknown_B0 = 5;
	node->FindLoopBranch();
	Check("loop branch: nobody selected", node->unknown_B0 == -1);
	node->SelectedCount = 1;
	node->FindLoopBranch();
	Check("loop branch: the second", node->unknown_B0 == 1);
	std::memcpy(node->unknown_38, &toFive, sizeof(EventClass));
	node->FindLoopBranch();
	Check("loop branch: none aims there", node->unknown_B0 == -1);

	// The markers on the composite surface.
	Recorder recorder;
	Surface * const savedComposite = DSurface::Composite;
	DSurface::Composite = &recorder;
	RectangleStruct const savedWindow = DSurface::WindowBounds;
	bool const savedArmageddon = Unsorted::ArmageddonMode;
	Unsorted::ArmageddonMode = true;
	DSurface::WindowBounds = RectangleStruct{0, 0, 4000, 4000};
	RectangleStruct view;
	TacticalClass::ViewBounds(&view);
	node->DrawThickMarker(0x77);
	Check("thick marker: 16, 14 and 12", recorder.Calls.size() == 3
		&& recorder.Calls[0] == Recorder::Text("rect", view, RectangleStruct{p.X - 8, p.Y - 8, 16, 16}, 0x77)
		&& recorder.Calls[1] == Recorder::Text("rect", view, RectangleStruct{p.X - 7, p.Y - 7, 14, 14}, 0x77)
		&& recorder.Calls[2] == Recorder::Text("rect", view, RectangleStruct{p.X - 6, p.Y - 6, 12, 12}, 0x77));
	recorder.Calls.clear();
	node->DrawWideMarker(0x66);
	Check("wide marker: 24, 22 and 20", recorder.Calls.size() == 3
		&& recorder.Calls[0] == Recorder::Text("rect", view, RectangleStruct{p.X - 12, p.Y - 12, 24, 24}, 0x66)
		&& recorder.Calls[1] == Recorder::Text("rect", view, RectangleStruct{p.X - 11, p.Y - 11, 22, 22}, 0x66)
		&& recorder.Calls[2] == Recorder::Text("rect", view, RectangleStruct{p.X - 10, p.Y - 10, 20, 20}, 0x66));
	recorder.Calls.clear();
	node->unknown_B4 = 0x55; // GetNodePixel answers the kept pixel
	node->FillNodeMarker();
	Check("node fill: 6 by 6 in the node's pixel", recorder.Calls.size() == 1
		&& recorder.Calls[0] == Recorder::Text("fill", view, RectangleStruct{p.X - 3, p.Y - 3, 6, 6}, 0x55));
	DSurface::WindowBounds = savedWindow;
	Unsorted::ArmageddonMode = savedArmageddon;
	DSurface::Composite = savedComposite;

	// The connect event: the techno and the object the first order aims at.
	HouseClass player;
	player.ArrayIndex = 1;
	HouseClass::CurrentPlayer = &player;
	EventClass::OutList.Count = EventClass::OutList.Head = EventClass::OutList.Tail = 0;
	Planning::ConnectTo(&a, node);
	EventClass const & queued = EventClass::OutList[0];
	TargetClass const whom(&a);
	EventTarget const cell = CellTarget(5, 5);
	Check("connect: queued", EventClass::OutList.Count == 1 && queued.Type == EventType::PlanConnect
		&& queued.HouseIndex == 1 && queued.Frame == static_cast<unsigned>(Unsorted::CurrentFrame)
		&& queued.Archive.Whom1.ID == whom.m_ID && queued.Archive.Whom1.RTTI == whom.m_RTTI
		&& queued.Archive.Whom2.ID == cell.ID && queued.Archive.Whom2.RTTI == cell.RTTI);
	EventClass const nothing = MakePacket(EventType::MegaMission);
	std::memcpy(static_cast<void *>(other->PlanningMembers.Items[0]->Packet), &nothing, sizeof(EventClass));
	Planning::ConnectTo(&a, other);
	Check("connect: aiming at nothing, nothing queued", EventClass::OutList.Count == 1);
	EventClass::OutList.Count = EventClass::OutList.Head = EventClass::OutList.Tail = 0;
	HouseClass::CurrentPlayer = savedPlayer;
	Free(other);
	Free(node);
}

void TestPaths(World & world)
{
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = nullptr;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 3;
	HouseClass house;
	house.ArrayIndex = 2;
	Planner a(&house);
	PlanningTokenClass * const token = a.token;
	EventClass const toFive = MakePacket(EventType::MegaMission, 5, 5);
	EventClass const toSix = MakePacket(EventType::MegaMission, 6, 6);
	EventClass const toSeven = MakePacket(EventType::MegaMission, 7, 7);
	PlanningNodeClass * const n1 = new PlanningNodeClass(1);
	PlanningNodeClass * const n2 = new PlanningNodeClass(2);
	PlanningNodeClass * const n3 = new PlanningNodeClass(3);
	n1->AddMember(&a.unit, &toFive);
	n2->AddMember(&a.unit, &toSix);
	n3->AddMember(&a.unit, &toSeven);
	(void)world;

	// The nodes before and after, around the path's ends.
	Check("previous: around to the last", n1->PreviousOn(&a.unit) == n3 && n2->PreviousOn(&a.unit) == n1);
	Check("next: around to the first", n3->NextOn(&a.unit) == n1 && n1->NextOn(&a.unit) == n2);
	PlanningNodeClass * const loose = new PlanningNodeClass(4);
	Check("previous and next: not on the path", loose->PreviousOn(&a.unit) == nullptr
		&& loose->NextOn(&a.unit) == nullptr);
	Check("in loop: without members", !loose->IsInLoop());

	// The token's fields.
	Check("token: owner", token->GetOwner() == &a.unit);
	token->SetField_1C();
	Check("token: field_1C set", token->field_1C && token->GetField_1C());
	token->ClearField_1C();
	Check("token: field_1C cleared", !token->field_1C && !token->GetField_1C());
	a.unit.CurrentMission = Mission::Guard;
	a.unit.QueuedMission = Mission::None;
	Check("token: owner not waiting", !token->IsOwnerWaiting());
	a.unit.CurrentMission = Mission::Wait;
	Check("token: owner waiting", token->IsOwnerWaiting());
	a.unit.CurrentMission = Mission::Guard;
	a.unit.QueuedMission = Mission::Wait;
	Check("token: owner waiting next", token->IsOwnerWaiting());
	a.unit.QueuedMission = Mission::None;

	Check("token: field_8C 0 (AddMember)", token->GetField_8C() == 0);
	token->field_8C = -1;
	Check("token: no next node", !token->IsAtOrAfterNext(0) && token->GetNextIndex() == 3
		&& token->GetNodesFromNext() == 0);
	token->field_8C = 1;
	Check("token: next node 1", !token->IsAtOrAfterNext(0) && token->IsAtOrAfterNext(1) && token->IsAtOrAfterNext(2)
		&& token->GetNextIndex() == 1 && token->GetNodesFromNext() == 2);
	Check("token: has node", token->HasNode(n2) && !token->HasNode(loose) && token->IndexOf(n3) == 2
		&& token->IndexOf(loose) == -1);
	alignas(EventClass) unsigned char packet[sizeof(EventClass)] = {};
	token->GetNodePacket(reinterpret_cast<EventClass *>(packet), 1);
	Check("token: a node's packet", std::memcmp(packet, &toSix, sizeof(EventClass)) == 0);
	std::memcpy(token->LastPacket, &toSeven, sizeof(token->LastPacket));
	std::memset(packet, 0, sizeof packet);
	token->GetLastPacket(reinterpret_cast<EventClass *>(packet));
	Check("token: the last packet", std::memcmp(packet, &toSeven, sizeof(EventClass)) == 0);

	// The loop.
	Check("loop: none", token->GetLoopStart() == nullptr && !token->HasLoop() && !token->IsBeforeLoop()
		&& !token->IsAtLoop() && !n2->IsInLoop());
	token->field_98 = false;
	token->SetLoop(2, 1);
	Check("loop: set", token->ClosedLoopNodeCount == 2 && token->StepsToClosedLoop == 1 && token->field_98
		&& token->GetClosedLoopNodeCount() == 2 && token->GetStepsToClosedLoop() == 1 && token->GetField_98());
	Check("loop: from node 1", token->GetLoopStart() == n2 && token->HasLoop() && token->IsBeforeLoop()
		&& !token->IsAtLoop() && !n1->IsInLoop() && n2->IsInLoop() && n3->IsInLoop());
	token->field_99 = true;
	Check("token: field_99", token->GetField_99());
	token->field_99 = false;
	token->StepTowardLoop();
	Check("loop: one step closer", token->StepsToClosedLoop == 0 && token->IsAtLoop() && token->HasLoop()
		&& !token->IsBeforeLoop());
	token->StepTowardLoop();
	Check("loop: not below 0", token->StepsToClosedLoop == 0);
	token->StepsToClosedLoop = -1;
	token->StepTowardLoop();
	Check("loop: -1 steps to 0", token->StepsToClosedLoop == 0);
	token->StepsToClosedLoop = -1;
	token->ClosedLoopNodeCount = -1;
	token->field_98 = false;

	// Another techno joins the path from node 1 on, a's order aimed at it.
	Planner b(&house);
	token->ShareNodesFrom(&b.unit, 1);
	TargetClass const whomB(&b.unit);
	EventClass const * const shared = n3->PlanningMembers.Count == 2 ? n3->PlanningMembers.Items[1]->Packet : nullptr;
	Check("share from: b on nodes 1 and 2", b.token->PlanningNodes.Count == 2 && b.token->PlanningNodes.Items[0] == n2
		&& b.token->PlanningNodes.Items[1] == n3 && n1->PlanningMembers.Count == 1 && n2->PlanningMembers.Count == 2
		&& shared != nullptr && shared->MegaMission.Whom.ID == whomB.m_ID && shared->MegaMission.Whom.RTTI == whomB.m_RTTI
		&& shared->MegaMission.Target.ID == CellTarget(7, 7).ID);
	Placed loner;
	loner.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Techno);
	token->ShareNodesFrom(&loner, 0);
	Check("share from: no token, nothing", n1->PlanningMembers.Count == 1 && loner.GetPlanningToken() == nullptr);

	// The planned technos.
	PlanningTokenClass::PlannedTechnos.Clear();
	PlanningTokenClass::PlannedTechnos.AddItem(&b.unit);
	PlanningTokenClass::PlannedTechnos.AddItem(&a.unit);
	PlanningTokenClass::PlannedCount[2] = 2;
	Planning::ForgetPlanned(&a.unit);
	Check("forget planned: counted down, unlisted", PlanningTokenClass::PlannedCount[2] == 1
		&& PlanningTokenClass::PlannedTechnos.Count == 1 && PlanningTokenClass::PlannedTechnos.Items[0] == &b.unit);
	PlanningTokenClass::PlannedCount[2] = 0;
	Planning::ForgetPlanned(&a.unit);
	Check("forget planned: not below 0, not listed", PlanningTokenClass::PlannedCount[2] == 0
		&& PlanningTokenClass::PlannedTechnos.Count == 1);
	PlanningTokenClass::PlannedTechnos.Clear();
	Planning::IncrementPlannedCount(5);
	Planning::IncrementPlannedCount(-1);
	Planning::IncrementPlannedCount(24);
	Check("planned count: raised", PlanningTokenClass::PlannedCount[5] == 1 && Planning::PlannedCountOf(5) == 1
		&& Planning::PlannedCountOf(-1) == 0 && Planning::PlannedCountOf(24) == 0);
	PlanningTokenClass::PlannedCount[5] = 0;

	// The pending nodes rebuilt: n3's branch anew from a's order at n2 (b's
	// order there aims at the same cell, so b shares it), no longer
	// pending.
	PlanningNodeClass::PendingNodes.Clear();
	n3->ClearBranches();
	n3->IsPending = true;
	PlanningNodeClass::PendingNodes.AddItem(n3);
	Planning::RebuildPendingNodes();
	Check("pending: rebuilt and emptied", PlanningNodeClass::PendingNodes.Count == 0
		&& PlanningNodeClass::PendingNodes.Items == nullptr && !n3->IsPending && n3->PlanningBranches.Count == 1
		&& n3->PlanningBranches.Items[0]->MemberCount == 2 && n3->PlanningMembers.Items[0]->Branch == 0
		&& n3->PlanningMembers.Items[1]->Branch == 0);

	// The house's paths committed. Only this unit is listed, so the other
	// fakes alive in the list (owner not set) are not read.
	TechnoClass * listedTechnos[1] = {&a.unit};
	{
	LentArray<TechnoClass *> const lent(TechnoClass::Array, listedTechnos, 1);
	n2->unknown_B4 = 5;
	token->field_8C = 1;
	a.unit.CurrentMission = Mission::None;
	Planning::CommitPlans(3);
	Check("commit: another house, nothing", n2->unknown_B4 == 5 && token->field_8C == 1);
	Planning::CommitPlans(2);
	Check("commit: the choices forgotten", n2->unknown_B4 == -1 && token->field_8C == -1
		&& PlanningTokenClass::TakenPackets.Count == 0);
	// No node to go to (field_8C 0) while guarding: the first order taken.
	token->field_8C = 0;
	a.unit.CurrentMission = Mission::Guard;
	PlanningTokenClass::TakenPackets.Clear();
	Planning::CommitPlans(2);
	Check("commit: guarding, the next order taken", PlanningTokenClass::TakenPackets.Count == 1 && token->field_1C
		&& token->PlanningNodes.Count == 2 && token->PlanningNodes.Items[0] == n2);
	for (int i = 0; i < PlanningTokenClass::TakenPackets.Count; ++i) {
		::operator delete(PlanningTokenClass::TakenPackets.Items[i]);
	}
	PlanningTokenClass::TakenPackets.Clear();
	}
	token->field_1C = false;
	a.unit.CurrentMission = Mission::None;

	// The loop made at a node: b closes its own loop at n3 (on its path).
	Planning::unknown_AC4CC8 = true; // no selections, no attack moves
	Planning::unknown_AC4CD0 = true;
	Planning::LoopAt(&b.unit, n3);
	Check("loop at: closed on its own path", b.token->StepsToClosedLoop == 1 && b.token->ClosedLoopNodeCount == 1
		&& b.token->field_98);
	// A techno without a token joins a's path at n3 (no loop there).
	Placed c;
	c.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Techno);
	c.Owner = &house;
	PlanningTokenClass::Array.Clear();
	PlanningTokenClass::Array.AddItem(a.token);
	Planning::LoopAt(&c, n3);
	PlanningTokenClass * const tc = c.GetPlanningToken();
	Check("loop at: a token made, joined", tc != nullptr && PlanningTokenClass::Array.Count == 2
		&& PlanningTokenClass::Array.Items[1] == tc && tc->PlanningNodes.Count == 1 && tc->PlanningNodes.Items[0] == n3
		&& tc->StepsToClosedLoop == -1 && tc->field_98);
	Planning::unknown_AC4CC8 = false;
	Planning::unknown_AC4CD0 = false;

	// The token leaves the token list.
	PlanningTokenClass::ArrayClearing = true;
	tc->RemoveFromArray();
	Check("remove from array: not while clearing", PlanningTokenClass::Array.Count == 2);
	PlanningTokenClass::ArrayClearing = false;
	tc->RemoveFromArray();
	Check("remove from array: removed", PlanningTokenClass::Array.Count == 1 && PlanningTokenClass::Array.Items[0] == token);
	tc->RemoveFromArray();
	Check("remove from array: not listed, nothing", PlanningTokenClass::Array.Count == 1);
	PlanningTokenClass::Array.AddItem(tc);
	// The destructor (0x635F80): the owner forgets its token, the token leaves
	// the list and its owner leaves its nodes.
	delete tc;
	Check("destructor: owner, list and node left", c.GetPlanningToken() == nullptr
		&& PlanningTokenClass::Array.Count == 1 && !n3->HasMember(&c));
	PlanningTokenClass::Array.Clear();

	// The tear-down: the paths cleared (the nodes left empty delete
	// themselves).
	b.token->ClearPath();
	a.token->ClearPath();
	delete loose;
	PlanningNodeClass::PendingNodes.Clear();
	PlanningTokenClass::PlannedTechnos.Clear();
	for (int & planned : PlanningTokenClass::PlannedCount) {
		planned = 0;
	}
	SessionClass::Instance.GameMode = savedMode;
	HouseClass::CurrentPlayer = savedPlayer;
}

void TestPixels()
{
	int const saved[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 3;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = nullptr;
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	HouseClass first;
	HouseClass second;
	first.ArrayIndex = 0;
	second.ArrayIndex = 1;
	first.Color = ColorStruct{0x80, 0x40, 0x20};
	second.Color = ColorStruct{0, 0xFF, 0};
	HouseClass * items[2] = {&first, &second};
	HouseClass::ArrayItems = items;
	// By hand (delta * ratio / 256 toward zero, 5-6-5): first toward black
	// 0x50: (88, 44, 22) = 0x5962; toward white 100: (177, 138, 119) =
	// 0xB44E. second: (0, 176, 0) = 0x0580 and (99, 255, 99) = 0x67EC.
	Placed a;
	a.Owner = &first;
	Placed b;
	b.Owner = &second;
	Check("house pixels: first", Planning::HouseDarkPixel(&a) == 0x5962 && Planning::HouseLightPixel(&a) == 0xB44E);
	Check("house pixels: second", Planning::HouseDarkPixel(&b) == 0x0580 && Planning::HouseLightPixel(&b) == 0x67EC);
	// A house the current player controls takes the current player's colour.
	SessionClass::Instance.GameMode = 0;
	first.IsHumanPlayer = true;
	HouseClass::CurrentPlayer = &second;
	Check("house pixels: the current player's", Planning::HouseDarkPixel(&a) == 0x0580
		&& Planning::HouseLightPixel(&a) == 0x67EC);
	HouseClass::CurrentPlayer = nullptr;
	first.IsHumanPlayer = false;
	SessionClass::Instance.GameMode = 3;

	// The first member's pixel: black (0) or white (0xFFFF).
	PlanningNodeClass * const node = new PlanningNodeClass(1);
	node->PlanningMembers.AddItem(Member(&a, -1, false));
	PlanningNodeClass::unknown_AC4BF0 = nullptr;
	a.IsSelected = false;
	Check("member pixel: not selected", node->GetMemberPixel() == 0);
	a.IsSelected = true;
	Check("member pixel: selected", node->GetMemberPixel() == 0xFFFF);
	a.IsSelected = false;
	PlanningNodeClass * const marked = new PlanningNodeClass(2);
	marked->PlanningMembers.AddItem(Member(&a, -1, false));
	Planning::SetUnknownNode_AC4BF0(marked);
	Check("member pixel: on the marked node", PlanningNodeClass::unknown_AC4BF0 == marked && node->GetMemberPixel() == 0xFFFF);
	Planning::ClearUnknownNode_AC4BF0();
	Check("member pixel: unmarked", PlanningNodeClass::unknown_AC4BF0 == nullptr && node->GetMemberPixel() == 0);
	Free(marked);
	Free(node);

	HouseClass::ArrayItems = savedItems;
	HouseClass::CurrentPlayer = savedPlayer;
	SessionClass::Instance.GameMode = savedMode;
	Drawing::RedShiftLeft = saved[0];
	Drawing::RedShiftRight = saved[1];
	Drawing::GreenShiftLeft = saved[2];
	Drawing::GreenShiftRight = saved[3];
	Drawing::BlueShiftLeft = saved[4];
	Drawing::BlueShiftRight = saved[5];
}

void TestMessages()
{
	Lines::Clear();
	Planning::Tell("MSG:Told");
	Planning::Tell("MSG:Again");
	Check("tell: every time", Lines::Count() == 2 && Lines::Newest("MISSING:'MSG:Again'"));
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
		EventClass const event = MakePacket(kind.Type);
		Planning::WarnEventKindOnce(&event);
		Planning::WarnEventKindOnce(&event);
		Check("event kind once: told once", Lines::Count() == 1 && Lines::Newest(kind.Text) && Planning::WarningShown);
		Lines::Clear();
	}
	Planning::WarningShown = false;
	EventClass const other = MakePacket(EventType::MegaMission);
	Planning::WarnEventKindOnce(&other);
	Check("event kind once: another, nothing", Lines::Count() == 0 && !Planning::WarningShown);
	char const * const kinds[3] = {"MISSING:'MSG:PlanningModeNoAircraft'", "MISSING:'MSG:PlanningModeNoBuildings'",
		"MISSING:'MSG:PlanningModeNoUnknowns'"};
	for (int kind = 0; kind < 3; ++kind) {
		Planning::WarningShown = false;
		Planning::WarnSelectionKind(kind);
		Planning::WarnSelectionKind(kind);
		Check("selection kind: told once", Lines::Count() == 1 && Lines::Newest(kinds[kind]));
		Lines::Clear();
	}
	Planning::WarningShown = false;
	Planning::WarnSelectionKind(3);
	Check("selection kind: another, nothing", Lines::Count() == 0 && !Planning::WarningShown);
	Lines::Clear();
}

void TestQuestions()
{
	Check("halting events", Planning::IsHaltingEvent(EventType::Deploy) && Planning::IsHaltingEvent(EventType::Idle)
		&& Planning::IsHaltingEvent(EventType::Scatter) && !Planning::IsHaltingEvent(EventType::MegaMission)
		&& !Planning::IsHaltingEvent(EventType::Destruct));
	Check("enter missions", Planning::IsEnterMission(Mission::Enter) && Planning::IsEnterMission(Mission::Capture)
		&& Planning::IsEnterMission(Mission::Eaten) && !Planning::IsEnterMission(Mission::Move)
		&& !Planning::IsEnterMission(Mission::Guard));

	// The refusal an order meets.
	Placed unit;
	PlanningTokenClass token(&unit);
	auto order = [](Mission mission, EventTarget target) {
		EventClass event = MakePacket(EventType::MegaMission);
		event.MegaMission.Mission = static_cast<unsigned char>(mission);
		event.MegaMission.Target = target;
		return event;
	};
	EventTarget const cell = CellTarget(3, 3);
	EventTarget const nothing{};
	EventTarget const object{0x12, 0x0F}; // another kind of target
	EventClass const enter = order(Mission::Enter, object);
	EventClass const attackCell = order(Mission::Attack, cell);
	EventClass const guardNothing = order(Mission::Area_Guard, nothing);
	EventClass const attackObject = order(Mission::Attack, object);
	EventClass const attackNothing = order(Mission::Attack, nothing);
	EventClass const move = order(Mission::Move, cell);
	Check("refusal: enter, cell orders", Planning::RefusalFor(&token, &enter) == 0
		&& Planning::RefusalFor(&token, &attackCell) == 0 && Planning::RefusalFor(&token, &guardNothing) == 0);
	Check("refusal: a short path", Planning::RefusalFor(&token, &attackObject) == -1
		&& Planning::RefusalFor(&token, &attackNothing) == -1 && Planning::RefusalFor(&token, &move) == -1);
	PlanningNodeClass * slots[16] = {};
	token.PlanningNodes.SetCapacity(16, slots);
	token.PlanningNodes.Count = 15;
	Check("refusal: 15 nodes", Planning::RefusalFor(&token, &move) == 2 && Planning::RefusalFor(&token, &enter) == 0);
	token.PlanningNodes.Count = 16;
	Check("refusal: 16 nodes", Planning::RefusalFor(&token, &move) == -1);
	token.PlanningNodes.Count = 0;
	token.OwnerUnit = nullptr;

	int const savedRefusal = Planning::PendingRefusal;
	Planning::SetPendingRefusal(2);
	Check("pending refusal", Planning::PendingRefusal == 2);
	Planning::PendingRefusal = savedRefusal;
	PlanningNodeClass edited(1);
	Planning::SetEditedNode(&edited);
	Check("edited node", PlanningNodeClass::unknown_AC4C38 == &edited && Planning::GetEditedNode() == &edited);
	Planning::SetEditedNode(nullptr);
	Check("edited node: none", Planning::GetEditedNode() == nullptr);

	// The cursor frames of what a techno does (tests/w17u_planhelp_test.cpp:
	// 0x1B1 and 0x1B2).
	unit.CurrentMission = Mission::Area_Guard;
	Check("guard cursor", Planning::GuardCursorFrame(&unit) == 0x1B1);
	unit.CurrentMission = Mission::Guard;
	Check("guard cursor: another mission", Planning::GuardCursorFrame(&unit) == -1);
	unit.MegaMission = Mission::AttackMove;
	Check("attack move cursor", Planning::AttackMoveCursorFrame(&unit) == 0x1B2);
	unit.MegaMission = Mission::None;
	Check("attack move cursor: none", Planning::AttackMoveCursorFrame(&unit) == -1);
	unit.CurrentMission = Mission::None;
}

} // namespace

int main()
{
	static World world;
	static Lines lines;
	TestAccessors();
	TestPlaces(world);
	TestPaths(world);
	TestPixels();
	TestMessages();
	TestQuestions();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
