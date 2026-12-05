#include "mapseed/mapseedclass.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "mapseed/mapregionclass.h"
#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"
#include "mapseed/rmgroads.h"
#include "radar/radarclass.h"
#include "runtime/debuglog.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "ui/progressscreenclass.h"

#include <cmath>

// Wave 26 (w26a11): the generator's functions no caller reaches, each an
// out-of-line copy of code the converted generator has in line. Converted
// from their own pseudocode and disassembly; named by behavior.

// gamemd 0x599530 MapSeedClass::Cleanup() (?)
void MapSeedClass::Cleanup()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	unknown_304 = 0; // +0x304
	unknown_308 = 0; // +0x308
	if (RMG::Cells != nullptr) { // 0xABED10
		RMG::DeleteGrid(RMG::Cells); // 0x7C8B3D
		RMG::Cells = nullptr;
	}
	// The regions from the last down, the count read once (each
	// destructor, in line, takes its region out of Array); then NextIndex
	// 0. MapRegionClass::Delete_Regions' body, NextIndex cleared after.
	for (int i = MapRegionClass::Array.Count - 1; i >= 0; --i) { // 0xABDFA0
		MapRegionClass * const region = MapRegionClass::Array.Items[i]; // 0xABDF94
		if (region != nullptr) {
			delete region; // 0x58C070 in line, 0x7C8B3D
		}
	}
	MapRegionClass::NextIndex = 0; // 0xABED14
	map.Overpass(true); // 0x568BB0
	Debug::Log("RMG: Compute Radar Image\n"); // 0x82BDE4
	RadarClass::Instance.RadarClass::SetVisibleRect(map.VisibleRect); // 0x87F8E4; 0x654490
	RadarClass::Instance.sub_654650();
}

// gamemd 0x59A670 MapSeedClass::ReportProgress(int) (?)
void MapSeedClass::ReportProgress(int percent)
{
	if ((ScenarioClass::Instance->unknown_3598 & 0xFF) != 0) { // 0xA8B230; +0x3598, a byte compare
		SessionClass::Instance.SetProgress(percent + 99); // 0xA8B238; 0x69AE90
		return;
	}
	ProgressScreenClass::Instance.SetPlayerProgress(0, static_cast<double>(percent), -1, -1); // 0xAC4F58; 0x643C50
}

// gamemd 0x59B6D0 RMG::GreenShoreSides() (?)
void RMG::GreenShoreSides()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		if (!cell->Tile_Is_Shore()) { // 0x4865B0
			continue;
		}
		for (int facing = 0; facing < 8; facing += 2) {
			CellClass * const near = cell->GetNeighbourCell(static_cast<FacingType>(facing)); // 0x481810
			if (near->Tile_Is_Blank()) { // 0x486380
				near->IsoTileTypeIndex = IsometricTileTypeClass::GreenTile; // 0xAA0E18; +0x38
			}
		}
	}
}

// gamemd 0x5A1190 RMG::BandKey(CellStruct const *, CellStruct const *, double) (?)
double RMG::BandKey(CellStruct const * from, CellStruct const * cell, double heading)
{
	int const dx = cell->X - from->X;
	int const dy = cell->Y - from->Y;
	double angle;
	if (dx == 0) {
		angle = 1.5707963267948966; // 0x7E2820
	} else {
		// fild dy, fidiv dx, fchs: the quotient negated.
		angle = Math::atan(-FPU::Chop_Divide(static_cast<double>(dy), static_cast<double>(dx))); // 0x4CADE0
		if (dx < 0) {
			angle = FPU::Chop_Add(angle, 3.141592653589793); // 0x7E44D0
		}
	}
	double turn = std::fabs(FPU::Chop_Subtract(angle, heading));
	while (turn >= 6.283185307179586) { // 0x7E3CC0
		turn = FPU::Chop_Subtract(turn, 6.283185307179586);
	}
	if (turn > 3.141592653589793) {
		turn = FPU::Chop_Subtract(6.283185307179586, turn);
	}
	double const draw = FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())),
		2.3283064370807974e-10); // 0xABE890, 0x65C780; 0x7ED898
	return FPU::Chop_Add(FPU::Chop_Multiply(draw, 2.0), FPU::Chop_Multiply(turn, 1.5)); // 0x7ED790, 0x7ED798
}

