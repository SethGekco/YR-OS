#include "mapseed/rmgroads.h"

#include "astar/astarclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"
#include "platform/time.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/priorityqueue.h"
#include "runtime/randomizer.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>

// The random-map generator's towns and dirt roads (wave 23a): a town grown
// from a cell as a patch of pavement, its streets, buildings and people,
// the dirt roads laid piece by piece from a junction, the abandoned
// buildings and civilians beside them, and the lamps round the starts.
// Ghidra FUN_ functions of the generator's code, named by behavior.

namespace {

RMGCellDataStruct & Record(CellStruct const & cell)
{
	return RMG::Cells[cell.Y * AStarClass::MapCellDimension + cell.X]; // 0xABED10, 0x89C2DC
}

CellStruct NodeCell(PriorityQueueNode const * node)
{
	CellStruct cell;
	std::memcpy(&cell, &node->Unknown00, sizeof(cell));
	return cell;
}

void SetNodeCell(PriorityQueueNode * node, CellStruct const & cell)
{
	std::memcpy(&node->Unknown00, &cell, sizeof(cell));
}

// The heap GrowTown builds in line (0x14 bytes from operator new): no left
// or right node yet, `capacity` slots (and slot 0) cleared, emptied.
PriorityQueueClass * NewQueue(int capacity)
{
	auto * const queue = new PriorityQueueClass;
	queue->LMost = nullptr;
	queue->RMost = reinterpret_cast<PriorityQueueNode *>(~static_cast<std::uintptr_t>(0));
	queue->Count = 0;
	queue->Capacity = capacity;
	// capacity * 4 + 4 bytes in the executable: capacity + 1 slots of 4
	// bytes; sized here by the host's pointer.
	queue->Nodes = static_cast<PriorityQueueNode **>(
		::operator new((static_cast<std::size_t>(capacity) + 1) * sizeof(PriorityQueueNode *)));
	for (int i = 0; i <= queue->Capacity; ++i) {
		queue->Nodes[i] = nullptr;
	}
	queue->Clear(); // in line
	return queue;
}

// The pop GrowTown inlines: the top node, the last one moved up to its
// place (its slot cleared, Count one less) and sunk with SiftDown(1)
// (0x5AD870); null for an empty heap.
PriorityQueueNode * PopTop(PriorityQueueClass & queue)
{
	if (queue.Count == 0) {
		return nullptr;
	}
	PriorityQueueNode * const top = queue.Nodes[1];
	queue.Nodes[1] = queue.Nodes[queue.Count];
	queue.Nodes[queue.Count] = nullptr;
	--queue.Count;
	queue.SiftDown(1);
	return top;
}

// A Gaussian deviate (MapSeedGaussian, 0xABDFB8) times `spread` plus
// `middle`, drawn again until it lies within `low` .. `high`.
double DrawWithin(double spread, double middle, double low, double high)
{
	double value;
	do {
		value = FPU::Chop_Add(FPU::Chop_Multiply(MapSeedGaussian.Next(), spread), middle); // 0x5980C0
	} while (value < low || value > high);
	return value;
}

// The in-line coin of the street builder: a draw of 0 or 1 (2 / (2^32 -
// 1), 0x7ED8B0).
int Coin()
{
	return MapSeed_DrawScaled(4.656612874161595e-10, 0.0, 1);
}

CoordStruct Centre(CellStruct const & cell)
{
	return CoordStruct{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
}

// The civilian the people placers make for a drawn kind: the first three
// names are infantry (0x6F0 bytes, 0x517A50), the others vehicles (0x8E8
// bytes, 0x7353C0), owned by `owner`. A name the rules do not know
// (FindIndex -1) reads the type list's entry -1, as in the executable
// (FIX MapSeedTownUnknownType: makes nothing).
TechnoClass * MakeCivilian(int kind, char const * name, HouseClass * owner)
{
	if (kind <= 2) {
		int const index = InfantryTypeClass::FindIndex(name); // 0x523C90
		if constexpr (Fixes::Enabled) {
			if (index < 0) {
				return nullptr; // FIX MapSeedTownUnknownType (entry -1 read)
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Alpha4 PlaceUrbanAreas (1.07): a name the rules lack
			// makes nothing.
			if (index < 0) {
				return nullptr;
			}
		}
		return new InfantryClass(InfantryTypeClass::Array.Items[index], owner); // 0xA8E34C, unchecked
	}
	int const index = UnitTypeClass::FindIndex(name); // 0x747370
	if constexpr (Fixes::Enabled) {
		if (index < 0) {
			return nullptr; // FIX MapSeedTownUnknownType (entry -1 read)
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha4 PlaceUrbanAreas (1.07): a name the rules lack
		// makes nothing.
		if (index < 0) {
			return nullptr;
		}
	}
	return new UnitClass(UnitTypeClass::Array.Items[index], owner); // 0xA83CE4, unchecked
}

// One try of the people placers at `cell`: inside the usable area (levels
// checked) and nothing standing there, the civilian is unlimboed at the
// cell's centre facing a drawn eighth of a turn (0 .. 7, 8 / (2^32 - 1),
// 0x7EDB08, times 32); placed, its health is the type's Strength and it
// is marked as changed.
bool TryCivilian(TechnoClass * techno, CellStruct const & cell)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	if (!map.IsWithinUsableArea(cell, true) || map.GetCellAt(cell)->FirstObject != nullptr) { // 0x578460; 0x5657A0; +0xE4
		return false;
	}
	int const facing = MapSeed_DrawScaled(1.862645149664638e-09, 0.0, 7);
	if (!techno->Unlimbo(Centre(cell), static_cast<DirType>(facing << 5))) { // slot 54 (+0xD8)
		return false;
	}
	int const strength = techno->GetTechnoType()->Strength; // slot 33 (+0x84); +0xA0
	techno->Health = strength;          // +0x6C
	techno->EstimatedHealth = strength; // +0x70
	techno->Mark(MarkType::Change);     // slot 73 (+0x124)
	return true;
}

// The cell of lamp `i` of `count` round `cell`: 2048 leptons from the
// cell's centre at i / count of a turn plus `turn`, the angle passed
// through the game's 16-bit direction (less a quarter turn, times -65536 /
// (2 pi) less 0x3FFF, the short's value times -2 pi / 65536); the
// position's cell (leptons / 256 toward zero).
CellStruct LampCell(CellStruct const & cell, int i, int count, double turn)
{
	double const y0 = static_cast<double>(cell.Y * 256 + 128);
	double const x0 = static_cast<double>(cell.X * 256 + 128);
	double angle = FPU::Chop_Multiply(static_cast<double>(i), 6.283185307179586); // 0x7E3CC0
	angle = FPU::Chop_Divide(angle, static_cast<double>(count));
	angle = FPU::Chop_Add(angle, turn);
	angle = FPU::Chop_Subtract(angle, 1.5707963267948966); // 0x7E2820
	int const binary = FPU::Ftol(FPU::Chop_Multiply(angle, -10430.060040584269)); // 0x7E2818
	double const radians = FPU::Chop_Multiply(static_cast<double>(static_cast<short>(binary) - 0x3FFF),
		-9.587672516830327e-05); // 0x7E2810
	int const y = FPU::Ftol(FPU::Chop_Subtract(y0, FPU::Chop_Multiply(Math::sin(radians), 2048.0))); // 0x4CACB0; 0x7EDB30
	int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(radians), 2048.0), x0)); // 0x4CAD00
	return CellStruct{static_cast<short>(x / 256), static_cast<short>(y / 256)};
}

