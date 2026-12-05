#include "mapseed/rmgcells.h"

#include "astar/astarclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "mapseed/mapregionclass.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/mapseedrandom.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/indexclass.h"
#include "runtime/math.h"
#include "runtime/priorityqueue.h"
#include "runtime/randomizer.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"

#include <cstdint>
#include <cstring>

// The random-map generator's starting points (wave 20a): the regions a
// ground unit can cross, the starts spread over the largest ones, a tech
// building in some of the others, and the ground kept clear round each
// start. Ghidra FUN_ functions of the generator's code, named by behavior.

// gamemd 0x5AD930 IndexClass<MapRegionClass *>::Increase_Table_Size(int)
// (CreateStarts's index of regions; the template's body, runtime/
// indexclass.h, instantiated here.)
template bool IndexClass<MapRegionClass *>::Increase_Table_Size(int amount);

namespace {

int RecordIndex(CellStruct const & cell)
{
	return cell.Y * AStarClass::MapCellDimension + cell.X; // 0x89C2DC
}

// The grid record's region at `cell`, -1 without a grid.
int RecordRegion(CellStruct const & cell)
{
	return RMG::Cells == nullptr ? -1 : RMG::Cells[RecordIndex(cell)].MapRegionIndex; // 0xABED10; +0x38
}

// The distance SpreadStarts measures: the straight line between the cells
// (Math::sqrt of the squares' sum), 20 more when the grid puts them in
// different regions.
double SpotDistance(CellStruct const & from, CellStruct const & to)
{
	int const dx = from.X - to.X;
	int const dy = from.Y - to.Y;
	double const line = Math::sqrt(static_cast<double>(dy * dy + dx * dx)); // 0x4CAC40
	int const apart = RecordRegion(to) != RecordRegion(from) ? 20 : 0;
	return FPU::Chop_Add(line, static_cast<double>(apart));
}

// The fit both tech-building placers test in line: every cell of the
// building's foundation (with its bib, the type's slot 0x90) round `cell`
// must be free, blank, at `cell`'s level, not rock, in the usable area and
// not kept clear for a start (the record's +0x45); then the building is
// unlimboed at the centre of `cell`, facing 0. True when that succeeds.
bool TryTechBuilding(BuildingClass * building, CellStruct const & cell)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	char const level = map.GetCellAt(cell)->Level; // 0x5657A0; +0x11B
	CellStruct const * offset = building->Type->GetFoundationData(true); // +0x520; slot 0x90
	for (;; ++offset) {
		if (offset->X == 0x7FFF && offset->Y == 0x7FFF) {
			CoordStruct const centre{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
			return building->Unlimbo(centre, static_cast<DirType>(0)); // slot 0xD8
		}
		CellStruct const at{static_cast<short>(offset->X + cell.X), static_cast<short>(offset->Y + cell.Y)};
		CellClass * const near = map.GetCellAt(at);
		if (near->FirstObject != nullptr || !near->Tile_Is_Blank() || near->Level != level || near->Land == LandType::Rock // +0xE4; 0x486380; +0xEC
			|| !map.IsWithinUsableArea(near, true) || RMG::Cells[RecordIndex(near->MapCoords)].unknown_bool_45) { // 0x578540; +0x45
			return false;
		}
	}
}

} // namespace

