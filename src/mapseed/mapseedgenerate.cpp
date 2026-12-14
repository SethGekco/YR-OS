#include "mapseed/mapseedclass.h"

#include "abstracttype/abstracttypeclass.h"
#include "animtype/animtypeclass.h"
#include "astar/astarclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "file/ccfileclass.h"
#include "game/game.h"
#include "game/gameclear.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "ini/cciniclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "mapseed/mapregionclass.h"
#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"
#include "overlaytype/overlaytypeclass.h"
#include "platform/window.h"
#include "radar/radarclass.h"
#include "library/alpha4.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/randomizer.h"
#include "scenario/previewclass.h"
#include "scenario/scenarioclass.h"
#include "session/netsharelobby.h"
#include "session/sessionclass.h"
#include "smudge/smudgetypeclass.h"
#include "tactical/tacticalclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "text/stringtable.h"
#include "theater/theater.h"
#include "types/tiberiumclass.h"
#include "ui/progressscreenclass.h"
#include "unit/unitclass.h"

#include <algorithm>
#include <cstring>

// The random-map generator's top level (wave 20a): the generator's rules
// file, the map's preparation and the generation itself.

namespace {

// The [General] section name (0x82B134 points at 0x826278).
char const * const General = "General";

// An integer list read with a copy of the field as its default
// (INIClass::ReadIntegerList 0x475D70 over a copy, 0x4779E0) and assigned
// back (0x478720 and the counts; the TypeList's extra dword is copied too
// in the original).
void ReadList(CCINIClass * ini, char const * key, TypeList<int> & field)
{
	TypeList<int> const defaults(field);
	TypeList<int> list;
	field = *ini->ReadIntegerList(&list, General, key, defaults);
}

// A list of building types (comma separated, BuildingTypeClass::
// FindOrAllocate 0x4653C0, AddItem 0x5AD7D0); the field is kept (assigned
// a copy of itself) when the key is missing.
void ReadLamps(CCINIClass * ini, char const * key, DynamicVectorClass<BuildingTypeClass const *> & field)
{
	char value[0x80];
	if (ini->ReadString(General, key, "", value, sizeof value) == 0) { // 0x889F64; 0x528A10
		field = DynamicVectorClass<BuildingTypeClass const *>(field); // 0x5AD660, 0x5AC430
		return;
	}
	DynamicVectorClass<BuildingTypeClass const *> list; // 0x5AC400
	for (char * token = std::strtok(value, ","); token != nullptr && *token != '\0'; token = std::strtok(nullptr, ",")) { // 0x817F70
		BuildingTypeClass const * const type = BuildingTypeClass::FindOrAllocate(token);
		if (type != nullptr) {
			list.AddItem(type);
		}
	}
	field = DynamicVectorClass<BuildingTypeClass const *>(list);
}

} // namespace

// gamemd 0x5981F0 MapSeedClass::ReadGeneratorRules() (?)
void MapSeedClass::ReadGeneratorRules()
{
	CCFileClass file("RMGMD.INI"); // 0x82BDCC; 0x4739F0
	// operator new (0x58): 0x535AA0, +0x40 cleared, the CCINIClass vtable.
	CCINIClass * const ini = new CCINIClass();
	ini->Reset(); // 0x526B00
	ini->ReadCCFile(&file, false, false); // 0x4741F0
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 [URBAN] lists (Ares 0.2).
		Library::Gamma1::Read_Urban(ini);
	}
	RMGLevelLightSettings.Clear(); // slot 3, +0x188
	RMGVegetationMinimums.Clear(); // +0x284
	RMGVegetationMaximums.Clear(); // +0x2A0
	TemperateOrePatchLamps.Clear(); // +0x2C4
	SnowOrePatchLamps.Clear(); // +0x2E0
	TemperateAmbientLight.Clear(); // +0x1A4
	SnowAmbientLight.Clear(); // +0x1C0
	RMGMinimumTiberium = ini->ReadInteger(General, "RMGMinimumTiberium", RMGMinimumTiberium); // +0x2BC; 0x5276D0
	RMGMaximumTiberium = ini->ReadInteger(General, "RMGMaximumTiberium", RMGMaximumTiberium); // +0x2C0
	ReadList(ini, "RMGLevelLightSettings", RMGLevelLightSettings);
	ReadList(ini, "RMGVegetationMinimums", RMGVegetationMinimums);
	ReadList(ini, "RMGVegetationMaximums", RMGVegetationMaximums);
	ReadList(ini, "TemperateAmbientLight", TemperateAmbientLight);
	ReadList(ini, "SnowAmbientLight", SnowAmbientLight);
	ReadList(ini, "TemperateAmbientRed", TemperateAmbientRed); // +0x1DC
	ReadList(ini, "TemperateAmbientGreen", TemperateAmbientGreen); // +0x1F8
	ReadList(ini, "TemperateAmbientBlue", TemperateAmbientBlue); // +0x214
	ReadList(ini, "SnowAmbientRed", SnowAmbientRed); // +0x230
	ReadList(ini, "SnowAmbientGreen", SnowAmbientGreen); // +0x24C
	ReadList(ini, "SnowAmbientBlue", SnowAmbientBlue); // +0x268
	MaxTrees = ini->ReadInteger(General, "MaxTrees", MaxTrees); // +0x2FC
	ReadLamps(ini, "TemperateOrePatchLamps", TemperateOrePatchLamps);
	ReadLamps(ini, "SnowOrePatchLamps", SnowOrePatchLamps);
	if constexpr (Library::Points) {
		// LIBRARY Alpha4 PlaceUrbanAreas (1.07): the library's keys.
		Library::Alpha4::Read_Generator_Rules(ini);
	}
	delete ini; // slot 0, flag 1
	file.Close(); // 0x473CE0; the file's destructor 0x535A70 at the end
}