// The dirt-road builder's queue (0x5A89D0 keeps it on its stack, 0x6058
// bytes): a ring of 1024 entries with the time each was put in.
struct RoadQueue
{
	int Count = 0;
	int Head = 0;
	int Tail = 0;
	RMGRoadStep Steps[1024]; // each built by RMGRoadStep() (0x5A99B0)
	unsigned Times[1024] = {};

	// An entry put in at the tail when the ring is not full (in line); its
	// time (timeGetTime, 0x7E1530) is never read.
	void Add(RMGRoadStep const & step)
	{
		if (Count >= 1024) {
			return;
		}
		Steps[Tail] = step;
		Times[Tail] = Platform_TimeGetTime();
		Tail = (Tail + 1) & 0x3FF;
		++Count;
	}

	// The head entry taken off, when there is one (in line).
	void Drop()
	{
		if (Count != 0) {
			Head = (Head + 1) & 0x3FF;
			--Count;
		}
	}
};

} // namespace

// gamemd 0x5A5360 RMG::GrowTown(CellStruct const *, int) (?)
DynamicVectorClass<CellStruct> * RMG::GrowTown(CellStruct const * start, int size)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	// The nodes, handed out in order: size * 10 of them (operator new, 8
	// bytes each), and the heap of as many (size * 10 * 4 + 4 bytes). The
	// caller's sizes are 100 .. 2000.
	std::size_t nodeCount = static_cast<std::size_t>(size * 10);
	int queueCapacity = size * 10;
	if constexpr (Fixes::Enabled) {
		// FIX MapSeedTownNoNodes: for a size of 0 or less the executable
		// writes the start's node into an empty block, and for a negative
		// one asks for a heap of a huge size and fills it (faults); this
		// keeps one node and no negative capacity.
		nodeCount = static_cast<std::size_t>(std::max(size * 10, 1));
		queueCapacity = std::max(size * 10, 0);
	}
	std::vector<PriorityQueueNode> nodes(nodeCount);
	PriorityQueueClass * const queue = NewQueue(queueCapacity);
	int taken = 0;
	// Every cell's record: +0x3C cleared (it marks the cells met).
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		Record(cell->MapCoords).unknown_3C = 0; // +0x24
	}
	PriorityQueueNode * const first = &nodes[0];
	SetNodeCell(first, *start);
	first->Key = 0.0f;
	Record(*start).unknown_3C = 1;
	int used = 1;
	queue->Insert(first); // in line
	PriorityQueueNode * current = PopTop(*queue);
	// The town's cells (0x18 bytes; VectorClass(0, nullptr), 0x42FCB0, its
	// increment of 10 replaced).
	auto * const list = new DynamicVectorClass<CellStruct>(0, nullptr);
	list->CapacityIncrement = size + 2;
	if (size > 0) {
		// The nearest cells first (the larger of the steps across and down
		// from the start, plus a draw of 0 .. 3): each paved and listed,
		// its blank neighbours inside the generator's map with no overlay,
		// not met and not kept clear for a start (+0x45) queued.
		while (current != nullptr) {
			CellStruct const at = NodeCell(current);
			map.GetCellAt(at)->IsoTileTypeIndex = IsometricTileTypeClass::PaveTile; // 0x5657A0; +0x38; 0xABC2B0
			list->AddItem(at); // in line
			for (int facing = 0; facing < 8; ++facing) {
				CellStruct const next = at + Unsorted::AdjacentCell[facing & 7]; // 0x42D510; 0x89F688
				if (!IsInsideMap(next)) { // in line
					continue;
				}
				CellClass * const cell = map.GetCellAt(next);
				if (!cell->Tile_Is_Blank() || cell->OverlayTypeIndex != -1) { // 0x486380; +0x44
					continue;
				}
				RMGCellDataStruct & record = Record(next);
				if (record.unknown_3C == 1 || record.unknown_bool_45) {
					continue;
				}
				PriorityQueueNode * const node = &nodes[used];
				SetNodeCell(node, next);
				int const across = std::abs(start->X - next.X);
				int const down = std::abs(start->Y - next.Y);
				int const reach = across > down ? across : down;
				double const jitter = FPU::Chop_Multiply(
					FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())), 3.0), // 0x65C780; 0x7ED818
					2.3283064370807974e-10); // 0x7ED898
				node->Key = FPU::Chop_To_Float(FPU::Chop_Add(jitter, static_cast<double>(reach)));
				record.unknown_3C = 1;
				++used;
				queue->Insert(node); // in line
			}
			++taken;
			current = PopTop(*queue);
			if (taken >= size) {
				break;
			}
		}
	}
	delete queue; // its slot block (0x7C8B3D), then the queue; the nodes go with `nodes`
	// Kept when more than 100 cells were taken and they fill more than
	// 1 / 1.6 of their bounding rectangle; else the pavement is taken back
	// (tile 0xFFFF, from the last cell) and the list deleted.
	RectangleStruct rect;
	CellsRect(&rect, *list); // 0x5A7640
	if (taken <= 100
		|| !(FPU::Chop_Multiply(static_cast<double>(list->Count), 1.6) > static_cast<double>(rect.Width * rect.Height))) { // 0x7EDB00
		for (int i = list->Count - 1; i >= 0; --i) {
			map.GetCellAt(list->Items[i])->IsoTileTypeIndex = 0xFFFF;
		}
		delete list; // slot 0, flag 1
		return nullptr;
	}
	// From the last cell to the first, one next to a cell inside the map
	// that is not pavement is taken off the list (in line). Quirk: the
	// facings after the first such neighbour go on testing the old cell's
	// neighbours and take off what moved into its place, while the index
	// is below the count.
	for (int i = list->Count - 1; i >= 0; --i) {
		CellStruct const at = list->Items[i];
		for (int facing = 0; facing < 8; ++facing) {
			CellStruct const next = at + Unsorted::AdjacentCell[facing & 7];
			if (IsInsideMap(next) && map.GetCellAt(next)->IsoTileTypeIndex != IsometricTileTypeClass::PaveTile
				&& i < list->Count) {
				list->RemoveItem(i); // in line
			}
		}
	}
	for (int i = 0; i < list->Count; ++i) {
		Record(list->Items[i]).unknown_bool_45 = true;
	}
	// Count / 3 rounds of a MiscPaveTile at a drawn cell of the list: one
	// of the first four 1 x 1 pieces (0 .. 3) anywhere, the three 2 x 2
	// ones (4 .. 6) only where the 2 x 2 cells from it are kept (+0x45)
	// and paved.
	for (int rounds = list->Count / 3; rounds > 0; --rounds) {
		CellStruct const at = list->Items[MapSeed_DrawIndex(list->Count)];
		int const piece = MapSeed_DrawScaled(1.6298145059565582e-09, 0.0, 6); // 7 / (2^32 - 1), 0x7EDAF8
		bool fits = true;
		if (piece > 3) {
			for (int dx = 0; dx < 2; ++dx) {
				for (int dy = 0; dy < 2; ++dy) {
					CellStruct const cell{static_cast<short>(at.X + dx), static_cast<short>(at.Y + dy)};
					if (!Record(cell).unknown_bool_45
						|| map.GetCellAt(cell)->IsoTileTypeIndex != IsometricTileTypeClass::PaveTile) {
						fits = false;
					}
				}
			}
		}
		if (fits) {
			PlaceTile(IsometricTileTypeClass::MiscPaveTile + piece, at, -1, -1); // 0xAA10A4; 0x5A6C10
		}
	}
	return list;
}

