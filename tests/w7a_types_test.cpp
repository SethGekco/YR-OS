// VERIFIES 0x544BE0 (IsometricTileTypeClass::GetLandType)
// VERIFIES 0x5471B0 (IsometricTileTypeClass::GetRampKind)
// VERIFIES 0x547150 (IsometricTileTypeClass::GetCellSize)
// VERIFIES 0x41CBE0 (AircraftTypeClass::SpawnAtMapCoords)
// VERIFIES 0x428E80 (AnimTypeClass::SpawnAtMapCoords)
// VERIFIES 0x46C870 (BulletTypeClass::SpawnAtMapCoords)
// VERIFIES 0x4F6990 (HouseClass::Available_Money)
// Expected values by hand: the ground kinds are the sixteen of the table
// at 0x8288E4; a cell picture at Y 12 whose extra picture starts at Y 5
// makes a 30 high cell 12 - 5 + 30 = 37 high; 5 bales of ore worth 25 and
// 2.5 of gems worth 50 are 125 + 125 = 250 credits, times 1.5 = 375, plus
// a balance of 100 = 475; 3 bales worth 25 = 75, times 1.25 = 93.75, plus
// 7 = 100.75, truncated 100.
#include "aircrafttype/aircrafttypeclass.h"
#include "w12a_typerules.h"
#include "animtype/animtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "rules/rulesclass.h"
#include "types/tiberiumclass.h"

#include <cstdint>
#include <cstdio>
#include <memory>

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

// A tile file in memory: the header, then one pointer per cell.
struct TileFile
{
	IsoTileFile Header;
	IsoTileCellImage * Cells[6];
};

void TestIsoTile()
{
	IsometricTileTypeClass tile;

	// No file: Clear, no ramp, no size (the outputs are left alone).
	Check("isotile: no file is Clear", tile.GetLandType(0) == LandType::Clear);
	Check("isotile: no file has no ramp", tile.GetRampKind(3) == 0);
	int width = 111;
	int height = 222;
	Check("isotile: no file has no size", !tile.GetCellSize(0, &width, &height));
	Check("isotile: and leaves the outputs", width == 111 && height == 222);

	// A tile of 3 x 2 cells of 60 x 30 pixels; cell 4 is absent.
	IsoTileCellImage images[6];
	TileFile file{};
	file.Header.CellsAcross = 3;
	file.Header.CellsDown = 2;
	file.Header.CellWidth = 60;
	file.Header.CellHeight = 30;
	for (int i = 0; i < 6; ++i) {
		file.Cells[i] = &images[i];
	}
	file.Cells[4] = nullptr;
	tile.Image = reinterpret_cast<SHPStruct *>(&file);

	// Every ground kind of the table through cell 0.
	LandType const expected[16] = {
		LandType::Clear, LandType::Ice, LandType::Ice, LandType::Ice,
		LandType::Ice, LandType::Tunnel, LandType::Railroad, LandType::Rock,
		LandType::Rock, LandType::Water, LandType::Beach, LandType::Road,
		LandType::Road, LandType::Clear, LandType::Rough, LandType::Rock,
	};
	bool table = true;
	for (int kind = 0; kind < 16; ++kind) {
		images[0].LandKind = static_cast<signed char>(kind);
		table = table && tile.GetLandType(0) == expected[kind];
		table = table && IsometricTileTypeClass::LandKinds[kind] == expected[kind];
	}
	Check("isotile: the sixteen ground kinds", table);
	// A kind outside the table is Clear here.
	images[0].LandKind = 16;
	Check("isotile: kind 16 is Clear", tile.GetLandType(0) == LandType::Clear);
	images[0].LandKind = -1;
	Check("isotile: kind -1 is Clear", tile.GetLandType(0) == LandType::Clear);

	// Each cell answers for itself; the index wraps at the cell count.
	images[0].LandKind = 9;  // Water
	images[1].LandKind = 10; // Beach
	images[2].LandKind = 7;  // Rock
	images[3].LandKind = 11; // Road
	images[5].LandKind = 14; // Rough
	Check("isotile: cell 1", tile.GetLandType(1) == LandType::Beach);
	Check("isotile: cell 2", tile.GetLandType(2) == LandType::Rock);
	Check("isotile: cell 3", tile.GetLandType(3) == LandType::Road);
	Check("isotile: an absent cell is Clear", tile.GetLandType(4) == LandType::Clear);
	Check("isotile: cell 5", tile.GetLandType(5) == LandType::Rough);
	Check("isotile: cell 6 is cell 0", tile.GetLandType(6) == LandType::Water);
	Check("isotile: cell 13 is cell 1", tile.GetLandType(13) == LandType::Beach);

	images[0].RampKind = 0;
	images[1].RampKind = 7;
	images[2].RampKind = 20;
	images[3].RampKind = -3; // sign-extended
	Check("isotile: ramps", tile.GetRampKind(0) == 0 && tile.GetRampKind(1) == 7 && tile.GetRampKind(2) == 20);
	Check("isotile: a negative ramp byte", tile.GetRampKind(3) == -3);
	Check("isotile: an absent cell has no ramp", tile.GetRampKind(4) == 0);
	Check("isotile: the ramp index wraps", tile.GetRampKind(8) == 20);

	// The size: the file's cell size, the height grown where the cell has
	// an extra picture.
	width = 0;
	height = 0;
	Check("isotile: a plain cell has a size", tile.GetCellSize(0, &width, &height));
	Check("isotile: the file's cell size", width == 60 && height == 30);
	images[1].Flags = 1;
	images[1].Y = 12;
	images[1].ExtraY = 5;
	width = 0;
	height = 0;
	Check("isotile: a cell with an extra picture", tile.GetCellSize(1, &width, &height));
	Check("isotile: is higher by the rise", width == 60 && height == 37);
	// The flag decides, not the numbers: other bits do not count.
	images[2].Flags = 0xFFFFFFFEu;
	images[2].Y = 12;
	images[2].ExtraY = 5;
	Check("isotile: without bit 0 no rise", tile.GetCellSize(2, &width, &height) && width == 60 && height == 30);
	// An extra picture that starts lower shrinks the height (not clamped).
	images[3].Flags = 3;
	images[3].Y = 2;
	images[3].ExtraY = 10;
	Check("isotile: an extra picture below", tile.GetCellSize(3, &width, &height) && height == 22);
	// An absent cell: true, the file's size.
	width = 0;
	height = 0;
	Check("isotile: an absent cell still has the size",
		tile.GetCellSize(4, &width, &height) && width == 60 && height == 30);
	Check("isotile: the size index wraps", tile.GetCellSize(7, &width, &height) && height == 37);

	tile.Image = nullptr;
}

