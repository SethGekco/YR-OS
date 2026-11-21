// RadarClass::RadarClass (wave 19b, upper range): the radar layer built.
// Expected values by hand from the constructor's stores (0x652960 in the
// disassembly): 1 at +0x148C, -1 at +0x14D4, the system clock at +0x1500
// with 0 at +0x1508, 500 at +0x1270 (the queued pixels' growth), and a
// track table of 256 buckets growing by 10 with the hash at 0x6558B0;
// every other field it stores is 0 (the vectors empty, growing by 10).
// The one map object is built by it too, through the layers above
// (MouseClass::Instance): its state is read first thing in main.
// VERIFIES 0x652960
#include "map/mouseclass.h"
#include "radar/radarclass.h"
#include "runtime/systemtimer.h"

#include <cstdio>
#include <memory>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool FreshTable(RadarClass::TrackTable const * table)
{
	if (table == nullptr || table->Buckets == nullptr || table->BucketCount != 256 || table->BucketGrowthStep != 10
		|| table->BucketHashFunction != &RadarClass::TrackHash) {
		return false;
	}
	for (int i = 0; i < table->BucketCount; ++i) {
		if (table->Buckets[i].Count != 0 || table->Buckets[i].CapacityIncrement != 10) {
			return false;
		}
	}
	return true;
}

void FreeTable(RadarClass & radar)
{
	if (radar.unknown_1258 != nullptr) {
		delete[] radar.unknown_1258->Buckets;
		delete radar.unknown_1258;
		radar.unknown_1258 = nullptr;
	}
}

bool ZeroRect(RectangleStruct const & rect)
{
	return rect.X == 0 && rect.Y == 0 && rect.Width == 0 && rect.Height == 0;
}

void TestTheMapObject()
{
	// Nothing has run on the map object yet: what it holds is what the
	// constructors gave it at start-up.
	RadarClass & radar = RadarClass::Instance;
	unsigned const now = SystemTimer::GetTime();
	Check("map: the radar's word at +0x148C", radar.unknown_int_148C == 1);
	Check("map: no voice", radar.unknown_int_14D4 == -1);
	Check("map: the step timer started at start-up", radar.unknown_timer_1500.StartTime != -1
		&& static_cast<unsigned>(radar.unknown_timer_1500.StartTime) <= now && radar.unknown_timer_1500.TimeLeft == 0);
	Check("map: a fresh track table", FreshTable(radar.unknown_1258));
	Check("map: queued pixels grow by 500", radar.unknown_points_125C.CapacityIncrement == 500
		&& radar.unknown_points_125C.Count == 0);
	Check("map: the same object", &radar == static_cast<RadarClass *>(&MouseClass::Instance));
}

void TestConstructed()
{
	unsigned const before = SystemTimer::GetTime();
	std::unique_ptr<RadarClass> owned(new RadarClass);
	unsigned const after = SystemTimer::GetTime();
	RadarClass & radar = *owned;

	Check("word at +0x148C", radar.unknown_int_148C == 1);
	Check("no voice", radar.unknown_int_14D4 == -1);
	Check("step timer started now", static_cast<unsigned>(radar.unknown_timer_1500.StartTime) >= before
		&& static_cast<unsigned>(radar.unknown_timer_1500.StartTime) <= after);
	Check("step timer: nothing left", radar.unknown_timer_1500.TimeLeft == 0);
	Check("track table", FreshTable(radar.unknown_1258));
	Check("queued pixels: empty, growing by 500", radar.unknown_points_125C.Count == 0
		&& radar.unknown_points_125C.Items == nullptr && radar.unknown_points_125C.CapacityIncrement == 500);
	Check("queued cells: empty, growing by 10", radar.unknown_cells_1224.Count == 0
		&& radar.unknown_cells_1224.Items == nullptr && radar.unknown_cells_1224.CapacityIncrement == 10);
	bool foundations = true;
	for (auto const & pixels : radar.FoundationTypePixels) {
		foundations = foundations && pixels.Count == 0 && pixels.Items == nullptr && pixels.CapacityIncrement == 10;
	}
	Check("foundation pixels: 22 empty vectors growing by 10", foundations);
	Check("edges and sizes 0", radar.unknown_11E8 == 0 && radar.unknown_11EC == 0 && radar.unknown_11F0 == 0
		&& radar.unknown_11F4 == 0 && radar.unknown_11F8 == 0 && radar.unknown_11FC == 0
		&& radar.unknown_1200 == 0 && radar.unknown_1204 == 0);
	Check("rectangles 0", ZeroRect(radar.unknown_rect_120C) && ZeroRect(radar.unknown_rect_149C)
		&& ZeroRect(radar.unknown_rect_14DC));
	Check("no surfaces or buffers", radar.unknown_121C == nullptr && radar.unknown_1220 == nullptr
		&& radar.unknown_123C == nullptr && radar.unknown_1274 == nullptr);
	Check("scale and coordinates 0", radar.RadarSizeFactor == 0.0f && radar.unknown_1490 == 0
		&& radar.unknown_1494 == 0 && radar.unknown_1498 == 0 && radar.unknown_1240 == 0 && radar.unknown_1244 == 0);
	Check("modes and flags 0", radar.unknown_14AC == 0 && radar.unknown_14B0 == 0 && radar.unknown_14B4 == 0
		&& !radar.unknown_bool_14BC && !radar.unknown_bool_14BD && !radar.IsAvailableNow
		&& !radar.unknown_bool_14D9 && !radar.unknown_bool_14DA && radar.unknown_14FC == 0);
	FreeTable(radar);
}

} // namespace

int main()
{
	TestTheMapObject();
	TestConstructed();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