// gamemd 0x5A5B50 RMG::PaveTown(DynamicVectorClass<CellStruct> const &) (?)
void RMG::PaveTown(DynamicVectorClass<CellStruct> const & cells)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	int const roads = IsometricTileTypeClass::PavedRoads;  // 0xABBEC8
	int const ends = IsometricTileTypeClass::PavedRoadEnds; // 0xABBEC4
	int const medians = IsometricTileTypeClass::Medians;   // 0xAA0E20
	RectangleStruct rect;
	CellsRect(&rect, cells); // 0x5A7640
	// The streets across (east, direction 2): every two rows from the
	// rectangle's top plus 2 while more than 3 rows are left; a street
	// laid takes ten rows.
	if (rect.Height > 5) {
		CellStruct from{static_cast<short>(rect.X), static_cast<short>(rect.Y + 2)};
		int left = rect.Height - 2;
		while (left > 3) {
			CellStruct start;
			CellStruct end;
			PaveStart(&start, &from, &rect, 2); // 0x5A6D80
			PaveReach(&end, &start, &rect, 2);  // 0x5A7070
			if (end == CellStruct(0, 0) || from == CellStruct(0, 0) || end.X - from.X < 6) { // 0x50E470
				from.Y += 2;
				left -= 2;
				continue;
			}
			// The west end: a junction piece three cells back when 4 x 3
			// cells there can be paved and a coin says so, else a road end.
			RectangleStruct const west{start.X - 4, start.Y, 4, 3};
			if (CanPaveRect(&west, false, false) && Coin() != 0) { // 0x5A7250
				PlaceTile(roads + 9, CellStruct(static_cast<short>(start.X - 3), start.Y), -1, -1); // 0x5A6C10
			} else {
				PlaceTile(ends + 2, start, -1, -1);
			}
			for (int i = 0; i < end.X - start.X - 1; ++i) {
				PlaceTile(roads, CellStruct(static_cast<short>(start.X + i + 1), start.Y), -1, -1);
			}
			RectangleStruct const east{end.X, end.Y, 4, 3};
			if (CanPaveRect(&east, false, false) && Coin() != 0) {
				PlaceTile(roads + 10, end, -1, -1);
			} else {
				PlaceTile(ends, end, -1, -1);
			}
			left -= 10;
			from.Y += 10;
		}
	}
	// The streets down (south, direction 4): every two columns from the
	// rectangle's left plus 5; a street laid takes ten columns. Quirk: the
	// columns left are counted from the height less 5, not the width.
	if (rect.Width > 8) {
		CellStruct from{static_cast<short>(rect.X + 5), static_cast<short>(rect.Y)};
		int left = rect.Height - 5;
		while (left > 3) {
			CellStruct start;
			CellStruct end;
			PaveStart(&start, &from, &rect, 4);
			PaveReach(&end, &start, &rect, 4);
			if (end == CellStruct(0, 0) || from == CellStruct(0, 0) || end.Y - from.Y < 6) {
				from.X += 2;
				left -= 2;
				continue;
			}
			// The street walks down from `start` (its Y moved in place) to
			// the row of `end`. `open`: a street piece is laid and the walk
			// goes on with it; `median` and `fresh`: a median runs down the
			// middle, just begun.
			short const x = start.X;
			bool open = false;   // the walk's +0x1B flag
			bool median = false; // +0x1A
			bool fresh = false;  // +0x27
			bool first = true;
			bool close = true;
			if (start.Y < end.Y) {
				do {
					short const y = start.Y;
					if (!open) {
						if (end.Y - y < 2) {
							close = false; // no closing piece
							break;
						}
						RectangleStruct const above{x, y - 3, 3, 4};
						if (first && CanPaveRect(&above, false, false) && Coin() != 0) {
							PlaceTile(roads + 13, CellStruct(x, static_cast<short>(y - 3)), -1, -1);
							open = true;
						} else if (IsRoadSquare(&above)) { // 0x5A76E0
							PlaceTile(roads + 5, CellStruct(x, static_cast<short>(y - 3)), -1, -1);
							PlaceTile(roads + 1, start, -1, -1);
							open = true;
						} else {
							RectangleStruct const here{x, y, 3, 2};
							if (CanPaveRect(&here, false, false)) {
								PlaceTile(ends + 1, start, -1, -1);
								open = true;
							}
						}
					} else {
						RectangleStruct const row{x, y, 3, 1};
						if (CanPaveRect(&row, false, false)) {
							PlaceTile(roads + 1, start, -1, -1);
							if (median) {
								if (fresh) {
									PlaceTile(medians + 5, CellStruct(static_cast<short>(x + 1), y), -1, -1);
									fresh = false;
								} else {
									PlaceTile(medians + 4, CellStruct(static_cast<short>(x + 1), y), -1, -1);
								}
							}
						} else {
							if (median) {
								PlaceTile(medians + 3, CellStruct(static_cast<short>(x + 1), static_cast<short>(y - 1)), -1, -1);
								median = false;
							}
							RectangleStruct const block{x, y, 3, 4};
							if (IsRoadSquare(&block)) {
								if (end.Y - y < 4) {
									PlaceTile(roads + 7, start, -1, -1);
									close = false; // no closing piece
									break;
								}
								RectangleStruct const below{x, y + 3, 3, 2};
								if (CanPaveRect(&below, false, false) && end.Y - y > 5) {
									median = true;
									fresh = true;
								}
								PlaceTile(roads + 3, start, -1, -1);
								RectangleStruct const westSide{x - 1, y, 1, 3};
								if (CanPaveRect(&westSide, true, false)) {
									PlaceTile(medians + 12, CellStruct(static_cast<short>(x - 1), y), -1, -1);
								}
								RectangleStruct const eastSide{x + 3, y, 1, 3};
								if (CanPaveRect(&eastSide, true, false)) {
									PlaceTile(medians + 12, CellStruct(static_cast<short>(x + 3), y), -1, -1);
								}
								start.Y += 2;
							} else {
								// The street ends here: a road end a row up,
								// and the median above it (asked twice
								// before the walk) turned back into street,
								// cell by cell northward.
								PlaceTile(ends + 3, CellStruct(x, static_cast<short>(y - 1)), -1, -1);
								CellClass * cell = map.GetCellAt(CellStruct(static_cast<short>(x + 1), static_cast<short>(y - 2))); // 0x5657A0
								if (cell->Tile_Is_Median() && cell->Tile_Is_Median()) { // 0x486730
									do {
										cell->IsoTileTypeIndex = roads + 1; // +0x38
										cell->SubTileIndex = 1;             // +0x11A
										cell = cell->GetNeighbourCell(FacingType::North); // 0x481810
									} while (cell->Tile_Is_Median());
								}
								open = false;
							}
						}
					}
					first = false;
					++start.Y;
				} while (start.Y < end.Y);
				if (close && median) {
					PlaceTile(medians + 3, CellStruct(static_cast<short>(x + 1), static_cast<short>(start.Y - 1)), -1, -1);
				}
			}
			if (close) {
				RectangleStruct const tail{x, start.Y, 3, 4};
				if (CanPaveRect(&tail, false, false) && Coin() != 0) {
					PlaceTile(roads + 12, start, -1, -1);
				} else {
					PlaceTile(ends + 3, start, -1, -1);
				}
			}
			left -= 10;
			from.X += 10;
		}
	}
}

