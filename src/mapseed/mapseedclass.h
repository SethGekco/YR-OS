#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"
#include "ui/loadoptionsclass.h"

class BuildingTypeClass;
class CellClass;
class PreviewClass;

// The random-map generator's dialog (YRpp MapSeedClass, a LoadOptionsClass;
// vtable 0x7ED8E4): the generator's sixteen settings, saved to and loaded
// from ".SED" files ([RandomMap], the keys named below), and the
// description shown with them.
class MapSeedClass : public LoadOptionsClass
{
public:
	// LoadOptionsClass's construction; then the settings' defaults (map
	// type 1, resources 1, time 1, two players, seed -1, the rest 0), the
	// "SED" extension (0x82BA60), Description pointing at DescriptionBuffer
	// (emptied) and, when the string table is loaded, the description text
	// copied in (LoadDescription's body, inlined).
	MapSeedClass();

	// (?) What tells the generator's own object's constructor apart (not
	// in the original, which has two constructors of one class).
	enum class GeneratorTag
	{
		Generator,
	};

	// (?) The constructor of the generator's object (0x595740, what
	// Instance is built with): MapSeedClass() (0x595680), then the fields
	// YRpp lists after the description (the original object is 0x318
	// bytes; the dialog's own copies, 0x5961D2, are plain 0x178-byte
	// MapSeedClass objects): no settings snapshot nor preview, empty
	// lists, RMGMinimumTiberium 2500, RMGMaximumTiberium 5500, MaxTrees
	// 500, unknown_bool_300 true, Level 4. The lists and fields exist in
	// every object here (the plain ones never read them).
	explicit MapSeedClass(GeneratorTag);

	// Slot 0: LoadOptionsClass's destructor (0x558790, called), nothing of
	// its own for a plain object; the generator's object (made by the
	// GeneratorTag constructor) also does 0x5958E0's work: the regions
	// deleted, the grid freed, LastSettings and Preview deleted.
	~MapSeedClass() override;

	// Slot 1 (+0x04): reads the settings back from the file `name`:
	// [RandomMap] Description into DescriptionBuffer (at most 0x80 units,
	// TXT_RANDOM_MAP_DESCRIPTION's text when missing) and each setting
	// (ReadInteger, the current value the default). False for a null name
	// or a file that does not load.
	bool LoadMission(char const * name) override;
	// Slot 2 (+0x08): writes the settings to the file `name` (an INI of the
	// one section [RandomMap]: Description, then Width, Height, NumPlayers,
	// Seed, MapType, Theater, Time, RegionSize, Ruggedness, Accessibility,
	// WaterAmount, Tiberium, TiberiumLayout, Vegetation, UrbanPresence and
	// Resources); a `description` given is copied into DescriptionBuffer
	// first. True unless the name is null; the write's own answer is not
	// looked at.
	bool SaveMission(char const * name, WideChar const * description) override;
	// Slot 3 (+0x0C): LoadOptionsClass's DeleteMission (called directly).
	bool DeleteMission(char const * name) override;
	// Slot 4 (+0x10): not converted (0x597D60 reads the description of a
	// found file; the find data's layout is LoadOptionsClass's question).
	bool GetFileEntry(FileEntryClass & entry, void const * findData) override;

	// Slots 5 to 8: the dialog's title strings from the string table:
	// GUI:LoadMapMenu, GUI:SaveMapMenu, GUI:DeleteMapMenu and
	// GUI:MapSaved (the source file and line passed along are MapGen.cpp
	// 5572, 5578, 5584, 5590). `this` is not read.
	WideChar const * GetUIString_Load() override;
	WideChar const * GetUIString_Save() override;
	WideChar const * GetUIString_Delete() override;
	WideChar const * GetUIString_GameSaved() override;

