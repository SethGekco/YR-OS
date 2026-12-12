// VERIFIES 0x4D08B0 (FoggedObjectClass constructor),
// VERIFIES 0x4D1650 (FoggedObjectClass destructor),
// VERIFIES 0x4D2910 (FoggedObjectClass deleting destructor),
// VERIFIES 0x4D28D0 (FoggedObjectClass::GetMapCoords),
// VERIFIES 0x4D2810 (FoggedObjectClass::ComputeCRC),
// VERIFIES 0x4D24A0 (FoggedObjectClass::Save),
// VERIFIES 0x4D2510 (FoggedObjectClass::Load),
// VERIFIES 0x4D2DB0 (VectorClass<FoggedObjectClass::DrawRecord> constructor),
// VERIFIES 0x4D2E40 (IndexClass<FoggedObjectClass *>::Increase_Table_Size),
// VERIFIES 0x4D2F00 (IndexClass<FoggedObjectClass *>::Search_Sorted),
// VERIFIES 0x4101C0 (AbstractClass::AbstractClass(NoInit)) and
// VERIFIES 0x4105A0 (AbstractClass deleting destructor).
// Expected values worked out by hand from the pseudocode and the
// disassembly; the checksum is compared with the same engine fed the
// fields one by one in the order of the pseudocode.
#include "fakes.h"

#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "foggedobject/foggedobjectclass.h"
#include "game/globals.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "runtime/crc.h"
#include "swizzle/swizzlemanagerclass.h"
#include "tactical/tacticalclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

class Tape : public IStream
{
public:
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long *) override
	{
		ReadSizes.push_back(count);
		if (static_cast<int>(ReadSizes.size()) == FailRead) {
			return static_cast<long>(static_cast<int>(0x80070005u));
		}
		for (unsigned long i = 0; i < count; ++i) {
			static_cast<unsigned char *>(buffer)[i] = Position < Data.size() ? Data[Position] : 0;
			++Position;
		}
		return static_cast<long>(ReadSizes.size()); // 1, 2, 3 ..: which read answered last
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long *) override
	{
		WriteSizes.push_back(count);
		if (static_cast<int>(WriteSizes.size()) == FailWrite) {
			return static_cast<long>(static_cast<int>(0x80070070u));
		}
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Data.insert(Data.end(), bytes, bytes + count);
		return 5;
	}
	std::vector<unsigned char> Data;
	std::size_t Position = 0;
	std::vector<unsigned long> ReadSizes;
	std::vector<unsigned long> WriteSizes;
	int FailRead = 0;
	int FailWrite = 0;
};

unsigned Word(std::vector<unsigned char> const & bytes, std::size_t at)
{
	return static_cast<unsigned>(bytes[at]) | static_cast<unsigned>(bytes[at + 1]) << 8
		| static_cast<unsigned>(bytes[at + 2]) << 16 | static_cast<unsigned>(bytes[at + 3]) << 24;
}

std::vector<CellClass *> cells(0x40000, nullptr);

