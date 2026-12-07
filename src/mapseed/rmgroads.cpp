#include "mapseed/rmgroads.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "runtime/fixes.h"

#include <new>

// The road pieces (wave 22b, middle range). The constructors are the
// game's; the table is the C runtime's start-up list entry 0x5A9C20, which
// runs 0x5A9C40 (each piece built in turn: 18 calls of the one-joint
// constructor, 33 of the two-joint one and 54 of it inlined, and the
// default constructor inlined for the four empty entries) and registers
// the array's exit routine (0x5AC190: each piece from the last, its joints
// deleted and the pointer zeroed, the destructor below in line). The
// joints were read out of 0x5A9C40's disassembly by a small Python model
// (/tmp/w22m_R_emu.py: the stores, the calls of operator new, 0x4068F0
// with the joint constructor and the CellStruct constructor 0x42D470
// stepped over the instructions).

// gamemd 0x5A9C20 RMG::DirtRoadPieces initializer entry (?)
// gamemd 0x5A9C40 RMG::DirtRoadPieces initializer (?)
// gamemd 0x5AC190 RMG::DirtRoadPieces exit routine (?)
RMGRoadPiece RMG::DirtRoadPieces[109] = { // 0xABE370
	{{0, 0, 0}, {2, 0, 1}}, // 0
	{{0, 0, 0}, {1, 0, 2}}, // 1
	{{0, 0, 0}, {1, 1, 3}}, // 2
	{{0, 0, 0}, {1, 0, 5}}, // 3
	{{0, 0, 0}, {0, 0, 6}}, // 4
	{{1, 0, 0}, {1, 1, 7}}, // 5
	{{1, 0, 1}, {1, 1, 2}}, // 6
	{{1, 0, 1}, {1, 1, 3}}, // 7
	{{1, 0, 1}, {0, 1, 4}}, // 8
	{{1, 0, 1}, {0, 0, 6}}, // 9
	{{2, 0, 1}, {1, 1, 7}}, // 10
	{{2, 0, 1}, {0, 0, 0}}, // 11
	{{1, 0, 2}, {1, 2, 3}}, // 12
	{{1, 0, 2}, {0, 1, 4}}, // 13
	{{1, 0, 2}, {1, 0, 5}}, // 14
	{{1, 0, 2}, {1, 1, 7}}, // 15
	{{2, 1, 3}, {0, 1, 4}}, // 16
	{{1, 1, 3}, {1, 0, 5}}, // 17
	{{1, 1, 3}, {0, 0, 6}}, // 18
	{{1, 1, 4}, {1, 0, 5}}, // 19
	{{0, 1, 4}, {0, 0, 6}}, // 20
	{{0, 1, 4}, {1, 1, 7}}, // 21
	{{1, 1, 5}, {1, 1, 7}}, // 22
	{{0, 1, 6}, {1, 1, 7}}, // 23
	{{0, 0, 0}, {1, 0, 2}, {0, 1, 4}}, // 24
	{{1, 0, 2}, {0, 1, 4}, {0, 0, 6}}, // 25
	{{0, 0, 0}, {0, 1, 4}, {0, 0, 6}}, // 26
	{{0, 0, 0}, {1, 0, 2}, {0, 0, 6}}, // 27
	{{0, 0, 0}, {1, 0, 2}, {0, 1, 4}, {0, 0, 6}}, // 28
	{{2, 0, 1}, {2, 2, 3}, {1, 1, 5}}, // 29
	{{1, 1, 7}, {1, 1, 5}, {2, 2, 3}}, // 30
	{{2, 0, 1}, {1, 1, 7}, {1, 1, 5}}, // 31
	{{1, 1, 7}, {2, 0, 1}, {2, 2, 3}}, // 32
	{{1, 1, 7}, {1, 1, 5}, {2, 0, 1}, {2, 2, 3}}, // 33
	{{3, 0, 1}, {3, 2, 2}, {0, 2, 6}}, // 34
	{{3, 0, 1}, {1, 2, 5}}, // 35
	{{3, 0, 1}, {1, 2, 5}}, // 36
	{{3, 0, 1}, {1, 2, 5}}, // 37
	{{3, 0, 1}, {1, 2, 5}}, // 38
	{{2, 0, 1}, {1, 1, 5}}, // 39
	{{1, 0, 1}, {1, 0, 5}}, // 40
	{{1, 0, 1}, {1, 0, 5}}, // 41
	{{1, 2, 5}}, // 42
	{{1, 1, 5}}, // 43
	{{1, 1, 5}}, // 44
	{{3, 0, 1}}, // 45
	{{2, 0, 1}}, // 46
	{{2, 0, 1}}, // 47
	{{4, 0, 1}, {1, 1, 5}}, // 48
	{{2, 0, 1}, {1, 3, 5}}, // 49
	{}, // 50: none
	{{0, 0, 6}, {3, 0, 2}}, // 51
	{{0, 0, 6}, {3, 0, 2}}, // 52
	{{0, 0, 6}, {3, 0, 2}}, // 53
	{{0, 0, 6}, {3, 0, 2}}, // 54
	{{0, 0, 6}, {2, 0, 2}}, // 55
	{{0, 0, 6}, {1, 0, 2}}, // 56
	{{0, 0, 6}, {0, 0, 2}}, // 57
	{{0, 0, 6}, {0, 0, 2}}, // 58
	{{0, 0, 6}}, // 59
	{{0, 0, 6}}, // 60
	{{0, 1, 6}}, // 61
	{{2, 0, 2}}, // 62
	{{1, 0, 2}}, // 63
	{{1, 0, 2}}, // 64
	{{0, 0, 6}, {3, 1, 2}}, // 65
	{{0, 1, 6}, {3, 0, 2}}, // 66
	{}, // 67: none
	{{1, 1, 7}, {3, 3, 3}}, // 68
	{{1, 1, 7}, {3, 3, 3}}, // 69
	{{1, 1, 7}, {3, 3, 3}}, // 70
	{{1, 1, 7}, {3, 3, 3}}, // 71
	{{1, 1, 7}, {2, 2, 3}}, // 72
	{{1, 1, 7}, {1, 1, 3}}, // 73
	{{1, 1, 7}, {1, 1, 3}}, // 74
	{{1, 1, 7}}, // 75
	{{1, 1, 7}}, // 76
	{{1, 1, 7}}, // 77
	{{3, 3, 3}}, // 78
	{{1, 2, 3}}, // 79
	{{2, 2, 3}}, // 80
	{{1, 1, 7}, {4, 2, 3}}, // 81
	{{1, 1, 7}, {2, 4, 3}}, // 82
	{}, // 83: none
	{{0, 0, 0}, {0, 3, 4}}, // 84
	{{0, 0, 0}, {0, 3, 4}}, // 85
	{{0, 0, 0}, {0, 3, 4}}, // 86
	{{0, 0, 0}, {0, 3, 4}}, // 87
	{{0, 0, 0}, {0, 2, 4}}, // 88
	{{0, 0, 0}, {0, 1, 4}}, // 89
	{{0, 0, 0}, {0, 0, 4}}, // 90
	{{0, 0, 0}, {0, 0, 4}}, // 91
	{{0, 3, 4}}, // 92
	{{0, 2, 4}}, // 93
	{{0, 2, 4}}, // 94
	{{0, 0, 0}}, // 95
	{{0, 0, 0}}, // 96
	{{0, 0, 0}}, // 97
	{{1, 0, 0}, {0, 3, 4}}, // 98
	{{0, 0, 0}, {1, 3, 4}}, // 99
	{}, // 100: none
	{{0, 0, 6}, {0, 0, 2}}, // 101
	{{0, 0, 6}, {0, 0, 2}}, // 102
	{{0, 0, 0}, {0, 0, 4}}, // 103
	{{0, 0, 0}, {0, 0, 4}}, // 104
	{{0, 0, 6}, {0, 0, 2}}, // 105
	{{0, 0, 6}, {0, 0, 2}}, // 106
	{{0, 0, 0}, {0, 0, 4}}, // 107
	{{0, 0, 0}, {0, 0, 4}}, // 108
};

