// Wave 22b (middle range): the random-map generator's road pieces
// (mapseed/rmgroads): the piece constructors and destructor, the queue
// entry's constructor and the dirt-road piece table the start-up list
// builds. The table's expected joints come from a small Python model that
// steps over 0x5A9C40's instructions (/tmp/w22m_R_emu.py: its stores,
// operator new, 0x4068F0 with the joint constructor 0x5A9940, the
// CellStruct constructor 0x42D470 and the two piece constructors); the
// first piece's count and tile, and the empty entries (Count and Joints
// zeroed, +0x08 not written: 0x5AB45C, 0x5AB462), checked by hand in the
// disassembly; the constructors by hand.
// VERIFIES 0x5A9A20
// VERIFIES 0x5A9A70
// VERIFIES 0x5A9AE0
// VERIFIES 0x5A9B60
// VERIFIES 0x5A9C00
// VERIFIES 0x5A99B0
// VERIFIES 0x5A9C20
// VERIFIES 0x5A9C40
#include "w10a_world.h"

#include "mapseed/rmgroads.h"

#include <cstdio>
#include <new>
#include <string>

namespace {

using W10a::Check;

bool Same(RMGRoadJoint const & j, int x, int y, int side)
{
	return j.Offset.X == x && j.Offset.Y == y && j.Side == side;
}

void TestConstructors()
{
	RMGRoadJoint const a{1, 2, 3};
	RMGRoadJoint const b{4, 5, 6};
	RMGRoadJoint const c{7, 0, 1};
	RMGRoadJoint const d{0, 7, 2};
	RMGRoadJoint const none;
	Check("joint: (0, 0), side -1", Same(none, 0, 0, -1));

	RMGRoadPiece one(a);
	Check("one joint", one.Count == 1 && one.TileIndex == 0 && one.Joints != nullptr && Same(one.Joints[0], 1, 2, 3));
	RMGRoadPiece two(a, b);
	Check("two joints", two.Count == 2 && two.TileIndex == 0 && Same(two.Joints[0], 1, 2, 3)
		&& Same(two.Joints[1], 4, 5, 6));
	RMGRoadPiece three(c, b, a);
	Check("three joints", three.Count == 3 && three.TileIndex == 0 && Same(three.Joints[0], 7, 0, 1)
		&& Same(three.Joints[1], 4, 5, 6) && Same(three.Joints[2], 1, 2, 3));
	RMGRoadPiece four(d, c, b, a);
	Check("four joints", four.Count == 4 && four.TileIndex == 0 && Same(four.Joints[0], 0, 7, 2)
		&& Same(four.Joints[1], 7, 0, 1) && Same(four.Joints[2], 4, 5, 6) && Same(four.Joints[3], 1, 2, 3));
	// The arrays are each the piece's own.
	Check("own arrays", one.Joints != two.Joints && two.Joints != three.Joints && three.Joints != four.Joints);

	// The default: no joints.
	RMGRoadPiece empty;
	Check("default: Count 0, no joints", empty.Count == 0 && empty.Joints == nullptr);

	// The destructor frees and forgets the joints (observed on storage of
	// our own).
	alignas(RMGRoadPiece) unsigned char storage[sizeof(RMGRoadPiece)];
	RMGRoadPiece * const piece = new (storage) RMGRoadPiece(a, b);
	piece->TileIndex = 77;
	piece->~RMGRoadPiece();
	RMGRoadPiece const * const after = reinterpret_cast<RMGRoadPiece const *>(storage);
	Check("destructor: joints forgotten", after->Joints == nullptr);
	Check("destructor: the rest kept", after->Count == 2 && after->TileIndex == 77);

	RMGRoadStep const step;
	Check("queue entry", step.TileIndex == 0xFFFF && step.Origin.X == 0 && step.Origin.Y == 0
		&& step.unknown_08 == 0xFFFF && step.unknown_0C.X == 0 && step.unknown_0C.Y == 0 && step.Joint == -1);
}

// Each piece as "xys" per joint, "-" for none (the model's output).
char const * const Expected[109] = {
	"000 201", "000 102", "000 113", "000 105", "000 006", "100 117",
	"101 112", "101 113", "101 014", "101 006", "201 117", "201 000",
	"102 123", "102 014", "102 105", "102 117", "213 014", "113 105",
	"113 006", "114 105", "014 006", "014 117", "115 117", "016 117",
	"000 102 014", "102 014 006", "000 014 006", "000 102 006", "000 102 014 006", "201 223 115",
	"117 115 223", "201 117 115", "117 201 223", "117 115 201 223", "301 322 026", "301 125",
	"301 125", "301 125", "301 125", "201 115", "101 105", "101 105",
	"125", "115", "115", "301", "201", "201",
	"401 115", "201 135", "-", "006 302", "006 302", "006 302",
	"006 302", "006 202", "006 102", "006 002", "006 002", "006",
	"006", "016", "202", "102", "102", "006 312",
	"016 302", "-", "117 333", "117 333", "117 333", "117 333",
	"117 223", "117 113", "117 113", "117", "117", "117",
	"333", "123", "223", "117 423", "117 243", "-",
	"000 034", "000 034", "000 034", "000 034", "000 024", "000 014",
	"000 004", "000 004", "034", "024", "024", "000",
	"000", "000", "100 034", "000 134", "-", "006 002",
	"006 002", "000 004", "000 004", "006 002", "006 002", "000 004",
	"000 004",
};

void TestTable()
{
	int mismatches = 0;
	for (int i = 0; i < 109; ++i) {
		RMGRoadPiece const & piece = RMG::DirtRoadPieces[i];
		std::string text;
		if (piece.Count == 0) {
			text = piece.Joints == nullptr ? "-" : "?";
		}
		for (int j = 0; j < piece.Count; ++j) {
			if (j != 0) {
				text += ' ';
			}
			RMGRoadJoint const & joint = piece.Joints[j];
			text += static_cast<char>('0' + joint.Offset.X);
			text += static_cast<char>('0' + joint.Offset.Y);
			text += static_cast<char>('0' + joint.Side);
		}
		if (text != Expected[i] || piece.TileIndex != 0) {
			std::printf("piece %d: %s, expected %s, tile %d\n", i, text.c_str(), Expected[i], piece.TileIndex);
			++mismatches;
		}
	}
	Check("table: the model's 109 pieces", mismatches == 0);
	// By hand: the first piece is (0, 0) north and (2, 0) north-east.
	Check("table: piece 0", RMG::DirtRoadPieces[0].Count == 2 && Same(RMG::DirtRoadPieces[0].Joints[0], 0, 0, 0)
		&& Same(RMG::DirtRoadPieces[0].Joints[1], 2, 0, 1));
	Check("table: the four empty pieces", RMG::DirtRoadPieces[50].Count == 0 && RMG::DirtRoadPieces[67].Count == 0
		&& RMG::DirtRoadPieces[83].Count == 0 && RMG::DirtRoadPieces[100].Joints == nullptr);
	// The two crossroads.
	Check("table: piece 28", RMG::DirtRoadPieces[28].Count == 4 && Same(RMG::DirtRoadPieces[28].Joints[3], 0, 0, 6));
	Check("table: piece 33", RMG::DirtRoadPieces[33].Count == 4 && Same(RMG::DirtRoadPieces[33].Joints[0], 1, 1, 7));

	// The lists FindRoadPiece draws from: every piece there has the side.
	int bad = 0;
	for (int side = 0; side < 8; ++side) {
		for (int joints = 1; joints <= 4; ++joints) {
			int count = 0;
			int const * const list = RMG::PieceList(side, joints, &count);
			for (int i = 0; i < count; ++i) {
				RMGRoadPiece const & piece = RMG::DirtRoadPieces[list[i]];
				bool has = false;
				for (int j = 0; j < piece.Count; ++j) {
					has = has || piece.Joints[j].Side == side;
				}
				if (!has || piece.Count != joints) {
					++bad;
				}
			}
		}
	}
	Check("lists: each piece has the side and the joints", bad == 0);
	int count = 0;
	int const * list = RMG::PieceList(0, 1, &count);
	Check("lists: side 0, one joint (0x82B534)", count == 3 && list[0] == 95 && list[2] == 97);
	list = RMG::PieceList(7, 4, &count);
	Check("lists: side 7, four joints (0x82B530)", count == 1 && list[0] == 33);
	list = RMG::PieceList(5, 2, &count);
	Check("lists: side 5, two joints", count == 14 && list[0] == 3 && list[13] == 49);
}

} // namespace

int main()
{
	TestConstructors();
	TestTable();
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
