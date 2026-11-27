// VERIFIES 0x48A700
//
// Wave 23b, lower range: a blast laid cell by cell (Damage_Cells_Around
// 0x48A700, which nothing in the executable calls). Expected values by
// hand from the disassembly; the distances go through the game's inexact
// square root (Math::sqrt, asked with the hand-computed sum, as
// tests/w11a_damage_test.cpp does) and the scale through the chopped
// arithmetic (runtime/fpu.h).
//
// Each cell's blast is MapClass::DamageArea (0x489280, verified in
// w11a_damage) with a warhead of no spread: it reaches only what stands at
// the very centre of the cell at the blast's height, so a recording techno
// at every centre sees one blow per cell blasted, with its damage. The
// world is tests/w10a_world.h's (MapRect 0, 0, 4, 11: a cell is legal when
// X + Y is above 4 and X - Y and Y - X are below 4).
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "isotiletype/isometrictiletypeclass.h"
#include "map/damagecells.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <memory>
#include <vector>

using namespace W10a;

namespace {

struct Blow
{
	ObjectClass * Target;
	int Damage;
	int Distance;
	WarheadTypeClass * Warhead;
	ObjectClass * Attacker;
	HouseClass * House;
};
std::vector<Blow> blows;

struct Struck : FakeTechno
{
	using FakeTechno::FakeTechno;
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool, bool, HouseClass * attackingHouse) override
	{
		blows.push_back(Blow{this, *damage, distance, warhead, attacker, attackingHouse});
		return DamageState::Unaffected;
	}
	int X = 0;
	int Y = 0;
};

constexpr int OverlayCount = 0xF0;
constexpr int TileCount = 4;

// The damage a cell dx, dy away takes, worked out as the game does.
int Dealt(int damage, int reach, int dx, int dy)
{
	int const distance = FPU::Ftol(Math::sqrt(static_cast<double>(dx * dx + dy * dy)));
	double const scale = distance > 0 ? FPU::Chop_Divide(1.0, FPU::Chop_Divide(reach, distance)) : 1.0;
	return FPU::Ftol(FPU::Chop_Multiply(damage, scale));
}

