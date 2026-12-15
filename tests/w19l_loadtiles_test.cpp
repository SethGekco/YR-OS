// The theater's tile loader, IsometricTileTypeClass::LoadTiles (wave 19b,
// lower range). Its files are written to the test's own directory
// (w19l_loadtiles.d) and removed after (tests/w19l_tileloader.h): the lunar theater's
// (LUNARMD.INI, SLOP01Z.LUN .. SLOP04Z.LUN, ISOLUN.PAL, tile files .LUN,
// .MML, .TEM), the temperate theater's for the files asked on demand, the
// empty names of a theater outside the table, and C_SHADOW.SHP. The tile
// types' destructor (0x544A70, deleting 0x54A170) is real since wave 20a:
// the watch hears each announced (a tile, then its variants) and the
// array is seen emptied of them; the announcement reaches the rules, so
// the test has a RulesClass. Game::CallBack runs when the system
// clock says so (not checked). The display surface is a stand-in for the
// plain light LightConvertClass::ResetAll makes, and the map has no cells
// for it to walk (TileLoader::Screen, NoCells).
//
// Expected values by hand from the disassembly. The lunar INI's sets:
//  - 0 "Clear", FileName w19la, two tiles (LastTilesInSet 2: no insert),
//    MarbleMadness 1, ToSnowTheater 4. Tile 1: w19la01.LUN and the
//    look-alike w19la01a.LUN (w19la01b is nowhere: the chain ends after
//    the four extensions .LUN, .MML, .TEM, .URB). Tile 2: no w19la02.LUN,
//    w19la02.MML; its look-alike w19la02a.TEM after .LUN and .MML;
//  - 1 "Shore", FileName w19lb, three tiles, LastTilesInSet 1 (an insert
//    {2 + 1, 3 - 1} and the saved count 2 + 1), NonMarbleMadness 0 (no
//    other extension is tried: w19lb02.MML stays unread), ShadowCaster
//    with ShadowTiles 2, Morphable, AllowToPlace no, AllowTiberium,
//    RequiredForRMG; only w19lb03.LUN exists;
//  - 2 "Anim", FileName w19lc, one tile without a file, ShadowCaster with
//    no ShadowTiles (the set listed, the tile not a caster), ToSnowTheater
//    7, and an [Anim] section: Tile01Anim W19LANIM (allocated), offsets
//    3 and -4, AttachesTo 2, ZAdjust 9;
//  - no [TileSet0003]: the walk ends there. SetStarts 0, 2, 5, 6.
//  [General]: ClearTile 0 and RoughTile 1 give 0 and 2; SlopeSetPieces2 2
//  gives 5; HeightBase 3 gives 6 (the missing set counts too);
//  DestroyableCliffs 5 is no set (-2); ShorePieces 1, WaterSet 1 and
//  CliffSet 2 matched and then cleared for the lunar theater; BridgeTopLeft1
//  17 straight. Marble madness: set 0's tiles 2 + (index - 0), set 1's
//  NonMarbleMadness 0 + (index - 2); the look-alikes (not in the array)
//  keep the set number.
//
// Library Alpha 2 (RockPatch 1.05, TrainBridgeSet): the lunar INI's
// TrainBridgeSet 2 is matched and cleared with the other bridges; the
// temperate INI's TrainBridgeSet 0 gives the rail set's first tile 0.
// VERIFIES 0x545150
#include "alpha2_rail.h"
#include "animtype/animtypeclass.h"
#include "convert/bytepalette.h"
#include "graphics/surface.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "lighting/lightconvertclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"

#include "w19l_tileloader.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

void Put(std::string & bytes, std::size_t at, unsigned value)
{
	for (int i = 0; i < 4; ++i) {
		bytes[at + static_cast<std::size_t>(i)] = static_cast<char>(value >> (8 * i));
	}
}

// A tile file of two 60 x 30 cells across, one down: the first cell's
// header at 0x18 with `marker` as its Y, the second absent; 0x4C bytes.
std::string TileFile(unsigned marker)
{
	std::string bytes(0x4C, '\0');
	Put(bytes, 0x00, 2);
	Put(bytes, 0x04, 1);
	Put(bytes, 0x08, 60);
	Put(bytes, 0x0C, 30);
	Put(bytes, 0x10, 0x18);
	Put(bytes, 0x14, 0);
	Put(bytes, 0x18 + 0x04, marker);
	return bytes;
}

bool Is(char const * text, char const * expected)
{
	return std::strcmp(text, expected) == 0;
}