// gamemd 0x594420 RMG::GrowZoneRegion(CellClass *, MovementZone, int) (?)
void RMG::GrowZoneRegion(CellClass * start, MovementZone zoneType, int zone)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	MapRegionClass * const region = new MapRegionClass(start->MapCoords); // 0x50 bytes; 0x58BF70
	int const number = region->ArrayIndex; // +0x08
	// The cells still to visit (a local DynamicVectorClass<CellStruct>,
	// growing by 20000), taken from the end; +0x3C of a cell's record marks
	// it as met, +0x38 gives it the region when it is visited.
	DynamicVectorClass<CellStruct> open(0, nullptr); // 0x42FCB0
	open.CapacityIncrement = 20000;
	Cells[RecordIndex(start->MapCoords)].unknown_3C = number;
	open.AddItem(start->MapCoords); // in line
	while (open.Count > 0) {
		CellStruct const cell = open.Items[open.Count - 1];
		open.RemoveItem(open.Count - 1); // in line
		Cells[RecordIndex(cell)].MapRegionIndex = number;
		++region->NumValidCells; // +0x0C
		region->Cells.AddItem(cell); // +0x28, in line
		for (int facing = 0; facing < 8; ++facing) {
			CellStruct const step = cell + Unsorted::AdjacentCell[facing & 7]; // 0x89F688
			CellClass const * const near = map.GetCellAt(step); // 0x5657A0
			CellStruct const & at = near->MapCoords; // +0x24
			// IsInsideMap's test in line, on the cell GetCellAt answered.
			if (!IsInsideMap(at) || near->Passability != 0) { // +0x4C
				continue;
			}
			RMGCellDataStruct & record = Cells[RecordIndex(at)];
			if (static_cast<int>(map.GetMovementZoneType(at, zoneType, false)) != zone || record.unknown_3C != -1) { // 0x56D230
				continue;
			}
			record.unknown_3C = number;
			open.AddItem(at);
		}
	}
}

// gamemd 0x594F40 MapRegionClass::SpreadStarts(DynamicVectorClass<CellStruct> const *) (?)
DynamicVectorClass<CellStruct> * MapRegionClass::SpreadStarts(DynamicVectorClass<CellStruct> const * candidates) const
{
	MapSeedClass const & seed = MapSeedClass::Instance; // 0xABDFD8
	int const starts = unknown_20; // +0x20
	// The spots wanted: (TiberiumLayout / 100 * 12 / players + 2) per start.
	double share = FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(seed.TiberiumLayout), 0.01), 12.0); // +0x58; 0x7E3808, 0x7ED8D8
	share = FPU::Chop_Add(FPU::Chop_Divide(share, static_cast<double>(seed.NumPlayers)), 2.0); // +0x50; 0x7E1708
	int wanted = FPU::Ftol(FPU::Chop_Multiply(share, static_cast<double>(starts))); // 0x7C5F00
	if (starts == 0 && candidates->Count > 0) {
		wanted = candidates->Count;
	}
	if (wanted > candidates->Count || wanted == 0) {
		if (starts == 0) {
			return nullptr;
		}
		wanted = candidates->Count;
	}
	auto * const spots = new DynamicVectorClass<CellStruct>(0, nullptr); // 0x18 bytes; 0x42FCB0, growth 10
	// The first spot: the first cell of the farthest pair (quirk: the pair's
	// first, i, is kept, not the far one).
	int first = -1;
	double farthest = -1.0;
	for (int i = 0; i < candidates->Count - 1; ++i) {
		for (int j = i + 1; j < candidates->Count; ++j) {
			double const distance = SpotDistance(candidates->Items[i], candidates->Items[j]);
			// The original also asks j != 0, always true here.
			if (distance > farthest) {
				farthest = distance;
				first = i;
			}
		}
	}
	if (first == -1) {
		// Fewer than two candidates: the first one, if any, and no more.
		if (candidates->Count != 0) {
			spots->AddItem(candidates->Items[0]); // in line
		}
		return spots;
	}
	spots->AddItem(candidates->Items[first]);
	// Then, until enough, the candidate farthest from its nearest spot.
	while (spots->Count < wanted) {
		double best = -1.0;
		int pick = -1;
		for (int i = 0; i < candidates->Count; ++i) {
			double nearest = 9999999.0;
			for (int k = 0; k < spots->Count; ++k) {
				double const distance = SpotDistance(candidates->Items[i], spots->Items[k]);
				if (distance < nearest) {
					nearest = distance;
				}
			}
			if (best < nearest) {
				best = nearest;
				pick = i;
			}
		}
		// pick is never -1 here: candidates are never empty when more
		// spots are wanted than there are.
		spots->AddItem(candidates->Items[pick]);
	}
	return spots;
}

