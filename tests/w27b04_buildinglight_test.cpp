// BuildingLightClass: SetBehaviour, the beam's width and two constant
// slots. Expected values by hand from the disassembly:
// - SetBehaviour (0x436BE0): Speed (+0xB0, both dwords) 0 and the mode at
//   +0xDC; only mode 3 (Follow) goes on: the light's cell from its
//   GetMapCoords (slot 110, through the answered pointer), the owner's
//   house (+0xE4, +0x21C), nearest 9999999 (0x98967F). The 3 x 3 cells:
//   the OUTER counter ([esp+0xC], -1 .. 1) is added to the cell's X word,
//   the INNER one (EBX, -1 .. 1) to its Y word, so the cells go
//   (x-1, y-1), (x-1, y), (x-1, y+1), (x, y-1), ... Each cell's objects
//   (+0xE4, then +0x30): WhatAmI (slot 11) 0xF (Infantry), or asked again
//   and 1 (Unit); not allied with the house (0x4F9A90); the distance from
//   the light's Location (+0x9C, a field) to the object's GetCoords
//   (slot 18, through the answered pointer): the square root (0x4CAC40)
//   of dx^2 + dz^2 + dy^2, _ftol; strictly less than the nearest so far
//   takes it. A taker found is written to +0xE0, else +0xE0 is left.
// - GetBeamWidth (0x436DA0): the owner's GetCoords (slot 18) first, then
//   the light's own; the distance as above; under the rules' +0x78C the
//   stray is 0, else (distance - [+0x78C]) / (([+0x788] - [+0x78C]) / 10)
//   (both idiv-style, toward zero); stray x 5.973333333333333 (0x7E3A98)
//   truncated by _ftol, plus the rules' +0x7A8.
// - GetType (slot 34, 0x4369E0): `xor eax, eax`, null. InWhichLayer
//   (slot 30, 0x4369F0): 3 (Air).
// The distances go through Math::sqrt (0x4CAC40), a table square root on
// the float's bits (16,384 entries, 13 bits of the mantissa): the values
// below come from a Python model of it (300 for 300, 499 for 499.4, 1,399
// for 1,400, 9,999,771 and 10,000,200 the steps around 9,999,999).
#include "fakes.h"
#include "w12a_typerules.h"

#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "map/mapclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::vector<char> Asked; // whose GetCoords was asked, in order

// The light: its cell and its coordinates are answered from fields of its
// own (not the caller's buffer), and the questions counted.
class Light : public FakeBuildingLight
{
public:
	CellStruct * GetMapCoords(CellStruct * result) const override
	{
		++CellAsked;
		*result = CellStruct{-1, -1};
		return &Cell;
	}
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		Asked.push_back('L');
		*result = CoordStruct{-7, -7, -7};
		return &Here;
	}
	mutable CellStruct Cell{10, 10};
	mutable CoordStruct Here{0, 0, 0};
	mutable int CellAsked = 0;
};

// A techno whose kind questions are counted and whose GetCoords answers a
// field of its own.
class Thing : public FakeTechno
{
public:
	Thing(AbstractType kind, HouseClass * owner, char name) : FakeTechno(kind), Name(name) { Owner = owner; }
	AbstractType WhatAmI() const override
	{
		++KindAsked;
		return Kind;
	}
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		Asked.push_back(Name);
		*result = CoordStruct{-9, -9, -9};
		return &At;
	}
	mutable CoordStruct At{0, 0, 0};
	mutable int KindAsked = 0;
	char Name;
};