// gamemd 0x5A6510 RMG::PlaceTownBuildings(DynamicVectorClass<CellStruct> const &) (?)
void RMG::PlaceTownBuildings(DynamicVectorClass<CellStruct> const & cells)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	// Half of a number drawn from Count / 20 .. Count / 10 (MapSeed_
	// RandomRanged's body, in line; halved unsigned).
	int const wanted = static_cast<int>(static_cast<unsigned>(MapSeed_RandomRanged(cells.Count / 20, cells.Count / 10)) >> 1);
	// The names CITY01 .. CITY18 (0x82B138) in a local DynamicVectorClass
	// (VectorClass(0, nullptr), 0x5AD6F0; increment 10; AddItem in line).
	static char const * const Names[18] = {"CITY01", "CITY02", "CITY03", "CITY04", "CITY05", "CITY06", "CITY07", "CITY08",
		"CITY09", "CITY10", "CITY11", "CITY12", "CITY13", "CITY14", "CITY15", "CITY16", "CITY17", "CITY18"};
	DynamicVectorClass<char const *> names(0, nullptr);
	names.CapacityIncrement = 10;
	for (char const * name : Names) {
		names.AddItem(name);
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 'Place Urban Areas' (0.1): its hard-coded
		// structures in place of CITY01 .. CITY18.
		int own = 0;
		if (char const * const * const list = Library::Gamma1::Town_Buildings(own)) {
			names.Count = 0;
			for (int i = 0; i < own; ++i) {
				names.AddItem(list[i]);
			}
		}
	}
	HouseClass * const neutral = HouseClass::FindByCountryIndex(HouseTypeClass::FindIndexOfName("Neutral")); // 0x82BA08; 0x5117D0, 0x502D30
	int placed = 0;
	for (int attempts = 0; placed < wanted && attempts < wanted * 2 && names.Count > 1; ++attempts) {
		int const pick = MapSeed_DrawIndex(names.Count);
		int const index = BuildingTypeClass::FindIndex(names.Items[pick]); // 0x45E7B0
		if constexpr (Fixes::Enabled) {
			// FIX MapSeedTownUnknownType: the executable makes the object
			// of a name the rules do not know from the type list's entry
			// -1 (a read before the list: garbage as the type; the same in
			// MakeCivilian for PlaceTownPeople and PlaceRoadPeople); this
			// makes nothing for it.
			if (index < 0) {
				continue;
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Alpha4 PlaceUrbanAreas (1.07): a name the rules lack
			// makes nothing.
			if (index < 0) {
				continue;
			}
		}
		BuildingClass * const building = new BuildingClass(BuildingTypeClass::Array.Items[index], neutral); // 0x720 bytes; 0x43B740, unchecked
		bool done = false;
		for (int tries = 0; tries < 60 && !done; ++tries) {
			// A drawn cell of the town whose foundation cells are all
			// pavement, empty, not rock and inside the usable area.
			CellStruct const cell = cells.Items[MapSeed_DrawIndex(cells.Count)];
			bool fits = true;
			for (CellStruct const * offset = building->Type->GetFoundationData(true); // +0x520; slot 36 (+0x90)
				!(offset->X == 0x7FFF && offset->Y == 0x7FFF); ++offset) {
				CellStruct const at{static_cast<short>(offset->X + cell.X), static_cast<short>(offset->Y + cell.Y)};
				CellClass * const near = map.GetCellAt(at); // 0x5657A0
				if (!(near->Tile_Is_Pave() || near->Tile_Is_MiscPave()) || near->FirstObject != nullptr // 0x486670, 0x486650; +0xE4
					|| near->Land == LandType::Rock || !map.IsWithinUsableArea(near, true)) { // +0xEC; 0x578540
					fits = false;
					break;
				}
			}
			if (!fits || !building->Unlimbo(Centre(cell), static_cast<DirType>(0))) { // slot 54 (+0xD8)
				continue;
			}
			int const strength = building->Type->Strength; // +0xA0
			building->Health = strength;
			building->EstimatedHealth = strength;
			building->Mark(MarkType::Change); // slot 73 (+0x124)
			++placed;
			done = true;
			// Quirk: the name is taken off only past index 17 (and below
			// the count), which none of the 18 is.
			if (pick > 17 && pick < names.Count) {
				names.RemoveItem(pick); // in line
			}
		}
		if (!done) {
			delete building; // slot 8 (+0x20), flag 1
		}
	}
}