// gamemd 0x594870 MapRegionClass::PlaceStarts(int) (?)
void MapRegionClass::PlaceStarts(int first)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	// The candidates must lie four cells inside the visible part of the map.
	RectangleStruct const box{map.VisibleRect.X + 4, map.VisibleRect.Y + 4, map.VisibleRect.Width - 8,
		map.VisibleRect.Height - 8}; // +0xFC (0x87F8E4)
	DynamicVectorClass<CellStruct> candidates(0, nullptr); // 0x42FCB0, growth 10
	int const extra = MapSeed_DrawScaled(6.984919311242392e-10, 0.0, 2); // 3 / (2^32 - 1): 0 .. 2, 0x7ED8C0
	int const limit = extra + unknown_20 * 15; // +0x20
	for (int tries = 0; candidates.Count < limit && tries < 300; ++tries) {
		CellStruct const cell = Cells.Items[MapSeed_DrawIndex(Cells.Count)]; // +0x2C, +0x38
		RectangleStruct square{cell.X - 3, cell.Y - 3, 6, 6};
		if (RMG::CanPaveRect(&square, false, false) && map.IsWithinRect(box, cell, true)) { // 0x5A7250; 0x578640
			candidates.AddItem(cell); // in line
		}
	}
	DynamicVectorClass<CellStruct> * const spots = SpreadStarts(&candidates); // 0x594F40
	if (spots == nullptr) {
		return;
	}
	ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230
	CellStruct const none = RMG::NoCell; // 0xABE300
	for (int i = 0; i < 8; ++i) {
		scenario->HouseHomeCells[i] = none; // +0x11C0
	}
	for (int i = 0; i < unknown_20; ++i) {
		scenario->SetWaypoint(first + i, spots->Items[i]); // 0x68BF50
		CellStruct waypoint;
		scenario->GetWaypointCoords(&waypoint, first + i); // 0x68BCC0
		map.GetCellAt(waypoint)->Flags |= 4; // 0x5657A0; +0x140
		// Quirk: from 0 for every region, not from `first`, so only the
		// last region's starts are left here (FindStarts writes them all
		// again afterwards).
		scenario->HouseHomeCells[i] = spots->Items[i];
	}
	// The starts taken off the front of the list (RemoveItem(0), in line).
	for (int i = 0; i < unknown_20; ++i) {
		if (spots->Count > 0) {
			spots->RemoveItem(0);
		}
	}
	delete SpareStarts; // slot 0, flag 1
	SpareStarts = spots; // +0x00
}

// gamemd 0x595400 MapRegionClass::PlaceTechBuilding() (?)
void MapRegionClass::PlaceTechBuilding()
{
	HouseClass * const neutral = HouseClass::FindByCountryIndex(HouseTypeClass::FindIndexOfName("Neutral")); // 0x5117D0, 0x502D30
	// One of the rules' NeutralTechBuildings at random (the draw only when
	// operator new answers).
	DynamicVectorClass<BuildingTypeClass *> const & types = RulesClass::Instance->NeutralTechBuildings; // 0x8871E0; +0xADC
	BuildingClass * const building = new BuildingClass(types.Items[MapSeed_DrawIndex(types.Count)], neutral); // 0x720 bytes; 0x43B740
	for (int tries = 0; tries <= 99; ++tries) {
		CellStruct const cell = Cells.Items[MapSeed_DrawIndex(Cells.Count)]; // +0x2C, +0x38
		if (TryTechBuilding(building, cell)) {
			return;
		}
	}
	delete building; // slot 8 (+0x20), flag 1
}

