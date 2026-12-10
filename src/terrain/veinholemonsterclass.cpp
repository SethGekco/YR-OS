#include "terrain/veinholemonsterclass.h"

#include "types/technotypeclass.h"

// gamemd 0x74C380 VeinholeMonsterClass::Array initializer (?)
// gamemd 0x74C3C0 VeinholeMonsterClass::Array exit routine (?)
DynamicVectorClass<VeinholeMonsterClass *> VeinholeMonsterClass::Array;
VeinholeMonsterClass **& VeinholeMonsterClass::ArrayItems = VeinholeMonsterClass::Array.Items;
int & VeinholeMonsterClass::ArrayCount = VeinholeMonsterClass::Array.Count;

// gamemd 0x74CD60 VeinholeMonsterClass::GetVeinholeMonsterFrom(CellStruct*)
VeinholeMonsterClass * VeinholeMonsterClass::GetVeinholeMonsterFrom(CellStruct const * cell)
{
	// Scanned from the last entry down; the entries are dereferenced
	// without a null check, as in the original.
	for (int i = ArrayCount - 1; i >= 0; --i) {
		VeinholeMonsterClass * const monster = ArrayItems[i];
		if (monster->Position.X == cell->X && monster->Position.Y == cell->Y) {
			return ArrayItems[i];
		}
	}
	return nullptr;
}

// gamemd 0x74F2D0 VeinholeMonsterClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL VeinholeMonsterClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x5192D06A, 0x11D2C632, 0x60000BB9, 0xED09C808.
	*id = ClassID{0x5192D06A, 0xC632, 0x11D2, {0xB9, 0x0B, 0x00, 0x60, 0x08, 0xC8, 0x09, 0xED}};
	return 0;
}

#include "cell/cellclass.h"
#include "game/globals.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "terraintype/terraintypeclass.h"

#include <new>

unsigned char * VeinholeMonsterClass::SharedVeinMap = nullptr;

// gamemd 0x74EF00 VeinholeMonsterClass::GetTerrainType()
ObjectTypeClass * VeinholeMonsterClass::GetType() const
{
	return RulesClass::Instance->VeinholeTypeClass;
}

// gamemd 0x74CDB0 VeinholeMonsterClass::GetVeinholeMonsterAt(CellStruct*)
VeinholeMonsterClass * VeinholeMonsterClass::GetVeinholeMonsterAt(CellStruct const * cell)
{
	for (int i = ArrayCount - 1; i >= 0; --i) {
		// The index is worked out anew for every monster, as the original
		// does.
		int const index = ToSurfaceIndex(*cell);
		if (ArrayItems[i]->CellIndexesWithVeins[index] != 0) {
			return ArrayItems[i];
		}
	}
	return nullptr;
}

// gamemd 0x74D670 VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct&)
bool VeinholeMonsterClass::IsCellEligibleForVeinHole(CellStruct const & cell)
{
	if (Unsorted::ScenarioInit >= 1) {
		return true;
	}
	for (int i = ArrayCount - 1; i >= 0; --i) {
		VeinholeMonsterClass const * const monster = ArrayItems[i];
		int dx = cell.X - monster->Position.X;
		if (dx < 0) {
			dx = -dx;
		}
		if (dx < 3) {
			int dy = cell.Y - monster->Position.Y;
			if (dy < 0) {
				dy = -dy;
			}
			if (dy < 3) {
				return false;
			}
		}
	}
	char const level = MapClass::Instance.GetCellAt(cell)->Level;
	if (level < 1) {
		return false;
	}
	for (int dy = -1; dy < 2; ++dy) {
		for (int dx = -1; dx < 2; ++dx) {
			// 16-bit sums, as the original's.
			CellStruct const where{static_cast<short>(cell.X + static_cast<short>(dx)),
				static_cast<short>(cell.Y + static_cast<short>(dy))};
			CellClass const * const near = MapClass::Instance.GetCellAt(where);
			if (near->SlopeIndex != 0 || near->Land != LandType::Clear || near->Level != level) {
				return false;
			}
		}
	}
	return true;
}

// gamemd 0x74E100 VeinholeMonsterClass::ClearVeinGrowthData()
void VeinholeMonsterClass::ClearVeinGrowthData()
{
	for (int i = ArrayCount - 1; i >= 0; --i) {
		VeinholeMonsterClass * const monster = ArrayItems[i];
		if (PriorityQueueClass * const queue = monster->Queue) {
			// The heap is emptied (slots 0 to Count) before it goes.
			for (int n = 0; n <= queue->Count; ++n) {
				queue->Nodes[n] = nullptr;
			}
			queue->Count = 0;
			::operator delete(queue->Nodes);
			::operator delete(queue);
			monster->Queue = nullptr;
		}
		if (monster->Nodes != nullptr) {
			::operator delete(monster->Nodes);
			monster->Nodes = nullptr;
		}
		if (monster->CellIndexesWithVeins != nullptr) {
			::operator delete(monster->CellIndexesWithVeins);
			monster->CellIndexesWithVeins = nullptr;
		}
		monster->NextFreeNodeIndex = 0;
	}
	if (SharedVeinMap != nullptr) {
		::operator delete(SharedVeinMap);
		SharedVeinMap = nullptr;
	}
}

// gamemd 0x74E880 VeinholeMonsterClass::DeleteVeinholeGrowthData()
void VeinholeMonsterClass::DeleteVeinholeGrowthData()
{
	if (SharedVeinMap != nullptr) {
		::operator delete(SharedVeinMap);
		SharedVeinMap = nullptr;
	}
}

#include "runtime/priorityqueue.h"

#include "isotiletype/isometrictiletypeclass.h"
#include "target/targetindex.h"

#include <cstdint>
#include <cstring>

// gamemd 0x74C5B0 VeinholeMonsterClass::VeinholeMonsterClass(CellStruct*)
VeinholeMonsterClass::VeinholeMonsterClass(CellStruct const * cell)
{
	// ObjectClass::ObjectClass() (0x5F3900) has run.
	NextFreeNodeIndex = 0;                                     // +0xAC
	Queue = nullptr;                                           // +0xB0
	Nodes = nullptr;                                           // +0xB4
	VeinTimer.StartTime = Unsorted::CurrentFrame;              // +0xB8
	VeinTimer.TimeLeft = RulesClass::Instance->VeinholeGrowthRate; // +0xC0; rules +0xE0
	CellIndexesWithVeins = nullptr;                            // +0xC4
	CurrentState = 0;                                          // +0xC8
	NextState = 0;                                             // +0xCC
	MonsterFrameIdx = 0;                                       // +0xD0
	IsAnimationUpToDate = false;                               // +0xD4
	UpdateAnimationFrameTimer.StartTime = Unsorted::CurrentFrame; // +0xD8
	UpdateAnimationFrameTimer.TimeLeft = 0;                    // +0xE0
	AnimationUpdatePeriod = 0;                                 // +0xE4
	MonsterFrameIdxChange = 1;                                 // +0xE8
	UpdateStateTimer.StartTime = Unsorted::CurrentFrame;       // +0xEC
	UpdateStateTimer.TimeLeft = 0;                             // +0xF4
	Position = *cell;                                          // +0xF8
	MonsterFrameToDraw = 0;                                    // +0xFC
	IsDead = false;                                            // +0x100
	DontPuffGas = false;                                       // +0x101
	VeinCount = 0;                                             // +0x104
	Create_ID(); // 0x410230
	if (!IsCellEligibleForVeinHole(*cell)) { // 0x74D670
		return;
	}
	// DynamicVectorClass::AddItem inlined on the vector at 0xB1D290.
	Array.AddItem(this);
	if (Unsorted::ScenarioInit == 0) {
		// The crater: the table at 0x845F48, rows by Y, columns by X.
		static unsigned char const Slopes[3][3] = {
			{0x0B, 0x04, 0x0C},
			{0x03, 0x00, 0x01},
			{0x0A, 0x02, 0x09},
		};
		for (int dy = -1; dy < 2; ++dy) {
			for (int dx = -1; dx < 2; ++dx) {
				CellStruct const at{static_cast<short>(cell->X + dx), static_cast<short>(cell->Y + dy)};
				CellClass * const around = MapClass::Instance.GetCellAt(at); // 0x5657A0
				unsigned char const slope = Slopes[dy + 1][dx + 1];
				around->SlopeIndex = slope; // +0x11C
				if (slope == 0) {
					around->IsoTileTypeIndex = 0; // +0x38
				} else {
					around->IsoTileTypeIndex = (slope - 1) + IsometricTileTypeClass::RampBase; // 0xABC1D8
				}
				around->SubTileIndex = 0;                                        // +0x11A
				around->Level = static_cast<char>(around->Level - 1);      // +0x11B
			}
		}
	}
	UpdateAnimationFrameTimer.StartTime = Unsorted::CurrentFrame; // +0xD8
	AnimationUpdatePeriod = 4;                                    // +0xE4
	// (+0xDC, the timer's clock word, takes an uninitialized stack word
	// in the original; left alone here.)
	UpdateAnimationFrameTimer.TimeLeft = 4;                       // +0xE0
	MonsterFrameIdxChange = 0;                                    // +0xE8
	MonsterFrameIdx = -1;                                         // +0xD0
	int const growth = RulesClass::Instance->MaxVeinholeGrowth; // rules +0xDC
	// The game's operator new answers null when it cannot serve a size
	// (a negative count is a huge one); so does this.
	Nodes = growth >= 0
		? static_cast<PriorityQueueNode *>(::operator new(static_cast<std::size_t>(growth) * sizeof(PriorityQueueNode), std::nothrow))
		: nullptr;
	PriorityQueueClass * const queue = static_cast<PriorityQueueClass *>(::operator new(sizeof(PriorityQueueClass), std::nothrow));
	if (queue != nullptr) {
		// The heap's constructor, inlined: 1-based, so one pointer more
		// than the capacity, all null (written without a test of the
		// block). Below -1 the size is one operator new cannot serve; -1
		// asks for no bytes, which it serves.
		queue->Count = 0;
		queue->Capacity = growth;
		queue->Nodes = (Fixes::Enabled ? growth >= 0 : growth + 1 >= 0) // FIX VeinholeHeapNotMade: no empty block
			? static_cast<PriorityQueueNode **>(::operator new((static_cast<std::size_t>(growth) + 1) * sizeof(PriorityQueueNode *), std::nothrow))
			: nullptr;
		queue->LMost = nullptr;
		queue->RMost = reinterpret_cast<PriorityQueueNode *>(~std::uintptr_t{0}); // -1: every address is lower
		// FIX VeinholeHeapNotMade: the executable writes the heap's nulls
		// into, and clears, a heap or pointer block operator new could not
		// make (through null: a fault), and for a growth of -1 clears entry
		// 0 of a block of no bytes; this leaves a missing heap or block
		// alone and makes no empty block.
		if (!Fixes::Enabled || queue->Nodes != nullptr) {
			for (int i = 0; i <= queue->Capacity; ++i) {
				queue->Nodes[i] = nullptr;
			}
		}
	}
	Queue = queue;
	// The heap's Clear, inlined: entries 0 .. Count are nulled and the
	// count reset (through a null heap as well).
	if (!Fixes::Enabled || queue != nullptr) { // FIX VeinholeHeapNotMade
		if (!Fixes::Enabled || queue->Nodes != nullptr) {
			for (int i = 0; i <= queue->Count; ++i) {
				queue->Nodes[i] = nullptr;
			}
		}
		queue->Count = 0;
	}
	// Modelling: the two byte maps are raw heap blocks in the executable,
	// zeroed here; the growth code fills them before it reads them, so no
	// mod sees the difference.
	if (SharedVeinMap == nullptr) { // 0xB1D2F0
		std::size_t const size = static_cast<std::size_t>(SurfaceDataCount()); // 0x42B1F0
		SharedVeinMap = static_cast<unsigned char *>(::operator new(size, std::nothrow));
		if (SharedVeinMap != nullptr) {
			std::memset(SharedVeinMap, 0, size);
		}
	}
	{
		std::size_t const size = static_cast<std::size_t>(SurfaceDataCount());
		CellIndexesWithVeins = static_cast<unsigned char *>(::operator new(size, std::nothrow));
		if (CellIndexesWithVeins != nullptr) {
			std::memset(CellIndexesWithVeins, 0, size);
		}
	}
	CoordStruct coords{cell->X * 256 + 128, cell->Y * 256 + 128, 0};
	coords.Z = MapClass::Instance.GetZPos(coords); // 0x578080
	// ObjectClass's body, called directly (0x5F4EC0).
	ObjectClass::Unlimbo(coords, DirType::North);
	// The type is not checked for null, as in the original.
	Health = RulesClass::Instance->VeinholeTypeClass->Strength; // +0x6C; rules +0xFF4; type +0xA0
	// IndexClass::Add_Index inlined on the table at 0xB0E840; a table
	// that cannot grow leaves the monster out.
	TargetIndex.Add_Index(Fetch_ID(), this); // 0x410220
}

