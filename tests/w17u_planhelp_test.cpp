// The planning mode's small node, event and drawing helpers (wave 17b, upper
// range) on the wave 10a world. Expected values by hand from the
// disassembly: points and rectangles from the cells' centres through the
// converted Planning::ScreenPoint, the clip from the converted
// TacticalClass::ViewBounds, pixels in the 5-6-5 format by hand.
// VERIFIES 0x633B90
// VERIFIES 0x6343C0
// VERIFIES 0x634550
// VERIFIES 0x6345A0
// VERIFIES 0x633FA0
// VERIFIES 0x634970
// VERIFIES 0x636CE0
// VERIFIES 0x63CA80
// VERIFIES 0x63D210
// VERIFIES 0x63B050
// VERIFIES 0x6375B0
// VERIFIES 0x638B70
// VERIFIES 0x638C40
// VERIFIES 0x638C70
// VERIFIES 0x63BE10
// VERIFIES 0x63DB20
// VERIFIES 0x63DAD0
// VERIFIES 0x63D070
// VERIFIES 0x63D0F0
// VERIFIES 0x63D400
// VERIFIES 0x63D480
// VERIFIES 0x63D560
// VERIFIES 0x63D810
// VERIFIES 0x63D910
// VERIFIES 0x63D960
// VERIFIES 0x635350
// VERIFIES 0x635490
// VERIFIES 0x635A40
// VERIFIES 0x635C10
// VERIFIES 0x637D00
// VERIFIES 0x6367B0
// VERIFIES 0x638CE0
// VERIFIES 0x639A50
// VERIFIES 0x635830
// VERIFIES 0x63AB60
// VERIFIES 0x63B2F0
// VERIFIES 0x731CD0
// VERIFIES 0x731CE0
// VERIFIES 0x63D540
// VERIFIES 0x63D630
// VERIFIES 0x63C690
// VERIFIES 0x63CAE0
// VERIFIES 0x63B0A0
// VERIFIES 0x63B150
// VERIFIES 0x63B550
// VERIFIES 0x63BE60
#include "w10a_world.h"

#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "event/eventclass.h"
#include "fakes.h"
#include "game/typeselecting.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "graphics/surface.h"
#include "mission/missioncontrolclass.h"
#include "planning/planningtokenclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "target/targetclass.h"
#include "target/targetindex.h"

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

// A packet as the planning mode keeps it: a MegaMission aiming at cell
// (x, y), or of `type` with no target.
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

// A foot unit at a chosen cell (slot 110 counted).
class Placed final : public FakeFoot
{
public:
	CellStruct * GetMapCoords(CellStruct * result) const override
	{
		++Asked;
		*result = Cell;
		return result;
	}
	CellStruct Cell{};
	mutable int Asked = 0;
};

// The composite surface: each call written down.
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
	bool DrawLine(Point2D const * start, Point2D const * end, unsigned color) override
	{
		char line[96];
		std::snprintf(line, sizeof line, "line %d,%d %d,%d %x", start->X, start->Y, end->X, end->Y, color);
		Calls.push_back(line);
		return true;
	}
	int DrawDashedLine(Point2D const * start, Point2D const * end, int color, bool const * pattern, int offset) override
	{
		char line[96];
		std::snprintf(line, sizeof line, "dash %d,%d %d,%d %x", start->X, start->Y, end->X, end->Y, color);
		Calls.push_back(line);
		Pattern = pattern;
		Offset = offset;
		return 0;
	}
	static std::string Text(char const * kind, RectangleStruct const & clip, RectangleStruct const & rect, unsigned color)
	{
		char line[128];
		std::snprintf(line, sizeof line, "%s %d,%d,%d,%d %d,%d,%d,%d %x", kind, clip.X, clip.Y, clip.Width, clip.Height,
			rect.X, rect.Y, rect.Width, rect.Height, color);
		return line;
	}

	std::vector<std::string> Calls;
	bool const * Pattern = nullptr;
	int Offset = -1;
};

void TestNodes(World & world)
{
	Placed a;
	a.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Techno);
	HouseClass house; // ClearPath lowers its PlannedCount
	house.ArrayIndex = 2;
	a.Owner = &house;
	PlanningTokenClass * const token = new PlanningTokenClass(&a);
	a.SetPlanningToken(token);
	PlanningNodeClass * const n1 = new PlanningNodeClass;
	PlanningNodeClass * const n2 = new PlanningNodeClass;
	EventClass const toFive = MakePacket(EventType::MegaMission, 5, 5);
	EventClass const toSix = MakePacket(EventType::MegaMission, 6, 6);

	// The first node: a member with a copy of the order, the node on the
	// path, field_8C its index, no branch (no node before).
	n1->AddMember(&a, &toFive);
	Check("add member: one member owning a copy", n1->PlanningMembers.Count == 1
		&& n1->PlanningMembers.Items[0]->Owner == &a && n1->PlanningMembers.Items[0]->Packet != &toFive
		&& std::memcmp(n1->PlanningMembers.Items[0]->Packet, &toFive, sizeof(EventClass)) == 0);
	Check("add member: on the path, field_8C 0, no branch", token->PlanningNodes.Count == 1
		&& token->PlanningNodes.Items[0] == n1 && token->field_8C == 0 && n1->PlanningMembers.Items[0]->Branch == -1
		&& !n1->PlanningMembers.Items[0]->Selected);
	// The second: a branch made of the order at the node before.
	n2->AddMember(&a, &toSix);
	Check("add member: second node, field_8C kept", token->PlanningNodes.Count == 2
		&& token->PlanningNodes.Items[1] == n2 && token->field_8C == 0);
	Check("add member: the branch of the order before", n2->PlanningMembers.Items[0]->Branch == 0
		&& n2->PlanningBranches.Count == 1 && n2->PlanningBranches.Items[0]->MemberCount == 1
		&& std::memcmp(n2->PlanningBranches.Items[0]->Packet, &toFive, sizeof(EventClass)) == 0);

	// Where the nodes are.
	CoordStruct coords{};
	CoordStruct const five = Centre(world, 5, 5);
	CoordStruct const six = Centre(world, 6, 6);
	Check("coords: returns its result, the first member's order", n1->GetCoords(&coords) == &coords
		&& Same(coords, five));
	Check("coords of an event", Planning::EventCoordsOf(n2->PlanningMembers.Items[0]->Packet, &coords) == &coords
		&& Same(coords, six));
	Check("is at", n1->IsAt(five.X, five.Y, five.Z) && !n1->IsAt(five.X, five.Y, five.Z + 1)
		&& !n1->IsAt(six.X, six.Y, six.Z) && n2->IsAt(six.X, six.Y, six.Z));
	RectangleStruct rect{};
	Point2D const point = Screen(five);
	Check("screen rect: 8 by 8 around the point", n1->GetScreenRect(&rect) == &rect && rect.X == point.X - 4
		&& rect.Y == point.Y - 4 && rect.Width == 8 && rect.Height == 8);

	// The branches built anew: the old one freed, a new one, no longer
	// pending.
	n2->IsPending = true;
	n2->PlanningMembers.Items[0]->Branch = 5;
	n2->RebuildBranches();
	Check("rebuild: one branch again, the member on it", n2->PlanningBranches.Count == 1
		&& n2->PlanningBranches.Items[0]->MemberCount == 1 && n2->PlanningMembers.Items[0]->Branch == 0
		&& !n2->IsPending);

	// The choices forgotten: the loop's node and the nodes from field_8C.
	auto mark = [&] {
		n1->unknown_B4 = 3;
		n1->unknown_AC = 4;
		n2->unknown_B4 = 5;
		n2->unknown_AC = 6;
		n2->PlanningBranches.Items[0]->unknown_74 = 7;
	};
	mark();
	token->field_98 = true;
	token->StepsToClosedLoop = 0;
	token->field_8C = 1;
	token->ResetBranches();
	Check("reset: the loop's node and the nodes from field_8C", n1->unknown_B4 == -1 && n1->unknown_AC == -1
		&& n2->unknown_B4 == -1 && n2->unknown_AC == -1 && n2->PlanningBranches.Items[0]->unknown_74 == -1
		&& !token->field_98 && token->field_8C == -1);
	mark();
	token->field_8C = 1;
	token->ResetBranches();
	Check("reset: without field_98, only from field_8C", n1->unknown_B4 == 3 && n1->unknown_AC == 4
		&& n2->unknown_B4 == -1 && n2->unknown_AC == -1 && n2->PlanningBranches.Items[0]->unknown_74 == -1);
	mark();
	token->ResetBranches(); // field_8C -1: from the first
	Check("reset: field_8C -1, every node", n1->unknown_B4 == -1 && n2->unknown_B4 == -1 && token->field_8C == -1);

	token->ClearPath(); // the nodes, left empty, delete themselves
	a.SetPlanningToken(nullptr);
	delete token;
	PlanningTokenClass::PlannedTechnos.Clear();
	for (int & planned : PlanningTokenClass::PlannedCount) {
		planned = 0;
	}
}

