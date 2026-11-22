// VERIFIES 0x7AF000
// VERIFIES 0x7ADB00
// VERIFIES 0x7AE730
// VERIFIES 0x7AE0C0
// VERIFIES 0x7ADC60
// VERIFIES 0x765770
// VERIFIES 0x765700
// VERIFIES 0x765B40
// VERIFIES 0x765B50
// VERIFIES 0x7669F0
// VERIFIES 0x766920
// VERIFIES 0x766FA0
// VERIFIES 0x766FB0
// VERIFIES 0x769DC0
// VERIFIES 0x769D60
// VERIFIES 0x76A5A0
// VERIFIES 0x76A5B0
// VERIFIES 0x7AF3D0
// VERIFIES 0x7AF2A0
// VERIFIES 0x7ACE60
// VERIFIES 0x7ACF70
// VERIFIES 0x7AEC00
// VERIFIES 0x7659D0
// VERIFIES 0x7656B0
// VERIFIES 0x766DA0
// VERIFIES 0x766830
// VERIFIES 0x769FC0
// VERIFIES 0x769C80
// VERIFIES 0x76BA50
// VERIFIES 0x76B740
// VERIFIES 0x767300
// VERIFIES 0x766A60
// VERIFIES 0x770020
// VERIFIES 0x7667A0
// VERIFIES 0x76B6C0
// VERIFIES 0x76B080
// VERIFIES 0x76B090
//
// The online code's template copies converted in wave 22w: List<int>
// (Grow: nothing below capacity, else twice the count, at least 10, zeroed
// past the copied items; Insert: clamped index, the items moved up;
// Shrink: nothing while three times the count is above the capacity, else
// half the capacity, at least 10, only when smaller), the ladder
// dictionary's KeyHash and FindValue, the cursors of the tour's conflicts,
// game options and rectangles (a VectorClass's Capacity, not a Count), and
// the tour's region and side codes (the same static strings each time),
// and the tables' clear (every node freed, Count 0, halved down to
// MinTableSize unless KeepSize) and the channel table's guarded shrink;
// the tour vectors' GetItemIndex (0 before initialization, else the item's
// index), the tour classes' destructors (a held reference dropped) and the
// tour state's two flags.
// Expected values by hand from the disassembly.

#include "runtime/dictionary.h"
#include "runtime/pending.h"
#include "runtime/vectorclass.h"
#include "runtime/wstring.h"
#include "session/wol.h"
#include "shell/msengine.h" // RectangleStruct's operator== for its VectorClass
#include "wol/dictionaries.h"
#include "wol/lists.h"
#include "wol/wdt.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestList()
{
	WOL::List<int> list;
	Check("grow: empty: 10 zeroed", list.Grow() && list.Capacity == 10 && list.Items != nullptr && list.Items[9] == 0);
	Check("grow: room left: nothing", !list.Grow() && list.Capacity == 10);
	for (int i = 0; i < 10; ++i) {
		list.Insert(i, i);
	}
	Check("insert: at the end", list.Count == 10 && list.Items[9] == 9);
	Check("insert: past the end clamped, grown to 20", list.Insert(100, 50) && list.Count == 11 && list.Capacity == 20
		&& list.Items[10] == 100);
	Check("insert: in the middle, moved up", list.Insert(-5, 2) && list.Count == 12 && list.Items[2] == -5
		&& list.Items[3] == 2 && list.Items[11] == 100);
	Check("shrink: 12 * 3 above 20: nothing", !list.Shrink() && list.Capacity == 20);
	list.Count = 6;
	Check("shrink: 18 <= 20: halved to 10", list.Shrink() && list.Capacity == 10 && list.Items[2] == -5
		&& list.Items[5] == 4);
	Check("shrink: already 10: nothing", !list.Shrink() && list.Capacity == 10);
	list.Count = 1;
	list.Capacity = 25; // a block of 10 claimed as 25: only the half is made
	Check("shrink: 25 halves to 12", list.Shrink() && list.Capacity == 12 && list.Items[0] == 0);
	list.Count = 12;
	Check("grow: full: twice the count, zeroed past the copy", list.Grow() && list.Capacity == 24
		&& list.Items[0] == 0 && list.Items[12] == 0 && list.Items[23] == 0);
	::operator delete(static_cast<void *>(list.Items));
}

unsigned First(Wstring const & key)
{
	return key.Length() > 0 ? static_cast<unsigned char>(key.PeekBuffer()[0]) : 0;
}

