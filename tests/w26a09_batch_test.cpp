// Wave 26a batch 09: the functions earlier batches skipped. Expected values
// by hand from the disassembly in each packet (re/packets/0x<addr>.md).
// VERIFIES 0x4F7850
// VERIFIES 0x538A20
// VERIFIES 0x538C40
// VERIFIES 0x538CC0
// VERIFIES 0x538D40
// VERIFIES 0x538E70
// VERIFIES 0x53EC00
// VERIFIES 0x543EB0
#include "fakes.h"
#include "w12a_typerules.h"

#include "convert/bytepalette.h"
#include "drawing/interpolate.h"
#include "house/houseclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "runtime/lowervectors.h"
#include "runtime/vectorclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/sessionipb.h"
#include "wol/wdt.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <type_traits>

// 0x543EB0: the exit routine of IsometricTileTypeClass::TileInserts runs the
// vector's destructor (0x543E70 builds it), so the static's type must have
// one that is not trivial.
static_assert(!std::is_trivially_destructible_v<DynamicVectorClass<IsometricTileTypeClass::TileInsertType *>>,
	"TileInserts needs its exit routine (0x543EB0)");

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestResetStartingSettings()
{
	HouseClass house;
	house.IQLevel = 5;
	house.TechLevel = 10;
	house.AltAllies = 0xFFu;
	house.StartingCredits = 10000;
	house.StartingEdge = 2;
	house.ResetStartingSettings();
	Check("0x4F7850 IQLevel 0", house.IQLevel == 0);
	Check("0x4F7850 TechLevel 1", house.TechLevel == 1);
	Check("0x4F7850 AltAllies 0", house.AltAllies == 0);
	Check("0x4F7850 StartingCredits 0", house.StartingCredits == 0);
	Check("0x4F7850 StartingEdge -1", house.StartingEdge == -1);
}

void TestDeleteTerritoryPtrs()
{
	// Flags 2 without 1: an array with its count word, destroyed but not
	// freed; the block (the count word) is answered.
	alignas(8) unsigned char storage[sizeof(int) * 2 + sizeof(rc_ptr<WDTTerritory>) * 2];
	int * const block = reinterpret_cast<int *>(storage + sizeof(int));
	*block = 2;
	auto * const items = reinterpret_cast<rc_ptr<WDTTerritory> *>(block + 1);
	new (&items[0]) rc_ptr<WDTTerritory>();
	new (&items[1]) rc_ptr<WDTTerritory>();
	void * const answer = Delete_Territory_Ptrs(items, 2);
	Check("0x538A20 array answers the block", answer == block);

	// Flags 1: one pointer destroyed and freed; the pointer is answered.
	void * const raw = ::operator new(sizeof(rc_ptr<WDTTerritory>));
	auto * const one = new (raw) rc_ptr<WDTTerritory>();
	Check("0x538A20 single answers the pointer", Delete_Territory_Ptrs(one, 1) == raw);
}

void TestBuildTable()
{
	static unsigned char palette[768];
	std::memset(palette, 255, sizeof(palette));
	palette[0] = palette[1] = palette[2] = 0;        // 0 black
	palette[3] = palette[4] = palette[5] = 200;      // 1 light grey
	palette[6] = palette[7] = palette[8] = 100;      // 2 grey
	unsigned char const * const saved = Interpolate::Palette;
	Interpolate::Palette = palette;
	Interpolate::TableStale = true;
	Interpolate::Build_Table_C();
	Check("0x538D40 stale cleared", !Interpolate::TableStale);
	Check("0x538D40 black with black", Interpolate::Table[0] == 0);
	// The mean of black and light grey (100) is grey.
	Check("0x538D40 mean 0,1", Interpolate::Table[0 * 256 + 1] == 2);
	Check("0x538D40 mean 1,0", Interpolate::Table[1 * 256 + 0] == 2);
	// The mean of black and white (127) is nearest grey (100).
	Check("0x538D40 mean 0,3", Interpolate::Table[0 * 256 + 3] == 2);
	// White with white: entries 3..255 are equal, the first wins.
	Check("0x538D40 first of equals", Interpolate::Table[200 * 256 + 200] == 3);
	// Grey with light grey (150): grey and light grey are 50 away each,
	// the first (light grey, index 1) wins.
	Check("0x538D40 tie to lower index", Interpolate::Table[1 * 256 + 2] == 1);
	Interpolate::Palette = saved;
}

void TestLoadSaveTable()
{
	char const * const name = "W26A09_TABLE.BIN";
	std::remove(name);
	for (int i = 0; i < 0x10000; ++i) {
		Interpolate::Table[i] = static_cast<unsigned char>(i * 7);
	}
	Interpolate::Save_Table(name);
	// Saved only when no such file exists: a second save leaves it alone.
	std::memset(Interpolate::Table, 0x55, 0x10000);
	Interpolate::Save_Table(name);
	std::memset(Interpolate::Table, 0, 0x10000);
	Interpolate::TableStale = true;
	Interpolate::Load_Table(name);
	Check("0x538C40 stale cleared", !Interpolate::TableStale);
	bool same = true;
	for (int i = 0; i < 0x10000; ++i) {
		same = same && Interpolate::Table[i] == static_cast<unsigned char>(i * 7);
	}
	Check("0x538CC0 first save kept, 0x538C40 read back", same);
	std::remove(name);
	// No file: nothing read, the stale flag left set.
	Interpolate::TableStale = true;
	Interpolate::Load_Table(name);
	Check("0x538C40 no file leaves stale", Interpolate::TableStale);
	Interpolate::TableStale = false;
}

void TestScalePaletteValue()
{
	BytePalette palette;
	palette[0] = ColorStruct{200, 100, 50};
	palette[1] = ColorStruct{255, 255, 255};
	palette[255] = ColorStruct{10, 20, 30};
	// Factor 0: every value 0, so every colour black.
	Interpolate::Scale_Palette_Value(palette, 0.0);
	bool black = true;
	for (int i = 0; i < 256; ++i) {
		black = black && palette[i].R == 0 && palette[i].G == 0 && palette[i].B == 0;
	}
	Check("0x538E70 factor 0 is black", black);
	// White doubled stays white (value clamped to 255).
	palette[1] = ColorStruct{255, 255, 255};
	Interpolate::Scale_Palette_Value(palette, 2.0);
	Check("0x538E70 white clamps", palette[1].R == 255 && palette[1].G == 255 && palette[1].B == 255);
}

void TestGetCursor()
{
	int const savedActive = SessionIpb::Active;
	int const savedMode = KeyStateMode;
	SessionIpb::CursorX = 123;
	SessionIpb::CursorY = 45;
	int x = -1;
	int y = -1;
	SessionIpb::Active = 0;
	KeyStateMode = 1;
	SessionIpb::Get_Cursor(&x, &y);
	Check("0x53EC00 not active leaves both", x == -1 && y == -1);
	SessionIpb::Active = 1;
	KeyStateMode = 0;
	SessionIpb::Get_Cursor(&x, &y);
	Check("0x53EC00 no mode leaves both", x == -1 && y == -1);
	KeyStateMode = 2;
	SessionIpb::Get_Cursor(&x, &y);
	Check("0x53EC00 active gives the cursor", x == 123 && y == 45);
	SessionIpb::Active = savedActive;
	KeyStateMode = savedMode;
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestResetStartingSettings();
	TestDeleteTerritoryPtrs();
	TestBuildTable();
	TestLoadSaveTable();
	TestScalePaletteValue();
	TestGetCursor();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
