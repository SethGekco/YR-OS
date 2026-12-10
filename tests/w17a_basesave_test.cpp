// The AI base plan's and the counters' save, load, loading constructor
// and INI reader (wave 17a, foundation pass): BaseClass (base/baseclass.h)
// and CounterClass (runtime/vectorclass.h). The streams are the test's
// own: one that keeps what is written and fails write number N and every
// one after, one that answers S_FALSE to every write, one that reads from
// bytes and fails read number N and every one after. Expected values by
// hand from the disassembly.
//
// VERIFIES 0x42F070
// VERIFIES 0x42EE30
// VERIFIES 0x42F1E0
// VERIFIES 0x42EBE0
// VERIFIES 0x49FB70
// VERIFIES 0x49FBE0
// VERIFIES 0x49F9B0
#include "base/baseclass.h"
#include "ini/cciniclass.h"
#include "platform/com.h"
#include "runtime/fixes.h"
#include "runtime/vectorclass.h"
#include "swizzle/swizzlemanagerclass.h"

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

unsigned Word(std::vector<unsigned char> const & bytes, std::size_t offset)
{
	return static_cast<unsigned>(bytes[offset]) | static_cast<unsigned>(bytes[offset + 1]) << 8
		| static_cast<unsigned>(bytes[offset + 2]) << 16 | static_cast<unsigned>(bytes[offset + 3]) << 24;
}

unsigned Half(std::vector<unsigned char> const & bytes, std::size_t offset)
{
	return static_cast<unsigned>(bytes[offset]) | static_cast<unsigned>(bytes[offset + 1]) << 8;
}

void PutWord(std::vector<unsigned char> & bytes, unsigned value)
{
	for (int i = 0; i < 4; ++i) {
		bytes.push_back(static_cast<unsigned char>(value >> (8 * i)));
	}
}

constexpr long MediumFull = static_cast<long>(0x80030070u); // STG_E_MEDIUMFULL
constexpr long ReadFault = static_cast<long>(0x8003001Eu);  // STG_E_READFAULT

// Keeps what is written; write number `FailAt` (from 1) and every one
// after it fail. `Answer` is what a write that works answers.
struct WriteStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override { return 0; }
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long *) override
	{
		++Writes;
		if (Writes >= FailAt) {
			return MediumFull;
		}
		auto const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		return Answer;
	}
	int FailAt = 1 << 30;
	int Writes = 0;
	long Answer = 0;
	std::vector<unsigned char> Bytes;
};

// Reads `Bytes` in order; read number `FailAt` (from 1) and every one
// after it fail.
struct ReadStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		++Reads;
		if (Reads >= FailAt) {
			return ReadFault;
		}
		unsigned long const left = static_cast<unsigned long>(Bytes.size()) - Position;
		unsigned long const moved = count < left ? count : left;
		std::memcpy(buffer, Bytes.data() + Position, moved);
		Position += moved;
		if (read != nullptr) {
			*read = moved;
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const *, unsigned long, unsigned long *) override { return 0; }
	std::vector<unsigned char> Bytes;
	unsigned long Position = 0;
	int FailAt = 1 << 30;
	int Reads = 0;
};

void Clear_Swizzles()
{
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
}

template<class T>
bool Fresh(DynamicVectorClass<T> const & list)
{
	return list.Items == nullptr && list.Capacity == 0 && list.IsInitialized && !list.IsAllocated
		&& list.CapacityIncrement == 10 && list.Count == 0;
}

// Frees what a list held before a loading constructor forgot it.
template<class T>
void Free(T * items)
{
	::operator delete(items);
}

HouseClass * const FakeOwner = reinterpret_cast<HouseClass *>(std::uintptr_t{0x1234});

