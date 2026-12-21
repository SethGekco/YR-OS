// VERIFIES 0x4CC310 (TrajectoryHelper::FindFirstImpenetrableObstacle)
// VERIFIES 0x6F70E0 (TechnoClass::GetElevationRangeBonus, named by behavior)
// VERIFIES 0x6F6F60 (TechnoClass::GetElevationReachBonus, named by behavior)
// VERIFIES 0x6F7220 (TechnoClass::InRange, named by behavior)
// VERIFIES 0x6F77B0 (TechnoClass::IsCloseEnough, slot 234)
// VERIFIES 0x41BFC0 (TechnoClass::GetOccupyRangeBonus, slot 257)
// Whether a weapon reaches its target. Expected values are worked out by
// hand from the disassembly. Distances go through the game's own square
// root (0x4CAC40, an approximation pinned elsewhere), so the cases keep
// clear of every boundary by more than its error; where a root is the
// result itself the test asks that function for the root of the
// hand-computed sum. The fakes answer slot 234 with a recorded value, so
// the body is called by its qualified name.
#include "fakes.h"
#include <cstring>
#include "w12a_typerules.h"

#include "bullettype/bullettypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/game.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "trajectory/trajectoryhelper.h"
#include "types/warheadtypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

struct TechnoArrayGuard
{
	int Count = TechnoClass::Array.Count;
	~TechnoArrayGuard()
	{
		while (TechnoClass::Array.Count > Count) {
			TechnoClass::Array.RemoveItem(TechnoClass::Array.Count - 1);
		}
	}
};

struct World
{
	World()
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
	HouseClass House;
};

World & TheWorld()
{
	static World world;
	return world;
}

// A 512 x 512 map with flat cells where the test asks for them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(256)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
		MapClass::InvalidCell = CellClass{};
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
		MapClass::InvalidCell = CellClass{};
	}
	CellClass & At(int x, int y)
	{
		CellClass *& slot = Cells[static_cast<std::size_t>(y * 0x200 + x)];
		if (slot == nullptr) {
			slot = &Storage[static_cast<std::size_t>(Used++)];
			slot->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
			slot->IsoTileTypeIndex = 0xFFFF;
		}
		return *slot;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
};

CoordStruct Centre(int x, int y, int z = 0)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, z};
}

// A techno whose state the test sets.
struct Shooter : FakeTechno
{
	bool IsOnFloor() const override { return OnFloor; }
	bool IsInAir() const override { return InAir; }
	bool CanOccupyFire() const override { return Garrisoned; }
	int GetOccupyRangeBonus() const override { return OccupyBonus; }
	WeaponStruct * GetWeapon(int index) override
	{
		LastWeaponIndex = index;
		return Slot;
	}
	bool OnFloor = true;
	bool InAir = false;
	bool Garrisoned = false;
	int OccupyBonus = 0;
	WeaponStruct * Slot = nullptr;
	int LastWeaponIndex = -99;
};

// A target that is no techno.
struct Mark : FakeObject
{
	Mark() : FakeObject(AbstractType::Terrain) {}
	bool IsOnFloor() const override { return OnFloor; }
	bool IsInAir() const override { return InAir; }
	bool OnFloor = true;
	bool InAir = false;
};

struct BuildingMark : FakeBuilding
{
	bool IsOnFloor() const override { return true; }
	bool IsInAir() const override { return false; }
};