	// (?) Loads a random map's settings: from the file `name` through the
	// vtable's LoadMission (slot 1), or, without a name, through the load
	// dialog (LoadOptionsClass::LoadDialog). Named by behavior.
	bool Load(char const * name);
	// (?) Saves the random map's settings: to the file `name` through the
	// vtable's SaveMission (slot 2) with DescriptionBuffer as the
	// description, or, without a name, through the save dialog
	// (LoadOptionsClass::SaveDialog with DescriptionBuffer). Named by
	// behavior; Load's counterpart.
	bool Save(char const * name);

	// (?) Copies the string table's TXT_RANDOM_MAP_DESCRIPTION into
	// DescriptionBuffer (StringTable::LoadFile calls it on Instance once
	// the table is in memory). Named by behavior.
	void LoadDescription();

	// (?) The settings brought into their ranges (each one below its
	// lowest set to that, above its highest set to that; signed): MapType
	// 0 to 4, Resources, Time, Width and Height 0 to 3, Ruggedness,
	// WaterAmount, TiberiumLayout, Vegetation, UrbanPresence,
	// Accessibility and RegionSize 0 to 100, NumPlayers 2 to 8, Tiberium 1
	// to 100, Seed 0 to 0xFFFF. Theater is left as it is. Named by
	// behavior; the random map dialog calls it.
	void Clamp_Settings();

	// (?) MapType tests the generator has in line, as small __fastcall
	// functions of their own (the type in ECX) that nothing calls: 1, 3 or
	// 4 (the types that take gems); neither 3 nor 4; 3 or 4 (three copies,
	// one comparing 4 first); and Map_Type_Allows, with a second value in
	// EDX: type 0 when the value is 3, types 1, 3 and 4 when it is not, type
	// 2 always, any other type never (a jump table, 0x58BDA4). Named by
	// behavior.
	static bool Is_Gem_Type(int type);
	static bool Is_Land_Type(int type);
	static bool Is_Water_Type(int type);
	static bool Is_Water_Type2(int type);
	static bool Is_Water_Type3(int type);
	static bool Map_Type_Allows(int type, int value);

	// (?) Fills the random map dialog's controls from the settings (named
	// by behavior; src/mapseed/mapseeddialog.cpp): Clamp_Settings, then
	// the time (0x3EA), map size (0x406, by Width), map type (0x405, types
	// 1 to 4), theater (0x407, the first two theaters) and resources
	// (0x408) lists emptied, filled and set, the seed's text (0x3FB) and
	// the players' slider (0x3EB, 2 to 8).
	void Init_Dialog(void * dialog);
	// (?) Reads the random map dialog's controls back into the settings
	// (0x596C70; mapseed/rmgdialog.cpp): the selected item's data
	// (CB_GETCURSEL, then CB_GETITEMDATA) of the map type (0x405),
	// theater (0x407), resources (0x408), time (0x3EA) and map size
	// (0x406: Width and Height both) lists and the players' slider's
	// position (0x3EB, TBM_GETPOS 0x400); each value that differs from the
	// one before sets RMG::SettingsChanged. When it is set (now or from
	// before) the map type's ranges are drawn again (Randomize_For_Type),
	// Instance's preview deleted and the flag cleared. Clamp_Settings at
	// the end either way. Named by behavior.
	void Read_Dialog(void * dialog);
	// (?) The settings a map type leaves to chance drawn (0x597260; the
	// game's generator, Randomizer::Global), each from its table by `type`
	// (0 .. 4, not checked): WaterAmount, Ruggedness, UrbanPresence,
	// Accessibility and RegionSize in that order; Tiberium Resources * 20;
	// TiberiumLayout 0 .. 100; Vegetation between Instance's
	// RMGVegetationMinimums and RMGVegetationMaximums of the type (each
	// brought into 0 .. 100, the minimum no more than the maximum); Seed
	// 0 .. 0xFFFF. Named by behavior.
	void Randomize_For_Type(int type);
	// (?) Every setting drawn anew (0x597380; the game's generator):
	// Theater 1 for a draw of 50 .. 100 (else 0), MapType 1 .. 4, Time,
	// Resources and Width (Height the same) 0 .. 3; Randomize_For_Type;
	// the description TXT_RANDOM_MAP_DESCRIPTION's text again
	// (LoadDescription's body, in line); Seed 0 .. 0xFFFF again;
	// Clamp_Settings. Named by behavior.
	void Randomize();
	// (?) The settings a World Domination Tour match fixes (0x597430): in
	// an internet game (GameMode 4) of the tour (unknown_0C 3) the ladder's
	// territory (WOL::Ladder_Rules of the session's unknown_08); with one,
	// Seed its +0x0C word (a draw of 0 .. 0xFFFF for 0), Width +0x12 and
	// Height +0x13 (0 .. 3 kept, any other 1), NumPlayers 4, Time from
	// +0x1E (0 to 1, 1 to 2, 2 to 0, 3 to 3, any other 1), MapType +0x1C,
	// Theater +0x1D, the third byte of the eight triples (+0x21 .. +0x36,
	// each 3 on) RegionSize, Accessibility, Ruggedness, WaterAmount,
	// Tiberium, TiberiumLayout, Vegetation and UrbanPresence, Resources
	// the word at +0x18. Nothing without one. Named by behavior.
	void Apply_Ladder_Rules();