struct Map
{
	Map() : Cells(0x40000, nullptr)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
		for (int y = 8; y <= 12; ++y) {
			for (int x = 8; x <= 12; ++x) {
				CellClass & cell = Owned[(y - 8) * 5 + (x - 8)];
				cell.MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
				Cells[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
			}
		}
	}
	~Map()
	{
		for (CellClass & cell : Owned) {
			cell.FirstObject = nullptr;
		}
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass & At(int x, int y) { return Owned[(y - 8) * 5 + (x - 8)]; }
	// The objects of a cell, in chain order.
	void Put(int x, int y, std::vector<ObjectClass *> const & objects)
	{
		ObjectClass * next = nullptr;
		for (auto it = objects.rbegin(); it != objects.rend(); ++it) {
			(*it)->NextObject = next;
			next = *it;
		}
		At(x, y).FirstObject = next;
	}
	void Clear()
	{
		for (CellClass & cell : Owned) {
			cell.FirstObject = nullptr;
		}
	}
	std::vector<CellClass *> Cells;
	CellClass Owned[25];
};

CoordStruct const Centre{10 * 256 + 128, 10 * 256 + 128, 0};

CoordStruct Off(int dx, int dy, int dz)
{
	return CoordStruct{Centre.X + dx, Centre.Y + dy, Centre.Z + dz};
}

void TestSetBehaviour()
{
	Map map;
	HouseClass us;
	HouseClass them;
	us.ArrayIndex = 0;
	them.ArrayIndex = 1;
	FakeTechno tower(AbstractType::Building);
	tower.Owner = &us;
	Light light;
	light.OwnerObject = &tower;
	light.Location = Centre;
	Thing sentinel(AbstractType::Unit, &them, 'S');

	Thing friendly(AbstractType::Unit, &us, 'F');
	Thing building(AbstractType::Building, &them, 'G');
	Thing aircraft(AbstractType::Aircraft, &them, 'P');
	Thing a(AbstractType::Infantry, &them, 'A');
	Thing b(AbstractType::Unit, &them, 'B');
	Thing outside(AbstractType::Unit, &them, 'C');
	friendly.At = Off(10, 0, 0);
	building.At = Off(5, 0, 0);
	aircraft.At = Off(0, 5, 0);
	a.At = Off(0, 300, 0);
	b.At = Off(300, 0, 0);
	outside.At = Off(1, 0, 0);
	map.Put(10, 10, {&friendly, &building, &aircraft});
	map.Put(10, 11, {&a}); // (x, y + 1)
	map.Put(11, 10, {&b}); // (x + 1, y)
	map.Put(12, 10, {&outside});

	// Any other mode: the speed and the mode only.
	light.Speed = 3.5;
	light.FollowingObject = &sentinel;
	light.SetBehaviour(static_cast<SpotlightBehaviour>(1));
	Check("sweep: speed 0, the mode, the followed object left", light.Speed == 0.0
		&& static_cast<unsigned>(light.BehaviourMode) == 1 && light.FollowingObject == &sentinel);
	light.SetBehaviour(static_cast<SpotlightBehaviour>(7));
	Check("mode 7: kept as it is, nothing asked", static_cast<unsigned>(light.BehaviourMode) == 7
		&& light.CellAsked == 0 && a.KindAsked == 0 && friendly.KindAsked == 0 && Asked.empty());

	// Follow: two enemies 300 leptons off, at (x, y + 1) and (x + 1, y).
	// The X offset is the outer loop, so (x, y + 1) comes first; the other
	// is not strictly nearer.
	light.Speed = 1.0;
	light.SetBehaviour(static_cast<SpotlightBehaviour>(3));
	Check("follow: the light's cell asked once", light.CellAsked == 1);
	Check("follow: the first nearest in the executable's order (x outer)", light.FollowingObject == &a
		&& light.Speed == 0.0 && static_cast<unsigned>(light.BehaviourMode) == 3);
	Check("follow: an infantry asked its kind once, a unit twice", a.KindAsked == 1 && b.KindAsked == 2);
	Check("follow: other kinds asked twice and passed over", building.KindAsked == 2 && aircraft.KindAsked == 2);
	Check("follow: an ally asked its kind only", friendly.KindAsked == 2);
	Check("follow: the cell two over is not looked at", outside.KindAsked == 0);
	Check("follow: only the candidates' coordinates asked, in cell order",
		std::string(Asked.begin(), Asked.end()) == "AB");

	// Another tie: (x - 1, y + 1) is the third cell, (x, y - 1) the fourth.
	map.Clear();
	Asked.clear();
	Thing c(AbstractType::Unit, &them, 'c');
	Thing d(AbstractType::Infantry, &them, 'd');
	c.At = Off(-300, 400, 0); // 500
	d.At = Off(0, -400, -300); // 500
	map.Put(10, 9, {&d});
	map.Put(9, 11, {&c});
	light.FollowingObject = nullptr;
	light.SetBehaviour(static_cast<SpotlightBehaviour>(3));
	Check("follow: (x - 1, y + 1) before (x, y - 1)", light.FollowingObject == &c
		&& std::string(Asked.begin(), Asked.end()) == "cd");

	// A later one strictly nearer takes it.
	d.At = Off(0, -400, -299);
	light.SetBehaviour(static_cast<SpotlightBehaviour>(3));
	Check("follow: strictly nearer wins", light.FollowingObject == &d);

	// The light's Location (a field) is the origin, not its slot 18.
	light.Here = Off(-300, 400, 0);
	light.SetBehaviour(static_cast<SpotlightBehaviour>(3));
	Check("follow: measured from the Location field", light.FollowingObject == &d);

	// The bound 9,999,999: the table's step above it (10,000,201 leptons
	// off measure 10,000,200) is not nearer than the start, the step below
	// it (9,999,772 measure 9,999,771) is.
	map.Clear();
	Asked.clear();
	Thing far(AbstractType::Unit, &them, 'f');
	far.At = Off(10000201, 0, 0);
	map.Put(11, 11, {&far});
	light.FollowingObject = &sentinel;
	light.SetBehaviour(static_cast<SpotlightBehaviour>(3));
	Check("follow: 10,000,200 is not under the start, the followed object left", light.FollowingObject == &sentinel
		&& Asked.size() == 1);
	far.At = Off(0, 0, 9999772);
	light.SetBehaviour(static_cast<SpotlightBehaviour>(3));
	Check("follow: 9,999,771 is taken", light.FollowingObject == &far);

	// No candidate at all: the followed object left.
	map.Clear();
	light.FollowingObject = &sentinel;
	light.SetBehaviour(static_cast<SpotlightBehaviour>(3));
	Check("follow: nobody, the followed object left", light.FollowingObject == &sentinel);
	light.FollowingObject = nullptr;
	light.OwnerObject = nullptr;
	Asked.clear();
}

void TestBeamWidth()
{
	RulesClass & rules = *RulesClass::Instance;
	int const savedMove = rules.SpotlightMovementRadius;
	int const savedLocation = rules.SpotlightLocationRadius;
	int const savedRadius = rules.SpotlightRadius;
	rules.SpotlightMovementRadius = 1300; // +0x788
	rules.SpotlightLocationRadius = 300;  // +0x78C
	rules.SpotlightRadius = 50;           // +0x7A8

	Thing tower(AbstractType::Building, nullptr, 'O');
	tower.At = CoordStruct{1000, 2000, 30};
	Light light;
	light.OwnerObject = &tower;
	light.Location = CoordStruct{-50000, -50000, 0}; // not read
	struct Row
	{
		int Dx;
		int Dy;
		int Dz;
		int Expected;
	};
	// (distance - 300) / 100 steps of 5.9733 leptons (truncated), plus 50;
	// the distances are the table root's.
	Row const rows[] = {
		{0, 0, 0, 50},
		{299, 0, 0, 50},       // 298
		{300, 0, 0, 50},       // 300: 0 steps
		{0, 1000, 0, 91},      // 1000: 7 steps, 41.81
		{400, 600, 1200, 109}, // 1399 (not 1400): 10 steps, 59.73
		{0, 0, -7800, 492},    // 7799: 74 steps, 442.03
		{0, 0, 7807, 497},     // 7806: 75 steps, 447.99999999999994
		{-1250, 0, 0, 103},    // 1249: 9 steps, 53.76
	};
	for (Row const & row : rows) {
		light.Here = CoordStruct{1000 + row.Dx, 2000 + row.Dy, 30 + row.Dz};
		Asked.clear();
		int const width = light.GetBeamWidth();
		char what[96];
		std::snprintf(what, sizeof what, "beam: (%d, %d, %d) is %d", row.Dx, row.Dy, row.Dz, row.Expected);
		Check(what, width == row.Expected);
	}
	Check("beam: the owner's coordinates first, then the light's", std::string(Asked.begin(), Asked.end()) == "OL");

	// Radii the wrong way round: a negative step, (95 - 300) / 10 = -20
	// (toward zero), so 500 leptons is -10 steps: -59.73 truncated is -59.
	rules.SpotlightMovementRadius = 95;
	light.Here = CoordStruct{1500, 2000, 30};
	Check("beam: a negative step truncates toward zero", light.GetBeamWidth() == -9);

	rules.SpotlightMovementRadius = savedMove;
	rules.SpotlightLocationRadius = savedLocation;
	rules.SpotlightRadius = savedRadius;
	light.OwnerObject = nullptr;
	Asked.clear();
}

void TestConstantSlots()
{
	FakeBuildingLight light;
	ObjectClass const & object = light;
	Check("type: null", light.BuildingLightClass::GetType() == nullptr && object.GetType() == nullptr);
	Check("layer: Air (3)", static_cast<int>(light.BuildingLightClass::InWhichLayer()) == 3
		&& static_cast<int>(object.InWhichLayer()) == 3);
}

} // namespace

int main()
{
	RulesToTheEnd();
	// VERIFIES 0x436BE0
	TestSetBehaviour();
	// VERIFIES 0x436DA0
	TestBeamWidth();
	// VERIFIES 0x4369E0
	// VERIFIES 0x4369F0
	TestConstantSlots();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