// gamemd 0x5A9BF0 RMGRoadPiece::RMGRoadPiece() (?)
RMGRoadPiece::RMGRoadPiece()
	: Count(0)
	, Joints(nullptr)
{
	// TileIndex is left as it was (the table's are zero, being static).
}

// The joint array: operator new (0x7C8E17) of `count` joints, each (0, 0),
// side -1 (only for a block). The constructors store the joints through
// the null a failed allocation gives: a fault.
namespace {

RMGRoadJoint * NewJoints(int count)
{
	return new (std::nothrow) RMGRoadJoint[static_cast<unsigned>(count)];
}

// Whether the piece got no joints (only under the fix).
bool NoJoints(RMGRoadPiece & piece)
{
	if constexpr (Fixes::Enabled) {
		// FIX RMGRoadJointsNoMemory: the executable stores a road piece's
		// joints through the null answer of a failed allocation (a
		// fault); this leaves the piece without joints (a Count of 0).
		if (piece.Joints == nullptr) {
			piece.Count = 0;
			return true;
		}
	}
	(void)piece;
	return false;
}

} // namespace

// gamemd 0x5A9A20 RMGRoadPiece::RMGRoadPiece(RMGRoadJoint const &) (?)
RMGRoadPiece::RMGRoadPiece(RMGRoadJoint const & a)
{
	TileIndex = 0; // +0x08
	Count = 1;     // +0x00
	Joints = NewJoints(1); // +0x04
	if (NoJoints(*this)) {
		return;
	}
	Joints[0] = a;
}

