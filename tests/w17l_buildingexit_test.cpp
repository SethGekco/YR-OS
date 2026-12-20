// VERIFIES 0x44EFB0
// BuildingClass::FindExitCell (slot 309; wave 17b, lower range), run by its
// qualified name on the wave 10a ground (legal cells: 4 < x + y <= 26 and
// |x - y| < 4). The object leaving answers the cell question (slot 107) from
// a list of busy cells and records each question, so the order of the
// cells tried is seen. Expected values by hand from the disassembly.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "map/mapclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W12n;

namespace {

struct Asked
{
	CellStruct Cell;
	bool Alt;
};

// The object leaving: busy on the cells listed; every question recorded.
template <class Base>
struct LeaverOf : Base
{
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		Questions.push_back(Asked{destination->MapCoords, alt});
		if (facing != FacingType::None || level != -1 || source != nullptr) {
			++OddQuestions;
		}
		for (CellStruct const & cell : Busy) {
			if (cell.X == destination->MapCoords.X && cell.Y == destination->MapCoords.Y) {
				return 1;
			}
		}
		return 0;
	}
	std::vector<CellStruct> Busy;
	mutable std::vector<Asked> Questions;
	mutable int OddQuestions = 0;
};
using Leaver = LeaverOf<FakeUnit>;

// A building whose dock (slot 42) is scripted.
struct Yard : FakeBuilding
{
	CoordStruct * GetDockCoords(CoordStruct * result, TechnoClass * docker) const override
	{
		LastDocker = docker;
		*result = Dock;
		return result;
	}
	CoordStruct Dock{};
	mutable TechnoClass * LastDocker = nullptr;
};