// gamemd 0x74D760 VeinholeMonsterClass::DeleteAll()
void VeinholeMonsterClass::DeleteAll()
{
	// Each monster goes through its own slot 8, whose destructor takes it
	// out of Array; the count is read once at the start, and the last
	// entry goes first, so every entry is reached.
	for (int i = Array.Count - 1; i >= 0; --i) {
		VeinholeMonsterClass * const monster = Array.Items[i];
		if (monster != nullptr) {
			delete monster;
		}
	}
	// DynamicVectorClass::Clear inlined.
	Array.Count = 0;
	if (Array.Items != nullptr && Array.IsAllocated) {
		::operator delete(Array.Items);
		Array.Items = nullptr;
	}
	Array.IsAllocated = false;
	Array.Capacity = 0;
}

// gamemd 0x74EA30 VeinholeMonsterClass::DestroyAll()
void VeinholeMonsterClass::DestroyAll()
{
	// The items pointer is fetched again after every deletion; the count
	// only once.
	for (int i = Array.Count - 1; i >= 0; --i) {
		VeinholeMonsterClass * const monster = Array.Items[i];
		if (monster != nullptr && monster->IsDead && monster->Queue->Count == 0) {
			delete monster;
		}
	}
}

// gamemd 0x74CDF0 VeinholeMonsterClass::UpdateAllVeinholes()
void VeinholeMonsterClass::UpdateAllVeinholes()
{
	for (int i = Array.Count - 1; i >= 0; --i) {
		Array.Items[i]->Update();
	}
	// DestroyAll's loop, inlined (with the count as it is now).
	for (int i = Array.Count - 1; i >= 0; --i) {
		VeinholeMonsterClass * const monster = Array.Items[i];
		if (monster != nullptr && monster->IsDead && monster->Queue->Count == 0) {
			delete monster;
		}
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for VeinholeMonsterClass *: each
// is a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x74F650 VectorClass<VeinholeMonsterClass *>::~VectorClass() (deleting)
// gamemd 0x74F6A0 DynamicVectorClass<VeinholeMonsterClass *>::~DynamicVectorClass() (deleting)
template VectorClass<VeinholeMonsterClass *>::~VectorClass();
// gamemd 0x74F3C0 VectorClass<VeinholeMonsterClass *>::operator==(VectorClass<VeinholeMonsterClass *> const &) const
template bool VectorClass<VeinholeMonsterClass *>::operator==(VectorClass<VeinholeMonsterClass *> const &) const;
// gamemd 0x74F400 VectorClass<VeinholeMonsterClass *>::SetCapacity(int, VeinholeMonsterClass * *)
template bool VectorClass<VeinholeMonsterClass *>::SetCapacity(int, VeinholeMonsterClass * *);
// gamemd 0x74F540 DynamicVectorClass<VeinholeMonsterClass *>::SetCapacity(int, VeinholeMonsterClass * *)
template bool DynamicVectorClass<VeinholeMonsterClass *>::SetCapacity(int, VeinholeMonsterClass * *);
// gamemd 0x74F4B0 VectorClass<VeinholeMonsterClass *>::Clear()
template void VectorClass<VeinholeMonsterClass *>::Clear();
// gamemd 0x74F360 DynamicVectorClass<VeinholeMonsterClass *>::Clear()
template void DynamicVectorClass<VeinholeMonsterClass *>::Clear();
// gamemd 0x74F4E0 VectorClass<VeinholeMonsterClass *>::FindItemIndex(VeinholeMonsterClass * const &) const
template int VectorClass<VeinholeMonsterClass *>::FindItemIndex(VeinholeMonsterClass * const &) const;
// gamemd 0x74F5F0 DynamicVectorClass<VeinholeMonsterClass *>::FindItemIndex(VeinholeMonsterClass * const &) const
template int DynamicVectorClass<VeinholeMonsterClass *>::FindItemIndex(VeinholeMonsterClass * const &) const;
// gamemd 0x74F520 VectorClass<VeinholeMonsterClass *>::GetItemIndex(VeinholeMonsterClass * const *) const
// gamemd 0x74F390 VectorClass<VeinholeMonsterClass *>::GetItemIndex(VeinholeMonsterClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<VeinholeMonsterClass *>::GetItemIndex(VeinholeMonsterClass * const *) const;
// gamemd 0x74F3B0 VectorClass<VeinholeMonsterClass *>::GetItem(int) const
template VeinholeMonsterClass * VectorClass<VeinholeMonsterClass *>::GetItem(int) const;
// gamemd 0x74F6F0 DynamicVectorClass<VeinholeMonsterClass *>::RemoveItem(int)
template bool DynamicVectorClass<VeinholeMonsterClass *>::RemoveItem(int);

// gamemd 0x74EEE0 VeinholeMonsterClass::Save(IStream*, BOOL)
long OPENYR_SYSTEM_CALL VeinholeMonsterClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320
}

// gamemd 0x74D5D0 VeinholeMonsterClass::ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *)
DamageState VeinholeMonsterClass::ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
	bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse)
{
	DamageState const result = ObjectClass::ReceiveDamage(damage, distance, warhead, attacker, ignoreDefenses,
		preventPassengerEscape, attackingHouse);
	if (result == DamageState::Unaffected) {
		return result;
	}
	if (result == DamageState::NowDead) {
		NextState = 3; // +0xCC
		AbstractClass::AnnounceExpiredPointer(this, false);
		return result;
	}
	if (result == DamageState::PostMortem) {
		return DamageState::PostMortem;
	}
	// Hurt: state 2 next, held for 120 frames. (The timer's clock word,
	// +0xF0, takes an uninitialized stack word in the original; it is left
	// alone.)
	NextState = 2;
	UpdateStateTimer.StartTime = Unsorted::CurrentFrame; // +0xEC
	UpdateStateTimer.TimeLeft = 0x78;                    // +0xF4
	return result;
}

#include "runtime/fpu.h"
#include "runtime/math.h"