void TestContainers()
{
	using Record = FoggedObjectClass::DrawRecord;
	// The vector of pictures constructs its records.
	VectorClass<Record> owned(3);
	bool zero = owned.Items != nullptr;
	for (int i = 0; zero && i < 3; ++i) {
		zero = owned.Items[i].Type == nullptr && owned.Items[i].Frame == 0 && !owned.Items[i].Flag08
			&& owned.Items[i].Unknown0C == 0;
	}
	Check("records: an owned block of cleared records", zero && owned.Capacity == 3 && owned.IsAllocated && owned.IsInitialized);
	Record buffer[2];
	buffer[0].Frame = 7;
	buffer[1].Flag08 = true;
	buffer[1].Unknown0C = 9;
	VectorClass<Record> borrowed(2, buffer);
	Check("records: the caller's buffer is cleared", borrowed.Items == buffer && !borrowed.IsAllocated && buffer[0].Frame == 0
		&& !buffer[1].Flag08 && buffer[1].Unknown0C == 0);
	buffer[0].Frame = 7;
	VectorClass<Record> none(0, buffer);
	Check("records: no capacity, nothing touched", none.Items == nullptr && none.Capacity == 0 && buffer[0].Frame == 7);

	// The table by key.
	IndexClass<FoggedObjectClass *> index;
	FoggedObjectClass * const a = reinterpret_cast<FoggedObjectClass *>(0x1000);
	FoggedObjectClass * const b = reinterpret_cast<FoggedObjectClass *>(0x2000);
	FoggedObjectClass * const c = reinterpret_cast<FoggedObjectClass *>(0x3000);
	Check("index: a negative growth", !index.Increase_Table_Size(-1) && index.IndexSize == 0);
	Check("index: growth", index.Increase_Table_Size(2) && index.IndexSize == 2 && index.IndexCount == 0);
	index.Add_Index(50, a);
	index.Add_Index(-7, b);
	index.Archive = index.IndexTable;
	Check("index: growth keeps the pairs", index.Increase_Table_Size(3) && index.IndexSize == 5 && index.IndexCount == 2
		&& index.IndexTable[0].ID == 50 && index.IndexTable[0].Data == a && index.IndexTable[1].ID == -7
		&& index.IndexTable[1].Data == b && index.Archive == nullptr);
	index.Add_Index(20, c);
	// The search (after the sort the first lookup does): signed keys.
	Check("index: found", index[50] == a && index[-7] == b && index[20] == c);
	Check("index: absent", !index.Is_Present(21) && !index.Is_Present(-8) && !index.Is_Present(51) && index[0] == nullptr);
	Check("index: sorted by signed key", index.IsSorted && index.IndexTable[0].ID == -7 && index.IndexTable[1].ID == 20
		&& index.IndexTable[2].ID == 50);
}