void TestObstacle()
{
	World & world = TheWorld();
	Board board;
	// Three overlay types; the third is a wall. Index 2 is one of the
	// three indexes ConnectsToOverlay(-1, -1) knows as wall pieces.
	static OverlayTypeClass overlays[3];
	int const overlayCount = OverlayTypeClass::Array.Count;
	OverlayTypeClass::Array.Clear();
	for (OverlayTypeClass & overlay : overlays) {
		OverlayTypeClass::Array.AddItem(&overlay);
	}
	overlays[0].Wall = true;
	overlays[2].Wall = true;
	HouseClass * houses[1] = {&world.House};
	HouseClass ** const oldHouses = HouseClass::ArrayItems;
	int const oldHouseCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 1;
	world.House.ArrayIndex = 0;
	world.Rules.AlliedWallTransparency = false;

	for (int x = 10; x <= 20; ++x) {
		board.At(x, 10).OverlayTypeIndex = -1;
	}
	CellClass & wall = board.At(15, 10);
	wall.WallOwnerIndex = -1;
	static BulletTypeClass shell;
	static WarheadTypeClass warhead;
	static WeaponTypeClass weapon;
	weapon.Projectile = &shell;
	weapon.Warhead = &warhead;
	shell.SubjectToWalls = true;
	CoordStruct const start = Centre(10, 10);
	CoordStruct const end = Centre(20, 10);

	Check("obstacle: nothing in the way",
		TrajectoryHelper::FindFirstImpenetrableObstacle(start, end, &weapon, &world.House) == nullptr);
	wall.OverlayTypeIndex = 2;
	Check("obstacle: a wall stops the shot",
		TrajectoryHelper::FindFirstImpenetrableObstacle(start, end, &weapon, &world.House) == &wall);
	warhead.Wall = true;
	Check("obstacle: not a warhead that destroys walls",
		TrajectoryHelper::FindFirstImpenetrableObstacle(start, end, &weapon, &world.House) == nullptr);
	// A wall overlay that is not one of the three wall pieces stays an
	// obstacle for it.
	wall.OverlayTypeIndex = 0;
	Check("obstacle: a wall of another index stops it all the same",
		TrajectoryHelper::FindFirstImpenetrableObstacle(start, end, &weapon, &world.House) == &wall);
	warhead.Wall = false;
	shell.SubjectToWalls = false;
	Check("obstacle: a projectile walls do not stop",
		TrajectoryHelper::FindFirstImpenetrableObstacle(start, end, &weapon, &world.House) == nullptr);

	OverlayTypeClass::Array.Clear();
	(void)overlayCount;
	HouseClass::ArrayItems = oldHouses;
	HouseClass::ArrayCount = oldHouseCount;
}

void TestElevation()
{
	World & world = TheWorld();
	Board board;
	TechnoArrayGuard guard;
	static Shooter shooter;
	static Mark mark;
	CheckIs("the level height this code computes", InitialValues::g_b0eb34, 104);
	CheckIs("the bridge height", InitialValues::g_b0eb24, 416);

	board.At(10, 10).Level = 4;
	board.At(14, 10).Level = 0;
	shooter.Location = Centre(10, 10);
	mark.Location = Centre(14, 10);
	world.Rules.ElevationIncrement = 2;
	world.Rules.ElevationIncrementBonus = 1.5;
	world.Rules.ElevationBonusCap = 5.0;

	// Four levels up: two increments, 3.0 cells.
	CheckIs("elevation: 3 cells", shooter.GetElevationRangeBonus(&mark), 768);
	// The slant: 768 flat and 4 * 104 up.
	CheckIs("elevation: slant", shooter.GetElevationReachBonus(&mark),
		FPU::Ftol(Math::sqrt(768.0 * 768.0 + 416.0 * 416.0)));
	Check("elevation: slant is about 873", shooter.GetElevationReachBonus(&mark) >= 872
		&& shooter.GetElevationReachBonus(&mark) <= 874);
	// Five levels: still two increments.
	board.At(10, 10).Level = 5;
	CheckIs("elevation: a started increment does not count", shooter.GetElevationRangeBonus(&mark), 768);
	CheckIs("elevation: the slant grows with the height", shooter.GetElevationReachBonus(&mark),
		FPU::Ftol(Math::sqrt(768.0 * 768.0 + 520.0 * 520.0)));
	// The cap; a bonus of exactly the cap is the cap.
	world.Rules.ElevationBonusCap = 2.0;
	CheckIs("elevation: capped at 2 cells", shooter.GetElevationRangeBonus(&mark), 512);
	world.Rules.ElevationBonusCap = 3.0;
	CheckIs("elevation: at the cap", shooter.GetElevationRangeBonus(&mark), 768);
	// A fraction is cut: 2 increments of 1.3 are 2.6, 2 cells.
	world.Rules.ElevationIncrementBonus = 1.3;
	CheckIs("elevation: whole cells", shooter.GetElevationRangeBonus(&mark), 512);
	world.Rules.ElevationIncrementBonus = 1.5;
	world.Rules.ElevationBonusCap = 5.0;
	// Flag 0x80 on a cell counts as four levels more.
	board.At(10, 10).Level = 0;
	board.At(10, 10).Flags = 0x80;
	CheckIs("elevation: a raised cell", shooter.GetElevationRangeBonus(&mark), 768);
	board.At(10, 10).Flags = 0;
	// Lower or level: nothing.
	board.At(14, 10).Level = 6;
	CheckIs("elevation: from below", shooter.GetElevationRangeBonus(&mark), 0);
	CheckIs("elevation: slant from below", shooter.GetElevationReachBonus(&mark), 0);
	board.At(14, 10).Level = 0;
	board.At(10, 10).Level = 4;
	// Both must stand on the ground.
	shooter.OnFloor = false;
	CheckIs("elevation: the firer off the ground", shooter.GetElevationRangeBonus(&mark), 0);
	CheckIs("elevation: slant, the firer off the ground", shooter.GetElevationReachBonus(&mark), 0);
	shooter.OnFloor = true;
	mark.OnFloor = false;
	CheckIs("elevation: the target off the ground", shooter.GetElevationRangeBonus(&mark), 0);
	CheckIs("elevation: slant, the target off the ground", shooter.GetElevationReachBonus(&mark), 0);
	mark.OnFloor = true;
	world.Rules.ElevationIncrement = 0;
	CheckIs("elevation: no increment, no bonus", shooter.GetElevationRangeBonus(&mark), 0);
	world.Rules.ElevationIncrement = 2;
	board.At(10, 10).Level = 0;
}