// gamemd 0x74E6B0 VeinholeMonsterClass::RecalculateSpread()
void VeinholeMonsterClass::RecalculateSpread()
{
	PriorityQueueClass * const queue = Queue; // +0xB0 (not checked for null)
	NextFreeNodeIndex = 0; // +0xAC
	// The heap's Clear, inlined.
	for (int i = 0; i <= queue->Count; ++i) {
		queue->Nodes[i] = nullptr;
	}
	queue->Count = 0;
	VeinCount = 0; // +0x104
	MapClass::Instance.CellIteratorReset(); // 0x578350
	for (CellClass * cell = MapClass::Instance.CellIteratorNext(); cell != nullptr; // 0x578290
		cell = MapClass::Instance.CellIteratorNext()) {
		if (cell->OverlayTypeIndex != 0x7E || cell->OverlayData < 0x30) { // +0x44, +0x11E
			continue;
		}
		int const index = ToSurfaceIndex(cell->MapCoords); // +0x24; 0x42B1C0
		if (index < 0 || index >= SurfaceDataCount() || CellIndexesWithVeins[index] == 0 // 0x42B1F0; +0xC4
			|| NextFreeNodeIndex >= RulesClass::Instance->MaxVeinholeGrowth) { // rules +0xDC
			continue;
		}
		PriorityQueueNode * const node = &Nodes[NextFreeNodeIndex]; // +0xB4
		// The node's first word is the cell (X in the low half).
		node->Unknown00 = static_cast<int>(static_cast<unsigned short>(cell->MapCoords.X)
			| (static_cast<unsigned>(static_cast<unsigned short>(cell->MapCoords.Y)) << 16));
		double const dy = static_cast<double>(static_cast<int>(cell->MapCoords.Y) - static_cast<int>(Position.Y)); // +0xFA
		double const dx = static_cast<double>(static_cast<int>(cell->MapCoords.X) - static_cast<int>(Position.X)); // +0xF8
		int const distance = FPU::Ftol(Math::sqrt(FPU::Chop_Add(FPU::Chop_Multiply(dy, dy), FPU::Chop_Multiply(dx, dx)))); // 0x4CAC40
		node->Key = static_cast<float>(1000 - distance);
		++NextFreeNodeIndex;
		// The heap's insert, inlined: 1-based, unsigned positions, the
		// smaller key nearer the top; a heap at its capacity takes no
		// more.
		unsigned position = static_cast<unsigned>(queue->Count) + 1;
		if (position < static_cast<unsigned>(queue->Capacity)) {
			while (position > 1) {
				unsigned const parent = position >> 1;
				if (!(queue->Nodes[parent]->Key > node->Key)) { // test ah, 0x41
					break;
				}
				queue->Nodes[position] = queue->Nodes[parent];
				position = parent;
			}
			queue->Nodes[position] = node;
			++queue->Count;
			// Addresses compared unsigned: the highest and the lowest
			// node handed in so far.
			if (reinterpret_cast<std::uintptr_t>(queue->LMost) < reinterpret_cast<std::uintptr_t>(node)) {
				queue->LMost = node;
			}
			if (reinterpret_cast<std::uintptr_t>(node) < reinterpret_cast<std::uintptr_t>(queue->RMost)) {
				queue->RMost = node;
			}
		}
		++VeinCount;
	}
}

#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "lighting/lightconvertclass.h"
#include "mix/mixfileclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "particle/particleclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particletypeclass.h"
#include "drawing/shapedraw.h"
#include "radar/radarclass.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "theater/theater.h"

#include <cstdio>

SHPStruct * VeinholeMonsterClass::Image = nullptr; // 0xB1D2EC

namespace {

// The game's abs (cdq; xor; sub): the most negative int stays itself.
int AbsWrapping(int value)
{
	return value < 0 ? static_cast<int>(0u - static_cast<unsigned>(value)) : value;
}

// The animation tables, one block as in the executable: DrawTable at
// 0x845F54 (four rows of 13, by state: one more than the picture frame of
// each animation index; row 2 is also read as the gas test at 0x845FBC,
// where 11 puffs), then FirstFrame 0x846024, LastFrame 0x846034,
// FrameChange 0x846044 and StartFrame 0x846054, one word per state.
int const FrameData[4 * 13 + 4 * 4] = {
	1, 7, 6, 5, 4, 3, 2, 1, 0, 0, 0, 0, 0,
	4, 3, 2, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	1, 8, 9, 10, 11, 11, 11, 11, 11, 10, 9, 8, 1,
	12, 11, 10, 9, 8, 1, 0, 0, 0, 0, 0, 0, 0,
	-1, 4, -1, -1, // FirstFrame: the index at which a state may change
	8, 4, 13, 6,   // LastFrame: one past the index a reversed run starts at
	0, -1, -1, -1, // FrameChange: the step on entering the state
	-1, 3, 12, 5,  // StartFrame: the index on entering the state
};
int const DrawTable = 0;
int const FirstFrame = 52;
int const LastFrame = 56;
int const FrameChange = 60;
int const StartFrame = 64;

// A word of the block. An index outside it (the state machine keeps the
// animation index between -1 and 12, so none is seen) reads 0 here; the
// original reads the memory around the tables.
int Frame(int index)
{
	return index >= 0 && index < static_cast<int>(sizeof(FrameData) / sizeof(FrameData[0])) ? FrameData[index] : 0;
}

// A node's first word is its cell: X in the low half, Y in the high.
CellStruct NodeCell(PriorityQueueNode const * node)
{
	unsigned const word = static_cast<unsigned>(node->Unknown00);
	return CellStruct{static_cast<short>(word & 0xFFFFu), static_cast<short>(word >> 16)};
}

int CellWord(CellStruct const & cell)
{
	return static_cast<int>(static_cast<unsigned short>(cell.X)
		| (static_cast<unsigned>(static_cast<unsigned short>(cell.Y)) << 16));
}

// When a node made by the growth step or RemoveFrom is due: the "turn"
// (the frame / 50) plus a random 1 to 50 (abs of the remainder).
float DueKey()
{
	int const random = ScenarioClass::Instance->Random.Random(); // 0xA8B230 +0x218; 0x65C780
	int const due = Unsorted::CurrentFrame / 50 + AbsWrapping(random % 50) + 1; // 0xA8ED84
	return FPU::Chop_To_Float(static_cast<double>(due)); // fild; fstp DWORD
}

// The first node of a step as Update and UpdateGrowth take it off: null
// for an empty heap, else the top, with the last node moved to the top
// (its old slot cleared) and sunk by SiftDown(1). The later nodes are
// Pop's, which differs only for a NaN key.
PriorityQueueNode * TakeTop(PriorityQueueClass * queue)
{
	if (queue->Count == 0) {
		return nullptr;
	}
	PriorityQueueNode * const top = queue->Nodes[1];
	queue->Nodes[1] = queue->Nodes[queue->Count];
	queue->Nodes[queue->Count] = nullptr;
	--queue->Count;
	queue->SiftDown(1); // 0x5AD870
	return top;
}

// The node of the next free slot with `cell` and `key`, pushed onto the
// heap (the insert inlined); the slot is used even when a full heap takes
// no more.
void AddNode(VeinholeMonsterClass * monster, CellStruct const & cell, float key)
{
	PriorityQueueNode * const node = &monster->Nodes[monster->NextFreeNodeIndex]; // +0xB4, +0xAC
	node->Unknown00 = CellWord(cell);
	node->Key = key;
	++monster->NextFreeNodeIndex;
	monster->Queue->Insert(node); // +0xB0
}

bool InMap(int index)
{
	return index >= 0 && index < SurfaceDataCount(); // 0x42B1F0
}

} // namespace

// gamemd 0x74C9F0 VeinholeMonsterClass::~VeinholeMonsterClass()
// gamemd 0x74F340 VeinholeMonsterClass::~VeinholeMonsterClass() (deleting)
VeinholeMonsterClass::~VeinholeMonsterClass()
{
	for (int dx = -2; dx <= 2; ++dx) {
		for (int dy = -2; dy <= 2; ++dy) {
			CellStruct const at{static_cast<short>(Position.X + dx), static_cast<short>(Position.Y + dy)}; // +0xF8
			int const index = ToSurfaceIndex(at); // 0x42B1C0
			if (InMap(index)) {
				// The original writes both maps without testing them; a
				// monster without its growth data (one that was not
				// eligible, or after ClearVeinGrowthData) writes nothing.
				if (SharedVeinMap != nullptr) {
					SharedVeinMap[index] = 0; // 0xB1D2F0
				}
				if (CellIndexesWithVeins != nullptr) {
					CellIndexesWithVeins[index] = 0; // +0xC4
				}
			}
			CellClass * const cell = MapClass::Instance.GetCellAt(at); // 0x5657A0
			int const overlay = cell->OverlayTypeIndex; // +0x44
			if (overlay == 0x7E || (overlay != -1 && OverlayTypeClass::ArrayItems[overlay]->IsVeins)) { // 0xA83D84; +0x2AE
				RadarClass::Instance.QueueCell(&cell->MapCoords); // 0x6551C0
				// The cell's picture is redrawn: both rectangles
				// (Drawing::Union inlined) moved into the view.
				RectangleStruct containingRect;
				RectangleStruct const * const containing = cell->GetContainingRect(&containingRect); // 0x47FB90
				RectangleStruct shapeRect;
				RectangleStruct const * const shape = cell->ShapeRect(&shapeRect); // 0x47FDE0
				RectangleStruct both;
				Drawing::Union(&both, *containing, *shape);
				RectangleStruct const dirty(Point2D{both.X - DSurface::ViewBounds.X, both.Y - DSurface::ViewBounds.Y},
					both.Width, both.Height); // 0x886FA0, 0x886FA4; 0x487F20, 0x45A130
				TacticalClass::Instance->RegisterDirtyArea(dirty, false); // 0x887324; 0x6D2790
				cell->OverlayTypeIndex = -1;
				cell->OverlayData = 0; // +0x11E
			}
		}
	}
	InLimbo = true;   // +0x81
	IsOnMap = false;  // +0x74
	if (Health > 0) { // +0x6C
		AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	}
	// FreeGrowthData's body inlined (with the heap's Clear called,
	// 0x74F620).
	FreeGrowthData();
	// DynamicVectorClass::FindItemIndex through the vtable (slot 4), then
	// RemoveItem (0x74F6F0).
	int const index = Array.FindItemIndex(this);
	if (index != -1) {
		Array.RemoveItem(index);
	}
	// IndexClass::Remove_Index inlined on TargetIndex (0xB0E840), with
	// TargetIndex's copy of Search_For_Node (0x41C590).
	TargetIndex.Remove_Index(Fetch_ID()); // 0x410220
	// ObjectClass::~ObjectClass (0x5F3B80) follows.
}

