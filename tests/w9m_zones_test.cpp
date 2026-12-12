// The map's path-finding zones and subzones (src/map/mapzones.cpp) and the
// vector members the executable has for their element types. The expected
// zone numbers, pairs and neighbour lists were worked out by hand from the
// disassembly, on the small map drawn below.
#include "alpha2_rail.h"
#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "runtime/fixes.h"
#include "tube/tubeclass.h"

#include <cstdint>
#include <cstdio>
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

using Pair = HashObject<unsigned, unsigned>;
using SubPair = HashObject<unsigned, SubzoneConnectionStruct>;

template<class V>
HashTable<unsigned, V> * MakeTable()
{
	HashTable<unsigned, V> * const table = new HashTable<unsigned, V>;
	table->Buckets = new DynamicVectorClass<HashObject<unsigned, V>>[256];
	table->BucketCount = 256;
	return table;
}

// The entry of a table with this key: its bucket is the one the key's two
// halves name. Null when it is not there; `count` receives how many
// entries the whole table holds.
template<class V>
HashObject<unsigned, V> const * Find(HashTable<unsigned, V> const * table, unsigned key)
{
	DynamicVectorClass<HashObject<unsigned, V>> const & bucket =
		table->Buckets[MapClass::ZoneConnectionBucket(key >> 16, key & 0xFFFF)];
	for (int i = 0; i < bucket.Count; ++i) {
		if (bucket.Items[i].Key == key) {
			return &bucket.Items[i];
		}
	}
	return nullptr;
}

template<class V>
int Total(HashTable<unsigned, V> const * table)
{
	int total = 0;
	for (int i = 0; i < table->BucketCount; ++i) {
		total += table->Buckets[i].Count;
	}
	return total;
}

bool List(SubzoneTrackingStruct const & subzone, std::vector<unsigned> const & numbers, std::vector<int> const & flags)
{
	if (subzone.SubzoneConnections.Count != static_cast<int>(numbers.size())) {
		return false;
	}
	for (std::size_t i = 0; i < numbers.size(); ++i) {
		SubzoneConnectionStruct const & link = subzone.SubzoneConnections.Items[i];
		if (link.unknown_dword_0 != numbers[i] || link.unknown_byte_4 != flags[i]) {
			return false;
		}
	}
	return true;
}

// The map of the zone tests, 8 entries a row (MapRect.Width 4, Height 3),
// 6 rows; the digit is the PassabilityType (7 OutsideMap, 0 Passable,
// 4 Water, 6 Impassable), every level 0:
//
//        x  0 1 2 3 4 5 6 7
//   y 0     7 7 7 7 7 7 7 7
//     1     7 0 0 4 0 0 0 7
//     2     7 0 0 4 0 6 0 7
//     3     7 0 0 4 0 0 0 7
//     4     7 4 4 4 0 0 0 7
//     5     7 7 7 7 7 7 7 7
char const Kinds[6][9] = {"77777777", "70040007", "70040607", "70040007", "74440007", "77777777"};