void TestObject()
{
	int const listed = FoggedObjectClass::Array.Count;
	int const indexed = FoggedObjectClass::Index.IndexCount;
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = nullptr;
	{
		FoggedObjectClass fogged;
		Check("constructor: listed", FoggedObjectClass::Array.Count == listed + 1
			&& FoggedObjectClass::Array.Items[listed] == &fogged);
		Check("constructor: not indexed", FoggedObjectClass::Index.IndexCount == indexed);
		Check("constructor: fields", fogged.unknown_24 == -1 && fogged.Owner == nullptr && fogged.unknown_2C == 0
			&& fogged.CoveredType == AbstractType::None && fogged.Location.X == 0 && fogged.Location.Y == 0
			&& fogged.Location.Z == 0 && fogged.Bounds.X == 0 && fogged.Bounds.Width == 0 && fogged.Level == 0
			&& fogged.unknown_54 == -1 && fogged.unknown_58 == 0 && fogged.unknown_74);
		Check("constructor: no pictures", fogged.DrawRecords.Count == 0 && fogged.DrawRecords.Items == nullptr
			&& fogged.DrawRecords.CapacityIncrement == 10);
		Check("constructor: an AbstractClass", fogged.UniqueID == -1 && fogged.WhatAmI() == AbstractType::FoggedObject);

		// The cell of the position, toward zero.
		fogged.Location = CoordStruct{700, -300, 5};
		CellStruct cell{9, 9};
		Check("GetMapCoords", fogged.GetMapCoords(&cell) == &cell && cell.X == 2 && cell.Y == -1);
		fogged.Location = CoordStruct{-256, 255, 0};
		fogged.GetMapCoords(&cell);
		Check("GetMapCoords: a whole cell back", cell.X == -1 && cell.Y == 0);

		// The key: 0x7FFFFFFF - 37962 x - 37814 y - kind.
		Check("IndexKey", FoggedObjectClass::IndexKey(CellStruct{3, 5}, AbstractType::Building) == 2147180685);
		Check("IndexKey: the origin", FoggedObjectClass::IndexKey(CellStruct{0, 0}, AbstractType::None) == 0x7FFFFFFF);
		Check("IndexKey: negative cells wrap", FoggedObjectClass::IndexKey(CellStruct{-1, 0}, AbstractType::Terrain)
			== static_cast<int>(0x7FFFFFFFu + 37962u - 36u));

		// The checksum.
		fogged.UniqueID = 77;
		fogged.Dirty = true;
		fogged.unknown_24 = 11;
		fogged.unknown_2C = 12;
		fogged.CoveredType = AbstractType::Terrain;
		fogged.Location = CoordStruct{1, 2, 3};
		fogged.Bounds = RectangleStruct{4, 5, 6, 7};
		fogged.Level = 8;
		fogged.unknown_54 = 9;
		fogged.unknown_58 = 10;
		fogged.Owner = reinterpret_cast<HouseClass *>(0x5000);
		fogged.DrawRecords.AddItem(FoggedObjectClass::DrawRecord{});
		fogged.DrawRecords.AddItem(FoggedObjectClass::DrawRecord{});
		CRCEngine crc;
		fogged.ComputeCRC(crc);
		CRCEngine expected;
		expected(77);
		expected(true);
		for (int value : {11, 12, 36, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 2}) {
			expected(value);
		}
		Check("ComputeCRC", crc() == expected());
		fogged.Owner = nullptr;
		CRCEngine again;
		fogged.ComputeCRC(again);
		Check("ComputeCRC: the owner is left out", again() == expected());
		fogged.CoveredType = AbstractType::None;
	}
	Check("destructor: off the list", FoggedObjectClass::Array.Count == listed);

	// The destructor's index entry, the building's marks and the dirty
	// rectangle.
	CellClass ** const oldCells = MapClass::Instance.Cells.Items;
	int const oldCapacity = MapClass::Instance.Cells.Capacity;
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	bool const savedActive = Game::IsActive;
	Game::IsActive = true;
	static CellClass under;
	under.MapCoords = CellStruct{40, 41};
	cells[41 * 0x200 + 40] = &under;
	static TacticalClass tactical;
	RectangleStruct const savedView = TacticalClass::view_bound;
	TacticalClass::view_bound = RectangleStruct{0, 0, 800, 600};
	tactical.TacticalPos = Point2D{100, 50};
	{
		FakeBuilding building;
		static FakeAnim first, second;
		building.Anims[0] = &first;
		building.Anims[20] = &second;
		building.IsFogged = true;
		first.IsFogged = true;
		second.IsFogged = true;
		under.FirstObject = &building;

		auto * const fogged = new FoggedObjectClass;
		fogged->CoveredType = AbstractType::Building;
		fogged->Location = CoordStruct{40 * 256 + 10, 41 * 256 + 200, 0};
		fogged->Bounds = RectangleStruct{300, 250, 60, 40};
		int const key = FoggedObjectClass::IndexKey(CellStruct{40, 41}, AbstractType::Building);
		FoggedObjectClass::Index.Add_Index(key, fogged);
		FoggedObjectClass::Index.Add_Index(key + 1, reinterpret_cast<FoggedObjectClass *>(0x10));
		FoggedObjectClass::Index.Add_Index(key - 1, reinterpret_cast<FoggedObjectClass *>(0x20));

		TacticalClass::Instance = &tactical;
		Drawing::DirtyAreas.Count = 0;
		delete fogged; // slot 8
		Check("destructor: off the list again", FoggedObjectClass::Array.Count == listed);
		Check("destructor: its key leaves the index", FoggedObjectClass::Index.IndexCount == indexed + 2
			&& !FoggedObjectClass::Index.Is_Present(key) && FoggedObjectClass::Index.Is_Present(key + 1)
			&& FoggedObjectClass::Index.Is_Present(key - 1));
		Check("destructor: the building is no longer fogged", !building.IsFogged && !first.IsFogged && !second.IsFogged);
		Check("destructor: the rectangle is dirty, in view pixels", Drawing::DirtyAreas.Count == 1
			&& Drawing::DirtyAreas.Items[0] == DirtyAreaStruct{RectangleStruct{200, 200, 60, 40}, false});

		// Another kind leaves the building alone; without a view nothing
		// is registered.
		building.IsFogged = true;
		first.IsFogged = true;
		TacticalClass::Instance = nullptr;
		Drawing::DirtyAreas.Count = 0;
		{
			FoggedObjectClass tree;
			tree.CoveredType = AbstractType::Terrain;
			tree.Location = CoordStruct{40 * 256 + 10, 41 * 256 + 200, 0};
			tree.Bounds = RectangleStruct{300, 250, 60, 40};
		}
		Check("destructor: only a fogged building clears the marks", building.IsFogged && first.IsFogged);
		Check("destructor: no view, nothing registered", Drawing::DirtyAreas.Count == 0);

		// Quirk: the entry that goes is the one the search finds for the
		// key, whoever it belongs to.
		FoggedObjectClass * const stranger = reinterpret_cast<FoggedObjectClass *>(0x30);
		int const treeKey = FoggedObjectClass::IndexKey(CellStruct{40, 41}, AbstractType::Terrain);
		FoggedObjectClass::Index.Add_Index(treeKey, stranger);
		{
			FoggedObjectClass tree; // never entered in the index itself
			tree.CoveredType = AbstractType::Terrain;
			tree.Location = CoordStruct{40 * 256 + 10, 41 * 256 + 200, 0};
		}
		Check("destructor: removes whatever has its key", !FoggedObjectClass::Index.Is_Present(treeKey));
		FoggedObjectClass::Index.Remove_Index(key + 1);
		FoggedObjectClass::Index.Remove_Index(key - 1);
		under.FirstObject = nullptr;
		building.Anims[0] = nullptr;
		building.Anims[20] = nullptr;
	}
	TacticalClass::view_bound = savedView;
	TacticalClass::Instance = savedTactical;
	Game::IsActive = savedActive;
	MapClass::Instance.Cells.Items = oldCells;
	MapClass::Instance.Cells.Capacity = oldCapacity;
}