void TestEvents(World & world)
{
	EventClass aimed = MakePacket(EventType::MegaMission, 5, 5);
	EventClass none = MakePacket(EventType::MegaMission);
	CellClass & fallback = world.At(7, 7);
	CoordStruct coords{};
	Check("coords or: the order's", Planning::EventCoordsOr(&coords, &aimed, &fallback) == &coords
		&& Same(coords, Centre(world, 5, 5)));
	Planning::EventCoordsOr(&coords, &none, &fallback);
	Check("coords or: the fallback's centre", Same(coords, Centre(world, 7, 7)));
	Planning::EventCoordsOr(&coords, &none, nullptr);
	Check("coords or: none", coords.X == -1 && coords.Y == -1 && coords.Z == -1);

	Point2D point{};
	Point2D const atFive = Screen(Centre(world, 5, 5));
	Point2D const atSeven = Screen(Centre(world, 7, 7));
	Check("screen point: the order's", Planning::EventScreenPoint(&point, &aimed, &fallback) == &point
		&& point.X == atFive.X && point.Y == atFive.Y);
	Planning::EventScreenPoint(&point, &none, &fallback);
	Check("screen point: the fallback's", point.X == atSeven.X && point.Y == atSeven.Y);
	Planning::EventScreenPoint(&point, nullptr, &fallback);
	Check("screen point: no event", point.X == -1 && point.Y == -1);
	Planning::EventScreenPoint(&point, &none, nullptr);
	CoordStruct const nowhere{-1, -1, -1};
	Point2D const atNowhere = Screen(nowhere);
	Check("screen point: no target, no fallback", point.X == atNowhere.X && point.Y == atNowhere.Y);

	// The object aimed at: Target, else Follow, else Destination; the
	// type is not asked.
	Check("target object: the target", Planning::EventTargetObject(&aimed) == &world.At(5, 5));
	EventClass followed = none;
	followed.MegaMission.Follow = CellTarget(6, 6);
	followed.MegaMission.Destination = CellTarget(7, 7);
	Check("target object: the follow before the destination", Planning::EventTargetObject(&followed) == &world.At(6, 6));
	EventClass idle = MakePacket(EventType::Idle);
	idle.MegaMission.Destination = CellTarget(7, 7);
	Check("target object: any type, the destination", Planning::EventTargetObject(&idle) == &world.At(7, 7));
	Check("target object: none", Planning::EventTargetObject(&none) == nullptr);

	// Taken packets: a copy listed, a MegaMission's byte +0x1D at 2.
	PlanningTokenClass::TakenPackets.Clear();
	Planning::TakePacket(&aimed);
	Planning::TakePacket(&idle);
	DynamicVectorClass<EventClass *> & taken = PlanningTokenClass::TakenPackets;
	unsigned char const * first = taken.Count == 2 ? reinterpret_cast<unsigned char const *>(taken.Items[0]) : nullptr;
	unsigned char const * second = taken.Count == 2 ? reinterpret_cast<unsigned char const *>(taken.Items[1]) : nullptr;
	Check("take packet: two copies listed", first != nullptr && taken.Items[0] != &aimed);
	if (first != nullptr) {
		unsigned char expected[sizeof(EventClass)];
		std::memcpy(expected, static_cast<void const *>(&aimed), sizeof expected);
		expected[0x1D] = 2;
		Check("take packet: the MegaMission marked 2", std::memcmp(first, expected, sizeof expected) == 0);
		Check("take packet: another type as it was", std::memcmp(second, static_cast<void const *>(&idle),
			sizeof(EventClass)) == 0);
		::operator delete(taken.Items[0]);
		::operator delete(taken.Items[1]);
	}
	taken.Clear();
}

void TestMissions(World & world)
{
	(void)world;
	Placed unit;
	unit.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Techno);
	unit.Cell = CellStruct{3, 4};
	Placed other;
	other.Cell = CellStruct{3, 4};
	TargetClass const cell(CellStruct{3, 4});
	TargetClass const elsewhere(CellStruct{3, 5});
	TargetClass const nothing(static_cast<AbstractClass *>(nullptr));
	TargetIndex.Add_Index(other.Fetch_ID(), &other);
	TargetClass const techno(&other);

	Check("at target cell: the cell", Planning::IsAtTargetCell(&unit, Mission::Area_Guard, cell) && unit.Asked == 2);
	Check("at target cell: another cell", !Planning::IsAtTargetCell(&unit, Mission::Area_Guard, elsewhere));
	Check("at target cell: a techno's cell", Planning::IsAtTargetCell(&unit, Mission::Area_Guard, techno)
		&& other.Asked == 1);
	other.Cell = CellStruct{4, 4};
	Check("at target cell: a techno elsewhere", !Planning::IsAtTargetCell(&unit, Mission::Area_Guard, techno));
	unit.Asked = 0;
	Check("at target cell: no target, not asked", Planning::IsAtTargetCell(&unit, Mission::Area_Guard, nothing)
		&& unit.Asked == 0);
	Check("at target cell: no object", !Planning::IsAtTargetCell(nullptr, Mission::Area_Guard, cell)
		&& Planning::IsAtTargetCell(nullptr, Mission::Area_Guard, nothing));
	Check("at target cell: another mission", !Planning::IsAtTargetCell(&unit, Mission::Attack, cell));

	Check("cell order", Planning::IsCellOrder(Mission::Attack, cell) && Planning::IsCellOrder(Mission::Area_Guard, cell)
		&& Planning::IsCellOrder(Mission::Area_Guard, nothing) && !Planning::IsCellOrder(Mission::Attack, nothing)
		&& !Planning::IsCellOrder(Mission::Move, cell) && !Planning::IsCellOrder(Mission::Area_Guard, techno));

	Check("holds cell order: none", !Planning::HoldsCellOrder(nullptr));
	unit.CurrentMission = Mission::Guard;
	Check("holds cell order: guarding", Planning::HoldsCellOrder(&unit));
	unit.CurrentMission = Mission::Attack;
	unit.Target = &world.At(3, 4);
	Check("holds cell order: attacking a cell", Planning::HoldsCellOrder(&unit));
	unit.Target = &other;
	Check("holds cell order: attacking a techno", !Planning::HoldsCellOrder(&unit));
	unit.Target = nullptr;
	Check("holds cell order: attacking nothing", !Planning::HoldsCellOrder(&unit));
	unit.CurrentMission = Mission::Area_Guard;
	Check("holds cell order: area guard, no target", Planning::HoldsCellOrder(&unit));
	unit.CurrentMission = Mission::Move;
	Check("holds cell order: moving", !Planning::HoldsCellOrder(&unit));

	unit.CurrentMission = Mission::Area_Guard;
	Check("idle area guard", Planning::IsIdleAreaGuard(&unit));
	unit.Target = &other;
	Check("idle area guard: a target", !Planning::IsIdleAreaGuard(&unit));
	unit.Target = nullptr;
	unit.Destination = &world.At(3, 4);
	Check("idle area guard: a destination", !Planning::IsIdleAreaGuard(&unit));
	unit.Destination = nullptr;
	unit.AbstractFlags = 0;
	unit.Target = &other;
	Check("idle area guard: not a techno", Planning::IsIdleAreaGuard(&unit));
	unit.Target = nullptr;
	unit.CurrentMission = Mission::Guard;
	Check("idle area guard: guarding", !Planning::IsIdleAreaGuard(&unit));

	RectangleStruct const rect{10, 20, 5, 5};
	Point2D const in{10, 20};
	Point2D const corner{14, 24};
	Point2D const right{15, 20};
	Point2D const below{10, 25};
	Point2D const left{9, 20};
	Check("rect contains", Planning::RectContains(&rect, &in) && Planning::RectContains(&rect, &corner)
		&& !Planning::RectContains(&rect, &right) && !Planning::RectContains(&rect, &below)
		&& !Planning::RectContains(&rect, &left));
	TargetIndex.Clear();
}