	// (?) Reads the generator's rules (0x5981F0): RMGMD.INI's [General]
	// RMGMinimumTiberium, RMGMaximumTiberium, the integer lists (cleared
	// first, each its own default) RMGLevelLightSettings,
	// RMGVegetationMinimums / Maximums and the ambient light and tint lists,
	// MaxTrees, and the ore patch lamp building types.
	void ReadGeneratorRules();
	// (?) Keeps the ground round each start clear (0x5A1FB0): for each of
	// the NumPlayers waypoints, the grid's +0x3C cleared and up to 400
	// cells, the nearest to the waypoint first (straight line, a heap of
	// 800), reached from it through blank cells inside the generator's
	// map, get the record's +0x45 set. Always true.
	bool ClearStartAreas();
	// (?) The tech buildings (0x5A95B0): on MapType 2, 0 .. 2 rounds of
	// MapRegionClass::PlaceTechBuilding in every region with a start;
	// otherwise 0 .. 4 of the rules' NeutralTechBuildings, owned by
	// "Neutral", each tried up to 100 times on a random blank cell of the
	// grid (a record other than (0, 0); (0, 0) after 200 records) with the
	// fit PlaceTechBuilding asks, and deleted when it never fits.
	void PlaceTechBuildings();
	// (?) The towns and roads (0x5A5020, src/mapseed/rmgtowns.cpp):
	// (UrbanPresence + 0.32) * 3 of them, at random blank cells of the
	// grid; a town (RMG::GrowTown, PaveTown, PlaceTownBuildings,
	// PlaceTownPeople, LayMiscPave) when 1 - UrbanPresence is at most a
	// draw in [0, 1], else a dirt road with abandoned buildings and
	// civilians beside it; ten town rounds at most.
	void CreateTowns();
	// (?) The dirt roads alone (0x5A80B0, src/mapseed/rmgoutofline.cpp; no
	// caller in the executable): the road pieces' tiles set as CreateTowns
	// sets them, then (UrbanPresence + 0.49) * 2 roads, ten rounds at most:
	// each round a random blank cell of the grid (a record other than
	// (0, 0); (0, 0) after 200 records), picked again while it is kept
	// clear (+0x45), the 8 x 8 cells round it cannot be paved
	// (RMG::CanPaveRect) or it is outside the usable area, 19 picks at
	// most; a dirt road from it (RMG::LayDirtRoad) with abandoned buildings
	// and civilians beside it.
	void CreateDirtRoads();
	// (?) The generator's cleanup (0x599530, src/mapseed/rmgoutofline.cpp;
	// Generate has the same code in line after "RMG: Cleanup"; no caller in
	// the executable): unknown_304 and unknown_308 0, the grid freed, the
	// regions gone, the map's cells set up (MapClass::Overpass(true)) and
	// the radar's picture made anew.
	void Cleanup();
	// (?) The regions made (0x5A1C70, src/mapseed/rmgoutofline.cpp; Generate
	// has the same code in line after "RMG: Init regions"; no caller in the
	// executable): the old regions gone, a region grown from each wet or
	// green cell, each wet one spread (4 steps, one more over 8000 cells and
	// one more off MapType 3 and 4) and flooded, then a region grown from
	// every cell left.
	void InitRegions();
	// (?) The progress shown while the generator runs (0x59A670, a
	// __thiscall whose `this` is not read; no caller in the executable):
	// in a session game (the scenario's byte +0x3598 set) the session's
	// progress `percent` + 99, else the progress screen's player 0 at
	// `percent`. Generate's Progress helper takes both numbers.
	static void ReportProgress(int percent);
	// (?) 8 .. 12 abandoned buildings (ABAN01 .. ABAN15 outside the
	// temperate theater, CA0001 .. CA0021) on blank ground at the level of
	// `at` within 7 cells of it (0x5A82E0).
	void PlaceRoadsideBuildings(CellStruct const * at);
	// (?) Lamps (GALITE, owned by "Special") round each start: 2 for Time
	// 2, 4 for Time 3, 2048 leptons from the waypoint at a drawn turn, up
	// to 21 turns tried (0x5A91E0; no caller in the executable).
	void PlaceStartLamps();
	// (?) The ore and gems (0x5A23A0, src/mapseed/rmgtiberium.cpp): for
	// each region with SpareStarts, Tiberium % of the way from
	// RMGMinimumTiberium to RMGMaximumTiberium times its starts (at least
	// half) shared over the spare spots, each patch its part plus a
	// deviate times 50 within -100 .. 100 (PlaceTiberiumPatch; the spot
	// nearest the starts' mean cell told apart, by MapType and Resources),
	// then a patch of 500 + 15 * (its mean distance to the spots less the
	// smallest) at each start (gems when Resources is 3 on MapType 1, 3, 4).
	void CreateTiberium();
	// (?) One patch of `amount` cells of ore (TIB01 .. TIB12) or `gems`
	// (GEM01 .. GEM12) round `at` (0x5A28C0; `this` is not read): from
	// `at`, through the usable area's blank cells by distance (plus a draw
	// of 0 .. 5), the first cell not kept clear for a start becomes the
	// patch's origin (a TIBTRE01 .. 03 tree there for ore) and the walk
	// starts again from it; each cell not kept clear gets a random piece
	// or one more growth step (OverlayData, up to 11), and cells of ore or
	// gems are walked through again. `mark` tags the cells met (+0x3C);
	// up to 10 fresh starts when the walk runs dry.
	void PlaceTiberiumPatch(CellStruct const * at, int amount, int mark, bool gems);