// gamemd 0x74E8A0 VeinholeMonsterClass::FreeGrowthData() (?)
void VeinholeMonsterClass::FreeGrowthData()
{
	if (Queue != nullptr) { // +0xB0
		Queue->Clear(); // inlined
		::operator delete(Queue->Nodes);
		::operator delete(Queue);
		Queue = nullptr;
	}
	if (Nodes != nullptr) { // +0xB4
		::operator delete(Nodes);
		Nodes = nullptr;
	}
	if (CellIndexesWithVeins != nullptr) { // +0xC4
		::operator delete(CellIndexesWithVeins);
		CellIndexesWithVeins = nullptr;
	}
	NextFreeNodeIndex = 0; // +0xAC
}

// gamemd 0x74EF10 VeinholeMonsterClass::RemoveFrom(CellClass *)
void VeinholeMonsterClass::RemoveFrom(CellClass * cell)
{
	if (cell->OverlayTypeIndex != 0x7E || cell->OverlayData < 0x30) { // +0x44, +0x11E
		return;
	}
	// Which side neighbours (facings 0, 2, 4, 6) hold veins that are not a
	// full vein (a stage below 0x30 or above 0x33).
	bool edge[4];
	for (int facing = 0; facing < 8; facing += 2) {
		CellClass const * const near = cell->GetNeighbourCell(static_cast<FacingType>(facing)); // 0x481810
		edge[facing / 2] = near->OverlayTypeIndex == 0x7E && (near->OverlayData < 0x30 || near->OverlayData > 0x33);
	}
	cell->RemoveVeins(); // 0x485590
	--VeinCount; // +0x104
	for (int facing = 0; facing < 8; facing += 2) {
		CellClass * const near = cell->GetNeighbourCell(static_cast<FacingType>(facing));
		if (near->OverlayTypeIndex != -1) {
			continue;
		}
		int const index = ToSurfaceIndex(near->MapCoords); // +0x24
		if (InMap(index)) {
			CellIndexesWithVeins[index] = 0;
			SharedVeinMap[index] = 0;
		}
		if (!edge[facing / 2] || IsDead) { // +0x100
			continue;
		}
		// The heap's Remove_Matching, inlined: the node of the cell (found
		// by its X and Y from the top down) comes out.
		PriorityQueueClass * const queue = Queue;
		int position = 0;
		for (int k = 1; k <= queue->Count; ++k) {
			CellStruct const at = NodeCell(queue->Nodes[k]);
			if (at.X == near->MapCoords.X && at.Y == near->MapCoords.Y) {
				position = k;
				break;
			}
		}
		// (Either way a debug print of "Exiting Remove_Matching" follows,
		// to a function that does nothing (0x4068E0).)
		if (position == 0) {
			continue;
		}
		int const count = queue->Count;
		if (position == count) {
			// The last node: the count drops (its slot keeps the pointer).
			queue->Count = count - 1;
			continue;
		}
		// The last node fills the gap: it rises while its parent's key is
		// larger; a parent with a smaller key (or the top) sends it down
		// (SiftDown) instead.
		PriorityQueueNode * const last = queue->Nodes[count];
		float const key = last->Key;
		int parent = position >> 1;
		queue->Count = count - 1;
		if (position != 1 && !(queue->Nodes[parent]->Key < key)) {
			while (position > 1) {
				if (!(queue->Nodes[parent]->Key > key)) {
					break;
				}
				queue->Nodes[position] = queue->Nodes[parent];
				position = parent;
				parent >>= 1;
			}
			queue->Nodes[position] = last;
		} else {
			queue->Nodes[position] = last;
			queue->SiftDown(position); // 0x5AD870
		}
		// Then every node 1 .. Count is checked against RMost and LMost
		// (compared unsigned), and one outside divides by zero (an
		// assertion). The inserts keep the two around every node they
		// store, but a load leaves the constructor's null and -1 in them
		// with the saved nodes in the heap, so no node passes.
		if constexpr (!Fixes::Enabled) {
			// FIX VeinholeQueueAssert: the executable divides by zero at a
			// removal after a load while a saved node is still in the heap
			// (a fault); this leaves the check out.
			int const nodes = queue->Count;                                               // read once
			std::uintptr_t const lowest = reinterpret_cast<std::uintptr_t>(queue->RMost); // +0x10, read once
			for (int k = 1; k <= nodes; ++k) {
				std::uintptr_t const at = reinterpret_cast<std::uintptr_t>(queue->Nodes[k]);
				if (at < lowest || at > reinterpret_cast<std::uintptr_t>(queue->LMost)) { // +0x0C
					int volatile zero = 0;
					zero = 1 / zero; // idiv
				}
			}
		}
	}
	int const overlay = cell->OverlayTypeIndex;
	int const index = ToSurfaceIndex(cell->MapCoords);
	if (!InMap(index)) {
		return;
	}
	if (overlay == -1) {
		CellIndexesWithVeins[index] = 0;
		SharedVeinMap[index] = 0;
		return;
	}
	if (IsDead || NextFreeNodeIndex >= RulesClass::Instance->MaxVeinholeGrowth) { // rules +0xDC
		return;
	}
	// The cell still has veins: it is due again later. The node is filled
	// before the random number is drawn.
	PriorityQueueNode * const node = &Nodes[NextFreeNodeIndex];
	node->Unknown00 = CellWord(cell->MapCoords);
	node->Key = DueKey();
	++NextFreeNodeIndex;
	Queue->Insert(node);
	CellIndexesWithVeins[index] = 1;
	SharedVeinMap[index] = 1;
}

// gamemd 0x74E930 VeinholeMonsterClass::Recalculate()
void VeinholeMonsterClass::Recalculate()
{
	CellClass * const centre = MapClass::Instance.GetCellAt(Position); // +0xF8
	centre->OverlayTypeIndex = 0x7E;
	centre->OverlayData = 0;
	centre->RecalcAttributes(-1); // 0x47D2B0
	for (int facing = 0; facing < 8; ++facing) {
		CellClass * const near = centre->GetNeighbourCell(static_cast<FacingType>(facing));
		near->OverlayTypeIndex = facing % 2 == 0 ? 0x7E : -1;
		near->OverlayData = 0;
	}
	for (int dy = -2; dy <= 2; ++dy) {
		for (int dx = -2; dx <= 2; ++dx) {
			CellStruct const at{static_cast<short>(Position.X + dx), static_cast<short>(Position.Y + dy)};
			CellClass * const cell = MapClass::Instance.GetCellAt(at);
			cell->GrowVeins(); // 0x485AF0
			cell->RecalcAttributes(-1);
		}
	}
	RecalculateSpread(); // 0x74E6B0
	MapClass::Instance.ResetZones(Position); // 0x56D460
	MapClass::Instance.RecalculateSubZones(Position); // 0x584550
	IsDead = true; // +0x100
}