struct Land
{
	Land() : Cells(0x40000, nullptr), Storage(16)
	{
		MapClass & map = MapClass::Instance;
		map.Cells.Items = Cells.data();
		map.Cells.Capacity = static_cast<int>(Cells.size());
		map.MapRect = RectangleStruct{0, 0, 4, 3};
		// Every cell with x + y above 0 is within the usable area.
		map.VisibleRect = RectangleStruct{-10, -2, 20, 20};
		for (int y = 0; y < 6; ++y) {
			for (int x = 0; x < 8; ++x) {
				Entries[y * 8 + x].CellPassability = static_cast<char>(Kinds[y][x] - '0');
				Entries[y * 8 + x].CellLevel = 0;
				Entries[y * 8 + x].ZoneArrayIndex = 0;
				Sub[y * 8 + x] = LevelAndPassabilityStruct2{};
			}
		}
		map.LevelAndPassability = Entries;
		map.ValidMapCellCount = 48;
		map.LevelAndPassabilityStruct2pointer_70 = Sub;
		map.unknown_pointer_14 = MakeTable<unsigned>();
		for (int level = 0; level < 3; ++level) {
			map.unknown_80[level] = MakeTable<SubzoneConnectionStruct>();
			map.SubzoneTracking[level].Clear();
		}
		for (unsigned short *& zones : map.MovementZones) {
			zones = nullptr;
		}
		map.ZoneConnections.Clear();
		map.unknown_74 = map.unknown_78 = map.unknown_7C = 0;
	}
	~Land()
	{
		MapClass & map = MapClass::Instance;
		map.Cells.Items = nullptr;
		map.Cells.Capacity = 0;
		map.LevelAndPassability = nullptr;
		map.ValidMapCellCount = 0;
		map.LevelAndPassabilityStruct2pointer_70 = nullptr;
		map.ZoneConnections.Clear();
		for (int level = 0; level < 3; ++level) {
			map.SubzoneTracking[level].Clear();
		}
	}
	CellClass & Put(short x, short y)
	{
		CellClass & cell = Storage[static_cast<std::size_t>(Used++)];
		cell.MapCoords = CellStruct{x, y};
		Cells[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
		return cell;
	}
	CellLevelPassabilityStruct & At(int x, int y) { return Entries[y * 8 + x]; }
	LevelAndPassabilityStruct2 & SubAt(int x, int y) { return Sub[y * 8 + x]; }
	bool Zones(int y, char const * row)
	{
		for (int x = 0; x < 8; ++x) {
			if (At(x, y).ZoneArrayIndex != row[x] - '0') {
				return false;
			}
		}
		return true;
	}
	bool Numbers(int level, int y, std::vector<int> const & row)
	{
		for (int x = 0; x < 8; ++x) {
			if (SubAt(x, y).word_0[level] != row[static_cast<std::size_t>(x)]) {
				return false;
			}
		}
		return true;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
	CellLevelPassabilityStruct Entries[48];
	LevelAndPassabilityStruct2 Sub[48];
};

bool Groups(MovementZone mover, std::vector<unsigned> const & expected)
{
	unsigned short const * const table = MapClass::Instance.MovementZones[static_cast<int>(mover)];
	if (table == nullptr) {
		return false;
	}
	for (std::size_t i = 0; i < expected.size(); ++i) {
		if (table[i] != expected[i]) {
			return false;
		}
	}
	return true;
}

void ZoneConnectionVectors()
{
	// VERIFIES 0x589680
	ZoneConnectionClass fresh;
	Check("a new zone connection: cells 0,0, no flag, -1 in the last word", fresh.FromMapCoords.X == 0
		&& fresh.FromMapCoords.Y == 0 && fresh.ToMapCoords.X == 0 && fresh.ToMapCoords.Y == 0 && !fresh.unknown_bool_08
		&& reinterpret_cast<std::intptr_t>(fresh.Cell) == -1);
	CellClass * const marker = reinterpret_cast<CellClass *>(static_cast<std::intptr_t>(0x40));
	ZoneConnectionClass const link{CellStruct{1, 2}, CellStruct{3, 4}, true, marker};
	{
		VectorClass<ZoneConnectionClass> plain;
		// VERIFIES 0x589370
		Check("connections: room for two, each built", plain.SetCapacity(2, nullptr) && plain.Capacity == 2 && plain.IsAllocated
			&& reinterpret_cast<std::intptr_t>(plain.Items[1].Cell) == -1 && plain.Items[1].ToMapCoords.X == 0
			&& !plain.Items[1].unknown_bool_08);
		plain.Items[0] = link;
		Check("connections: grown, the item kept, the new ones built", plain.SetCapacity(4, nullptr)
			&& plain.Items[0].FromMapCoords.Y == 2 && plain.Items[0].ToMapCoords.X == 3 && plain.Items[0].unknown_bool_08
			&& plain.Items[0].Cell == marker && reinterpret_cast<std::intptr_t>(plain.Items[3].Cell) == -1);
		// VERIFIES 0x588D30
		ZoneConnectionClass const got = plain.GetItem(0);
		Check("connections: GetItem copies all four fields", got.FromMapCoords.X == 1 && got.ToMapCoords.Y == 4
			&& got.unknown_bool_08 && got.Cell == marker);
		// VERIFIES 0x5894D0
		ZoneConnectionClass probe{CellStruct{1, 2}, CellStruct{3, 4}, false, nullptr};
		Check("connections: found by the two cells alone", plain.FindItemIndex(probe) == 0);
		probe.ToMapCoords.Y = 5;
		Check("connections: another cell is not found", plain.FindItemIndex(probe) == -1);
		// VERIFIES 0x589300
		VectorClass<ZoneConnectionClass> twin;
		twin.SetCapacity(4, nullptr);
		twin.Items[0] = ZoneConnectionClass{CellStruct{1, 2}, CellStruct{3, 4}, false, nullptr};
		Check("connections: vectors with the same cells are equal", plain == twin);
		twin.Items[2].FromMapCoords.X = 9;
		Check("connections: a different cell makes them unequal", !(plain == twin));
		ZoneConnectionClass lent[2];
		lent[1].Cell = nullptr;
		Check("connections: a caller's buffer is built over", plain.SetCapacity(2, lent) && plain.Items == lent
			&& reinterpret_cast<std::intptr_t>(lent[1].Cell) == -1 && lent[0].Cell == marker);
	}
	{
		DynamicVectorClass<ZoneConnectionClass> list;
		// VERIFIES 0x589550
		Check("connection list: grows by its step, the rest built", list.AddItem(link) && list.Count == 1 && list.Capacity == 10
			&& list.Items[0].Cell == marker && reinterpret_cast<std::intptr_t>(list.Items[9].Cell) == -1);
		list.Count = 7;
		Check("connection list: shrunk, the count cut", list.SetCapacity(3, nullptr) && list.Count == 3
			&& list.Items[0].ToMapCoords.Y == 4);
		// VERIFIES 0x5896A0
		ZoneConnectionClass probe{CellStruct{1, 2}, CellStruct{3, 4}, false, nullptr};
		Check("connection list: found among the counted ones", list.FindItemIndex(probe) == 0);
		list.Count = 0;
		Check("connection list: not beyond the count", list.FindItemIndex(probe) == -1);
	}
}

void ConnectionVectors()
{
	// VERIFIES 0x58AC70
	{
		VectorClass<SubzoneConnectionStruct> made(3);
		bool zero = made.Items != nullptr && made.IsAllocated && made.Capacity == 3 && made.IsInitialized;
		for (int i = 0; zero && i < 3; ++i) {
			zero = made.Items[i].unknown_dword_0 == 0 && made.Items[i].unknown_byte_4 == 0;
		}
		Check("a new block of connections is built as zeroes", zero);
		SubzoneConnectionStruct buffer[2];
		buffer[0].unknown_dword_0 = 9;
		buffer[1].unknown_byte_4 = 5;
		VectorClass<SubzoneConnectionStruct> lent(2, buffer);
		Check("a caller's buffer is built over and not owned", lent.Items == buffer && !lent.IsAllocated
			&& buffer[0].unknown_dword_0 == 0 && buffer[1].unknown_byte_4 == 0);
		VectorClass<SubzoneConnectionStruct> none(0);
		Check("no capacity: no storage", none.Items == nullptr && !none.IsAllocated && none.Capacity == 0);
	}
	// VERIFIES 0x58AD10
	{
		VectorClass<SubzoneConnectionStruct> source(2);
		source.Items[0].unknown_dword_0 = 7;
		source.Items[1].unknown_byte_4 = 1;
		VectorClass<SubzoneConnectionStruct> target(5);
		target = source;
		Check("assignment: the other's capacity in storage of its own", target.Capacity == 2 && target.IsAllocated
			&& target.Items != source.Items && target.Items[0].unknown_dword_0 == 7 && target.Items[1].unknown_byte_4 == 1);
		SubzoneConnectionStruct * const before = target.Items;
		target = *&target;
		Check("self-assignment changes nothing", target.Items == before && target.Capacity == 2);
		VectorClass<SubzoneConnectionStruct> empty;
		target = empty;
		Check("from an empty vector: no storage", target.Items == nullptr && target.Capacity == 0 && !target.IsAllocated);
	}
	// VERIFIES 0x589100
	{
		alignas(DynamicVectorClass<SubzoneConnectionStruct>) unsigned char raw[sizeof(DynamicVectorClass<SubzoneConnectionStruct>)];
		for (unsigned char & byte : raw) {
			byte = 0xCC;
		}
		DynamicVectorClass<SubzoneConnectionStruct> * const made = reinterpret_cast<DynamicVectorClass<SubzoneConnectionStruct> *>(raw);
		SubzoneTrackingStruct::ConstructConnections(made, 0, nullptr);
		Check("a new list: empty, a step of 10", made->Items == nullptr && made->Capacity == 0 && made->IsInitialized
			&& !made->IsAllocated && made->Count == 0 && made->CapacityIncrement == 10);
		made->~DynamicVectorClass<SubzoneConnectionStruct>();
		SubzoneTrackingStruct::ConstructConnections(made, 3, nullptr);
		Check("with a capacity: a block of zeroes, no items yet", made->Items != nullptr && made->Capacity == 3
			&& made->IsAllocated && made->Count == 0 && made->Items[2].unknown_dword_0 == 0 && made->Items[2].unknown_byte_4 == 0);
		made->~DynamicVectorClass<SubzoneConnectionStruct>();
		SubzoneConnectionStruct buffer[2];
		buffer[1].unknown_dword_0 = 8;
		SubzoneTrackingStruct::ConstructConnections(made, 2, buffer);
		Check("with a buffer: the caller's, built over", made->Items == buffer && !made->IsAllocated && made->Capacity == 2
			&& buffer[1].unknown_dword_0 == 0);
		made->~DynamicVectorClass<SubzoneConnectionStruct>();
	}
	// VERIFIES 0x589190
	{
		DynamicVectorClass<SubzoneConnectionStruct> list;
		Check("room for four", list.SetCapacity(4, nullptr) && list.Capacity == 4 && list.IsAllocated
			&& list.Items[3].unknown_dword_0 == 0 && list.Items[3].unknown_byte_4 == 0);
		list.Items[0].unknown_dword_0 = 11;
		list.Items[1].unknown_dword_0 = 12;
		list.Count = 2;
		Check("grown: the old items kept, the new ones zero", list.SetCapacity(6, nullptr) && list.Capacity == 6
			&& list.Items[0].unknown_dword_0 == 11 && list.Items[1].unknown_dword_0 == 12 && list.Items[5].unknown_dword_0 == 0
			&& list.Count == 2);
		Check("shrunk: the count is cut", list.SetCapacity(1, nullptr) && list.Count == 1 && list.Items[0].unknown_dword_0 == 11);
		SubzoneConnectionStruct buffer[3];
		buffer[2].unknown_dword_0 = 99;
		Check("a caller's buffer is built over and takes the items", list.SetCapacity(3, buffer) && list.Items == buffer
			&& !list.IsAllocated && buffer[0].unknown_dword_0 == 11 && buffer[2].unknown_dword_0 == 0);
		Check("zero clears", list.SetCapacity(0, nullptr) && list.Capacity == 0 && list.Count == 0);
	}
	// VERIFIES 0x58ABD0
	{
		DynamicVectorClass<SubzoneConnectionStruct> source;
		SubzoneConnectionStruct link;
		link.unknown_dword_0 = 3;
		link.unknown_byte_4 = 1;
		source.AddItem(link);
		source.CapacityIncrement = 0x10;
		DynamicVectorClass<SubzoneConnectionStruct> target;
		SubzoneTrackingStruct::AssignConnections(target, source);
		Check("a list is assigned with its count and step", target.Count == 1 && target.CapacityIncrement == 0x10
			&& target.Capacity == source.Capacity && target.Items != source.Items && target.Items[0].unknown_dword_0 == 3
			&& target.Items[0].unknown_byte_4 == 1);
		// VERIFIES 0x5892D0
		SubzoneConnectionStruct probe;
		probe.unknown_dword_0 = 3;
		probe.unknown_byte_4 = 0;
		Check("found by the number alone", target.FindItemIndex(probe) == 0);
		probe.unknown_dword_0 = 4;
		Check("another number is not found", target.FindItemIndex(probe) == -1);
		// VERIFIES 0x588C90
		target.DynamicVectorClass<SubzoneConnectionStruct>::Clear();
		Check("cleared", target.Count == 0 && target.Items == nullptr && target.Capacity == 0 && !target.IsAllocated);
	}
}

void TrackingVectors()
{
	// VERIFIES 0x589BD0
	SubzoneTrackingStruct fresh;
	Check("a new subzone: no neighbours, zeroes", fresh.SubzoneConnections.Count == 0 && fresh.SubzoneConnections.Items == nullptr
		&& fresh.SubzoneConnections.CapacityIncrement == 10 && fresh.unknown_word_18 == 0 && fresh.unknown_dword_1C == 0
		&& fresh.unknown_dword_20 == 0);

	SubzoneTrackingStruct full;
	SubzoneConnectionStruct link;
	link.unknown_dword_0 = 21;
	full.SubzoneConnections.AddItem(link);
	full.unknown_word_18 = 4;
	full.unknown_dword_1C = 2;
	full.unknown_dword_20 = 300;
	// VERIFIES 0x58A500
	{
		SubzoneTrackingStruct copy;
		copy = full;
		Check("a subzone is assigned with a list of its own", copy.unknown_word_18 == 4 && copy.unknown_dword_1C == 2
			&& copy.unknown_dword_20 == 300 && copy.SubzoneConnections.Count == 1
			&& copy.SubzoneConnections.Items != full.SubzoneConnections.Items
			&& copy.SubzoneConnections.Items[0].unknown_dword_0 == 21);
	}
	// VERIFIES 0x589740
	{
		VectorClass<SubzoneTrackingStruct> plain;
		Check("room for two subzones, each built", plain.SetCapacity(2, nullptr) && plain.Capacity == 2 && plain.IsAllocated
			&& plain.Items[1].SubzoneConnections.CapacityIncrement == 10 && plain.Items[1].unknown_dword_1C == 0);
		plain.Items[0] = full;
		Check("grown: the subzone moves with its list", plain.SetCapacity(5, nullptr) && plain.Capacity == 5
			&& plain.Items[0].SubzoneConnections.Count == 1 && plain.Items[0].SubzoneConnections.Items[0].unknown_dword_0 == 21
			&& plain.Items[0].unknown_dword_20 == 300 && plain.Items[4].SubzoneConnections.Count == 0);
		// VERIFIES 0x588E10
		SubzoneTrackingStruct taken = plain.GetItem(0);
		taken.SubzoneConnections.Items[0].unknown_dword_0 = 77;
		Check("GetItem answers a copy with its own list", taken.unknown_word_18 == 4
			&& plain.Items[0].SubzoneConnections.Items[0].unknown_dword_0 == 21);
		// VERIFIES 0x5899E0
		SubzoneTrackingStruct probe;
		probe.unknown_word_18 = 4;
		probe.unknown_dword_1C = 2;
		Check("found by the word and the first dword", plain.FindItemIndex(probe) == 0);
		probe.unknown_dword_1C = 3;
		Check("another dword is not found", plain.FindItemIndex(probe) == -1);
		plain.IsInitialized = false;
		Check("an uninitialized vector answers 0", plain.FindItemIndex(probe) == 0);
		plain.IsInitialized = true;
		// VERIFIES 0x5896F0
		VectorClass<SubzoneTrackingStruct> other;
		other.SetCapacity(5, nullptr);
		other.Items[0].unknown_word_18 = 4;
		other.Items[0].unknown_dword_1C = 2;
		Check("equal: the lists and the last dword do not count", plain == other);
		other.Items[3].unknown_word_18 = 1;
		Check("unequal by a word", !(plain == other));
		// VERIFIES 0x589960
		plain.VectorClass<SubzoneTrackingStruct>::Clear();
		Check("cleared", plain.Items == nullptr && plain.Capacity == 0 && !plain.IsAllocated);
		Check("zero capacity clears too", other.SetCapacity(0, nullptr) && other.Items == nullptr);
	}
	// VERIFIES 0x589A60
	{
		DynamicVectorClass<SubzoneTrackingStruct> list;
		Check("a list of subzones grows through AddItem", list.AddItem(full) && list.Count == 1 && list.Capacity == 10
			&& list.Items[0].SubzoneConnections.Items[0].unknown_dword_0 == 21 && list.Items[9].unknown_dword_20 == 0);
		list.Count = 4;
		Check("shrunk: the count is cut", list.SetCapacity(2, nullptr) && list.Count == 2 && list.Capacity == 2
			&& list.Items[0].unknown_dword_20 == 300);
		// VERIFIES 0x589C10
		SubzoneTrackingStruct probe;
		probe.unknown_word_18 = 4;
		probe.unknown_dword_1C = 2;
		Check("found among the counted ones", list.FindItemIndex(probe) == 0);
		list.Count = 0;
		Check("not found beyond the count", list.FindItemIndex(probe) == -1);
		list.Count = 2;
		// VERIFIES 0x588D60
		list.Clear();
		Check("the list is cleared", list.Count == 0 && list.Items == nullptr && list.Capacity == 0 && !list.IsAllocated);
	}
	// The deleting destructors: the elements' lists go with the block.
	// VERIFIES 0x58A470
	{
		VectorClass<SubzoneTrackingStruct> * const plain = new VectorClass<SubzoneTrackingStruct>;
		plain->SetCapacity(3, nullptr);
		plain->Items[2] = full;
		delete plain;
	}
	// VERIFIES 0x58A5B0
	{
		DynamicVectorClass<SubzoneTrackingStruct> * const list = new DynamicVectorClass<SubzoneTrackingStruct>;
		list->AddItem(full);
		delete list;
	}
	Check("the vectors were destroyed", true);
}

void Buckets()
{
	SubPair entry;
	entry.Key = 0x10002;
	entry.Value.unknown_dword_0 = 0x10002;
	entry.Value.unknown_byte_4 = 1;
	// VERIFIES 0x58AF80
	DynamicVectorClass<SubPair> bucket;
	Check("a bucket takes an entry and grows by its step", bucket.AddItem(entry) && bucket.Count == 1 && bucket.Capacity == 10
		&& bucket.Items[0].Key == 0x10002 && bucket.Items[0].Value.unknown_byte_4 == 1);
	bucket.CapacityIncrement = 0;
	bucket.Count = 10;
	Check("a full bucket without a step refuses", !bucket.AddItem(entry) && bucket.Count == 10);
	bucket.Count = 1;
	// VERIFIES 0x589030
	SubPair const got = bucket.GetItem(0);
	Check("GetItem copies key, number and flag", got.Key == 0x10002 && got.Value.unknown_dword_0 == 0x10002
		&& got.Value.unknown_byte_4 == 1);
	// VERIFIES 0x58A3A0
	SubPair probe;
	probe.Key = 0x10002;
	Check("an entry is found by its key alone", bucket.FindItemIndex(probe) == 0);
	probe.Key = 0x10003;
	Check("another key is not found", bucket.FindItemIndex(probe) == -1);
	// VERIFIES 0x58AA20
	Check("the plain search runs over the capacity", bucket.VectorClass<SubPair>::FindItemIndex(probe) == -1);
	bucket.Items[7].Key = 0x10003;
	Check("and finds an entry beyond the count", bucket.VectorClass<SubPair>::FindItemIndex(probe) == 7);
	// VERIFIES 0x58A260
	DynamicVectorClass<SubPair> twin;
	twin.SetCapacity(10, nullptr);
	for (int i = 0; i < 10; ++i) {
		twin.Items[i].Key = bucket.Items[i].Key;
		twin.Items[i].Value.unknown_dword_0 = 5;
	}
	Check("vectors with the same keys are equal", bucket == twin);
	twin.Items[9].Key = bucket.Items[9].Key + 1;
	Check("a different key makes them unequal", !(bucket == twin));

	DynamicVectorClass<Pair> pairs;
	pairs.AddItem(Pair{0x20003, 0x20003});
	// VERIFIES 0x588FB0
	Pair const pair = pairs.GetItem(0);
	Check("GetItem copies key and value", pair.Key == 0x20003 && pair.Value == 0x20003);
	// VERIFIES 0x58A230
	Check("a pair is found by its key alone", pairs.FindItemIndex(Pair{0x20003, 0}) == 0
		&& pairs.FindItemIndex(Pair{0x20004, 0x20003}) == -1);
	// VERIFIES 0x58A7E0
	pairs.Items[4].Key = 0x20004;
	Check("the plain search of pairs runs over the capacity", pairs.VectorClass<Pair>::FindItemIndex(Pair{0x20004, 0}) == 4);
	// VERIFIES 0x58A110
	DynamicVectorClass<Pair> others;
	others.SetCapacity(10, nullptr);
	for (int i = 0; i < 10; ++i) {
		others.Items[i].Key = pairs.Items[i].Key;
		others.Items[i].Value = 1;
	}
	Check("pair vectors with the same keys are equal", pairs == others);
	others.Items[0].Key = 1;
	Check("and unequal by a key", !(pairs == others));

	// SetCapacity of the two kinds of bucket.
	// VERIFIES 0x58A2A0
	{
		DynamicVectorClass<SubPair> grown;
		grown.AddItem(entry);
		Check("subzone bucket: grown, the entry kept, new values built as zeroes", grown.SetCapacity(12, nullptr)
			&& grown.Capacity == 12 && grown.Count == 1 && grown.Items[0].Key == 0x10002 && grown.Items[0].Value.unknown_byte_4 == 1
			&& grown.Items[11].Value.unknown_dword_0 == 0 && grown.Items[11].Value.unknown_byte_4 == 0);
		grown.Count = 5;
		Check("subzone bucket: shrunk, the count cut", grown.SetCapacity(2, nullptr) && grown.Count == 2
			&& grown.Items[0].Value.unknown_dword_0 == 0x10002);
		Check("subzone bucket: zero clears", grown.SetCapacity(0, nullptr) && grown.Items == nullptr && grown.Count == 0);
	}
	// VERIFIES 0x58A8F0
	{
		VectorClass<SubPair> plainBucket;
		SubPair lent[3];
		lent[2].Value.unknown_dword_0 = 44;
		lent[2].Value.unknown_byte_4 = 4;
		Check("subzone entries: a caller's buffer is built over", plainBucket.SetCapacity(3, lent) && plainBucket.Items == lent
			&& !plainBucket.IsAllocated && lent[2].Value.unknown_dword_0 == 0 && lent[2].Value.unknown_byte_4 == 0);
		lent[1] = entry;
		Check("subzone entries: grown into storage of its own with the entries", plainBucket.SetCapacity(4, nullptr)
			&& plainBucket.IsAllocated && plainBucket.Items != lent && plainBucket.Items[1].Key == 0x10002
			&& plainBucket.Items[1].Value.unknown_byte_4 == 1 && plainBucket.Items[3].Value.unknown_dword_0 == 0);
	}
	// VERIFIES 0x58A150
	{
		DynamicVectorClass<Pair> grown;
		grown.AddItem(Pair{0x30004, 0x30004});
		Check("zone bucket: grown, the pair kept", grown.SetCapacity(20, nullptr) && grown.Capacity == 20 && grown.Count == 1
			&& grown.Items[0].Key == 0x30004 && grown.Items[0].Value == 0x30004);
		grown.Count = 9;
		Check("zone bucket: shrunk, the count cut", grown.SetCapacity(3, nullptr) && grown.Count == 3 && grown.Items[0].Key == 0x30004);
	}
	// VERIFIES 0x58A6E0
	{
		VectorClass<Pair> plainPairs;
		Pair lent[2] = {{7, 8}, {9, 10}};
		Check("zone pairs: a caller's buffer is used as it is", plainPairs.SetCapacity(2, lent) && plainPairs.Items == lent
			&& !plainPairs.IsAllocated && lent[0].Key == 7 && lent[1].Value == 10);
		Check("zone pairs: grown into storage of its own with both dwords", plainPairs.SetCapacity(5, nullptr)
			&& plainPairs.IsAllocated && plainPairs.Items[0].Key == 7 && plainPairs.Items[0].Value == 8
			&& plainPairs.Items[1].Key == 9 && plainPairs.Items[1].Value == 10);
		Check("zone pairs: zero clears", plainPairs.SetCapacity(0, nullptr) && plainPairs.Capacity == 0);
	}

	// VERIFIES 0x589E20
	HashTable<unsigned, SubzoneConnectionStruct> * const table = MakeTable<SubzoneConnectionStruct>();
	Check("a new pair is added to its bucket", MapClass::AddSubzoneConnection(table, 0x12, &entry)
		&& table->Buckets[0x12].Count == 1 && table->Buckets[0x12].Items[0].Value.unknown_byte_4 == 1);
	Check("a key that is there is refused", !MapClass::AddSubzoneConnection(table, 0x12, &entry) && table->Buckets[0x12].Count == 1);
	table->Buckets[0x13].CapacityIncrement = 0;
	Check("a bucket that cannot grow drops the pair and still answers true",
		MapClass::AddSubzoneConnection(table, 0x13, &entry) && table->Buckets[0x13].Count == 0);
}

void ZoneNumbers()
{
	MapClass & map = MapClass::Instance;
	// VERIFIES 0x56C510
	{
		Land land;
		// A stale table to be freed, stale numbers to be cleared.
		map.MovementZones[5] = new unsigned short[2];
		land.At(1, 1).ZoneArrayIndex = 9;
		map.unknown_pointer_14->Buckets[7].AddItem(Pair{1, 1});
		unsigned const largest = map.Update_Pathfinding_1();
		Check("the zones are numbered in scan order", land.Zones(0, "00000000") && land.Zones(1, "01123330")
			&& land.Zones(2, "01123430") && land.Zones(3, "01123330") && land.Zones(4, "02223330") && land.Zones(5, "00000000"));
		Check("the next unused number", map.somecount_4C == 5);
		Check("the zone with the most cells", largest == 3);
		Check("the pairs that touch, and no others", Total(map.unknown_pointer_14) == 3
			&& Find(map.unknown_pointer_14, 0x10002) != nullptr && Find(map.unknown_pointer_14, 0x20003) != nullptr
			&& Find(map.unknown_pointer_14, 0x30004) != nullptr && Find(map.unknown_pointer_14, 0x10002)->Value == 0x10002);
		Check("a ground mover: land zones apart, water and rock closed",
			Groups(MovementZone::Normal, {0xFFFF, 2, 1, 3, 1}));
		Check("an amphibious destroyer crosses the water", Groups(MovementZone::AmphibiousDestroyer, {0xFFFF, 2, 2, 2, 1}));
		Check("a flyer goes everywhere", Groups(MovementZone::Fly, {0xFFFF, 2, 2, 2, 2}));
		Check("a ship has the water only", Groups(MovementZone::Water, {0xFFFF, 1, 2, 1, 1}));

		// An open zone connection links the zones of its ends; a closed
		// one does not.
		ZoneConnectionClass bridge{};
		bridge.FromMapCoords = CellStruct{6, 3};
		bridge.ToMapCoords = CellStruct{1, 1};
		bridge.unknown_bool_08 = false;
		map.ZoneConnections.AddItem(bridge);
		map.Update_Pathfinding_1();
		Check("a closed connection links nothing", Total(map.unknown_pointer_14) == 3
			&& Groups(MovementZone::Normal, {0xFFFF, 2, 1, 3, 1}));
		map.ZoneConnections.Items[0].unknown_bool_08 = true;
		map.Update_Pathfinding_1();
		Check("an open one links its two zones, lower number first", Total(map.unknown_pointer_14) == 4
			&& Find(map.unknown_pointer_14, 0x10003) != nullptr);
		Check("and the ground mover's zones join", Groups(MovementZone::Normal, {0xFFFF, 2, 1, 2, 1}));
	}

	// VERIFIES 0x56CB90
	{
		// Levels: to the right a step of up to 3 levels stays in the zone
		// (and the first level compared is the leftmost cell's).
		Land land;
		for (int y = 0; y < 6; ++y) {
			for (int x = 0; x < 8; ++x) {
				land.At(x, y).CellPassability = 7;
			}
		}
		char const levels[6] = {0, 3, 3, 4, 7, 9};
		for (int x = 1; x <= 6; ++x) {
			land.At(x, 1).CellPassability = 0;
			land.At(x, 1).CellLevel = levels[x - 1];
		}
		MapClass::LastConnectedZone = 0;
		int run = -1;
		int const cells = map.FloodZone(&land.At(1, 1), 1, &run);
		Check("one run across steps of up to three levels", land.Zones(1, "01111110") && cells == 6 && run == 5);
		Check("nothing else is touched", land.Zones(0, "00000000") && land.Zones(2, "00000000")
			&& Total(map.unknown_pointer_14) == 0);
		// A step of four ends the run.
		Land steep;
		for (int y = 0; y < 6; ++y) {
			for (int x = 0; x < 8; ++x) {
				steep.At(x, y).CellPassability = 7;
			}
		}
		steep.At(1, 1).CellPassability = 0;
		steep.At(2, 1).CellPassability = 0;
		steep.At(2, 1).CellLevel = 4;
		Check("a step of four levels ends it", map.FloodZone(&steep.At(1, 1), 1, &run) == 1 && run == 0
			&& steep.Zones(1, "01000000"));
	}
	{
		// To the left only one level; and the walk to the right takes
		// cells that have a zone already.
		//   y 1     7 7 7 0 7 7 7 7      levels  - - - 0
		//     2     7 0 0 0 7 7 7 7              - 3 1 0
		Land land;
		for (int y = 0; y < 6; ++y) {
			for (int x = 0; x < 8; ++x) {
				land.At(x, y).CellPassability = 7;
			}
		}
		land.At(3, 1).CellPassability = 0;
		land.At(1, 2).CellPassability = 0;
		land.At(1, 2).CellLevel = 3;
		land.At(2, 2).CellPassability = 0;
		land.At(2, 2).CellLevel = 1;
		land.At(3, 2).CellPassability = 0;
		unsigned const largest = map.Update_Pathfinding_1();
		Check("the cell two levels up is left out going left, then takes the others going right",
			land.Zones(1, "00010000") && land.Zones(2, "02220000") && map.somecount_4C == 3);
		Check("the first zone counted three cells and stays the largest", largest == 1);
		Check("the two zones touch", Total(map.unknown_pointer_14) == 1 && Find(map.unknown_pointer_14, 0x10002) != nullptr);
	}
	{
		// Impassable ground is linked across any height.
		//   y 1     7 0 6 7 ...          levels  - 0 5
		Land land;
		for (int y = 0; y < 6; ++y) {
			for (int x = 0; x < 8; ++x) {
				land.At(x, y).CellPassability = 7;
			}
		}
		land.At(1, 1).CellPassability = 0;
		land.At(2, 1).CellPassability = 6;
		land.At(2, 1).CellLevel = 5;
		map.Update_Pathfinding_1();
		Check("rock five levels up touches the land below", land.Zones(1, "01200000")
			&& Find(map.unknown_pointer_14, 0x10002) != nullptr);
		land.At(2, 1).CellPassability = 4;
		map.Update_Pathfinding_1();
		Check("water five levels up does not", land.Zones(1, "01200000") && Total(map.unknown_pointer_14) == 0);
	}

	// VERIFIES 0x56D460
	{
		Land land;
		map.Update_Pathfinding_1();
		// The rock at 5,2 is gone: the cell joins the zone around it.
		land.At(5, 2).CellPassability = 0;
		land.At(1, 1).ZoneArrayIndex = 9; // a mark a renumbering would wipe
		CellStruct const rock{5, 2};
		map.ResetZones(rock);
		Check("a cleared cell takes its neighbours' zone", land.At(5, 2).ZoneArrayIndex == 3);
		Check("without numbering anew", land.At(1, 1).ZoneArrayIndex == 9 && map.somecount_4C == 5);
		// A cell that is not passable itself: numbered anew.
		land.At(5, 2).CellPassability = 4;
		land.At(5, 2).ZoneArrayIndex = 4;
		map.ResetZones(rock);
		Check("a cell that stays blocked numbers the zones anew", land.At(1, 1).ZoneArrayIndex == 1
			&& land.At(5, 2).ZoneArrayIndex == 4);
		// An OutsideMap entry: nothing.
		land.At(1, 1).ZoneArrayIndex = 9;
		CellStruct const edge{0, 0};
		map.ResetZones(edge);
		Check("an entry outside the map changes nothing", land.At(1, 1).ZoneArrayIndex == 9);
		// No passable neighbour: numbered anew. (2,4) is water between
		// water, rock and the edge once row 3 is closed.
		land.At(1, 3).CellPassability = 6;
		land.At(2, 3).CellPassability = 6;
		CellStruct const pond{2, 4};
		map.ResetZones(pond);
		Check("no passable neighbour: numbered anew", land.At(1, 1).ZoneArrayIndex == 1);
	}
	// VERIFIES 0x56D5A0
	{
		Land land;
		map.Update_Pathfinding_1();
		// Around 1,2 the zone groups change once: it takes the zone of
		// its first neighbour of the same kind (north).
		land.At(1, 2).ZoneArrayIndex = 55;
		CellStruct const inner{1, 2};
		map.RecalculateZones(inner);
		Check("a cell among its own kind takes the zone", land.At(1, 2).ZoneArrayIndex == 1 && map.somecount_4C == 5);
		// It need not be passable: water takes the water's zone.
		land.At(2, 4).ZoneArrayIndex = 55;
		land.At(1, 1).ZoneArrayIndex = 9;
		CellStruct const pond{2, 4};
		map.RecalculateZones(pond);
		Check("water takes the zone of water", land.At(2, 4).ZoneArrayIndex == 2 && land.At(1, 1).ZoneArrayIndex == 9);
		// Around 3,2 the groups change four times: numbered anew.
		land.At(3, 2).ZoneArrayIndex = 77;
		CellStruct const channel{3, 2};
		map.RecalculateZones(channel);
		Check("four changes around the cell: numbered anew", land.At(3, 2).ZoneArrayIndex == 2
			&& land.At(1, 1).ZoneArrayIndex == 1);
		// The rock at 5,2 has no neighbour of its kind: numbered anew.
		land.At(1, 1).ZoneArrayIndex = 9;
		CellStruct const rock{5, 2};
		map.RecalculateZones(rock);
		Check("no neighbour of its kind: numbered anew", land.At(1, 1).ZoneArrayIndex == 1);
	}
}

void Subzones()
{
	MapClass & map = MapClass::Instance;
	Land land;
	map.Update_Pathfinding_1();

	// VERIFIES 0x581F90
	map.RebuildSubzones(2);
	// One block spans the map at the top level: the subzones are the zones.
	Check("top level: one subzone per zone", land.Numbers(2, 1, {0, 1, 1, 2, 3, 3, 3, 0})
		&& land.Numbers(2, 2, {0, 1, 1, 2, 3, 4, 3, 0}) && land.Numbers(2, 3, {0, 1, 1, 2, 3, 3, 3, 0})
		&& land.Numbers(2, 4, {0, 2, 2, 2, 3, 3, 3, 0}) && land.Numbers(2, 0, {0, 0, 0, 0, 0, 0, 0, 0}));
	Check("the zone and level are copied", land.SubAt(5, 2).word_0[3] == 4 && land.SubAt(3, 4).word_0[3] == 2);
	Check("the next unused number", map.unknown_7C == 5 && map.SubzoneTracking[2].Count == 5);
	{
		SubzoneTrackingStruct const * const made = map.SubzoneTracking[2].Items;
		Check("subzone 0 stands for outside the map", made[0].unknown_word_18 == 0 && made[0].unknown_dword_1C == 7
			&& made[0].SubzoneConnections.Count == 0);
		Check("kind, parent and threat index of each", made[1].unknown_dword_1C == 0 && made[2].unknown_dword_1C == 4
			&& made[3].unknown_dword_1C == 0 && made[4].unknown_dword_1C == 6 && made[1].unknown_word_18 == 0
			&& made[1].unknown_dword_20 == 131 && made[3].unknown_dword_20 == 132 && made[4].unknown_dword_20 == 132
			&& made[3].SubzoneConnections.CapacityIncrement == 0x10);
		Check("the pairs", Total(map.unknown_80[2]) == 3 && Find(map.unknown_80[2], 0x10002) != nullptr
			&& Find(map.unknown_80[2], 0x20003) != nullptr && Find(map.unknown_80[2], 0x30004) != nullptr);
		Check("the neighbour lists", List(made[1], {2}, {0}) && List(made[2], {1, 3}, {0, 0}) && List(made[3], {2, 4}, {0, 0})
			&& List(made[4], {3}, {0}));
	}

	// VERIFIES 0x5824A0
	map.RebuildSubzones(1);
	// Blocks of four: the right-hand land splits at row 4, the water too.
	Check("middle level: the fill stays inside its block", land.Numbers(1, 1, {0, 1, 1, 2, 3, 3, 3, 0})
		&& land.Numbers(1, 2, {0, 1, 1, 2, 3, 4, 3, 0}) && land.Numbers(1, 3, {0, 1, 1, 2, 3, 3, 3, 0})
		&& land.Numbers(1, 4, {0, 5, 5, 5, 6, 6, 6, 0}));
	Check("seven numbers", map.unknown_78 == 7);
	{
		HashTable<unsigned, SubzoneConnectionStruct> const * const table = map.unknown_80[1];
		Check("nine pairs", Total(table) == 9);
		char const * const names[9] = {"1-2", "2-3", "3-4", "1-5", "2-5", "3-5", "5-6", "2-6", "3-6"};
		unsigned const keys[9] = {0x10002, 0x20003, 0x30004, 0x10005, 0x20005, 0x30005, 0x50006, 0x20006, 0x30006};
		// The flag: set where the two met at a cell outside the block's
		// columns.
		int const flags[9] = {0, 0, 0, 0, 0, 1, 0, 1, 0};
		for (int i = 0; i < 9; ++i) {
			SubPair const * const found = Find(table, keys[i]);
			Check(names[i], found != nullptr && found->Value.unknown_dword_0 == keys[i]
				&& found->Value.unknown_byte_4 == flags[i]);
		}
		SubzoneTrackingStruct const * const made = map.SubzoneTracking[1].Items;
		Check("each subzone knows the one above it", made[1].unknown_word_18 == 1 && made[2].unknown_word_18 == 2
			&& made[5].unknown_word_18 == 2 && made[6].unknown_word_18 == 3 && made[4].unknown_word_18 == 4);
		Check("the neighbour lists, in bucket order", List(made[1], {2, 5}, {0, 0}) && List(made[2], {1, 3, 5, 6}, {0, 0, 0, 1})
			&& List(made[3], {2, 4, 5, 6}, {0, 0, 1, 0}) && List(made[4], {3}, {0}) && List(made[5], {1, 2, 3, 6}, {0, 0, 1, 0})
			&& List(made[6], {2, 3, 5}, {1, 0, 0}));
	}
	// A direct fill: a cell alone in its block, linked to what it touches.
	{
		// 5,2 at the bottom level (blocks of two): the rock is one cell
		// of the block 4..5 x 2..3; nothing is numbered yet at level 0, so
		// it finds no neighbour.
		RectangleStruct const bounds{4, 2, 2, 2};
		CellStruct const rock{5, 2};
		int const run = map.FloodSubzone(&land.SubAt(5, 2), 0, 9, &bounds, &rock);
		Check("a lone cell: the run is itself", run == 0 && land.SubAt(5, 2).word_0[0] == 9 && land.SubAt(4, 2).word_0[0] == 0
			&& Total(map.unknown_80[0]) == 0);
		// 4,2 next: its block neighbours 4,3 and 5,3 join it; the rock
		// (9) is recorded.
		CellStruct const beside{4, 2};
		map.FloodSubzone(&land.SubAt(4, 2), 0, 10, &bounds, &beside);
		Check("the cells of the block that are linked are taken", land.SubAt(4, 2).word_0[0] == 10
			&& land.SubAt(4, 3).word_0[0] == 10 && land.SubAt(5, 3).word_0[0] == 10 && land.SubAt(6, 3).word_0[0] == 0
			&& land.SubAt(4, 1).word_0[0] == 0 && land.SubAt(4, 4).word_0[0] == 0);
		Check("and the neighbour is recorded", Total(map.unknown_80[0]) == 1 && Find(map.unknown_80[0], 0x9000A) != nullptr);
	}

	map.SubzoneTracking[0].Clear();
	map.RebuildSubzones(0);
	// Counted by hand: 5 pieces in rows 0-1, 6 in rows 2-3, 4 in rows 4-5.
	Check("bottom level: fifteen subzones", map.unknown_74 == 16 && map.SubzoneTracking[0].Count == 16);

	// VERIFIES 0x582D70
	{
		// A bridge from 2,2 to 4,2 on tile 3 of the set (its sides lie
		// east and west): the ends 1-3, the east sides 3,2 and 5,2 (2-4),
		// the west sides 1,2 and 3,2 (1-2).
		HashTable<unsigned, SubzoneConnectionStruct> * const table = map.unknown_80[2];
		for (int i = 0; i < 256; ++i) {
			table->Buckets[i].Clear();
		}
		IsometricTileTypeClass::BridgeSet = 100;
		CellClass & head = land.Put(2, 2);
		head.IsoTileTypeIndex = 103;
		ZoneConnectionClass bridge{};
		bridge.FromMapCoords = CellStruct{2, 2};
		bridge.ToMapCoords = CellStruct{4, 2};
		map.LinkSubzonesAcross(&bridge, 2);
		Check("a bridge links its ends and both sides", Total(table) == 3 && Find(table, 0x10003) != nullptr
			&& Find(table, 0x20004) != nullptr && Find(table, 0x10002) != nullptr
			&& Find(table, 0x20004)->Value.unknown_byte_4 == 0);
		map.LinkSubzonesAcross(&bridge, 2);
		Check("pairs that are there are not added again", Total(table) == 3);
		IsometricTileTypeClass::BridgeSet = -1;

		// Library Alpha 2 (RockPatch 1.05, TrainBridgeSet): the same on
		// tile 3 of the rail set (here at 200). Without the library such a
		// tile is a tunnel's without a tube: the executable reads through
		// null; FIX MapZoneNoTube links nothing.
		for (int i = 0; i < 256; ++i) {
			table->Buckets[i].Clear();
		}
		head.IsoTileTypeIndex = 203;
		if constexpr (Fixes::Enabled) {
			map.LinkSubzonesAcross(&bridge, 2);
			Check("a rail tile without the library links nothing (fix)", Total(table) == 0);
		}
		Alpha2Rail::Choose(200);
		map.LinkSubzonesAcross(&bridge, 2);
		Library::Clear();
		Check("alpha2: a rail bridge links its ends and both sides", Total(table) == 3 && Find(table, 0x10003) != nullptr
			&& Find(table, 0x20004) != nullptr && Find(table, 0x10002) != nullptr);
		head.IsoTileTypeIndex = 0;

		// A tunnel entered at 1,1 facing north: the sides are 2,1 and
		// 0,1, each a tunnel of its own leading to 4,1 and 0,2.
		for (int i = 0; i < 256; ++i) {
			table->Buckets[i].Clear();
		}
		ZoneConnectionClass tunnel{};
		tunnel.FromMapCoords = CellStruct{1, 1};
		tunnel.ToMapCoords = CellStruct{6, 1};
		// No tunnel at the first end: the executable reads the exit facing
		// through the null tube (a fault); FIX MapZoneNoTube links nothing.
		if constexpr (Fixes::Enabled) {
			map.LinkSubzonesAcross(&tunnel, 2);
			Check("no tunnel at the first end: nothing (fix)", Total(table) == 0);
		}
		land.Put(1, 1);
		land.Put(2, 1);
		land.Put(0, 1);
		CellStruct const entrance{1, 1};
		new TubeClass(&entrance, 0); // the tubes are left alive: the cells go first
		map.LinkSubzonesAcross(&tunnel, 2);
		Check("no tunnels beside it: nothing", Total(table) == 0);
		CellStruct const east{2, 1};
		TubeClass * const eastTube = new TubeClass(&east, 0);
		eastTube->Faces[0] = 2;
		eastTube->Faces[1] = 2;
		eastTube->FaceCount = 2;
		CellStruct const west{0, 1};
		TubeClass * const westTube = new TubeClass(&west, 0);
		westTube->Faces[0] = 4;
		westTube->FaceCount = 1;
		map.LinkSubzonesAcross(&tunnel, 2);
		// Ends 1-3; east side 2,1 (1) leads to 4,1 (3): the same pair;
		// west side 0,1 (0) leads to 0,2 (0): the pair 0-0.
		Check("a tunnel links its ends and the tunnels beside it", Total(table) == 2 && Find(table, 0x10003) != nullptr
			&& Find(table, 0) != nullptr);
		for (int i = 0; i < 256; ++i) {
			table->Buckets[i].Clear();
		}
	}

	// VERIFIES 0x584550
	{
		// The rock at 5,2 goes: the cell is passable and in zone 3 now.
		land.At(5, 2).CellPassability = 0;
		land.At(5, 2).ZoneArrayIndex = 3;
		CellStruct const rock{5, 2};
		map.RecalculateSubZones(rock);
		Check("top level: the whole block numbered anew after the old numbers",
			land.Numbers(2, 1, {0, 5, 5, 6, 7, 7, 7, 0}) && land.Numbers(2, 2, {0, 5, 5, 6, 7, 7, 7, 0})
			&& land.Numbers(2, 4, {0, 6, 6, 6, 7, 7, 7, 0}) && map.unknown_7C == 8);
		SubzoneTrackingStruct const * const top = map.SubzoneTracking[2].Items;
		Check("top level: the new lists", List(top[5], {6}, {0}) && List(top[6], {5, 7}, {0, 0}) && List(top[7], {6}, {0}));
		Check("top level: the old subzones keep no neighbours", List(top[1], {}, {}) && List(top[2], {}, {})
			&& List(top[3], {}, {}) && List(top[4], {}, {}));
		Check("middle level: only the cell's block is numbered anew", land.Numbers(1, 1, {0, 1, 1, 2, 7, 7, 7, 0})
			&& land.Numbers(1, 2, {0, 1, 1, 2, 7, 7, 7, 0}) && land.Numbers(1, 3, {0, 1, 1, 2, 7, 7, 7, 0})
			&& land.Numbers(1, 4, {0, 5, 5, 5, 6, 6, 6, 0}) && map.unknown_78 == 8);
		SubzoneTrackingStruct const * const middle = map.SubzoneTracking[1].Items;
		Check("middle level: the lists of the block's neighbours", List(middle[2], {1, 5, 6, 7}, {0, 0, 1, 0})
			&& List(middle[5], {1, 2, 6, 7}, {0, 0, 0, 1}) && List(middle[6], {2, 5, 7}, {1, 0, 0})
			&& List(middle[7], {2, 5, 6}, {0, 1, 0}) && List(middle[3], {}, {}) && List(middle[4], {}, {})
			&& List(middle[1], {2, 5}, {0, 0}));
		Check("middle level: the new subzone's fields", middle[7].unknown_word_18 == 7 && middle[7].unknown_dword_1C == 0
			&& middle[7].unknown_dword_20 == 132 && middle[7].SubzoneConnections.CapacityIncrement == 0x10);
		Check("the subzones of the block take the subzone above", middle[1].unknown_word_18 == 5
			&& middle[2].unknown_word_18 == 6 && middle[5].unknown_word_18 == 6 && middle[6].unknown_word_18 == 7);
		Check("bottom level: the block 4..5 x 2..3 is one subzone now", land.SubAt(4, 2).word_0[0] == 16
			&& land.SubAt(5, 2).word_0[0] == 16 && land.SubAt(4, 3).word_0[0] == 16 && land.SubAt(5, 3).word_0[0] == 16
			&& map.unknown_74 == 17 && map.SubzoneTracking[0].Items[16].unknown_word_18 == 7);
		Check("the path finder's tables are sized anew", AStarClass::Instance.LevelVisitedMarkers[2] != nullptr
			&& AStarClass::Instance.GCostArray[0] != nullptr);

		// A cell outside the usable area: nothing.
		land.SubAt(1, 1).word_0[2] = 99;
		CellStruct const corner{0, 0};
		map.RecalculateSubZones(corner);
		Check("outside the usable area nothing happens", land.SubAt(1, 1).word_0[2] == 99 && map.unknown_7C == 8);
	}
}

} // namespace

int main()
{
	ZoneConnectionVectors();
	ConnectionVectors();
	TrackingVectors();
	Buckets();
	ZoneNumbers();
	Subzones();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