// A tile from the archives: the file's counts' low bytes, its first cell
// with the file's marker, the second absent, a colour block per cell.
bool HasFile(IsometricTileTypeClass const * tile, int marker)
{
	IsoTileFile const * const file = tile->GetTileFile();
	return file != nullptr && tile->CellsAcross == 2 && tile->CellsDown == 1 && file->CellsAcross == 2
		&& file->CellsDown == 1 && file->Cell(0) != nullptr && file->Cell(0)->Y == marker && file->Cell(1) == nullptr
		&& tile->CellColors.Count == 2 && tile->CellColors.Items[0] != nullptr && tile->CellColors.Items[1] == nullptr;
}

bool NoFile(IsometricTileTypeClass const * tile)
{
	return tile->Image == nullptr && tile->CellsAcross == 0 && tile->CellsDown == 0 && tile->CellColors.Count == 0;
}

char const LunarIni[] =
	"[General]\n"
	"ClearTile=0\nRoughTile=1\nSlopeSetPieces2=2\nHeightBase=3\nDestroyableCliffs=5\n"
	"ShorePieces=1\nWaterSet=1\nCliffSet=2\nBridgeTopLeft1=17\nTrainBridgeSet=2\n"
	"[TileSet0000]\nSetName=Clear\nFileName=w19la\nTilesInSet=2\nLastTilesInSet=2\nMarbleMadness=1\n"
	"ToSnowTheater=4\n"
	"[TileSet0001]\nSetName=Shore\nFileName=w19lb\nTilesInSet=3\nLastTilesInSet=1\nNonMarbleMadness=0\n"
	"ShadowCaster=yes\nShadowTiles=2\nMorphable=yes\nAllowToPlace=no\nAllowTiberium=yes\nRequiredForRMG=yes\n"
	"[TileSet0002]\nSetName=Anim\nFileName=w19lc\nTilesInSet=1\nShadowCaster=yes\nToSnowTheater=7\n"
	"[Anim]\nTile01Anim=W19LANIM\nTile01XOffset=3\nTile01YOffset=-4\nTile01AttachesTo=2\nTile01ZAdjust=9\n";