// gamemd 0x74DE90 VeinholeMonsterClass::InitVeinGrowthData(bool)
void VeinholeMonsterClass::InitVeinGrowthData(bool reset)
{
	int const size = SurfaceDataCount(); // 0x42B1F0
	if (reset) {
		for (int i = ArrayCount - 1; i >= 0; --i) {
			ArrayItems[i]->FreeGrowthData(); // 0x74E8A0
		}
		if (SharedVeinMap != nullptr) {
			::operator delete(SharedVeinMap);
			SharedVeinMap = nullptr;
		}
		for (int i = ArrayCount - 1; i >= 0; --i) {
			VeinholeMonsterClass * const monster = ArrayItems[i];
			// As the constructor allocates them: the nodes, the heap (its
			// constructor inlined) and the vein map.
			int const growth = RulesClass::Instance->MaxVeinholeGrowth; // rules +0xDC
			monster->Nodes = growth >= 0
				? static_cast<PriorityQueueNode *>(::operator new(static_cast<std::size_t>(growth) * sizeof(PriorityQueueNode), std::nothrow))
				: nullptr;
			PriorityQueueClass * const queue = static_cast<PriorityQueueClass *>(::operator new(sizeof(PriorityQueueClass), std::nothrow));
			if (queue != nullptr) {
				queue->LMost = nullptr;
				queue->Capacity = growth;
				queue->RMost = reinterpret_cast<PriorityQueueNode *>(~std::uintptr_t{0});
				queue->Count = 0;
				queue->Nodes = growth >= 0
					? static_cast<PriorityQueueNode **>(::operator new((static_cast<std::size_t>(growth) + 1) * sizeof(PriorityQueueNode *), std::nothrow))
					: nullptr;
				// (The original writes the nulls without testing the block.)
				if (queue->Nodes != nullptr) {
					for (int n = 0; n <= queue->Capacity; ++n) {
						queue->Nodes[n] = nullptr;
					}
				}
			}
			monster->Queue = queue;
			// The vein map is zeroed as it is made (not tested for null in
			// the original).
			monster->CellIndexesWithVeins = static_cast<unsigned char *>(::operator new(static_cast<std::size_t>(size), std::nothrow));
			if (monster->CellIndexesWithVeins != nullptr) {
				std::memset(monster->CellIndexesWithVeins, 0, static_cast<std::size_t>(size));
			}
			// The heap's Clear, inlined (on a null heap as well in the
			// original; nothing is written here then).
			if (queue != nullptr && queue->Nodes != nullptr) {
				queue->Clear();
			}
		}
	}
	if (SharedVeinMap == nullptr) {
		SharedVeinMap = static_cast<unsigned char *>(::operator new(static_cast<std::size_t>(size), std::nothrow));
	}
	MapClass::Instance.CellIteratorReset(); // 0x578350
	for (CellClass * cell = MapClass::Instance.CellIteratorNext(); cell != nullptr; // 0x578290
		cell = MapClass::Instance.CellIteratorNext()) {
		cell->Flags &= ~static_cast<unsigned>(CellFlag::Veinhole); // +0x140
	}
	// (Not tested for null in the original.)
	if (SharedVeinMap != nullptr) {
		std::memset(SharedVeinMap, 0, static_cast<std::size_t>(size));
	}
	for (int i = ArrayCount - 1; i >= 0; --i) {
		VeinholeMonsterClass * const monster = ArrayItems[i];
		if (monster->IsDead) {
			monster->RecalculateSpread(); // 0x74E6B0
		} else {
			monster->RecalculateCellVector(); // 0x74E1C0
		}
	}
	// Every veins cell no monster claimed loses its overlay.
	MapClass::Instance.CellIteratorReset();
	for (CellClass * cell = MapClass::Instance.CellIteratorNext(); cell != nullptr;
		cell = MapClass::Instance.CellIteratorNext()) {
		if (cell->OverlayTypeIndex == 0x7E) {
			int const index = ToSurfaceIndex(cell->MapCoords);
			// The original reads the shared map without a range check; a
			// cell outside it keeps its overlay here.
			if (index >= 0 && index < size && SharedVeinMap != nullptr && SharedVeinMap[index] == 0) {
				cell->OverlayTypeIndex = -1;
			}
		}
		cell->Flags &= ~static_cast<unsigned>(CellFlag::Veinhole);
	}
}

// gamemd 0x74E1C0 VeinholeMonsterClass::RecalculateCellVector()
void VeinholeMonsterClass::RecalculateCellVector()
{
	// The cells still to look around: DynamicVectorClass<CellStruct>
	// (VectorClass(0, nullptr), 0x42FCB0) growing by 5000.
	DynamicVectorClass<CellStruct> open;
	open.CapacityIncrement = 5000;
	PriorityQueueClass * const queue = Queue; // +0xB0 (not checked for null)
	NextFreeNodeIndex = 0; // +0xAC
	VeinCount = 0;         // +0x104
	queue->Clear();        // inlined
	for (int i = SurfaceDataCount() - 1; i >= 0; --i) {
		CellIndexesWithVeins[i] = 0; // +0xC4
	}
	// The veins of the 5 x 5 cells around the monster.
	for (int dy = -2; dy <= 2; ++dy) {
		for (int dx = -2; dx <= 2; ++dx) {
			CellStruct const at{static_cast<short>(Position.X + dx), static_cast<short>(Position.Y + dy)}; // +0xF8
			CellClass * const cell = MapClass::Instance.GetCellAt(at); // 0x5657A0
			if (cell->OverlayTypeIndex != 0x7E) {
				continue;
			}
			int const index = ToSurfaceIndex(cell->MapCoords); // 0x42B1C0
			open.AddItem(at); // inlined
			if (!InMap(index)) {
				continue;
			}
			SharedVeinMap[index] = 1;
			CellIndexesWithVeins[index] = 1;
			cell->Flags |= static_cast<unsigned>(CellFlag::Veinhole); // +0x140
			unsigned char const stage = cell->OverlayData; // +0x11E
			if (stage >= 0x30 && stage <= 0x33) {
				++VeinCount;
			} else if (NextFreeNodeIndex < RulesClass::Instance->MaxVeinholeGrowth) { // rules +0xDC
				AddNode(this, cell->MapCoords, 0.0f);
			}
		}
	}
	// The flood: every veins cell next to one reached (last first) that is
	// not marked yet.
	while (open.Count > 0) {
		int const last = open.Count - 1;
		CellClass * const cell = MapClass::Instance.GetCellAt(open.Items[last]);
		open.RemoveItem(last); // inlined
		for (int facing = 0; facing < 8; ++facing) {
			CellClass * const near = cell->GetNeighbourCell(static_cast<FacingType>(facing)); // 0x481810
			int const index = ToSurfaceIndex(near->MapCoords);
			if (near->OverlayTypeIndex != 0x7E || (near->Flags & static_cast<unsigned>(CellFlag::Veinhole)) != 0) {
				continue;
			}
			unsigned char const stage = near->OverlayData;
			// Quirk kept: the stages taken as full here run to 0x34, one
			// more than above.
			if ((stage >= 0x30 && stage < 0x35) || !near->CanVeinsGrowHere()) { // 0x485460
				open.AddItem(near->MapCoords);
				++VeinCount;
			} else if (NextFreeNodeIndex < RulesClass::Instance->MaxVeinholeGrowth) {
				AddNode(this, near->MapCoords, 0.0f);
				if (near->OverlayData >= 0x30) {
					open.AddItem(near->MapCoords);
				}
			}
			near->Flags |= static_cast<unsigned>(CellFlag::Veinhole);
			if (InMap(index)) {
				SharedVeinMap[index] = 1;
				CellIndexesWithVeins[index] = 1;
			}
			// Quirk kept: counted again (a full vein twice).
			++VeinCount;
		}
	}
	// The vector's destructor gives its storage back.
}

// gamemd 0x74D7C0 VeinholeMonsterClass::UpdateGrowth()
void VeinholeMonsterClass::UpdateGrowth()
{
	if (Queue == nullptr) { // +0xB0
		return;
	}
	int const most = RulesClass::Instance->MaxVeinholeGrowth; // rules +0xDC
	if (NextFreeNodeIndex > most - 40 || VeinCount > most - 100 || !ScenarioClass::Instance->VeinGrowthEnabled) { // +0x34A7
		return;
	}
	int const steps = AbsWrapping(ScenarioClass::Instance->Random.Random()) % 5 + 1;
	PriorityQueueNode * node = TakeTop(Queue);
	// (The most negative random number gives -2 steps: the first node is
	// taken off all the same.)
	for (int step = 0; step < steps && node != nullptr;) {
		CellStruct const at = NodeCell(node);
		CellClass * const cell = MapClass::Instance.GetCellAt(at);
		if (cell->OverlayData < 0x30) {
			cell->GrowVeins(); // 0x485AF0
			++VeinCount;
		}
		if (cell->OverlayTypeIndex == 0x7E) {
			int const index = ToSurfaceIndex(at);
			if (InMap(index)) {
				CellIndexesWithVeins[index] = 1;
			}
		}
		if (cell->OverlayData >= 0x30) {
			// A full vein: its four side neighbours.
			for (int facing = 0; facing < 8; facing += 2) {
				CellStruct const & step8 = Unsorted::AdjacentCell[facing & 7]; // 0x89F688
				CellStruct const side{static_cast<short>(at.X + step8.X), static_cast<short>(at.Y + step8.Y)};
				if (!MapClass::Instance.IsWithinUsableArea(side, true)) { // 0x578460
					continue;
				}
				CellClass * const near = MapClass::Instance.GetCellAt(side);
				if (AbsWrapping(near->Level - cell->Level) >= 2) { // +0x11B
					continue;
				}
				int const index = ToSurfaceIndex(side);
				if (!InMap(index)) {
					continue;
				}
				if (near->CanVeinsGrowHere() && SharedVeinMap[index] == 0 // 0x485460
					&& NextFreeNodeIndex < RulesClass::Instance->MaxVeinholeGrowth) {
					PriorityQueueNode * const made = &Nodes[NextFreeNodeIndex];
					made->Unknown00 = CellWord(side);
					made->Key = DueKey();
					SharedVeinMap[index] = 1;
					++NextFreeNodeIndex;
					Queue->Insert(made); // inlined
				}
				CellIndexesWithVeins[index] = 1;
			}
		}
		++step;
		if (step >= steps) {
			return;
		}
		node = Queue->Pop(); // inlined
	}
}

// gamemd 0x74DC00 VeinholeMonsterClass::ShrinkStep() (?)
void VeinholeMonsterClass::ShrinkStep()
{
	if (Queue == nullptr) { // +0xB0
		return;
	}
	int const steps = AbsWrapping(ScenarioClass::Instance->Random.Random()) % 4 + 1;
	PriorityQueueNode * node = Queue->Pop(); // inlined
	for (int step = 0; step < steps && node != nullptr;) {
		// The node's cell, looked up again by its own MapCoords.
		CellClass const * const cell = MapClass::Instance.GetCellAt(NodeCell(node));
		RemoveFrom(MapClass::Instance.GetCellAt(cell->MapCoords)); // +0x24
		++step;
		if (step >= steps) {
			return;
		}
		node = Queue->Pop();
	}
}

