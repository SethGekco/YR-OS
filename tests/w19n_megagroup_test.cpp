// The grouping of MegaMission orders sent to one cell (wave 19a, network
// pass: EventClass::Group_MegaMissions), on the wave 10a ground (16 x 16
// cells, one zone, level 0, the usable cells around (5..9, 5..9)) with
// vehicles whose goal (GetDestination, slot 19) and cell question (slot
// 107: 5 for the cells the test blocks, 0 elsewhere) are scripted. The
// member nearest the group's average place keeps the destination; each
// other one, nearest first, steps from the destination in the direction
// from that member's cell to its own goal, a cell at a time, for a free
// cell; a cell handed out already is passed over and remembered; a
// blocked one makes the next good cell useless (the path finder is asked
// and the remembered cell or the destination taken); a cell off the
// usable area ends the search. Members on one cell share the cell of the
// first of them. Units in a tunnel or not foot units are left out;
// nothing happens for a destination that is not a cell or is the zero
// cell. The cells' marks (0x8000) are taken off at the end, a mark that
// was there before too. Expected values by hand from the disassembly.
// VERIFIES 0x64CDA0
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "event/eventclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "session/sessionclass.h"
#include "target/targetindex.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <set>
#include <utility>
#include <vector>

using namespace W12n;

namespace {

CellClass * CellAt(int x, int y)
{
	return MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
}

// A vehicle whose goal and cell question the test scripts.
struct Member : Vehicle
{
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass *) const override
	{
		*result = Goal;
		return result;
	}
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		Asked.push_back(destination->MapCoords.X * 100 + destination->MapCoords.Y);
		AskedRight = AskedRight && static_cast<int>(facing) == -1 && source == nullptr && alt && level == 0;
		return Blocked.count(destination) != 0 ? 5 : 0;
	}
	CoordStruct Goal{};
	std::set<CellClass const *> Blocked;
	mutable std::vector<int> Asked;
	mutable bool AskedRight = true;
};

int const KindCell = 11;
int const KindAbstract = 52;

// MegaMissionList's ring: 256 slots as in the executable, 8,192 in YR OS's
// own build (library Performance UnitLimit=); the orders start 6 short of
// its end so that they wrap.
constexpr int Ring = static_cast<int>(sizeof(EventClass::MegaMissionList.Timings) / sizeof(unsigned));
constexpr int Start = Ring - 6;

// MegaMissionList from slot Start (the ring wraps): one order per unit, to
// `destination`.
void Orders(std::vector<EventTarget> const & whom, EventTarget destination)
{
	auto & list = EventClass::MegaMissionList;
	list.Head = Start;
	list.Count = static_cast<int>(whom.size());
	list.Tail = (Start + list.Count) & (Ring - 1);
	for (std::size_t i = 0; i < whom.size(); ++i) {
		EventClass event(0, EventType::MegaMission);
		std::memset(event.DataBuffer, 0, sizeof(event.DataBuffer));
		event.MegaMission.Whom = whom[i];
		event.MegaMission.Mission = 2;
		event.MegaMission.Target = EventTarget{0, 0};
		event.MegaMission.Destination = destination;
		std::memcpy(list.List[(Start + static_cast<int>(i)) & (Ring - 1)], &event, sizeof(event));
	}
}

EventTarget CellTarget(int x, int y)
{
	return EventTarget{x + y * 1000, static_cast<unsigned char>(KindCell)};
}

EventTarget Of(AbstractClass const & object)
{
	return EventTarget{object.UniqueID, static_cast<unsigned char>(KindAbstract)};
}

EventClass const & Order(int index)
{
	return EventClass::MegaMissionList[(Start + index) & (Ring - 1)];
}

bool GoesTo(int index, int x, int y)
{
	EventTarget const & destination = Order(index).MegaMission.Destination;
	return destination.RTTI == KindCell && destination.ID == x + y * 1000;
}

bool NoMarks()
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			if ((CellAt(x, y)->Flags & 0x8000) != 0) {
				return false;
			}
		}
	}
	return true;
}