// gamemd 0x5A9A70 RMGRoadPiece::RMGRoadPiece(RMGRoadJoint const &, RMGRoadJoint const &) (?)
RMGRoadPiece::RMGRoadPiece(RMGRoadJoint const & a, RMGRoadJoint const & b)
{
	TileIndex = 0;
	Count = 2;
	Joints = NewJoints(2);
	if (NoJoints(*this)) {
		return;
	}
	Joints[0] = a;
	Joints[1] = b;
}

// gamemd 0x5A9AE0 RMGRoadPiece::RMGRoadPiece(RMGRoadJoint const &, RMGRoadJoint const &, RMGRoadJoint const &) (?)
RMGRoadPiece::RMGRoadPiece(RMGRoadJoint const & a, RMGRoadJoint const & b, RMGRoadJoint const & c)
{
	TileIndex = 0;
	Count = 3;
	Joints = NewJoints(3);
	if (NoJoints(*this)) {
		return;
	}
	Joints[0] = a;
	Joints[1] = b;
	Joints[2] = c;
}

// gamemd 0x5A9B60 RMGRoadPiece::RMGRoadPiece(RMGRoadJoint const &, RMGRoadJoint const &, RMGRoadJoint const &, RMGRoadJoint const &) (?)
RMGRoadPiece::RMGRoadPiece(RMGRoadJoint const & a, RMGRoadJoint const & b, RMGRoadJoint const & c,
	RMGRoadJoint const & d)
{
	TileIndex = 0;
	Count = 4;
	Joints = NewJoints(4);
	if (NoJoints(*this)) {
		return;
	}
	Joints[0] = a;
	Joints[1] = b;
	Joints[2] = c;
	Joints[3] = d;
}

// gamemd 0x5A9C00 RMGRoadPiece::~RMGRoadPiece() (?)
RMGRoadPiece::~RMGRoadPiece()
{
	// operator delete (0x7C8B3D) on what the constructors' operator new
	// gave (the joints have no destructor); delete[] pairs with new[] here.
	delete[] Joints; // +0x04
	Joints = nullptr;
}

// gamemd 0x5A99B0 RMGRoadStep::RMGRoadStep() (?)
RMGRoadStep::RMGRoadStep()
	: TileIndex(0xFFFF)
	, Origin{0, 0}
	, unknown_08(0xFFFF)
	, unknown_0C{0, 0}
	, Joint(-1)
{
}

// gamemd 0x5A9980 RMGRoadStep::RMGRoadStep(int, CellStruct const &, int, CellStruct const &, int) (?)
RMGRoadStep::RMGRoadStep(int tileIndex, CellStruct const & origin, int second, CellStruct const & secondCell, int joint)
	: TileIndex(tileIndex)
	, Origin(origin)
	, unknown_08(second)
	, unknown_0C(secondCell)
	, Joint(joint)
{
}