	// (?) The hills' edges (0x5A33F0): beside each shore or cliff cell,
	// the first blank neighbour inside the generator's map (AdjacentCell
	// order) is kept out of the hills (+0x45), a shore's at height 0.5.
	void MarkHillEdges();
	// (?) A random walk of heights over the grid (0x5A2F50): Ruggedness
	// sets a step, a slope and a steepness (none below Ruggedness 10);
	// each record's height (+0x08) and slope (+0x10) are the mean of its
	// west and north neighbours', the slope then the height moved by a
	// Gaussian draw within bounds; then the heights rounded half away
	// from zero.
	void WalkHeights();
	// (?) The hills (0x5A35F0): MarkHillEdges, WalkHeights, the corner
	// grid built, each record's cell moved a level at a time towards its
	// level plus the walked height (RMG::MoveCorners), the slopes applied,
	// and squares of four ramps that make a dip or a hump flattened.
	void CreateHills();

	// The generation itself (src/mapseed/mapseedgenerate.cpp), named by
	// behavior.
	// (?) Generates the map from the settings (0x598960, the top level;
	// "RMG: ..." in the debug log at each stage): the generator's
	// randomizer seeded with Seed and its deviates reset, the progress
	// screen shown (without the scenario's unknown_3598), InitMap, the
	// generator's rules read again, the water (SeedWater, or on MapType 3
	// and 4 SeedWaterBodies when there is water), VaryWater, the regions
	// grown (and on MapType 3 and 4 split, connected and given cliffs),
	// SpreadGreen, the cells' attributes worked out, the starts (until
	// both CreateStarts and ClearStartAreas answer true), tech buildings
	// (not on MapType 0), ore, hills and LATs, then the grid and regions
	// freed, the map's overpasses and the radar image made. `preview`:
	// each stage also redraws the preview into `dialog` (and sends it to
	// the other players in a world domination game).
	void Generate(bool preview, void * dialog);
	// (?) The cliff stage of Generate on its own (Generate has the same
	// code in line, its 0x598D55): on MapType 3 and 4 the regions split
	// (MapRegionClass::SplitAll), connected (RMG::ConnectRegions), the
	// cliff corners fixed, the cliffs built on the map (RMG::BuildCliffs(
	// map, 0, -1)) and varied; nothing on the other map types. No caller
	// in the executable. Named by behavior (mapseed/mapseedcliffs.cpp).
	void MakeCliffRegions();
	// (?) The map made ready for the generator (0x599650): its size from
	// Width, Height and NumPlayers (unknown_180, unknown_184; a count
	// outside 2 to 8 reads around the size tables: FIX MapSeedPlayersRow,
	// see InitMap), an INI of
	// the map's [Map] and [Lighting] keys, and then either (not `preview`)
	// the scenario read from that INI or (`preview`) the world cleared and
	// set up by hand: the theater's types, the empty map, the houses, the
	// waypoints; then a fresh grid (every cell at Level), no regions,
	// unknown_bool_310 a quarter of the time, the radar and the scenario's
	// lighting.
	void InitMap(bool preview);
	// (?) The water of MapType 0 .. 2 (0x59A6C0): every cell water first,
	// the MapType's layout (WaterLayout0 .. 2), lone water cells between
	// clear ones cleared, the shores built (RMG::BuildShores), the regions
	// gone, and the clear cells beside a shore turned green.
	void SeedWater();
	// (?) The water of MapType 3 and 4 (0x59C580): with WaterAmount over
	// 20 a sea (SeedSea, up to 10 tries), then a lake (SeedLake, up to 10
	// tries); unknown_308 counts the call and each success.
	void SeedWaterBodies();
	// The water layouts (src/mapseed/rmgwater.cpp, wave 20b), named by
	// behavior. The map starts as water (SeedWater); each layout carves
	// land out of it with GrowLand, counting the land masses in
	// unknown_308 (from 1).
	// (?) MapType 0's islands (0x59AD10): the visible area split into
	// NumPlayers plus 1 .. max(NumPlayers / 2, 2) rectangles
	// (RMG::SplitArea), and in each, from its centre, an elliptical
	// island of 0.45 .. 0.5 of twice its surface (up to 10 tries, each
	// failure counted in unknown_308).
	void WaterLayout0();
	// (?) MapType 1's continent (0x59AFA0): land grown from the map's
	// centre towards (100 - WaterAmount) % of 0.45 .. 0.5 of
	// SurfaceDataCount, at most 0.03 of it a try and 100 tries, each new
	// try from the land-free cell nearest the centre.
	void WaterLayout1();
	// (?) MapType 2's two halves (0x59B200): the visible area cut in two
	// (across or down, at random) and each half grown as WaterLayout1's
	// land towards 0.15 .. 0.2 of SurfaceDataCount from its centre, the
	// next try from the nearest land-free cell of its ellipse; the 100
	// tries are shared by both halves (a quirk).
	void WaterLayout2();
	// (?) A land mass (0x59BBC0): from `start` (X, Y as ints; a random
	// wet cell of no region when both are 0, 200 tries) the wet cells of
	// no region inside the generator's map and inside `rect` (an ellipse
	// of it with `ellipse`; any cell for RMG::NoRect) are taken in order
	// of a cost (the distance to a point that drifts by Gaussian steps
	// times `drift`, plus a draw of 0 .. 5; or with `directional`
	// RMG::LandCost round `centre`), up to `size` (at least 400) cells
	// and those still queued; each becomes clear ground (tile 0) of
	// region unknown_308. When the shores then fit (RMG::BuildShores with
	// any region) the shore pieces are taken out again, unknown_308 goes
	// up and the count is returned; otherwise the cells go back to water
	// at Level and 0 is returned (also after 200 tries).
	int GrowLand(int size, RectangleStruct const * rect, int const * start, bool ellipse,
		CellStruct const * centre, double drift, bool directional);
	// (?) Every map cell whose tile is one of the 42 shore pieces back to
	// clear ground (tile 0, cell 0 of it), the cells walked by the map's
	// cell iterator (0x59C530; no caller, no `this`; 0x59C540 is its loop,
	// a seeded start with no frame of its own). Named by behavior.
	static void Clear_Shore_Tiles();
	// (?) The cells of `region` (by the grid, -1 without one) the map's
	// cell iterator walks that have no tile (0 or 0xFFFF) turn green
	// (GreenTile): the ring round a lake of its own and a sea, which
	// SeedLake and SeedSea lay in line (0x59C800; no caller). True always.
	// Named by behavior.
	static bool Green_Ring(int region);
	// (?) The cells whose record (the grid not checked) is of `region` go
	// back: the record to `newRegion` with +0x4B clear, the cell to tile
	// `tile`, cell 0 of it, at `level` (Level for -1), as the water bodies'
	// failures do in line (0x59C880; no caller). Named by behavior.
	void Take_Back(int region, int newRegion, int level, int tile);
	// (?) A sea from `at` (0x59D510, src/mapseed/rmgwater.cpp; (0, 0) for
	// a random cell on one of the map's edges, heading into it): a course
	// laid as lines of water (region unknown_308) across it, whose width
	// and heading change by Gaussian steps within bounds; at most one cliff
	// where a line is straight (SeaCliff), at most one branch (recursively,
	// `branch` true), a lake where the course runs out (SeedLake); then
	// (not for a branch) its shores, a green ring and two rings more, and
	// on a map of Level 4 now and then everything else lowered. `heading`
	// is the course's direction when `at` is given. True when it fits (40
	// steps or more); unknown_304 counts its steps. Otherwise its cells go
	// back to clear ground at Level.
	bool SeedSea(CellStruct * at, double heading, bool branch);
	// (?) A lake (0x59C920): from `at` (or a random blank cell of no region
	// away from the land's border, 200 tries) the blank cells of no
	// region become water of region unknown_308 by distance and a draw of
	// 0 .. 10, less 0.02 a step, up to a Gaussian size between 75 and the
	// water still owed (WaterAmount % of 0.8 % of the map's cells plus
	// 100, less unknown_304). True when it fits (more than 75 cells and a
	// quarter of its size, its shores, a green ring round a lake of its
	// own); unknown_304 counts its cells. Otherwise its cells go back to
	// clear ground at Level.
	bool SeedLake(CellStruct * at);
	// (?) The water the map is owed, as SeedLake works it out in line
	// (0x59D440; no caller): 0 without WaterAmount, else
	// unknown_184 * unknown_180 * WaterAmount * 0.008 + 100, truncated.
	// Named by behavior.
	int Water_Owed() const;
	// (?) A step down across the sea's course (0x59E740,
	// src/mapseed/rmgseacliff.cpp): `from` and `to` end the cliff line
	// across the course, which heads `direction` (0 -Y, 2 +X, 4 +Y, 6 -X;
	// any other has no ground, water or waterfalls, the raise still
	// runs). When the ground for it (12 cells
	// deep, 2 past each end) is blank and of no region inside the
	// generator's map, 4 cells of water against the line join `region`;
	// the side the course came from is raised a cliff level (a band of
	// region unknown_308 grown inside it, GrowBand 0.003; the shores; two
	// rings more, SpreadRegion; every unknown_308 cell Level + 4); 8
	// cells of water beyond join `region`; and the Waterfall* tiles are
	// laid along the drop (the last piece stays the tile being placed).
	// `placed` (and the answer) is true when the band, the shores and the
	// rings all fit, and then `x` and `y` (the course's position) move 12
	// cells on; blocked ground answers true with `placed` false and
	// nothing changed. Named by behavior.
	bool SeaCliff(int region, CellStruct * from, CellStruct * to, int direction, bool * placed,
		double * x, double * y);
	// (?) A band of region `region` grown from the cells of its border
	// inside `rect` (0x5A08D0, src/mapseed/rmgseacliff.cpp) through the
	// four straight neighbours, blank, of no region and inside `rect`,
	// smallest key first: 1.5 times how far the heading from `from` turns
	// from the band's heading (set by where `rect` lies, then turned by
	// Gaussian steps of pi / 4), plus a draw of 0 .. 2. `rate` sets the
	// length: 0.5 / (rate / max(ln(border cells), 1)) steps and a draw of
	// 0 .. half of them more; the cell taken
	// at the end of the last step is dropped. With `drain` the cells still
	// queued join too. False when it meets another region. Named by
	// behavior.
	bool GrowBand(int region, float rate, RectangleStruct const * rect, CellStruct const * from, bool drain);
	// (?) Region `region` spread `steps` rings out from its border
	// (RegionBorder) through the eight neighbours inside the generator's
	// map and inside `rect` (0x5A0160): cells of no region (or, with
	// `merge`, of region - 1) that are blank (or, with `merge`, wet of
	// region - 1) join it, a blank one taking `level` with `merge`; any
	// other cell of another region ends it with false.
	bool SpreadRegion(int region, int steps, RectangleStruct rect, bool merge, char level) const;
	// (?) Region `region` worn down `steps` rings from its border
	// (0x5A0410): each ring's cells become clear ground (tile 0) at Level
	// in region `into`, the next ring the region's cells beside them
	// (+0x3C marking each ring, cleared before and after when `steps` is
	// more than 1). Always true.
	bool ShrinkRegion(int region, int steps, int into);