// gamemd 0x594B50 RMG::CreateStarts() (?)
bool RMG::CreateStarts()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	MapSeedClass const & seed = MapSeedClass::Instance; // 0xABDFD8
	// The smallest region kept: 3 % of the map's cells, at least 400.
	double least = FPU::Chop_Multiply(static_cast<double>(seed.unknown_184) * static_cast<double>(seed.unknown_180), 0.03); // +0x184, +0x180; 0x7ED8D0
	if (!(400.0 <= least)) { // 0x7ED8C8
		least = 400.0;
	}
	int const smallest = FPU::Ftol(least); // 0x7C5F00
	// The ground units' zone type of each MapType (a table on the stack:
	// 5 for the water maps 0 .. 2, 0 for the land maps 3 and 4) and the
	// largest zone of the map (Update_Pathfinding_1).
	static int const ZoneTypes[5] = {5, 5, 5, 0, 0};
	MovementZone const zoneType = static_cast<MovementZone>(ZoneTypes[seed.MapType]); // +0x3C (0xABE014)
	unsigned const largest = map.Update_Pathfinding_1(); // 0x56C510
	int const zone = map.MovementZones[static_cast<int>(zoneType)][largest]; // +0x18, unsigned short
	MapRegionClass::DeleteAll(); // 0x58CE90
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		if (IsInsideMap(cell->MapCoords) && Cells[RecordIndex(cell->MapCoords)].MapRegionIndex == -1 // 0x5AC230
			&& cell->Passability == 0 && static_cast<int>(map.GetMovementZoneType(cell->MapCoords, zoneType, false)) == zone) { // +0x4C; 0x56D230
			GrowZoneRegion(cell, zoneType, zone); // 0x594420
		}
	}
	// The regions too small dropped (from the last; the count is the one
	// before, kept for the sort keys).
	int const regions = MapRegionClass::Array.Count; // 0xABDFA0
	for (int i = regions - 1; i >= 0; --i) {
		MapRegionClass * const region = MapRegionClass::Array.Items[i];
		// (The original reads the count before it tests the pointer.)
		if (region != nullptr && region->NumValidCells < smallest) {
			delete region; // 0x58C070, then operator delete
		}
	}
	// The regions in order of size, the largest first (an IndexClass keyed
	// on (500000 - NumValidCells) * regions + ArrayIndex, sorted with the
	// CRT qsort, 0x5AD9C0 comparing the keys), copied into a list.
	DynamicVectorClass<MapRegionClass *> order(0, nullptr); // 0x5AD740, vtable 0x7ED858, growth 10
	order.VectorClass<MapRegionClass *>::Clear(); // 0x5AC790
	IndexClass<MapRegionClass *> index;
	for (int i = 0; i < MapRegionClass::Array.Count; ++i) {
		MapRegionClass * const region = MapRegionClass::Array.Items[i];
		index.Add_Index((500000 - region->NumValidCells) * regions + region->ArrayIndex, region); // in line, 0x5AD930
	}
	for (int i = 0; i < index.IndexCount; ++i) {
		index.Sort_Table(); // in line: qsort 0x7C8B48 once
		order.AddItem(index.IndexTable[i].Data); // in line
	}
	// The players shared out by size: each region its rounded part of
	// NumPlayers by the running total of cells, the last the rest.
	int total = 0;
	for (int i = 0; i < order.Count; ++i) {
		total += order.Items[i]->NumValidCells;
	}
	int const players = seed.NumPlayers; // +0x50 (0xABE028)
	int given = 0;
	int running = 0;
	for (int i = 0; i < order.Count; ++i) {
		MapRegionClass * const region = order.Items[i];
		running += region->NumValidCells;
		int share;
		if (i == order.Count - 1) {
			share = players - given;
		} else {
			double part = FPU::Chop_Divide(static_cast<double>(running), static_cast<double>(total));
			part = FPU::Chop_Add(FPU::Chop_Multiply(part, static_cast<double>(players)), 0.5); // 0x7E1738
			share = FPU::Ftol(FPU::Chop_Subtract(part, static_cast<double>(given)));
		}
		region->unknown_20 = share; // +0x20
		given += share;
	}
	int first = 0;
	for (int i = 0; i < order.Count; ++i) {
		order.Items[i]->PlaceStarts(first); // 0x594870
		first += order.Items[i]->unknown_20;
	}
	// On the island maps (MapType 0) half the regions without a start get a
	// tech building.
	if (seed.MapType == 0) {
		for (int i = 0; i < order.Count; ++i) {
			if (order.Items[i]->unknown_20 != 0) {
				continue;
			}
			double const draw = FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())), 2.3283064370807974e-10); // 0x65C780; 0x7ED898
			if (draw < 0.5) { // 0x7E1738
				order.Items[i]->PlaceTechBuilding(); // 0x595400
			}
		}
	}
	FindStarts(); // 0x58B820
	return true; // the index's table freed (operator delete), the list destroyed
}

