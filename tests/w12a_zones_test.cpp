// VERIFIES 0x5840C0 (MapClass::FloodSubzone (?))
// VERIFIES 0x585F40 (MapClass::ZoneThreat (?))
//
// Wave 12a, foundation: the path finder's two questions about a subzone,
// once pending seams of AStarClass. Expected values by hand. The flood
// runs on the 16 x 16 world with subzone numbers written by hand over the
// rebuild's (put back after each case) and a subzone table lent to the
// map; the threat reads a house's estimates written by hand.
#include "w10a_world.h"

#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

MapClass & Map() { return MapClass::Instance; }

bool Is(CellStruct const & cell, int x, int y) { return cell.X == x && cell.Y == y; }

struct Asked
{
	CellStruct At;
	int Facing;
	int Level;
	CellClass * Source;
	bool Alt;
};

// A vehicle that answers slot 107 from Blocked (0 elsewhere) and records
// every question.
class Mover : public FakeUnit
{
public:
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		CellStruct const at = destination->MapCoords;
		Questions.push_back(Asked{at, static_cast<int>(facing), level, source, alt});
		return Blocked[at.Y][at.X];
	}
	int Blocked[World::Side][World::Side] = {};
	mutable std::vector<Asked> Questions;
};

// The world's subzone numbers, kept while a case writes its own: every
// cell of one level `fill`, then blocks by hand.
struct Subzones
{
	explicit Subzones(int level, short fill) : Level(level)
	{
		std::memcpy(Saved, &world.SubEntry(0, 0), sizeof(Saved));
		Set(0, 0, World::Side - 1, World::Side - 1, fill);
	}
	~Subzones() { std::memcpy(&world.SubEntry(0, 0), Saved, sizeof(Saved)); }
	void Set(int left, int top, int right, int bottom, short subzone)
	{
		for (int y = top; y <= bottom; ++y) {
			for (int x = left; x <= right; ++x) {
				world.SubEntry(x, y).word_0[Level] = subzone;
			}
		}
	}
	int Level;
	LevelAndPassabilityStruct2 Saved[World::Side * World::Side];
};

void Links(SubzoneTrackingStruct & zone, std::initializer_list<unsigned> subzones)
{
	zone.SubzoneConnections.Clear();
	for (unsigned subzone : subzones) {
		zone.SubzoneConnections.AddItem(SubzoneConnectionStruct{subzone, 0});
	}
}

bool Holds(DynamicVectorClass<unsigned short> const & vector, std::initializer_list<unsigned short> items)
{
	if (vector.Count != static_cast<int>(items.size())) {
		return false;
	}
	int i = 0;
	for (unsigned short item : items) {
		if (vector.Items[i++] != item) {
			return false;
		}
	}
	return true;
}