	// The LATs, rocks and trees (src/mapseed/rmglats.cpp), named by
	// behavior.
	// (?) The patch chances of each record (0x5A38C0): off the shores, when
	// +0x28 is still 0, sand (+0x28) and green (+0x20) 0.005 and rough
	// (+0x18) Vegetation % of 0.02; a shore cell's own record (a quirk:
	// the 5 by 5 square round it is walked but not looked up) sand 0.005,
	// no green and ten times the rough chance.
	void SetPatchChances();
	// (?) The temperate LATs (0x5A3AE0, Theater 0): rough, sand and green
	// patches by each record's chances (LayTilePatch, sizes round a mean
	// of 20 .. 40 drawn for each), the LATs set up, the trees in clumps
	// ((Width * 0.1 + 0.7) * Vegetation % of MaxTrees, PlaceTreePatch) and
	// up to a two-hundredth of the map's surface cells of rocks.
	void CreateTemperateLATs();
	// (?) The other theaters' LATs (0x5A4280): rough patches by +0x28
	// (the caller sets 0.005), the LATs set up, and the trees in clumps.
	void CreateRockPatches();
	// (?) Up to `count` trees (TREE01 .. TREE25) round `start` (0x5A45E0):
	// from it by distance (plus a draw of 0 .. 5) through the grid's cells
	// not met by a tree patch before (+0x47) or kept clear (+0x45), each
	// clear cell without object, overlay or rock gets one with chance
	// `density`; at most count * 25 cells are walked. Answers the trees
	// planted.
	int PlaceTreePatch(CellClass * start, int count, double density);
	// (?) A patch of `size` cells of `tile` from `start` (0x5A4B60): by
	// distance (plus a draw of 0 .. 5) through flat cells without overlay
	// or object that are clear (or, when `paved`, pavement) and not marked
	// `mark` (+0x3C) yet; each gets the tile's index (+0x38).
	void LayTilePatch(CellClass * start, int tile, int size, int mark, bool paved);

