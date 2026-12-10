#pragma once

#include "runtime/vectorclass.h"
#include "types/objecttypeclass.h"

enum class LandType : int;
class LightConvertClass;
class Surface;

// (?) One cell's picture in a tile file, as far as converted code reads it
// (0x34 bytes of header before the pixels: the diamond's 900 pixels, one
// byte each, row by row, then whatever the offsets name). Named by
// behavior. The file's
// cells lie at any byte offset, so the struct is packed to an alignment of
// 1 (its fields keep their offsets).
#pragma pack(push, 1)
struct IsoTileCellImage
{
	int X = 0;                 // +0x00  (?) the picture's left within the tile
	int Y = 0;                 // +0x04  (?) the picture's top within the tile
	int ExtraOffset = 0;       // +0x08  (?) the extra picture's pixels, from the cell's start
	int DepthOffset = 0;       // +0x0C  (?) the diamond's depth bytes, from the cell's start
	int ExtraDepthOffset = 0;  // +0x10  (?) the extra picture's depth bytes, from the cell's start
	int ExtraX = 0;            // +0x14  (?) the left of the extra picture
	int ExtraY = 0;            // +0x18  (?) the top of the extra picture (what rises above the diamond)
	int ExtraWidth = 0;        // +0x1C  (?) the extra picture's width
	int ExtraHeight = 0;       // +0x20  (?) and height
	unsigned Flags = 0;        // +0x24  bit 0: (?) the cell has an extra picture; bit 1: (?) depth bytes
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
// has none. The tile loader (LoadTiles, gamemd 0x545150) reads them from
// [General] of the theater INI; each name here is that INI key, which is
// also how the executable's strings name them. Addresses are the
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
	// are in runtime/lowervectors.cpp). The tile loader (LoadTiles,
	// 0x545150) makes one (operator new(8)) for each tile set whose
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