// gamemd 0x74D430 VeinholeMonsterClass::DrawAll()
void VeinholeMonsterClass::DrawAll()
{
	for (int i = ArrayCount - 1; i >= 0; --i) {
		ArrayItems[i]->DrawIt(); // 0x74D490
	}
}

// gamemd 0x74D450 VeinholeMonsterClass::TheaterInit(TheaterType)
void VeinholeMonsterClass::TheaterInit(int theater)
{
	char name[0x20];
	// sprintf (0x7C8EF4) of "VEINHOLE.%s" (0x846118) with the theater's
	// extension; the buffer is the original's 32 bytes.
	std::snprintf(name, sizeof(name), "VEINHOLE.%s", Theater::Array[theater].Extension); // 0x7E1B78 + 0x4E
	Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, false)); // 0x5B40B0
}

// gamemd 0x74D490 VeinholeMonsterClass::DrawIt()
void VeinholeMonsterClass::DrawIt()
{
	if (IsDead) { // +0x100
		return;
	}
	SHPStruct * const image = Image; // 0xB1D2EC
	int frame = MonsterFrameToDraw; // +0xFC
	CoordStruct centre{Position.X * 256 + 128, Position.Y * 256 + 128, 0};
	if ((MapClass::Instance.GetTargetCell(Point2D{centre.X, centre.Y})->Flags & static_cast<unsigned>(CellFlag::Fogged)) != 0) { // 0x565730; +0x140
		frame = 0;
	}
	Point2D point{0, 0};
	TacticalClass::Instance->CoordsToClient(&centre, &point); // 0x887324; 0x6D2140
	int const lift = MapClass::Instance.GetCellAt(Position)->Level * 15; // +0x11B
	point.Y += -0x3A - lift;
	TacticalClass::Instance->AddSelectable(this, point.X, DSurface::ViewBounds.Y + 0x3A + point.Y); // 0x886FA4; 0x6D9EF0
	LightConvertClass * const convert = ColorScheme::Array.Items[HouseClass::CurrentPlayer->ColorSchemeIndex]->LightConvert; // 0xB054D4; 0xA83D4C +0x16054; +0x30C
	// The brightness is the cell's Intensity_Terrain read as a signed word.
	int const brightness = static_cast<short>(MapClass::Instance.GetTargetCell(Point2D{centre.X, centre.Y})->Intensity_Terrain); // +0x10C
	CC_Draw_Shape(DSurface::Temp, convert, image, frame, &point, &DSurface::ViewBounds, 0x2E00, nullptr, -0x11 - lift, 0, // 0x4AED70; 0x887314, 0x886FA0
		brightness, 0, nullptr, 0, 0, 0);
}

// gamemd 0x74CE50 VeinholeMonsterClass::Update()
void VeinholeMonsterClass::Update()
{
	// The animation steps on when its timer has run out.
	if (UpdateAnimationFrameTimer.GetTimeLeft() == 0 && AnimationUpdatePeriod != 0) { // +0xD8; 0x426630; +0xE4
		MonsterFrameIdx += MonsterFrameIdxChange; // +0xD0, +0xE8
		IsAnimationUpToDate = true; // +0xD4
		// A timer started on a temporary (0x46B640) is copied over the
		// whole timer; the clock word takes the temporary's uninitialized
		// one in the original and is left alone here.
		UpdateAnimationFrameTimer.Start(AnimationUpdatePeriod);
	} else {
		IsAnimationUpToDate = false;
	}

	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230 +0x218
	// The state timer's time left is the inlined GetTimeLeft each time.
	switch (CurrentState) { // +0xC8; a state above 3 does nothing here
	case 0: // idle
		if (UpdateStateTimer.GetTimeLeft() != 0) { // +0xEC
			if (NextState != 3) { // +0xCC
				NextState = 2;
			}
		} else if (NextState != 3) {
			if (MapClass::AnyObjectNear(Position, 2)) { // 0x5862C0
				NextState = 1;
			} else if (MonsterFrameIdx == Frame(FirstFrame + CurrentState)) {
				// One chance in 250 (a roll of 0 .. 9999 times 0.0001
				// below 0.004) to play the idle run backwards.
				int const roll = AbsWrapping(random.Random()) % 10000; // 0x65C780
				if (FPU::Chop_Multiply(static_cast<double>(roll), 0.0001) < 0.004) { // 0x7EDAA8, 0x7F6620
					MonsterFrameIdx = Frame(LastFrame + CurrentState) - 1;
					MonsterFrameIdxChange = -1;
				}
			}
		}
		break;
	case 1: // something near
		if (UpdateStateTimer.GetTimeLeft() != 0) {
			if (NextState != 3) {
				NextState = 2;
			}
		} else {
			if (MapClass::AnyObjectNear(Position, 2) || NextState != 1) {
				break;
			}
			NextState = 0;
		}
		MonsterFrameIdxChange = 1;
		if (MonsterFrameIdx < 0) {
			MonsterFrameIdx = 0;
		}
		break;
	case 2: // hurt
		if (MonsterFrameIdx >= 0 && Frame(DrawTable + 2 * 13 + MonsterFrameIdx) == 11) { // 0x845FBC
			if (!DontPuffGas) { // +0x101
				// A gas cloud ("GasCloudM1", 0x84610C) 400 leptons above
				// the ground at the cell's centre, rising at 12 and
				// drifting 8 leptons a frame in a random direction.
				CoordStruct const ground{Position.X * 256 + 128, Position.Y * 256 + 128, 0};
				int const z = MapClass::Instance.GetZPos(ground); // 0x578080
				CoordStruct const where{Position.X * 256 + 128, Position.Y * 256 + 128, z + 400};
				int const typeIndex = ParticleTypeClass::FindOrAllocate("GasCloudM1"); // 0x645430
				ParticleSystemClass * const system = static_cast<ParticleSystemClass *>(Game::ScenarioParticleSystem); // 0xA8ED78
				// The original reads the type at the index (-1 included),
				// spawns through the system and writes the particle's
				// velocity without testing any of them; without a type, a
				// system or a particle nothing is spawned or written here,
				// and the direction is drawn all the same.
				ParticleClass * particle = nullptr;
				if (typeIndex >= 0 && system != nullptr) {
					particle = system->SpawnParticle(ParticleTypeClass::Array.Items[typeIndex], &where); // 0xA83D9C; 0x62E430
				}
				if (particle != nullptr) {
					particle->Velocity.Z = 12; // +0xC8
				}
				int const turn = random.RandomRanged(0, 0x7FFFFFFE); // 0x65C7E0
				double const angle = FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(turn), 4.656612877414201e-10), // 0x7E3570
					6.283185307179586); // 0x7E3CC0
				if (particle != nullptr) {
					particle->Velocity.X = FPU::Ftol(FPU::Chop_Multiply(Math::cos(angle), 8.0)); // 0x4CAD00; 0x7E48E0; +0xC0
					particle->Velocity.Y = FPU::Ftol(FPU::Chop_Multiply(Math::sin(angle), 8.0)); // 0x4CACB0; +0xC4
				}
				DontPuffGas = true;
			}
		} else {
			DontPuffGas = false;
		}
		if (UpdateStateTimer.GetTimeLeft() == 0 && !DontPuffGas) {
			if (NextState != 3) {
				NextState = 0;
			}
			MonsterFrameIdxChange = -1;
		} else if (MonsterFrameIdx == Frame(FirstFrame + CurrentState)) {
			// One chance in ten to play the run backwards.
			int const roll = random.RandomRanged(0, 0x7FFFFFFE);
			if (FPU::Chop_Multiply(static_cast<double>(roll), 4.656612877414201e-10) < 0.1) { // 0x7F6628
				MonsterFrameIdx = Frame(LastFrame + CurrentState) - 1;
				MonsterFrameIdxChange = -1;
			}
		}
		break;
	case 3: // dying
		if (MonsterFrameIdx == Frame(FirstFrame + 3) && !IsDead) { // 0x846030
			Recalculate(); // 0x74E930
		}
		break;
	default:
		break;
	}

	// The growth (or shrink) step.
	if (VeinTimer.GetTimeLeft() == 0) { // +0xB8; inlined
		if (!IsDead) {
			UpdateGrowth(); // 0x74D7C0
			// (The clock word, +0xBC, takes an uninitialized stack word in
			// the original; left alone.)
			VeinTimer.StartTime = Unsorted::CurrentFrame;
			VeinTimer.TimeLeft = RulesClass::Instance->VeinholeGrowthRate; // rules +0xE0
		} else {
			// ShrinkStep's body, but the first node is taken off with
			// SiftDown and the later ones by Pop (0x5AC960).
			if (Queue != nullptr) {
				int const steps = AbsWrapping(random.Random()) % 4 + 1;
				PriorityQueueNode * node = TakeTop(Queue);
				for (int step = 0; step < steps && node != nullptr;) {
					CellClass const * const cell = MapClass::Instance.GetCellAt(NodeCell(node));
					RemoveFrom(MapClass::Instance.GetCellAt(cell->MapCoords)); // 0x74EF10
					++step;
					if (step >= steps) {
						break;
					}
					node = Queue->Pop();
				}
			}
			VeinTimer.StartTime = Unsorted::CurrentFrame;
			VeinTimer.TimeLeft = RulesClass::Instance->VeinholeShrinkRate; // rules +0xE4
		}
	}

	if (IsDead) {
		return;
	}
	// At a state's changing index the next state is entered (its step
	// and index); otherwise the frame to draw follows the index.
	if (MonsterFrameIdx == Frame(FirstFrame + CurrentState)) {
		if (NextState != CurrentState) {
			CurrentState = NextState;
			MonsterFrameIdxChange = Frame(FrameChange + CurrentState);
			MonsterFrameIdx = Frame(StartFrame + CurrentState);
			return;
		}
	} else if (MonsterFrameIdx != -1) {
		MonsterFrameToDraw = Frame(DrawTable + CurrentState * 13 + MonsterFrameIdx) - 1;
		return;
	}
	MonsterFrameIdxChange = 0;
}

