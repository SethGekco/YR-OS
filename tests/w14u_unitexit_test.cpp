// UnitClass slot 193 (wave 14b, upper range): the neighbouring cell a
// vehicle picks, scored per direction. Expected values by hand from the
// disassembly of 0x740B60: 128 for a usable neighbour, -128 otherwise,
// less |direction - preferred| as signed bytes of 256 (direction i is
// 32 i: 0, 32, 64, 96, -128, -96, -64, -32), less 100 more for direction 4;
// the best above zero gives the cell and the direction back ({4, 5, 6, 7,
// 0, 1, 2, 3}), else the empty cell and 4; a train answers its body's
// facing of 8. The preferred direction: toward the object (east, raw
// 0x3FFF: 64; south-east, 0x5FFF: 96) or the reverse of the body's facing
// (raw + 0x7FFF: from 0, -128; from 0x5000, -48).
// VERIFIES 0x740B60
#include "w12n_common.h"

#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "unittype/unittypeclass.h"

#include <vector>

using namespace W12n;

namespace {

struct Asked
{
	CellClass * Destination;
	int Facing;
	int Level;
	CellClass * Source;
	bool Alt;
};

// A vehicle whose cell question (slot 107) answers from Answers by facing,
// each question recorded.
struct Blocker : FakeUnit
{
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		int const i = static_cast<int>(facing);
		Questions.push_back(Asked{destination, i, level, source, alt});
		return i >= 0 && i < 8 ? Answers[i] : 0;
	}
	int Answers[8] = {};
	mutable std::vector<Asked> Questions;
};

CellClass & At(int x, int y)
{
	return *MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
}

CellStruct Next(int i)
{
	CellStruct const offset = Unsorted::AdjacentCell[i];
	return CellStruct{static_cast<short>(5 + offset.X), static_cast<short>(5 + offset.Y)};
}

bool Same(CellStruct const & a, CellStruct const & b)
{
	return a.X == b.X && a.Y == b.Y;
}

void SetFacing(UnitClass & unit, unsigned short raw)
{
	DirStruct facing{};
	facing.Raw = raw;
	unit.PrimaryFacing.SetCurrent(facing);
}

} // namespace