	// (?) The theater's tiles read anew (a static: `theater` in ECX,
	// `demandLoad` in DL; MouseClass::Load and DisplayClass's scenario
	// reader call it with the scenario's theater and true). Named by
	// behavior. In order:
	// - ShadowCasterSets emptied; ShadowShape freed and read again whole
	//   from C_SHADOW.SHP; TileInserts' entries freed and the vector
	//   emptied; the four SlopeDepthShapes freed and read again from
	//   SLOP01Z.<ext> .. SLOP04Z.<ext> (the theater's Extension);
	// - every tile type in Array deleted, the first of the array each time
	//   (the deleting destructor, which takes it out);
	// - ISO<ext>.PAL, when it exists, read into FileSystem::ISOx_PAL (0x300
	//   bytes, each shifted left by 2); LightConvertClass::ResetAll;
	// - the theater INI, <ControlFileName>MD.INI, read: of [General] the
	//   forty-seven set keys (default -1, DestroyableCliffs -2) and the ten
	//   Bridge* keys (straight into their globals); every set global -1
	//   (DestroyableCliffs -2) meanwhile;
	// - then [TileSet0000], [TileSet0001], ... in turn until one has no
	//   TilesInSet (or it is -1). For set n first SetStarts[SetCount++]
	//   gets the tiles made so far, and each set global whose key is n
	//   gets it as well (also for the missing set that ends the walk).
	//   LastTilesInSet, when given and not TilesInSet, adds a
	//   TileInsertType {saved count + LastTilesInSet, TilesInSet -
	//   LastTilesInSet} and the saved count grows by LastTilesInSet only
	//   (else by TilesInSet). The set's keys: SetName (default "No Name",
	//   64 bytes), FileName (64), MarbleMadness and NonMarbleMadness
	//   (0xFFFF), Morphable, AllowToPlace (true), AllowBurrowing (true),
	//   AllowTiberium, RequiredForRMG, ToSnowTheater and
	//   ToTemperateTheater (-1), ShadowCaster (which puts the set's first
	//   tile in ShadowCasterSets) and, for a ShadowCaster, ShadowTiles;
	// - each tile t (1 on) of the set is a chain of look-alikes: the files
	//   <FileName><tt> (tt "%02d"), then <FileName><tt>a, b, ... with the
	//   theater's Extension, else (unless NonMarbleMadness is 0) with the
	//   theater's MMExtension (".MMT" for theater -1), ".TEM", ".URB".
	//   With `demandLoad` a file is only asked whether it exists
	//   (CCFileClass) and its name kept in FileName for a later read;
	//   without, it is taken from the archives (MixFileClass::Retrieve)
	//   and becomes the image. The first tile is made whether a file is
	//   found or not and joins Array; the chain goes on while files are
	//   found, each further tile made only for a file found, unlisted, with
	//   the first tile's ArrayIndex, hung on the previous one's
	//   NextVariant. A tile's ID is the file's base name, its Name "%.28s
	//   %02d" of SetName and t; the set's keys go into its fields
	//   (ToSnowTheater and ToTemperateTheater, and the animation, only the
	//   first's), ShadowCaster only when ShadowTiles is not 0, DemandLoad
	//   with `demandLoad`, unknown_2A0 the set's first tile, CellColors
	//   emptied; a [SetName] section gives the first tile its animation
	//   (Tile<tt>Anim through AnimTypeClass::FindOrAllocate, then
	//   Tile<tt>XOffset, YOffset, AttachesTo, ZAdjust over the fields' own
	//   values). The first tile without an image has no cells across or
	//   down. A chain of n tiles has VariantCount n, n - 1, .. 2 along it
	//   and the last keeps 1 (quirk kept: n is taken as a signed char);
	// - at the end every tile of Array has a MarbleMadness and a
	//   NonMarbleMadness other than 0xFFFF turned from a set number into
	//   SetStarts[that set] + (ArrayIndex - unknown_2A0); for the lunar
	//   theater (5) ShorePieces, WaterSet, CliffSet, WaterCliffs,
	//   WaterBridge, BridgeSet and WoodBridgeSet become -1 again.
	// Game::CallBack runs before a set whenever the system clock's
	// countdown (four ticks) has run out.
	//
	// As in the executable, a null first entry of Array is passed over for
	// ever (FIX IsoTileLoadNullEntry: taken out); a theater outside 0 to 5
	// reads beside the theater table (FIX IsoTileTheaterBound: empty
	// theater parts); SetStarts and ShadowCasterSets are written on past
	// 256 and 5 places (FIX IsoTileSetStartsBound, IsoTileCasterSetsBound),
	// and a MarbleMadness or NonMarbleMadness outside 0 to 255 reads beside
	// the table (FIX IsoTileMarbleMadnessBound: left as it is). Modelling:
	// a tile file the archives hold is used through a host block (see
	// IsoTileFile, LoadTileFile) made once per file and kept, where the
	// original turns the archive's own offsets into pointers in place (the
	// host's pointers are wider than the offsets); a file shorter than its
	// header or its table is read past its end (FIX IsoTileFileBounds: no
	// image).
	static void LoadTiles(int theater, bool demandLoad);

	// The destructor (slot 8, the deleting variant 0x54A170 around the
	// destructor 0x544A70): the expired pointer is announced
	// (AbstractClass::AnnounceExpiredPointer, `removed`; a type, so the
	// rules hear of it too), the next variant deleted (and with it the
	// rest of the chain), the type taken out of Array and of the
	// invalid-type notification list, the CellColors blocks freed, then
	// the list itself and ObjectTypeClass's part go. LoadTiles deletes
	// every tile of Array this way.
	~IsometricTileTypeClass() override;

