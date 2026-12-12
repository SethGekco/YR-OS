#pragma once

// What the w20m generator tests share (not a game function): the world
// the game's path of MapSeedClass::InitMap (0x599650) needs now that it
// calls the real scenario reader (ScenarioClass::ReadScenarioINI,
// 0x686B20) in a skirmish (GameMode 5). The reader clears the scenario
// (Clear_Scenario: every object, every type, the map's cells and the
// tactical view deleted), reads the rules' countries, makes the houses
// (one lobby player, Neutral and Special), makes an empty map of the
// generator's size (RadarClass::CreateEmptyMap), gives the houses their
// start cells (StartingCells: an 8 x 8 block of track-passable ground for
// the player), draws the load screen, reads the rules again
// (RulesClass::Init) and stops at Prepare_Side_Mixfiles (no SIDEC*.MIX
// here: the reader answers false, which InitMap does not look at); then
// Finish_Start shows the sidebar. What stands in for the game's files:
//
// - the rules (CCINIClass::INI_Rules): [Countries] Americans, Neutral and
//   Special, [General] TeamDelays (AssignHandicap's timer) and 250
//   [OverlayTypes] (the rocks are 0xA8 .. 0xB1);
// - the countries made before the reader and kept out of the types' list
//   so Clear_Scenario leaves them - PrepareCountries, before each run;
//   Neutral and Special MultiplayPassive in the rules (as the game's say),
//   read by HouseTypeClass::LoadFromINI in ReadScenarioINI;
// - clear ground passable to every speed (the game's [Clear] section read
//   at startup) for StartingCells;
// - a theater of 3600 tile types of one cell each (Theater): water 20 ..
//   33, shore pieces 40 .. 81, cliffs 100 .. 139, green 200, rough 210,
//   sand 220, pavement 230, the LATs 3000 (green), 3020 (sand), 3040
//   (rough), 3060 (pave), waterfalls 3100 .. 3139, ramps 3200 .. 3219 and
//   the smooth ramps 3250 .. 3261, the slope pieces 3300, the paved roads
//   3400 and their ends 3500. Each tile's one picture gives the ground
//   (water, beach, rock, rough, road or clear) and, for the ramps, the
//   slope; the game's tiles are larger (a shore or cliff piece covers
//   several cells), so the maps are the generator's choices laid with
//   one-cell pieces, not the game's pictures;
// - a sidebar surface, a font and a 640 x 480 screen (the game's smallest)
//   for the load screen and the sidebar, a tool tip manager, the paused
//   audio levels. The screen must be the game's: the load screen
//   (LoadProgressManager::Draw, 0x552D60) puts the country's name at row
//   436 of a 640-wide screen and blends its backdrop (OwnerDraw::BlendRect,
//   0x621B80) unclipped, so a 400-row screen writes past the progress
//   surface's buffer into the heap (that broke the repeat runs here).
//
// Every run (Run) generates from the same settings and seed the same map;
// the snapshot holds every map cell's tile, sub-tile, level, slope,
// overlay and its data, ground and waypoint flag, the map's rectangles,
// the waypoints 0 .. 7, the houses' home cells and the generator's next
// draws.

#include "w20r_common.h"
#include "w13s_ddraw.h"

#include "audio/volumestruct.h"
#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "ground/groundtype.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "mapseed/mapseedclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "tactical/tacticalclass.h"
#include "ui/tooltipmanager.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace W20m {

using W10a::Check;
using W10a::CheckIs;

inline void Check(std::string const & what, bool ok)
{
	W10a::Check(what.c_str(), ok);
}

inline void CheckIs(std::string const & what, long long got, long long expected)
{
	W10a::CheckIs(what.c_str(), got, expected);
}