// gamemd 0x5A6920 RMG::PlaceTownPeople(DynamicVectorClass<CellStruct> const &) (?)
void RMG::PlaceTownPeople(DynamicVectorClass<CellStruct> const & cells)
{
	static char const * const Names[7] = {"CIV1", "CIV2", "CIV3", "PICK", "WINI", "BUS", "CAR"}; // 0x82B180
	HouseClass * const neutral = HouseClass::FindByCountryIndex(HouseTypeClass::FindIndexOfName("Neutral")); // 0x82BA08
	// 1 .. 5 civilians (5 / (2^32 - 1), 0x7EDAB0, plus 1.0), tried twice as
	// often; each a drawn kind tried at 60 drawn cells of the town.
	int const count = MapSeed_DrawScaled(1.1641532185403987e-09, 1.0, 5);
	int placed = 0;
	for (int attempts = 0; placed < count && attempts < count * 2; ++attempts) {
		char const * const * own = nullptr;
		int ownCount = 0;
		int ownInfantry = 0;
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 'Place Urban Areas' (0.1): its hard-coded
			// infantry and vehicles, one drawn (kind 0 infantry, 3 a
			// vehicle for MakeCivilian).
			own = Library::Gamma1::Town_People(ownCount, ownInfantry);
		}
		int kind;
		char const * name;
		if (own != nullptr) {
			int const pick = MapSeed_DrawIndex(ownCount);
			name = own[pick];
			kind = pick < ownInfantry ? 0 : 3;
		} else {
			kind = MapSeed_DrawScaled(1.6298145059565582e-09, 0.0, 6); // 7 / (2^32 - 1), 0x7EDAF8
			name = Names[kind];
		}
		TechnoClass * const techno = MakeCivilian(kind, name, neutral);
		if (techno == nullptr) {
			continue;
		}
		bool done = false;
		for (int tries = 0; tries < 60 && !done; ++tries) {
			done = TryCivilian(techno, cells.Items[MapSeed_DrawIndex(cells.Count)]);
		}
		if (done) {
			++placed;
		} else {
			delete techno; // slot 8 (+0x20), flag 1
		}
	}
}

// gamemd 0x5A8720 RMG::PlaceRoadPeople(CellStruct const *) (?)
void RMG::PlaceRoadPeople(CellStruct const * at)
{
	static char const * const Names[6] = {"CIV1", "CIV2", "CIV3", "PICK", "WINI", "CAR"}; // 0x82B240
	HouseClass * const neutral = HouseClass::FindByCountryIndex(HouseTypeClass::FindIndexOfName("Neutral")); // 0x82BA08
	// 1 .. 4 civilians (4 / (2^32 - 1), 0x7EDA38, plus 1.0), tried twice as
	// often; each a drawn kind tried at 60 cells drawn within 8 of `at`.
	int const count = MapSeed_DrawScaled(9.31322574832319e-10, 1.0, 4);
	int placed = 0;
	for (int attempts = 0; placed < count && attempts < count * 2; ++attempts) {
		char const * const * own = nullptr;
		int ownCount = 0;
		int ownInfantry = 0;
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 'Place Urban Areas' (0.1): as PlaceTownPeople.
			own = Library::Gamma1::Town_People(ownCount, ownInfantry);
		}
		int kind;
		char const * name;
		if (own != nullptr) {
			int const pick = MapSeed_DrawIndex(ownCount);
			name = own[pick];
			kind = pick < ownInfantry ? 0 : 3;
		} else {
			kind = MapSeed_DrawScaled(1.3969838622484784e-09, 0.0, 5); // 6 / (2^32 - 1), 0x7EDA40
			name = Names[kind];
		}
		TechnoClass * const techno = MakeCivilian(kind, name, neutral);
		if (techno == nullptr) {
			continue;
		}
		bool done = false;
		for (int tries = 0; tries < 60 && !done; ++tries) {
			// The first draw moves down, the second across (17 / (2^32 -
			// 1), 0x7EDB20: 0 .. 16, less 8).
			int const down = MapSeed_DrawScaled(3.9581209430373555e-09, 0.0, 16);
			int const across = MapSeed_DrawScaled(3.9581209430373555e-09, 0.0, 16);
			CellStruct const cell{static_cast<short>(at->X + across - 8), static_cast<short>(at->Y + down - 8)};
			done = TryCivilian(techno, cell);
		}
		if (done) {
			++placed;
		} else {
			delete techno; // slot 8 (+0x20), flag 1
		}
	}
}