void TestLunar(TileLoader::DeleteWatch & watch)
{
	using TileLoader::TheaterFile;
	TheaterFile ini("LUNARMD.INI", LunarIni);
	TheaterFile shadow("C_SHADOW.SHP", std::string("\x01\x02\x03\x04\x05", 5));
	TheaterFile slope1("SLOP01Z.LUN", "a");
	TheaterFile slope2("SLOP02Z.LUN", "bb");
	TheaterFile slope3("SLOP03Z.LUN", "ccc");
	TheaterFile slope4("SLOP04Z.LUN", "dddd");
	std::string palette(0x300, '\0');
	for (int i = 0; i < 0x300; ++i) {
		palette[static_cast<std::size_t>(i)] = static_cast<char>(i);
	}
	TheaterFile pal("ISOLUN.PAL", palette);
	TheaterFile a01("w19la01.LUN", TileFile(101));
	TheaterFile a01a("w19la01a.LUN", TileFile(102));
	TheaterFile a02("w19la02.MML", TileFile(103));
	TheaterFile a02a("w19la02a.TEM", TileFile(104));
	TheaterFile b02("w19lb02.MML", TileFile(105));
	TheaterFile b03("w19lb03.LUN", TileFile(106));

	// What the loader replaces or empties.
	IsometricTileTypeClass::ShadowShape = static_cast<SHPStruct *>(::operator new(4));
	IsometricTileTypeClass::TileInserts.AddItem(new IsometricTileTypeClass::TileInsertType{40, 4});
	for (int & set : IsometricTileTypeClass::ShadowCasterSets) {
		set = 9;
	}
	IsometricTileTypeClass::RampBase = 33;
	IsometricTileTypeClass::MMRampBase = 33;
	IsometricTileTypeClass::BridgeMiddle2 = 33;
	IsometricTileTypeClass::SetStarts[4] = 77;

	Library::Clear();
	Library::Select(Library::Id::Alpha2);
	IsometricTileTypeClass::LoadTiles(5, false);
	Check("alpha2: the lunar theater: the rail bridges cleared too", Library::Alpha2::Rail_Bridge_Set() == -1);
	Library::Clear();

	DynamicVectorClass<IsometricTileTypeClass *> const & tiles = IsometricTileTypeClass::Array;
	Check("nothing in the array before: nothing deleted", watch.Deleted.empty());
	unsigned char const * const shape = reinterpret_cast<unsigned char const *>(IsometricTileTypeClass::ShadowShape);
	Check("C_SHADOW.SHP read whole", shape != nullptr && shape[0] == 1 && shape[4] == 5);
	bool slopes = true;
	for (int i = 0; i < 4; ++i) {
		char const * const bytes = reinterpret_cast<char const *>(IsometricTileTypeClass::SlopeDepthShapes[i]);
		slopes = slopes && bytes != nullptr && bytes[0] == "abcd"[i] && bytes[i] == "abcd"[i];
	}
	Check("the four ramp depth shapes read", slopes);
	unsigned char const * const colours = reinterpret_cast<unsigned char const *>(&FileSystem::ISOx_PAL);
	Check("the palette read, each byte shifted left by 2", colours[0] == 0 && colours[1] == 4 && colours[0x40] == 0
		&& colours[0x41] == 4 && colours[0x3F] == 0xFC && colours[0x2FF] == 0xFC);
	Check("the plain light made", LightConvertClass::Array.Count == 1 && LightConvertClass::Array.Items[0] != nullptr);

	Check("the set walk: four sets met", IsometricTileTypeClass::SetCount == 4
		&& IsometricTileTypeClass::SetStarts[0] == 0 && IsometricTileTypeClass::SetStarts[1] == 2
		&& IsometricTileTypeClass::SetStarts[2] == 5 && IsometricTileTypeClass::SetStarts[3] == 6
		&& IsometricTileTypeClass::SetStarts[4] == 77);
	Check("[General]: the sets matched", IsometricTileTypeClass::ClearTile == 0 && IsometricTileTypeClass::RoughTile == 2
		&& IsometricTileTypeClass::SlopeSetPieces2 == 5 && IsometricTileTypeClass::HeightBase == 6);
	Check("[General]: the rest -1, DestroyableCliffs -2", IsometricTileTypeClass::RampBase == -1
		&& IsometricTileTypeClass::MMRampBase == -1 && IsometricTileTypeClass::DestroyableCliffs == -2);
	Check("the lunar theater: shore, water, cliffs, bridges cleared", IsometricTileTypeClass::ShorePieces == -1
		&& IsometricTileTypeClass::WaterSet == -1 && IsometricTileTypeClass::CliffSet == -1
		&& IsometricTileTypeClass::BridgeSet == -1 && IsometricTileTypeClass::WoodBridgeSet == -1
		&& IsometricTileTypeClass::WaterCliffs == -1 && IsometricTileTypeClass::WaterBridge == -1);
	Check("the bridge keys read straight", IsometricTileTypeClass::BridgeTopLeft1 == 17
		&& IsometricTileTypeClass::BridgeMiddle2 == -1);
	DynamicVectorClass<IsometricTileTypeClass::TileInsertType *> const & inserts = IsometricTileTypeClass::TileInserts;
	Check("the inserts: the old one gone, set 1's {3, 2}", inserts.Count == 1 && inserts.Items[0]->Position == 3
		&& inserts.Items[0]->Count == 2);
	int const * const casters = IsometricTileTypeClass::ShadowCasterSets;
	Check("the caster sets: 2 and 5, the rest 0", casters[0] == 2 && casters[1] == 5 && casters[2] == 0
		&& casters[3] == 0 && casters[4] == 0);

	Check("six tiles", tiles.Count == 6);
	if (tiles.Count != 6) {
		return;
	}
	bool indexes = true;
	for (int i = 0; i < 6; ++i) {
		indexes = indexes && tiles.Items[i]->ArrayIndex == i && !tiles.Items[i]->DemandLoad
			&& tiles.Items[i]->FileName[0] == '\0';
	}
	Check("the tiles' indexes in order, none on demand, no file names", indexes);

	// Set 0.
	IsometricTileTypeClass const * const a1 = tiles.Items[0];
	IsometricTileTypeClass const * const a1a = a1->NextVariant;
	Check("tile 0: w19la01, Clear 01, its file", Is(a1->ID, "w19la01") && Is(a1->Name, "Clear 01") && HasFile(a1, 101));
	Check("tile 0: the set's fields", a1->MarbleMadnessTile == 2 && a1->NonMarbleMadnessTile == 0xFFFF
		&& a1->ToSnowTheater == 4 && a1->ToTemperateTheater == -1 && a1->unknown_2A0 == 0 && !a1->Morphable
		&& a1->AllowToPlace && a1->AllowBurrowing && !a1->AllowTiberium && !a1->RequiredByRMG && !a1->ShadowCaster
		&& a1->TileAnimIndex == -1);
	Check("tile 0: a chain of two", a1->VariantCount == 2 && a1a != nullptr && a1a->VariantCount == 1
		&& a1a->NextVariant == nullptr);
	Check("tile 0's look-alike: w19la01a, unlisted, the first's index, its own file", a1a != nullptr
		&& Is(a1a->ID, "w19la01a") && Is(a1a->Name, "Clear 01") && a1a->ArrayIndex == 0 && HasFile(a1a, 102)
		&& a1a->MarbleMadnessTile == 1 && a1a->ToSnowTheater == -1 && a1a->unknown_2A0 == 0);
	IsometricTileTypeClass const * const a2 = tiles.Items[1];
	IsometricTileTypeClass const * const a2a = a2->NextVariant;
	Check("tile 1: w19la02 from .MML, marble madness 3", Is(a2->ID, "w19la02") && Is(a2->Name, "Clear 02")
		&& HasFile(a2, 103) && a2->MarbleMadnessTile == 3 && a2->VariantCount == 2);
	Check("tile 1's look-alike from .TEM", a2a != nullptr && Is(a2a->ID, "w19la02a") && HasFile(a2a, 104)
		&& a2a->ArrayIndex == 1 && a2a->NextVariant == nullptr && a2a->VariantCount == 1);

	// Set 1.
	bool shore = true;
	for (int i = 2; i < 5; ++i) {
		IsometricTileTypeClass const * const tile = tiles.Items[i];
		shore = shore && tile->Morphable && !tile->AllowToPlace && tile->AllowBurrowing && tile->AllowTiberium
			&& tile->RequiredByRMG && tile->ShadowCaster && tile->unknown_2A0 == 2
			&& tile->NonMarbleMadnessTile == i - 2 && tile->MarbleMadnessTile == 0xFFFF && tile->VariantCount == 1
			&& tile->NextVariant == nullptr;
	}
	Check("set 1: its fields, a caster, NonMarbleMadness 0 + the place", shore);
	Check("set 1: w19lb01 and w19lb02 without files (no other extension), w19lb03 with",
		Is(tiles.Items[2]->ID, "w19lb01") && NoFile(tiles.Items[2]) && Is(tiles.Items[3]->ID, "w19lb02")
		&& NoFile(tiles.Items[3]) && Is(tiles.Items[4]->ID, "w19lb03") && Is(tiles.Items[4]->Name, "Shore 03")
		&& HasFile(tiles.Items[4], 106));

	// Set 2.
	IsometricTileTypeClass const * const c1 = tiles.Items[5];
	AnimTypeClass * const anim = AnimTypeClass::FindOrAllocate("W19LANIM"); // the one the loader made
	Check("set 2: no file, not a caster, ToSnowTheater 7", Is(c1->ID, "w19lc01") && NoFile(c1) && !c1->ShadowCaster
		&& c1->ToSnowTheater == 7 && c1->unknown_2A0 == 5);
	Check("set 2: its animation", anim != nullptr && c1->TileAnimIndex == anim->GetArrayIndex()
		&& c1->TileOffset.X == 3 && c1->TileOffset.Y == -4 && c1->TileAttachesTo == 2 && c1->TileZAdjust == 9);

	// [General] ApplyLunarFixes=yes: Library Delta 4 (Phobos 0.4) keeps the
	// shore, water and cliff sets; gamemd clears them still.
	if (std::FILE * const file = std::fopen("LUNARMD.INI", "wb")) {
		std::string const text = "[General]\nApplyLunarFixes=yes\n" + std::string(LunarIni + std::strlen("[General]\n"));
		std::fwrite(text.data(), 1, text.size(), file);
		std::fclose(file);
	}
	IsometricTileTypeClass::LoadTiles(5, false);
	Check("ApplyLunarFixes=yes: cleared still", IsometricTileTypeClass::ShorePieces == -1
		&& IsometricTileTypeClass::WaterSet == -1 && IsometricTileTypeClass::CliffSet == -1);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	IsometricTileTypeClass::LoadTiles(5, false);
	Check("delta4 ApplyLunarFixes=yes: shore, water and cliffs kept", IsometricTileTypeClass::ShorePieces == 2
		&& IsometricTileTypeClass::WaterSet == 2 && IsometricTileTypeClass::CliffSet == 5
		&& IsometricTileTypeClass::BridgeSet == -1 && IsometricTileTypeClass::WaterBridge == -1);
	Library::Clear();
}