bool (*RMG::IdleCallBack)() = &Game::CallBack_False; // 0x82AF14 (initialized data: 0x48D1D0)

namespace {

// The breath the generator takes between its steps (0x82AF14 when set).
void Breathe()
{
	if (RMG::IdleCallBack != nullptr) {
		RMG::IdleCallBack();
	}
}

// The progress shown at each stage: on the progress screen (as player 0)
// while the scenario's unknown_3598 (its low byte) is clear, else the
// session's progress packet value.
void Progress(int session, double percent)
{
	if ((ScenarioClass::Instance->unknown_3598 & 0xFF) == 0) { // 0xA8B230; +0x3598, a byte compare
		ProgressScreenClass::Instance.SetPlayerProgress(0, percent, -1, -1); // 0xAC4F58; 0x643C50
	} else {
		SessionClass::Instance.SetProgress(session); // 0xA8B238; 0x69AE90
	}
}

// The preview's redraw the generator does after a stage when it runs for
// the dialog: the generator object's preview made again (MapSeedClass::
// Instance's, 0xABE154, whatever `this` is), the dialog repainted, and in a
// world domination game (session mode 4, unknown_0C 3) the preview sent.
void Redraw(bool preview, void * dialog)
{
	if (!preview) {
		return;
	}
	MapSeedClass::Instance.Preview->GeneratePreviewImage(); // 0x641140
	Platform::Send_Message(dialog, 0x0F, 0, 0); // WM_PAINT; SendMessageA 0x7E14A4
	if (SessionClass::Instance.GameMode == 4 && SessionClass::Instance.unknown_0C == 3) { // 0xA8B238, 0xA8B244
		NetShare::Send_Preview(MapSeedClass::Instance.Preview); // 0x5E7EB0
	}
}

// Every cell's attributes worked out again (CellClass::RecalcAttributes
// with -1, 0x47D2B0, over the map's cell walk).
void RecalcCells()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		cell->RecalcAttributes(-1);
	}
}

// The map's size in cells by players (two to eight) for a map a third of
// the screen or less, and for the largest (0x7ED634 and 0x7ED650 across,
// 0x7ED66C and 0x7ED688 down).
int const SmallAcross[7] = {70, 70, 70, 80, 90, 100, 100};
int const LargeAcross[7] = {80, 80, 80, 90, 100, 110, 120};
int const SmallDown[7] = {70, 70, 70, 80, 90, 100, 100};
int const LargeDown[7] = {80, 80, 80, 90, 100, 110, 120};

// The executable's data from 0x7ED5B4 to 0x7ED724: the four tables (words
// 32 to 59, one after the other) and what lies around them (pointers and
// doubles), which a NumPlayers outside 2 to 8 reads as sizes.
unsigned const SizeImage[92] = {
	0x00588CC0, 0x0040B120, 0x00805828, 0x0058AB30, 0x0058A110, 0x0058A6E0, 0x0058A7B0, 0x0058A7E0,
	0x0058A820, 0x00588FB0, 0x00805858, 0x0058AB80, 0x0058A260, 0x0058A8F0, 0x0058A9F0, 0x0058AA20,
	0x0058AA60, 0x00589030, 0x00000000, 0x00000000, 0x404E0000, 0xA2529D39, 0x3F91DF46, 0x00000000,
	0x404E0000, 0xA2529D39, 0x3F91DF46, 0x00000000, 0x404E0000, 0xA2529D39, 0x3F91DF46, 0x3E800000,
	0x00000046, 0x00000046, 0x00000046, 0x00000050, 0x0000005A, 0x00000064, 0x00000064, 0x00000050,
	0x00000050, 0x00000050, 0x0000005A, 0x00000064, 0x0000006E, 0x00000078, 0x00000046, 0x00000046,
	0x00000046, 0x00000050, 0x0000005A, 0x00000064, 0x00000064, 0x00000050, 0x00000050, 0x00000050,
	0x0000005A, 0x00000064, 0x0000006E, 0x00000078, 0x00000000, 0x00000000, 0x40040000, 0x33333333,
	0x3FC33333, 0x00000000, 0x3FF80000, 0x000000C8, 0x00000008, 0x00000032, 0x00000064, 0x00000005,
	0x00000005, 0x00000000, 0x40140000, 0x00000000, 0x402E0000, 0x00000002, 0x00000002, 0x00000002,
	0x00000002, 0x00000002, 0x00000002, 0x00000002, 0x00000002, 0x0000012C, 0x00000003, 0x00000005,
	0x00000000, 0x00000000, 0x00000064, 0xCCCCCCCD,
};