// gamemd 0x5A89D0 RMG::LayDirtRoad(CellStruct const *) (?)
bool RMG::LayDirtRoad(CellStruct const * at)
{
	// The ring is 24 KB; the executable keeps it on its stack (with a
	// stack probe, 0x7CA650), here it is allocated.
	auto const queue = std::make_unique<RoadQueue>();
	int rounds = 0;
	// The first of the 11 junction tiles from a drawn one on that fits at
	// `at` (not looking at marks, cells outside the map allowed).
	int const from = MapSeed_DrawScaled(2.561137080788877e-09, 0.0, 10); // 11 / (2^32 - 1), 0x7EDB28
	int tile = 0;
	bool found = false;
	for (int k = 0; k < 11 && !found; ++k) {
		tile = IsometricTileTypeClass::DirtRoadJunction + (from + k) % 11; // 0xABAD20
		found = TileFits(tile, *at, false, false); // 0x5A7D00
	}
	if (!found) {
		return false;
	}
	RMGRoadStep step;
	step.TileIndex = tile;
	step.Origin = *at;
	step.unknown_08 = 0xFFFF;
	step.unknown_0C = *at;
	step.Joint = -1;
	queue->Add(step);
	if (queue->Count == 0) { // never: the ring was empty
		return false;
	}
	int const curve = IsometricTileTypeClass::DirtRoadCurve;   // 0xABC1D4
	int const slopes = IsometricTileTypeClass::DirtRoadSlopes; // 0xABBEC0
	do {
		if (queue->Count >= 1020) {
			// Nearly full: each queued entry's end piece laid, oldest
			// first (none is 0xFFFF: only the first entry has no end
			// piece, and it is the first taken off), and the road done.
			while (queue->Count != 0) {
				RMGRoadStep const & entry = queue->Steps[queue->Head];
				PlaceTile(entry.unknown_08, entry.unknown_0C, -1, -1); // 0x5A6C10
				queue->Drop();
			}
			return rounds > 1;
		}
		// The head entry: its tile replaces its end piece (unmarked) and
		// each joint but the one it was reached by gets an entry for the
		// cell beyond: an end piece there (a one-joint piece, marked) and,
		// when one fits, a piece that carries the road on (marked; else
		// the entry keeps only the end piece and its joint). A joint with
		// no end piece undoes the tile: cleared, the new entries' marks
		// taken back and the entry's own end piece laid.
		RMGRoadStep const current = queue->Steps[queue->Head];
		bool ok = true;
		int made = 0;
		RMGRoadStep * children = nullptr;
		if (current.TileIndex != 0xFFFF) {
			if (current.unknown_08 != 0xFFFF) {
				MarkTile(current.unknown_08, current.unknown_0C, false); // 0x5A7FA0
			}
			PlaceTile(current.TileIndex, current.Origin, -1, -1);
			int piece = 0;
			if (current.TileIndex >= curve && current.TileIndex < curve + 101) {
				piece = current.TileIndex - curve;
			} else if (current.TileIndex >= slopes && current.TileIndex < slopes + 8) {
				piece = current.TileIndex - slopes + 101;
			}
			RMGRoadPiece const & joints = DirtRoadPieces[piece]; // 0xABE370
			if (joints.Count > 1) {
				children = new RMGRoadStep[joints.Count - (current.Joint != -1 ? 1 : 0)]; // each built in line as RMGRoadStep()
				for (int j = 0; j < joints.Count; ++j) {
					if (j == current.Joint) {
						continue;
					}
					RMGRoadStep & child = children[made];
					RMGRoadJoint const & joint = joints.Joints[j];
					CellStruct const cell{static_cast<short>(current.Origin.X + joint.Offset.X),
						static_cast<short>(current.Origin.Y + joint.Offset.Y)};
					CellStruct const & beyond = Unsorted::AdjacentCell[joint.Side & 7]; // 0x89F688
					CellStruct const next{static_cast<short>(cell.X + beyond.X), static_cast<short>(cell.Y + beyond.Y)};
					int const side = (joint.Side - 4) & 7;
					int endJoint = 0;
					if (!FindRoadPiece(side, next, 1, &child.unknown_08, &child.unknown_0C, &endJoint)) { // 0x5A8F00
						ok = false;
						break;
					}
					if (FindRoadPiece(side, next, 4, &child.TileIndex, &child.Origin, &child.Joint)) {
						MarkTile(child.TileIndex, child.Origin, true);
					} else {
						child.Joint = endJoint;
					}
					MarkTile(child.unknown_08, child.unknown_0C, true);
					++made;
				}
			}
			if (ok) {
				for (int i = 0; i < made; ++i) {
					queue->Add(children[i]);
				}
			}
		}
		if (!ok || current.TileIndex == 0xFFFF) {
			if (current.TileIndex != 0xFFFF) {
				ClearTile(current.TileIndex, current.Origin); // 0x5A7E90
				for (int i = 0; i < made; ++i) {
					if (children[i].TileIndex != 0xFFFF) {
						MarkTile(children[i].TileIndex, children[i].Origin, false);
					}
					if (children[i].unknown_08 != 0xFFFF) {
						MarkTile(children[i].unknown_08, children[i].unknown_0C, false);
					}
				}
			}
			if (current.unknown_08 != 0xFFFF) {
				PlaceTile(current.unknown_08, current.unknown_0C, -1, -1);
			}
		}
		delete[] children; // operator delete (0x7C8B3D)
		queue->Drop();
		++rounds;
	} while (queue->Count != 0);
	return rounds > 1;
}