// Two nodes, one cell on the rim, two in the second list.
void Fill(BaseClass & base)
{
	BaseNodeClass first;
	first.BuildingTypeIndex = 5;
	first.MapCoords = CellStruct{7, -8};
	first.Placed = true;
	first.Attempts = 3;
	BaseNodeClass second;
	second.BuildingTypeIndex = -1;
	second.MapCoords = CellStruct{300, 2};
	base.BaseNodes.AddItem(first);
	base.BaseNodes.AddItem(second);
	base.Cells_24.AddItem(CellStruct{1, 2});
	base.Cells_38.AddItem(CellStruct{-3, 4});
	base.Cells_38.AddItem(CellStruct{5, 6});
	base.PercentBuilt = 40;
	base.Center = CellStruct{9, -10};
	base.BaseAreaX = 11;
	base.BaseAreaY = 12;
	base.BaseAreaWidth = 13;
	base.BaseAreaHeight = 14;
	base.WallAreaX = 15;
	base.WallAreaY = 16;
	base.WallAreaWidth = 17;
	base.WallAreaHeight = 18;
	base.Owner = FakeOwner;
}

// The image (0x78), the node count and 2 * 16, the rim's count and one
// cell, the second list's count and two cells.
constexpr std::size_t SavedSize = 0x78 + 4 + 32 + 4 + 4 + 4 + 8;

void TestBaseSave()
{
	BaseClass base;
	Fill(base);
	WriteStream stream;
	Check("base save: 0", base.Save(&stream) == 0);
	std::vector<unsigned char> const & bytes = stream.Bytes;
	Check("base save: the size", bytes.size() == SavedSize && stream.Writes == 1 + 1 + 2 + 1 + 1 + 1 + 2);
	// The lists' headers (vtable words zero; Items is an id, not checked).
	Check("base save: the image's headers", Word(bytes, 0x00) == 0 && Word(bytes, 0x04) == 0 && Word(bytes, 0x0C) == 10
		&& bytes[0x10] == 1 && bytes[0x11] == 1 && Word(bytes, 0x14) == 2 && Word(bytes, 0x18) == 10
		&& Word(bytes, 0x30) == 1 && Word(bytes, 0x48) == 2 && Word(bytes, 0x4C) == 10);
	Check("base save: the image's fields", Word(bytes, 0x1C) == 40 && Half(bytes, 0x50) == 9 && Half(bytes, 0x52) == 0xFFF6
		&& Word(bytes, 0x54) == 11 && Word(bytes, 0x58) == 12 && Word(bytes, 0x5C) == 13 && Word(bytes, 0x60) == 14
		&& Word(bytes, 0x64) == 15 && Word(bytes, 0x68) == 16 && Word(bytes, 0x6C) == 17 && Word(bytes, 0x70) == 18
		&& Word(bytes, 0x74) == 0x1234);
	std::size_t at = 0x78;
	Check("base save: the nodes", Word(bytes, at) == 2 && Word(bytes, at + 4) == 5 && Half(bytes, at + 8) == 7
		&& Half(bytes, at + 10) == 0xFFF8 && bytes[at + 12] == 1 && Word(bytes, at + 16) == 3
		&& Word(bytes, at + 20) == 0xFFFFFFFFu && Half(bytes, at + 24) == 300 && Half(bytes, at + 26) == 2
		&& bytes[at + 28] == 0 && Word(bytes, at + 32) == 0);
	at += 36;
	Check("base save: the cells", Word(bytes, at) == 1 && Half(bytes, at + 4) == 1 && Half(bytes, at + 6) == 2
		&& Word(bytes, at + 8) == 2 && Half(bytes, at + 12) == 0xFFFD && Half(bytes, at + 14) == 4
		&& Half(bytes, at + 16) == 5 && Half(bytes, at + 18) == 6);

	// Quirk: a failed write answers 0 and stops the writing.
	{
		WriteStream failing;
		failing.FailAt = 1;
		Check("base save: a failed image answers 0", base.Save(&failing) == 0 && failing.Writes == 1);
		failing.FailAt = 4;
		failing.Writes = 0;
		Check("base save: a failed node answers 0", base.Save(&failing) == 0 && failing.Writes == 4);
		failing.FailAt = 9;
		failing.Writes = 0;
		Check("base save: the last cell failed answers 0", base.Save(&failing) == 0 && failing.Writes == 9);
	}
	// Success answers the last write's HRESULT (S_FALSE here).
	{
		WriteStream answering;
		answering.Answer = 1;
		Check("base save: the last write's answer", base.Save(&answering) == 1 && answering.Writes == 9);
	}
	// Empty lists: the image and three zero counts.
	{
		BaseClass empty;
		WriteStream stream2;
		Check("base save: empty", empty.Save(&stream2) == 0 && stream2.Bytes.size() == 0x78 + 12
			&& Word(stream2.Bytes, 0x78) == 0 && Word(stream2.Bytes, 0x7C) == 0 && Word(stream2.Bytes, 0x80) == 0
			&& Word(stream2.Bytes, 0x74) == 0);
	}
}

