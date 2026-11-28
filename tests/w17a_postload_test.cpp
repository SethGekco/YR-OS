// The game's state rebuilt after a saved game is read
// (ScenarioClass::Post_Load_Game) and the functions it calls that wave 17a
// converted: the cloak mask and ToTile=, the tile lookup by name, the
// terrain types' theater images, the radar set up again, the animated
// tiberium's palettes, the hotkey timers and the ring of last radar
// events (wave 17a, foundation pass). Expected values by hand from the
// disassembly.
//
// VERIFIES 0x685120
// VERIFIES 0x465450
// VERIFIES 0x544CE0
// VERIFIES 0x7236D0
// VERIFIES 0x71DCA0
// VERIFIES 0x655B20
// VERIFIES 0x4261D0
// VERIFIES 0x734210
// VERIFIES 0x660C50
// VERIFIES 0x660BB0
// VERIFIES 0x660BE0
#include "w10a_world.h"
#include "w15a_cellmap.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "astar/astarclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "game/fpscounter.h"
#include "graphics/shpstruct.h"
#include "ini/cciniclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "platform/time.h"
#include "platform/windowops.h"
#include "radar/radareventclass.h"
#include "techno/technoclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/tiberiumclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestFindIndex()
{
	IsometricTileTypeClass * const first = new IsometricTileTypeClass;
	IsometricTileTypeClass * const second = new IsometricTileTypeClass;
	std::strcpy(first->ID, "W17ACLR");
	std::strcpy(second->ID, "W17AROAD");
	int const base = IsometricTileTypeClass::Array.Count;
	IsometricTileTypeClass::Array.AddItem(first);
	IsometricTileTypeClass::Array.AddItem(second);
	Check("find: by name, without case", IsometricTileTypeClass::FindIndex("w17aroad") == base + 1);
	Check("find: the first", IsometricTileTypeClass::FindIndex("W17ACLR") == base);
	Check("find: none is 0xFFFF", IsometricTileTypeClass::FindIndex("W17ANONE") == 0xFFFF);
	Check("find: null is 0xFFFF", IsometricTileTypeClass::FindIndex(nullptr) == 0xFFFF);
	// Left listed for TestCloakAndToTile.
}

void TestCloakAndToTile()
{
	int const tiles = IsometricTileTypeClass::Array.Count; // W17ACLR and W17AROAD are the last two
	BuildingTypeClass * const generator = new BuildingTypeClass;
	BuildingTypeClass * const road = new BuildingTypeClass;
	BuildingTypeClass * const plain = new BuildingTypeClass;
	std::strcpy(generator->ID, "W17AGEN");
	std::strcpy(road->ID, "W17ABRDG");
	std::strcpy(plain->ID, "W17APLN");
	generator->CloakRadiusInCells = 5;
	road->CloakRadiusInCells = 0xF0; // -16 read signed: not the largest
	IsometricTileTypeClass * const kept = IsometricTileTypeClass::Array.Items[tiles - 2];
	plain->ToTile = kept;
	CCINIClass rules;
	rules.WriteString("W17ABRDG", "ToTile", "W17AROAD");
	rules.WriteString("W17APLN", "ToTile", "W17ANONE"); // no such tile: kept
	CCINIClass * const savedRules = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	DynamicVectorClass<BuildingTypeClass *> & types = BuildingTypeClass::Array;
	int const savedCount = types.Count;
	types.AddItem(generator);
	types.AddItem(road);
	types.AddItem(plain);
	// The old mask (4 x 4, two bytes a pixel) is deleted; the new block
	// may well be at its address.
	BuildingClass::CloakMask = new BSurface(4, 4);

	BuildingTypeClass::Init_Cloak_And_ToTile();
	BSurface * const mask = BuildingClass::CloakMask;
	Check("cloak: a new mask, the largest radius plus 16 square, a byte a pixel", mask != nullptr
		&& mask->GetWidth() == 21 && mask->GetHeight() == 21 && mask->GetBytesPerPixel() == 1);
	Check("ToTile: the named tile", road->ToTile == IsometricTileTypeClass::Array.Items[tiles - 1]);
	Check("ToTile: an unknown name keeps the old", plain->ToTile == kept);
	Check("ToTile: no key and no default keeps it (null)", generator->ToTile == nullptr);

	// No cloak generator: the mask stays.
	generator->CloakRadiusInCells = 0;
	road->CloakRadiusInCells = 0;
	BuildingTypeClass::Init_Cloak_And_ToTile();
	Check("cloak: no radius, the mask kept", BuildingClass::CloakMask == mask);
	delete BuildingClass::CloakMask;
	BuildingClass::CloakMask = nullptr;

	types.Count = savedCount;
	CCINIClass::INI_Rules = savedRules;
}