// gamemd 0x5A82E0 MapSeedClass::PlaceRoadsideBuildings(CellStruct const *) (?)
void MapSeedClass::PlaceRoadsideBuildings(CellStruct const * at)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	// 8 .. 12 buildings (5 / (2^32 - 1), 0x7EDAB0, plus 8.0), tried twice
	// as often, on blank ground at the level of `at`.
	int const count = MapSeed_DrawScaled(1.1641532185403987e-09, 8.0, 12); // 0x7E48E0
	char const level = map.GetCellAt(*at)->Level; // 0x5657A0; +0x11B
	// The names ABAN01 .. ABAN15, CA0001 .. CA0021 (0x82B1B0); the
	// temperate theater (Theater 0) draws from the CA names only. A name
	// placed is taken off and the top of the range lowered.
	int high = 35;
	int const low = Theater == 0 ? 15 : 0; // +0x38
	static char const * const Names[36] = {"ABAN01", "ABAN02", "ABAN03", "ABAN04", "ABAN05", "ABAN06", "ABAN07",
		"ABAN08", "ABAN09", "ABAN10", "ABAN11", "ABAN12", "ABAN13", "ABAN14", "ABAN15", "CA0001", "CA0002", "CA0003",
		"CA0004", "CA0005", "CA0006", "CA0007", "CA0008", "CA0009", "CA0010", "CA0011", "CA0012", "CA0013", "CA0014",
		"CA0015", "CA0016", "CA0017", "CA0018", "CA0019", "CA0020", "CA0021"};
	DynamicVectorClass<char const *> names(0, nullptr); // 0x5AD6F0
	names.CapacityIncrement = 10;
	for (char const * name : Names) {
		names.AddItem(name); // in line
	}
	HouseClass * const neutral = HouseClass::FindByCountryIndex(HouseTypeClass::FindIndexOfName("Neutral")); // 0x82BA08
	int placed = 0;
	int attempts = 0;
	while (placed < count && attempts < count * 2) {
		int const pick = MapSeed_RandomRanged(low, high); // its body, in line
		int const index = BuildingTypeClass::FindIndex(names.Items[pick]); // 0x45E7B0
		if (index == -1) {
			// Quirk: drawn again without counting an attempt (a range of
			// unknown names never ends).
			continue;
		}
		BuildingClass * const building = new BuildingClass(BuildingTypeClass::Array.Items[index], neutral); // 0x43B740
		bool done = false;
		for (int tries = 0; tries < 60 && !done; ++tries) {
			// The first draw moves down, the second across (15 / (2^32 -
			// 1), 0x7EDB18: 0 .. 14, less 7).
			int const down = MapSeed_DrawScaled(3.492459655621196e-09, 0.0, 14);
			int const across = MapSeed_DrawScaled(3.492459655621196e-09, 0.0, 14);
			CellStruct const cell{static_cast<short>(at->X + across - 7), static_cast<short>(at->Y + down - 7)};
			bool fits = true;
			for (CellStruct const * offset = building->Type->GetFoundationData(true); // +0x520; slot 36 (+0x90)
				!(offset->X == 0x7FFF && offset->Y == 0x7FFF); ++offset) {
				CellStruct const spot{static_cast<short>(offset->X + cell.X), static_cast<short>(offset->Y + cell.Y)};
				CellClass * const near = map.GetCellAt(spot);
				if (near->FirstObject != nullptr || !near->Tile_Is_Blank() || near->Level != level // +0xE4; 0x486380
					|| near->Land == LandType::Rock || !map.IsWithinUsableArea(near, true)) { // +0xEC; 0x578540
					fits = false;
					break;
				}
			}
			if (!fits || !building->Unlimbo(Centre(cell), static_cast<DirType>(0))) { // slot 54 (+0xD8)
				continue;
			}
			++placed;
			done = true;
			if (pick < names.Count) {
				names.RemoveItem(pick); // in line
			}
			--high;
		}
		if (!done) {
			delete building; // slot 8 (+0x20), flag 1
		}
		++attempts;
	}
}

// gamemd 0x5A91E0 MapSeedClass::PlaceStartLamps() (?)
void MapSeedClass::PlaceStartLamps()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	int const index = BuildingTypeClass::FindIndex("GALITE"); // 0x82C0A8; 0x45E7B0
	if (index == -1) {
		return;
	}
	HouseClass * const owner = HouseClass::FindByCountryIndex(HouseTypeClass::FindIndexOfName("Special")); // 0x817318
	if (owner == nullptr) {
		return;
	}
	// Placed with Armageddon mode on (0xA8ED6B), put back after.
	bool const armageddon = Unsorted::ArmageddonMode;
	Unsorted::ArmageddonMode = true;
	BuildingTypeClass * const type = BuildingTypeClass::Array.Items[index]; // 0xA83C6C
	// Per Time (+0x48): no lamps for 0 and 1, 2 and 4 for 2 and 3
	// (0x7ED844), read unchecked (Clamp_Settings keeps Time inside).
	static int const Lamps[4] = {0, 0, 2, 4};
	for (int start = 0; start < NumPlayers; ++start) { // +0x50
		CellStruct cell;
		ScenarioClass::Instance->GetWaypointCoords(&cell, start); // 0xA8B230; 0x68BCC0
		int count = 0;
		if constexpr (Fixes::Enabled) {
			// FIX MapSeedLampsTimeBound: for a Time outside 0 .. 3 the
			// executable reads past the table (garbage C++ cannot
			// reproduce); this places no lamps then.
			count = Time >= 0 && Time < 4 ? Lamps[Time] : 0;
		} else {
			count = Lamps[Time]; // unchecked
		}
		// Up to 21 rounds of a drawn turn (2 pi / (2^32 - 1), 0x7ED8A8):
		// when every lamp's cell can take the building (CanPlaceHere, slot
		// 42) and is legal, the lamps are made and unlimboed there (each
		// deleted when that fails).
		bool done = false;
		int tries = 20;
		do {
			double const turn = FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())),
				1.4629180796077717e-09); // 0x65C780
			done = true;
			for (int i = 0; i < count; ++i) {
				CellStruct at = LampCell(cell, i, count, turn);
				if (!type->CanPlaceHere(&at, owner) || !map.CoordinatesLegal(at)) { // slot 42 (+0xA8); 0x568300
					done = false;
					break;
				}
			}
			if (done) {
				for (int i = 0; i < count; ++i) {
					CellStruct const at = LampCell(cell, i, count, turn);
					BuildingClass * const lamp = new BuildingClass(type, owner); // 0x720 bytes; 0x43B740
					if (!lamp->Unlimbo(Centre(at), static_cast<DirType>(0))) { // slot 54 (+0xD8)
						delete lamp; // slot 8 (+0x20), flag 1
					}
				}
			}
		} while (!done && --tries >= 0);
	}
	Unsorted::ArmageddonMode = armageddon;
}