// The ground a tile's picture gives (an index into
// IsometricTileTypeClass::LandKinds: 9 water, 10 beach, 7 rock, 14
// rough, 11 road, 0 clear) and its slope.
inline int LandKindOf(int tile)
{
	if ((tile >= 20 && tile <= 33) || (tile >= 3100 && tile <= 3139)) {
		return 9;
	}
	if (tile >= 40 && tile <= 81) {
		return 10;
	}
	if (tile >= 100 && tile <= 139) {
		return 7;
	}
	if (tile == 210 || (tile >= 3040 && tile <= 3055)) {
		return 14;
	}
	if (tile == 230 || (tile >= 3060 && tile <= 3075) || (tile >= 3400 && tile <= 3599)) {
		return 11;
	}
	return 0;
}

inline int RampKindOf(int tile)
{
	if (tile >= 3200 && tile <= 3219) {
		return tile - 3200 + 1; // RampBase + slope - 1
	}
	if (tile >= 3250 && tile <= 3261) {
		return (tile - 3250) / 3 + 1; // RampSmooth: three a slope
	}
	return 0;
}

// The tile families the theater has; any other index is none of them.
inline bool KnownTile(int tile)
{
	return tile == 0xFFFF || tile == 0 || (tile >= 20 && tile <= 33) || (tile >= 40 && tile <= 81)
		|| (tile >= 100 && tile <= 139) || tile == 200 || tile == 210 || tile == 220 || tile == 230
		|| (tile >= 3000 && tile <= 3075) || (tile >= 3100 && tile <= 3139) || (tile >= 3200 && tile <= 3219)
		|| (tile >= 3250 && tile <= 3261) || (tile >= 3300 && tile <= 3599);
}

inline bool WaterTile(int tile)
{
	return tile >= 20 && tile <= 33;
}

struct Theater
{
	static constexpr int Count = 3600;
	static constexpr int Sets = 11;
	using T = IsometricTileTypeClass;

	W20r::TileSets Base; // water 20, shores 40, cliffs 100, green 200, its LAT 3000, waterfalls, ramps 3200
	int Saved[Sets];
	std::unique_ptr<W10a::TileFile[]> Files;
	std::unique_ptr<IsometricTileTypeClass[]> Types;
	std::vector<IsometricTileTypeClass *> Items;
	W10a::LentArray<IsometricTileTypeClass *> * Lent;

	static void Pointers(int * (&sets)[Sets])
	{
		int * const all[Sets] = {&T::RoughTile, &T::SandTile, &T::PaveTile, &T::ClearToRoughLat, &T::ClearToSandLat,
			&T::ClearToPaveLat, &T::ClearTile, &T::SlopeSetPieces, &T::PavedRoads, &T::PavedRoadEnds, &T::RampSmooth};
		for (int i = 0; i < Sets; ++i) {
			sets[i] = all[i];
		}
	}

	Theater() : Files(new W10a::TileFile[Count]), Types(new IsometricTileTypeClass[Count]()), Items(Count)
	{
		int * sets[Sets];
		Pointers(sets);
		int const values[Sets] = {210, 220, 230, 3040, 3020, 3060, 0, 3300, 3400, 3500, 3250};
		for (int i = 0; i < Sets; ++i) {
			Saved[i] = *sets[i];
			*sets[i] = values[i];
		}
		for (int i = 0; i < Count; ++i) {
			W10a::TileFile & file = Files[static_cast<std::size_t>(i)];
			file.Images[0].LandKind = static_cast<signed char>(LandKindOf(i));
			file.Images[0].RampKind = static_cast<signed char>(RampKindOf(i));
			IsometricTileTypeClass & type = Types[static_cast<std::size_t>(i)];
			type.ArrayIndex = i;
			type.VariantCount = 1; // no variants: itself
			type.NextVariant = nullptr;
			type.DemandLoad = false;
			type.CellsAcross = 1;
			type.CellsDown = 1;
			type.Image = file.AsImage();
			Items[static_cast<std::size_t>(i)] = &type;
		}
		Lent = new W10a::LentArray<IsometricTileTypeClass *>(IsometricTileTypeClass::Array, Items.data(), Count);
	}
	~Theater()
	{
		delete Lent;
		for (int i = 0; i < Count; ++i) {
			Types[static_cast<std::size_t>(i)].Image = nullptr;
		}
		int * sets[Sets];
		Pointers(sets);
		for (int i = 0; i < Sets; ++i) {
			*sets[i] = Saved[i];
		}
	}
};