void TestBaseLoad()
{
	BaseClass base;
	Fill(base);
	WriteStream saved;
	base.Save(&saved);

	// A loaded plan over one that held a node: the lists are made anew
	// (the old storage forgotten), the image's fields come back, the
	// owner goes to the swizzle manager.
	BaseClass loaded;
	loaded.BaseNodes.AddItem(BaseNodeClass{});
	BaseNodeClass * const old = loaded.BaseNodes.Items;
	Clear_Swizzles();
	ReadStream stream;
	stream.Bytes = saved.Bytes;
	Check("base load: 0", loaded.Load(&stream) == 0 && stream.Reads == 1 + 1 + 2 + 1 + 1 + 1 + 2
		&& stream.Position == SavedSize);
	Free(old);
	Check("base load: the fields", loaded.PercentBuilt == 40 && loaded.Center.X == 9 && loaded.Center.Y == -10
		&& loaded.BaseAreaX == 11 && loaded.BaseAreaY == 12 && loaded.BaseAreaWidth == 13 && loaded.BaseAreaHeight == 14
		&& loaded.WallAreaX == 15 && loaded.WallAreaY == 16 && loaded.WallAreaWidth == 17 && loaded.WallAreaHeight == 18);
	Check("base load: the nodes", loaded.BaseNodes.Count == 2 && loaded.BaseNodes.Items[0].BuildingTypeIndex == 5
		&& loaded.BaseNodes.Items[0].MapCoords.X == 7 && loaded.BaseNodes.Items[0].MapCoords.Y == -8
		&& loaded.BaseNodes.Items[0].Placed && loaded.BaseNodes.Items[0].Attempts == 3
		&& loaded.BaseNodes.Items[1].BuildingTypeIndex == -1 && loaded.BaseNodes.Items[1].MapCoords.X == 300
		&& !loaded.BaseNodes.Items[1].Placed && loaded.BaseNodes.Items[1].Attempts == 0
		&& loaded.BaseNodes.Capacity == 10 && loaded.BaseNodes.IsAllocated);
	Check("base load: the cells", loaded.Cells_24.Count == 1 && loaded.Cells_24.Items[0].X == 1
		&& loaded.Cells_24.Items[0].Y == 2 && loaded.Cells_38.Count == 2 && loaded.Cells_38.Items[0].X == -3
		&& loaded.Cells_38.Items[1].Y == 6);
	DynamicVectorClass<SwizzlePointerClass> const & requests = SwizzleManagerClass::Instance.Swizzles_Old;
	Check("base load: the owner's swizzle", requests.Count == 1 && requests.Items[0].ID == 0x1234
		&& requests.Items[0].Pointer == &loaded.Owner && loaded.Owner == nullptr);

	// Quirk: a failed read answers 0 and stops the reading. The image read
	// fails: nothing changes. A node read fails: the nodes before it stay,
	// the owner is not handed over.
	{
		Clear_Swizzles();
		BaseClass other;
		other.PercentBuilt = 7;
		ReadStream failing;
		failing.Bytes = saved.Bytes;
		failing.FailAt = 1;
		Check("base load: a failed image read answers 0", other.Load(&failing) == 0 && other.PercentBuilt == 7
			&& Fresh(other.BaseNodes) && failing.Reads == 1);
		failing.FailAt = 4;
		failing.Reads = 0;
		failing.Position = 0;
		Check("base load: a failed node read answers 0", other.Load(&failing) == 0 && other.PercentBuilt == 40
			&& other.BaseNodes.Count == 1 && other.Cells_24.Count == 0 && failing.Reads == 4
			&& SwizzleManagerClass::Instance.Swizzles_Old.Count == 0 && other.Owner == FakeOwner);
		other.Owner = nullptr;
	}
	Clear_Swizzles();
}