	// (?) The cells of `region` (by the generator's grid, records in order,
	// the one at (0, 0) passed over) with a neighbour inside the
	// generator's map in another region (0x5A0700): a new list (the
	// caller deletes it) whose growth is unknown_184 * unknown_180, so
	// that with a product of 0 or less it stays empty. Named by behavior.
	DynamicVectorClass<CellStruct> * RegionBorder(int region) const;

	static MapSeedClass Instance; // 0xABDFD8

	// The settings, named by the keys the files hold them under. With
	// DescriptionBuffer they are one block of 0x140 bytes (+0x38 to +0x178,
	// 0xABE010 to 0xABE150 in Instance), the random map's settings the
	// lobby's code handles as a whole.
	int Theater = 0;        // +0x38
	int MapType = 0;        // +0x3C
	int Resources = 0;      // +0x40
	int Ruggedness = 0;     // +0x44
	int Time = 0;           // +0x48
	int WaterAmount = 0;    // +0x4C
	int NumPlayers = 0;     // +0x50
	int Tiberium = 0;       // +0x54
	int TiberiumLayout = 0; // +0x58
	int Vegetation = 0;     // +0x5C
	int UrbanPresence = 0;  // +0x60
	int Width = 0;          // +0x64
	int Height = 0;         // +0x68
	int Accessibility = 0;  // +0x6C
	int RegionSize = 0;     // +0x70
	int Seed = 0;           // +0x74
	WideChar DescriptionBuffer[0x80] = {}; // +0x78