void TestInRange()
{
	World & world = TheWorld();
	Board board;
	TechnoArrayGuard guard;
	static Shooter shooter;
	static Mark mark;
	static UnitTypeClass type;
	static BulletTypeClass shell;
	static WarheadTypeClass warhead;
	static WeaponTypeClass weapon;
	weapon.Projectile = &shell;
	weapon.Warhead = &warhead;
	weapon.Range = 1280;
	shooter.TypePtr = &type;
	shooter.Owner = &world.House;
	for (int x = 8; x <= 24; ++x) {
		board.At(x, 10);
	}
	CoordStruct const from = Centre(10, 10);
	auto place = [&](int distance, int height = 0) {
		mark.Location = CoordStruct{from.X + distance, from.Y, height};
	};

	Check("slot 257: a techno adds nothing to a garrison's range", shooter.TechnoClass::GetOccupyRangeBonus() == 0);

	place(1200);
	Check("in range: 1200 of 1280", shooter.InRange(&from, &mark, &weapon));
	Check("in range: no target", !shooter.InRange(&from, nullptr, &weapon));
	Check("in range: no weapon", !shooter.InRange(&from, &mark, nullptr));
	place(1400);
	Check("in range: 1400 of 1280", !shooter.InRange(&from, &mark, &weapon));
	weapon.Range = -512;
	place(30000);
	Check("in range: a range of -512 reaches everything", shooter.InRange(&from, &mark, &weapon));
	weapon.Range = 1280;

	// A target on the ground is aimed at the ground under it: its own
	// height does not count; off the ground it does.
	place(1200, 3000);
	Check("in range: a grounded target's height is the ground's", shooter.InRange(&from, &mark, &weapon));
	mark.OnFloor = false;
	Check("in range: a target off the ground is where it is", !shooter.InRange(&from, &mark, &weapon));
	place(1000, 500); // 1118 away
	Check("in range: three dimensions", shooter.InRange(&from, &mark, &weapon));
	place(1000, 1000); // 1414
	Check("in range: three dimensions, too far", !shooter.InRange(&from, &mark, &weapon));

	// A flying target: the type's AirRangeBonus.
	type.AirRangeBonus = 512;
	place(1400);
	Check("in range: the air bonus is for flying targets", !shooter.InRange(&from, &mark, &weapon));
	mark.InAir = true;
	Check("in range: 1400 of 1280 + 512", shooter.InRange(&from, &mark, &weapon));
	place(1900);
	Check("in range: 1900 of 1792", !shooter.InRange(&from, &mark, &weapon));
	mark.InAir = false;
	mark.OnFloor = true;
	type.AirRangeBonus = 0;

	// A garrison: (slot 257 + OccupyWeaponRange) cells instead.
	world.Rules.OccupyWeaponRange = 2;
	shooter.Garrisoned = true;
	shooter.OccupyBonus = 1;
	place(1200);
	Check("in range: a garrison's 3 cells, 1200", !shooter.InRange(&from, &mark, &weapon));
	place(700);
	Check("in range: a garrison's 3 cells, 700", shooter.InRange(&from, &mark, &weapon));
	weapon.Range = 256;
	Check("in range: the weapon's own range is replaced", shooter.InRange(&from, &mark, &weapon));
	weapon.Range = 1280;
	shooter.Garrisoned = false;

	// In a bunker (not for a building) and in an open-topped transport.
	world.Rules.BunkerWeaponRangeBonus = 1;
	world.Rules.OpenToppedRangeBonus = 2;
	static FakeTechno bunker;
	place(1400);
	shooter.BunkerLinkedItem = &bunker;
	Check("in range: 1400 of 1280 + 256 in a bunker", shooter.InRange(&from, &mark, &weapon));
	shooter.Kind = AbstractType::Building;
	Check("in range: the bunker itself gets no bonus", !shooter.InRange(&from, &mark, &weapon));
	shooter.Kind = AbstractType::Unit;
	shooter.BunkerLinkedItem = nullptr;
	place(1700);
	shooter.InOpenToppedTransport = true;
	Check("in range: 1700 of 1280 + 512 in an open-topped transport", shooter.InRange(&from, &mark, &weapon));
	shooter.InOpenToppedTransport = false;
	Check("in range: 1700 without it", !shooter.InRange(&from, &mark, &weapon));

	// The minimum range.
	weapon.MinimumRange = 512;
	place(300);
	Check("in range: nearer than the minimum", !shooter.InRange(&from, &mark, &weapon));
	place(700);
	Check("in range: beyond the minimum", shooter.InRange(&from, &mark, &weapon));
	weapon.MinimumRange = 0;

	// Higher ground, for a projectile subject to elevation: four levels,
	// two increments of 1.5 cells: about 873 leptons more.
	world.Rules.ElevationIncrement = 2;
	world.Rules.ElevationIncrementBonus = 1.5;
	world.Rules.ElevationBonusCap = 5.0;
	board.At(10, 10).Level = 4;
	shooter.Location = from;
	place(2000);
	Check("in range: elevation needs the projectile's flag", !shooter.InRange(&from, &mark, &weapon));
	shell.SubjectToElevation = true;
	Check("in range: 2000 of 1280 + 873", shooter.InRange(&from, &mark, &weapon));
	place(2300);
	Check("in range: 2300 of 2153", !shooter.InRange(&from, &mark, &weapon));
	shell.SubjectToElevation = false;
	board.At(10, 10).Level = 0;

	// A building is reached sooner: a quarter cell for each cell of its
	// foundation's height and width (the type's two answers).
	{
		static BuildingTypeClass buildingType;
		static BuildingMark building;
		building.Type = &buildingType;
		int const extra = (buildingType.GetFoundationHeight(false) + buildingType.GetFoundationWidth()) * 64;
		Check("in range: a foundation has a size", extra >= 128);
		building.Location = CoordStruct{from.X + 1280 + extra - 40, from.Y, 0};
		Check("in range: a building within the widened range", shooter.InRange(&from, &building, &weapon));
		building.Location = CoordStruct{from.X + 1280 + extra + 60, from.Y, 0};
		Check("in range: a building beyond it", !shooter.InRange(&from, &building, &weapon));
	}

	// From under a bridge: the firer's cell is a bridge head and the
	// firer below the bridge (416 above the ground); a target at the
	// bridge's height or above is out, one below is not.
	board.At(10, 10).Flags = 0x100;
	mark.OnFloor = false;
	place(600, 500);
	Check("in range: from under a bridge, a target above it", !shooter.InRange(&from, &mark, &weapon));
	place(600, 300);
	Check("in range: from under a bridge, a target below it", shooter.InRange(&from, &mark, &weapon));
	CoordStruct const onBridge{from.X, from.Y, 416};
	place(600, 500);
	Check("in range: from the bridge", shooter.InRange(&onBridge, &mark, &weapon));
	board.At(10, 10).Flags = 0;
	// A grounded target on a bridge head is aimed at the bridge.
	mark.OnFloor = true;
	place(1024, 0); // cell (14, 10)
	board.At(14, 10).Flags = 0x100;
	weapon.Range = 1060;
	Check("in range: a target on a bridge head is 416 higher (1105 away)", !shooter.InRange(&from, &mark, &weapon));
	board.At(14, 10).Flags = 0;
	Check("in range: on plain ground 1024 away", shooter.InRange(&from, &mark, &weapon));
	weapon.Range = 1280;

	// Something impenetrable in the way.
	{
		static OverlayTypeClass wallType;
		OverlayTypeClass::Array.Clear();
		OverlayTypeClass::Array.AddItem(&wallType);
		wallType.Wall = true;
		HouseClass * houses[1] = {&world.House};
		HouseClass ** const oldHouses = HouseClass::ArrayItems;
		int const oldHouseCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = houses;
		HouseClass::ArrayCount = 1;
		world.House.ArrayIndex = 0;
		for (int x = 8; x <= 24; ++x) {
			board.At(x, 10).OverlayTypeIndex = -1;
		}
		board.At(12, 10).OverlayTypeIndex = 0;
		board.At(12, 10).WallOwnerIndex = -1;
		place(1024);
		Check("in range: a wall does not stop this projectile", shooter.InRange(&from, &mark, &weapon));
		shell.SubjectToWalls = true;
		Check("in range: a wall in the way", !shooter.InRange(&from, &mark, &weapon));
		shell.SubjectToWalls = false;
		board.At(12, 10).OverlayTypeIndex = -1;
		OverlayTypeClass::Array.Clear();
		HouseClass::ArrayItems = oldHouses;
		HouseClass::ArrayCount = oldHouseCount;
	}

	// An arcing projectile: measured flat, and the throw must get there.
	// The speed is the one for the full range (the root of range *
	// gravity * 1.2), which carries 0.6 of the range (768) straight up.
	shell.Arcing = true;
	world.Rules.Gravity = 6;
	mark.OnFloor = false;
	place(1200, -2000);
	Check("arcing: flat distance, a target far below", shooter.InRange(&from, &mark, &weapon));
	place(1400, 0);
	Check("arcing: beyond the range", !shooter.InRange(&from, &mark, &weapon));
	place(100, 700);
	Check("arcing: 700 up is within the throw", shooter.InRange(&from, &mark, &weapon));
	place(100, 850);
	Check("arcing: 850 up is not", !shooter.InRange(&from, &mark, &weapon));
	shell.Arcing = false;
	Check("arcing: a straight shot reaches 856 away", shooter.InRange(&from, &mark, &weapon));
	shell.Arcing = true;
	// The flat elevation bonus (768) widens the range and the throw.
	world.Rules.ElevationIncrement = 2;
	board.At(10, 10).Level = 4;
	mark.OnFloor = true;
	place(1900, 0);
	Check("arcing: elevation needs the flag", !shooter.InRange(&from, &mark, &weapon));
	shell.SubjectToElevation = true;
	Check("arcing: 1900 of 1280 + 768", shooter.InRange(&from, &mark, &weapon));
	place(2150, 0);
	Check("arcing: the slant bonus (873) is not used: 2150 of 2048", !shooter.InRange(&from, &mark, &weapon));
	shell.SubjectToElevation = false;
	board.At(10, 10).Level = 0;
	// A target on a bridge head three levels (312) or more above is out.
	mark.OnFloor = true;
	place(1024, 0);
	board.At(14, 10).Flags = 0x100;
	CoordStruct const low{from.X, from.Y, 100}; // the bridge is 316 above
	CoordStruct const high{from.X, from.Y, 110}; // 306 above
	Check("arcing: a bridge three levels up", !shooter.InRange(&low, &mark, &weapon));
	Check("arcing: a bridge less than three levels up", shooter.InRange(&high, &mark, &weapon));
	board.At(14, 10).Flags = 0;
	// The floater's gravity instead of the rule's.
	shell.Floater = true;
	place(100, 0);
	mark.OnFloor = true;
	Check("arcing: a floater on level ground", shooter.InRange(&from, &mark, &weapon));
	shell.Floater = false;
	shell.Arcing = false;
	world.Rules.Gravity = 0;
}