void TestBaseNoInit()
{
	BaseClass base;
	Fill(base);
	BaseNodeClass * const nodes = base.BaseNodes.Items;
	CellStruct * const rim = base.Cells_24.Items;
	CellStruct * const cells = base.Cells_38.Items;
	base.ConstructNoInit();
	Check("base noinit: the lists anew", Fresh(base.BaseNodes) && Fresh(base.Cells_24) && Fresh(base.Cells_38));
	Check("base noinit: the rest kept", base.PercentBuilt == 40 && base.Center.X == 9 && base.BaseAreaHeight == 14
		&& base.Owner == FakeOwner);
	Free(nodes);
	Free(rim);
	Free(cells);
}

void TestBaseReadINI()
{
	// A line without its cell (and a missing key: an empty line) hands
	// atoi the null of a missing token in the executable, a fault; those
	// two run only with FIX BaseINIMissingToken, which reads 0.
	CCINIClass ini;
	if constexpr (Fixes::Enabled) {
		ini.WriteString("Plan", "NodeCount", "4");
		ini.WriteString("Plan", "000", "-3,7,8");
		ini.WriteString("Plan", "001", "-12");          // no cell: 0, 0
		ini.WriteString("Plan", "002", "NOSUCHTYPE,1,70000"); // no building types: -1; 70000 as a short
		// "003" is missing: an empty string, type -1 (FindIndex of none), cell 0, 0.
	} else {
		ini.WriteString("Plan", "NodeCount", "2");
		ini.WriteString("Plan", "000", "-3,7,8");
		ini.WriteString("Plan", "001", "NOSUCHTYPE,1,70000"); // no building types: -1; 70000 as a short
	}
	BaseClass base;
	base.PercentBuilt = 33;
	base.BaseNodes.AddItem(BaseNodeClass{9, CellStruct{1, 1}, true, 4});
	base.Read_INI(ini, "Plan");
	int const made = Fixes::Enabled ? 4 : 2;
	Check("base ini: PercentBuilt's default is the old value", base.PercentBuilt == 33);
	Check("base ini: appended", base.BaseNodes.Count == 1 + made && base.BaseNodes.Items[0].BuildingTypeIndex == 9
		&& base.BaseNodes.Items[0].Placed);
	BaseNodeClass const * const nodes = base.BaseNodes.Items;
	Check("base ini: a number", nodes[1].BuildingTypeIndex == -3 && nodes[1].MapCoords.X == 7 && nodes[1].MapCoords.Y == 8
		&& !nodes[1].Placed && nodes[1].Attempts == 0);
	BaseNodeClass const & unknown = nodes[Fixes::Enabled ? 3 : 2];
	Check("base ini: no such type", unknown.BuildingTypeIndex == -1 && unknown.MapCoords.X == 1
		&& unknown.MapCoords.Y == static_cast<short>(70000));
	if constexpr (Fixes::Enabled) {
		Check("base ini: no cell (fixed)", nodes[2].BuildingTypeIndex == -12 && nodes[2].MapCoords.X == 0
			&& nodes[2].MapCoords.Y == 0);
		Check("base ini: a missing key (fixed)", nodes[4].BuildingTypeIndex == -1 && nodes[4].MapCoords.X == 0
			&& nodes[4].MapCoords.Y == 0);
	}

	CCINIClass second;
	second.WriteString("Plan", "PercentBuilt", "75");
	base.Read_INI(second, "Plan");
	Check("base ini: PercentBuilt, no nodes", base.PercentBuilt == 75 && base.BaseNodes.Count == 1 + made);
}

void TestCounterNoInit()
{
	CounterClass counter;
	counter.Increment(3);
	int * const items = counter.Items;
	Check("counter noinit: before", counter.Total == 1 && counter.Capacity == 13 && counter.IsAllocated);
	counter.ConstructNoInit();
	Check("counter noinit: anew", counter.Items == nullptr && counter.Capacity == 0 && counter.IsInitialized
		&& !counter.IsAllocated && counter.Total == 0);
	Free(items);
}