// Table `table` (0 SmallAcross, 1 LargeAcross, 2 SmallDown, 3 LargeDown)
// at `row` as the executable reads it, unchecked: 0x7ED634 + (table * 7 +
// row) * 4.
int SizeEntry(int table, int row)
{
	long long const word = 32 + table * 7 + static_cast<long long>(row);
	if (word >= 0 && word < 92) {
		return static_cast<int>(SizeImage[word]);
	}
	// Modelling: farther from the tables than the words held here the
	// executable reads on through its image (or faults outside it); 0 here.
	return 0;
}

// An entry of one of the generator's lighting lists, read unchecked as in
// the executable (FIX MapSeedLightingEntry: 0 outside the list).
int Entry(DynamicVectorClass<int> const & list, int index)
{
	if constexpr (Fixes::Enabled) {
		if (index < 0 || index >= list.Count || list.Items == nullptr) {
			return 0; // FIX MapSeedLightingEntry (noted at InitMap)
		}
	}
	return list.Items[index];
}

} // namespace

// gamemd 0x599650 MapSeedClass::InitMap(bool) (?)
void MapSeedClass::InitMap(bool preview)
{
	// FIX MapSeedLightingEntry: the executable reads the lighting lists'
	// Items[Time] unchecked (through null for a list RMGMD.INI did not
	// fill, past the end for a Time outside it: a fault or garbage); this
	// reads 0 then.
	MapClass & map = MapClass::Instance; // 0x87F7E8
	ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230, read again at each use
	// The share of the screen the map takes (a third of Width and of
	// Height, as floats: 0x7ED968).
	float across = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(Width), static_cast<double>(0.33333334f))); // +0x64
	float const downShare = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(Height), static_cast<double>(0.33333334f))); // +0x68
	// The row of the size tables for NumPlayers (2 .. 8), read unchecked:
	// other counts read around the tables (SizeEntry).
	int const row = NumPlayers - 2; // +0x50
	int smallAcross = SizeEntry(0, row); // 0x7ED634
	int largeAcross = SizeEntry(1, row); // 0x7ED650
	int smallDown = SizeEntry(2, row);   // 0x7ED66C
	int largeDown = SizeEntry(3, row);   // 0x7ED688
	if constexpr (Fixes::Enabled) {
		// FIX MapSeedPlayersRow: the executable reads the size tables at
		// NumPlayers - 2 unchecked, so a count outside 2 to 8 (a mission
		// file's NumPlayers, which LoadMission does not clamp) takes the
		// neighbouring table or the data around them (pointers, doubles)
		// as the map's size; this reads the row of the nearest count.
		int const held = std::clamp(row, 0, 6);
		smallAcross = SmallAcross[held];
		largeAcross = LargeAcross[held];
		smallDown = SmallDown[held];
		largeDown = LargeDown[held];
	}
	ReadGeneratorRules(); // 0x5981F0
	// On MapType 0 .. 2 at most 1.2 (across stored as a float, down kept in
	// the FPU as the double).
	double down = downShare;
	if (MapType != 3 && MapType != 4) { // +0x3C
		across = across < 1.2 ? across : FPU::Chop_To_Float(1.2); // 0x7E5190
		down = downShare < 1.2 ? downShare : 1.2;
	}
	double const acrossShare = across;
	unknown_180 = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(smallAcross), FPU::Chop_Subtract(1.0, acrossShare)), // 0x7E2AC8
		FPU::Chop_Multiply(static_cast<double>(largeAcross), acrossShare))); // +0x180; 0x7C5F00
	unknown_184 = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(smallDown), FPU::Chop_Subtract(1.0, down)),
		FPU::Chop_Multiply(static_cast<double>(largeDown), down))); // +0x184
	int const size[4] = {0, 0, unknown_180 + 4, unknown_184 + 12};
	int const local[4] = {2, 5, unknown_180, unknown_184};
	RectangleStruct const sizeRect{size[0], size[1], size[2], size[3]};
	RectangleStruct const localRect{local[0], local[1], local[2], local[3]};
	Level = 4; // +0x30C
	// The map's keys (a CCINIClass on the stack: its constructor in line,
	// then Clear).
	CCINIClass ini;
	ini.Clear(nullptr, nullptr); // 0x5257C0
	Level = 4;
	ini.WriteString("Map", "Theater", ::Theater::Array[Theater].ID); // 0x81FFF0, 0x818658; 0x7E1B78 + Theater * 0x70; 0x528660
	ini.Write4Integers("Map", "Size", size); // 0x820178; 0x527C10
	ini.Write4Integers("Map", "LocalSize", local); // 0x820164
	ini.WriteInteger("Map", "Level", Level, 0); // 0x81B0D4; 0x5275C0
	ini.WriteString(HouseTypeClass::ArrayItems[0]->ID, "TechLevel", "0"); // 0xA83C9C, +0x24; 0x824E40, 0x82BFAC
	ini.WriteString("Basic", "Player", HouseTypeClass::ArrayItems[0]->ID); // 0x82BF9C, 0x82BFA4
	DynamicVectorClass<int> const & ambient = Theater == 0 ? TemperateAmbientLight : SnowAmbientLight; // +0x1A4, +0x1C0
	double const light = FPU::Chop_Multiply(static_cast<double>(Entry(ambient, Time)), 0.01); // +0x48; 0x7E3808
	ini.WriteDouble("Lighting", "Ambient", light); // 0x82BF88, 0x82BF94; 0x5285B0
	ini.WriteDouble("Lighting", "RedTint", 1.0);
	ini.WriteDouble("Lighting", "GreenTint", 1.0);
	ini.WriteDouble("Lighting", "BlueTint", 1.0);
	ini.WriteDouble("Lighting", "Ground", 0.0); // 0x81DB84
	ini.WriteDouble("Lighting", "Level", static_cast<double>(Entry(RMGLevelLightSettings, Time) / 100)); // +0x188
	ini.WriteDouble("Lighting", "IonAmbient", light);
	ini.WriteDouble("Lighting", "IonRed", 0.3);
	ini.WriteDouble("Lighting", "IonGreen", 0.4);
	ini.WriteDouble("Lighting", "IonBlue", 0.75);
	ini.WriteDouble("Lighting", "IonGround", 0.0);
	ini.WriteDouble("Lighting", "IonLevel", 0.0);
	if ((scenario->unknown_3598 & 0xFF) == 0) { // +0x3598, a byte compare
		ProgressScreenClass::Instance.SetPlayerProgress(0, 1.0, -1, -1); // 0xAC4F58; 0x643C50
	}
	Breathe();
	TiberiumClass::FreeAllSpreadLogic(); // 0x722390
	TiberiumClass::FreeAllGrowthLogic(); // 0x722E50
	if (!preview) {
		// The game's path: the scenario read from the keys written.
		++Unsorted::ScenarioInit; // 0xA8E7AC
		ScenarioClass::Instance->SetFileName(""); // 0x889F64 (empty); 0x686700
		if (Unsorted::ArmageddonMode) { // 0xA8ED6B
			ScenarioClass::Clear_Scenario(); // 0x6851F0
		}
		ScenarioClass::ReadScenarioINI(ini, true); // 0x686B20
		ScenarioClass::Finish_Start(); // 0x684C30
		// Waypoint 700 at the map's middle ((W / 2 + H / 2) + 1, W / 2 + H / 2),
		// the home waypoint at it too, its cell flagged (4) and the view
		// centred on it.
		short const middle = static_cast<short>(map.MapRect.Height / 2 + map.MapRect.Width / 2); // +0xF8, +0xF4
		ScenarioClass::Instance->SetWaypoint(700, CellStruct{static_cast<short>(middle + 1), middle}); // 0x68BF50
		CellStruct waypoint;
		ScenarioClass::Instance->GetWaypointCoords(&waypoint, 700); // 0x68BCC0
		ScenarioClass::Instance->SetWaypoint(ScenarioClass::Instance->HomeCell, waypoint); // +0x20C
		ScenarioClass::Instance->GetWaypointCoords(&waypoint, ScenarioClass::Instance->HomeCell);
		map.GetCellAt(waypoint)->Flags |= 4; // 0x5657A0; +0x140
		CoordStruct coords;
		RadarClass::Instance.CenterView(ScenarioClass::Instance->GetWaypointCoords3D(&coords, ScenarioClass::Instance->HomeCell)); // 0x68BD00, 0x653F70
	} else {
		// The dialog's path: the world set up by hand.
		ScenarioClass::Instance->Set_Defaults(); // 0x683610
		if (Preview == nullptr) { // +0x17C
			Preview = new PreviewClass(); // operator new(4), 0x6406E0
		}
		Progress(0x65, 2.0);
		// Whether the map changes size (or theater, or players) from the
		// settings last generated with (LastSettings, +0x178).
		int const theater = Theater;
		int lastTheater = ScenarioClass::Instance->Theater; // +0x1258
		bool changed = true;
		if (LastSettings != nullptr) {
			lastTheater = LastSettings->Theater;
			if (LastSettings->Width == Width && LastSettings->Height == Height && lastTheater == theater
				&& LastSettings->NumPlayers == NumPlayers) {
				changed = false;
			}
		}
		Breathe();
		bool const fresh = LastSettings == nullptr || theater != lastTheater || changed;
		if (fresh) {
			// Every object cleared, the tile types kept out of the types'
			// list meanwhile (AbstractType 18) and put back after.
			for (int i = AbstractTypeClass::Array.Count - 1; i >= 0; --i) { // 0xA8E978
				if (AbstractTypeClass::Array.Items[i]->What_Am_I() == AbstractType::IsotileType) { // 0xA8E96C; interface slot 3
					AbstractTypeClass::Array.RemoveItem(i); // in line
				}
			}
			Breathe();
			Game::Clear_All_Objects(); // 0x534450
			Breathe();
			for (int i = 0; i < IsometricTileTypeClass::Array.Count; ++i) { // 0xA8ED38
				AbstractTypeClass::Array.AddItem(IsometricTileTypeClass::Array.Items[i]); // 0xA8ED2C; in line
			}
		}
		Progress(0x68, 5.0);
		Breathe();
		if (changed) {
			// A new empty map of the new size and a new tactical view.
			map.MouseInitClear(); // 0x5BDF50
			RadarClass::Instance.RadarClass::CreateEmptyMap(sizeRect, true, 0, true); // 0x653F50
			RadarClass::Instance.RadarClass::SetVisibleRect(localRect); // 0x654490
			if (TacticalClass::Instance != nullptr) { // 0x887324
				delete TacticalClass::Instance; // slot 8, flag 1
			}
			TacticalClass::Instance = new TacticalClass(); // 0xE18 bytes; 0x6D1C20
			Drawing::ClearDirtyAreas(); // 0x6DA980
		}
		Progress(0x6D, 10.0);
		// The objects gone, the last first (each destructor takes its object
		// out of the list; a null entry would never leave, the original
		// loops there for ever).
		while (UnitClass::Array.Count > 0) { // 0x8B4118
			if (UnitClass * const unit = UnitClass::Array.Items[UnitClass::Array.Count - 1]) { // 0x8B410C
				delete unit; // slot 8, flag 1
			}
		}
		while (InfantryClass::Array.Count > 0) { // 0xA83DF8
			if (InfantryClass * const soldier = InfantryClass::Array.Items[InfantryClass::Array.Count - 1]) { // 0xA83DEC
				delete soldier;
			}
		}
		while (BuildingClass::Array.Count > 0) { // 0xA8EB50
			if (BuildingClass * const building = BuildingClass::Array.Items[BuildingClass::Array.Count - 1]) { // 0xA8EB44
				delete building;
			}
		}
		while (TerrainClass::Array.Count > 0) { // 0xA8E998
			if (TerrainClass * const terrain = TerrainClass::Array.Items[TerrainClass::Array.Count - 1]) { // 0xA8E98C
				delete terrain;
			}
		}
		Breathe();
		// Every cell flat clear ground at level 4 without overlay.
		map.CellIteratorReset(); // 0x578350
		for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
			cell->SlopeIndex = 0;          // +0x11C
			cell->Level = 4;               // +0x11B
			cell->IsoTileTypeIndex = 0;    // +0x38
			cell->SubTileIndex = 0;        // +0x11A
			cell->OverlayTypeIndex = -1;   // +0x44
			cell->OverlayData = 0;         // +0x11E
		}
		Breathe();
		Progress(0x72, 15.0);
		map.RebuildZoneConnections(); // 0x56D6E0
		map.Update_Pathfinding_1();   // 0x56C510
		map.RebuildAllSubzones();     // 0x581F50
		Progress(0x77, 20.0);
		Breathe();
		// Waypoint 700 at the map's middle and waypoint 699 at it, its cell
		// flagged (4), the view centred on it.
		ScenarioClass::Instance->ClearWaypoints(); // 0x68BD60
		short const middle = static_cast<short>(map.MapRect.Height / 2 + map.MapRect.Width / 2); // +0xF8, +0xF4
		ScenarioClass::Instance->SetWaypoint(700, CellStruct{static_cast<short>(middle + 1), middle}); // 0x68BF50
		CellStruct waypoint;
		ScenarioClass::Instance->GetWaypointCoords(&waypoint, 700); // 0x68BCC0
		ScenarioClass::Instance->SetWaypoint(699, waypoint);
		ScenarioClass::Instance->GetWaypointCoords(&waypoint, 699);
		map.GetCellAt(waypoint)->Flags |= 4; // 0x5657A0; +0x140
		CoordStruct coords;
		RadarClass::Instance.CenterView(ScenarioClass::Instance->GetWaypointCoords3D(&coords, 699)); // 0x68BD00, 0x653F70
		Progress(0x7C, 25.0);
		Breathe();
		++Unsorted::ScenarioInit; // 0xA8E7AC
		if (theater != ScenarioClass::Instance->Theater) {
			::Theater::Init(theater); // 0x5349C0
			ScenarioClass::Instance->Theater = theater;
		}
		Progress(0x81, 30.0);
		Breathe();
		if (fresh) {
			RulesClass::Instance->Init(CCINIClass::INI_Rules); // 0x8871E0, 0x887048; 0x6686C0
			ScenarioClass::Instance->ReadGlobalVariableNames(*CCINIClass::INI_Rules); // 0x689880
		}
		Progress(0x86, 35.0);
		Breathe();
		if (fresh) {
			// A house of every country (when there are none), read from the
			// keys written; the theater's types.
			if (HouseClass::ArrayCount == 0) { // 0xA80238
				for (int i = 0; i < HouseTypeClass::ArrayCount; ++i) { // 0xA83CA8
					HouseClass * const house = new HouseClass(HouseTypeClass::ArrayItems[i]); // 0x160B8 bytes; 0x4F54A0
					house->Read_INI(ini); // 0x500B40
				}
			}
			Breathe();
			int const now = ScenarioClass::Instance->Theater;
			TerrainTypeClass::Init(now); // 0x71DCA0
			if (ScenarioClass::Instance->Theater != ::Theater::LastTheater) { // 0x822CF8
				IsometricTileTypeClass::LoadTiles(ScenarioClass::Instance->Theater, true); // 0x545150
			} else {
				IsometricTileTypeClass::ClearUseCounts(); // 0x547110
			}
			OverlayTypeClass::Init(ScenarioClass::Instance->Theater); // 0x5FE620
			Breathe();
			Breathe();
			Breathe();
			BuildingTypeClass::Init(ScenarioClass::Instance->Theater); // 0x45E970
			Breathe();
			AnimTypeClass::Init(ScenarioClass::Instance->Theater); // 0x427940
			Breathe();
			SmudgeTypeClass::LoadFromIniList(ScenarioClass::Instance->Theater); // 0x6B5490
			Breathe();
			IsometricTileTypeClass::LoadMapTiles(false, true); // 0x546DA0
		}
		::Theater::LastTheater = ScenarioClass::Instance->Theater;
	}
	--Unsorted::ScenarioInit;
	Progress(0x8B, 40.0);
	Breathe();
	// A fresh grid, each map cell's record carrying its position, and
	// every cell at Level.
	if (RMG::Cells != nullptr) { // 0xABED10
		RMG::DeleteGrid(RMG::Cells); // 0x7C8B3D
	}
	RMG::Cells = RMG::NewGrid(); // operator new(Dim * Dim * 0x50), each record constructed in line
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		RMG::Cells[cell->MapCoords.Y * AStarClass::MapCellDimension + cell->MapCoords.X].Coords = cell->MapCoords; // 0x89C2DC
		cell->Level = static_cast<char>(Level); // +0x30C
	}
	Progress(0x90, 45.0);
	Breathe();
	// No regions (the records are left as the grid made them).
	MapRegionClass::NextIndex = 0; // 0xABED14
	for (int i = MapRegionClass::Array.Count - 1; i >= 0; --i) { // 0xABDFA0
		if (MapRegionClass * const region = MapRegionClass::Array.Items[i]) { // 0xABDF94
			delete region; // the destructor in line, then operator delete
		}
	}
	unknown_304 = 0;
	unknown_308 = 0;
	unknown_bool_310 = FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())), 2.3283064370807974e-10) < 0.25; // 0x65C780, 0x7ED898, 0x7ED630
	RadarClass::Instance.FreePictures(); // 0x655A90
	RadarClass::Instance.RadarClass::SetVisibleRect(localRect); // 0x654490
	RadarClass::Instance.NewTrackTable(); // 0x6558D0
	RadarClass::Instance.sub_654650();
	// The scenario's lighting from the lists at Time.
	ScenarioClass * const lit = ScenarioClass::Instance;
	lit->AmbientOriginal = Entry(ambient, Time); // +0x3528
	lit->NormalLighting.Level = Entry(RMGLevelLightSettings, Time); // +0x3544
	lit->NormalLighting.Tint.Red = Entry(Theater == 0 ? TemperateAmbientRed : SnowAmbientRed, Time); // +0x3534; +0x1E0, +0x234
	lit->NormalLighting.Tint.Green = Entry(Theater == 0 ? TemperateAmbientGreen : SnowAmbientGreen, Time); // +0x3538; +0x1FC, +0x250
	lit->NormalLighting.Tint.Blue = Entry(Theater == 0 ? TemperateAmbientBlue : SnowAmbientBlue, Time); // +0x353C; +0x218, +0x26C
	Progress(0x95, 50.0);
	if (DescriptionBuffer[0] == 0) { // wcslen 0x7CA405
		WideChar const * const text = StringTable::LoadString("TXT_RANDOM_MAP_DESCRIPTION", nullptr, // 0x82BA2C
			"D:\\ra2mdpost\\MapGen.cpp", 0x1A5A); // 0x82BA48; 0x734E60
		// wcscpy (0x7CA489) in the original, unbounded; the copy stops at
		// 127 here, as LoadDescription's.
		int i = 0;
		for (; i < 0x7F && text[i] != 0; ++i) {
			DescriptionBuffer[i] = text[i];
		}
		DescriptionBuffer[i] = 0;
	}
	// The INI's destructor (0x5256F0) at the end of the scope.
}