	// (?) The first tile of each tile set in the order the loader met the
	// sets ([TileSet%04d] n at place n), and how many it met, the missing
	// set that ends the walk included. Named by behavior.
	static int SetStarts[256]; // 0xAA1140
	static int SetCount;       // 0xABC558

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
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14), wave 16b. Every LightConvertClass in
	// LightConvertClass::Array is deleted and its place nulled (the count
	// stays); then ObjectTypeClass::Load. On success the loading
	// constructor runs in place (ConstructNoInit), NextVariant is
	// swizzled, the converts' places are nulled once more and the cell
	// colours are built again from the image (BuildCellColors: Image is
	// null after ObjectTypeClass::Load, so they stay empty here). 0, or
	// the failure.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): ObjectTypeClass::Save; 0 for any success.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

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

	// Slot 32 (+0x80), YRpp SpawnAtMapCoords: a new tile of this type at
	// `mapCoords` (IsometricTileClass's constructor puts it there unless
	// that is the zero cell); true when one was made. The owner is not
	// read.
	bool SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner) override;

	// Slot 35 (+0x8C), YRpp CreateObject: a type without its file
	// (Image null) that loads on demand reads it first (LoadTileFile);
	// then a new tile of this type at the zero cell (the CellStruct at
	// 0xAA105C), so in limbo; null when out of memory. The owner is not
	// read.
	ObjectClass * CreateObject(HouseClass * owner) override;

	// Slot 36 (+0x90): the cells of the tile that have a picture, as
	// offsets (index % CellsAcross, index / CellsAcross) in the file's
	// order, over the CellsAcross * CellsDown cells the type holds (the
	// low bytes the loader kept), ended by (0x7FFF, 0x7FFF); one static
	// list (0xAA0E3C) shared by every tile type. The file comes through
	// slot 39 (read when the type loads on demand). `includeBib` is not
	// read. Without a file the executable reads through the null pointer,
	// and it writes on past the static's 120 places (before the next
	// global, 0xAA101C) for a tile of more cells (FIX
	// IsoTileFoundationBound: just the end mark without a file, at most
	// 119 cells and the mark).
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
	// As in the executable, a file that ends before its header (16 bytes)
	// or its table of offsets is read past its end (the bytes there left
	// uninitialized), a cell's offset becomes a pointer to wherever it
	// leads, and a cell beyond the low bytes' product keeps its offset as
	// the pointer (FIX IsoTileFileBounds: no image for such a file or for
	// counts that multiply to less than 0, and no cell whose 0x34 bytes of
	// header do not lie in the file or that lies beyond the low bytes'
	// product). Bytes a short read does not deliver stay as the heap held
	// them (FIX IsoTileReadZeroed, see LoadTileFile), and a name that
	// fills FileName runs on into the fields behind it (FIX
	// IsoTileNameUnterminated, see LoadTileFile).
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
	// A negative tile index reads before the array, as in the executable
	// (FIX IsoTileMapTileNegative: the clear tile's, like one past it).
	static void LoadMapTiles(bool all, bool rmg);

	// (?) Every tile's use count (unknown_308), along every chain, back
	// to 0. Named by behavior.
	static void ClearUseCounts();

	// (?) The two pixel values (first colour, second colour) of cell
	// `subTile` at brightness step `level`, in CellColors; the file is
	// read first as in HasTileFile. Nothing is checked: `block + 4 *
	// level` is handed out whatever the block and the level (the callers
	// pass CellClass::Level, so levels 13 and 14 read behind the block).
	// (FIX IsoTileCellColorsBound: null where that points outside a
	// block: no such entry, a cell the tile does not have, a level outside
	// 0 to 12.) Named by behavior.
	unsigned short const * GetCellColors(int subTile, int level);

	// (?) One pixel value of CellColors: entry `subTile`, brightness step
	// `level`, the second colour with `second` (word 2 * level + second
	// of the block). Unlike GetCellColors the file is not read first, and
	// nothing is checked (FIX IsoTileCellColorBound: 0 for an entry
	// outside the list, a null block or a level outside 0 to 12). No
	// caller in the executable. Named by behavior.
	unsigned short GetCellColor(int subTile, int level, bool second);

	// (?) Draws cell `subTile` (taken modulo the file's cell count) into
	// the 8-bit block `*pixels` of `width` by `height` bytes: the block
	// cleared first; the cell's diamond copied through the 60 by 30 mask
	// (CellMask, walked straight on for the file's cell width times its
	// height, one source pixel per mask byte that is not a space), below
	// the rise of its extra picture (Y - ExtraY rows) when it has one;
	// then the extra picture's non-zero pixels from row 0, ExtraX - X
	// across. True without a tile file (the block cleared); false for a
	// cell the tile lacks, a cell wider or taller (with the rise) than the
	// block, or as soon as a write would reach the block's end (what is
	// written stays). The second size check asks slot 39 again. A file
	// cell larger than the mask reads on past it (FIX IsoTileMaskBound:
	// bytes past the mask count as spaces). No caller in the executable.
	// Named by behavior.
	bool DrawCellToBuffer(int subTile, unsigned char * const * pixels, int width, int height);

	// (?) How far the cell's extra picture rises above its diamond:
	// ExtraY - Y (not positive for a rise) when the file has the cell and
	// the cell has an extra picture, else 0. A negative index is not
	// checked (garbage in the original). No caller in the executable.
	// Named by behavior.
	int GetExtraRise(int subTile);

	// (?) The pixel offset of cell (x, y) of a tile from its first cell:
	// x * 60 / 2 - y * 60 / 2 across, x * 30 / 2 + y * 30 / 2 down (each
	// half divided toward zero; a __fastcall writing *px and *py in that
	// order, so with px == py the second sum adds to the first). No
	// caller in the executable. Named by behavior.
	static void CellToPixel(int x, int y, int * px, int * py);

	// (?) ShadowShape and the four SlopeDepthShapes made null, nothing
	// freed. No caller in the executable. Named by behavior.
	static void ForgetTheaterShapes();

	// The 60 by 30 diamond of a cell picture (0x828924): '\xDB' inside,
	// spaces outside, the last row empty; 1,800 bytes and the string's
	// end.
	static char const CellMask[1801];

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
	// With VariantCount 0 the executable divides by zero (FIX
	// IsoTileVariantNoCount: the count is used as it is). Named by
	// behavior.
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

	// (?) Cell `subTile` (modulo the tile's cell count) of the tile
	// `variant` steps along the NextVariant chain (GetVariant's code)
	// drawn on the 16-bit `surface` with its top left corner at (`x`,
	// `y`), within `clip`; nothing without `convert`, on a surface of
	// another depth, without a picture or without that cell. A pixel is
	// FullColorData of `convert` at the alpha table of its ShadeCount
	// (AlphaLightingRemapClass, row `intensity` * 261 / 2048, at most 254)
	// at the alpha buffer's word, or'd with the picture's byte. The
	// diamond is 60 x 29 pixels, its rows cut by a mask table made on the
	// first call. With `depth` and a cell with depth bytes, a pixel is
	// drawn only where its depth (the byte plus an adjust from the depth
	// buffer's top, `y`, the cell height and `level`) is not greater than
	// the depth buffer's word, which it then takes; and the diamond can be
	// drawn otherwise: `fill` writes depth 0 and the colour `color` / 2
	// (half-bright) everywhere, `blank` only depth 0xFFFF, `shroud` depth 0
	// and, without the rules' BlendedFog, `color` / 2 on every other pixel
	// (a checker board), with it each pixel already nearer than 0 darkened
	// to half plus that colour. Last, without those three, the cell's extra
	// picture (bit 0 of its flags) is drawn where its pixels are not 0, at
	// its place relative to the cell's picture, depth tested like the
	// diamond. The alpha and depth buffers are walked as rings when the
	// area reaches their end. CellClass::DrawTile passes (true, variant,
	// false, false, false, 0) for the last six, CellClass::DrawBlankTile
	// (true, 0, false, true, false, 0). Named by behavior.
	void DrawCell(LightConvertClass * convert, int subTile, Surface * surface, int x, int y, RectangleStruct clip,
		int level, int intensity, bool depth, int variant, bool fill, bool blank, bool shroud, int color);

	// (?) Whether DrawCell's mask tables are made (0xABC55D; set by its
	// first call). Named by behavior.
	static bool CellTablesMade;

	// (?) DrawCell's mask tables, made from the diamond's rows (start
	// column s and width w of row r, and the row's first pixel o in the
	// picture), for a first visible column c and a last visible column l:
	// [r * 60 + c] the pixels of the row left out before the first drawn
	// one, max(s - c, 0); the drawn pixel's offset in the picture, o +
	// max(c - s, 0); [l][r * 60 + c] the count drawn, min(s + w - 1, l) -
	// max(c, s) + 1, at least 0. Named by behavior.
	static unsigned char CellColumnSkip[29 * 60];    // 0xAA074C
	static unsigned short CellPixelOffset[29 * 60];  // 0xABB120
	static unsigned char CellRuns[60][29 * 60];      // 0xAA154C

	// (?) The cliff shadow that goes with cell `subTile` of the tile, drawn
	// from ShadowShape on `surface` within `clip`. A tile among the ten of
	// either slope set (SlopeSetPieces, then SlopeSetPieces2) takes its
	// entry of the slope sets' table (two of the ten have a shadow: tile 4
	// for cell 6, tile 6 for cell 1); any other tile only when it is a
	// ShadowCaster, its entry of the shadow sets' table (as GetShadowCells
	// finds it; every entry is empty). An entry draws only for its own cell
	// and when it names a frame: frame - 1 of the shape at (`x` + the
	// entry's x + 30, `y` + the entry's y + 15), moved by the view's corner
	// and made relative to `clip`'s corner, flags 0x4601, depth adjust
	// `zAdjust`, through the first LightConvertClass, read unchecked: with
	// none at all the first place of the empty vector (FIX
	// IsoTileShadowNoConvert: nothing is drawn). Named by behavior.
	void DrawCliffShadow(int subTile, Surface * surface, int x, int y, RectangleStruct clip, int zAdjust) const;

	// (?) The cliff shadows' shape, C_SHADOW.SHP as the tile loader
	// (LoadTiles, 0x545150) reads it whole; null until then. Named by
	// behavior.
	static SHPStruct * ShadowShape; // 0xABC554

	// (?) The first tile of the second slope set ([General] key read by
	// the tile loader, -1 when the theater has none): DrawCliffShadow
	// treats its ten tiles as SlopeSetPieces'. Named by behavior.
	static int SlopeSetPieces2; // 0xAA1098

	// (?) The first tile of each tile set with ShadowCaster=yes, in the
	// theater INI's order, 0 for the places not used (five ints at
	// 0xAA102C; the tile loader LoadTiles, 0x545150, fills them).
	// Named by behavior.
	static int ShadowCasterSets[5]; // 0xAA102C

	// (?) The LandType of each ground kind a tile file names (16 ints at
	// 0x8288E4). Named by behavior.
	static LandType const LandKinds[16]; // 0x8288E4

	// (?) The depth shapes of the four plain ramps (slopes 1 to 4), made
	// by the tile loader (LoadTiles, 0x545150) and freed at shutdown;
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
	// The sets only the loader names so far.
	static int MMRampBase;        // 0xAA109C
	static int HeightBase;        // 0xAA0744
	static int BlackTile;         // 0xABC2CC
	static int MonorailSlopes;    // 0xAA1024
	static int RoughGround;       // 0xAA0E1C
	static int DirtRoadSlopes;    // 0xABBEC0
	static int Rocks;             // 0xABB10C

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