#include "platform/com.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

#include <new>
#include <vector>

void VeinholeMonsterClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectClass::Pack_Image(image);
	Put32(image, 0xAC, static_cast<unsigned>(NextFreeNodeIndex));
	Put32(image, 0xB0, IdOf(Queue));
	Put32(image, 0xB4, IdOf(Nodes));
	Put32(image, 0xB8, static_cast<unsigned>(VeinTimer.StartTime));
	Put32(image, 0xBC, static_cast<unsigned>(VeinTimer.Clock));
	Put32(image, 0xC0, static_cast<unsigned>(VeinTimer.TimeLeft));
	Put32(image, 0xC4, IdOf(CellIndexesWithVeins));
	Put32(image, 0xC8, static_cast<unsigned>(CurrentState));
	Put32(image, 0xCC, static_cast<unsigned>(NextState));
	Put32(image, 0xD0, static_cast<unsigned>(MonsterFrameIdx));
	image[0xD4] = IsAnimationUpToDate ? 1 : 0;
	Put32(image, 0xD8, static_cast<unsigned>(UpdateAnimationFrameTimer.StartTime));
	Put32(image, 0xDC, static_cast<unsigned>(UpdateAnimationFrameTimer.Clock));
	Put32(image, 0xE0, static_cast<unsigned>(UpdateAnimationFrameTimer.TimeLeft));
	Put32(image, 0xE4, static_cast<unsigned>(AnimationUpdatePeriod));
	Put32(image, 0xE8, static_cast<unsigned>(MonsterFrameIdxChange));
	Put32(image, 0xEC, static_cast<unsigned>(UpdateStateTimer.StartTime));
	Put32(image, 0xF0, static_cast<unsigned>(UpdateStateTimer.Clock));
	Put32(image, 0xF4, static_cast<unsigned>(UpdateStateTimer.TimeLeft));
	Put16(image, 0xF8, static_cast<unsigned short>(Position.X));
	Put16(image, 0xFA, static_cast<unsigned short>(Position.Y));
	Put32(image, 0xFC, static_cast<unsigned>(MonsterFrameToDraw));
	image[0x100] = IsDead ? 1 : 0;
	image[0x101] = DontPuffGas ? 1 : 0;
	Put32(image, 0x104, static_cast<unsigned>(VeinCount));
}

void VeinholeMonsterClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectClass::Unpack_Image(image);
	NextFreeNodeIndex = static_cast<int>(Get32(image, 0xAC));
	// Queue (+0xB0), Nodes (+0xB4) and CellIndexesWithVeins (+0xC4) are
	// addresses of the saving run: the monster keeps its own blocks.
	VeinTimer.StartTime = static_cast<int>(Get32(image, 0xB8));
	VeinTimer.Clock = static_cast<int>(Get32(image, 0xBC));
	VeinTimer.TimeLeft = static_cast<int>(Get32(image, 0xC0));
	CurrentState = static_cast<int>(Get32(image, 0xC8));
	NextState = static_cast<int>(Get32(image, 0xCC));
	MonsterFrameIdx = static_cast<int>(Get32(image, 0xD0));
	IsAnimationUpToDate = image[0xD4] != 0;
	UpdateAnimationFrameTimer.StartTime = static_cast<int>(Get32(image, 0xD8));
	UpdateAnimationFrameTimer.Clock = static_cast<int>(Get32(image, 0xDC));
	UpdateAnimationFrameTimer.TimeLeft = static_cast<int>(Get32(image, 0xE0));
	AnimationUpdatePeriod = static_cast<int>(Get32(image, 0xE4));
	MonsterFrameIdxChange = static_cast<int>(Get32(image, 0xE8));
	UpdateStateTimer.StartTime = static_cast<int>(Get32(image, 0xEC));
	UpdateStateTimer.Clock = static_cast<int>(Get32(image, 0xF0));
	UpdateStateTimer.TimeLeft = static_cast<int>(Get32(image, 0xF4));
	Position.X = static_cast<short>(Get16(image, 0xF8));
	Position.Y = static_cast<short>(Get16(image, 0xFA));
	MonsterFrameToDraw = static_cast<int>(Get32(image, 0xFC));
	IsDead = image[0x100] != 0;
	DontPuffGas = image[0x101] != 0;
	VeinCount = static_cast<int>(Get32(image, 0x104));
}

// gamemd 0x74C420 VeinholeMonsterClass::VeinholeMonsterClass(NoInit)
VeinholeMonsterClass::VeinholeMonsterClass(NoInit tag)
	: ObjectClass(tag) // 0x5F3B50
{
	VeinTimer.TimeLeft = 0;                       // +0xC0
	VeinTimer.StartTime = Unsorted::CurrentFrame; // +0xB8; 0xA8ED84
	// (The four vtable pointers, 0x7F66A8 .. 0x7F667C: the compiler's.)
	// DynamicVectorClass::AddItem inlined on the vector at 0xB1D290.
	Array.AddItem(this);
	int const growth = RulesClass::Instance->MaxVeinholeGrowth; // rules +0xDC
	// The blocks as the constructor at 0x74C5B0 makes them (null when the
	// game's operator new cannot serve the size).
	Nodes = growth >= 0
		? static_cast<PriorityQueueNode *>(::operator new(static_cast<std::size_t>(growth) * sizeof(PriorityQueueNode), std::nothrow))
		: nullptr; // +0xB4
	PriorityQueueClass * const queue = static_cast<PriorityQueueClass *>(::operator new(sizeof(PriorityQueueClass), std::nothrow));
	if (queue != nullptr) {
		// The heap's constructor, inlined (the nulls written without a
		// test of the block).
		queue->LMost = nullptr;
		queue->RMost = reinterpret_cast<PriorityQueueNode *>(~std::uintptr_t{0});
		queue->Count = 0;
		queue->Capacity = growth;
		queue->Nodes = (Fixes::Enabled ? growth >= 0 : growth + 1 >= 0) // FIX VeinholeHeapNotMade: no empty block
			? static_cast<PriorityQueueNode **>(::operator new((static_cast<std::size_t>(growth) + 1) * sizeof(PriorityQueueNode *), std::nothrow))
			: nullptr;
		// FIX VeinholeHeapNotMade (as in the other constructor): a missing
		// heap or block is left alone.
		if (!Fixes::Enabled || queue->Nodes != nullptr) {
			for (int i = 0; i <= queue->Capacity; ++i) {
				queue->Nodes[i] = nullptr;
			}
		}
	}
	Queue = queue; // +0xB0
	// The heap's Clear, inlined (through a null heap as well).
	if (!Fixes::Enabled || (queue != nullptr && queue->Nodes != nullptr)) { // FIX VeinholeHeapNotMade
		queue->Clear();
	}
	std::size_t const size = static_cast<std::size_t>(SurfaceDataCount()); // 0x42B1F0
	// Modelling: the two byte maps are raw blocks in the executable,
	// zeroed here; the loading code reads over them, so no mod sees the
	// difference.
	if (SharedVeinMap == nullptr) { // 0xB1D2F0
		SharedVeinMap = static_cast<unsigned char *>(::operator new(size, std::nothrow));
		if (SharedVeinMap != nullptr) {
			std::memset(SharedVeinMap, 0, size);
		}
	}
	CellIndexesWithVeins = static_cast<unsigned char *>(::operator new(size, std::nothrow)); // +0xC4
	if (CellIndexesWithVeins != nullptr) {
		std::memset(CellIndexesWithVeins, 0, size);
	}
}

namespace {

bool Failed(long result)
{
	return static_cast<int>(result) < 0;
}

// The stream reads and writes of a block: the bytes move through the
// block's address as it is, a block that was not allocated (null) read
// into or written from at address 0, and a negative size (a negative
// [General] MaxVeinholeGrowth) passed on as a count of over 4 billion.
long ReadBlock(IStream * stream, void * block, int size)
{
	std::vector<unsigned char> scratch;
	if constexpr (Fixes::Enabled) {
		// FIX VeinholeBlockNotMade: the executable reads a veinhole block
		// operator new could not make through null, and a negative size
		// as a count of over 4 billion past the block (a fault); this
		// reads a missing block into a scratch buffer and moves nothing
		// for a negative size.
		if (size < 0) {
			size = 0;
		}
		if (block == nullptr) {
			scratch.resize(static_cast<std::size_t>(size));
			block = scratch.data();
		}
	}
	return stream->Read(block, static_cast<unsigned long>(static_cast<unsigned>(size)), nullptr);
}

long WriteBlock(IStream * stream, void const * block, int size)
{
	std::vector<unsigned char> zeros;
	if constexpr (Fixes::Enabled) {
		// FIX VeinholeBlockNotMade: the executable writes a veinhole block
		// operator new could not make from null, and a negative size as a
		// count of over 4 billion past the block (a fault); this writes
		// zeros for a missing block and nothing for a negative size.
		if (size < 0) {
			size = 0;
		}
		if (block == nullptr) {
			zeros.resize(static_cast<std::size_t>(size));
			block = zeros.data();
		}
	}
	return stream->Write(block, static_cast<unsigned long>(static_cast<unsigned>(size)), nullptr);
}

long ReadWord(IStream * stream, int & value)
{
	unsigned char bytes[4] = {};
	long const result = stream->Read(bytes, 4, nullptr);
	if (!Failed(result)) {
		value = static_cast<int>(TriggerImage::Get32(bytes, 0));
	}
	return result;
}

long WriteWord(IStream * stream, unsigned value)
{
	unsigned char bytes[4];
	TriggerImage::Put32(bytes, 0, value);
	return stream->Write(bytes, 4, nullptr);
}

} // namespace