bool Is(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

// The questions were these cells, in order, all with `alt`.
template <class L>
bool AskedFor(L const & leaver, std::initializer_list<CellStruct> cells, bool alt)
{
	if (leaver.Questions.size() != cells.size() || leaver.OddQuestions != 0) {
		return false;
	}
	std::size_t i = 0;
	for (CellStruct const & cell : cells) {
		Asked const & asked = leaver.Questions[i++];
		if (!Is(asked.Cell, cell.X, cell.Y) || asked.Alt != alt) {
			return false;
		}
	}
	return true;
}

void Run()
{
	static BuildingTypeClass type;
	static Yard building;
	building.Type = &type;
	Leaver leaver;
	CellStruct result{};
	CellStruct const none{0, 0};

	auto ready = [&](int x, int y, Foundation shape) {
		building.Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
		type.Shape = shape;
		type.GDIBarracks = false;
		type.NODBarracks = false;
		type.YuriBarracks = false;
		type.Naval = false;
		type.WeaponsFactory = false;
		type.Hospital = false;
		type.FoundationOutside = nullptr;
		leaver.Busy.clear();
		leaver.Questions.clear();
		leaver.OddQuestions = 0;
		result = CellStruct{-1, -1};
	};

	// The barracks' doors (alt), then the foundation's border.
	ready(6, 6, Foundation::_2x2);
	type.GDIBarracks = true;
	building.BuildingClass::FindExitCell(&result, &leaver, none);
	Check("GDI barracks: (1, 2)", Is(result, 7, 8) && AskedFor(leaver, {{7, 8}}, true));
	ready(6, 6, Foundation::_2x2);
	type.NODBarracks = true;
	building.BuildingClass::FindExitCell(&result, &leaver, none);
	Check("Nod barracks: (2, 2)", Is(result, 8, 8) && AskedFor(leaver, {{8, 8}}, true));
	ready(6, 6, Foundation::_2x2);
	type.YuriBarracks = true;
	building.BuildingClass::FindExitCell(&result, &leaver, none);
	Check("Yuri barracks: (2, 1)", Is(result, 8, 7) && AskedFor(leaver, {{8, 7}}, true));
	ready(6, 6, Foundation::_2x2);
	type.GDIBarracks = true;
	type.NODBarracks = true;
	leaver.Busy = {{7, 8}};
	building.BuildingClass::FindExitCell(&result, &leaver, none);
	Check("GDI door busy: the Nod door next", Is(result, 8, 8) && AskedFor(leaver, {{7, 8}, {8, 8}}, true));
	ready(6, 6, Foundation::_2x2);
	type.YuriBarracks = true;
	leaver.Busy = {{8, 7}};
	building.BuildingClass::FindExitCell(&result, &leaver, none);
	Check("Yuri door busy: the border below, from the left", Is(result, 5, 8)
		&& AskedFor(leaver, {{8, 7}, {5, 8}}, true));

	// LIBRARY Delta6 BarracksExitCell= (Phobos 0.5): a soldier leaves an
	// infantry factory by that cell in place of the flags' doors; a vehicle
	// by gamemd's.
	{
		CCINIClass ini;
		std::strcpy(type.ID, "D6EXITBAR");
		ini.WriteString("D6EXITBAR", "BarracksExitCell", "0, 2");
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_Techno_Type(&type, &ini);
		LeaverOf<FakeInfantry> soldier;
		ready(6, 6, Foundation::_2x2);
		type.GDIBarracks = true;
		type.Factory = AbstractType::InfantryType;
		building.BuildingClass::FindExitCell(&result, &soldier, none);
		Check("delta6 BarracksExitCell=0,2: a soldier by (0, 2)", Is(result, 6, 8) && AskedFor(soldier, {{6, 8}}, true));
		building.BuildingClass::FindExitCell(&result, &leaver, none);
		Check("delta6 BarracksExitCell=: a vehicle by the GDI door", Is(result, 7, 8) && AskedFor(leaver, {{7, 8}}, true));
		soldier.Busy = {{6, 8}};
		soldier.Questions.clear();
		building.BuildingClass::FindExitCell(&result, &soldier, none);
		Check("delta6 its cell busy: not the GDI door, the border", Is(result, 5, 8)
			&& AskedFor(soldier, {{6, 8}, {5, 8}}, true));
		type.Factory = AbstractType::None;
		soldier.Questions.clear();
		ready(6, 6, Foundation::_2x2);
		type.GDIBarracks = true;
		building.BuildingClass::FindExitCell(&result, &soldier, none);
		Check("delta6 not an infantry factory: the GDI door", Is(result, 7, 8));
		Library::Clear();
	}

	// A naval weapons factory: around its dock (10, 8), not alt.
	ready(6, 6, Foundation::_2x2);
	type.Naval = true;
	type.WeaponsFactory = true;
	building.Dock = CoordStruct{10 * 256 + 200, 8 * 256 + 10, 0};
	leaver.Busy = {{11, 9}, {11, 8}};
	building.BuildingClass::FindExitCell(&result, &leaver, none);
	Check("naval yard: (1, 1), (1, 0), (0, 1) from the dock", Is(result, 10, 9)
		&& AskedFor(leaver, {{11, 9}, {11, 8}, {10, 9}}, false) && building.LastDocker == &leaver);
	ready(6, 6, Foundation::_2x2);
	type.Naval = true;
	building.LastDocker = nullptr;
	building.BuildingClass::FindExitCell(&result, &leaver, none);
	Check("naval, no weapons factory: no dock", building.LastDocker == nullptr && Is(result, 5, 8));

	// The preferred cell (not alt), unless it is the zero cell or not legal.
	ready(6, 6, Foundation::_2x2);
	building.BuildingClass::FindExitCell(&result, &leaver, CellStruct{9, 7});
	Check("preferred: taken", Is(result, 9, 7) && AskedFor(leaver, {{9, 7}}, false));
	ready(6, 6, Foundation::_2x2);
	building.BuildingClass::FindExitCell(&result, &leaver, CellStruct{2, 9});
	Check("preferred not legal: not asked", Is(result, 5, 8) && leaver.Questions.size() == 1
		&& Is(leaver.Questions[0].Cell, 5, 8));

	// FoundationOutside, in order, not alt; a Hospital walks the border.
	static CellStruct outside[] = {{-1, 0}, {2, 1}, {0x7FFF, 0x7FFF}};
	ready(6, 6, Foundation::_2x2);
	type.FoundationOutside = outside;
	leaver.Busy = {{5, 6}};
	building.BuildingClass::FindExitCell(&result, &leaver, none);
	Check("outside cells: the second", Is(result, 8, 7) && AskedFor(leaver, {{5, 6}, {8, 7}}, false));
	ready(6, 6, Foundation::_2x2);
	type.FoundationOutside = outside;
	leaver.Busy = {{5, 6}, {8, 7}};
	building.BuildingClass::FindExitCell(&result, &leaver, none);
	Check("outside cells all busy: none, the border not walked", Is(result, 0, 0) && leaver.Questions.size() == 2);
	ready(6, 6, Foundation::_2x2);
	type.FoundationOutside = outside;
	type.Hospital = true;
	building.BuildingClass::FindExitCell(&result, &leaver, none);
	Check("a hospital: the border", Is(result, 5, 8) && AskedFor(leaver, {{5, 8}}, true));

	// The border all busy: below and above from one left to one right,
	// then right and left from one above to one below; none.
	ready(6, 6, Foundation::_2x2);
	for (int y = 4; y < 10; ++y) {
		for (int x = 4; x < 10; ++x) {
			leaver.Busy.push_back(CellStruct{static_cast<short>(x), static_cast<short>(y)});
		}
	}
	building.BuildingClass::FindExitCell(&result, &leaver, none);
	Check("border: the whole ring in order, then none", Is(result, 0, 0)
		&& AskedFor(leaver, {{5, 8}, {5, 5}, {6, 8}, {6, 5}, {7, 8}, {7, 5}, {8, 8}, {8, 5},
			{8, 5}, {5, 5}, {8, 6}, {5, 6}, {8, 7}, {5, 7}, {8, 8}, {5, 8}}, true));

	// Cells that are not legal are not asked: around (8, 5), one cell,
	// (8, 4), (9, 4) and (9, 5) are not.
	ready(8, 5, Foundation::_1x1);
	leaver.Busy = {{7, 6}, {7, 4}, {8, 6}, {9, 6}, {7, 5}};
	building.BuildingClass::FindExitCell(&result, &leaver, none);
	Check("border: the illegal cells skipped", Is(result, 0, 0)
		&& AskedFor(leaver, {{7, 6}, {7, 4}, {8, 6}, {9, 6}, {7, 4}, {7, 5}, {9, 6}, {7, 6}}, true));
}

} // namespace

int main()
{
	RulesToTheEnd(); // the types die announcing themselves to the rules
	static World w;
	Run();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