namespace {

// The lists 0x5A8F00 draws from: for each side, the pieces with one, two,
// three and four joints one of which leaves by that side (each list's
// pieces checked to have such a joint, so the joint search always ends on
// one). The executable keeps 32 list pointers at 0x82B534 and their counts
// at 0x82B5B4, the last list ({33}) at 0x82B530; 0x5A8F00 indexes them as
// 0x82B530 + 4 * (side * 4 + joints).
int const List0[4][17] = {{95, 96, 97}, {0, 1, 2, 3, 4, 5, 11, 84, 85, 86, 87, 88, 89, 90, 91, 98, 99}, {24, 26, 27}, {28}};
int const List1[4][17] = {{45, 46, 47}, {0, 6, 7, 8, 9, 10, 11, 35, 36, 37, 38, 39, 40, 41, 48, 49}, {29, 31, 32, 34}, {33}};
int const List2[4][17] = {{62, 63, 64}, {1, 6, 12, 13, 14, 15, 51, 52, 53, 54, 55, 56, 57, 58, 65, 66}, {24, 25, 27, 34}, {28}};
int const List3[4][17] = {{78, 79, 80}, {2, 7, 12, 16, 17, 18, 68, 69, 70, 71, 72, 73, 74, 81, 82}, {29, 30, 32}, {33}};
int const List4[4][17] = {{92, 93, 94}, {8, 13, 16, 19, 20, 21, 84, 85, 86, 87, 88, 89, 90, 91, 98, 99}, {24, 25, 26}, {28}};
int const List5[4][17] = {{42, 43, 44}, {3, 14, 17, 19, 22, 35, 36, 37, 38, 39, 40, 41, 48, 49}, {29, 30, 31}, {33}};
int const List6[4][17] = {{59, 60, 61}, {4, 9, 18, 20, 23, 51, 52, 53, 54, 55, 56, 57, 58, 65, 66}, {25, 26, 27, 34}, {28}};
int const List7[4][17] = {{75, 76, 77}, {5, 10, 15, 21, 22, 23, 68, 69, 70, 71, 72, 73, 74, 81, 82}, {30, 31, 32}, {33}};
int const (*const Lists[8])[17] = {List0, List1, List2, List3, List4, List5, List6, List7};
int const Counts[8][4] = {
	{3, 17, 3, 1}, {3, 16, 4, 1}, {3, 16, 4, 1}, {3, 15, 3, 1},
	{3, 16, 3, 1}, {3, 14, 3, 1}, {3, 15, 4, 1}, {3, 15, 3, 1},
};

} // namespace

// Not a game function: 0x5A8F00's reads of the two tables.
int const * RMG::PieceList(int side, int joints, int * count)
{
	*count = Counts[side][joints - 1];
	return Lists[side][joints - 1];
}

// gamemd 0x5AC1C0 RMG::RoadPieceIndex(int) (?)
int RMG::RoadPieceIndex(int tile)
{
	int const curve = IsometricTileTypeClass::DirtRoadCurve; // 0xABC1D4
	if (tile >= curve && tile < curve + 101) {
		return tile - curve;
	}
	int const slopes = IsometricTileTypeClass::DirtRoadSlopes; // 0xABBEC0
	if (tile >= slopes && tile < slopes + 8) {
		return tile - slopes + 101;
	}
	return 0;
}

// gamemd 0x5AC1F0 RMG::SetRoadPieceTiles() (?)
void RMG::SetRoadPieceTiles()
{
	int const curve = IsometricTileTypeClass::DirtRoadCurve; // 0xABC1D4, read once
	for (int i = 0; i < 101; ++i) {
		DirtRoadPieces[i].TileIndex = curve + i; // 0xABE378 on
	}
	for (int i = 0; i < 8; ++i) {
		DirtRoadPieces[101 + i].TileIndex = IsometricTileTypeClass::DirtRoadSlopes + i; // 0xABE834 on; 0xABBEC0
	}
}