// gamemd 0x5A5020 MapSeedClass::CreateTowns() (?)
void MapSeedClass::CreateTowns()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	// (UrbanPresence + 0.32) * 3 towns or roads (+0x60; 0x7EDAF0, 0x7E3D90).
	int const target = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Add(static_cast<double>(UrbanPresence), 0.32), 3.0));
	// The road pieces' tiles: DirtRoadCurve + i, then DirtRoadSlopes + i.
	for (int i = 0; i < 101; ++i) {
		RMG::DirtRoadPieces[i].TileIndex = IsometricTileTypeClass::DirtRoadCurve + i; // 0xABE378 on; 0xABC1D4
	}
	for (int i = 0; i < 8; ++i) {
		RMG::DirtRoadPieces[101 + i].TileIndex = IsometricTileTypeClass::DirtRoadSlopes + i; // 0xABE834 on; 0xABBEC0
	}
	int made = 0;
	int failures = 0;
	do {
		if (made >= target) {
			return;
		}
		// A random record with a cell other than (0, 0) whose cell is
		// blank ((0, 0) after 200 records); for the first 19 picks, one
		// kept clear (+0x45) with a cliff within 7 cells (RMG::
		// NoCliffsNear's body, in line) is picked again.
		CellStruct cell(0, 0);
		int tries = 0;
		int records = 0;
		for (;;) {
			int index;
			do {
				index = MapSeed_RandomRanged(0, AStarClass::MapCellDimension * AStarClass::MapCellDimension - 1); // 0x598030
			} while (RMG::Cells[index].Coords == CellStruct(0, 0)); // 0x42D470, 0x50E470
			++records;
			CellStruct found = RMG::Cells[index].Coords;
			if (records > 200) {
				found = CellStruct(0, 0);
			} else if (!map.GetCellAt(found)->Tile_Is_Blank()) { // 0x5657A0; 0x486380
				continue;
			}
			++tries;
			cell = found;
			if (tries < 20 && Record(found).unknown_bool_45 && !RMG::NoCliffsNear(&found)) {
				records = 0;
				continue;
			}
			break;
		}
		// A town when 1 - UrbanPresence is at most a draw in [0, 1]; else a
		// dirt road. Quirk: UrbanPresence (0 .. 100) is taken as a share,
		// so any setting of 1 or more always builds towns and roads come
		// only at 0, where no town or road is wanted.
		double const roll = FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())),
			2.3283064370807974e-10); // 0x65C780; 0x7ED898
		if (FPU::Chop_Subtract(1.0, static_cast<double>(UrbanPresence)) <= roll) { // 0x7E1718
			if (tries != 20) {
				// The size: a deviate of 300 round 2 / 30 of the map's
				// area (950 round 1050 when that is out of range) within
				// 100 .. 2000.
				int const area = map.MapRect.Height * map.MapRect.Width * 2 / 30; // +0xF8 (0x87F8E0), +0xF4 (0x87F8DC)
				double middle = static_cast<double>(area);
				double spread = 300.0;
				if (FPU::Chop_Subtract(middle, 300.0) > 2000.0 || FPU::Chop_Add(middle, 300.0) < 100.0) { // 0x7EDAE8, 0x7EDAE0, 0x7E2AC0
					spread = 950.0;
					middle = 1050.0;
				}
				double const size = DrawWithin(spread, middle, 100.0, 2000.0);
				DynamicVectorClass<CellStruct> * const town = RMG::GrowTown(&cell, FPU::Ftol(size)); // 0x5A5360
				if (town != nullptr) {
					RMG::PaveTown(*town);           // 0x5A5B50
					RMG::PlaceTownBuildings(*town); // 0x5A6510
					RMG::PlaceTownPeople(*town);    // 0x5A6920
					RMG::LayMiscPave(*town);        // 0x5A78D0
					++made;
					delete town; // slot 0, flag 1
				}
			}
			++failures; // every town round counts, built or not
		} else if (RMG::LayDirtRoad(&cell)) { // 0x5A89D0
			PlaceRoadsideBuildings(&cell); // 0x5A82E0
			RMG::PlaceRoadPeople(&cell);   // 0x5A8720
			++made;
		}
	} while (failures < 10);
}

// gamemd 0x5A5AE0 RMG::Town_Cost(CellStruct const *, CellStruct const *) (?)
double RMG::Town_Cost(CellStruct const * from, CellStruct const * cell)
{
	int const dy = std::abs(from->Y - cell->Y);
	int const dx = std::abs(from->X - cell->X);
	int const longer = dx > dy ? dx : dy;
	double const draw = static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())); // 0xABE890; 0x65C780
	return FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Multiply(draw, 3.0), 2.3283064370807974e-10), // 0x7ED818, 0x7ED898
		static_cast<double>(longer));
}