void TestCloseEnough()
{
	World & world = TheWorld();
	Board board;
	TechnoArrayGuard guard;
	static Shooter shooter;
	static Mark mark;
	static UnitTypeClass type;
	static BulletTypeClass shell;
	static WarheadTypeClass warhead;
	static WeaponTypeClass weapon;
	static WeaponStruct slot;
	weapon.Projectile = &shell;
	weapon.Warhead = &warhead;
	weapon.Range = 1024;
	slot.WeaponType = &weapon;
	shooter.TypePtr = &type;
	shooter.Owner = &world.House;
	shooter.Slot = &slot;
	for (int x = 8; x <= 24; ++x) {
		board.At(x, 10);
	}
	CoordStruct const centre = Centre(10, 10);

	Check("close enough: no target", shooter.TechnoClass::IsCloseEnough(nullptr, 1));
	shooter.Location = centre;
	mark.Location = CoordStruct{centre.X + 900, centre.Y, 0};
	Check("close enough: 900 of 1024", shooter.TechnoClass::IsCloseEnough(&mark, 1));
	CheckIs("close enough: the weapon slot asked", shooter.LastWeaponIndex, 1);
	mark.Location = CoordStruct{centre.X + 1150, centre.Y, 0};
	Check("close enough: 1150 of 1024", !shooter.TechnoClass::IsCloseEnough(&mark, 0));
	CheckIs("close enough: the other slot", shooter.LastWeaponIndex, 0);
	// No weapon in the slot: not close enough.
	shooter.Slot = nullptr;
	mark.Location = CoordStruct{centre.X + 100, centre.Y, 0};
	Check("close enough: an empty slot", !shooter.TechnoClass::IsCloseEnough(&mark, 0));
	static WeaponStruct emptySlot;
	emptySlot.WeaponType = nullptr;
	shooter.Slot = &emptySlot;
	Check("close enough: a slot without a weapon", !shooter.TechnoClass::IsCloseEnough(&mark, 0));
	shooter.Slot = &slot;

	// Measured from where the object is; with CellRangefinding from the
	// middle of its cell: the firer 120 leptons east of the middle, the
	// target 1100 from the middle (980 from the firer).
	shooter.Location = CoordStruct{centre.X + 120, centre.Y, 0};
	mark.Location = CoordStruct{centre.X + 1100, centre.Y, 0};
	Check("close enough: 980 from the firer", shooter.TechnoClass::IsCloseEnough(&mark, 0));
	weapon.CellRangefinding = true;
	Check("close enough: 1100 from the cell's middle", !shooter.TechnoClass::IsCloseEnough(&mark, 0));
	// On a bridge the middle is 416 higher: 960 away becomes 1046.
	mark.Location = CoordStruct{centre.X + 960, centre.Y, 0};
	Check("close enough: 960 from the middle", shooter.TechnoClass::IsCloseEnough(&mark, 0));
	shooter.OnBridge = true;
	Check("close enough: from a bridge", !shooter.TechnoClass::IsCloseEnough(&mark, 0));
	weapon.CellRangefinding = false;
	Check("close enough: the bridge only counts with CellRangefinding", shooter.TechnoClass::IsCloseEnough(&mark, 0));
	shooter.OnBridge = false;

	// A flying firer measures from the target's height.
	shooter.Location = CoordStruct{centre.X, centre.Y, 2000};
	mark.Location = CoordStruct{centre.X + 900, centre.Y, 0};
	Check("close enough: 2000 above", !shooter.TechnoClass::IsCloseEnough(&mark, 0));
	shooter.InAir = true;
	Check("close enough: flying, the height does not count", shooter.TechnoClass::IsCloseEnough(&mark, 0));
	shooter.InAir = false;

	// Library Delta 6 CylinderRangefinding= (Phobos 0.5): on the ground
	// too, for the weapon's own or [General]'s yes.
	std::strncpy(weapon.ID, "D6CYLWPN", sizeof(weapon.ID) - 1);
	{
		CCINIClass ini;
		ini.WriteString("D6CYLWPN", "CylinderRangefinding", "yes");
		Library::Clear();
		Library::Select(Library::Id::Delta5);
		Library::Read_General(&ini);
		Library::Read_Weapon_Type(&weapon, &ini);
		Check("cylinder: Delta 5, the height counts", !shooter.TechnoClass::IsCloseEnough(&mark, 0));
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_General(&ini);
		Library::Read_Weapon_Type(&weapon, &ini);
		Check("cylinder: the weapon's yes, the height does not count", shooter.TechnoClass::IsCloseEnough(&mark, 0));
		mark.Location = CoordStruct{centre.X + 1100, centre.Y, 0};
		Check("cylinder: across still counts", !shooter.TechnoClass::IsCloseEnough(&mark, 0));
		mark.Location = CoordStruct{centre.X + 900, centre.Y, 0};
	}
	{
		CCINIClass ini;
		ini.WriteString("General", "CylinderRangefinding", "yes");
		ini.WriteString("D6CYLWPN", "CylinderRangefinding", "no");
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_General(&ini);
		Check("cylinder: [General]'s yes", shooter.TechnoClass::IsCloseEnough(&mark, 0));
		Library::Read_Weapon_Type(&weapon, &ini);
		Check("cylinder: the weapon's no over it", !shooter.TechnoClass::IsCloseEnough(&mark, 0));
		shooter.InAir = true;
		Check("cylinder: no is gamemd's, flying still in a cylinder", shooter.TechnoClass::IsCloseEnough(&mark, 0));
		shooter.InAir = false;
	}
	Library::Clear();
	Check("cylinder: not chosen, the height counts", !shooter.TechnoClass::IsCloseEnough(&mark, 0));
	shooter.Location = centre;
}