void TestLadders()
{
	Dictionary<Wstring, WOL::TLadder> table(4, &First);
	Check("key hash: masked to the buckets", table.KeyHash(Wstring("a")) == ('a' & 3));
	WOL::TLadder * found = reinterpret_cast<WOL::TLadder *>(&table);
	Check("find: empty table: false, untouched", !table.FindValue(Wstring("a"), &found)
		&& found == reinterpret_cast<WOL::TLadder *>(&table));
	WOL::TLadder ann;
	ann.rung = 7;
	WOL::TLadder ape;
	ape.rung = 9;
	table.Insert(Wstring("ann"), ann);
	table.Insert(Wstring("ape"), ape); // the same bucket
	Check("find: through the chain", table.FindValue(Wstring("ann"), &found) && found->rung == 7);
	Check("find: the head", table.FindValue(Wstring("ape"), &found) && found->rung == 9);
	Check("find: missing in a used bucket", !table.FindValue(Wstring("axe"), &found) && found->rung == 9);
	Check("find: an empty bucket", !table.FindValue(Wstring("b"), &found));
}

template<class V>
bool Empty(Dictionary<Wstring, V> const & table)
{
	for (unsigned i = 0; i < table.TableSize; ++i) {
		if (table.Table[i] != nullptr) {
			return false;
		}
	}
	return true;
}

void TestClear()
{
	Dictionary<Wstring, int> table(4, &First);
	table.Insert(Wstring("ann"), 1);
	table.Insert(Wstring("bob"), 2);
	table.Insert(Wstring("cid"), 3);
	table.Expand();
	table.Expand();
	Check("clear: set up, 16 buckets", table.TableSize == 16 && table.TableBits == 4 && table.Count == 3);
	WOL::Clear_Table(table);
	Check("clear: empty, halved back to MinTableSize", table.Count == 0 && table.TableSize == 4 && table.TableBits == 2
		&& Empty(table));
	table.Insert(Wstring("ann"), 1);
	table.Expand();
	table.KeepSize = true;
	WOL::Clear_Table(table);
	Check("clear: KeepSize: emptied, size kept", table.Count == 0 && table.TableSize == 8 && Empty(table));
	table.KeepSize = false;
	WOL::Clear_Table(table);
	Check("clear: an empty table halved", table.TableSize == 4 && table.Count == 0);
	::operator delete(static_cast<void *>(table.Table));

	Dictionary<Wstring, WOL::TChannel> channels(2, &First);
	WOL::TChannel channel{};
	channel.official = 5;
	channels.Insert(Wstring("a"), channel);
	channels.Insert(Wstring("b"), channel);
	channels.Expand();
	unsigned const size = channels.TableSize;
	WOL::Shrink_Table(channels);
	WOL::TChannel * found = nullptr;
	Check("channel shrink: halved, the nodes moved", channels.TableSize == size / 2
		&& channels.FindValue(Wstring("a"), &found) && found->official == 5 && channels.Count == 2);
	unsigned const at = channels.TableSize;
	channels.MinTableSize = static_cast<int>(at);
	WOL::Shrink_Table(channels);
	Check("channel shrink: at MinTableSize, nothing", channels.TableSize == at);
	channels.MinTableSize = 1;
	channels.KeepSize = true;
	WOL::Shrink_Table(channels);
	Check("channel shrink: KeepSize, nothing", channels.TableSize == at);
	channels.KeepSize = false;
	channels.MinTableSize = 2;
	channels.Expand();
	WOL::Clear_Table(channels);
	Check("channel clear: empty, back to 2", channels.Count == 0 && channels.TableSize == 2 && Empty(channels));
	::operator delete(static_cast<void *>(channels.Table));
}


// A RefCounted whose deletion is counted.
int Deleted = 0;
struct Counted : RefCounted
{
	~Counted() override { ++Deleted; }
};

template<class T>
bool Index_Of(T *)
{
	// Raw storage: the vector's constructors (and with them its copying
	// members, which rc_ptr does not have here) are not instantiated.
	auto * const vector = static_cast<VectorClass<T> *>(::operator new(sizeof(VectorClass<T>)));
	T * const items = static_cast<T *>(::operator new(4 * sizeof(T)));
	vector->Items = items;
	vector->IsInitialized = false;
	bool const before = vector->VectorClass<T>::GetItemIndex(items + 2) == 0;
	vector->IsInitialized = true;
	bool const after = vector->VectorClass<T>::GetItemIndex(items + 3) == 3
		&& vector->VectorClass<T>::GetItemIndex(items) == 0;
	::operator delete(static_cast<void *>(items));
	::operator delete(static_cast<void *>(vector));
	return before && after;
}