void TestCells(World & world)
{
	static OverlayTypeClass overlays[OverlayCount];
	static OverlayTypeClass * overlayItems[OverlayCount];
	for (int i = 0; i < OverlayCount; ++i) {
		overlays[i].ArrayIndex = i;
		overlays[i].Land = LandType::Clear;
		overlayItems[i] = &overlays[i];
	}
	static IsometricTileTypeClass tiles[TileCount];
	static IsometricTileTypeClass * tileItems[TileCount];
	for (int i = 0; i < TileCount; ++i) {
		tiles[i].ArrayIndex = i;
		tileItems[i] = &tiles[i];
	}
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, OverlayCount);
	LentArray<IsometricTileTypeClass *> lentTiles(IsometricTileTypeClass::Array, tileItems, TileCount);

	WarheadTypeClass warhead;
	warhead.CellSpread = 0.0f;
	Struck source(AbstractType::Infantry);

	// A recording techno at the centre of every cell from 5, 5 to 11, 11,
	// at height 40.
	std::vector<std::unique_ptr<Struck>> targets;
	for (int y = 5; y <= 11; ++y) {
		for (int x = 5; x <= 11; ++x) {
			auto target = std::make_unique<Struck>(AbstractType::Infantry);
			target->X = x;
			target->Y = y;
			target->Location = CoordStruct{x * 256 + 128, y * 256 + 128, 40};
			target->InLimbo = false;
			target->IsOnMap = true;
			target->IsAlive = true;
			target->Health = 100;
			CellClass & cell = world.At(x, y);
			target->NextObject = cell.FirstObject;
			cell.FirstObject = target.get();
			targets.push_back(std::move(target));
		}
	}
	auto const blowOn = [&](int x, int y) -> Blow const * {
		for (Blow const & blow : blows) {
			auto const * const struck = static_cast<Struck const *>(blow.Target);
			if (struck->X == x && struck->Y == y) {
				return &blow;
			}
		}
		return nullptr;
	};

	// No warhead: nothing.
	Damage_Cells_Around(CoordStruct{8 * 256 + 10, 8 * 256 + 200, 40}, 300, 100, &source, nullptr);
	Check("no warhead: nothing", blows.empty());

	// Radius 300: reach (300 + 255) / 256 = 2, the 5 x 5 cells around 8, 8
	// (the blast's offset inside its cell does not matter). Two corners are
	// not legal (6, 10 and 10, 6: |X - Y| = 4); 23 cells blasted.
	// Damage 100: the centre 100; distance 1 (beside, and the diagonal's
	// 1.41) 1 / (2 / 1) = 0.5: 50; distance 2 (2 and 2.24, and 2.83) 1.
	Damage_Cells_Around(CoordStruct{8 * 256 + 10, 8 * 256 + 200, 40}, 300, 100, &source, &warhead);
	Check("reach 2: 23 cells, one blow each", blows.size() == 23);
	Check("reach 2: the illegal corners passed over", blowOn(6, 10) == nullptr && blowOn(10, 6) == nullptr);
	Check("reach 2: nothing outside the square", blowOn(5, 8) == nullptr && blowOn(11, 8) == nullptr);
	bool each = blows.size() == 23;
	for (int dx = -2; dx <= 2; ++dx) {
		for (int dy = -2; dy <= 2; ++dy) {
			if ((dx == -2 && dy == 2) || (dx == 2 && dy == -2)) {
				continue;
			}
			Blow const * const blow = blowOn(8 + dx, 8 + dy);
			int const expected = Dealt(100, 2, dx, dy);
			if (blow == nullptr || blow->Damage != expected || blow->Distance != 0 || blow->Warhead != &warhead
				|| blow->Attacker != &source || blow->House != nullptr) {
				std::printf("  cell %d, %d\n", 8 + dx, 8 + dy);
				each = false;
			}
		}
	}
	Check("reach 2: each cell's damage, at its centre, the source, no house", each);
	Check("reach 2: by hand", blowOn(8, 8)->Damage == 100 && blowOn(9, 8)->Damage == 50 && blowOn(9, 9)->Damage == 50
		&& blowOn(10, 8)->Damage == 100 && blowOn(10, 9)->Damage == 100 && blowOn(10, 10)->Damage == 100);
	// Columns outer: the first blow is at 6, 6, the second at 6, 7.
	Check("reach 2: columns outer", static_cast<Struck const *>(blows[0].Target)->X == 6
		&& static_cast<Struck const *>(blows[0].Target)->Y == 6 && static_cast<Struck const *>(blows[1].Target)->Y == 7);

	// Radius 513: reach 3. Damage 100: distance 1: 1 / 3 chopped, x 100 =
	// 33.3, 33; distance 2: 1 / 1.5 = 0.666.., 66; distance 3: 100.
	blows.clear();
	Damage_Cells_Around(CoordStruct{8 * 256 + 128, 8 * 256 + 128, 40}, 513, 100, &source, &warhead);
	Check("reach 3: by hand", blowOn(8, 8)->Damage == 100 && blowOn(9, 8)->Damage == 33 && blowOn(10, 8)->Damage == 66
		&& blowOn(11, 8)->Damage == 100 && blowOn(8, 5)->Damage == 100);
	bool reach3 = true;
	int count = 0;
	for (int dx = -3; dx <= 3; ++dx) {
		for (int dy = -3; dy <= 3; ++dy) {
			int const x = 8 + dx;
			int const y = 8 + dy;
			bool const legal = x + y > 4 && x - y < 4 && y - x < 4;
			Blow const * const blow = blowOn(x, y);
			if (!legal) {
				reach3 = reach3 && blow == nullptr;
				continue;
			}
			++count;
			reach3 = reach3 && blow != nullptr && blow->Damage == Dealt(100, 3, dx, dy);
		}
	}
	Check("reach 3: the legal cells, each its damage", reach3 && static_cast<int>(blows.size()) == count);

	// Radius 0: reach 0 (255 / 256), the blast's own cell only.
	blows.clear();
	Damage_Cells_Around(CoordStruct{9 * 256 + 128, 9 * 256 + 128, 40}, 0, 70, nullptr, &warhead);
	Check("reach 0: the cell itself, all of it", blows.size() == 1 && blowOn(9, 9) != nullptr
		&& blowOn(9, 9)->Damage == 70 && blowOn(9, 9)->Attacker == nullptr);

	for (int y = 5; y <= 11; ++y) {
		for (int x = 5; x <= 11; ++x) {
			world.At(x, y).FirstObject = nullptr;
		}
	}
	blows.clear();
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World world;
	TestCells(world);
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w23l_damagecells: all passed\n");
	return 0;
}