// RMGMD.INI in the test's directory: three times of day, no trees or ore.
inline void WriteGeneratorRules()
{
	std::ofstream file("RMGMD.INI");
	file << "[General]\n"
		 << "RMGLevelLightSettings=0,5,10\n"
		 << "TemperateAmbientLight=80,90,100\n"
		 << "SnowAmbientLight=60,70,75\n"
		 << "TemperateAmbientRed=100,101,102\n"
		 << "TemperateAmbientGreen=110,111,112\n"
		 << "TemperateAmbientBlue=120,121,122\n"
		 << "SnowAmbientRed=1,2,3\n"
		 << "SnowAmbientGreen=4,5,6\n"
		 << "SnowAmbientBlue=7,8,9\n"
		 << "RMGVegetationMinimums=0,0,0\n"
		 << "RMGVegetationMaximums=0,0,0\n"
		 << "RMGMinimumTiberium=0\n"
		 << "RMGMaximumTiberium=0\n"
		 << "MaxTrees=0\n";
}

// The tests' game mode: MPGameModeClass's own slots.
struct Mode : MPGameModeClass
{
};

char const * const CountryNames[3] = {"Americans", "Neutral", "Special"};

// The countries as the reader is to find them: made when missing, all out
// of the types' list (Clear_Scenario deletes that list's types;
// RulesClass::Init deletes the countries and Read_File makes them again,
// listed, so this runs before every generation).
inline void PrepareCountries()
{
	for (char const * name : CountryNames) {
		int const index = HouseTypeClass::FindIndexOfName(name);
		HouseTypeClass * const type = index >= 0 ? HouseTypeClass::ArrayItems[index] : new HouseTypeClass(name);
		AbstractTypeClass * const abstract = type;
		int const listed = AbstractTypeClass::Array.FindItemIndex(abstract);
		if (listed >= 0) {
			AbstractTypeClass::Array.RemoveItem(listed);
		}
	}
}