void TestTerrainInit()
{
	static TerrainTypeClass themed("W17ATRE");
	static TerrainTypeClass plain("W17ABLD");
	themed.Theater = true;
	plain.Theater = false;
	static SHPStruct old{};
	plain.Image = &old;
	// An image of its own: freed and forgotten first.
	themed.Image = static_cast<SHPStruct *>(::operator new(16));
	themed.ImageAllocated = true;
	unsigned char const bytes[8] = {0, 0, 4, 0, 4, 0, 1, 0};
	std::FILE * const file = std::fopen("W17ATRE.DES", "wb");
	Check("terrain: the image file can be written", file != nullptr);
	if (file != nullptr) {
		std::fwrite(bytes, 1, sizeof bytes, file);
		std::fclose(file);
	}
	TerrainTypeClass::Init(3); // desert: "DES"
	Check("terrain: the theater file read whole, not marked allocated", themed.Image != nullptr
		&& std::memcmp(themed.Image, bytes, sizeof bytes) == 0 && !themed.ImageAllocated);
	Check("terrain: a type without Theater skipped", plain.Image == &old);
	// No file for snow: null.
	TerrainTypeClass::Init(1);
	Check("terrain: no file, no image", themed.Image == nullptr && !themed.ImageAllocated);
	std::remove("W17ATRE.DES");
	// The destructor frees Image (see FIX TerrainImageNotFreed): the
	// static picture must not reach it.
	plain.Image = nullptr;
}

// The ring of last events and the hotkey timers.
void TestRingAndTimers()
{
	RadarEventClass::NoEventCell = CellStruct{0, 0};
	RadarEventClass::LastEventIndex = 3;
	RadarEventClass::LastEventCursor = 3;
	RadarEventClass::LastEventCells[3] = CellStruct{7, 8};
	RadarEventClass::ClearLastEvents();
	bool cleared = RadarEventClass::LastEventIndex == -1 && RadarEventClass::LastEventCursor == -1;
	for (CellStruct const & cell : RadarEventClass::LastEventCells) {
		cleared = cleared && cell.X == 0 && cell.Y == 0;
	}
	Check("ring: cleared", cleared);
	CellStruct got{5, 5};
	Check("ring: empty, the no-event cell", RadarEventClass::NewestEventCell(&got) == &got && got.X == 0
		&& got.Y == 0 && RadarEventClass::LastEventCursor == -1);
	got = CellStruct{5, 5};
	Check("ring: empty, back", RadarEventClass::PreviousEventCell(&got) == &got && got.X == 0 && got.Y == 0);

	// Three events: slots 0, 1, 2.
	RadarEventClass::NoteLastEventCell(CellStruct{10, 11});
	RadarEventClass::NoteLastEventCell(CellStruct{20, 21});
	RadarEventClass::NoteLastEventCell(CellStruct{30, 31});
	Check("ring: the newest at slot 2", RadarEventClass::LastEventIndex == 2 && RadarEventClass::LastEventCursor == 2);
	RadarEventClass::PreviousEventCell(&got);
	Check("ring: back one", got.X == 20 && RadarEventClass::LastEventCursor == 1);
	RadarEventClass::PreviousEventCell(&got);
	Check("ring: back two", got.X == 10 && RadarEventClass::LastEventCursor == 0);
	// Slot 7 (before 0) holds the no-event cell: the newest again.
	RadarEventClass::PreviousEventCell(&got);
	Check("ring: an empty slot behind, the newest", got.X == 30 && got.Y == 31 && RadarEventClass::LastEventCursor == 2);
	RadarEventClass::LastEventCursor = 0;
	RadarEventClass::NewestEventCell(&got);
	Check("ring: the newest, the cursor to it", got.X == 30 && RadarEventClass::LastEventCursor == 2);
	RadarEventClass::ClearLastEvents();

	TechnoClass::TeamSelectNumber = 4;
	TechnoClass::CheerFrame = 1234;
	unsigned const before = Platform_TimeGetTime();
	TechnoClass::Reset_Hotkey_Timers();
	unsigned const after = Platform_TimeGetTime();
	Check("timers: no team, the cheer frame -100", TechnoClass::TeamSelectNumber == -1 && TechnoClass::CheerFrame == -100);
	Check("timers: 1,601 ms before now", TechnoClass::TeamSelectTime + 1601u - before <= after - before
		&& TechnoClass::EventJumpTime + 1601u - before <= after - before);
}

