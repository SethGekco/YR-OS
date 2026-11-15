#pragma once

#include "runtime/vectorclass.h"
#include "types/objecttypeclass.h"

enum class LandType : int;

// (?) One cell's picture in a tile file, as far as converted code reads it
// (0x34 bytes of header before the pixels). Named by behavior. The file's
// cells lie at any byte offset, so the struct is packed to an alignment of
// 1 (its fields keep their offsets).
#pragma pack(push, 1)
struct IsoTileCellImage
{
	int unknown_00 = 0;        // +0x00
	int Y = 0;                 // +0x04  (?) the picture's top within the tile
	int unknown_08[4] = {};    // +0x08
	int ExtraY = 0;            // +0x18  (?) the top of the extra picture (what rises above the diamond)
	int unknown_1C[2] = {};    // +0x1C
	unsigned Flags = 0;        // +0x24  bit 0: (?) the cell has an extra picture
	char unknown_28 = 0;       // +0x28
	signed char LandKind = 0;  // +0x29  (?) the ground kind, an index into IsometricTileTypeClass::LandKinds
	signed char RampKind = 0;  // +0x2A  (?) the ramp kind (CellClass::SlopeIndex)
	unsigned char FirstColor[3] = {};  // +0x2B  (?) red, green, blue: the first of the cell's two colours (see IsometricTileTypeClass::CellColors)
	unsigned char SecondColor[3] = {}; // +0x2E  (?) the second
	char unknown_31[3] = {};   // +0x31
};
#pragma pack(pop)
static_assert(sizeof(IsoTileCellImage) == 0x34, "the cell header of a tile file");

// (?) A tile file as the loader (IsometricTileTypeClass::LoadTileFile,
// 0x547020) leaves it in memory: the count of cells across and down, the
// size of one cell's picture, then one pointer per cell (null where the
// tile has none; the file's offsets turned into pointers). Named by
// behavior.
//
// The original turns the file's 32-bit offsets into pointers in place.
// Host pointers do not fit there, so the loader's block is this header,
// then the pointers, then the whole file once more as it is on disk, and
// the pointers point into that copy (whatever a cell names relative to
// itself or to the file's start is still there).
struct IsoTileFile
{
	int CellsAcross = 0;  // +0x00
	int CellsDown = 0;    // +0x04
	int CellWidth = 0;    // +0x08
	int CellHeight = 0;   // +0x0C

	// The pointers that follow the header (+0x10).
	IsoTileCellImage * Cell(int index) const
	{
		return reinterpret_cast<IsoTileCellImage * const *>(this + 1)[index];
	}
};

// The theater's tile sets: for each named set, the index of its first tile
// in the tile type array, or -1 (DestroyableCliffs: -2) when the theater
// has none. The tile loader (gamemd 0x545150, not converted) reads them
// from [General] of the theater INI; each name here is that INI key, which
// is also how the executable's strings name them. Addresses are the
// executable's globals. The class itself is an ObjectTypeClass (YRpp
// IsometricTileTypeClass.h); of its instance fields only those converted
// code reads are declared (MERGE).
class IsometricTileTypeClass : public ObjectTypeClass
{
public:
	IsometricTileTypeClass() = default;

	// A tile type (YRpp's constructor; YRpp names the int arguments
	// ArrayIndex, Minus65, Zero1 and Zero2). ObjectTypeClass's constructor
	// on `name`, then: ArrayIndex `arrayIndex`; MarbleMadnessTile and
	// NonMarbleMadnessTile 0xFFFF (not -1); unknown_2A0 0; CellColors an
	// empty list (increment 10); NextVariant null; ToSnowTheater,
	// ToTemperateTheater, TileAnimIndex and TileAttachesTo -1; TileOffset
	// and TileZAdjust 0; unknown_2DC and unknown_2EC the low bytes of
	// `minus65` and `zero1`; Morphable, ShadowCaster and RequiredByRMG
	// false, AllowToPlace true; no cells across or down; VariantCount 1;
	// DemandLoad false; AllowBurrowing true, AllowTiberium false;
	// unknown_308 0. The type joins the invalid-type notification list,
	// and Array unless `unlisted` (each when the vector takes it). Then
	// Name becomes the first 48 characters of `name` (empty for null),
	// FileName empty, and of ObjectTypeClass's flags RadarInvisible,
	// Insignificant and Immune are set, Selectable, LegalTarget and
	// AllowCellContent cleared.
	IsometricTileTypeClass(int arrayIndex, int minus65, int zero1, char const * name, bool unlisted);

