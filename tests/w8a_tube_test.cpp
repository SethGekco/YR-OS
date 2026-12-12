// VERIFIES 0x727FD0 (TubeClass::TubeClass)
// VERIFIES 0x728710 (TubeClass::~TubeClass)
// VERIFIES 0x7286D0 (TubeClass::GetClassID)
// VERIFIES 0x7286C0 (TubeClass::WhatAmI)
// VERIFIES 0x7286B0 (TubeClass::Size)
// VERIFIES 0x728630 (TubeClass::ComputeCRC)
// Expected values by hand, from the pseudocode; the checksum is compared
// with a second engine fed the same values in the order the pseudocode
// feeds them.
#include "tube/tubeclass.h"

#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "runtime/crc.h"
#include "scenario/scenarioclass.h"

#include <cstdio>
#include <cstring>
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

// A 0x40000-entry map with cells only where the test puts them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(4)
	{
		OldItems = MapClass::Instance.Cells.Items;
		OldCapacity = MapClass::Instance.Cells.Capacity;
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = OldItems;
		MapClass::Instance.Cells.Capacity = OldCapacity;
	}
	CellClass & Put(short x, short y)
	{
		CellClass & cell = Storage[Used++]; // never more than the four made
		cell.MapCoords = CellStruct{x, y};
		Cells[y * 0x200 + x] = &cell;
		return cell;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
	CellClass ** OldItems;
	int OldCapacity;
};

// Someone who holds pointers to everything: hears a tube that goes away.
class Listener : public AbstractClass
{
public:
	Listener() { PointerExpiredNotification::NotifyInvalidObject.Array.AddItem(this); }
	~Listener() override
	{
		DynamicVectorClass<AbstractClass *> & list = PointerExpiredNotification::NotifyInvalidObject.Array;
		int const index = list.FindItemIndex(this);
		if (index != -1) {
			list.RemoveItem(index);
		}
	}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		++Heard;
		LastObject = object;
		LastRemoved = removed;
	}
	int Heard = 0;
	AbstractClass * LastObject = nullptr;
	bool LastRemoved = false;
};