// The radar after a load (on a map without cells).
void TestRadarInit()
{
	W15aMap::NoCells cells;
	RadarClass & radar = RadarClass::Instance;
	// The saved game's stale words: forgotten, not freed.
	radar.unknown_121C = reinterpret_cast<Surface *>(0x121C);
	radar.unknown_1220 = reinterpret_cast<Surface *>(0x1220);
	radar.unknown_123C = reinterpret_cast<unsigned char *>(0x123C);
	radar.unknown_1258 = reinterpret_cast<RadarClass::TrackTable *>(0x1258);
	radar.unknown_1274 = reinterpret_cast<unsigned char *>(0x1274);
	radar.unknown_14B0 = 3;
	radar.unknown_14B4 = 1;
	radar.unknown_14AC = 0;
	radar.IsAvailableNow = true;
	SessionClass::Instance.GameMode = 0;
	RulesClass::Instance->DetailMinFrameRateNormal = 17;
	Detail::MinFrameRate = 0;
	TechnoClass::Array.Count = 0;

	radar.Init_For_Load();
	Check("radar: the pictures forgotten", radar.unknown_121C == nullptr && radar.unknown_1220 == nullptr
		&& radar.unknown_123C == nullptr && radar.unknown_1274 == nullptr);
	RadarClass::TrackTable * const table = radar.unknown_1258;
	bool fresh = table != nullptr && table->BucketCount == 0x100 && table->BucketGrowthStep == 10
		&& table->Buckets != nullptr;
	for (int i = 0; fresh && i < 0x100; ++i) {
		fresh = table->Buckets[i].Count == 0 && table->Buckets[i].CapacityIncrement == 10;
	}
	Check("radar: a new track table", fresh);
	Check("radar: mode 3 set to 5, then the mode it was going to", radar.unknown_14B0 == 1 && radar.unknown_14AC == 4);
	Check("radar: the minimum frame rate", Detail::MinFrameRate == 17);

	// Another mode: nothing more.
	radar.unknown_14B0 = 2;
	radar.unknown_14AC = 1;
	Detail::MinFrameRate = 0;
	radar.Init_For_Load();
	Check("radar: mode 2 untouched", radar.unknown_14B0 == 2 && radar.unknown_14AC == 1 && Detail::MinFrameRate == 0);
	radar.FreePictures();
	radar.IsAvailableNow = false;
	radar.unknown_14B0 = 0;
	radar.unknown_14AC = 0;
}

// The animated tiberium's palettes (on the world's cells).
void TestTiberiumAnims(W10a::World & world)
{
	static OverlayTypeClass ore;
	ore.Tiberium = true;
	ore.ArrayIndex = OverlayTypeClass::Array.Count;
	OverlayTypeClass::Array.AddItem(&ore);
	static TiberiumClass tiberium;
	tiberium.Image = &ore;
	tiberium.NumImages = 1;
	tiberium.ArrayIndex = TiberiumClass::Array.Count;
	tiberium.Color = ColorScheme::Array.Count;
	TiberiumClass::Array.AddItem(&tiberium);
	static ColorScheme scheme;
	LightConvertClass * const palette = reinterpret_cast<LightConvertClass *>(0x30C0);
	scheme.LightConvert = palette;
	ColorScheme::Array.AddItem(&scheme);
	world.At(5, 5).OverlayTypeIndex = ore.ArrayIndex;

	static AnimTypeClass sparkle;
	sparkle.IsAnimatedTiberium = true;
	static AnimTypeClass smoke;
	AnimClass * const onOre = new AnimClass;
	onOre->Type = &sparkle;
	onOre->Location = CoordStruct{5 * 256 + 100, 5 * 256 + 30, 0};
	AnimClass * const bare = new AnimClass;
	bare->Type = &sparkle;
	bare->Location = CoordStruct{6 * 256, 5 * 256, 0};
	AnimClass * const other = new AnimClass;
	other->Type = &smoke;
	other->Location = onOre->Location;
	LightConvertClass * const before = reinterpret_cast<LightConvertClass *>(0x1111);
	for (AnimClass * anim : {onOre, bare, other}) {
		anim->LightConvert = before;
		AnimClass::Array.AddItem(anim);
	}
	AnimClass::Reset_Tiberium_LightConvert();
	Check("anims: on ore, the ore's palette", onOre->LightConvert == palette);
	Check("anims: no ore under it, kept", bare->LightConvert == before);
	Check("anims: not animated tiberium, kept", other->LightConvert == before);
	// Taken out again; the animations are left (their destructor would
	// take the map's state as it is now).
	AnimClass::Array.Count -= 3;
	world.At(5, 5).OverlayTypeIndex = -1;
	ColorScheme::Array.Count -= 1;
	scheme.LightConvert = nullptr; // the scheme's destructor deletes its palette
	TiberiumClass::Array.Count -= 1;
	OverlayTypeClass::Array.Count -= 1;
}

