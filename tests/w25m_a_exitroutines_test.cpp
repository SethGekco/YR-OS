// The exit routines of the middle range's statics (wave 25b), each pinned by
// a test of the destructor the static's type has (the marker sits on the
// static's definition), and the generator object's destructor the
// MapSeedClass::Instance routine jumps to. Expected values by hand from the
// disassembly.
// The vectors' routines are the inline DynamicVectorClass destructor (the
// 88-byte ones behind a once-only guard bit, the 59-byte ones without): the
// vtable back to VectorClass's, the block freed when the vector owns it,
// IsAllocated and Capacity 0.
// VERIFIES 0x53CAB0
// VERIFIES 0x54FE00
// VERIFIES 0x554680
// VERIFIES 0x554700
// VERIFIES 0x5569E0
// VERIFIES 0x58BC70
// VERIFIES 0x5D4D10
// MapClass::InvalidCell's routine is `mov ecx, 0xABDC50` and a jump to
// CellClass's destructor (0x47BB60).
// VERIFIES 0x565080
// MapSeedClass::Instance's routine is `mov ecx, 0xABDFD8` and a jump to the
// generator object's destructor 0x5958E0.
// VERIFIES 0x58B760
// VERIFIES 0x5958E0
#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "ionblast/ionblastclass.h"
#include "laserdraw/laserdrawclass.h"
#include "lighting/lightsourceclass.h"
#include "linetrail/linetrail.h"
#include "mapseed/mapregionclass.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/rmgcells.h"
#include "scenario/previewclass.h"
#include "ui/inputmanagerclass.h"

#include <cstdio>
#include <cstdlib>
#include <new>

namespace {

bool Watching = false;
void * Freed[64];
int FreedCount = 0;

bool WasFreed(void const * block)
{
	for (int i = 0; i < FreedCount; ++i) {
		if (Freed[i] == block) {
			return true;
		}
	}
	return false;
}

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (Watching && block != nullptr && FreedCount < 64) {
		Freed[FreedCount++] = block;
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

void * operator new[](std::size_t size)
{
	return operator new(size);
}

void operator delete[](void * block) noexcept
{
	operator delete(block);
}

void operator delete[](void * block, std::size_t) noexcept
{
	operator delete(block);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A vector made in storage, given storage by AddItem, then destroyed as the
// exit routine destroys the static.
template<class Vector, class Item>
void TestVector(char const * name, Item item)
{
	alignas(Vector) unsigned char storage[sizeof(Vector)];
	Vector * const vector = new (storage) Vector;
	vector->AddItem(item);
	vector->AddItem(item);
	void * const items = vector->Items;
	bool const filled = items != nullptr && vector->IsAllocated && vector->Count == 2;
	FreedCount = 0;
	Watching = true;
	vector->~Vector();
	Watching = false;
	char what[128];
	std::snprintf(what, sizeof(what), "%s: filled, then its storage freed", name);
	Check(what, filled && WasFreed(items));
	std::snprintf(what, sizeof(what), "%s: Items, IsAllocated and Capacity cleared", name);
	Check(what, vector->Items == nullptr && !vector->IsAllocated && vector->Capacity == 0);
}

template<class T>
void TestPointerVector(char const * name)
{
	TestVector<DynamicVectorClass<T *>>(name, static_cast<T *>(nullptr));
}

void TestVectors()
{
	TestPointerVector<IonBlastClass>("IonBlastClass::Array (0x53CAB0)");
	TestPointerVector<LaserDrawClass>("LaserDrawClass::Array (0x54FE00)");
	TestPointerVector<LightSourceClass>("LightSourceClass::Array (0x554680)");
	TestPointerVector<LightSourceClass::PendingCellClass>("LightSourceClass::PendingCells (0x554700)");
	TestPointerVector<LineTrail>("LineTrail::Array (0x5569E0)");
	TestPointerVector<MapRegionClass>("MapRegionClass::Array (0x58BC70)");
	TestVector<DynamicVectorClass<AcceleratorTracker>>("Accelerators (0x5D4D10)", AcceleratorTracker{});
	// The statics themselves start empty.
	Check("the statics start empty", IonBlastClass::Array.Count == 0 && LaserDrawClass::Array.Count == 0
		&& LightSourceClass::Array.Count == 0 && LightSourceClass::PendingCells.Count == 0
		&& LineTrail::Array.Count == 0 && Accelerators.Count == 0);
}

// 0x565080: the invalid cell's destructor, CellClass's: the cell's object
// list cleared, its fogged-objects list deleted.
void TestInvalidCell()
{
	alignas(CellClass) unsigned char storage[sizeof(CellClass)];
	CellClass * const cell = new (storage) CellClass;
	int marker = 0;
	cell->FirstObject = reinterpret_cast<ObjectClass *>(&marker);
	cell->LightConvert = nullptr;
	cell->~CellClass();
	Check("InvalidCell (0x565080): CellClass's destructor clears the object list", cell->FirstObject == nullptr);
}

// 0x5958E0 (through 0x58B760): a plain object's destruction leaves the
// generator's globals alone; the generator object's deletes the regions,
// frees the grid and deletes the settings copy and the preview.
void TestGeneratorDestructor()
{
	int const dimension = AStarClass::MapCellDimension;
	AStarClass::MapCellDimension = 4;
	RMGCellDataStruct * const grid = RMG::NewGrid();
	RMG::Cells = grid;
	// Two regions listed as the generator lists them (the plain
	// constructor does not list a region).
	MapRegionClass * const region = new MapRegionClass();
	MapRegionClass * const second = new MapRegionClass();
	MapRegionClass::Array.AddItem(region);
	MapRegionClass::Array.AddItem(second);
	int const regions = MapRegionClass::Array.Count;

	{
		alignas(MapSeedClass) unsigned char storage[sizeof(MapSeedClass)];
		MapSeedClass * const plain = new (storage) MapSeedClass();
		plain->~MapSeedClass();
		Check("plain: the grid kept", RMG::Cells == grid);
		Check("plain: the regions kept", MapRegionClass::Array.Count == regions && regions >= 2);
	}

	alignas(MapSeedClass) unsigned char storage[sizeof(MapSeedClass)];
	MapSeedClass * const generator = new (storage) MapSeedClass(MapSeedClass::GeneratorTag::Generator);
	MapSeedClass * const settings = new MapSeedClass();
	PreviewClass * const preview = new PreviewClass();
	generator->LastSettings = settings;
	generator->Preview = preview;
	MapRegionClass::NextIndex = 7;
	grid[5].MapRegionIndex = 3;
	FreedCount = 0;
	Watching = true;
	generator->~MapSeedClass();
	Watching = false;
	Check("generator: every region deleted", MapRegionClass::Array.Count == 0 && WasFreed(region)
		&& WasFreed(second));
	Check("generator: the region count back to 0", MapRegionClass::NextIndex == 0);
	Check("generator: the grid freed", RMG::Cells == nullptr && WasFreed(grid));
	Check("generator: the settings copy and the preview deleted", WasFreed(settings) && WasFreed(preview)
		&& generator->LastSettings == nullptr && generator->Preview == nullptr);

	// Without a grid or regions: nothing to free but the object's own.
	MapSeedClass * const empty = new (storage) MapSeedClass(MapSeedClass::GeneratorTag::Generator);
	empty->~MapSeedClass();
	Check("generator: empty, nothing touched", RMG::Cells == nullptr && MapRegionClass::Array.Count == 0);
	AStarClass::MapCellDimension = dimension;
}

} // namespace

int main()
{
	TestVectors();
	TestInvalidCell();
	TestGeneratorDestructor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