	// The generator's fields (YRpp: "a class extending MapSeedClass"; its
	// names where it has them).
	// (?) A copy of the settings of the last map made (0x599650 compares
	// its Width, Height, Theater and NumPlayers). YRpp: unknown178.
	MapSeedClass * LastSettings = nullptr; // +0x178
	// (?) The preview being drawn (0x599650 makes one). YRpp: unknown17C.
	PreviewClass * Preview = nullptr;      // +0x17C
	int unknown_180 = 0;                   // +0x180
	int unknown_184 = 0;                   // +0x184
	// YRpp TypeList<int> (a DynamicVectorClass<int> and a dword more,
	// 0x1C bytes each; the dword is not read by converted code).
	DynamicVectorClass<int> RMGLevelLightSettings; // +0x188
	DynamicVectorClass<int> TemperateAmbientLight; // +0x1A4
	DynamicVectorClass<int> SnowAmbientLight;      // +0x1C0
	DynamicVectorClass<int> TemperateAmbientRed;   // +0x1DC
	DynamicVectorClass<int> TemperateAmbientGreen; // +0x1F8
	DynamicVectorClass<int> TemperateAmbientBlue;  // +0x214
	DynamicVectorClass<int> SnowAmbientRed;        // +0x230
	DynamicVectorClass<int> SnowAmbientGreen;      // +0x24C
	DynamicVectorClass<int> SnowAmbientBlue;       // +0x268
	DynamicVectorClass<int> RMGVegetationMinimums; // +0x284
	DynamicVectorClass<int> RMGVegetationMaximums; // +0x2A0
	int RMGMinimumTiberium = 0;            // +0x2BC
	int RMGMaximumTiberium = 0;            // +0x2C0
	DynamicVectorClass<BuildingTypeClass const *> TemperateOrePatchLamps; // +0x2C4
	DynamicVectorClass<BuildingTypeClass const *> SnowOrePatchLamps;      // +0x2E0
	int MaxTrees = 0;                      // +0x2FC
	bool unknown_bool_300 = false;         // +0x300
	int unknown_304 = 0;                   // +0x304
	int unknown_308 = 0;                   // +0x308  not set by the constructor
	int Level = 0;                         // +0x30C
	bool unknown_bool_310 = false;         // +0x310
	// Not in the original: whether the GeneratorTag constructor made this
	// object (the executable's two kinds of object are told apart by the
	// destructor called: 0x5AC270 through the vtable, 0x5958E0 at exit).
	bool IsGeneratorObject = false;
};