// gamemd 0x59A6C0 MapSeedClass::SeedWater() (?)
void MapSeedClass::SeedWater()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		cell->IsoTileTypeIndex = IsometricTileTypeClass::WaterSet; // +0x38; 0xAA0738
	}
	switch (MapType) { // +0x3C
	case 0:
		WaterLayout0(); // 0x59AD10
		break;
	case 1:
		WaterLayout1(); // 0x59AFA0
		break;
	case 2:
		WaterLayout2(); // 0x59B200
		break;
	default:
		break;
	}
	// A water cell whose four sides (facings 0, 2, 4, 6) are clear becomes
	// clear ground (tile 0).
	map.CellIteratorReset();
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
		if (cell->IsoTileTypeIndex != IsometricTileTypeClass::WaterSet) {
			continue;
		}
		bool clear = true;
		for (int facing = 0; facing < 8; facing += 2) {
			if (!cell->GetNeighbourCell(static_cast<FacingType>(facing))->Tile_Is_Blank()) { // 0x481810, 0x486380
				clear = false;
			}
		}
		if (clear) {
			cell->IsoTileTypeIndex = 0;
		}
	}
	RMG::BuildShores(map, 0, false); // 0x57A0C0
	MapRegionClass::DeleteAll(); // in line (the vector's RemoveItem too)
	// The clear sides of each shore cell turn green.
	map.CellIteratorReset();
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
		if (!cell->Tile_Is_Shore()) { // 0x4865B0
			continue;
		}
		for (int facing = 0; facing < 8; facing += 2) {
			CellClass * const near = cell->GetNeighbourCell(static_cast<FacingType>(facing));
			if (near->Tile_Is_Blank()) {
				near->IsoTileTypeIndex = IsometricTileTypeClass::GreenTile; // 0xAA0E18
			}
		}
	}
}