// Library Delta 6 ExtraRange.*= (Phobos 0.5): the fire test's range with
// the bonuses that hold now.
struct Legs : FakeLocomotion
{
	bool OPENYR_SYSTEM_CALL Is_Moving_Now() override { return Moving; }
	bool Moving = false;
};

// Measures for real (the fake's slot 234 answers what it is told).
struct Measurer : Shooter
{
	bool IsCloseEnough(AbstractClass * target, int weaponIndex) const override
	{
		return TechnoClass::IsCloseEnough(target, weaponIndex);
	}
};

void TestExtraRange()
{
	World & world = TheWorld();
	Board board;
	TechnoArrayGuard guard;
	static Measurer shooter;
	static UnitTypeClass type("D6XRTYPE");
	static BulletTypeClass shell;
	static WarheadTypeClass warhead;
	static WeaponTypeClass weapon("D6XRWPN");
	static WeaponStruct slot;
	weapon.Projectile = &shell;
	weapon.Warhead = &warhead;
	weapon.Range = 1024;
	slot.WeaponType = &weapon;
	shooter.TypePtr = &type;
	shooter.Owner = &world.House;
	shooter.Slot = &slot;
	for (int x = 8; x <= 24; ++x) {
		board.At(x, 10);
	}
	CoordStruct const centre = Centre(10, 10);
	shooter.Location = centre;
	static Legs legs;
	static FakeUnit target;
	target.Type = &type;
	target.Owner = &world.House;
	target.IsAlive = true;
	target.Locomotor = &legs;
	target.Location = CoordStruct{centre.X + 1100, centre.Y, 0};
	CCINIClass ini;
	ini.WriteString("General", "ExtraRange.TargetMoving", "0.5");
	ini.WriteString("General", "ExtraRange.Prefiring", "1.0");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&ini);
		Library::Read_Weapon_Type(&weapon, &ini);
	};
	auto reach = [&]() { return Library::Delta6::Extra_Range_Reach(&shooter, &target, 0); };

	legs.Moving = true;
	read(Library::Id::Delta5);
	Check("extra range: 1100 of 1024 out", !shooter.TechnoClass::IsCloseEnough(&target, 0));
	Check("extra range: Delta 5 none", !reach());
	read(Library::Id::Delta6);
	Check("extra range: the target moving, 1024 + 128", reach());
	CheckIs("extra range: the weapon's range put back", weapon.Range, 1024);
	legs.Moving = false;
	Check("extra range: the target still, none", !reach());
	legs.Moving = true;
	target.Location = CoordStruct{centre.X + 1200, centre.Y, 0};
	Check("extra range: 1200 is past 1152", !reach());
	// Prefiring: in the middle of a burst (IncludeBurst by default).
	shooter.CurrentBurstIndex = 1;
	Check("extra range: and mid-burst, 1024 + 128 + 256", reach());
	legs.Moving = false;
	Check("extra range: mid-burst alone, 1280", reach());
	shooter.CurrentBurstIndex = 0;
	Check("extra range: not firing, none", !reach());
	shooter.CurrentBurstIndex = 1;
	ini.WriteString("D6XRWPN", "ExtraRange.Prefiring.IncludeBurst", "no");
	read(Library::Id::Delta6);
	Check("extra range: IncludeBurst=no: a burst is not pre-firing", !reach());
	shooter.CurrentBurstIndex = 0;
	// CloseRangeOnly: [General]'s TargetMoving only for CloseRange=yes.
	legs.Moving = true;
	target.Location = CoordStruct{centre.X + 1100, centre.Y, 0};
	ini.WriteString("General", "ExtraRange.TargetMoving.CloseRangeOnly", "yes");
	read(Library::Id::Delta6);
	Check("extra range: CloseRangeOnly, not CloseRange: none", !reach());
	type.CloseRange = true;
	Check("extra range: CloseRangeOnly, CloseRange=yes", reach());
	type.CloseRange = false;
	ini.WriteString("D6XRWPN", "ExtraRange.TargetMoving", "1.0");
	read(Library::Id::Delta6);
	Check("extra range: the weapon's own TargetMoving for anyone", reach());
	ini.WriteString("D6XRWPN", "ExtraRange.TargetMoving", "0");
	ini.WriteString("General", "ExtraRange.TargetMoving.CloseRangeOnly", "no");
	read(Library::Id::Delta6);
	Check("extra range: the weapon's 0 over [General]'s", !reach());
	// FirerMoving: a foot firer moving.
	ini.WriteString("D6XRWPN", "ExtraRange.FirerMoving", "2.0");
	read(Library::Id::Delta6);
	static Legs ownLegs;
	static FakeUnit mover;
	mover.Type = &type;
	mover.Locomotor = &ownLegs;
	legs.Moving = false;
	CheckIs("extra range: a still firer, none", Library::Delta6::Extra_Range(&mover, &target, &weapon), 0);
	ownLegs.Moving = true;
	CheckIs("extra range: the firer moving, 2 cells", Library::Delta6::Extra_Range(&mover, &target, &weapon), 512);
	mover.IsFiring = true;
	CheckIs("extra range: and firing, 1 more", Library::Delta6::Extra_Range(&mover, &target, &weapon), 768);
	mover.IsFiring = false;
	mover.Locomotor = nullptr;
	target.Locomotor = nullptr;
	Library::Clear();
	shooter.Location = centre;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	TheWorld();
	TestObstacle();
	TestElevation();
	TestInRange();
	TestCloseEnough();
	TestExtraRange();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