void TestPersistence()
{
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = nullptr;
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance;
	int const pending = swizzle.Swizzles_Old.Count;
	int const announced = swizzle.Swizzles_New.Count;
	int const indexed = FoggedObjectClass::Index.IndexCount;

	std::vector<unsigned char> saved;
	{
		FoggedObjectClass fogged;
		fogged.UniqueID = 0x0A0B0C0D;
		fogged.unknown_24 = 21;
		fogged.Owner = reinterpret_cast<HouseClass *>(0x11223344);
		fogged.unknown_2C = 22;
		fogged.CoveredType = AbstractType::Terrain;
		fogged.Location = CoordStruct{3 * 256 + 5, 4 * 256 + 6, 7};
		fogged.Bounds = RectangleStruct{31, 32, 33, 34};
		fogged.Level = 2;
		fogged.unknown_54 = 23;
		fogged.unknown_58 = 24;
		fogged.unknown_74 = false;
		FoggedObjectClass::DrawRecord record;
		record.Type = reinterpret_cast<ObjectTypeClass *>(0x55667788);
		record.Frame = 12;
		record.Flag08 = true;
		record.Unknown0C = -3;
		fogged.DrawRecords.AddItem(record);
		record.Type = reinterpret_cast<ObjectTypeClass *>(0x66778899);
		record.Frame = 13;
		record.Flag08 = false;
		record.Unknown0C = 4;
		fogged.DrawRecords.AddItem(record);
		fogged.Dirty = true;

		Check("Save: no stream", static_cast<int>(fogged.Save(nullptr, 1)) == static_cast<int>(0x80004003u));
		Tape out;
		Check("Save: answers 0", fogged.Save(&out, 1) == 0 && !fogged.Dirty);
		Check("Save: id, image, count, records", out.WriteSizes.size() == 5 && out.WriteSizes[0] == 4 && out.WriteSizes[1] == 0x78
			&& out.WriteSizes[2] == 4 && out.WriteSizes[3] == 16 && out.WriteSizes[4] == 16);
		std::size_t const image = 4;
		Check("Save: the image", Word(out.Data, image + 0x10) == 0x0A0B0C0D && Word(out.Data, image + 0x24) == 21
			&& Word(out.Data, image + 0x28) == 0x11223344 && Word(out.Data, image + 0x2C) == 22
			&& Word(out.Data, image + 0x30) == 36 && Word(out.Data, image + 0x34) == 3 * 256 + 5
			&& Word(out.Data, image + 0x38) == 4 * 256 + 6 && Word(out.Data, image + 0x3C) == 7
			&& Word(out.Data, image + 0x40) == 31 && Word(out.Data, image + 0x4C) == 34
			&& Word(out.Data, image + 0x50) == 2 && Word(out.Data, image + 0x54) == 23
			&& Word(out.Data, image + 0x58) == 24 && Word(out.Data, image + 0x6C) == 2 && out.Data[image + 0x74] == 0);
		std::size_t const records = 4 + 0x78;
		Check("Save: the count and the records", Word(out.Data, records) == 2 && Word(out.Data, records + 4) == 0x55667788
			&& Word(out.Data, records + 8) == 12 && out.Data[records + 12] == 1 && Word(out.Data, records + 16) == 0xFFFFFFFD
			&& Word(out.Data, records + 20) == 0x66778899 && Word(out.Data, records + 24) == 13
			&& out.Data[records + 28] == 0 && Word(out.Data, records + 32) == 4);
		saved = out.Data;

		Tape failCount;
		failCount.FailWrite = 3;
		Check("Save: a failed count is answered", static_cast<int>(fogged.Save(&failCount, 0)) == static_cast<int>(0x80070070u)
			&& failCount.WriteSizes.size() == 3);
		Tape failRecord;
		failRecord.FailWrite = 4;
		Check("Save: a failed record ends the writing with 0", fogged.Save(&failRecord, 0) == 0
			&& failRecord.WriteSizes.size() == 4);
		Tape failImage;
		failImage.FailWrite = 2;
		Check("Save: a failed image is answered", static_cast<int>(fogged.Save(&failImage, 0)) == static_cast<int>(0x80070070u)
			&& failImage.WriteSizes.size() == 2);
		fogged.Owner = nullptr;
	}

	{
		FoggedObjectClass loaded;
		FoggedObjectClass::DrawRecord stale;
		stale.Frame = 99;
		loaded.DrawRecords.AddItem(stale);
		FoggedObjectClass::DrawRecord * const oldItems = loaded.DrawRecords.Items;
		Tape in;
		in.Data = saved;
		long const result = loaded.Load(&in);
		Check("Load: the answer of the last read", result == 5 && in.ReadSizes.size() == 5 && in.ReadSizes[0] == 4
			&& in.ReadSizes[1] == 0x78 && in.ReadSizes[2] == 4 && in.ReadSizes[3] == 16 && in.ReadSizes[4] == 16);
		Check("Load: the fields", loaded.UniqueID == 0x0A0B0C0D && loaded.unknown_24 == 21 && loaded.unknown_2C == 22
			&& loaded.CoveredType == AbstractType::Terrain && loaded.Location.X == 3 * 256 + 5 && loaded.Location.Y == 4 * 256 + 6
			&& loaded.Location.Z == 7 && loaded.Bounds.X == 31 && loaded.Bounds.Y == 32 && loaded.Bounds.Width == 33
			&& loaded.Bounds.Height == 34 && loaded.Level == 2 && loaded.unknown_54 == 23 && loaded.unknown_58 == 24
			&& !loaded.unknown_74);
		Check("Load: announced under the saved address", swizzle.Swizzles_New.Count == announced + 1
			&& swizzle.Swizzles_New.Items[announced].ID == Word(saved, 0)
			&& swizzle.Swizzles_New.Items[announced].Pointer == static_cast<void *>(static_cast<AbstractClass *>(&loaded)));
		Check("Load: the owner is left to the swizzle manager", loaded.Owner == nullptr
			&& swizzle.Swizzles_Old.Count == pending + 3 && swizzle.Swizzles_Old.Items[pending].ID == 0x11223344
			&& swizzle.Swizzles_Old.Items[pending].Pointer == static_cast<void *>(&loaded.Owner));
		Check("Load: the pictures", loaded.DrawRecords.Count == 2 && loaded.DrawRecords.Items[0].Frame == 12
			&& loaded.DrawRecords.Items[0].Flag08 && loaded.DrawRecords.Items[0].Unknown0C == -3
			&& loaded.DrawRecords.Items[1].Frame == 13 && !loaded.DrawRecords.Items[1].Flag08
			&& loaded.DrawRecords.Items[1].Unknown0C == 4);
		Check("Load: the types are left to the swizzle manager", loaded.DrawRecords.Items[0].Type == nullptr
			&& loaded.DrawRecords.Items[1].Type == nullptr && swizzle.Swizzles_Old.Items[pending + 1].ID == 0x55667788
			&& swizzle.Swizzles_Old.Items[pending + 2].ID == 0x66778899
			&& swizzle.Swizzles_Old.Items[pending + 2].Pointer == static_cast<void *>(&loaded.DrawRecords.Items[1].Type));
		int const key = FoggedObjectClass::IndexKey(CellStruct{3, 4}, AbstractType::Terrain);
		Check("Load: indexed under its key", FoggedObjectClass::Index.IndexCount == indexed + 1
			&& FoggedObjectClass::Index[key] == &loaded);
		::operator delete(oldItems); // the vector was made anew; its old block is not freed

		// Failed reads.
		FoggedObjectClass broken;
		Tape noCount;
		noCount.Data = saved;
		noCount.FailRead = 3;
		Check("Load: a failed count", static_cast<int>(broken.Load(&noCount)) == static_cast<int>(0x80070005u)
			&& FoggedObjectClass::Index.IndexCount == indexed + 1 && broken.DrawRecords.Count == 0);
		FoggedObjectClass half;
		Tape noRecord;
		noRecord.Data = saved;
		noRecord.FailRead = 5;
		Check("Load: a failed record", static_cast<int>(half.Load(&noRecord)) == static_cast<int>(0x80070005u)
			&& half.DrawRecords.Count == 1 && FoggedObjectClass::Index.IndexCount == indexed + 1);
		Tape noImage;
		noImage.Data = saved;
		noImage.FailRead = 1;
		FoggedObjectClass untouched;
		Check("Load: a failed start", static_cast<int>(untouched.Load(&noImage)) == static_cast<int>(0x80070005u)
			&& untouched.unknown_24 == -1 && noImage.ReadSizes.size() == 1);
		// The three objects leave as plain ones: nothing of theirs is in
		// the index.
		broken.CoveredType = AbstractType::None;
		broken.Location = CoordStruct{0, 0, 0};
		half.CoveredType = AbstractType::None;
		half.Location = CoordStruct{0, 0, 0};
	}
	Check("Load: the destructor takes the object out of the index", FoggedObjectClass::Index.IndexCount == indexed);
	swizzle.Swizzles_Old.Count = pending;
	swizzle.Swizzles_New.Count = announced;
	TacticalClass::Instance = savedTactical;
}