// gamemd 0x59C580 MapSeedClass::SeedWaterBodies() (?)
void MapSeedClass::SeedWaterBodies()
{
	++unknown_308; // +0x308
	if ((MapType == 3 || MapType == 4) && WaterAmount > 20) { // +0x3C, +0x4C
		for (int tries = 0; tries < 10; ++tries) {
			CellStruct at{0, 0};
			if (SeedSea(&at, 0.0, false)) { // 0x59D510 (the heading's two words pushed as 0)
				++unknown_308;
				break;
			}
		}
	}
	for (int tries = 0; tries < 10; ++tries) {
		CellStruct at{0, 0};
		if (SeedLake(&at)) { // 0x59C920
			++unknown_308;
			break;
		}
	}
}

// The water layouts, GrowLand, SeedSea and SeedLake are in
// src/mapseed/rmgwater.cpp.

// gamemd 0x598960 MapSeedClass::Generate(bool, HWND) (?)
void MapSeedClass::Generate(bool preview, void * dialog)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	Breathe();
	// The generator's draws from Seed (a Randomizer made on the stack,
	// 0x65C6D0, its 0xFD words copied to 0xABE890) and its deviates reset
	// (no spare, the uniform source 0x598000: six words to 0xABDFB8).
	MapSeedRandomizer = Randomizer(static_cast<unsigned>(Seed)); // +0x74
	MapSeedGaussian = GaussianRandom{false, 0.0, &MapSeed_Uniform};
	Breathe();
	bool const screen = (ScenarioClass::Instance->unknown_3598 & 0xFF) == 0; // 0xA8B230; +0x3598, a byte compare
	if (screen) {
		ProgressScreenClass & progress = ProgressScreenClass::Instance; // 0xAC4F58
		progress.Start(100.0, 1, dialog); // 0x642A60
		progress.LoadShape("PROGBAR2.SHP", nullptr, 0); // 0x82BF18; 0x642C20
		progress.SetLayout(-1, -1, nullptr, 0, 1); // 0x642C80
		progress.Draw(-1, -1); // 0x643AE0
		if (void * const bar = Platform::Get_Dialog_Item(dialog, 0x638)) { // GetDlgItem 0x7E14A8
			Platform::Show_Window(bar, 5); // SW_SHOW; ShowWindow 0x7E1498
		}
	}
	Breathe();
	Debug::Log("RMG: Init random map\n"); // 0x82BF00; 0x4068E0
	InitMap(preview); // 0x599650
	Breathe();
	++Unsorted::ScenarioInit; // 0xA8E7AC
	Redraw(preview, dialog);
	Breathe();
	ReadGeneratorRules(); // 0x5981F0
	Debug::Log("RMG: Seeding water\n"); // 0x82BEEC
	if (MapType == 3 || MapType == 4) { // +0x3C
		if (WaterAmount != 0) { // +0x4C
			SeedWaterBodies(); // 0x59C580
		}
	} else {
		SeedWater(); // 0x59A6C0
	}
	RMG::VaryWater(); // 0x59C630
	Progress(0x9A, 55.0);
	Breathe();
	Redraw(preview, dialog);
	Breathe();
	Progress(0x9F, 60.0);
	Breathe();
	Redraw(preview, dialog);
	Breathe();
	Debug::Log("RMG: Init regions\n"); // 0x82BED8
	MapRegionClass::DeleteAll(); // in line (0x5AC290 for each region)
	RMG::GrowWetRegions(); // 0x58CF90
	// Each wet region spread (4 steps, one more over 8000 cells and one
	// more off MapType 3 and 4) and flooded.
	for (int i = 0; i < MapRegionClass::Array.Count; ++i) { // 0xABDFA0
		MapRegionClass * const region = MapRegionClass::Array.Items[i]; // 0xABDF94
		if (!region->Wet) { // +0x14
			continue;
		}
		bool const water = MapType == 3 || MapType == 4;
		region->Spread((region->NumValidCells > 8000 ? 1 : 0) + 4 + (water ? 0 : 1)); // +0x0C; 0x58E740
		region->Flood(); // 0x58E9B0
	}
	RMG::GrowAllRegions(false); // 0x58D010
	Progress(0xA4, 65.0);
	Breathe();
	Debug::Log("RMG: Making regions\n"); // 0x82BEC0
	if (MapType == 4 || MapType == 3) {
		MapRegionClass::SplitAll(); // 0x58EBC0
		RMG::ConnectRegions(); // 0x58EF10
		RMG::FixCliffCorners(); // 0x5A19E0
		RMG::BuildCliffs(map, 0, -1); // 0x578E60
		RMG::VaryCliffs(); // 0x5A17F0
	}
	Progress(0xA9, 70.0);
	Breathe();
	Redraw(preview, dialog);
	Breathe();
	RMG::SpreadGreen(); // 0x59B740
	Debug::Log("RMG: Recalculating cell attributes\n"); // 0x82BE9C
	RecalcCells();
	Breathe();
	Progress(0xAE, 75.0);
	Debug::Log("RMG: Creating starting points\n"); // 0x82BE7C
	do {
		while (!RMG::CreateStarts()) { // 0x594B50
		}
	} while (!ClearStartAreas()); // 0x5A1FB0
	Debug::Log("RMG: Adding tech buildings\n"); // 0x82BE60
	if (MapType != 0) {
		PlaceTechBuildings(); // 0x5A95B0
	}
	Breathe();
	Debug::Log("RMG: Creating tiberium\n"); // 0x82BE48
	CreateTiberium(); // 0x5A23A0
	Breathe();
	MapRegionClass::DeleteAll(); // in line
	Debug::Log("RMG: Recalculating cell attributes\n");
	RecalcCells();
	Progress(0xB3, 80.0);
	Breathe();
	Redraw(preview, dialog);
	Breathe();
	Progress(0xB8, 85.0);
	if constexpr (Library::Points) {
		// LIBRARY Alpha4 PlaceUrbanAreas (1.07): Tiberian Sun's urban
		// areas at this empty step.
		// Gamma1 'Place Urban Areas' (0.1): the same, on any map type.
		if (Library::Alpha4::Place_Urban_Areas(MapType) || Library::Gamma1::Place_Urban_Areas()) { // +0x3C
			CreateTowns(); // 0x5A5020
		}
	}
	Breathe();
	Redraw(preview, dialog);
	Breathe();
	Debug::Log("RMG: Recalculating cell attributes\n");
	RecalcCells();
	Breathe();
	Debug::Log("RMG: Creating hills\n"); // 0x82BE30
	CreateHills(); // 0x5A35F0
	Progress(0xBD, 90.0);
	Breathe();
	Redraw(preview, dialog);
	Breathe();
	Debug::Log("RMG: Creating LATs, rocks etc\n"); // 0x82BE10
	if (Theater == 0) { // +0x38
		SetPatchChances(); // 0x5A38C0
		CreateTemperateLATs(); // 0x5A3AE0
	} else {
		// Off temperate ground: rocks 0.005 and green 0.001 everywhere.
		map.CellIteratorReset(); // 0x578350
		for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
			RMGCellDataStruct & record = RMG::Cells[cell->MapCoords.Y * AStarClass::MapCellDimension + cell->MapCoords.X];
			record.unknown_28 = 0.005; // 0x7ED7F0
			record.unknown_20 = 0.001; // 0x7ED7F8
		}
		CreateRockPatches(); // 0x5A4280
	}
	Breathe();
	Progress(0xC2, 95.0);
	Breathe();
	Redraw(preview, dialog);
	--Unsorted::ScenarioInit;
	Breathe();
	Debug::Log("RMG: Recalculating cell attributes\n");
	RecalcCells();
	Breathe();
	TiberiumClass::InitAllGrowthLogic(); // 0x722D00
	TiberiumClass::InitAllSpreadLogic(); // 0x722240
	Debug::Log("RMG: Cleanup\n"); // 0x82BE00
	unknown_304 = 0; // +0x304
	unknown_308 = 0; // +0x308
	if (RMG::Cells != nullptr) {
		RMG::DeleteGrid(RMG::Cells); // 0x7C8B3D
		RMG::Cells = nullptr;
	}
	MapRegionClass::DeleteAll(); // in line (no grid now, so only the regions)
	map.Overpass(true); // 0x568BB0
	Debug::Log("RMG: Compute Radar Image\n"); // 0x82BDE4
	RadarClass::Instance.RadarClass::SetVisibleRect(map.VisibleRect); // 0x87F8E4; 0x654490
	RadarClass::Instance.sub_654650();
	Progress(0xC7, 100.0);
	Debug::Log("RMG: Done\n"); // 0x82BDD8
	if (screen) {
		if (void * const bar = Platform::Get_Dialog_Item(dialog, 0x638)) {
			Platform::Show_Window(bar, 0); // SW_HIDE
		}
		Progress(0x63, 0.0);
		ProgressScreenClass::Instance.ClearWindow(); // 0x643E70
	}
}