// Level 0: the block 6..7 / 6..7 is subzone 5, the block east of it
// (8..9 / 6..7) 6, the block west of it (4..5 / 6..7) 8, every other cell
// 9. Subzone 5's neighbours are 6, 7 (no cell has it) and 8.
void Test_FloodLevel0()
{
	Subzones numbers(0, 9);
	numbers.Set(6, 6, 7, 7, 5);
	numbers.Set(8, 6, 9, 7, 6);
	numbers.Set(4, 6, 5, 7, 8);
	SubzoneTrackingStruct zones[10];
	LentArray<SubzoneTrackingStruct> lent(Map().SubzoneTracking[0], zones, 10);
	Links(zones[5], {6, 7, 8});
	UnitTypeClass type; // MovementZone 0 (Normal): ground of PassabilityType 0 is class 1
	Mover unit;
	unit.Type = &type;
	DynamicVectorClass<unsigned short> neighbours;

	// Open ground from 6,6: the four cells reached, 6 and 8 met, 7 not;
	// the probe (6,6 plus 0,0) is the start, all marks set: false, 7 added
	// after what the vector held.
	world.At(6, 5).Level = 2;
	neighbours.AddItem(99);
	Check("flood 0: open, false", !Map().FloodSubzone(&world.At(6, 6), 0, neighbours, &unit));
	Check("flood 0: open, the neighbour not met added", Holds(neighbours, {99, 7}));
	Check("flood 0: eight questions for each of the four cells", unit.Questions.size() == 32);
	Check("flood 0: the first, north of the start, facing 0, that cell's level, no source",
		Is(unit.Questions[0].At, 6, 5) && unit.Questions[0].Facing == 0 && unit.Questions[0].Level == 2
		&& unit.Questions[0].Source == nullptr && unit.Questions[0].Alt);
	Check("flood 0: the second, north-east", Is(unit.Questions[1].At, 7, 5) && unit.Questions[1].Facing == 1);
	Check("flood 0: all four marked", MapClass::FloodSubzoneReached[0][0] == 1 && MapClass::FloodSubzoneReached[1][0] == 1
		&& MapClass::FloodSubzoneReached[0][1] == 1 && MapClass::FloodSubzoneReached[1][1] == 1);
	world.At(6, 5).Level = 0;

	// 7,7 occupied on ground the mover passes: never reached, so the probe
	// finds a mark clear: true, nothing added.
	unit.Blocked[7][7] = 7;
	neighbours.Clear();
	Check("flood 0: a cell of it blocked, true", Map().FloodSubzone(&world.At(6, 6), 0, neighbours, &unit));
	Check("flood 0: true adds nothing", neighbours.Count == 0 && MapClass::FloodSubzoneReached[1][1] == 0);

	// The same answer on ground it does not pass (PassabilityType 6, class
	// 2): stepped into all the same.
	world.At(7, 7).Passability = 6;
	Check("flood 0: blocked on impassable ground counts as reached", !Map().FloodSubzone(&world.At(6, 6), 0, neighbours, &unit)
		&& Holds(neighbours, {7}));
	world.At(7, 7).Passability = 0;
	unit.Blocked[7][7] = 0;

	// 8,6 and 8,7 occupied: 6 is never met (its only cells beside the
	// block); from the last link: 8 met, 7 and 6 added.
	unit.Blocked[6][8] = 7;
	unit.Blocked[7][8] = 7;
	neighbours.Clear();
	Check("flood 0: cut off from 6", !Map().FloodSubzone(&world.At(6, 6), 0, neighbours, &unit)
		&& Holds(neighbours, {7, 6}));
	unit.Blocked[6][8] = 0;
	unit.Blocked[7][8] = 0;

	// Quirk: from 7,7 the probe is 7,7 plus 1,1 = 8,8 (subzone 9), so a
	// cell of the block not reached (6,6 occupied) goes unnoticed: false.
	unit.Blocked[6][6] = 7;
	neighbours.Clear();
	Check("flood 0: from 7,7 the probe is outside the block: false", !Map().FloodSubzone(&world.At(7, 7), 0, neighbours, &unit)
		&& MapClass::FloodSubzoneReached[0][0] == 0 && Holds(neighbours, {7}));
	unit.Blocked[6][6] = 0;

	// Subzone 0 is never noted: the west block numbered 0 and linked is
	// added though it surrounds the block on that side; 9 (met) is not.
	numbers.Set(4, 6, 5, 7, 0);
	Links(zones[5], {9, 0});
	neighbours.Clear();
	Check("flood 0: subzone 0 never met", !Map().FloodSubzone(&world.At(6, 6), 0, neighbours, &unit) && Holds(neighbours, {0}));
	Links(zones[5], {});
}

// Level 1: the block 4..7 / 4..7 is subzone 3, every other cell 4; 3's
// neighbours are 4 and 2 (no cell has it).
void Test_FloodLevel1()
{
	Subzones numbers(1, 4);
	numbers.Set(4, 4, 7, 7, 3);
	SubzoneTrackingStruct zones[5];
	LentArray<SubzoneTrackingStruct> lent(Map().SubzoneTracking[1], zones, 5);
	Links(zones[3], {4, 2});
	UnitTypeClass type;
	Mover unit;
	unit.Type = &type;
	DynamicVectorClass<unsigned short> neighbours;

	Check("flood 1: open, false, 2 added", !Map().FloodSubzone(&world.At(4, 4), 1, neighbours, &unit) && Holds(neighbours, {2}));
	Check("flood 1: eight questions for each of the sixteen cells", unit.Questions.size() == 128);
	Check("flood 1: the block's marks by x & 3, y & 3", MapClass::FloodSubzoneReached[3][3] == 1
		&& MapClass::FloodSubzoneReached[0][3] == 1);

	// 5,5 occupied: from 4,4 the probe is 4,4 itself: true.
	unit.Blocked[5][5] = 7;
	neighbours.Clear();
	Check("flood 1: a cell not reached, true", Map().FloodSubzone(&world.At(4, 4), 1, neighbours, &unit)
		&& neighbours.Count == 0 && MapClass::FloodSubzoneReached[1][1] == 0);
}

