// The planning mode's small helpers (wave 13b, upper range) on the wave 10a
// world. Expected values by hand from the disassembly: 0x634510 a square
// of side `size` whose corner is size / 2 (toward zero) up and left of the
// point; 0x6357D0 a rectangle grown by `amount` on each side, emptied only
// when twice the negative amount is at least its width or height (quirk);
// 0x6339E0 TacticalClass::CoordsToClient moved by DSurface::ViewBounds'
// corner; 0x633BC0 the centre of a MegaMission event's Target, else Follow,
// else Destination, else -1, -1, -1; 0x63AC70 how a node stands for the
// selected technos' paths.
// VERIFIES 0x634510
// VERIFIES 0x6357D0
// VERIFIES 0x6339E0
// VERIFIES 0x633BC0
// VERIFIES 0x63AC70
#include "w10a_world.h"

#include "event/eventclass.h"
#include "fakes.h"
#include "object/objectclass.h"
#include "planning/planningtokenclass.h"
#include "tactical/tacticalclass.h"
#include "target/targetclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

bool Is(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

void TestRectangles()
{
	RectangleStruct rect{};
	Check("square: returns its result", Planning::SquareAround(&rect, 9, 100, 50) == &rect);
	Check("square: odd side", Is(rect, 96, 46, 9, 9));
	Planning::SquareAround(&rect, 10, 100, 50);
	Check("square: even side", Is(rect, 95, 45, 10, 10));
	Planning::SquareAround(&rect, -3, 100, 50);
	Check("square: a negative side halves toward zero", Is(rect, 101, 51, -3, -3));

	rect = RectangleStruct{10, 20, 30, 40};
	Planning::Inflate(&rect, 5);
	Check("inflate: grow", Is(rect, 5, 15, 40, 50));
	Planning::Inflate(&rect, -5);
	Check("inflate: shrink", Is(rect, 10, 20, 30, 40));
	Planning::Inflate(&rect, 0);
	Check("inflate: zero", Is(rect, 10, 20, 30, 40));
	// The quirk: a shrink wider than the rectangle is not emptied...
	rect = RectangleStruct{0, 0, 4, 4};
	Planning::Inflate(&rect, -5);
	Check("inflate: overshrunk, not emptied", Is(rect, 5, 5, -6, -6));
	// ... only one whose width or height is at most the negative doubled
	// amount.
	rect = RectangleStruct{3, 3, -10, 40};
	Planning::Inflate(&rect, -5);
	Check("inflate: width at -10, emptied", Is(rect, 0, 0, 0, 0));
	rect = RectangleStruct{3, 3, 40, -12};
	Planning::Inflate(&rect, -5);
	Check("inflate: height below -10, emptied", Is(rect, 0, 0, 0, 0));
	rect = RectangleStruct{3, 3, -9, -9};
	Planning::Inflate(&rect, -5);
	Check("inflate: -9 above -10, shrunk", Is(rect, 8, 8, -19, -19));
}

void TestScreenPoint()
{
	RectangleStruct const oldBounds = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{30, 17, 640, 400};
	CoordStruct const coords{5 * 256 + 128, 6 * 256 + 128, 0};
	Point2D client{};
	TacticalClass::Instance->CoordsToClient(&coords, &client);
	Point2D point{-1, -1};
	Check("screen: returns its result", Planning::ScreenPoint(&point, &coords) == &point);
	Check("screen: the client point moved by the view's corner", point.X == client.X + 30 && point.Y == client.Y + 17);
	DSurface::ViewBounds = oldBounds;
}

EventTarget CellTarget(int x, int y)
{
	TargetClass const target(CellStruct{static_cast<short>(x), static_cast<short>(y)});
	return EventTarget{target.m_ID, target.m_RTTI};
}

bool Is(CoordStruct const & coords, CoordStruct const & expected)
{
	return coords.X == expected.X && coords.Y == expected.Y && coords.Z == expected.Z;
}

void TestEventCoords(World & world)
{
	EventTarget const none{0, 0};
	CoordStruct centre5, centre6, centre7;
	world.At(5, 5).GetCenterCoords(&centre5);
	world.At(6, 6).GetCenterCoords(&centre6);
	world.At(7, 7).GetCenterCoords(&centre7);
	CoordStruct const nowhere{-1, -1, -1};

	EventClass event(0, EventType::MegaMission);
	event.MegaMission.Target = CellTarget(5, 5);
	event.MegaMission.Destination = CellTarget(6, 6);
	event.MegaMission.Follow = CellTarget(7, 7);
	CoordStruct got{};
	Check("event: returns its result", Planning::EventCoords(&got, &event) == &got);
	Check("event: Target first", Is(got, centre5));
	event.MegaMission.Target = none;
	Planning::EventCoords(&got, &event);
	Check("event: then Follow", Is(got, centre7));
	event.MegaMission.Follow = none;
	Planning::EventCoords(&got, &event);
	Check("event: then Destination", Is(got, centre6));
	event.MegaMission.Destination = none;
	Planning::EventCoords(&got, &event);
	Check("event: none", Is(got, nowhere));
	// A target with a kind but no object: -1s, the later targets not asked.
	event.MegaMission.Target = EventTarget{0x7FFFFFF0, 2};
	event.MegaMission.Follow = CellTarget(7, 7);
	Planning::EventCoords(&got, &event);
	Check("event: a target with no object", Is(got, nowhere));
	// Another event type.
	EventClass other(0, EventType::MegaMissionF);
	other.MegaMission.Target = CellTarget(5, 5);
	Planning::EventCoords(&got, &other);
	Check("event: not a MegaMission", Is(got, nowhere));
}

void TestNodeStanding()
{
	UnitTypeClass type;
	FakeUnit first;
	FakeUnit second;
	first.Type = &type;
	second.Type = &type;
	FakeObject plain(AbstractType::Terrain);
	PlanningNodeClass a, b, c, d;
	PlanningTokenClass firstToken(&first);
	PlanningTokenClass secondToken(&second);
	first.PlanningToken = &firstToken;
	for (PlanningNodeClass * node : {&a, &b, &c}) {
		firstToken.PlanningNodes.AddItem(node);
	}

	DynamicVectorClass<ObjectClass *> & selected = ObjectClass::CurrentObjects;
	selected.Clear();
	Check("standing: nothing selected", Planning::NodeStanding(&a) == -1);
	// A selected object that is not a techno, and a techno with no path,
	// are passed over.
	selected.AddItem(&plain);
	selected.AddItem(&second);
	selected.AddItem(&first);
	Check("standing: the last node", Planning::NodeStanding(&c) == 2);
	Check("standing: the one before", Planning::NodeStanding(&b) == 3);
	Check("standing: earlier: the next techno decides, none does", Planning::NodeStanding(&a) == -1);
	Check("standing: not on the path", Planning::NodeStanding(&d) == 5);
	// The first techno with a path that answers decides.
	second.PlanningToken = &secondToken;
	secondToken.PlanningNodes.AddItem(&d);
	Check("standing: the second's last", Planning::NodeStanding(&d) == 2);
	Check("standing: not on the second's path", Planning::NodeStanding(&c) == 5);
	// A closed loop (StepsToClosedLoop 0 or more) answers 1 at once.
	secondToken.StepsToClosedLoop = 0;
	Check("standing: a closed loop", Planning::NodeStanding(&c) == 1);
	secondToken.StepsToClosedLoop = 3;
	Check("standing: a closed loop further on", Planning::NodeStanding(&c) == 1);
	secondToken.StepsToClosedLoop = -1;
	// Two nodes: the first is the one before the last.
	secondToken.PlanningNodes.AddItem(&a);
	Check("standing: two nodes, the first", Planning::NodeStanding(&d) == 3);

	selected.Clear();
	firstToken.PlanningNodes.Clear();
	secondToken.PlanningNodes.Clear();
	first.PlanningToken = nullptr;
	second.PlanningToken = nullptr;
	first.Type = nullptr;
	second.Type = nullptr;
}

} // namespace

int main()
{
	static World world;
	TestRectangles();
	TestScreenPoint();
	TestEventCoords(world);
	TestNodeStanding();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