void TestDrawing()
{
	int const saved[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;

	ColorStruct const red{0xFF, 0, 0};
	ColorStruct const mixed{0x80, 0x40, 0x20};
	ColorStruct const black{0, 0, 0};
	ColorStruct const white{0xFF, 0xFF, 0xFF};
	Check("pixel", Planning::ColorPixel(&red) == 0xF800 && Planning::ColorPixel(&mixed) == 0x8204);
	// 0 + 255 * 128 / 256 = 127 each: (15 << 11) | (31 << 5) | 15.
	Check("adjusted pixel: half way", Planning::AdjustedPixel(&black, &white, 0x80) == 0x7BEF);
	Check("adjusted pixel: the low byte of the ratio", Planning::AdjustedPixel(&black, &white, 0x180) == 0x7BEF);
	Check("adjusted pixel: the colour kept", black.R == 0 && Planning::AdjustedPixel(&red, &white, 0) == 0xF800);

	FakeTechno a;
	FakeTechno b;
	PlanningNodeClass::unknown_AC4BF0 = nullptr;
	Check("member pixel: none", Planning::MemberPixel(nullptr) == 0);
	Check("member pixel: not selected", Planning::MemberPixel(&a) == 0);
	a.IsSelected = true;
	Check("member pixel: selected", Planning::MemberPixel(&a) == 0xFFFF);
	PlanningNodeClass node;
	PlanningMemberClass member;
	member.Owner = &b;
	node.PlanningMembers.AddItem(&member);
	PlanningNodeClass::unknown_AC4BF0 = &node;
	Check("member pixel: the node's member", Planning::MemberPixel(&b) == 0xFFFF);
	Check("member pixel: selected but not the node's", Planning::MemberPixel(&a) == 0);
	PlanningNodeClass::unknown_AC4BF0 = nullptr;
	node.PlanningMembers.Clear();

	Recorder recorder;
	Surface * const savedComposite = DSurface::Composite;
	DSurface::Composite = &recorder;
	RectangleStruct view;
	TacticalClass::ViewBounds(&view);
	auto rect = [&](char const * kind, int x, int y, int w, int h, unsigned color) {
		return Recorder::Text(kind, view, RectangleStruct{x, y, w, h}, color);
	};
	Planning::DrawNodeBox(0x1234, 100, 50);
	Planning::FillNodeBox(0x1234, 100, 50);
	Check("boxes", recorder.Calls.size() == 2 && recorder.Calls[0] == rect("rect", 97, 47, 6, 6, 0x1234)
		&& recorder.Calls[1] == rect("fill", 98, 48, 4, 4, 0x1234));
	recorder.Calls.clear();
	Planning::DrawMidpointBox(0x55, 0, 0, 30, 21); // 36.6: no box
	Planning::DrawMidpointBox(0x55, 0, 0, 37, 0);
	Planning::DrawMidpointBox(0x55, -5, 0, -50, 0); // -55 / 2 = -27 toward zero
	Check("midpoint boxes", recorder.Calls.size() == 2 && recorder.Calls[0] == rect("rect", 8, -10, 21, 21, 0x55)
		&& recorder.Calls[1] == rect("rect", -37, -10, 21, 21, 0x55));
	recorder.Calls.clear();

	Planning::DrawOffsetLine(2, 0xAB, 10, 10, 50, 20, false);  // wider: moved down
	Planning::DrawOffsetLine(2, 0xAB, 10, 10, 20, 50, false);  // taller: moved right
	Planning::DrawOffsetLine(-1, 0xAB, 10, 10, 20, 20, false); // square: moved right
	Planning::DrawOffsetLine(0, 0xAB, -50, -50, -10, -20, false); // outside: nothing
	Check("offset lines", recorder.Calls.size() == 3 && recorder.Calls[0] == "line 10,12 50,22 ab"
		&& recorder.Calls[1] == "line 12,10 22,50 ab" && recorder.Calls[2] == "line 9,10 19,20 ab");
	recorder.Calls.clear();
	Planning::DrawOffsetLine(0, 0xCD, 10, 10, 50, 20, true);
	bool const pattern[16] = {true, true, true, true, false, false, false, false,
		true, true, true, true, false, false, false, false};
	Check("dashed line", recorder.Calls.size() == 1 && recorder.Calls[0] == "dash 10,10 50,20 cd"
		&& recorder.Pattern != nullptr && std::memcmp(recorder.Pattern, pattern, sizeof pattern) == 0
		&& recorder.Offset >= 0 && recorder.Offset < 16);
	recorder.Calls.clear();

	Planning::DrawThickLine(3, 1, 10, 10, 50, 20);
	Check("thick line: three", recorder.Calls.size() == 3 && recorder.Calls[0] == "line 10,9 50,19 1"
		&& recorder.Calls[2] == "line 10,11 50,21 1");
	recorder.Calls.clear();
	Planning::DrawThickLine(4, 1, 10, 10, 50, 20);
	Check("thick line: four, -1 to 2", recorder.Calls.size() == 4 && recorder.Calls[0] == "line 10,9 50,19 1"
		&& recorder.Calls[3] == "line 10,12 50,22 1");
	recorder.Calls.clear();
	Planning::DrawThickLine(0, 1, 10, 10, 50, 20);
	Check("thick line: none", recorder.Calls.empty());
	Planning::DrawThickDashedLine(5, 2, 10, 10, 50, 20);
	Check("thick dashed: three", recorder.Calls.size() == 3 && recorder.Calls[0] == "dash 10,9 50,19 2"
		&& recorder.Calls[2] == "dash 10,11 50,21 2");
	recorder.Calls.clear();
	Planning::DrawThickDashedLine(2, 2, 10, 10, 50, 20);
	Check("thick dashed: one at 0", recorder.Calls.size() == 1 && recorder.Calls[0] == "dash 10,10 50,20 2");
	recorder.Calls.clear();
	Planning::DrawThickDashedLine(4, 2, 10, 10, 50, 20);
	Check("thick dashed: 0 and 1", recorder.Calls.size() == 2 && recorder.Calls[0] == "dash 10,10 50,20 2"
		&& recorder.Calls[1] == "dash 10,11 50,21 2");

	DSurface::Composite = savedComposite;
	Drawing::RedShiftLeft = saved[0];
	Drawing::RedShiftRight = saved[1];
	Drawing::GreenShiftLeft = saved[2];
	Drawing::GreenShiftRight = saved[3];
	Drawing::BlueShiftLeft = saved[4];
	Drawing::BlueShiftRight = saved[5];
}

// A techno with a house, a planning token and a chosen cell.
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
		token->PlanningNodes.Clear();
		unit.SetPlanningToken(nullptr);
		delete token;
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

void TestMarkers(World & world)
{
	PlanningNodeClass * const node = new PlanningNodeClass;
	EventClass const toFive = MakePacket(EventType::MegaMission, 5, 5);
	node->PlanningMembers.AddItem(Member(nullptr, -1, false, &toFive));
	Point2D const point = Screen(Centre(world, 5, 5));

	Recorder recorder;
	Surface * const savedComposite = DSurface::Composite;
	DSurface::Composite = &recorder;
	RectangleStruct const savedWindow = DSurface::WindowBounds;
	bool const savedArmageddon = Unsorted::ArmageddonMode;
	Unsorted::ArmageddonMode = true; // the view from the left edge
	DSurface::WindowBounds = RectangleStruct{0, 0, 4000, 4000};
	RectangleStruct view;
	TacticalClass::ViewBounds(&view);
	PlanningNodeClass::Unknown2.Clear();
	node->DrawMarker(0x77);
	node->FillMarker(0x66);
	Check("markers: drawn", recorder.Calls.size() == 2
		&& recorder.Calls[0] == Recorder::Text("rect", view, RectangleStruct{point.X - 4, point.Y - 4, 8, 8}, 0x77)
		&& recorder.Calls[1] == Recorder::Text("fill", view, RectangleStruct{point.X - 3, point.Y - 3, 6, 6}, 0x66));
	bool const inside = point.X + 4 > view.X && point.Y + 4 > view.Y && point.X - 4 < view.X + view.Width
		&& point.Y - 4 < view.Y + view.Height;
	Check("markers: the shown node listed", inside && PlanningNodeClass::Unknown2.Count == 1
		&& PlanningNodeClass::Unknown2.Items[0] == node);
	// A view the square misses: drawn, not listed.
	DSurface::WindowBounds = RectangleStruct{0, 0, 0xA8 + 2, 0x20 + 2};
	TacticalClass::ViewBounds(&view);
	bool const missed = !(point.X + 4 > view.X && point.Y + 4 > view.Y && point.X - 4 < view.X + view.Width
		&& point.Y - 4 < view.Y + view.Height);
	node->DrawMarker(0x77);
	Check("markers: off the view, not listed", missed && recorder.Calls.size() == 3
		&& PlanningNodeClass::Unknown2.Count == 1);
	PlanningNodeClass::Unknown2.Clear();
	DSurface::WindowBounds = savedWindow;
	Unsorted::ArmageddonMode = savedArmageddon;
	DSurface::Composite = savedComposite;

	// The delete event: the object the first member's order aims at.
	HouseClass player;
	player.ArrayIndex = 1;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	EventClass::OutList.Count = EventClass::OutList.Head = EventClass::OutList.Tail = 0;
	node->QueueDelete();
	EventClass const & queued = EventClass::OutList[0];
	EventTarget const five = CellTarget(5, 5);
	Check("delete: queued", EventClass::OutList.Count == 1 && queued.Type == EventType::PlanNodeDelete
		&& queued.HouseIndex == 1 && queued.Frame == static_cast<unsigned>(Unsorted::CurrentFrame)
		&& queued.MegaMission.Whom.ID == five.ID && queued.MegaMission.Whom.RTTI == five.RTTI);
	EventClass const idle = MakePacket(EventType::MegaMission);
	std::memcpy(static_cast<void *>(node->PlanningMembers.Items[0]->Packet), &idle, sizeof(EventClass));
	node->QueueDelete();
	Check("delete: no object, nothing", EventClass::OutList.Count == 1);
	EventClass::OutList.Count = EventClass::OutList.Head = EventClass::OutList.Tail = 0;
	HouseClass::CurrentPlayer = savedPlayer;
	Free(node);
}

void TestHighlights(World & world)
{
	PlanningNodeClass * const node = new PlanningNodeClass;
	PlanningNodeClass * const other = new PlanningNodeClass;
	EventClass const toFive = MakePacket(EventType::MegaMission, 5, 5);
	node->PlanningMembers.AddItem(Member(nullptr, -1, false, &toFive));
	other->PlanningMembers.AddItem(Member(nullptr, -1, false, &toFive));
	Point2D const p = Screen(Centre(world, 5, 5));

	// The cursor: the hovered node's square is 16 x 16 from (p - 8).
	DisplayClass & display = DisplayClass::Instance;
	auto ask = [&](int x, int y, bool & mini) {
		DisplayClass::CursorShown = false;
		display.MouseCursorLastIndex = 9;
		display.MouseCursorIsMini = !mini;
		bool const answer = Planning::UpdateHoverCursor(x, y);
		mini = display.MouseCursorIsMini;
		return answer && display.MouseCursorLastIndex == 0;
	};
	bool const savedActive = PlanningNodeClass::PlanningModeActive;
	PlanningNodeClass::unknown_AC4CCC = node;
	PlanningNodeClass::unknown_AC4C38 = nullptr;
	PlanningNodeClass::PlanningModeActive = false;
	display.MouseCursorLastIndex = 9;
	Check("cursor: the mode off, nothing", !Planning::UpdateHoverCursor(p.X, p.Y) && display.MouseCursorLastIndex == 9);
	PlanningNodeClass::PlanningModeActive = true;
	Planning::RightButtonIsDown = true;
	Check("cursor: the right button down, nothing", !Planning::UpdateHoverCursor(p.X, p.Y)
		&& display.MouseCursorLastIndex == 9);
	Planning::RightButtonIsDown = false;
	bool mini = false;
	Check("cursor: a hit, nothing edited: the minimap form", ask(p.X - 8, p.Y - 8, mini) && mini);
	mini = false;
	Check("cursor: the far corner", ask(p.X + 7, p.Y + 7, mini) && mini);
	DisplayClass::CursorShown = false;
	display.MouseCursorLastIndex = 9;
	Check("cursor: a miss, nothing edited: false", !Planning::UpdateHoverCursor(p.X + 8, p.Y)
		&& !Planning::UpdateHoverCursor(p.X, p.Y - 9) && display.MouseCursorLastIndex == 9);
	PlanningNodeClass::unknown_AC4C38 = node;
	mini = false;
	Check("cursor: a hit on the node edited", ask(p.X, p.Y, mini) && mini);
	PlanningNodeClass::unknown_AC4C38 = other;
	mini = true;
	Check("cursor: a hit on another node", ask(p.X, p.Y, mini) && !mini);
	mini = true;
	Check("cursor: a miss, another node edited", ask(p.X + 20, p.Y, mini) && !mini);
	PlanningNodeClass::unknown_AC4CCC = nullptr;
	mini = true;
	Check("cursor: nothing hovered", ask(p.X, p.Y, mini) && !mini);
	PlanningNodeClass::unknown_AC4C38 = nullptr;
	PlanningNodeClass::PlanningModeActive = savedActive;
	DisplayClass::CursorShown = true;

	// The outlines: white (5-6-5 0xFFFF), three each, 1 smaller each time.
	int const saved[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	Recorder recorder;
	Surface * const savedComposite = DSurface::Composite;
	DSurface::Composite = &recorder;
	RectangleStruct const savedWindow = DSurface::WindowBounds;
	bool const savedArmageddon = Unsorted::ArmageddonMode;
	Unsorted::ArmageddonMode = true;
	DSurface::WindowBounds = RectangleStruct{0, 0, 4000, 4000};
	RectangleStruct view;
	TacticalClass::ViewBounds(&view);
	Planning::DrawHighlights();
	Check("highlights: none", recorder.Calls.empty());
	PlanningNodeClass::unknown_AC4CCC = node;
	PlanningNodeClass::unknown_AC4BF0 = other;
	Planning::DrawHighlights();
	auto rect = [&](int grow) {
		return Recorder::Text("rect", view, RectangleStruct{p.X - grow, p.Y - grow, grow * 2, grow * 2}, 0xFFFF);
	};
	Check("highlights: the hovered node, then the other", recorder.Calls.size() == 6 && recorder.Calls[0] == rect(8)
		&& recorder.Calls[1] == rect(7) && recorder.Calls[2] == rect(6) && recorder.Calls[3] == rect(12)
		&& recorder.Calls[4] == rect(11) && recorder.Calls[5] == rect(10));
	PlanningNodeClass::unknown_AC4CCC = nullptr;
	PlanningNodeClass::unknown_AC4BF0 = nullptr;
	DSurface::WindowBounds = savedWindow;
	Unsorted::ArmageddonMode = savedArmageddon;
	DSurface::Composite = savedComposite;
	Drawing::RedShiftLeft = saved[0];
	Drawing::RedShiftRight = saved[1];
	Drawing::GreenShiftLeft = saved[2];
	Drawing::GreenShiftRight = saved[3];
	Drawing::BlueShiftLeft = saved[4];
	Drawing::BlueShiftRight = saved[5];
	Free(node);
	Free(other);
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

	Planner a(&first);
	Planner b(&second);
	PlanningNodeClass node;
	node.PlanningMembers.AddItem(Member(&a.unit, 0, true));
	node.PlanningMembers.AddItem(Member(&b.unit, 0, true));
	node.PlanningBranches.AddItem(new PlanningBranchClass);
	node.PlanningBranches.AddItem(new PlanningBranchClass);
	a.token->PlanningNodes.AddItem(&node);
	b.token->PlanningNodes.AddItem(&node);
	PlanningBranchClass & branch = *node.PlanningBranches.Items[0];

	a.token->field_8C = -1;
	Check("branch pixel: a path with field_8C -1, toward black, kept", node.GetBranchPixel(0) == 0x5962
		&& branch.unknown_74 == 0x5962);
	branch.unknown_74 = 0x1234;
	Check("branch pixel: the kept one", node.GetBranchPixel(0) == 0x1234);
	branch.unknown_74 = -1;
	a.token->field_8C = 0;
	b.token->field_8C = 1;
	Check("branch pixel: the second member before its field_8C", node.GetBranchPixel(0) == 0x0580);
	branch.unknown_74 = -1;
	b.token->field_8C = 0;
	Check("branch pixel: none before, the last toward white", node.GetBranchPixel(0) == 0x67EC
		&& branch.unknown_74 == 0x67EC);
	Check("branch pixel: no member on it, not kept", node.GetBranchPixel(1) == 0xFFFFFFFFu
		&& node.PlanningBranches.Items[1]->unknown_74 == -1);
	// A house the current player controls takes the current player's
	// colour (a campaign: a human house).
	SessionClass::Instance.GameMode = 0;
	first.IsHumanPlayer = true;
	HouseClass::CurrentPlayer = &second;
	branch.unknown_74 = -1;
	a.token->field_8C = -1;
	Check("branch pixel: the current player's colour", node.GetBranchPixel(0) == 0x0580);
	HouseClass::CurrentPlayer = nullptr;
	first.IsHumanPlayer = false;
	SessionClass::Instance.GameMode = 3;

	// The loop's pixel: the selected members.
	a.token->field_98 = false;
	Check("loop pixel: the first selected, field_98 clear", node.GetLoopPixel() == 0x5962 && node.unknown_AC == 0x5962);
	Check("loop pixel: kept", node.GetLoopPixel() == 0x5962);
	node.unknown_AC = -1;
	a.token->field_98 = true;
	b.token->field_98 = true;
	Check("loop pixel: every path set, the last toward white", node.GetLoopPixel() == 0x67EC);
	node.unknown_AC = -1;
	node.PlanningMembers.Items[1]->Selected = false;
	Check("loop pixel: the one selected", node.GetLoopPixel() == 0xB44E);
	node.unknown_AC = -1;
	node.PlanningMembers.Items[0]->Selected = false;
	Check("loop pixel: none selected", node.GetLoopPixel() == 0xFFFFFFFFu && node.unknown_AC == -1);

	// The node's own pixel: the first member's (a's) colour.
	node.PlanningBranches.Items[0]->unknown_74 = 0x5962;
	node.PlanningBranches.Items[1]->unknown_74 = 1;
	node.unknown_B4 = -1;
	Check("node pixel: a branch with it, toward black, kept", node.GetNodePixel() == 0x5962 && node.unknown_B4 == 0x5962);
	node.unknown_B4 = 0x4321;
	Check("node pixel: the kept one", node.GetNodePixel() == 0x4321);
	node.PlanningBranches.Items[0]->unknown_74 = 2;
	node.unknown_B4 = -1;
	a.token->field_8C = -1;
	Check("node pixel: branches, none with it, toward white", node.GetNodePixel() == 0xB44E && node.unknown_B4 == 0xB44E);
	node.ClearBranches();
	node.unknown_B4 = -1;
	Check("node pixel: no branch, field_8C -1", node.GetNodePixel() == 0x5962);
	node.unknown_B4 = -1;
	a.token->field_8C = 1;
	Check("node pixel: no branch, before field_8C", node.GetNodePixel() == 0x5962);
	node.unknown_B4 = -1;
	a.token->field_8C = 0;
	Check("node pixel: no branch, at field_8C, toward white", node.GetNodePixel() == 0xB44E && node.unknown_B4 == 0xB44E);

	for (int i = 0; i < node.PlanningMembers.Count; ++i) {
		delete node.PlanningMembers.Items[i];
	}
	node.PlanningMembers.Clear();
	node.ClearBranches();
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

void TestSharing()
{
	HouseClass house;
	house.ArrayIndex = 2;
	Planner c(&house);
	Planner d(&house);
	PlanningNodeClass * const n1 = new PlanningNodeClass;
	PlanningNodeClass * const n2 = new PlanningNodeClass;
	EventClass toFive = MakePacket(EventType::MegaMission, 5, 5);
	EventClass toSix = MakePacket(EventType::MegaMission, 6, 6);
	n1->AddMember(&c.unit, &toFive);
	n2->AddMember(&c.unit, &toSix);

	// d joins both nodes with c's orders aimed at it.
	d.token->field_8C = -1;
	c.token->ShareNodes(&d.unit, 0, 2);
	TargetClass const whom(&d.unit);
	auto aimedAtD = [&](PlanningNodeClass const * node, EventClass const & order) {
		if (node->PlanningMembers.Count != 2 || node->PlanningMembers.Items[1]->Owner != &d.unit) {
			return false;
		}
		EventClass expected = order;
		expected.MegaMission.Whom = EventTarget{whom.m_ID, whom.m_RTTI};
		return std::memcmp(node->PlanningMembers.Items[1]->Packet, &expected, sizeof(EventClass)) == 0;
	};
	Check("share nodes: d at both, its orders aimed at it", aimedAtD(n1, toFive) && aimedAtD(n2, toSix));
	Check("share nodes: on d's path, field_8C 0", d.token->PlanningNodes.Count == 2
		&& d.token->PlanningNodes.Items[0] == n1 && d.token->PlanningNodes.Items[1] == n2 && d.token->field_8C == 0);
	Check("share nodes: d on c's branch at the second node", n2->PlanningMembers.Items[1]->Branch == 0
		&& n2->PlanningBranches.Count == 1 && n2->PlanningBranches.Items[0]->MemberCount == 2);
	// A techno without a path of its own: nothing.
	Placed loner;
	c.token->ShareNodes(&loner, 0, 2);
	Check("share nodes: no token, nothing", n1->PlanningMembers.Count == 2);

	// The path's end and an order.
	EventClass deploy = MakePacket(EventType::Deploy);
	Check("path end: a deploy", Planning::PathEndOrder(&c.unit, &deploy) == 0);
	EventClass guardHere = MakePacket(EventType::MegaMission);
	guardHere.MegaMission.Mission = static_cast<unsigned char>(Mission::Area_Guard);
	guardHere.MegaMission.Target = CellTarget(3, 4);
	c.unit.Cell = CellStruct{3, 4};
	Check("path end: at its target cell", Planning::PathEndOrder(&c.unit, &guardHere) == 0);
	EventClass move = MakePacket(EventType::MegaMission, 7, 7);
	move.MegaMission.Mission = static_cast<unsigned char>(Mission::Move);
	Check("path end: no path", Planning::PathEndOrder(&loner, &move) == -1);
	EventClass * const last = n2->PlanningMembers.Items[0]->Packet; // c's order at the last node
	last->MegaMission.Mission = static_cast<unsigned char>(Mission::Capture);
	Check("path end: entering", Planning::PathEndOrder(&c.unit, &move) == 1);
	last->MegaMission.Mission = static_cast<unsigned char>(Mission::Attack);
	Check("path end: attacking a cell", Planning::PathEndOrder(&c.unit, &move) == 2);
	last->MegaMission.Target = EventTarget{0, 0};
	Check("path end: attacking nothing", Planning::PathEndOrder(&c.unit, &move) == -1);
	last->MegaMission.Mission = static_cast<unsigned char>(Mission::Area_Guard);
	Check("path end: area guard, no target", Planning::PathEndOrder(&c.unit, &move) == 2);
	last->MegaMission.Mission = static_cast<unsigned char>(Mission::Move);
	Check("path end: moving", Planning::PathEndOrder(&c.unit, &move) == -1);

	// The members of n2 join a new node with one order aimed at each.
	PlanningNodeClass * const n3 = new PlanningNodeClass;
	Planning::JoinMembers(n3, n2, toFive);
	TargetClass const whomC(&c.unit);
	EventClass forC = toFive;
	forC.MegaMission.Whom = EventTarget{whomC.m_ID, whomC.m_RTTI};
	EventClass forD = toFive;
	forD.MegaMission.Whom = EventTarget{whom.m_ID, whom.m_RTTI};
	Check("join members: one each", n3->PlanningMembers.Count == 2 && n3->PlanningMembers.Items[0]->Owner == &c.unit
		&& n3->PlanningMembers.Items[1]->Owner == &d.unit
		&& std::memcmp(n3->PlanningMembers.Items[0]->Packet, &forC, sizeof(EventClass)) == 0
		&& std::memcmp(n3->PlanningMembers.Items[1]->Packet, &forD, sizeof(EventClass)) == 0);
	Check("join members: on both paths", c.token->PlanningNodes.Count == 3 && d.token->PlanningNodes.Count == 3
		&& c.token->PlanningNodes.Items[2] == n3 && d.token->PlanningNodes.Items[2] == n3);

	// LIBRARY Delta4 (Phobos 0.4): c's order to capture is c's alone; d
	// joins with a move to the same target, and its own capture order,
	// when it comes, replaces that. (Each object has an ID of its own in
	// the game; the fakes are given two.)
	int const savedC = c.unit.UniqueID;
	int const savedD = d.unit.UniqueID;
	c.unit.UniqueID = 101;
	d.unit.UniqueID = 102;
	TargetClass const idC(&c.unit);
	TargetClass const idD(&d.unit);
	EventClass capture = toFive;
	capture.MegaMission.Mission = static_cast<unsigned char>(Mission::Capture);
	capture.MegaMission.Whom = EventTarget{idC.m_ID, idC.m_RTTI};
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	PlanningNodeClass * const n4 = new PlanningNodeClass;
	Planning::JoinMembers(n4, n3, capture);
	Check("join, delta3: both told to capture", n4->PlanningMembers.Count == 2
		&& n4->PlanningMembers.Items[1]->Packet->MegaMission.Mission == static_cast<unsigned char>(Mission::Capture));
	Library::Select(Library::Id::Delta4);
	PlanningNodeClass * const n5 = new PlanningNodeClass;
	Planning::JoinMembers(n5, n3, capture);
	EventClass const * const ownC = n5->PlanningMembers.Items[0]->Packet;
	EventClass const * const joinedD = n5->PlanningMembers.Items[1]->Packet;
	Check("join, delta4: c captures", n5->PlanningMembers.Count == 2 && n5->PlanningMembers.Items[0]->Owner == &c.unit
		&& std::memcmp(ownC, &capture, sizeof(EventClass)) == 0);
	Check("join, delta4: d moves to the target", n5->PlanningMembers.Items[1]->Owner == &d.unit
		&& joinedD->MegaMission.Mission == static_cast<unsigned char>(Mission::Move)
		&& joinedD->MegaMission.Whom.ID == idD.m_ID && joinedD->MegaMission.Whom.RTTI == idD.m_RTTI
		&& joinedD->MegaMission.Target.RTTI == 0 && joinedD->MegaMission.Follow.RTTI == 0
		&& joinedD->MegaMission.Destination.ID == capture.MegaMission.Target.ID
		&& joinedD->MegaMission.Destination.RTTI == capture.MegaMission.Target.RTTI);
	CoordStruct atCapture;
	CoordStruct atMove;
	Planning::EventCoords(&atCapture, &capture);
	Planning::EventCoords(&atMove, joinedD);
	Check("join, delta4: the move is to the node's place", atMove.X == atCapture.X && atMove.Y == atCapture.Y
		&& atMove.Z == atCapture.Z);
	EventClass captureD = capture;
	captureD.MegaMission.Whom = EventTarget{whom.m_ID, whom.m_RTTI};
	Library::Delta4::Own_Entering_Order(n5, &d.unit, &move);
	Check("own order, delta4: a move is not taken", joinedD->MegaMission.Mission == static_cast<unsigned char>(Mission::Move));
	Library::Delta4::Own_Entering_Order(n5, &d.unit, &captureD);
	Check("own order, delta4: its own capture taken", std::memcmp(joinedD, &captureD, sizeof(EventClass)) == 0);
	Library::Select(Library::Id::Delta3);
	EventClass const before = *ownC;
	EventClass enterC = capture;
	enterC.MegaMission.Mission = static_cast<unsigned char>(Mission::Enter);
	Library::Delta4::Own_Entering_Order(n5, &c.unit, &enterC);
	Check("own order, delta3: gamemd keeps the first", std::memcmp(ownC, &before, sizeof(EventClass)) == 0);
	Library::Clear();
	c.unit.UniqueID = savedC;
	d.unit.UniqueID = savedD;

	c.token->PlanningNodes.Clear();
	d.token->PlanningNodes.Clear();
	Free(n1);
	Free(n2);
	Free(n3);
	Free(n4);
	Free(n5);
}

// The paths on the screen. Rectangles by hand from the disassembly
// (SquareAround and the in-line Inflate by -1, the 21 x 21 middle box, the
// order cursor's 19 x 19 outline and 17 x 17 fill); the lines come from the
// verified DrawOffsetLine (0x63D810) on a second recorder. The colours are
// TestPixels' by-hand values: the first house 0x5962 toward black and
// 0xB44E toward white, the second 0x0580 toward black.
void TestPaths(World & world)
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
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	HouseClass first;
	HouseClass second;
	first.ArrayIndex = 0;
	second.ArrayIndex = 1;
	first.Color = ColorStruct{0x80, 0x40, 0x20};
	second.Color = ColorStruct{0, 0xFF, 0};
	HouseClass * items[2] = {&first, &second};
	HouseClass::ArrayItems = items;
	HouseClass::CurrentPlayer = &first; // the second is no ally
	PlanningNodeClass::unknown_AC4BF0 = nullptr;
	Recorder recorder;
	Surface * const savedComposite = DSurface::Composite;
	DSurface::Composite = &recorder;
	RectangleStruct const savedWindow = DSurface::WindowBounds;
	RectangleStruct const savedViewBounds = DSurface::ViewBounds;
	bool const savedArmageddon = Unsorted::ArmageddonMode;
	SHPStruct * const savedShape = DisplayClass::MouseShape;
	Unsorted::ArmageddonMode = true;
	DSurface::WindowBounds = RectangleStruct{0, 0, 4000, 4000};
	DSurface::ViewBounds = RectangleStruct{0, 0, 4000, 4000};
	DisplayClass::MouseShape = nullptr;
	RectangleStruct view;
	TacticalClass::ViewBounds(&view);
	unsigned const white = 0xFFFF;
	unsigned const dark = 0x5962;
	unsigned const light = 0xB44E;

	auto record = [&](auto && draw) {
		Recorder want;
		DSurface::Composite = &want;
		draw();
		DSurface::Composite = &recorder;
		return want.Calls;
	};
	auto drawn = [&](auto && draw) {
		recorder.Calls.clear();
		draw();
		return recorder.Calls;
	};
	auto outline = [&](int x, int y, int size, unsigned color) {
		RectangleStruct const box{x, y, size, size};
		DSurface::Composite->DrawRectEx(&view, &box, color);
	};
	auto fill = [&](int x, int y, int size, unsigned color) {
		RectangleStruct const box{x, y, size, size};
		DSurface::Composite->FillRectEx(view, box, color);
	};
	auto longEnough = [](Point2D const & a, Point2D const & b) {
		int const dx = a.X - b.X;
		int const dy = a.Y - b.Y;
		return dx * dx + dy * dy >= 37 * 37;
	};
	auto middle = [&](Point2D const & from, Point2D const & to, unsigned color) {
		if (longEnough(from, to)) {
			outline((from.X + to.X) / 2 - 10, (from.Y + to.Y) / 2 - 10, 21, color);
		}
	};
	auto cursor = [&](unsigned edge, unsigned inside, Point2D const & from, Point2D const & to) {
		if (longEnough(from, to)) {
			outline((from.X + to.X) / 2 - 9, (from.Y + to.Y) / 2 - 9, 19, edge);
			fill((from.X + to.X) / 2 - 8, (from.Y + to.Y) / 2 - 8, 17, inside);
		}
	};
	auto lines = [&](int low, int high, unsigned color, Point2D const & from, Point2D const & to, bool dashed) {
		for (int offset = low; offset <= high; ++offset) {
			Planning::DrawOffsetLine(offset, color, from.X, from.Y, to.X, to.Y, dashed);
		}
	};
	auto inView = [](Point2D const & p) { return p.X >= 4 && p.Y >= 4 && p.X < 3800 && p.Y < 3900; };

	// The cursor frames: the cursor table at 0x82D028 (read from the
	// executable) has frame 0x1B1 for cursor 0x4C and 0x1B2 for 0x4D, both
	// without a minimap form.
	Check("cursor frames", Game::GuardAreaFrame() == 0x1B1 && Game::AttackMoveFrame() == 0x1B2);
	EventClass order = MakePacket(EventType::MegaMission, 5, 5);
	order.MegaMission.Mission = static_cast<unsigned char>(Mission::Area_Guard);
	int const guardFrame = Planning::OrderCursorFrame(&order);
	order.MegaMission.Mission = static_cast<unsigned char>(Mission::AttackMove);
	int const moveFrame = Planning::OrderCursorFrame(&order);
	order.MegaMission.Mission = static_cast<unsigned char>(Mission::Move);
	int const plainFrame = Planning::OrderCursorFrame(&order);
	order.MegaMission.Mission = 0x8B; // read signed: -117, no cursor
	Check("order cursor frame", guardFrame == 0x1B1 && moveFrame == 0x1B2 && plainFrame == -1
		&& Planning::OrderCursorFrame(&order) == -1);

	// The order cursor: nothing below 37; the outline and the fill at the
	// middle (halves toward zero); a missing mouse shape draws nothing more,
	// and a shape on this empty surface is clipped away.
	auto rectText = [&](char const * kind, int x, int y, int size, unsigned color) {
		return Recorder::Text(kind, view, RectangleStruct{x, y, size, size}, color);
	};
	Check("order cursor: 36.6 long, nothing", drawn([] { Planning::DrawOrderCursor(1, 2, 0, 0, 30, 21, 5); }).empty());
	std::vector<std::string> const cursorAt = drawn([] { Planning::DrawOrderCursor(1, 2, 0, 0, 37, 0, 5); });
	Check("order cursor: 37 long", cursorAt.size() == 2 && cursorAt[0] == rectText("rect", 9, -9, 19, 1)
		&& cursorAt[1] == rectText("fill", 10, -8, 17, 2));
	SHPStruct shape{};
	shape.Width = 20;
	shape.Height = 10;
	DisplayClass::MouseShape = &shape;
	std::vector<std::string> const cursorLeft = drawn([] { Planning::DrawOrderCursor(1, 2, -5, 0, -50, 0, 5); });
	Check("order cursor: toward zero, with a shape", cursorLeft.size() == 2
		&& cursorLeft[0] == rectText("rect", -36, -9, 19, 1) && cursorLeft[1] == rectText("fill", -35, -8, 17, 2));
	DisplayClass::MouseShape = nullptr;

	// A node at (7, 5): a's AttackMove order (cursor 0x1B2); branch 0 has a
	// place (11, 9), branch 1 none and b (second house) on it, so its place
	// is b's centre; a is selected (its pixel white).
	Planner a(&first);
	Planner b(&second);
	Planner t(&first);
	a.unit.Location = Centre(world, 5, 3);
	b.unit.Location = Centre(world, 9, 2);
	a.unit.InLimbo = false;
	b.unit.InLimbo = false;
	t.unit.InLimbo = false;
	a.unit.IsSelected = true;
	EventClass toFive = MakePacket(EventType::MegaMission, 7, 5);
	toFive.MegaMission.Mission = static_cast<unsigned char>(Mission::AttackMove);
	EventClass const toNine = MakePacket(EventType::MegaMission, 11, 9);
	EventClass const nowhere = MakePacket(EventType::MegaMission);
	PlanningNodeClass * const node = new PlanningNodeClass;
	node->PlanningMembers.AddItem(Member(&a.unit, 0, true, &toFive));
	node->PlanningMembers.AddItem(Member(&b.unit, 1, false, &toFive));
	node->PlanningBranches.AddItem(new PlanningBranchClass);
	node->PlanningBranches.AddItem(new PlanningBranchClass);
	std::memcpy(node->PlanningBranches.Items[0]->Packet, &toNine, sizeof(EventClass));
	std::memcpy(node->PlanningBranches.Items[1]->Packet, &nowhere, sizeof(EventClass));
	a.token->PlanningNodes.AddItem(node);
	b.token->PlanningNodes.AddItem(node);
	a.token->field_8C = -1;
	b.token->field_8C = -1;
	Point2D const p = Screen(Centre(world, 7, 5));
	Point2D const s0 = Screen(Centre(world, 11, 9));
	Point2D const s1 = Screen(b.unit.Location);
	Point2D const loop = Screen(a.unit.Location);
	Check("paths: the points in view", inView(p) && inView(s0) && inView(s1) && inView(loop));

	PlanningNodeClass::Unknown2.Clear();
	std::vector<std::string> const under = drawn([&] { node->DrawUnderlay(); });
	std::vector<std::string> const underWant = record([&] {
		lines(-1, 2, white, s0, p, false);
		middle(s0, p, white);
		lines(-1, 2, white, s1, p, false);
		middle(s1, p, white);
		outline(p.X - 4, p.Y - 4, 8, white); // DrawMarker
	});
	Check("node underlay: two branches, the marker", under == underWant && underWant.size() == 11
		&& PlanningNodeClass::Unknown2.Count == 1);
	// The loop: unknown_38 has no place, so the first selected owner's (a's)
	// centre; 4 solid lines and DrawMidpointBox.
	std::memcpy(node->unknown_38, &nowhere, sizeof(EventClass));
	node->SelectedCount = 1;
	node->unknown_B0 = -1;
	std::vector<std::string> const underLoop = drawn([&] { node->DrawUnderlay(); });
	std::vector<std::string> const underLoopWant = record([&] {
		lines(-1, 2, white, s0, p, false);
		middle(s0, p, white);
		lines(-1, 2, white, s1, p, false);
		middle(s1, p, white);
		lines(-1, 2, white, loop, p, false);
		middle(loop, p, white);
		outline(p.X - 4, p.Y - 4, 8, white);
	});
	Check("node underlay: the loop", underLoop == underLoopWant);
	node->unknown_B0 = 0;
	Check("node underlay: unknown_B0 set, no loop", drawn([&] { node->DrawUnderlay(); }) == under);

	// The overlay: dashed pairs in the branch pixels (a's and b's houses
	// toward black), the cursors with a's white inside, the loop in a's
	// loop pixel, the marker filled in the node pixel.
	node->unknown_B0 = -1;
	std::vector<std::string> const over = drawn([&] { node->DrawOverlay(); });
	std::vector<std::string> const overWant = record([&] {
		lines(0, 1, dark, s0, p, true);
		cursor(dark, white, s0, p);
		lines(0, 1, 0x0580, s1, p, true);
		cursor(0x0580, white, s1, p);
		lines(0, 1, dark, loop, p, true);
		cursor(dark, white, loop, p);
		fill(p.X - 3, p.Y - 3, 6, dark); // FillMarker
	});
	Check("node overlay", over == overWant && node->PlanningBranches.Items[1]->unknown_74 == 0x0580
		&& node->unknown_AC == static_cast<int>(dark) && node->unknown_B4 == static_cast<int>(dark));
	// An order without a cursor: no boxes, no cursors.
	node->PlanningMembers.Items[0]->Packet->MegaMission.Mission = static_cast<unsigned char>(Mission::Move);
	std::vector<std::string> const plain = drawn([&] { node->DrawOverlay(); });
	std::vector<std::string> const plainWant = record([&] {
		lines(0, 1, dark, s0, p, true);
		lines(0, 1, 0x0580, s1, p, true);
		lines(0, 1, dark, loop, p, true);
		fill(p.X - 3, p.Y - 3, 6, dark);
	});
	Check("node overlay: no cursor", plain == plainWant);
	node->PlanningMembers.Items[0]->Packet->MegaMission.Mission = static_cast<unsigned char>(Mission::AttackMove);

	// A techno waiting (its path's owner on Wait): the leg to its last
	// order's place (12, 3), Area_Guard, so a box (underlay) or a cursor
	// (overlay); squares at both ends.
	t.unit.Location = Centre(world, 8, 4);
	t.unit.IsSelected = true;
	t.unit.CurrentMission = Mission::Wait;
	EventClass guard = MakePacket(EventType::MegaMission, 12, 3);
	guard.MegaMission.Mission = static_cast<unsigned char>(Mission::Area_Guard);
	std::memcpy(t.token->LastPacket, &guard, sizeof(EventClass));
	Point2D const here = Screen(t.unit.Location);
	Point2D const wait = Screen(Centre(world, 12, 3));
	Check("techno: the points in view", inView(here) && inView(wait));
	std::vector<std::string> const waitUnder = drawn([&] { Planning::DrawTechnoUnderlay(&t.unit); });
	std::vector<std::string> const waitUnderWant = record([&] {
		outline(here.X - 3, here.Y - 3, 6, white);
		lines(-1, 1, white, here, wait, false);
		middle(here, wait, white);
		outline(wait.X - 3, wait.Y - 3, 6, white);
	});
	Check("techno underlay: waiting", waitUnder == waitUnderWant && waitUnderWant.size() == 6);
	std::vector<std::string> const waitOver = drawn([&] { Planning::DrawTechnoOverlay(&t.unit); });
	std::vector<std::string> const waitOverWant = record([&] {
		fill(here.X - 2, here.Y - 2, 4, dark);
		lines(0, 0, dark, here, wait, true);
		cursor(dark, white, here, wait);
		fill(wait.X - 2, wait.Y - 2, 4, dark);
	});
	Check("techno overlay: waiting", waitOver == waitOverWant && waitOverWant.size() == 5);
	// The queued mission counts too; a last order without a place: the
	// techno's centre.
	t.unit.CurrentMission = Mission::Move;
	t.unit.QueuedMission = Mission::Wait;
	std::memcpy(t.token->LastPacket, &nowhere, sizeof(EventClass));
	std::vector<std::string> const waitHere = record([&] {
		outline(here.X - 3, here.Y - 3, 6, white);
		lines(-1, 1, white, here, here, false);
		outline(here.X - 3, here.Y - 3, 6, white);
	});
	Check("techno underlay: queued wait, no place", drawn([&] { Planning::DrawTechnoUnderlay(&t.unit); }) == waitHere);
	t.unit.QueuedMission = Mission::None;

	// Attacking a cell with an attack-move target: the leg to the target,
	// squares, the leg on to the attack-move place with its AttackMove
	// cursor (the mega mission), and the square there. No cursor on the
	// first leg (a mega mission with a target: the current mission, Attack).
	t.unit.CurrentMission = Mission::Attack;
	t.unit.Target = &world.At(13, 11);
	t.unit.MegaMission = Mission::AttackMove;
	t.unit.AttackMoveTargetHeld = true;
	t.unit.MegaDestination = &world.At(13, 6);
	CoordStruct coords;
	Point2D const aim = Screen(*t.unit.GetAttackCoordinates(&coords));
	Point2D const move = Screen(*t.unit.GetAttackMoveCoords(&coords));
	Check("techno: the attack points in view", inView(aim) && inView(move) && !(aim == here) && !(aim == move));
	std::vector<std::string> const attackUnder = drawn([&] { Planning::DrawTechnoUnderlay(&t.unit); });
	std::vector<std::string> const attackUnderWant = record([&] {
		outline(here.X - 3, here.Y - 3, 6, white);
		lines(-1, 1, white, here, aim, false);
		outline(aim.X - 3, aim.Y - 3, 6, white);
		lines(-1, 1, white, aim, move, false);
		middle(aim, move, white);
		outline(move.X - 3, move.Y - 3, 6, white);
	});
	Check("techno underlay: attack, attack-move", attackUnder == attackUnderWant);
	std::vector<std::string> const attackOver = drawn([&] { Planning::DrawTechnoOverlay(&t.unit); });
	std::vector<std::string> const attackOverWant = record([&] {
		fill(here.X - 2, here.Y - 2, 4, dark);
		lines(0, 0, dark, here, aim, true);
		fill(aim.X - 2, aim.Y - 2, 4, dark);
		lines(0, 0, dark, aim, move, true);
		cursor(dark, white, aim, move);
		fill(move.X - 2, move.Y - 2, 4, dark);
	});
	Check("techno overlay: attack, attack-move", attackOver == attackOverWant);
	// A mega mission without a target: its AttackMove cursor on the first
	// leg, nothing beyond.
	t.unit.AttackMoveTargetHeld = false;
	std::vector<std::string> const megaUnder = record([&] {
		outline(here.X - 3, here.Y - 3, 6, white);
		lines(-1, 1, white, here, aim, false);
		middle(here, aim, white);
		outline(aim.X - 3, aim.Y - 3, 6, white);
	});
	Check("techno underlay: mega mission cursor", drawn([&] { Planning::DrawTechnoUnderlay(&t.unit); }) == megaUnder);
	// In limbo: only the square at the attack coordinates.
	t.unit.InLimbo = true;
	Check("techno underlay: in limbo", drawn([&] { Planning::DrawTechnoUnderlay(&t.unit); })
		== record([&] { outline(aim.X - 3, aim.Y - 3, 6, white); }));
	Check("techno overlay: in limbo", drawn([&] { Planning::DrawTechnoOverlay(&t.unit); })
		== record([&] { fill(aim.X - 2, aim.Y - 2, 4, dark); }));
	t.unit.InLimbo = false;
	t.unit.MegaMission = Mission::None;
	t.unit.MegaDestination = nullptr;

	// The first leg of a path: t at node2 on branch 0 (place (10, 6)) with an
	// AttackMove order. Shown (attacking): from the target, 3 wide; field_8C
	// 0: the lighter colour.
	EventClass toEleven = MakePacket(EventType::MegaMission, 12, 10);
	toEleven.MegaMission.Mission = static_cast<unsigned char>(Mission::AttackMove);
	EventClass const toTen = MakePacket(EventType::MegaMission, 10, 6);
	PlanningNodeClass * const node2 = new PlanningNodeClass;
	node2->PlanningMembers.AddItem(Member(&t.unit, 0, false, &toEleven));
	node2->PlanningBranches.AddItem(new PlanningBranchClass);
	std::memcpy(node2->PlanningBranches.Items[0]->Packet, &toTen, sizeof(EventClass));
	t.token->PlanningNodes.AddItem(node2);
	t.token->field_8C = 0;
	Point2D const to = Screen(Centre(world, 10, 6));
	Check("path: the point in view", inView(to));
	std::vector<std::string> const legUnder = drawn([&] { Planning::DrawTechnoUnderlay(&t.unit); });
	std::vector<std::string> const legUnderWant = record([&] {
		outline(here.X - 3, here.Y - 3, 6, white);
		lines(-1, 1, white, here, aim, false);
		outline(aim.X - 3, aim.Y - 3, 6, white);
		outline(aim.X - 3, aim.Y - 3, 6, white); // DrawNodeBox at the leg's start
		lines(-1, 1, white, aim, to, false);
		outline(to.X - 3, to.Y - 3, 6, white);
		middle(aim, to, white); // DrawMidpointBox
	});
	Check("techno underlay: shown, the first leg 3 wide", legUnder == legUnderWant);
	std::vector<std::string> const legOver = drawn([&] { Planning::DrawTechnoOverlay(&t.unit); });
	std::vector<std::string> const legOverWant = record([&] {
		fill(here.X - 2, here.Y - 2, 4, dark);
		lines(0, 0, dark, here, aim, true);
		fill(aim.X - 2, aim.Y - 2, 4, dark);
		fill(aim.X - 2, aim.Y - 2, 4, light); // FillNodeBox at the leg's start
		lines(0, 0, light, aim, to, true);     // DrawThickDashedLine 3: offset 0
		fill(to.X - 2, to.Y - 2, 4, light);
		cursor(light, white, aim, to);
	});
	Check("techno overlay: shown, the first leg 3 wide", legOver == legOverWant);
	// Guarding and not selected: the first leg from its point, 4 wide, in
	// black (not selected); field_8C 1: the darker colour.
	t.unit.CurrentMission = Mission::Guard;
	t.unit.Target = nullptr;
	t.unit.IsSelected = false;
	t.token->field_8C = 1;
	std::vector<std::string> const guardUnder = drawn([&] { Planning::DrawTechnoUnderlay(&t.unit); });
	std::vector<std::string> const guardUnderWant = record([&] {
		outline(here.X - 3, here.Y - 3, 6, 0);
		lines(-1, 2, 0, here, to, false);
		outline(to.X - 3, to.Y - 3, 6, 0);
		middle(here, to, 0);
	});
	Check("techno underlay: guarding, the first leg 4 wide", guardUnder == guardUnderWant);
	std::vector<std::string> const guardOver = drawn([&] { Planning::DrawTechnoOverlay(&t.unit); });
	std::vector<std::string> const guardOverWant = record([&] {
		fill(here.X - 2, here.Y - 2, 4, dark);
		lines(0, 1, dark, here, to, true);
		fill(to.X - 2, to.Y - 2, 4, dark);
		cursor(dark, 0, here, to);
	});
	Check("techno overlay: guarding, the first leg 4 wide", guardOver == guardOverWant);
	// Not on a branch: the node's own point, no square there; an order
	// without a cursor: no box.
	node2->PlanningMembers.Items[0]->Branch = -1;
	node2->PlanningMembers.Items[0]->Packet->MegaMission.Mission = static_cast<unsigned char>(Mission::Move);
	Point2D const nodePoint = Screen(Centre(world, 12, 10));
	Check("techno underlay: no branch, no cursor", inView(nodePoint) && drawn([&] { Planning::DrawTechnoUnderlay(&t.unit); })
		== record([&] {
			outline(here.X - 3, here.Y - 3, 6, 0);
			lines(-1, 2, 0, here, nodePoint, false);
		}));
	node2->PlanningMembers.Items[0]->Branch = 0;
	node2->PlanningMembers.Items[0]->Packet->MegaMission.Mission = static_cast<unsigned char>(Mission::AttackMove);
	// Guarding without nodes: nothing.
	t.token->PlanningNodes.Clear();
	Check("techno: guarding, no path, nothing", drawn([&] { Planning::DrawTechnoUnderlay(&t.unit); }).empty()
		&& drawn([&] { Planning::DrawTechnoOverlay(&t.unit); }).empty());
	t.token->PlanningNodes.AddItem(node2);

	// The two passes: the allied nodes (node, not node3 of the second
	// house), then the allied technos in TechnoClass::Array's order (a and
	// t, not b). Unknown2 is emptied and lists the drawn node again.
	a.unit.CurrentMission = Mission::Guard;
	a.unit.IsSelected = false;
	PlanningNodeClass * const node3 = new PlanningNodeClass;
	node3->PlanningMembers.AddItem(Member(&b.unit, -1, false, &toFive));
	PlanningNodeClass::Unknown1.AddItem(node);
	PlanningNodeClass::Unknown1.AddItem(node3);
	DynamicVectorClass<TechnoClass *> const & technos = TechnoClass::Array;
	Check("passes: the technos are a, b, t", technos.Count == 3 && technos.Items[0] == &a.unit
		&& technos.Items[1] == &b.unit && technos.Items[2] == &t.unit);
	PlanningNodeClass::Unknown2.Clear();
	PlanningNodeClass::Unknown2.AddItem(node3);
	std::vector<std::string> const underlays = drawn([] { Planning::DrawUnderlays(); });
	bool const listed = PlanningNodeClass::Unknown2.Count == 1 && PlanningNodeClass::Unknown2.Items[0] == node;
	std::vector<std::string> const underlaysWant = record([&] {
		node->DrawUnderlay();
		Planning::DrawTechnoUnderlay(&a.unit);
		Planning::DrawTechnoUnderlay(&t.unit);
	});
	Check("underlays", underlays == underlaysWant && listed && !underlaysWant.empty());
	std::vector<std::string> const overlays = drawn([] { Planning::DrawOverlays(); });
	std::vector<std::string> const overlaysWant = record([&] {
		node->DrawOverlay();
		fill(p.X - 3, p.Y - 3, 6, node->GetNodePixel()); // the 8 x 8 square less 1
		Planning::DrawTechnoOverlay(&a.unit);
		Planning::DrawTechnoOverlay(&t.unit);
	});
	Check("overlays", overlays == overlaysWant);
	// Library Delta 4: [GlobalControls] DebugPlanningPaths=yes in a
	// skirmish: the second house's node and techno too; in a
	// multiplayer game (3) not.
	{
		CCINIClass rules;
		rules.WriteString("GlobalControls", "DebugPlanningPaths", "yes");
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Library::Delta4::Read_Looks_Rules(&rules);
		Check("delta4 DebugPlanningPaths=yes, multiplayer: the allied only",
			drawn([] { Planning::DrawUnderlays(); }) == underlaysWant);
		SessionClass::Instance.GameMode = 5;
		std::vector<std::string> const every = drawn([] { Planning::DrawUnderlays(); });
		std::vector<std::string> const everyWant = record([&] {
			node->DrawUnderlay();
			node3->DrawUnderlay();
			Planning::DrawTechnoUnderlay(&a.unit);
			Planning::DrawTechnoUnderlay(&b.unit);
			Planning::DrawTechnoUnderlay(&t.unit);
		});
		Check("delta4 DebugPlanningPaths=yes, skirmish: every house's", every == everyWant && every != underlaysWant);
		Library::Clear();
		Check("out of the series: the allied only", drawn([] { Planning::DrawUnderlays(); }) == underlaysWant);
		SessionClass::Instance.GameMode = 3;
	}

	PlanningNodeClass::Unknown1.Clear();
	PlanningNodeClass::Unknown2.Clear();
	a.token->PlanningNodes.Clear();
	b.token->PlanningNodes.Clear();
	t.token->PlanningNodes.Clear();
	Free(node);
	Free(node2);
	Free(node3);
	DisplayClass::MouseShape = savedShape;
	DSurface::WindowBounds = savedWindow;
	DSurface::ViewBounds = savedViewBounds;
	Unsorted::ArmageddonMode = savedArmageddon;
	DSurface::Composite = savedComposite;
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

} // namespace

int main()
{
	static World world;
	TestNodes(world);
	TestEvents(world);
	TestMissions(world);
	TestDrawing();
	TestMarkers(world);
	TestPixels();
	TestHighlights(world);
	TestSharing();
	TestPaths(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
