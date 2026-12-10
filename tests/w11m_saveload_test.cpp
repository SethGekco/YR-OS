// The kamikaze list's and a drawing layer's saved-game streams (wave 11b,
// middle range).
// VERIFIES 0x54E750 (Kamikaze::Save)
// VERIFIES 0x54E7B0 (Kamikaze::Load)
// VERIFIES 0x551B20 (LayerClass::Save)
// VERIFIES 0x551B90 (LayerClass::Load)
//
// Expected values by hand from the disassembly. Pointers travel as the four
// bytes a saved game holds; the stand-in addresses are small numbers, and
// the swizzle manager (separately verified) maps them to real objects
// after a load.
#include "kamikaze/kamikaze.h"
#include "layer/layerclass.h"
#include "platform/com.h"
#include "swizzle/swizzlemanagerclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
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

long const E_FAIL_ = static_cast<long>(0x80004005u);
long const E_POINTER_ = static_cast<long>(0x80004003u);

// A stream over a byte vector. Call number FailAt (reads and writes
// counted from 1) fails with E_FAIL and moves nothing.
struct MemStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (++Calls == FailAt) {
			return E_FAIL_;
		}
		std::size_t const left = Bytes.size() - Position;
		std::size_t const take = count < left ? count : left;
		if (take != 0) {
			std::memcpy(buffer, Bytes.data() + Position, take);
		}
		Position += take;
		if (read != nullptr) {
			*read = static_cast<unsigned long>(take);
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		if (++Calls == FailAt) {
			return E_FAIL_;
		}
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	void Put(unsigned value)
	{
		for (int i = 0; i < 4; ++i) {
			Bytes.push_back(static_cast<unsigned char>(value >> (8 * i)));
		}
	}
	std::vector<unsigned> Words() const
	{
		std::vector<unsigned> words;
		for (std::size_t i = 0; i + 4 <= Bytes.size(); i += 4) {
			words.push_back(static_cast<unsigned>(Bytes[i]) | static_cast<unsigned>(Bytes[i + 1]) << 8
				| static_cast<unsigned>(Bytes[i + 2]) << 16 | static_cast<unsigned>(Bytes[i + 3]) << 24);
		}
		return words;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
	int Calls = 0;
	int FailAt = 0;
};

template<class T>
T * Fake(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

unsigned Id(void const * pointer)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
}

// Objects that "were" at the saved ids announce their new places, and the
// manager writes them.
void Resolve(std::vector<std::pair<unsigned, void *>> const & announced)
{
	for (auto const & each : announced) {
		SwizzleManagerClass::Instance.Here_I_Am(static_cast<long>(each.first), each.second);
	}
	SwizzleManagerClass::Instance.Reset();
}

// Every node is freed with the list (the destructor); the list's nodes
// are made here with new.
void AddNode(Kamikaze & list, unsigned item, unsigned cell)
{
	list.Nodes.AddItem(new Kamikaze::KamikazeControl{Fake<AircraftClass>(item), Fake<CellClass>(cell)});
}

// --- 0x54E750 ---------------------------------------------------------------

void TestKamikazeSave()
{
	{
		Kamikaze list;
		AddNode(list, 0x1234, 0x5678);
		AddNode(list, 0x9ABC, 0);
		MemStream stream;
		Check("kamikaze save: answers the last write's 0", list.Save(&stream) == 0);
		Check("kamikaze save: the count, then each aircraft and cell",
			stream.Words() == std::vector<unsigned>{2, 0x1234, 0x5678, 0x9ABC, 0});
		Check("kamikaze save: three writes", stream.Calls == 3);

		MemStream failing;
		failing.FailAt = 2;
		Check("kamikaze save: a failed node write is the answer", list.Save(&failing) == E_FAIL_
			&& failing.Words() == std::vector<unsigned>{2} && failing.Calls == 2);
		MemStream first;
		first.FailAt = 1;
		Check("kamikaze save: a failed count write ends it", list.Save(&first) == E_FAIL_ && first.Bytes.empty()
			&& first.Calls == 1);
	}
	{
		Kamikaze list;
		MemStream stream;
		Check("kamikaze save: an empty list writes 0", list.Save(&stream) == 0
			&& stream.Words() == std::vector<unsigned>{0});
	}
}

// --- 0x54E7B0 ---------------------------------------------------------------

void TestKamikazeLoad()
{
	static int aircraft[2];
	static int cell;
	{
		// Two nodes appended after the one there; their pointers are
		// swizzled (the null cell needs nothing).
		Kamikaze list;
		AddNode(list, 0x11, 0x22);
		MemStream stream;
		stream.Put(2);
		stream.Put(0x1234);
		stream.Put(0x5678);
		stream.Put(0x9ABC);
		stream.Put(0);
		Check("kamikaze load: answers the last read's 0", list.Load(&stream) == 0 && stream.Calls == 3);
		Check("kamikaze load: appended", list.Nodes.Count == 3 && Id(list.Nodes.Items[0]->Item) == 0x11
			&& Id(list.Nodes.Items[0]->Cell) == 0x22);
		Check("kamikaze load: the read pointers are handed over (cleared until resolved)",
			list.Nodes.Items[1]->Item == nullptr && list.Nodes.Items[1]->Cell == nullptr
			&& list.Nodes.Items[2]->Item == nullptr && list.Nodes.Items[2]->Cell == nullptr);
		Resolve({{0x1234, &aircraft[0]}, {0x5678, &cell}, {0x9ABC, &aircraft[1]}});
		Check("kamikaze load: resolved to the announced objects",
			list.Nodes.Items[1]->Item == reinterpret_cast<AircraftClass *>(&aircraft[0])
			&& list.Nodes.Items[1]->Cell == reinterpret_cast<CellClass *>(&cell)
			&& list.Nodes.Items[2]->Item == reinterpret_cast<AircraftClass *>(&aircraft[1])
			&& list.Nodes.Items[2]->Cell == nullptr);
		Check("kamikaze load: the first node untouched", Id(list.Nodes.Items[0]->Item) == 0x11);
	}
	{
		// The second node's read fails: one node, the failure answered.
		Kamikaze list;
		MemStream stream;
		stream.Put(2);
		stream.Put(0x1234);
		stream.Put(0);
		stream.Put(0x9ABC);
		stream.Put(0);
		stream.FailAt = 3;
		Check("kamikaze load: a failed node read is the answer", list.Load(&stream) == E_FAIL_ && list.Nodes.Count == 1);
		Resolve({{0x1234, &aircraft[0]}});
		Check("kamikaze load: the node read is kept",
			list.Nodes.Items[0]->Item == reinterpret_cast<AircraftClass *>(&aircraft[0]));
	}
	{
		Kamikaze list;
		MemStream stream;
		stream.Put(1);
		stream.FailAt = 1;
		Check("kamikaze load: a failed count read ends it", list.Load(&stream) == E_FAIL_ && list.Nodes.Count == 0);
		MemStream none;
		none.Put(0);
		Check("kamikaze load: a count of 0 reads nothing more", list.Load(&none) == 0 && list.Nodes.Count == 0
			&& none.Calls == 1);
	}
}

// --- 0x551B20 ---------------------------------------------------------------

void TestLayerSave()
{
	LayerClass layer;
	layer.AddItem(Fake<ObjectClass>(0x1000));
	layer.AddItem(Fake<ObjectClass>(0x2000));
	layer.AddItem(nullptr);
	Check("layer save: no stream, E_POINTER", layer.Save(nullptr) == E_POINTER_);
	MemStream stream;
	Check("layer save: 0", layer.Save(&stream) == 0);
	Check("layer save: the count and every pointer", stream.Words() == std::vector<unsigned>{3, 0x1000, 0x2000, 0}
		&& stream.Calls == 4);
	MemStream failing;
	failing.FailAt = 3;
	Check("layer save: a failed write is the answer", layer.Save(&failing) == E_FAIL_
		&& failing.Words() == std::vector<unsigned>{3, 0x1000});
	MemStream first;
	first.FailAt = 1;
	Check("layer save: a failed count write ends it", layer.Save(&first) == E_FAIL_ && first.Bytes.empty());
	LayerClass empty;
	MemStream none;
	Check("layer save: an empty layer writes 0", empty.Save(&none) == 0 && none.Words() == std::vector<unsigned>{0});
}

// --- 0x551B90 ---------------------------------------------------------------

void TestLayerLoad()
{
	static int objects[3];
	{
		LayerClass layer;
		Check("layer load: no stream, E_POINTER", layer.Load(nullptr) == E_POINTER_);
		MemStream stream;
		stream.Put(2);
		stream.Put(0x1000);
		stream.Put(0x2000);
		Check("layer load: 0", layer.Load(&stream) == 0 && layer.Count == 2);
		Check("layer load: handed over (cleared until resolved)", layer.Items[0] == nullptr && layer.Items[1] == nullptr);
		Resolve({{0x1000, &objects[0]}, {0x2000, &objects[1]}});
		Check("layer load: resolved", layer.Items[0] == reinterpret_cast<ObjectClass *>(&objects[0])
			&& layer.Items[1] == reinterpret_cast<ObjectClass *>(&objects[1]));
	}
	{
		// Quirk: into a layer that holds one object, the first entry (the
		// old object) is swizzled, the new one is left as read.
		LayerClass layer;
		layer.AddItem(Fake<ObjectClass>(0x3000));
		MemStream stream;
		stream.Put(1);
		stream.Put(0x1000);
		Check("layer load into a layer: 0, appended", layer.Load(&stream) == 0 && layer.Count == 2);
		Check("layer load into a layer: the old entry is the one handed over",
			layer.Items[0] == nullptr && Id(layer.Items[1]) == 0x1000);
		Resolve({{0x3000, &objects[2]}});
		Check("layer load into a layer: the old entry resolved, the new one raw",
			layer.Items[0] == reinterpret_cast<ObjectClass *>(&objects[2]) && Id(layer.Items[1]) == 0x1000);
	}
	{
		// A failed read: the failure, nothing swizzled.
		LayerClass layer;
		MemStream stream;
		stream.Put(2);
		stream.Put(0x1000);
		stream.Put(0x2000);
		stream.FailAt = 3;
		Check("layer load: a failed read is the answer", layer.Load(&stream) == E_FAIL_ && layer.Count == 1
			&& Id(layer.Items[0]) == 0x1000);
		MemStream first;
		first.Put(1);
		first.FailAt = 1;
		Check("layer load: a failed count read ends it", layer.Load(&first) == E_FAIL_ && layer.Count == 1);
		SwizzleManagerClass::Instance.Reset();
	}
}

} // namespace

int main()
{
	TestKamikazeSave();
	TestKamikazeLoad();
	TestLayerSave();
	TestLayerLoad();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
