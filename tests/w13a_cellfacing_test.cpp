// VERIFIES 0x4CB150
// VERIFIES 0x4CB1A0
// VERIFIES 0x485080
// VERIFIES 0x481130
// VERIFIES 0x4C9530
// Wave 13a: the float sine and cosine, the top of what stands in a cell,
// whether a sub-cell spot is free, and the turn a facing has left. The float
// sine and cosine are compared with the double ones (0x4CACB0, 0x4CAD00,
// verified earlier) on the same arguments: the float product the executable
// makes is exact in a double, so the table entry must be the same (a model,
// the double functions); the rest is by hand from the disassembly, on the
// wave 10a world (LevelHeight 104).
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "facing/facingclass.h"
#include "runtime/math.h"

#include <cstdio>

using namespace W12n;

namespace {

// --- 0x4CB150, 0x4CB1A0 -----------------------------------------------------

void TestSinCos()
{
	float const angles[] = {0.0f, 0.25f, -0.25f, 1.0f, 1.5707964f, -1.5707964f, 3.1415927f, -3.1415927f,
		4.0f, 6.2831855f, 7.5f, -7.5f, 100.0f, -100.0f, 0.0004f, -0.0004f, 0.7853982f};
	bool sinSame = true;
	bool cosSame = true;
	for (float const angle : angles) {
		sinSame = sinSame && Math::sinf(angle) == static_cast<float>(Math::sin(static_cast<double>(angle)));
		cosSame = cosSame && Math::cosf(angle) == static_cast<float>(Math::cos(static_cast<double>(angle)));
	}
	Check("sinf: the double's table entry", sinSame);
	Check("cosf: the double's table entry", cosSame);
	Check("sinf, cosf: zero", Math::sinf(0.0f) == 0.0f && Math::cosf(0.0f) == 1.0f);
	// Quirk kept: the odd step rounds the index up, so a tiny negative angle
	// (scaled -1) reads entry 1, a small positive sine.
	Check("sinf: a tiny negative angle reads entry 1", Math::sinf(-0.0004f) > 0.0f);
}

// --- 0x481130 ---------------------------------------------------------------

void TestSpotFree(World & world)
{
	CellClass & cell = world.At(3, 3);
	cell.OccupationFlags = 0;
	cell.AltOccupationFlags = 0;
	// Spots 0 and 1 are never free, the cell empty or not.
	Check("spot: 0 and 1 never free", !cell.IsSpotFree(0, false) && !cell.IsSpotFree(1, false) && !cell.IsSpotFree(1, true));
	Check("spot: 2 to 4 free when empty", cell.IsSpotFree(2, false) && cell.IsSpotFree(3, false) && cell.IsSpotFree(4, true));
	// Spot n is bit 1 << n of the ground's flags, or the bridge's.
	cell.OccupationFlags = 0x10;
	Check("spot: 4 taken", !cell.IsSpotFree(4, false) && cell.IsSpotFree(3, false) && cell.IsSpotFree(4, true));
	cell.OccupationFlags = 0;
	cell.AltOccupationFlags = 0x08;
	Check("spot: the bridge's 3 taken", !cell.IsSpotFree(3, true) && cell.IsSpotFree(3, false));
	// Only the low byte is looked at, and the shift count is taken modulo
	// 32: spot 8 is always free, spot 33 is bit 1 << 1.
	cell.AltOccupationFlags = 0;
	cell.OccupationFlags = 0xFFFFFFFFu;
	Check("spot: 8 is past the byte", cell.IsSpotFree(8, false));
	cell.OccupationFlags = 0x02;
	Check("spot: 33 is bit 1", !cell.IsSpotFree(33, false) && cell.IsSpotFree(34, false));
	cell.OccupationFlags = 0;
}

// --- 0x485080 ---------------------------------------------------------------

void TestContentTop(World & world)
{
	CellClass & cell = world.At(4, 4);
	int const savedLevelHeight = Unsorted::LevelHeight;
	bool const savedActive = Game::IsActive;
	Unsorted::LevelHeight = 104;
	// Empty: the floor at the centre.
	cell.Level = 3;
	CheckIs("top: an empty cell's floor", cell.GetContentTopHeight(), 312);
	// Quirk kept: a negative level's half lepton truncates toward zero.
	cell.Level = -2;
	CheckIs("top: a negative level", cell.GetContentTopHeight(), -207);
	cell.Level = 3;

	// A techno in the cell: 85 leptons on.
	FakeUnit unit;
	Place(unit, Centre(4, 4));
	cell.FirstObject = &unit;
	unit.NextObject = nullptr;
	CheckIs("top: a techno", cell.GetContentTopHeight(), 312 + 85);

	// A building, while the game runs: its height in levels instead (the
	// techno after it is not looked at).
	static BuildingTypeClass type;
	type.Height = 2;
	FakeBuilding building;
	building.Type = &type;
	Place(building, Centre(4, 4));
	cell.FirstObject = &building;
	building.NextObject = &unit;
	Game::IsActive = true;
	CheckIs("top: a building", cell.GetContentTopHeight(), 312 + 2 * 104);
	// Not running: the building is only a techno.
	Game::IsActive = false;
	CheckIs("top: a building, the game not running", cell.GetContentTopHeight(), 312 + 85);

	cell.FirstObject = nullptr;
	building.NextObject = nullptr;
	Retire(building);
	cell.Level = 0;
	Game::IsActive = savedActive;
	Unsorted::LevelHeight = savedLevelHeight;
}

// --- 0x4C9530 ---------------------------------------------------------------

void TestRemaining()
{
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 1000;
	FacingClass facing(0);
	facing.SetCurrent(DirStruct{0x1000, 0});
	DirStruct left{0xDEAD, 0xBEEF};
	// At rest: nothing left (the padding word is DesiredFacing's).
	DirStruct * const returned = facing.Remaining(&left);
	Check("remaining: at rest", returned == &left && left.Raw == 0);
	// Turning a quarter at 0x100 a frame (64 frames): all of it at first,
	// then what the frames left give.
	facing.ROT.Raw = 0x100;
	facing.SetDesired(DirStruct{0x5000, 0});
	facing.Remaining(&left);
	CheckIs("remaining: the whole turn", left.Raw, 0x4000);
	Unsorted::CurrentFrame = 1016;
	facing.Remaining(&left);
	CheckIs("remaining: 48 frames on", left.Raw, 0x3000);
	Unsorted::CurrentFrame = 1064;
	facing.Remaining(&left);
	CheckIs("remaining: done", left.Raw, 0);
	// The other way: a 16-bit difference.
	Unsorted::CurrentFrame = 2000;
	facing.SetDesired(DirStruct{0x4000, 0});
	facing.Remaining(&left);
	CheckIs("remaining: back a sixteenth", left.Raw, 0xF000);
	Unsorted::CurrentFrame = savedFrame;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	World world;
	TestSinCos();
	TestSpotFree(world);
	TestContentTop(world);
	TestRemaining();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