// gamemd 0x5A1FB0 MapSeedClass::ClearStartAreas() (?)
bool MapSeedClass::ClearStartAreas()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	for (int player = 0; player < NumPlayers;) { // +0x50
		CellStruct start;
		ScenarioClass::Instance->GetWaypointCoords(&start, player); // 0xA8B230; 0x68BCC0
		// 800 heap nodes (0x1900 bytes) and a heap of 800 (0x14 bytes, the
		// node list 0xC84 bytes, cleared). A node is written for every cell
		// met, past the 800th when more are met (up to 1 + 400 * 8 can be).
		int room = 800;
		if constexpr (Fixes::Enabled) {
			// FIX MapSeedStartNodeBound: the executable writes the nodes
			// past its block of 800 when more cells are met (a write
			// outside the block); this makes room for all of them, so
			// whatever stays inside the block is unchanged.
			room = 1 + 400 * 8;
		}
		auto * const nodes = new PriorityQueueNode[room]();
		auto * const queue = new PriorityQueueClass;
		queue->Count = 0;
		queue->Capacity = 800;
		// 0xC84 bytes in the executable: 801 slots of 4 bytes; sized here by
		// the host's pointer.
		queue->Nodes = static_cast<PriorityQueueNode **>(
			::operator new((static_cast<std::size_t>(queue->Capacity) + 1) * sizeof(PriorityQueueNode *)));
		for (int i = 0; i <= queue->Capacity; ++i) {
			queue->Nodes[i] = nullptr;
		}
		queue->LMost = nullptr;
		queue->RMost = reinterpret_cast<PriorityQueueNode *>(~static_cast<std::uintptr_t>(0));
		map.CellIteratorReset(); // 0x578350
		for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
			RMG::Cells[RecordIndex(cell->MapCoords)].unknown_3C = 0; // +0x3C
		}
		++player;
		queue->Clear(); // in line
		int used = 0;
		std::memcpy(&nodes[used].Unknown00, &start, sizeof(start));
		nodes[used].Key = 0.0f;
		++used;
		RMG::Cells[RecordIndex(start)].unknown_3C = player;
		queue->Insert(&nodes[0]); // in line
		// From the start outward by distance: up to 400 cells are kept
		// clear (+0x45), their blank neighbours inside the map queued.
		PriorityQueueNode * node = queue->Pop(); // in line
		for (int kept = 0; node != nullptr && kept < 400; ++kept) {
			CellStruct cell;
			std::memcpy(&cell, &node->Unknown00, sizeof(cell));
			RMG::Cells[RecordIndex(cell)].unknown_bool_45 = true;
			for (int facing = 0; facing < 8; ++facing) {
				CellStruct const near = cell + Unsorted::AdjacentCell[facing & 7]; // 0x42D510; 0x89F688
				if (!RMG::IsInsideMap(near) || RMG::Cells[RecordIndex(near)].unknown_3C != 0) { // in line
					continue;
				}
				if (!map.GetCellAt(near)->Tile_Is_Blank()) { // 0x5657A0; 0x486380
					continue;
				}
				PriorityQueueNode * const next = &nodes[used++];
				std::memcpy(&next->Unknown00, &near, sizeof(near));
				int const dx = near.X - start.X;
				int const dy = near.Y - start.Y;
				next->Key = FPU::Chop_To_Float(Math::sqrt(static_cast<double>(dy * dy + dx * dx))); // 0x4CAC40
				RMG::Cells[RecordIndex(near)].unknown_3C = player;
				queue->Insert(next); // in line
			}
			node = queue->Pop(); // 0x5AC960
		}
		delete[] nodes; // operator delete
		delete queue; // 0x5AC340
	}
	return true;
}