// On demand (the temperate theater): the files only asked whether they
// exist, their names kept; the look-alike found as .MMT. The lunar tiles
// are taken out first, the array's first each time.
void TestOnDemand(TileLoader::DeleteWatch & watch)
{
	using TileLoader::TheaterFile;
	DynamicVectorClass<IsometricTileTypeClass *> const & tiles = IsometricTileTypeClass::Array;
	std::vector<IsometricTileTypeClass *> const listed(tiles.Items, tiles.Items + tiles.Count);
	// Each listed tile, then its variants (the destructor deletes the
	// chain: a1, a1a, a2, a2a, ...).
	std::vector<IsometricTileTypeClass *> const before = TileLoader::DeletionOrder(listed);
	TheaterFile ini("TEMPERATMD.INI",
		"[General]\nTrainBridgeSet=0\n[TileSet0000]\nSetName=Plain\nFileName=w19ld\nTilesInSet=1\n");
	TheaterFile d01("w19ld01.TEM", TileFile(201));
	TheaterFile d01a("w19ld01a.MMT", TileFile(202));
	watch.Deleted.clear();

	Library::Clear();
	Library::Select(Library::Id::Alpha2);
	IsometricTileTypeClass::LoadTiles(0, true);
	Check("alpha2: the rail set's first tile", Library::Alpha2::Rail_Bridge_Set() == 0);
	Library::Select(Library::Id::Alpha1);
	Check("alpha1: no rail set", Library::Alpha2::Rail_Bridge_Set() == -1);
	Library::Clear();
	Check("no library: no rail set", Library::Alpha2::Rail_Bridge_Set() == -1);

	Check("on demand: the lunar tiles and their variants deleted in order", watch.Deleted == before
		&& before.size() > listed.size());
	Check("on demand: one tile", tiles.Count == 1);
	if (tiles.Count != 1) {
		return;
	}
	IsometricTileTypeClass * const tile = tiles.Items[0];
	IsometricTileTypeClass * const next = tile->NextVariant;
	Check("on demand: the tile's name kept, no image", tile->DemandLoad && Is(tile->FileName, "w19ld01.TEM")
		&& tile->Image == nullptr && tile->CellsAcross == 0 && tile->CellsDown == 0 && tile->VariantCount == 2);
	Check("on demand: the look-alike's name (.MMT) kept", next != nullptr && next->DemandLoad
		&& Is(next->FileName, "w19ld01a.MMT") && next->Image == nullptr && next->VariantCount == 1);
	Check("on demand: the sets", IsometricTileTypeClass::SetCount == 2 && IsometricTileTypeClass::ClearTile == -1
		&& IsometricTileTypeClass::TileInserts.Count == 0);
	// The file is read when the tile is first asked for it.
	Check("on demand: the file read when asked", next != nullptr && HasFile(next, 202));
}