// The house's estimates by [y / 4 + 1][x / 4 + 1].
void Test_ZoneThreat()
{
	static HouseClass house;
	unsigned (&threat)[130][130] = house.ThreatPosedEstimates;
	SubzoneTrackingStruct one[6];
	SubzoneTrackingStruct two[4];
	LentArray<SubzoneTrackingStruct> lentOne(Map().SubzoneTracking[1], one, 6);
	LentArray<SubzoneTrackingStruct> lentTwo(Map().SubzoneTracking[2], two, 4);

	Check("threat: level 0, none", Map().ZoneThreat(&house, 0, 1, 2) == 0);
	Check("threat: level 3, none", Map().ZoneThreat(&house, 3, 1, 2) == 0);

	// Level 1: the estimate at the second subzone's threat index, read
	// flat from [0][0]: 263 is the [2][3] entry, 0x83 the [1][1].
	one[5].unknown_dword_20 = 263;
	one[2].unknown_dword_20 = 0x83;
	threat[2][3] = 77;
	threat[1][1] = 11;
	Check("threat: level 1, the second subzone's", Map().ZoneThreat(&house, 1, 2, 5) == 77);
	Check("threat: level 1, the first's not read", Map().ZoneThreat(&house, 1, 5, 2) == 11);

	// Level 2: the blocks of 8,8 (index 2 + 0x83 + 2 * 130 = 393), 12,8
	// (394), 4,4 (262) and 8,12 (523). Their first cells, moved back one
	// where the block's number is odd: 8,8; 11,8; 3,3; 8,11.
	two[0].unknown_dword_20 = 393;
	two[1].unknown_dword_20 = 394;
	two[2].unknown_dword_20 = 262;
	two[3].unknown_dword_20 = 523;
	threat[3][4] = 40; // 12,8
	threat[4][4] = 30; // 12,12
	threat[3][3] = 10; // 8,8 and 11,8
	threat[4][3] = 50; // 8,12 and 11,12
	threat[2][2] = 5;  // 7,7

	// One block: its estimate twice, halved.
	Check("threat: level 2, one block", Map().ZoneThreat(&house, 2, 0, 0) == 10);
	// East (2): corners 1 and 3 around 8,8 (12,8 and 12,12: lower 30),
	// corners 0 and 2 around 11,8 (11,8 and 11,12: lower 10).
	Check("threat: level 2, east", Map().ZoneThreat(&house, 2, 0, 1) == 20);
	// South (4): corners 2 and 3 around 8,8 (8,12 and 12,12: lower 30),
	// corners 0 and 1 around 8,11 (8,11 and 12,11: lower 10).
	Check("threat: level 2, south", Map().ZoneThreat(&house, 2, 0, 3) == 20);
	// North-west (7): corner 0 twice around 8,8 (10), corner 3 twice
	// around 3,3 (7,7: 5); (5 + 10) >> 1.
	Check("threat: level 2, north-west", Map().ZoneThreat(&house, 2, 0, 2) == 7);
	// The halving is a shift: (-1 + -2) >> 1 is -2.
	threat[3][3] = static_cast<unsigned>(-2);
	threat[2][2] = static_cast<unsigned>(-1);
	Check("threat: level 2, an arithmetic shift", Map().ZoneThreat(&house, 2, 0, 2) == -2);
	// West (6), from the block of 12,8 back to that of 8,8: corners 0 and
	// 2 around 11,8 (11,8: -2; 11,12: 50; lower -2), corners 1 and 3
	// around 8,8 (12,8: 40; 12,12: 30; lower 30); (30 + -2) >> 1.
	Check("threat: level 2, west", Map().ZoneThreat(&house, 2, 1, 0) == 14);
	std::memset(threat, 0, sizeof(threat));
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	Test_FloodLevel0();
	Test_FloodLevel1();
	Test_ZoneThreat();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