	// A struct the executable keeps vectors of pointers to (RTTI
	// "TileInsertType", vtables 0x7ECBFC and 0x7ECBDC; their functions
	// are in runtime/lowervectors.cpp). The tile loader (0x545150, not
	// converted) makes one (operator new(8)) for each tile set whose
	// [TileSetNN] LastTilesInSet= is given and differs from the set's
	// tile count: the tiles past that many were added after maps were
	// saved, so a saved tile index at or past Position stands Count tiles
	// further on now. The field names are chosen by behavior (YRpp has
	// neither).
	struct TileInsertType
	{
		int Position; // +0x00 (?) the index of the first tile the set added (in the saved numbering)
		int Count;    // +0x04 (?) how many tiles it added
	};

	// (?) The loader's inserts, in tile order (0x545150 frees and empties
	// it before it reads the theater). Named by behavior.
	static DynamicVectorClass<TileInsertType *> TileInserts; // 0xAA1078

	// (?) A tile index as a map saved it, in the numbering of the tiles
	// loaded now: 0xFFFF (no tile) as it is; otherwise the index plus the
	// Count of every insert, from the first on, whose Position is not past
	// it, stopping at the first that is. Each Position is compared with the
	// index as saved, not with the running sum. A static with the index in
	// ECX in the executable. Named by behavior.
	static int Adjust_Tile_Index(int index);

	// gamemd 0x54A140 IsometricTileTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::IsotileType; }

	// Slot 12 (+0x30): the saved image's size.
	// gamemd 0x54A150 IsometricTileTypeClass::Size() const
	int Size() const override { return 0x30C; }