int main()
{
	new World; // never freed, as the other tests on this world
	GroundType::Data const savedClear = GroundType::Array[static_cast<int>(LandType::Clear)];
	GroundType::Data const savedRock = GroundType::Array[static_cast<int>(LandType::Rock)];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = 1.0f;
	GroundType::Array[static_cast<int>(LandType::Rock)].Cost[0] = 0.0f;

	static HouseClass house;
	static HouseClass enemy;
	house.ArrayIndex = 0;
	enemy.ArrayIndex = 1;
	static UnitTypeClass type;
	FakeUnit unit;
	unit.Type = &type;
	unit.Owner = &house;
	Place(unit, Centre(5, 5));
	SetFacing(unit, 0);
	CellStruct cell{-9, -9};

	// No object, every neighbour usable; preferred -128: scores 0, -32,
	// -64, -96, 28, 96, 64, 32. Direction 5 wins: back 1.
	Check("no object: direction 5", unit.vt_entry_304(nullptr, &cell) == 1 && Same(cell, Next(5)));
	// A vehicle's mark on 5 (-160): direction 6 (64), back 2.
	At(Next(5).X, Next(5).Y).OccupationFlags = 0x20;
	Check("vehicle mark: direction 6", unit.vt_entry_304(nullptr, &cell) == 2 && Same(cell, Next(6)));
	// Rock (no foot speed) on 6: direction 7 (32), back 3.
	At(Next(6).X, Next(6).Y).Land = LandType::Rock;
	Check("impassable: direction 7", unit.vt_entry_304(nullptr, &cell) == 3 && Same(cell, Next(7)));
	// All five infantry spots on 7: direction 4 (28), back 0.
	At(Next(7).X, Next(7).Y).OccupationFlags = 0x1F;
	Check("infantry spots full: direction 4", unit.vt_entry_304(nullptr, &cell) == 0 && Same(cell, Next(4)));
	// Four spots only do not block.
	At(Next(7).X, Next(7).Y).OccupationFlags = 0x0F;
	Check("four spots: direction 7 again", unit.vt_entry_304(nullptr, &cell) == 3 && Same(cell, Next(7)));
	At(Next(7).X, Next(7).Y).OccupationFlags = 0x1F;
	// An enemy vehicle in 4: the best left is direction 0 at 0, not above
	// zero: the empty cell and 4.
	FakeUnit stranger;
	stranger.Type = &type;
	stranger.Owner = &enemy;
	Place(stranger, Centre(Next(4).X, Next(4).Y));
	At(Next(4).X, Next(4).Y).FirstObject = &stranger;
	Check("enemy in the cell: none", unit.vt_entry_304(nullptr, &cell) == 4 && Same(cell, CellStruct{0, 0}));
	// An ally there does not block.
	stranger.Owner = &house;
	Check("ally in the cell: direction 4", unit.vt_entry_304(nullptr, &cell) == 0 && Same(cell, Next(4)));
	At(Next(4).X, Next(4).Y).FirstObject = nullptr;
	for (int i = 0; i < 8; ++i) {
		At(Next(i).X, Next(i).Y).OccupationFlags = 0;
		At(Next(i).X, Next(i).Y).Land = LandType::Clear;
	}

	// A train answers its body's facing of 8 ((0x5000 >> 12) + 1) >> 1 =
	// 3; the cell is still chosen (preferred -48: direction 6 at 112, 7
	// ties and does not replace it).
	type.IsTrain = true;
	SetFacing(unit, 0x5000);
	Check("train: its facing", unit.vt_entry_304(nullptr, &cell) == 3 && Same(cell, Next(6)));
	type.IsTrain = false;
	SetFacing(unit, 0);

	// An object to the east, never blocked: preferred 64; scores 64, 96,
	// 128, 96, -164, -32, 0, 32: direction 2, back 6. Each neighbour is
	// asked of the object with this unit's level, no source and alt set.
	Blocker blocker;
	blocker.Type = &type;
	blocker.Owner = &house;
	Place(blocker, Centre(6, 5));
	Check("object east, free: direction 2", unit.vt_entry_304(&blocker, &cell) == 6 && Same(cell, Next(2)));
	bool asked = blocker.Questions.size() == 8;
	for (std::size_t i = 0; asked && i < 8; ++i) {
		Asked const & q = blocker.Questions[i];
		asked = q.Destination == &At(Next(static_cast<int>(i)).X, Next(static_cast<int>(i)).Y)
			&& q.Facing == static_cast<int>(i) && q.Level == 0 && q.Source == nullptr && q.Alt;
	}
	Check("object: each neighbour asked", asked);
	// Every neighbour blocked: only the object's own cell (6, 5) counts as
	// usable: direction 2 still.
	for (int & answer : blocker.Answers) {
		answer = 7;
	}
	Check("object east, blocked: its own cell", unit.vt_entry_304(&blocker, &cell) == 6 && Same(cell, Next(2)));
	// On a bridge the level asked is 4 more.
	unit.OnBridge = true;
	blocker.Questions.clear();
	unit.vt_entry_304(&blocker, &cell);
	Check("on a bridge: level 4", blocker.Questions.size() == 8 && blocker.Questions[0].Level == 4);
	unit.OnBridge = false;
	// The object further away (south-east, preferred 96), every neighbour
	// blocked: nothing scores above zero.
	Place(blocker, Centre(8, 8));
	Check("object away, all blocked: none", unit.vt_entry_304(&blocker, &cell) == 4 && Same(cell, CellStruct{0, 0}));
	// Free again: scores 128 - |32 i - 96| (direction 4: 128 - 224 - 100):
	// direction 3, back 7.
	for (int & answer : blocker.Answers) {
		answer = 0;
	}
	Check("object south-east, free: direction 3", unit.vt_entry_304(&blocker, &cell) == 7 && Same(cell, Next(3)));

	GroundType::Array[static_cast<int>(LandType::Clear)] = savedClear;
	GroundType::Array[static_cast<int>(LandType::Rock)] = savedRock;
	unit.Owner = nullptr;
	stranger.Owner = nullptr;
	blocker.Owner = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