// A theater outside the table: the executable reads beside the theater
// table; its names empty under FIX IsoTileTheaterBound, so the INI is
// MD.INI and a tile file is first asked without an extension, then as
// .MMT. A null first entry of the array: passed over for ever by the
// executable (a hang), taken out under FIX IsoTileLoadNullEntry. Run
// under the fixes only.
void TestNoTheater(TileLoader::DeleteWatch & watch)
{
	using TileLoader::TheaterFile;
	TheaterFile ini("MD.INI", "[TileSet0000]\nFileName=w19le\nTilesInSet=1\n");
	TheaterFile e01("w19le01.MMT", TileFile(301));
	DynamicVectorClass<IsometricTileTypeClass *> & tiles = IsometricTileTypeClass::Array;
	tiles.Items[0] = nullptr; // the temperate tile, left to the program's end
	watch.Deleted.clear();

	IsometricTileTypeClass::LoadTiles(-1, false);

	Check("no theater: the null entry taken out, no deletion for it (fix)", watch.Deleted.empty());
	Check("no theater: one tile from .MMT (fix)", tiles.Count == 1 && Is(tiles.Items[0]->ID, "w19le01")
		&& Is(tiles.Items[0]->Name, "No Name 01") && HasFile(tiles.Items[0], 301));
}

} // namespace

int main()
{
	// The rules the tiles' destructor tells of them (0x678850).
	static RulesClass rules;
	RulesClass::Instance = &rules;
	TileLoader::WorkDir workDir("w19l_loadtiles.d");
	TileLoader::Screen screen;
	TileLoader::NoCells noCells;
	BytePalette const savedPalette = FileSystem::ISOx_PAL;
	{
		TileLoader::DeleteWatch watch;
		TestLunar(watch);
		TestOnDemand(watch);
		if constexpr (Fixes::Enabled) {
			TestNoTheater(watch);
		}
	}
	FileSystem::ISOx_PAL = savedPalette;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
