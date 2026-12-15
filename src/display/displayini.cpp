// The map of a scenario file: DisplayClass's LoadFromINI (wave 19g). See
// display/displayclass.h.
#include "display/displayclass.h"

#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "overlaytype/overlaytypeclass.h"
#include "platform/stricmp.h"
#include "radar/radarclass.h"
#include "runtime/bufferstraw.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "smudge/smudgetypeclass.h"
#include "tactical/tacticalclass.h"
#include "terraintype/terraintypeclass.h"
#include "theater/theater.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"

#include <cstdlib>

bool DisplayClass::unknown_A8ED5D = false; // 0xA8ED5D

namespace {

// Loading progress and the game's idle work, as each step ends.
void Progress(int percent)
{
	SessionClass::Instance.SetProgress(percent); // 0xA8B238; 0x69AE90
	Game::CallBack();                            // 0x48D080
}

// The cell a [CellTags] key names: X = n % 128 and Y = n / 128 for the
// older formats, X = n % 1000 and Y = n / 1000 from format 4 on (C
// division both ways; the original's signed remainder and its shifted
// quotient for 128).
CellStruct TagCell(int number)
{
	if (ScenarioClass::NewINIFormat >= 4) { // 0xA8ED7C
		return CellStruct{static_cast<short>(number % 1000), static_cast<short>(number / 1000)};
	}
	return CellStruct{static_cast<short>(number % 128), static_cast<short>(number / 128)};
}

} // namespace