void TestSpawnAtMapCoords()
{
	// ~BulletTypeClass tells the rules (AbstractClass::AnnounceExpiredPointer).
	RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	struct Restore
	{
		RulesClass * Saved;
		~Restore() { RulesClass::Instance = Saved; }
	} restore{savedRules};
	// Slot 32 through the base: these three never put anything on the map.
	CellStruct cell{12, 34};
	HouseClass * const nobody = nullptr;
	HouseClass * const somebody = reinterpret_cast<HouseClass *>(static_cast<std::uintptr_t>(0x1000));

	AircraftTypeClass fighter;
	ObjectTypeClass & asAircraft = fighter;
	Check("slot 32: an aircraft type", !asAircraft.SpawnAtMapCoords(&cell, somebody));
	Check("slot 32: an aircraft type, nothing given", !asAircraft.SpawnAtMapCoords(nullptr, nobody));

	AnimTypeClass anim;
	ObjectTypeClass & asAnim = anim;
	Check("slot 32: an anim type", !asAnim.SpawnAtMapCoords(&cell, somebody));
	Check("slot 32: an anim type, nothing given", !asAnim.SpawnAtMapCoords(nullptr, nobody));

	BulletTypeClass bullet;
	ObjectTypeClass & asBullet = bullet;
	Check("slot 32: a bullet type", !asBullet.SpawnAtMapCoords(&cell, somebody));
	Check("slot 32: a bullet type, nothing given", !asBullet.SpawnAtMapCoords(nullptr, nobody));
	Check("slot 32: the cell is left alone", cell.X == 12 && cell.Y == 34);
}

void TestAvailableMoney()
{
	TiberiumClass ore;
	ore.Value = 25;
	TiberiumClass gems;
	gems.Value = 50;
	TiberiumClass * kinds[4] = {&ore, &gems, &ore, &gems};
	TiberiumClass ** const oldKinds = TiberiumClass::Array.Items;
	TiberiumClass::Array.Items = kinds;

	HouseTypeClass country;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;

	// Nothing stored: the balance.
	country.IncomeMult = 1.0f;
	house->Balance = 100;
	Check("money: the balance alone", static_cast<int>(house->Available_Money()) == 100);
	house->Balance = 0;
	Check("money: nothing at all", static_cast<int>(house->Available_Money()) == 0);

	// 5 ore and 2.5 gems at 1.5: (125 + 125) * 1.5 + 100.
	house->OwnedTiberium.Tiberiums[0] = 5.0f;
	house->OwnedTiberium.Tiberiums[1] = 2.5f;
	country.IncomeMult = 1.5f;
	house->Balance = 100;
	Check("money: ore, gems and the balance", static_cast<int>(house->Available_Money()) == 475);

	// 3 ore at 1.25 plus 7: 100.75, truncated.
	house->OwnedTiberium.Tiberiums[0] = 3.0f;
	house->OwnedTiberium.Tiberiums[1] = 0.0f;
	country.IncomeMult = 1.25f;
	house->Balance = 7;
	Check("money: truncated", static_cast<int>(house->Available_Money()) == 100);

	// A debt larger than the ore: -200 + 93.75 = -106.25, toward zero.
	house->Balance = -200;
	Check("money: a negative sum truncates toward zero", static_cast<int>(house->Available_Money()) == -106);

	// The country's factor only scales the ore.
	country.IncomeMult = 0.0f;
	house->Balance = 55;
	Check("money: a country that earns nothing from ore", static_cast<int>(house->Available_Money()) == 55);

	house->Type = nullptr;
	TiberiumClass::Array.Items = oldKinds;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	TestIsoTile();
	TestSpawnAtMapCoords();
	TestAvailableMoney();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