void TestCounterSave()
{
	CounterClass counter;
	counter.Increment(1);
	counter.Increment(1);
	counter.Increment(4);
	WriteStream stream;
	Check("counter save: 0", counter.Save(&stream) == 0 && stream.Writes == 2 + 11);
	std::vector<unsigned char> const & bytes = stream.Bytes;
	bool counts = bytes.size() == 4 * 13 && Word(bytes, 0) == 3 && Word(bytes, 4) == 11;
	for (int i = 0; i < 11 && counts; ++i) {
		counts = Word(bytes, 8 + 4 * i) == (i == 1 ? 2u : i == 4 ? 1u : 0u);
	}
	Check("counter save: Total, Capacity, the counts", counts);
	// The first failed write's answer; S_FALSE from every write still 0.
	{
		WriteStream failing;
		failing.FailAt = 2;
		Check("counter save: a failed capacity", counter.Save(&failing) == MediumFull && failing.Writes == 2);
		failing.FailAt = 5;
		failing.Writes = 0;
		Check("counter save: a failed count", counter.Save(&failing) == MediumFull && failing.Writes == 5);
		WriteStream answering;
		answering.Answer = 1;
		Check("counter save: S_FALSE is 0", counter.Save(&answering) == 0 && answering.Writes == 13);
	}
	// No storage: Total and a capacity of 0.
	{
		CounterClass empty;
		empty.Total = 9;
		WriteStream stream2;
		Check("counter save: no storage", empty.Save(&stream2) == 0 && stream2.Bytes.size() == 8
			&& Word(stream2.Bytes, 0) == 9 && Word(stream2.Bytes, 4) == 0);
	}
}

void TestCounterLoad()
{
	CounterClass counter;
	counter.Increment(1);
	counter.Increment(1);
	counter.Increment(4);
	WriteStream saved;
	counter.Save(&saved);

	CounterClass loaded;
	loaded.Increment(30);
	int * const old = loaded.Items;
	ReadStream stream;
	stream.Bytes = saved.Bytes;
	Check("counter load: 0", loaded.Load(&stream) == 0 && stream.Reads == 13);
	Free(old);
	Check("counter load: the counts", loaded.Total == 3 && loaded.Capacity == 11 && loaded.IsAllocated
		&& loaded.Items[1] == 2 && loaded.Items[4] == 1 && loaded.Items[0] == 0 && loaded.Items[10] == 0);

	// Quirk: a capacity of 0 clears the Total just read (SetCapacity calls
	// CounterClass::Clear through the vtable).
	{
		std::vector<unsigned char> bytes;
		PutWord(bytes, 5);
		PutWord(bytes, 0);
		CounterClass zero;
		ReadStream reading;
		reading.Bytes = bytes;
		Check("counter load: capacity 0 clears the total", zero.Load(&reading) == 0 && zero.Total == 0
			&& zero.Items == nullptr && zero.Capacity == 0);
	}
	// Quirk: a capacity that cannot be allocated answers 8, the Total kept.
	{
		std::vector<unsigned char> bytes;
		PutWord(bytes, 5);
		PutWord(bytes, 0xFFFFFFFFu);
		CounterClass huge;
		ReadStream reading;
		reading.Bytes = bytes;
		Check("counter load: no storage answers 8", huge.Load(&reading) == 8 && huge.Total == 5
			&& huge.Items == nullptr && reading.Reads == 2);
	}
	// A failed read answers its HRESULT; what was read stays.
	{
		CounterClass failed;
		ReadStream reading;
		reading.Bytes = saved.Bytes;
		reading.FailAt = 1;
		Check("counter load: a failed total", failed.Load(&reading) == ReadFault && failed.Total == 0);
		reading.FailAt = 5;
		reading.Reads = 0;
		reading.Position = 0;
		Check("counter load: a failed count", failed.Load(&reading) == ReadFault && failed.Total == 3
			&& failed.Capacity == 11 && failed.Items[1] == 2 && reading.Reads == 5);
	}
}

} // namespace

int main()
{
	TestBaseSave();
	TestBaseLoad();
	TestBaseNoInit();
	TestBaseReadINI();
	TestCounterNoInit();
	TestCounterSave();
	TestCounterLoad();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w17a_basesave: all passed\n");
	return 0;
}