// gamemd 0x5A1C70 MapSeedClass::InitRegions() (?)
void MapSeedClass::InitRegions()
{
	MapRegionClass::DeleteAll(); // in line: the grid's region fields -1, the regions deleted, NextIndex 0
	RMG::GrowWetRegions();       // in line
	for (int i = 0; i < MapRegionClass::Array.Count; ++i) { // 0xABDFA0
		MapRegionClass * const region = MapRegionClass::Array.Items[i]; // 0xABDF94
		if (!region->Wet) { // +0x14
			continue;
		}
		bool const water = MapType == 3 || MapType == 4; // +0x3C, read for each region
		region->Spread((region->NumValidCells > 8000 ? 1 : 0) + 4 + (water ? 0 : 1)); // +0x0C; 0x58E740
		region->Flood(); // 0x58E9B0
	}
	RMG::GrowAllRegions(false); // in line: each new region's unknown_bool_1A cleared
}

// gamemd 0x5A1F60 RMG::RaiseCliffGaps() (?)
bool RMG::RaiseCliffGaps()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	bool ok = true;
	DisplayClass::Instance.SetActiveFoundation(nullptr); // 0x4A8BF0
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr && ok; cell = map.CellIteratorNext()) {
		ok = RaiseCliffGap(cell, -1); // 0x579010
	}
	return ok;
}

// gamemd 0x5A80B0 MapSeedClass::CreateDirtRoads() (?)
void MapSeedClass::CreateDirtRoads()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	// The road pieces' tiles, as CreateTowns sets them.
	for (int i = 0; i < 101; ++i) {
		RMG::DirtRoadPieces[i].TileIndex = IsometricTileTypeClass::DirtRoadCurve + i; // 0xABE378 on; 0xABC1D4
	}
	for (int i = 0; i < 8; ++i) {
		RMG::DirtRoadPieces[101 + i].TileIndex = IsometricTileTypeClass::DirtRoadSlopes + i; // 0xABE834 on; 0xABBEC0
	}
	// (UrbanPresence + 0.49) * 2 roads (+0x60; 0x7EDB10, doubled by
	// fadd st, st).
	double const sum = FPU::Chop_Add(static_cast<double>(UrbanPresence), 0.49);
	int const target = FPU::Ftol(FPU::Chop_Add(sum, sum)); // 0x7C5F00
	int made = 0;
	int rounds = 0;
	do {
		if (made >= target) {
			return;
		}
		CellStruct cell(0, 0); // +0x10 on the stack
		int tries = 0;
		// A random record with a cell other than (0, 0) (the draw in line:
		// MapSeed_RandomRanged's body with no base added) whose cell is
		// blank ((0, 0) after 200 records); picked again (the record count
		// starting over) while it is kept clear (+0x45), the 8 x 8 cells
		// round it cannot be paved or it is outside the usable area, until
		// the 20th pick, which is not used.
		int records = 0;
		for (;;) {
			int index;
			do {
				index = MapSeed_RandomRanged(0, AStarClass::MapCellDimension * AStarClass::MapCellDimension - 1); // 0x89C2DC
			} while (RMG::Cells[index].Coords == CellStruct(0, 0)); // 0xABED10; 0x42D470, 0x50E470
			++records;
			CellStruct found = RMG::Cells[index].Coords;
			if (records > 200) {
				found = CellStruct(0, 0);
			} else if (!map.GetCellAt(found)->Tile_Is_Blank()) { // 0x5657A0; 0x486380
				continue;
			}
			cell = found;
			++tries;
			if (tries >= 20) {
				break;
			}
			records = 0;
			RMGCellDataStruct const & record = RMG::Cells[found.Y * AStarClass::MapCellDimension + found.X];
			if (record.unknown_bool_45) { // +0x45
				continue;
			}
			RectangleStruct const around{found.X - 4, found.Y - 4, 8, 8};
			if (!RMG::CanPaveRect(&around, false, false)) { // 0x5A7250, a __fastcall
				continue;
			}
			if (!map.IsWithinUsableArea(cell, true)) { // 0x578460
				continue;
			}
			break;
		}
		if (tries != 20 && RMG::LayDirtRoad(&cell)) { // 0x5A89D0
			PlaceRoadsideBuildings(&cell); // 0x5A82E0
			RMG::PlaceRoadPeople(&cell);   // 0x5A8720
			++made;
		}
		++rounds;
	} while (rounds < 10);
}