// gamemd 0x74EA70 VeinholeMonsterClass::LoadVector(IStream *)
bool VeinholeMonsterClass::LoadVector(IStream * stream)
{
	static_assert(sizeof(PriorityQueueNode) == 8, "the nodes travel as the saved bytes");
	// DeleteAll's body, inlined: each monster's slot 8 (last first, null
	// entries skipped), then Array emptied and its storage given back.
	DeleteAll();
	int const size = SurfaceDataCount(); // 0x42B1F0
	int count = 0;
	if (Failed(ReadWord(stream, count))) { // stream slot 3 (+0x0C)
		return false;
	}
	// A fresh shared map; the block there was is not given back.
	SharedVeinMap = size >= 0 ? static_cast<unsigned char *>(::operator new(static_cast<std::size_t>(size), std::nothrow)) : nullptr; // 0x7C8E17
	if (Failed(ReadBlock(stream, SharedVeinMap, size))) {
		return false;
	}
	for (int i = 0; i < count; ++i) {
		// The object's 0x108 bytes come first; the old address is
		// announced for them before anything is read into them.
		void * const storage = ::operator new(sizeof(VeinholeMonsterClass), std::nothrow); // 0x7C8E17
		int saved = 0;
		if (Failed(ReadWord(stream, saved))) {
			return false;
		}
		// (The id as Internal_Load hands it on: the four bytes zero-extended.)
		SwizzleManagerClass::Instance.Here_I_Am(static_cast<long>(static_cast<unsigned>(saved)), storage); // 0xB0C110; 0x6CF2C0
		// The image is read straight over the object's memory in the
		// original; here into a block that Unpack_Image takes the fields
		// from (see AbstractClass::Internal_Load). A failed read leaves
		// the block unconstructed and out of Array, as in the original.
		unsigned char image[0x108] = {};
		if (Failed(stream->Read(image, sizeof(image), nullptr))) {
			return false;
		}
		if constexpr (Fixes::Enabled) {
			// FIX VeinholeLoadAllocFailed: the executable reads the image
			// into the null block it could not get (a fault); this stops
			// the load.
			if (storage == nullptr) {
				return false;
			}
		}
		// The loading constructor (0x74C420) runs over the image, so its
		// stores win: VeinTimer starts now with nothing left, and the
		// three growth blocks are new.
		VeinholeMonsterClass * const monster = new (storage) VeinholeMonsterClass(NoInit{});
		monster->Unpack_Image(image);
		monster->VeinTimer.StartTime = Unsorted::CurrentFrame; // +0xB8
		monster->VeinTimer.TimeLeft = 0;                       // +0xC0
		if (Failed(ReadBlock(stream, monster->CellIndexesWithVeins, size))) { // +0xC4
			return false;
		}
		int const growth = RulesClass::Instance->MaxVeinholeGrowth; // 0x8871E0 +0xDC
		PriorityQueueNode * const nodes = monster->Nodes; // +0xB4
		if (Failed(ReadBlock(stream, nodes, growth * 8))) {
			return false;
		}
		PriorityQueueClass * const queue = monster->Queue; // +0xB0
		// FIX VeinholeLoadHeapNotMade: the executable reads Count and
		// Capacity into the heap, and the entries into its block, without
		// testing either, so a heap or block the loading constructor could
		// not get is written through null (a fault); this reads them into
		// locals and drops the entries.
		bool const heapMade = !Fixes::Enabled || queue != nullptr;
		int heapCount = 0;
		int heapCapacity = 0;
		if (Failed(ReadWord(stream, heapMade ? queue->Count : heapCount))) {
			return false;
		}
		int & capacity = heapMade ? queue->Capacity : heapCapacity;
		if (Failed(ReadWord(stream, capacity))) {
			return false;
		}
		bool const blockMade = !Fixes::Enabled || (queue != nullptr && queue->Nodes != nullptr);
		// Entries 0 .. Capacity - 1 (the capacity read again every step),
		// each the node at the index read, unchecked (`lea [nodes +
		// index * 8]`): an entry that was empty when saved (entry 0 and
		// those above Count, saved as an index made from heap addresses)
		// points outside the new block, where nothing reads it, and a later
		// save writes the same index back. Entries past the heap's block (a
		// saved Capacity above [General] MaxVeinholeGrowth now) are written
		// past it, as in the executable (see FIX VeinholeLoadCapacityBound).
		bool wildLive = false;
		for (int k = 0; k < capacity; ++k) {
			int index = 0;
			if (Failed(ReadWord(stream, index))) {
				return false;
			}
			bool inBlock = true;
			if constexpr (Fixes::Enabled) {
				// FIX VeinholeLoadCapacityBound: the executable writes the
				// entries of a saved Capacity above [General]
				// MaxVeinholeGrowth past the heap's pointer block (an
				// overrun) and keeps that capacity; this skips them and
				// lowers the capacity to the growth.
				inBlock = k <= growth;
			}
			if (blockMade && inBlock) {
				// nodes + index * 8, the index signed (the executable's
				// `lea` in 32 bits; the host's addresses here).
				auto * entry = reinterpret_cast<PriorityQueueNode *>(reinterpret_cast<std::uintptr_t>(nodes)
					+ static_cast<std::uintptr_t>(static_cast<std::intptr_t>(index) * 8));
				if constexpr (Fixes::Enabled) {
					// FIX VeinholeLoadNodeIndexBound: the executable points
					// an entry at the node of the index read unchecked, so
					// a live one (1 to Count) of a damaged save whose index
					// lies outside the nodes points into the heap around
					// them (read and written as a node once the heap is
					// used); this makes such an entry null, and empties the
					// heap when a live one is.
					if (nodes == nullptr || index < 0 || index >= growth) {
						entry = nullptr;
						wildLive = wildLive || (k >= 1 && k <= queue->Count);
					}
				}
				queue->Nodes[k] = entry;
			}
		}
		if constexpr (Fixes::Enabled) {
			// FIX VeinholeLoadCapacityBound (as above): the heap keeps to
			// its block, so later inserts and saves stay inside it too.
			if (capacity > growth) {
				capacity = growth;
			}
			// FIX VeinholeLoadNodeIndexBound (as above).
			if (wildLive) {
				queue->Count = 0;
			}
		}
		// IndexClass::Add_Index inlined on the table at 0xB0E840, with the
		// id from the interface at +0x04 (slot 4, Fetch_ID); a table that
		// cannot grow leaves the monster out.
		TargetIndex.Add_Index(monster->Fetch_ID(), monster);
	}
	return true;
}

// gamemd 0x74ED60 VeinholeMonsterClass::SaveVector(IStream *)
bool VeinholeMonsterClass::SaveVector(IStream * stream)
{
	int const count = ArrayCount; // 0xB1D2A0, read once
	if (Failed(WriteWord(stream, static_cast<unsigned>(count)))) { // stream slot 4 (+0x10)
		return false;
	}
	int const size = SurfaceDataCount(); // 0x42B1F0
	if (Failed(WriteBlock(stream, SharedVeinMap, size))) { // 0xB1D2F0
		return false;
	}
	for (int i = 0; i < count; ++i) {
		VeinholeMonsterClass const * const monster = ArrayItems[i]; // 0xB1D294 (read again for each write)
		// The object's address, cut to 32 bits here.
		if (Failed(WriteWord(stream, TriggerImage::IdOf(monster)))) {
			return false;
		}
		// The object's 0x108 bytes in the original; here the image
		// Pack_Image fills (see AbstractClass::Internal_Save).
		unsigned char image[0x108] = {};
		monster->Pack_Image(image);
		if (Failed(stream->Write(image, sizeof(image), nullptr))) {
			return false;
		}
		if (Failed(WriteBlock(stream, monster->CellIndexesWithVeins, size))) { // +0xC4
			return false;
		}
		PriorityQueueNode const * const nodes = monster->Nodes; // +0xB4
		if (Failed(WriteBlock(stream, nodes, RulesClass::Instance->MaxVeinholeGrowth * 8))) { // 0x8871E0 +0xDC
			return false;
		}
		// From here a failed write moves on to the next monster. The heap
		// is read without a test.
		PriorityQueueClass const * const queue = monster->Queue; // +0xB0
		if constexpr (Fixes::Enabled) {
			// FIX VeinholeHeapNotMade (the save): the executable reads
			// Count and Capacity through a heap operator new could not
			// make (null: a fault); this writes nothing more for the
			// monster then.
			if (queue == nullptr) {
				continue;
			}
		}
		if (Failed(WriteWord(stream, static_cast<unsigned>(queue->Count)))
			|| Failed(WriteWord(stream, static_cast<unsigned>(queue->Capacity)))) {
			continue;
		}
		for (int k = 0; k < queue->Capacity; ++k) {
			// (entry - Nodes) >> 3 on the 32-bit addresses, shifted
			// arithmetically: an empty entry gives -(Nodes / 8).
			int const index = static_cast<int>(TriggerImage::IdOf(queue->Nodes[k]) - TriggerImage::IdOf(nodes)) >> 3;
			if (Failed(WriteWord(stream, static_cast<unsigned>(index)))) {
				break;
			}
		}
	}
	return true;
}