void TestTourClasses()
{
	Check("index: conflicts", Index_Of(static_cast<rc_ptr<WorldDominationTour::Conflict> *>(nullptr)));
	Check("index: options", Index_Of(static_cast<rc_ptr<WorldDominationTour::GameOption> *>(nullptr)));
	Check("index: territories", Index_Of(static_cast<rc_ptr<WorldDominationTour::Territory> *>(nullptr)));
	Check("index: state territories", Index_Of(static_cast<rc_ptr<WDTTerritory> *>(nullptr)));

	// A conflict drops its reference when deleted.
	Deleted = 0;
	auto * const held = new Counted;
	auto * const conflict = new WorldDominationTour::Conflict;
	conflict->unknown_08.Assign(held);
	Check("conflict: holds one reference", held->RefCount == 1);
	delete conflict;
	Check("conflict: its reference dropped, the pointee deleted", Deleted == 1);

	// A territory frees its strings; the other two only end.
	auto * const territory = new WorldDominationTour::Territory;
	territory->unknown_20 = Wstring("Europe");
	territory->unknown_0C = WideWstring(u"Europa");
	delete territory;
	RefCounted * const state = new WDTTerritory;
	delete state;
	Check("territories: deleted", true);

	// The state's destructor (0x76AFC0) is a seam: answered with nothing.
	Pending::Handler destructor(0x76AFC0, [](WDTState *) {});
	WDTState tour;
	Check("state: no grid, current cycle", !tour.Has_Grid() && !tour.Is_Previous_Cycle());
	unsigned char row[2] = {};
	unsigned char * rows[1] = {row};
	tour.Grid = rows;
	tour.PreviousCycle = true;
	Check("state: grid, previous cycle", tour.Has_Grid() && tour.Is_Previous_Cycle());
	tour.Grid = nullptr;
}

void TestCursors()
{
	DynamicVectorClass<rc_ptr<WorldDominationTour::Conflict>> * const conflicts =
		static_cast<DynamicVectorClass<rc_ptr<WorldDominationTour::Conflict>> *>(::operator new(
			sizeof(DynamicVectorClass<rc_ptr<WorldDominationTour::Conflict>>)));
	conflicts->Count = 2;
	ConflictCursor conflict(conflicts, 1);
	bool const inside = conflict.IsValid();
	conflict.Next();
	bool const past = conflict.IsValid();
	conflict.Previous();
	conflict.Previous();
	Check("conflicts: by Count", inside && !past && conflict.Index == 0 && conflict.IsValid());
	conflicts->Count = -1; // unsigned: everything inside
	conflict.Index = 1000;
	Check("conflicts: a negative Count", conflict.IsValid());
	::operator delete(static_cast<void *>(conflicts));

	DynamicVectorClass<rc_ptr<WorldDominationTour::GameOption>> * const options =
		static_cast<DynamicVectorClass<rc_ptr<WorldDominationTour::GameOption>> *>(::operator new(
			sizeof(DynamicVectorClass<rc_ptr<WorldDominationTour::GameOption>>)));
	options->Count = 1;
	OptionCursor option(options, 0);
	bool const first = option.IsValid();
	option.Next();
	bool const second = option.IsValid();
	option.Previous();
	option.Previous();
	Check("options: by Count; one below 0 is huge", first && !second && option.Index == 0xFFFFFFFFu && !option.IsValid());
	::operator delete(static_cast<void *>(options));

	VectorClass<RectangleStruct> rects(3);
	RectCursor rect(&rects, 2);
	bool const last = rect.IsValid();
	rect.Next();
	Check("rects: by Capacity", last && !rect.IsValid() && rect.Index == 3);
	rect.Previous();
	Check("rects: back", rect.Index == 2 && rect.IsValid());
}

void TestCodes()
{
	Check("regions", WOL::WDT_Region_Code(1) == "NA" && WOL::WDT_Region_Code(2) == "EU" && WOL::WDT_Region_Code(3) == "AS"
		&& WOL::WDT_Region_Code(0) == "XX" && WOL::WDT_Region_Code(4) == "XX");
	Check("regions: the same strings", &WOL::WDT_Region_Code(2) == &WOL::WDT_Region_Code(2)
		&& &WOL::WDT_Region_Code(-1) == &WOL::WDT_Region_Code(9));
	Check("sides", WOL::WDT_Side_Code(1) == "DIS" && WOL::WDT_Side_Code(2) == "ALL" && WOL::WDT_Side_Code(3) == "SOV"
		&& WOL::WDT_Side_Code(7) == "xx");
	Check("sides: the same strings", &WOL::WDT_Side_Code(3) == &WOL::WDT_Side_Code(3));
}

} // namespace

int main()
{
	TestList();
	TestLadders();
	TestClear();
	TestTourClasses();
	TestCursors();
	TestCodes();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
