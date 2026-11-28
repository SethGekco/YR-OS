// The start of a building's placement (HouseClass::BeginPlacement) and the
// selected object that acts on a cell or a target
// (ObjectClass::SelectedObjectFor), wave 15b, middle range, on the wave
// 10a world. Expected values by hand from the disassembly; the distances
// are whole (3-4-5 and 9-12-15 triangles) and only compared.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "object/objectclass.h"
#include "runtime/fixes.h"
#include "techno/technoclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <climits>
#include <initializer_list>
#include <vector>

using namespace W10a;

namespace {

// The building being placed: its foundation is an L of three cells (two
// across, two down), its bounds 2 x 2, so the top-left offset is 0.
class Placed : public FakeBuilding
{
public:
	CellStruct * GetFoundationData(bool includeBib) const override
	{
		++Asked;
		LastBib = includeBib;
		return Foundation;
	}
	mutable int Asked = 0;
	mutable bool LastBib = false;
	static inline CellStruct Foundation[120] = {{0, 0}, {1, 0}, {0, 1}, {0x7FFF, 0x7FFF}}; // the 120 cells the copy reads
};

// The factory, standing at the cell (6, 4) (the world is 4 wide: every
// cell of the foundation there is legal).
class Yard : public FakeBuilding
{
public:
	CellStruct * GetMapCoords(CellStruct * result) const override
	{
		*result = CellStruct{6, 4};
		return result;
	}
};

bool Marked(short x, short y)
{
	return (MapClass::Instance.GetCellAt(CellStruct{x, y})->AltFlags
		& static_cast<unsigned>(AltCellFlag::ContainsBuilding)) != 0;
}

void ResetDisplay()
{
	DisplayClass & display = DisplayClass::Instance;
	display.SetActiveFoundation(nullptr);
	display.CurrentFoundation_CenterCell = CellStruct{0, 0};
	display.CurrentBuilding = nullptr;
	display.CurrentBuildingType = nullptr;
	display.CurrentBuildingOwnerArrayIndex = -1;
}

void TestBeginPlacement()
{
	DisplayClass & display = DisplayClass::Instance;
	static HouseTypeClass country;
	static HouseClass player;
	static HouseClass other;
	player.Type = &country;
	player.ArrayIndex = 2;
	other.Type = &country;
	other.ArrayIndex = 5;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	bool const savedArmageddon = Unsorted::ArmageddonMode;
	// The placement cell kept as asked (no search for a free spot).
	Unsorted::ArmageddonMode = true;
	static BuildingTypeClass type;
	static Placed building;
	static Yard yard;
	building.Type = &type;
	ResetDisplay();

	// Refused: another house, a placement under way, no factory, no
	// building. Nothing changes.
	display.PowerToggleMode = true;
	Check("not the player: refused", !other.BeginPlacement(&yard, &building) && display.CurrentBuilding == nullptr
		&& display.PowerToggleMode && building.Asked == 0 && yard.Marks == 0);
	static BuildingTypeClass busy;
	display.CurrentBuildingType = &busy;
	Check("placing already: refused", !player.BeginPlacement(&yard, &building) && display.CurrentBuilding == nullptr
		&& display.CurrentBuildingType == &busy && display.PowerToggleMode);
	display.CurrentBuildingType = nullptr;
	Check("no factory: refused", !player.BeginPlacement(nullptr, &building) && display.CurrentBuilding == nullptr);
	Check("no building: refused", !player.BeginPlacement(&yard, nullptr) && display.CurrentBuildingType == nullptr
		&& display.PowerToggleMode);

	// Placed: the selection dropped, the modes off, the display holds the
	// building, its type and the player's index; the foundation (asked
	// with its bib) centred on the factory's cell and marked on the map;
	// the factory marked changed (in limbo: Mark answers false, no redraw).
	static FakeObject chosen;
	chosen.IsSelected = true;
	ObjectClass::CurrentObjects.AddItem(&chosen);
	display.PlanningMode = true;
	display.PlaceBeaconMode = true;
	display.CurrentSWTypeIndex = 4;
	bool const answer = player.BeginPlacement(&yard, &building);
	Check("placed: true", answer);
	Check("placed: the selection dropped", ObjectClass::CurrentObjects.Count == 0 && !chosen.IsSelected);
	Check("placed: the modes off", !display.PowerToggleMode && !display.PlanningMode && !display.PlaceBeaconMode
		&& !display.RepairMode && !display.SellMode && display.CurrentSWTypeIndex == -1);
	Check("placed: the building, its type, the player's index", display.CurrentBuilding == &building
		&& display.CurrentBuildingType == &type && display.CurrentBuildingOwnerArrayIndex == 2);
	Check("placed: the foundation asked with the bib", building.Asked == 1 && building.LastBib);
	Check("placed: centred on the factory", display.CurrentFoundation_Data != nullptr
		&& display.CurrentFoundation_CenterCell.X == 6 && display.CurrentFoundation_CenterCell.Y == 4
		&& display.CurrentFoundation_TopLeftOffset.X == 0 && display.CurrentFoundation_TopLeftOffset.Y == 0);
	Check("placed: the foundation's cells marked", Marked(6, 4) && Marked(7, 4) && Marked(6, 5) && !Marked(7, 5));
	Check("placed: the factory marked changed", yard.Marks == 1 && yard.LastMark == MarkType::Change);
	// A second start while placing: refused.
	Check("placing: a second start refused", !player.BeginPlacement(&yard, &building) && yard.Marks == 1);

	ResetDisplay();
	Check("(the marks taken back)", !Marked(6, 4) && !Marked(7, 4) && !Marked(6, 5));
	Unsorted::ArmageddonMode = savedArmageddon;
	HouseClass::CurrentPlayer = savedPlayer;
	Retire(building);
	Retire(yard);
	player.Type = nullptr;
	other.Type = nullptr;
}

// A selected techno: armed or not, its two weapons set.
class Candidate : public FakeTechno
{
public:
	explicit Candidate(AbstractType kind = AbstractType::Unit) : FakeTechno(kind)
	{
		AbstractFlags = static_cast<unsigned char>(AbstractFlag::Techno) | static_cast<unsigned char>(AbstractFlag::Object);
	}
	bool IsArmed() const override { return Armed; }
	WeaponStruct * GetWeapon(int index) override { return index == 0 ? &Primary : &Secondary; }
	bool Armed = false;
	WeaponStruct Primary{nullptr, CoordStruct{0, 0, 0}, 0, 0, false};
	WeaponStruct Secondary{nullptr, CoordStruct{0, 0, 0}, 0, 0, false};
};

ObjectClass * Pick(std::initializer_list<ObjectClass *> list, CellStruct const * cell, ObjectClass * target = nullptr)
{
	std::vector<ObjectClass *> items(list);
	LentArray<ObjectClass *> lent(ObjectClass::CurrentObjects, items.data(), static_cast<int>(items.size()));
	return ObjectClass::SelectedObjectFor(cell, target);
}

void TestSelectedObjectFor()
{
	static UnitTypeClass tank; // one turret's worth: no turrets, no gattling
	static WeaponTypeClass gun;
	gun.Damage = 50;
	static WeaponTypeClass dud;
	dud.Damage = 0;
	// Readiness: 0 berserk (or not a techno), 1 under EMP, 2 unarmed, 3 an
	// armed building, 4 armed without damage, 5 armed with damage.
	static FakeObject plain(AbstractType::Unit);
	plain.AbstractFlags = static_cast<unsigned char>(AbstractFlag::Object);
	static Candidate berserk;
	berserk.Berzerk = true;
	berserk.Armed = true;
	static Candidate emp;
	emp.EMPLockRemaining = 10;
	emp.Armed = true;
	static Candidate unarmed;
	static Candidate tower(AbstractType::Building);
	tower.Armed = true;
	static Candidate harmless;
	harmless.Armed = true;
	harmless.TypePtr = &tank;
	harmless.Primary.WeaponType = &dud;
	static Candidate fighter;
	static Candidate second;
	static Candidate third;
	for (Candidate * armed : {&fighter, &second, &third}) {
		armed->Armed = true;
		armed->TypePtr = &tank;
		armed->Primary.WeaponType = &gun;
	}

	Check("nothing selected: null", Pick({}, nullptr) == nullptr);
	CellStruct const cell{2, 3}; // centre (640, 896, 0)
	Check("nothing selected, a cell: null", Pick({}, &cell) == nullptr);

	// Without a cell or a target every distance is the same: the most
	// ready, the first of a rank.
	Check("readiness: armed with damage first", Pick({&plain, &berserk, &emp, &fighter, &unarmed, &tower, &harmless},
		nullptr) == &fighter);
	Check("readiness: armed without damage over a building", Pick({&plain, &berserk, &emp, &unarmed, &tower, &harmless},
		nullptr) == &harmless);
	Check("readiness: an armed building over the unarmed", Pick({&plain, &berserk, &emp, &unarmed, &tower}, nullptr)
		== &tower);
	Check("readiness: the unarmed over EMP", Pick({&emp, &unarmed, &berserk}, nullptr) == &unarmed);
	Check("readiness: EMP over berserk", Pick({&berserk, &emp, &plain}, nullptr) == &emp);
	Check("readiness: berserk and a plain object tie, the first", Pick({&berserk, &plain}, nullptr) == &berserk
		&& Pick({&plain, &berserk}, nullptr) == &plain);
	Check("readiness: a tie of the best, the first", Pick({&second, &fighter}, nullptr) == &second);
	// A null entry counts as not ready; with no place to measure it can
	// stay chosen.
	Check("a null entry first, no cell: kept", Pick({nullptr, &plain}, nullptr) == nullptr);

	// A cell: the nearest of the most ready.
	fighter.Location = CoordStruct{640 + 300, 896 + 400, 0}; // 500
	second.Location = CoordStruct{640 + 60, 896 - 80, 0};    // 100
	third.Location = CoordStruct{640 - 80, 896 + 60, 0};     // 100
	harmless.Location = CoordStruct{640, 896, 0};            // 0
	Check("cell: the nearest of the best", Pick({&fighter, &harmless, &second}, &cell) == &second);
	Check("cell: the nearer first, then the farther", Pick({&second, &fighter}, &cell) == &second);
	Check("cell: an equal distance keeps the first", Pick({&second, &third}, &cell) == &second
		&& Pick({&third, &second}, &cell) == &third);
	Check("cell: readiness before distance", Pick({&harmless, &fighter}, &cell) == &fighter);
	plain.Location = CoordStruct{640, 896, 0};
	if constexpr (Fixes::Enabled) {
		// (The executable asks a null entry for its place.)
		Check("cell: a null entry passed over (fix)", Pick({nullptr, &plain}, &cell) == &plain);
	}

	// A target: measured to its place, height included.
	static FakeObject target(AbstractType::Unit);
	target.Location = CoordStruct{2000, 2000, 0};
	fighter.Location = CoordStruct{2000 + 90, 2000 + 120, 0}; // 150
	second.Location = CoordStruct{2000, 2000, 120};           // 120
	third.Location = CoordStruct{2000 - 120, 2000 - 90, 0};   // 150
	Check("target: the nearest", Pick({&fighter, &second, &third}, nullptr, &target) == &second);
	Check("target: an equal distance keeps the first", Pick({&third, &fighter}, nullptr, &target) == &third);
	// A cell and a target: the cell is measured.
	second.Location = CoordStruct{640 + 60, 896 - 80, 0}; // 100 from the cell
	fighter.Location = CoordStruct{640 + 300, 896 + 400, 0}; // 500
	Check("cell and target: the cell", Pick({&fighter, &second}, &cell, &fighter) == &second);
}

} // namespace

int main()
{
	static World world;
	RulesToTheEnd();
	// VERIFIES 0x4FB840
	TestBeginPlacement();
	// VERIFIES 0x5353D0
	TestSelectedObjectFor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