// The game's state the reader and Finish_Start need (made once, kept: the
// reader deletes and makes the map, the view and the types itself).
struct Loader
{
	W10a::World World;
	Theater Tiles;
	std::vector<CellClass *> Table;
	CCINIClass RulesIni;
	Mode GameMode;
	ToolTipManager Tips;
	AudioLevelsTag Levels{};
	NodeNameType Player{};
	BSurface Sidebar;
	BitFont Font;
	// The primary surface the game always has (ScreenSurface::Primary):
	// the colour schemes' light tables are made over it (Theater::Init
	// remakes them), its pixel size read unchecked.
	BSurface Screen;
	// The DirectDraw object the game always has: the DSurface constructor
	// (0x4BA5A0) asks it for a surface unchecked (the radar's, made by
	// RadarClass 0x654650 from MapSeedClass::InitMap; FIX
	// DSurfaceNoDirectDraw guards a missing one). This one makes a
	// host-memory surface of the size asked, kept for the run (a surface
	// may outlive the loader).
	struct MakingDirectDraw : Platform::IDirectDraw
	{
		int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void *) override
		{
			*surface = new FakeDDSurface(static_cast<int>(desc->Width), static_cast<int>(desc->Height)); // never freed
			return Platform::DD_OK;
		}
	};
	MakingDirectDraw DirectDraw;
	Platform::IDirectDraw * SavedDirectDraw = nullptr;

	Loader() : Table(0x40000, nullptr), Sidebar(168, 400), Screen(640, 480)
	{
		DSurface::Primary = &Screen;
		SavedDirectDraw = Platform::DirectDraw;
		Platform::DirectDraw = &DirectDraw;
		MapClass & map = MapClass::Instance;
		// The cells on the heap (the reader's Clear_Scenario deletes them),
		// the path finder's arrays made by CreateEmptyMap.
		map.Cells.Items = Table.data();
		map.Cells.Capacity = 0x40000;
		map.LevelAndPassability = nullptr;
		map.LevelAndPassabilityStruct2pointer_70 = nullptr;
		TacticalClass::Instance = new TacticalClass; // deleted by Clear_Scenario
		CCINIClass::INI_Rules = &RulesIni;
		RulesIni.WriteString("Countries", "0", CountryNames[0]);
		RulesIni.WriteString("Countries", "1", CountryNames[1]);
		RulesIni.WriteString("Countries", "2", CountryNames[2]);
		RulesIni.WriteString("Neutral", "MultiplayPassive", "yes");
		RulesIni.WriteString("Special", "MultiplayPassive", "yes");
		RulesIni.WriteString("General", "TeamDelays", "100,200,300");
		RulesIni.WriteString("BuildingTypes", "0", "TECH01");
		RulesIni.WriteString("AI", "NeutralTechBuildings", "TECH01");
		// The colour schemes the game always has, from the rules' [Colors]
		// (hue, saturation, value): a scheme of one shade and one of 53 for
		// each, fourteen in all (AlliedLoad and SovietLoad the load
		// screen's, found by name; the game has more than 13, which
		// Theater::Init divides its progress by a thirteenth of: FIX
		// TheaterProgressStepZero guards fewer). HouseClass::SetColorFromScheme reads scheme 5 and
		// the house's scheme, its light table and palette unchecked (the
		// fixes HouseColorSchemeBound and HouseColorSchemeNull), the load
		// screen packs its side scheme's colour unchecked (FIX
		// LoadScreenSchemeNull). Made here as at startup (Read_Colors);
		// RulesClass::Init deletes them and reads them again each run.
		RulesIni.WriteString("Colors", "LightGrey", "0,0,200");
		RulesIni.WriteString("Colors", "Red", "0,255,200");
		RulesIni.WriteString("Colors", "Blue", "160,255,200");
		RulesIni.WriteString("Colors", "Green", "80,255,200");
		RulesIni.WriteString("Colors", "AlliedLoad", "150,200,220");
		RulesIni.WriteString("Colors", "SovietLoad", "0,220,200");
		RulesIni.WriteString("Colors", "Orange", "25,230,230");
		World.Rules.Read_Colors(&RulesIni);
		for (int i = 0; i < 250; ++i) {
			char key[8];
			char name[16];
			std::snprintf(key, sizeof key, "%d", i);
			std::snprintf(name, sizeof name, "OVL%03d", i);
			RulesIni.WriteString("OverlayTypes", key, name);
		}
		SessionClass::Instance.GameMode = 5; // a skirmish
		SessionClass::Instance.MPGameMode = &GameMode;
		ToolTipManager::GameInstance = &Tips;
		SessionClass::PausedLevels = &Levels;
		// One player in the lobby: the load screen reads the first node.
		Player.Country = 0;
		Player.Color = 0;
		NodeNameType::Array.AddItem(&Player);
		for (float & cost : GroundType::Array[0].Cost) {
			cost = 1.0f;
		}
		GroundType::Array[0].Buildable = true;
		DSurface::Sidebar = &Sidebar;
		DSurface::SidebarBounds = RectangleStruct{0, 0, 168, 125};
		BitFont::Instance = &Font;
		Drawing::RenderWidth = 640;
		Drawing::RenderHeight = 480;
	}
	~Loader()
	{
		if (DSurface::Primary == &Screen) {
			DSurface::Primary = nullptr;
		}
		if (Platform::DirectDraw == &DirectDraw) {
			Platform::DirectDraw = SavedDirectDraw;
		}
	}
	Loader(Loader const &) = delete;
	Loader & operator=(Loader const &) = delete;
};