class Thing : public AbstractClass
{
public:
	Thing() = default;
	explicit Thing(AbstractClass::NoInit tag) : AbstractClass(tag) {}
	~Thing() override { ++Destroyed; }
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	static int Destroyed;
};
int Thing::Destroyed = 0;

void TestAbstract()
{
	// The no-init constructor sets nothing but the vtable: built over a
	// live object's storage, the fields stay.
	alignas(Thing) unsigned char storage[sizeof(Thing)];
	Thing * const first = new (storage) Thing;
	first->UniqueID = 0x1234;
	first->AbstractFlags = 5;
	first->RefCount = 3;
	first->Dirty = true;
	Thing * const again = new (storage) Thing(AbstractClass::NoInit{});
	Check("no-init: the fields keep their memory", again->UniqueID == 0x1234 && again->AbstractFlags == 5 && again->RefCount == 3
		&& again->Dirty);
	Check("no-init: a working object", again->WhatAmI() == AbstractType::Abstract);
	again->~Thing();

	// Slot 8 through the base: the object's own destructor runs and the
	// memory goes.
	Thing::Destroyed = 0;
	AbstractClass * const base = new Thing;
	delete base;
	Check("deleting destructor through the base", Thing::Destroyed == 1);
}

} // namespace

int main()
{
	TestContainers();
	TestObject();
	TestPersistence();
	TestAbstract();

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