	// Slot 16 (+0x40).
	// gamemd 0x54A160 IsometricTileTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Slot 3 (+0x0C): {5AF2CE7A-0634-11D2-ACA4-006008055BB5} (0x7E95F0);
	// 0x80004003 (E_POINTER) for a null `id`.
	long GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14), wave 16b. Every LightConvertClass in
	// LightConvertClass::Array is deleted and its place nulled (the count
	// stays); then ObjectTypeClass::Load. On success the loading
	// constructor runs in place (ConstructNoInit), NextVariant is
	// swizzled, the converts' places are nulled once more and the cell
	// colours are built again from the image (BuildCellColors: Image is
	// null after ObjectTypeClass::Load, so they stay empty here). 0, or
	// the failure.
	long Load(IStream * stream) override;

	// Slot 6 (+0x18): ObjectTypeClass::Save; 0 for any success.
	long Save(IStream * stream, int clearDirty) override;

	// Slot 10 (+0x28): NextVariant is cleared when it is `object`, and
	// TileAnimIndex becomes -1 when it names `object` in
	// AnimTypeClass::Array (the index is not checked against the count).
	// AbstractTypeClass's body is not called.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 13 (+0x34): AbstractTypeClass's (called directly), then
	// ArrayIndex, MarbleMadnessTile, NonMarbleMadnessTile, unknown_2A0,
	// the count of CellColors, NextVariant's id (when there is one),
	// ToSnowTheater, ToTemperateTheater, TileAttachesTo, TileZAdjust,
	// unknown_2DC, Morphable, ShadowCaster, CellsAcross, CellsDown,
	// unknown_2EC and VariantCount. TileAnimIndex and TileOffset are not
	// counted.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 27 (+0x6C): the same copy as ObjectTypeClass's.
	// gamemd 0x549B50 IsometricTileTypeClass::vt_entry_6C(CoordStruct *, CoordStruct *) const
	CoordStruct * vt_entry_6C(CoordStruct * dest, CoordStruct * source) const override
	{
		*dest = *source;
		return dest;
	}

	// Slot 36 (+0x90): the cells of the tile that have a picture, as
	// offsets (index % CellsAcross, index / CellsAcross) in the file's
	// order, over the CellsAcross * CellsDown cells the type holds (the
	// low bytes the loader kept), ended by (0x7FFF, 0x7FFF); one static
	// list (0xAA0E3C) shared by every tile type. The file comes through
	// slot 39 (read when the type loads on demand). `includeBib` is not
	// read. Deliberate changes: without a file the original reads through
	// the null pointer (the list is just the end mark here), and the list
	// holds at most 119 cells and the mark (the original's static has 120
	// places before the next global, 0xAA101C, and writes on past them).
	CellStruct * GetFoundationData(bool includeBib) const override;

	// The saved image (see AbstractClass::Pack_Image): ObjectTypeClass's,
	// then this class's declared fields; CellColors' words go out with its
	// items as an id (its vtable word stays zero) and come back with
	// nothing: Load makes the list anew. NextVariant is an id until
	// swizzled.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// The loading constructor (inlined in Load, 0x549CD0 on):
	// ObjectTypeClass's (0x5F7320), then CellColors' (0x54A850 with no
	// items): an empty list that owns nothing, increment 10. What the list
	// held is dropped, not freed (in the original it is the saving
	// process's).
	void ConstructNoInit();

	// Every tile of the loaded theater, by tile index (CellClass::
	// IsoTileTypeIndex).
	static DynamicVectorClass<IsometricTileTypeClass *> Array; // 0xA8ED28

	// (?) The index in Array of the tile named `name` (ID, case-
	// insensitive; a static with the name in ECX), the first that
	// matches; 0xFFFF (not -1) when none does or the name is null. Named
	// by behavior; the building types' ToTile= goes through it.
	static int FindIndex(char const * name);

	// (?) For each cell of the tile file, in the file's order, a block of
	// 26 pixel values: the cell's two colours in 13 steps of brightness,
	// from the colours themselves to 1.4 times them (first colour, second
	// colour, first, second, ...). Null for a cell the tile does not have.
	// BuildCellColors fills it; the map preview reads it (PreviewClass::
	// GeneratePreviewImage through CellClass 0x47BDB0 and GetCellColors).
	// YRpp unk_2A4 (a vector of Color16Struct pointers). Named by behavior.
	DynamicVectorClass<unsigned short *> CellColors; // +0x2A4

	// The tile's index in Array (YRpp's name; the constructor's first
	// argument).
	int ArrayIndex = -1; // +0x294

	// YRpp's names (unk_ for the words it does not name); converted code
	// only saves them and counts them in the CRC.
	int MarbleMadnessTile = 0;    // +0x298
	int NonMarbleMadnessTile = 0; // +0x29C
	int unknown_2A0 = 0;          // +0x2A0
	int ToSnowTheater = 0;        // +0x2C0
	int ToTemperateTheater = 0;   // +0x2C4
	int unknown_2DC = 0;          // +0x2DC
	bool AllowToPlace = false;    // +0x2E2 YRpp: "default true"
	bool RequiredByRMG = false;   // +0x2E3
	int unknown_2EC = 0;          // +0x2EC
	// (?) How many cells of the map show this tile (YRpp unk_308):
	// LoadMapTiles counts them and frees the files of tiles no cell
	// shows; ClearUseCounts empties the counts.
	int unknown_308 = 0;          // +0x308

	// The animation that plays on the tile (the tile set's Tile%02dAnim
	// keys; YRpp's names): the animation type's index in
	// AnimTypeClass::Array (-1 for none), its offset on the screen in
	// pixels, which cell of the tile it is attached to (-1 for none) and
	// its ZAdjust. CellClass::RecalcAttributes makes the animation.
	int TileAnimIndex = -1;  // +0x2C8
	Point2D TileOffset{};    // +0x2CC  YRpp: TileXOffset, TileYOffset
	int TileAttachesTo = -1; // +0x2D4
	int TileZAdjust = 0;     // +0x2D8

	// (?) The next tile of a chain of look-alikes that starts at this tile
	// (YRpp unk_2BC), and how many tiles the chain has (YRpp unk_2F0,
	// "default 1"). Named by behavior: GetVariant walks the chain.
	IsometricTileTypeClass * NextVariant = nullptr; // +0x2BC
	int VariantCount = 0;                           // +0x2F0

	// Whether the tile may be replaced by another (the tile set's Morphable
	// key): a building that turns into a tile (ToTile) goes only on such.
	bool Morphable = false; // +0x2E0

	// Whether the tile darkens what flies over the cells behind it (the
	// tile set's ShadowCaster key; YRpp's name).
	bool ShadowCaster = false; // +0x2E1

	// (?) The low byte of the tile file's two cell counts, as the loader
	// last read them (YRpp unk_2E4, unk_2E8). Named by behavior.
	int CellsAcross = 0; // +0x2E4
	int CellsDown = 0;   // +0x2E8

	// (?) Whether the tile file is read when it is first asked for (YRpp
	// unk_2F4, "like always true"; the constructor clears it). Named by
	// behavior, after BuildingTypeClass's field of the same use.
	bool DemandLoad = false; // +0x2F4

	// The tile file's name (YRpp's name; its size there is 0xE, the next
	// field the executable writes is +0x305).
	char FileName[0x10] = {}; // +0x2F5

	// Whether units may dig through this tile (the tile set's
	// AllowBurrowing key). YRpp's name; the executable reads +0x305
	// (CellClass::CanBurrowHere).
	bool AllowBurrowing = false; // +0x305

	// Whether ore may spread onto this tile (the tile set's AllowTiberium
	// key). YRpp's name; its layout puts the field at +0x304, the
	// executable reads +0x306 (CellClass::CanTiberiumGerminate).
	bool AllowTiberium = false; // +0x306

	// Slot 39 (+0x9C): the tile file, Image (+0xA4). Without one, a type
	// that loads on demand reads its file first (LoadTileFile). The
	// original is not const; the base's slot is declared const, hence the
	// cast in the body.
	SHPStruct * GetImage() const override;

	IsoTileFile const * GetTileFile() const { return reinterpret_cast<IsoTileFile const *>(GetImage()); }

	// (?) Reads the file FileName names (through CCFileClass: from disk or
	// from the archives) and makes it the type's image; an image already
	// there is freed first, whoever owns it. CellsAcross and CellsDown get
	// the low byte of the file's two counts, the cells' offsets become
	// pointers and the cells' colours are built (BuildCellColors). Returns
	// the file's size. Named by behavior.
	//
	// Only the cells below CellsAcross * CellsDown (the low bytes) get a
	// pointer, although every reader goes by the product of the full
	// counts; an offset of 0 is no cell.
	//
	// Deliberate changes, where the original reads or points outside its
	// block: a file that ends before its header (16 bytes) or its table of
	// offsets does, or whose counts multiply to less than 0, leaves no
	// image; a cell whose 0x34 bytes of header do not lie in the file, and
	// a cell beyond the low bytes' product, is absent (null) instead of a
	// pointer to wherever its offset leads.
	int LoadTileFile();

	// (?) Frees the blocks of CellColors, empties it and fills it again
	// from the image (Image itself, not slot 39): one entry per cell of
	// the file. Each colour is blended from itself toward itself times 1.4
	// (channels held to 255) by step / 12 for the steps 0 to 12 and packed
	// into a pixel with the display's shift counts. Quirk kept: under the
	// game's chopped arithmetic 12 * (1.0 / 12) stored as a float is one
	// bit short of 1, so the last step stops one short of the brightened
	// colour in every channel that changed. Without an image the original
	// reads the counts through the null pointer; the vector is just left
	// empty here. Named by behavior.
	void BuildCellColors();

	// (?) Whether the tile file has a picture for cell `subTile`. With
	// `load` the file is read first when there is none and the type loads
	// on demand; quirk kept: without `load` it is read all the same,
	// because the file is asked for through slot 39. False without a file
	// and for an index at or past the file's cell count. A negative index
	// is not checked: the four slots before the table are the header's
	// own ints in the original's block, so -1 to -4 answer whether the
	// cell height, the cell width, the count down and the count across
	// are not 0 (kept); below that the original reads before its block
	// (false here). Named by behavior.
	bool HasCell(int subTile, bool load);

	// (?) Whether the type has its tile file, reading it first when there
	// is none and the type loads on demand. Named by behavior.
	bool HasTileFile();

	// (?) The tile files a map needs, read before it is shown (a static
	// with `all` in CL and `rmg` in DL). Unless `all`, each cell of the
	// map (the cell walk) first counts one use (unknown_308) of the tile
	// it shows: the clear tile (ClearTile, at GetTileVariant's variant)
	// for a cell without a tile or with an index past Array; else the
	// cell's tile at variant 0 when its chain has one tile, otherwise at
	// bit 13 of the cell's Flags when the tile's cell picture has flag 4
	// (GetCellFlag4), at GetTileVariant's variant when not (the variant
	// walk is GetVariant's). Then every tile of every chain that loads on
	// demand and names a file: with `all`, a use or (with `rmg`)
	// RequiredByRMG its file is read when it has none (LoadTileFile);
	// otherwise a file it has is freed (Image null, ImageAllocated
	// cleared). Game::CallBack runs between the chains whenever the
	// system clock's countdown (one tick, then four) runs out. Logs the
	// files read and their size in Kb (Debug::Log). Named by behavior.
	//
	// Deliberate change: a negative tile index (the original reads
	// before the array) is the clear tile's, like one past it.
	static void LoadMapTiles(bool all, bool rmg);

	// (?) Every tile's use count (unknown_308), along every chain, back
	// to 0. Named by behavior.
	static void ClearUseCounts();

	// (?) The two pixel values (first colour, second colour) of cell
	// `subTile` at brightness step `level`, in CellColors; the file is
	// read first as in HasTileFile. The original checks nothing and hands
	// out `block + 4 * level` whatever the block and the level; null here
	// where that points outside a block: no such entry, a cell the tile
	// does not have, a level outside 0 to 12 (the callers pass
	// CellClass::Level, so levels 13 and 14 read behind the block in the
	// original). Named by behavior.
	unsigned short const * GetCellColors(int subTile, int level);

	// (?) What the tile file says about cell `subTile` of the tile (the
	// index is taken modulo the tile's cell count; a file without cells
	// divides by zero, as the original does). Without a file, or where the
	// tile has no such cell: Clear, 0 and no change to the outputs (false).
	// Named by behavior.
	//
	// The ground kind, through LandKinds.
	LandType GetLandType(int subTile) const;
	// The ramp kind.
	int GetRampKind(int subTile) const;
	// The size of the cell's picture: the file's cell width and height,
	// the height grown by the extra picture's rise above the cell's when
	// the cell has one. True with a file (also for an absent cell).
	bool GetCellSize(int subTile, int * width, int * height) const;

	// (?) Bit 2 of the flags of cell `subTile` (the index modulo the tile's
	// cell count, as above); false without a file or without that cell.
	// Named by behavior: what the bit means is not known from the
	// converted code (the map preview asks it).
	bool GetCellFlag4(int subTile) const;

	// (?) The tile `variant` steps along the NextVariant chain from this
	// one; a step count of VariantCount or more is first taken modulo
	// VariantCount. The chain is not checked: a null link is followed.
	// Deliberate change: with VariantCount 0 (a division fault in the
	// executable) the count is used as it is. Named by behavior.
	IsometricTileTypeClass * GetVariant(int variant);

	// (?) For a tile of a ShadowCaster set: the cells, as offsets from a
	// cell holding this tile, that it darkens for things in the air
	// (CellClass::RecalcAttributes sets CellFlag::DrawDarkenIfInAir on
	// them): entry ArrayIndex - first of a table of 40 lists for the first
	// of ShadowCasterSets whose first tile is at most 39 before this one.
	// A list ends at (0x7FFF, 0x7FFF); its unused places hold the zero
	// cell, at which the reader stops as well. Null for a tile that casts
	// no shadow or belongs to no such set. Named by behavior.
	CellStruct const * GetShadowCells() const;

	// (?) The first tile of each tile set with ShadowCaster=yes, in the
	// theater INI's order, 0 for the places not used (five ints at
	// 0xAA102C; the tile loader 0x545150, not converted, fills them).
	// Named by behavior.
	static int ShadowCasterSets[5]; // 0xAA102C

	// (?) The LandType of each ground kind a tile file names (16 ints at
	// 0x8288E4). Named by behavior.
	static LandType const LandKinds[16]; // 0x8288E4

	// (?) The depth shapes of the four plain ramps (slopes 1 to 4), made
	// by the tile loader 0x545150 (not converted) and freed at shutdown;
	// CellClass::DrawOverlay cuts ore and veins on a ramp with them. Null
	// until made. Named by behavior.
	static SHPStruct * SlopeDepthShapes[4]; // 0xAA1060

	static int RampBase;          // 0xABC1D8
	static int RampSmooth;        // 0xAA1058
	static int GreenTile;         // 0xAA0E18
	static int PaveTile;          // 0xABC2B0
	static int MiscPaveTile;      // 0xAA10A4
	static int ClearToSandLat;    // 0xAA0E24
	static int ClearToGreenLat;   // 0xAA0748
	static int BridgeSet;         // 0xAA0E28
	static int WoodBridgeSet;     // 0xABAD1C
	static int CliffSet;          // 0xAA1020
	static int ShorePieces;       // 0xABAD28
	static int WaterSet;          // 0xAA0738
	static int WaterfallEast;     // 0xAA073C
	static int WaterfallWest;     // 0xABB110
	static int WaterfallNorth;    // 0xAA10A0
	static int WaterfallSouth;    // 0xAA1050
	static int CliffRamps;        // 0xABBEBC
	static int PavedRoads;        // 0xABBEC8
	static int PavedRoadEnds;     // 0xABBEC4
	static int Medians;           // 0xAA0E20
	static int DestroyableCliffs; // 0xABC2C8
	// The first tile of the [General] SlopeSetPieces set (the tile loader
	// 0x545150 reads the key): MapClass::DestroyCliff lays the collapsed
	// cliff's slope from it.
	static int SlopeSetPieces;    // 0xABC1F8
	static int WaterCliffs;       // 0xAA101C
	static int WaterCaves;        // 0xABAD24
	static int DirtRoadJunction;  // 0xABAD20
	static int DirtRoadCurve;     // 0xABC1D4
	static int DirtRoadStraight;  // 0xAA10AC
	static int PavedRoadSlopes;   // 0xAA1094
	static int ClearTile;         // 0xAA10B0
	static int RoughTile;         // 0xABC2B8
	static int SandTile;          // 0xABB104
	static int ClearToRoughLat;   // 0xAA1134
	static int ClearToPaveLat;    // 0xAA10A8
	static int WaterBridge;       // 0xAA1090
	static int Tunnels;           // 0xAA1054
	static int TrackTunnels;      // 0xABB108
	static int DirtTunnels;       // 0xAA10B4
	static int DirtTrackTunnels;  // 0xABAD2C

	// The theater INI's [General] BridgeTopLeft1 .. BridgeMiddle2: the
	// tile sets the high bridges are laid and taken apart with (the loader
	// 0x545150 reads each with the default -1). The four heads come in two
	// variants, the middle pieces too.
	static int BridgeTopLeft1;     // 0xABC2B4
	static int BridgeTopLeft2;     // 0xAA1130
	static int BridgeBottomRight1; // 0xABC1E8
	static int BridgeBottomRight2; // 0xAA0E38
	static int BridgeTopRight1;    // 0xAA1548
	static int BridgeTopRight2;    // 0xAA0740
	static int BridgeBottomLeft1;  // 0xABC1D0
	static int BridgeBottomLeft2;  // 0xAA1540
	static int BridgeMiddle1;      // 0xABAD30
	static int BridgeMiddle2;      // 0xAA1028
};
