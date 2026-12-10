// Four small slots of the map object as DisplayClass has them (wave 14a):
// the left button starting a selection band, the five drawing layers saved
// and loaded in order, and InitGUI minimizing a window nothing opens.
// Expected values by hand from the disassembly.
// VERIFIES 0x4AC310
// VERIFIES 0x4AE6F0
// VERIFIES 0x4AE720
// VERIFIES 0x4AE6B0
#include "display/displayclass.h"
#include "layer/layerclass.h"
#include "platform/com.h"
#include "swizzle/swizzlemanagerclass.h"
#include "types/objecttypeclass.h"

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

// A stream over a byte vector; call number FailAt (reads and writes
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

ObjectClass * Fake(unsigned id)
{
	return reinterpret_cast<ObjectClass *>(static_cast<std::uintptr_t>(id));
}

void ClearLayers()
{
	for (LayerClass & layer : LayerArray) {
		layer.Count = 0;
	}
}

void TestClick()
{
	DisplayClass & map = DisplayClass::Instance;
	Check("click: nothing aimed after construction", map.CurrentSWTypeIndex == -1);
	Point2D const at{120, 45};
	map.LeftMouseButtonClick(&at);
	Check("click: a band may start", map.unknown_bool_11D0 && map.unknown_11D4.X == 120 && map.unknown_11D4.Y == 45
		&& map.unknown_11DC.X == 120 && map.unknown_11DC.Y == 45);

	// Any sidebar mode, an aimed superweapon or a building being placed:
	// nothing.
	Point2D const other{7, 8};
	auto refused = [&](char const * what) {
		map.unknown_bool_11D0 = false;
		map.LeftMouseButtonClick(&other);
		Check(what, !map.unknown_bool_11D0 && map.unknown_11D4.X == 120 && map.unknown_11DC.Y == 45);
	};
	map.RepairMode = true;
	refused("click: repair mode");
	map.RepairMode = false;
	map.SellMode = true;
	refused("click: sell mode");
	map.SellMode = false;
	map.PowerToggleMode = true;
	refused("click: power toggle mode");
	map.PowerToggleMode = false;
	map.CurrentSWTypeIndex = 0;
	refused("click: a superweapon aimed");
	map.CurrentSWTypeIndex = -1;
	map.CurrentBuildingType = reinterpret_cast<ObjectTypeClass *>(0x10); // compared, never read
	refused("click: a building being placed");
	map.CurrentBuildingType = nullptr;
	// The planning and beacon modes do not count.
	map.PlanningMode = true;
	map.PlaceBeaconMode = true;
	map.unknown_bool_11D0 = false;
	map.LeftMouseButtonClick(&other);
	Check("click: planning and beacon modes do not stop it", map.unknown_bool_11D0 && map.unknown_11D4.X == 7
		&& map.unknown_11DC.Y == 8);
	map.PlanningMode = false;
	map.PlaceBeaconMode = false;
	map.unknown_bool_11D0 = false;
}

void TestSave()
{
	DisplayClass & map = DisplayClass::Instance;
	ClearLayers();
	for (int i = 0; i < 5; ++i) {
		LayerArray[i].AddItem(Fake(0x1000u * static_cast<unsigned>(i + 1)));
	}
	MemStream stream;
	Check("save: 0", map.Save(&stream) == 0);
	Check("save: the five layers in order", stream.Words()
		== std::vector<unsigned>{1, 0x1000, 1, 0x2000, 1, 0x3000, 1, 0x4000, 1, 0x5000});
	// The second layer's count fails: that is the answer, nothing after.
	MemStream failing;
	failing.FailAt = 3;
	long const failed = map.Save(&failing);
	Check("save: stops at a failure", failed == E_FAIL_
		&& failing.Words() == std::vector<unsigned>{1, 0x1000} && failing.Calls == 3);
	// The last write fails: its failure is the answer.
	MemStream last;
	last.FailAt = 10;
	Check("save: the last layer fails", map.Save(&last) == E_FAIL_ && last.Words().size() == 9);
	ClearLayers();
}

void TestLoad()
{
	DisplayClass & map = DisplayClass::Instance;
	ClearLayers();
	{
		MemStream stream;
		for (unsigned count : {1u, 0u, 2u, 0u, 1u}) {
			stream.Put(count);
			for (unsigned i = 0; i < count; ++i) {
				stream.Put(0x100u + i);
			}
		}
		Check("load: 0", map.Load(&stream) == 0);
		Check("load: the five layers in order", LayerArray[0].Count == 1 && LayerArray[1].Count == 0
			&& LayerArray[2].Count == 2 && LayerArray[3].Count == 0 && LayerArray[4].Count == 1
			&& stream.Position == stream.Bytes.size());
		SwizzleManagerClass::Instance.Swizzles_Old.Clear();
		SwizzleManagerClass::Instance.Swizzles_New.Clear();
		ClearLayers();
	}
	{
		// The second layer's count read fails; the others still read (the
		// third reads what the second would have), and the last layer's
		// answer (0) is the answer: the failure is lost.
		MemStream stream;
		stream.Put(0);
		stream.Put(1);
		stream.Put(0x200);
		stream.Put(0);
		stream.Put(0);
		stream.FailAt = 2;
		Check("load: an early failure is lost", map.Load(&stream) == 0);
		Check("load: the layers after it read on", LayerArray[0].Count == 0 && LayerArray[1].Count == 0
			&& LayerArray[2].Count == 1 && LayerArray[3].Count == 0 && LayerArray[4].Count == 0);
		SwizzleManagerClass::Instance.Swizzles_Old.Clear();
		SwizzleManagerClass::Instance.Swizzles_New.Clear();
		ClearLayers();
	}
	{
		// The last layer's read fails: that is the answer.
		MemStream stream;
		for (int i = 0; i < 5; ++i) {
			stream.Put(0);
		}
		stream.FailAt = 5;
		Check("load: the last failure is the answer", map.Load(&stream) == E_FAIL_ && stream.Calls == 5);
		ClearLayers();
	}
}

void TestInitGUI()
{
	DisplayClass & map = DisplayClass::Instance;
	Check("InitGUI: no window", DisplayClass::InfoWindow == nullptr);
	map.InitGUI();
	Check("InitGUI: nothing to minimize", Platform_LastMinimizedWindow() == nullptr && DisplayClass::InfoWindow == nullptr);
	void * const window = reinterpret_cast<void *>(0x4321);
	DisplayClass::InfoWindow = window;
	map.InitGUI();
	Check("InitGUI: minimized and forgotten", Platform_LastMinimizedWindow() == window && DisplayClass::InfoWindow == nullptr);
}

} // namespace

int main()
{
	TestClick();
	TestSave();
	TestLoad();
	TestInitGUI();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