// gamemd 0x5A95B0 MapSeedClass::PlaceTechBuildings() (?)
void MapSeedClass::PlaceTechBuildings()
{
	if (MapType == 2) { // +0x3C
		// 0 .. 2 rounds of a tech building in every region with a start.
		int rounds = MapSeed_DrawScaled(6.984919311242392e-10, 0.0, 2); // 3 / (2^32 - 1), 0x7ED8C0
		for (; rounds > 0; --rounds) {
			for (int i = 0; i < MapRegionClass::Array.Count; ++i) { // 0xABDFA0
				if (MapRegionClass::Array.Items[i]->unknown_20 > 0) { // +0x20
					MapRegionClass::Array.Items[i]->PlaceTechBuilding(); // 0x595400
				}
			}
		}
		return;
	}
	// Else 0 .. 4 tech buildings anywhere on blank ground.
	MapClass & map = MapClass::Instance; // 0x87F7E8
	HouseClass * const neutral = HouseClass::FindByCountryIndex(HouseTypeClass::FindIndexOfName("Neutral")); // 0x5117D0, 0x502D30
	int count = MapSeed_DrawScaled(1.1641532185403987e-09, 0.0, 4); // 5 / (2^32 - 1), 0x7EDAB0
	for (; count > 0; --count) {
		DynamicVectorClass<BuildingTypeClass *> const & types = RulesClass::Instance->NeutralTechBuildings; // 0x8871E0; +0xADC
		BuildingClass * const building = new BuildingClass(types.Items[MapSeed_DrawIndex(types.Count)], neutral); // 0x720 bytes; 0x43B740
		bool placed = false;
		for (int tries = 0; !placed; ++tries) {
			if (tries >= 100) {
				delete building; // slot 8 (+0x20), flag 1
				break;
			}
			// A random record with a cell other than (0, 0) whose cell is
			// blank; after 200 records (0, 0) itself.
			CellStruct cell;
			int records = 0;
			for (;;) {
				int index;
				do {
					index = MapSeed_RandomRanged(0, AStarClass::MapCellDimension * AStarClass::MapCellDimension - 1); // 0x598030
				} while (RMG::Cells[index].Coords == CellStruct(0, 0)); // 0x42D470, 0x50E470
				++records;
				cell = RMG::Cells[index].Coords;
				if (records > 200) {
					cell = CellStruct(0, 0);
					break;
				}
				if (map.GetCellAt(cell)->Tile_Is_Blank()) { // 0x5657A0; 0x486380
					break;
				}
			}
			placed = TryTechBuilding(building, cell);
		}
	}
}

// gamemd 0x594700 RMG::RegrowZoneRegions(MovementZone, int) (?)
void RMG::RegrowZoneRegions(MovementZone zoneType, int zone)
{
	MapRegionClass::DeleteAll(); // 0x58CE90's code in line
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		if (IsInsideMap(cell->MapCoords) && Cells[RecordIndex(cell->MapCoords)].MapRegionIndex == -1 // in line; 0xABED10, +0x38
			&& cell->Passability == 0 && map.GetMovementZoneType(cell->MapCoords, zoneType, false) == zone) { // +0x4C; 0x56D230
			GrowZoneRegion(cell, zoneType, zone); // 0x594420
		}
	}
}