void Run()
{
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	UnitTypeClass type("W19NMEGA");
	type.MovementZone = 0;
	Member a;
	Member b;
	Member c;
	Member d;
	Member * const all[] = {&a, &b, &c, &d};
	int id = 101;
	for (Member * unit : all) {
		unit->Type = &type;
		unit->Owner = &house;
		unit->UniqueID = id;
		TargetIndex.Add_Index(id, unit);
		++id;
	}
	auto ready = [&]() {
		Place(a, Centre(6, 6));
		Place(b, Centre(6, 5));
		Place(c, Centre(6, 7));
		Place(d, Centre(4, 9));
		for (Member * unit : all) {
			unit->Goal = Centre(6, 4);
			unit->Blocked.clear();
			unit->Asked.clear();
			unit->AskedRight = true;
			unit->TubeIndex = -1;
		}
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				CellAt(x, y)->Flags = 0;
			}
		}
	};

	// Three members around (6, 6) sent to (7, 7): a (6, 6) is nearest the
	// average and keeps it; b and c (as far, in their order) step toward
	// (6, 4) from a's cell: one cell up from (7.5, 7.5) a time.
	ready();
	Orders({Of(a), Of(b), Of(c)}, CellTarget(7, 7));
	EventClass::Group_MegaMissions(0, 3);
	Check("three: a keeps the destination", GoesTo(0, 7, 7) && a.Asked.empty());
	Check("three: b one cell up", GoesTo(1, 7, 6) && b.Asked == std::vector<int>{706});
	Check("three: c past b's cell", GoesTo(2, 7, 5) && c.Asked == (std::vector<int>{706, 705}));
	Check("three: the question asked at the destination's level, no facing, alt", b.AskedRight && c.AskedRight);
	Check("three: the marks taken off", NoMarks());
	// The group counted from MegaMissionList's Head.
	ready();
	Orders({Of(d), Of(a), Of(b), Of(c)}, CellTarget(7, 7));
	EventClass::Group_MegaMissions(1, 3);
	Check("from the Head: d's order not in the group", GoesTo(0, 7, 7) && d.Asked.empty());
	Check("from the Head: a keeps it, b and c up", GoesTo(1, 7, 7) && GoesTo(2, 7, 6) && GoesTo(3, 7, 5));

	// A blocked cell: the next good one is not taken; the cell met handed
	// out (b's) is.
	ready();
	c.Blocked.insert(CellAt(7, 5));
	Orders({Of(a), Of(b), Of(c)}, CellTarget(7, 7));
	EventClass::Group_MegaMissions(0, 3);
	Check("blocked: c takes b's cell", GoesTo(2, 7, 6) && c.Asked == (std::vector<int>{706, 705, 704}));
	// Blocked with no handed-out cell met: the destination.
	ready();
	b.Blocked.insert(CellAt(7, 6));
	Orders({Of(a), Of(b), Of(c)}, CellTarget(7, 7));
	EventClass::Group_MegaMissions(0, 3);
	Check("blocked: b takes the destination", GoesTo(1, 7, 7) && b.Asked == (std::vector<int>{706, 705}));
	Check("blocked: c takes the cell b could not", GoesTo(2, 7, 6) && c.Asked == std::vector<int>{706});
	// Six cells blocked: six tries, the destination.
	ready();
	for (int y = 1; y <= 6; ++y) {
		b.Blocked.insert(CellAt(7, y));
	}
	Orders({Of(a), Of(b), Of(c)}, CellTarget(7, 7));
	EventClass::Group_MegaMissions(0, 3);
	Check("six tries", GoesTo(1, 7, 7) && b.Asked == (std::vector<int>{706, 705, 704, 703, 702, 701}));
	// Two levels at most: a cell three up ends the search (after the
	// question).
	ready();
	CellAt(7, 6)->Level = 3;
	Orders({Of(a), Of(b), Of(c)}, CellTarget(7, 7));
	EventClass::Group_MegaMissions(0, 3);
	Check("too high: the destination", GoesTo(1, 7, 7) && b.Asked == std::vector<int>{706} && GoesTo(2, 7, 7));
	CellAt(7, 6)->Level = 0;

	// A goal to the right: one cell right.
	ready();
	b.Goal = Centre(9, 6);
	Orders({Of(a), Of(b), Of(c)}, CellTarget(7, 7));
	EventClass::Group_MegaMissions(0, 3);
	Check("right: one cell right", GoesTo(1, 8, 7) && GoesTo(2, 7, 6));
	// A goal on the nearest member's cell: no direction, the destination
	// (handed out) is passed over six times.
	ready();
	b.Goal = Centre(6, 6);
	Orders({Of(a), Of(b), Of(c)}, CellTarget(7, 7));
	EventClass::Group_MegaMissions(0, 3);
	Check("no direction: the destination", GoesTo(1, 7, 7) && b.Asked == (std::vector<int>{707, 707, 707, 707, 707, 707}));
	// Off the usable area (x + y of 0): the destination, nothing asked.
	// a (3, 3) is nearest; b steps by (-0.7071, -0.7071) from (1.5, 1.5)
	// to (0, 0); c by (0.9487, 0.3162) to (2, 1).
	ready();
	Place(a, Centre(3, 3));
	Place(b, Centre(4, 3));
	Place(c, Centre(2, 3));
	b.Goal = Centre(2, 2);
	Orders({Of(a), Of(b), Of(c)}, CellTarget(1, 1));
	EventClass::Group_MegaMissions(0, 3);
	Check("off the area: the destination", GoesTo(0, 1, 1) && GoesTo(1, 1, 1) && b.Asked.empty());
	Check("off the area: c on a slant", GoesTo(2, 2, 1) && c.Asked == std::vector<int>{201});

	// Two on one cell: c stands on b's cell and goes where b goes; c's own
	// turn hands nothing out; d steps past them.
	ready();
	Place(c, Centre(6, 5));
	Place(d, Centre(6, 7));
	Orders({Of(a), Of(b), Of(c), Of(d)}, CellTarget(7, 7));
	EventClass::Group_MegaMissions(0, 4);
	Check("one cell: b and c together", GoesTo(1, 7, 6) && GoesTo(2, 7, 6) && c.Asked.empty());
	Check("one cell: d past them", GoesTo(3, 7, 5) && d.Asked == (std::vector<int>{706, 705}));

	// Left out: a unit in a tunnel; a unit that is not a foot. Then a and
	// c are as near the average; the last (c) is taken as the nearest and
	// keeps the destination, a steps up from c's cell.
	ready();
	b.TubeIndex = 0;
	Orders({Of(a), Of(b), Of(c)}, CellTarget(7, 7));
	EventClass::Group_MegaMissions(0, 3);
	Check("tunnel: b left out", GoesTo(1, 7, 7) && b.Asked.empty() && GoesTo(2, 7, 7) && GoesTo(0, 7, 6));
	ready();
	b.AbstractFlags = static_cast<unsigned char>(b.AbstractFlags & ~0x4);
	Orders({Of(a), Of(b), Of(c)}, CellTarget(7, 7));
	EventClass::Group_MegaMissions(0, 3);
	Check("not a foot: b left out", GoesTo(1, 7, 7) && b.Asked.empty() && GoesTo(2, 7, 7) && GoesTo(0, 7, 6));
	b.AbstractFlags = static_cast<unsigned char>(b.AbstractFlags | 0x4);

	// Marks there before: one on a cell met is passed over and stays; one
	// on the destination is taken off with the group's.
	ready();
	CellAt(7, 6)->Flags = 0x8000;
	CellAt(7, 7)->Flags = 0x8000;
	Orders({Of(a), Of(b), Of(c)}, CellTarget(7, 7));
	EventClass::Group_MegaMissions(0, 3);
	Check("old marks: passed over", GoesTo(1, 7, 5) && GoesTo(2, 7, 4));
	Check("old marks: the destination's taken off, the other kept", (CellAt(7, 7)->Flags & 0x8000) == 0
		&& (CellAt(7, 6)->Flags & 0x8000) != 0 && (CellAt(7, 5)->Flags & 0x8000) == 0
		&& (CellAt(7, 4)->Flags & 0x8000) == 0);

	// Nothing for an object destination, the zero cell, a cell off the map.
	ready();
	Orders({Of(a), Of(b), Of(c)}, Of(d));
	EventClass::Group_MegaMissions(0, 3);
	Check("object destination: nothing", b.Asked.empty() && Order(1).MegaMission.Destination.ID == d.UniqueID);
	Orders({Of(a), Of(b), Of(c)}, CellTarget(0, 0));
	EventClass::Group_MegaMissions(0, 3);
	Check("zero cell: nothing", b.Asked.empty() && GoesTo(1, 0, 0));
	Orders({Of(a), Of(b), Of(c)}, CellTarget(600, 7));
	EventClass::Group_MegaMissions(0, 3);
	Check("off the map: nothing", b.Asked.empty() && GoesTo(1, 600, 7));

	for (Member * unit : all) {
		TargetIndex.Remove_Index(unit->UniqueID);
		unit->InLimbo = true;
		unit->IsOnMap = false;
	}
	EventClass::MegaMissionList.Count = 0;
	EventClass::MegaMissionList.Head = 0;
	EventClass::MegaMissionList.Tail = 0;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the types die announcing themselves to the rules
	static World w;
	// The path finder's tables and each subzone's parent, as
	// w15l_clickwaypoint_test sets them up (a blocked search asks it).
	AStarClass::Instance.SetMapDimensions(MapClass::Instance.MapRect);
	AStarClass::Instance.AllocateLevelTables();
	for (int y = 1; y < World::Side - 1; ++y) {
		for (int x = 1; x < World::Side - 1; ++x) {
			LevelAndPassabilityStruct2 const & entry = w.SubEntry(x, y);
			for (int level = 0; level < 2; ++level) {
				MapClass::Instance.SubzoneTracking[level].Items[entry.word_0[level]].unknown_word_18 =
					static_cast<unsigned short>(entry.word_0[level + 1]);
			}
		}
	}
	Run();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