// gamemd 0x4ACE70 DisplayClass::LoadFromINI(CCINIClass &)
void DisplayClass::LoadFromINI(CCINIClass & ini)
{
	ini.Reset(); // 0x526B00

	// The map's size; the cell vector and the cells.
	int const sizeDefault[4] = {1, 1, 50, 50};
	int sizeRead[4];
	ini.Read4Integers(sizeRead, "Map", "Size", sizeDefault); // 0x527CC0; 0x81FFF0, 0x820178
	RectangleStruct const size{sizeRead[0], sizeRead[1], sizeRead[2], sizeRead[3]};
	InitCells(); // slot 24
	RadarClass::Instance.CreateEmptyMap(size, true, 0, true); // slot 28: RadarClass's, 0x653F50

	// Every cell a tile and the level.
	int const level = ini.ReadInteger("Map", "Level", 0); // 0x5276D0; 0x81B0D4
	int count = 0;
	int base = IsometricTileTypeClass::ClearTile; // 0xAA10B0
	char fill[0x20];
	ini.ReadString("Map", "Fill", "Clear", fill, sizeof fill); // 0x528A10; 0x820170, 0x81DC1C
	if (Platform_Stricmp(fill, "Water") == 0) { // 0x7C8D20; 0x81BAE8
		count = 3;
		base = IsometricTileTypeClass::WaterSet; // 0xAA0738
	}
	CellIteratorReset(); // 0x578350
	for (CellClass * cell = CellIteratorNext(); cell != nullptr; cell = CellIteratorNext()) { // 0x578290
		cell->IsoTileTypeIndex = ScenarioClass::Instance->Random.RandomRanged(0, count) + base; // 0xA8B230, +0x218; 0x65C7E0; +0x38
		cell->Level = static_cast<char>(cell->Level + level); // +0x11B, a byte add
		cell->SubTileIndex = 0;                               // +0x11A
	}

	// The theater.
	ScenarioClass::Instance->Theater = ini.ReadTheater("Map", "Theater", 0); // 0x475870; 0x818658; +0x1258
	GScreenInit(ScenarioClass::Instance->Theater); // slot 6, 0x4F42B0
	Progress(0x3F);

	// The theater's types. The scenario's UniqueID is taken before the
	// terrain types and put back 10,000 on after the tiles (quirk kept:
	// whatever those two counted is dropped).
	int const uniqueId = ScenarioClass::Instance->UniqueID; // +0x214
	TerrainTypeClass::Init(ScenarioClass::Instance->Theater); // 0x71DCA0
	if (ScenarioClass::Instance->Theater != Theater::LastTheater) { // 0x822CF8
		IsometricTileTypeClass::LoadTiles(ScenarioClass::Instance->Theater, true); // 0x545150
	} else {
		IsometricTileTypeClass::ClearUseCounts(); // 0x547110
	}
	ScenarioClass::Instance->UniqueID = uniqueId + 10000;
	OverlayTypeClass::Init(ScenarioClass::Instance->Theater);          // 0x5FE620
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): the veinhole monster's picture.
		Library::Delta4::Veinhole_Theater(ScenarioClass::Instance->Theater);
	}
	BuildingTypeClass::Init(ScenarioClass::Instance->Theater);         // 0x45E970
	AnimTypeClass::Init(ScenarioClass::Instance->Theater);             // 0x427940
	SmudgeTypeClass::LoadFromIniList(ScenarioClass::Instance->Theater); // 0x6B5490
	Progress(0x41);

	// The waypoints; the home waypoint made when the file has none.
	ScenarioClass::Instance->ReadWaypoints(ini); // 0x68BDC0
	if (!ScenarioClass::Instance->IsDefinedWaypoint(ScenarioClass::Instance->HomeCell)) { // 0x68BD80; +0x20C
		// (W + H) / 2 toward zero (the original's cdq, sub, sar).
		short const middle = static_cast<short>((MapRect.Width + MapRect.Height) / 2); // +0xF4, +0xF8
		ScenarioClass::Instance->SetWaypoint(ScenarioClass::Instance->HomeCell, CellStruct{middle, middle}); // 0x68BF50
	}
	int const home = ScenarioClass::Instance->GlobalVariables[0].Value // +0x1CB0
		? ScenarioClass::Instance->AltHomeCell                         // +0x210
		: ScenarioClass::Instance->HomeCell;                           // +0x20C
	CellStruct cell{};
	ScenarioClass::Instance->GetWaypointCoords(&cell, home); // 0x68BCC0
	ScenarioClass::Instance->View4 = cell;                             // +0x349A
	ScenarioClass::Instance->View3 = ScenarioClass::Instance->View4;   // +0x3496
	ScenarioClass::Instance->View2 = ScenarioClass::Instance->View3;   // +0x3492
	ScenarioClass::Instance->View1 = ScenarioClass::Instance->View2;   // +0x348E
	CoordStruct const centre{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
	// The original calls through the view's pointer unchecked (0x887324).
	bool view = true;
	if constexpr (Fixes::Enabled) {
		// FIX DisplayIniNoView: the executable calls through a null view pointer (0x887324) and faults; this moves nothing without a view.
		view = TacticalClass::Instance != nullptr;
	}
	if (view) {
		TacticalClass::Instance->SetTacticalPosition(&centre); // 0x6D6070
	}

	// The tags of the cells.
	int const tags = ini.GetKeyCount("CellTags"); // 0x526960; 0x81FFE4
	for (int i = 0; i < tags; ++i) {
		char const * const key = ini.GetKeyName("CellTags", i); // 0x526CC0
		char name[0x80];
		TagTypeClass * const type = ini.ReadString("CellTags", key, "", name, sizeof name) != 0 // 0x889F64
			? TagTypeClass::FindOrAllocate(name) // 0x6E6310
			: nullptr;
		CellStruct const where = TagCell(std::atoi(key)); // 0x7C9BFD
		if (type == nullptr || GetCellAt(where)->AttachedTag != nullptr) { // 0x5657A0; +0x3C
			continue;
		}
		TagClass * const tag = TagClass::GetInstance(type); // 0x6E52A0
		if (tag == nullptr) {
			continue;
		}
		tag->SetDefaultCoords(where);      // 0x6E5560
		GetCellAt(where)->ReplaceTag(tag); // 0x485250
		// Quirk kept: ReplaceTag has put the cell's position into the list
		// already; it goes in a second time (in line; the answer not looked
		// at).
		CellClass::TaggedCells.AddItem(where); // +0x115C
	}
	Progress(0x43);

	// The packed tiles, each through a 640 x 400 two-byte scratch surface
	// (Surface's constructor 0x4AEC60, the Buffer 0x43AD00; not filled).
	// Lock and Unlock are in line in the original: the block's address
	// once, locked again around each straw.
	{
		BSurface scratch(640, 400);
		int const room = scratch.Height * scratch.GetBytesPerPixel() * scratch.Width;
		void * const block = scratch.Lock(0, 0);
		using Reader = bool (MapClass::*)(Straw *);
		static Reader const readers[5] = {&MapClass::Read_IsoMapPack, &MapClass::Read_IsoMapPack2,
			&MapClass::Read_IsoMapPack3, &MapClass::Read_IsoMapPack4, &MapClass::Read_IsoMapPack5}; // 0x56B5A0 .. 0x56BAC0
		static char const * const sections[5] = {"IsoMapPack", "IsoMapPack2", "IsoMapPack3", "IsoMapPack4",
			"IsoMapPack5"}; // the table at 0x7E6028
		for (int pack = 0; pack < 5; ++pack) {
			int const length = ini.ReadUUBlock(sections[pack], block, room); // 0x526FB0
			if (length > 0) {
				void * const data = scratch.Lock(0, 0);
				{
					BufferStraw packed(data, length); // in line
					(MapClass::Instance.*readers[pack])(&packed); // on 0x87F7E8; the answer not looked at
				}
				scratch.Unlock();
			}
		}
		scratch.Unlock();
		// The surface's Buffer goes (0x43AE50).
	}
	Progress(0x44);

	// The tile files the map needs.
	IsometricTileTypeClass::LoadMapTiles(Unsorted::ArmageddonMode || unknown_A8ED5D, // 0xA8ED6B, 0xA8ED5D
		ScenarioClass::Instance->IsRandom); // 0x546DA0; +0x34BD
	Progress(0x45);

	// The playable area.
	int const localDefault[4] = {MapRect.X, MapRect.Y, MapRect.Width, MapRect.Height}; // +0xEC
	int localRead[4];
	ini.Read4Integers(localRead, "Map", "LocalSize", localDefault); // 0x820164
	VisibleRect = RectangleStruct{localRead[0], localRead[1], localRead[2], localRead[3]}; // +0xFC
	RadarClass::Instance.SetVisibleRect(VisibleRect); // 0x654490 on 0x87F7E8, a direct call
	MapClass::Instance.LowestCellLevel();              // 0x588990
	Theater::LastTheater = ScenarioClass::Instance->Theater;
}