void TestTube()
{
	static ScenarioClass scenario;
	ScenarioClass * const oldScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	Board board;
	// After the board: its four cells take unique ids of their own (the
	// CellClass constructor, wave 12a).
	scenario.UniqueID = 40;
	CellClass & entrance = board.Put(7, 9);
	CellClass & second = board.Put(8, 9);
	CellClass & invalid = MapClass::InvalidCell;
	short const oldInvalidTube = invalid.TubeIndex;
	int const before = TubeClass::Array.Count;

	Check("the array pair follows the vector", &TubeClass::ArrayItems == &TubeClass::Array.Items
		&& &TubeClass::ArrayCount == &TubeClass::Array.Count);

	// A tube at the zero cell: listed, no cell is told.
	CellStruct const nowhere{0, 0};
	TubeClass * const first = new TubeClass(&nowhere, 5);
	Check("ctor: a new id", first->UniqueID == 41 && scenario.UniqueID == 41);
	Check("ctor: both cells are the one given, the exit facing, no steps", first->EnterCell.X == 0
		&& first->EnterCell.Y == 0 && first->ExitCell.X == 0 && first->ExitCell.Y == 0 && first->ExitFace == 5
		&& first->FaceCount == 0);
	bool unused = true;
	for (int i = 0; i < 100; ++i) {
		unused = unused && first->Faces[i] == -1;
	}
	Check("ctor: all hundred steps unused", unused);
	Check("ctor: listed", TubeClass::Array.Count == before + 1 && TubeClass::Array.Items[before] == first
		&& TubeClass::ArrayCount == before + 1 && TubeClass::ArrayItems[before] == first);
	Check("ctor: the zero cell tells no map cell", invalid.TubeIndex == oldInvalidTube);

	// Tubes on cells: each cell takes its tube's index.
	CellStruct const at{7, 9};
	TubeClass * const tube = new TubeClass(&at, 2);
	Check("ctor: on a cell", tube->EnterCell.X == 7 && tube->EnterCell.Y == 9 && tube->ExitCell.X == 7
		&& tube->ExitCell.Y == 9 && tube->ExitFace == 2 && tube->UniqueID == 42);
	Check("ctor: the cell takes the tube's index", entrance.TubeIndex == before + 1);
	CellStruct const next{8, 9};
	TubeClass * const third = new TubeClass(&next, 0);
	Check("ctor: the next cell the next index", second.TubeIndex == before + 2 && TubeClass::Array.Count == before + 3);
	// Only the zero cell is nowhere: (0, 3) is a place (not on this board:
	// the invalid cell takes the index).
	CellStruct const edge{0, 3};
	TubeClass * const fourth = new TubeClass(&edge, 1);
	Check("ctor: a cell off the board writes the invalid cell", invalid.TubeIndex == before + 3);
	invalid.TubeIndex = oldInvalidTube;

	// The slots.
	AbstractClass & slot = *tube;
	Check("kind", slot.WhatAmI() == AbstractType::Tube && static_cast<int>(slot.WhatAmI()) == 0x35);
	Check("size", slot.Size() == 0x1C4);
	ClassID id{};
	ClassID const want{0x0B4CA41Cu, 0xB3A7, 0x11D1, {0xB4, 0x57, 0x00, 0x60, 0x97, 0xC6, 0xA9, 0x79}};
	Check("class id", slot.GetClassID(&id) == 0 && std::memcmp(&id, &want, sizeof id) == 0);
	Check("class id: no pointer", slot.GetClassID(nullptr) == static_cast<long>(0x80004003u));

	// The checksum: AbstractClass's words (the id, the dirty flag), the
	// four shorts of the cells, the exit facing, the steps, their count.
	tube->ExitCell = CellStruct{12, -3};
	tube->Faces[0] = 4;
	tube->Faces[1] = 6;
	tube->Faces[99] = 7;
	tube->FaceCount = 2;
	tube->Dirty = true;
	{
		CRCEngine got;
		slot.ComputeCRC(got);
		CRCEngine twin;
		twin(tube->UniqueID);
		twin(tube->Dirty);
		twin(static_cast<short>(7));
		twin(static_cast<short>(9));
		twin(static_cast<short>(12));
		twin(static_cast<short>(-3));
		twin(2);
		for (int i = 0; i < 100; ++i) {
			twin(i == 0 ? 4 : i == 1 ? 6 : i == 99 ? 7 : -1);
		}
		twin(2);
		Check("checksum", got() == twin());
	}

	// The destructor: announced (no list hears of a tube's kind; what the
	// announcement does for every kind is seen instead: the display lets
	// go of a "building being placed" at the same address, a comparison
	// of addresses only), the entrance cell forgets the tube, the array
	// closes up; the cells of the later tubes keep their (now stale)
	// indices.
	{
		Listener listener;
		ObjectClass * const oldBuilding = DisplayClass::Instance.CurrentBuilding;
		DisplayClass::Instance.CurrentBuilding = reinterpret_cast<ObjectClass *>(tube);
		delete tube;
		Check("dtor: announced", DisplayClass::Instance.CurrentBuilding == nullptr);
		Check("dtor: the object list does not hear of a tube", listener.Heard == 0);
		DisplayClass::Instance.CurrentBuilding = oldBuilding;
	}
	Check("dtor: the entrance cell forgets the tube", entrance.TubeIndex == -1);
	Check("dtor: out of the array", TubeClass::Array.Count == before + 3 && TubeClass::Array.Items[before + 1] == third
		&& TubeClass::Array.Items[before + 2] == fourth);
	Check("dtor: quirk: the later tubes' cells keep their indices", second.TubeIndex == before + 2);

	// A cell that names another tube's index is left alone: `third` is
	// now at before + 1, its cell says before + 2.
	delete third;
	Check("dtor: a cell with another index is left alone", second.TubeIndex == before + 2
		&& TubeClass::Array.Count == before + 2);
	// The tube at the zero cell looks at the cell there (not on this
	// board: the invalid cell), which names no tube.
	invalid.TubeIndex = static_cast<short>(before);
	delete first;
	Check("dtor: the zero cell's tube clears the cell it finds there", invalid.TubeIndex == -1
		&& TubeClass::Array.Count == before + 1 && TubeClass::Array.Items[before] == fourth);
	invalid.TubeIndex = oldInvalidTube;
	delete fourth;
	Check("dtor: the array is as before", TubeClass::Array.Count == before);
	second.TubeIndex = -1;
	ScenarioClass::Instance = oldScenario;
}

} // namespace

int main()
{
	CellStruct const oldInvalid = MapClass::InvalidCell.MapCoords;
	TestTube();
	MapClass::InvalidCell.MapCoords = oldInvalid;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