// The whole rebuild (on a map without cells).
int Invalidations = 0;
void * InvalidatedWindow = nullptr;
int InvalidateHandler(void * window, void const * rect, int erase)
{
	++Invalidations;
	InvalidatedWindow = window;
	return rect == nullptr && erase == 0 ? 1 : 0;
}

void TestPostLoadGame()
{
	W15aMap::NoCells cells;
	HouseClass * const player = new HouseClass();
	HouseClass::CurrentPlayer = player;
	ScenarioClass::Instance->Theater = 2;
	CCINIClass rules;
	CCINIClass::INI_Rules = &rules;
	// The timer at 0xB0EA80: started at frame 100 with 60 left, now 130.
	TechnoClass::Timer_B0EA80.StartTime = 100;
	TechnoClass::Timer_B0EA80.TimeLeft = 60;
	Unsorted::CurrentFrame = 130;
	MapClass::Instance.MapRect = RectangleStruct{0, 0, 6, 9};
	MapClass::Instance.Redraws = 0;
	MapClass::Instance.RedrawBitfield = 0;
	TechnoClass::TeamSelectNumber = 3;
	RadarEventClass::LastEventIndex = 1;
	TechnoClass::SidebarTabObjects[0] = reinterpret_cast<TechnoClass *>(0x10);
	Game::hWnd = reinterpret_cast<void *>(0x5550);
	Platform::InvalidateRectHandler = InvalidateHandler;

	ScenarioClass::Post_Load_Game();
	Check("post load: the timer's frames left counted from now", TechnoClass::Timer_B0EA80.StartTime == 130
		&& TechnoClass::Timer_B0EA80.TimeLeft == 30);
	Check("post load: the path finder sized for the map", AStarClass::MapCellDimension == 6 + 9 + 1);
	Check("post load: the player's radar to be checked", player->RecheckRadar);
	Check("post load: the sidebar redrawn", MapClass::Instance.RedrawBitfield == 2 && MapClass::Instance.Redraws >= 1);
	Check("post load: the window repainted", Invalidations == 1 && InvalidatedWindow == Game::hWnd);
	Check("post load: hotkeys, tab objects and the ring reset", TechnoClass::TeamSelectNumber == -1
		&& TechnoClass::SidebarTabObjects[0] == nullptr && RadarEventClass::LastEventIndex == -1);
	Check("post load: the radar's table made", RadarClass::Instance.unknown_1258 != nullptr);

	// A timer never started: as it is, started now.
	TechnoClass::Timer_B0EA80.StartTime = -1;
	TechnoClass::Timer_B0EA80.TimeLeft = 25;
	Unsorted::CurrentFrame = 140;
	ScenarioClass::Post_Load_Game();
	Check("post load: a timer never started", TechnoClass::Timer_B0EA80.StartTime == 140
		&& TechnoClass::Timer_B0EA80.TimeLeft == 25);
	// Run out: none left.
	TechnoClass::Timer_B0EA80.StartTime = 100;
	TechnoClass::Timer_B0EA80.TimeLeft = 40;
	Unsorted::CurrentFrame = 140;
	ScenarioClass::Post_Load_Game();
	Check("post load: a timer run out", TechnoClass::Timer_B0EA80.TimeLeft == 0);
	TiberiumClass::Init_After_Load(); // 0x7236D0: nothing at all

	RadarClass::Instance.FreePictures();
	Platform::InvalidateRectHandler = nullptr;
	Game::hWnd = nullptr;
	CCINIClass::INI_Rules = nullptr;
	HouseClass::CurrentPlayer = nullptr;
	MapClass::Instance.MapRect = RectangleStruct{0, 0, 4, 11};
}

} // namespace

int main()
{
	W10a::World world;
	TestFindIndex();
	TestCloakAndToTile();
	TestTerrainInit();
	TestRingAndTimers();
	TestRadarInit();
	TestTiberiumAnims(world);
	TestPostLoadGame();
	failures += W10a::failures;
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w17a_postload: all passed\n");
	return 0;
}