// The generator's settings for a run (temperate, no resources, flat, no
// ore, trees or towns but as given), put back after.
struct Settings
{
	int Saved[16];
	WideChar Description;

	static int * Field(int i)
	{
		MapSeedClass & s = MapSeedClass::Instance;
		int * const fields[16] = {&s.Theater, &s.MapType, &s.Resources, &s.Ruggedness, &s.Time, &s.WaterAmount,
			&s.NumPlayers, &s.Tiberium, &s.TiberiumLayout, &s.Vegetation, &s.UrbanPresence, &s.Width, &s.Height,
			&s.Accessibility, &s.RegionSize, &s.Seed};
		return fields[i];
	}

	Settings(int mapType, int width, int height, int players, int water, int seed)
		: Description(MapSeedClass::Instance.DescriptionBuffer[0])
	{
		for (int i = 0; i < 16; ++i) {
			Saved[i] = *Field(i);
			*Field(i) = 0;
		}
		MapSeedClass & s = MapSeedClass::Instance;
		s.MapType = mapType;
		s.NumPlayers = players;
		s.Width = width;
		s.Height = height;
		s.WaterAmount = water;
		s.Seed = seed;
		s.DescriptionBuffer[0] = 1; // a description already: no string table
	}
	~Settings()
	{
		for (int i = 0; i < 16; ++i) {
			*Field(i) = Saved[i];
		}
		MapSeedClass::Instance.DescriptionBuffer[0] = Description;
	}
};

inline bool SameRect(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

struct Snapshot
{
	std::vector<int> Cells; // eight numbers a cell
	RectangleStruct MapRect{};
	RectangleStruct VisibleRect{};
	std::vector<CellStruct> Waypoints;
	std::vector<CellStruct> Homes;
	std::vector<int> Draws;

	bool operator==(Snapshot const & other) const
	{
		return Cells == other.Cells && SameRect(MapRect, other.MapRect) && SameRect(VisibleRect, other.VisibleRect)
			&& Waypoints == other.Waypoints && Homes == other.Homes && Draws == other.Draws;
	}
	int CellCount() const { return static_cast<int>(Cells.size() / 8); }
	int Tile(int i) const { return Cells[static_cast<std::size_t>(i) * 8]; }
};

inline Snapshot Take()
{
	Snapshot shot;
	for (CellClass * cell : W20r::WalkedCells()) {
		shot.Cells.push_back(cell->IsoTileTypeIndex);
		shot.Cells.push_back(static_cast<unsigned char>(cell->SubTileIndex));
		shot.Cells.push_back(cell->Level);
		shot.Cells.push_back(cell->SlopeIndex);
		shot.Cells.push_back(cell->OverlayTypeIndex);
		shot.Cells.push_back(cell->OverlayData);
		shot.Cells.push_back(static_cast<int>(cell->Land));
		shot.Cells.push_back((cell->Flags & 4) != 0 ? 1 : 0);
	}
	MapClass const & map = MapClass::Instance;
	shot.MapRect = map.MapRect;
	shot.VisibleRect = map.VisibleRect;
	ScenarioClass * const scenario = ScenarioClass::Instance;
	for (int i = 0; i < 8; ++i) {
		shot.Waypoints.push_back(scenario->Waypoints[i]);
		shot.Homes.push_back(scenario->HouseHomeCells[i]);
	}
	shot.Draws = W20r::NextDraws(8);
	return shot;
}

// One generation through the game's path, the snapshot after.
inline Snapshot Run(int mapType, int width, int height, int players, int water, int seed, int rugged = 0)
{
	PrepareCountries();
	Settings settings(mapType, width, height, players, water, seed);
	MapSeedClass::Instance.Ruggedness = rugged;
	ScenarioClass::Instance->unknown_3598 = 1; // the session's progress, not the screen's
	MapSeedClass::Instance.Generate(false, nullptr);
	return Take();
}

} // namespace W20m
