// IsometricTileTypeClass's tile loader (wave 19b, lower range): the
// theater's tile sets, their tile types and the tile files read anew.
#include "isotiletype/isometrictiletypeclass.h"

#include "animtype/animtypeclass.h"
#include "convert/bytepalette.h"
#include "file/ccfileclass.h"
#include "game/game.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "lighting/lightconvertclass.h"
#include "mix/mixfileclass.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "theater/theater.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <vector>

int IsometricTileTypeClass::SetStarts[256] = {}; // 0xAA1140
int IsometricTileTypeClass::SetCount = 0;        // 0xABC558
int IsometricTileTypeClass::MMRampBase = 0;      // 0xAA109C
int IsometricTileTypeClass::HeightBase = 0;      // 0xAA0744
int IsometricTileTypeClass::BlackTile = 0;       // 0xABC2CC
int IsometricTileTypeClass::MonorailSlopes = 0;  // 0xAA1024
int IsometricTileTypeClass::RoughGround = 0;     // 0xAA0E1C
int IsometricTileTypeClass::DirtRoadSlopes = 0;  // 0xABBEC0
int IsometricTileTypeClass::Rocks = 0;           // 0xABB10C

namespace {

static_assert(sizeof(BytePalette) == 0x300, "the theater palette's 256 colours of three bytes");

// _makepath(name, null, null, file, extension) (0x7C9FF0): the name, a dot
// unless the extension begins with one, the extension; nothing after the
// name for an empty extension.
void MakePath(char * name, char const * file, char const * extension)
{
	std::strcpy(name, file);
	if (extension[0] != '\0' && extension[0] != '.') {
		std::strcat(name, ".");
	}
	std::strcat(name, extension);
}

// The whole file `name` in a new block (CCFileClass 0x4739F0: the size,
// operator new of it, the read). A size below 0 is read as 0 here.
SHPStruct * ReadWhole(char const * name)
{
	CCFileClass file(name);
	int const size = file.GetFileSize(); // 0x473C00
	void * const block = ::operator new(size > 0 ? static_cast<std::size_t>(size) : 0);
	file.ReadBytes(block, size); // 0x473B10
	return static_cast<SHPStruct *>(block);
}

unsigned ReadDword(unsigned char const * bytes)
{
	return static_cast<unsigned>(bytes[0]) | static_cast<unsigned>(bytes[1]) << 8
		| static_cast<unsigned>(bytes[2]) << 16 | static_cast<unsigned>(bytes[3]) << 24;
}

// The host blocks of the tile files taken from the archives, by the
// archive data they were made from. The original turns the file's offsets
// into pointers in place, in the archive's own copy (an offset that is not
// 0 and lies below the copy's address gets that address added, for every
// cell of the product of the full counts), so every tile type that takes
// the same file shares the one image; the archive's copy is never freed.
// Here each such file gets one block laid out as LoadTileFile's (the
// header, a host pointer per cell, the file as it is), made the first
// time and kept for the program's life (modelling: the host's pointers are
// wider than the file's offsets). The header, the table and the cells'
// headers are read wherever they lie, past the file in the archive's
// memory as in place (FIX IsoTileFileBounds, as in LoadTileFile: a cell
// whose 0x34 bytes of header do not lie in the file is absent, a file
// shorter than its header or its table gives no block).
std::map<void const *, IsoTileFile *> & ArchiveBlocks()
{
	static std::map<void const *, IsoTileFile *> blocks;
	return blocks;
}

IsoTileFile * ArchiveBlock(void const * data, char const * name)
{
	std::map<void const *, IsoTileFile *> & blocks = ArchiveBlocks();
	auto const known = blocks.find(data);
	if (known != blocks.end()) {
		return known->second;
	}
	// The data's size: the file's as CCFileClass, which Retrieve read it
	// through, gives it.
	CCFileClass file(name);
	int const size = file.GetFileSize();
	std::size_t const bytes = size > 0 ? static_cast<std::size_t>(size) : 0;
	unsigned char const * const raw = static_cast<unsigned char const *>(data);
	IsoTileFile * result = nullptr;
	bool header = true;
	if constexpr (Fixes::Enabled) {
		header = bytes >= 0x10; // FIX IsoTileFileBounds (the header past the file)
	}
	if (header) {
		int const cells = static_cast<int>(ReadDword(raw + 4) * ReadDword(raw));
		bool table = true;
		if constexpr (Fixes::Enabled) {
			table = cells >= 0 && static_cast<std::size_t>(cells) <= (bytes - 0x10) / 4; // FIX IsoTileFileBounds
		}
		if (table) {
			std::size_t const tableBytes = static_cast<std::size_t>(cells) * sizeof(IsoTileCellImage *);
			unsigned char * const block = static_cast<unsigned char *>(::operator new(0x10 + tableBytes + bytes));
			std::memcpy(block, raw, 0x10);
			unsigned char * const copy = block + 0x10 + tableBytes;
			std::memcpy(copy, raw, bytes);
			IsoTileCellImage ** const table = reinterpret_cast<IsoTileCellImage **>(block + 0x10);
			for (int index = 0; index < cells; ++index) {
				unsigned const offset = ReadDword(raw + 0x10 + 4 * static_cast<std::size_t>(index));
				IsoTileCellImage * cell = nullptr;
				bool inside = offset != 0;
				if constexpr (Fixes::Enabled) {
					inside = inside && bytes >= sizeof(IsoTileCellImage)
						&& offset <= bytes - sizeof(IsoTileCellImage); // FIX IsoTileFileBounds
				}
				if (inside) {
					cell = reinterpret_cast<IsoTileCellImage *>(copy + offset); // wherever it leads
				}
				table[index] = cell;
			}
			result = reinterpret_cast<IsoTileFile *>(block);
		}
	}
	blocks.emplace(data, result);
	return result;
}

// The tile's image taken from the archives' `data` (null for none): the
// image, the low bytes of the two counts and the cells' colours; without an
// image a first tile (`first`) has no cells across or down. A file the
// host block cannot be made of gives no image under FIX IsoTileFileBounds
// (see ArchiveBlock).
void TakeImage(IsometricTileTypeClass * type, void const * data, char const * name, bool first)
{
	IsoTileFile * const block = data != nullptr ? ArchiveBlock(data, name) : nullptr;
	type->Image = reinterpret_cast<SHPStruct *>(block); // +0xA4
	if (block == nullptr) {
		if (first) {
			type->CellsAcross = 0; // +0x2E4
			type->CellsDown = 0;   // +0x2E8
		}
		return;
	}
	unsigned char const * const raw = static_cast<unsigned char const *>(data);
	type->CellsAcross = raw[0]; // the low byte only, of both
	type->CellsDown = raw[4];
	type->BuildCellColors(); // 0x549E90
}

// The display name: the first 48 characters (strncpy into a buffer of 0x31
// whose last byte is cleared), the 0x31 bytes copied to Name (+0x64).
void SetName(IsometricTileTypeClass * type, char const * name)
{
	char buffer[0x31] = {};
	std::strncpy(buffer, name, 0x30); // 0x7C91D0
	buffer[0x30] = '\0';
	std::memcpy(type->Name, buffer, sizeof buffer);
}

} // namespace

// gamemd 0x545150 IsometricTileTypeClass::LoadTiles(TheaterType, bool) (?)
void IsometricTileTypeClass::LoadTiles(int theater, bool demandLoad)
{
	// The theater's names, read from the table unchecked.
	::Theater const * names = &::Theater::Array[theater]; // 0x7E1B78, 0x70 each
	if constexpr (Fixes::Enabled) {
		// FIX IsoTileTheaterBound: for a theater outside 0 to 5 the
		// executable reads beside the theater table (garbage names); this
		// gives it empty ones.
		if (theater < 0 || theater >= 6) {
			names = nullptr;
		}
	}
	char const * const extension = names != nullptr ? names->Extension : "";       // +0x4E
	char const * const mmExtension = names != nullptr ? names->MMExtension : "";   // +0x52
	char const * const control = names != nullptr ? names->ControlFileName : "";   // +0x30

	CCINIClass ini; // its constructor inlined (0x40E320, 0x40E340; vtable 0x7E1AF4)
	CDTimerClass poll;
	poll.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	poll.TimeLeft = 0;
	for (int & set : ShadowCasterSets) { // 0xAA102C .. 0xAA103C
		set = 0;
	}
	int shadowSets = 0;

	// The cliff shadows' shape, read again.
	{
		CCFileClass file("C_SHADOW.SHP"); // 0x82960C
		if (ShadowShape != nullptr) { // 0xABC554
			::operator delete(ShadowShape); // 0x7C8B3D
			ShadowShape = nullptr;
		}
		int const size = file.GetFileSize();
		ShadowShape = static_cast<SHPStruct *>(::operator new(size > 0 ? static_cast<std::size_t>(size) : 0));
		file.ReadBytes(ShadowShape, size);
	}

	// The inserts freed from the last on (DynamicVectorClass::RemoveItem
	// inlined; the count read once).
	for (int index = TileInserts.Count - 1; index >= 0; --index) { // 0xAA1088
		::operator delete(TileInserts.Items[index]); // 0xAA107C
		TileInserts.RemoveItem(index);
	}

	// The ramps' depth shapes, read again: SLOP01Z.<ext> and the same name
	// with '2', '3', '4' as its sixth character.
	for (SHPStruct *& shape : SlopeDepthShapes) { // 0xAA1060 .. 0xAA106C
		if (shape != nullptr) {
			::operator delete(shape);
			shape = nullptr;
		}
	}
	char slope[0x20];
	std::snprintf(slope, sizeof slope, "SLOP01Z.%s", extension); // 0x829600
	for (int index = 0; index < 4; ++index) {
		slope[5] = static_cast<char>('1' + index);
		SlopeDepthShapes[index] = ReadWhole(slope);
	}

	// Every tile type deleted, the first each time (slot 8 with 1: the
	// deleting destructor takes it out of the array); a null first entry
	// is passed over, again and again.
	while (Array.Count != 0) { // 0xA8ED38
		IsometricTileTypeClass * const first = Array.Items[0]; // 0xA8ED2C
		if (first != nullptr) {
			delete first; // slot 8 with 1 (0x54A170)
		} else if constexpr (Fixes::Enabled) {
			// FIX IsoTileLoadNullEntry: the executable passes a null first
			// entry over for ever (a hang); this takes it out.
			Array.RemoveItem(0);
		}
	}

	// The theater's palette, when there is one: 0x300 bytes, each shifted
	// left by two.
	{
		char name[0x20];
		std::snprintf(name, sizeof name, "ISO%s.PAL", extension); // 0x8295F4
		CCFileClass file(name);
		if (file.Exists(false)) { // 0x473C50
			unsigned char * const bytes = reinterpret_cast<unsigned char *>(&FileSystem::ISOx_PAL); // 0xABBED0
			file.ReadBytes(bytes, 0x300);
			for (int index = 0; index < 0x300; ++index) {
				bytes[index] = static_cast<unsigned char>(bytes[index] << 2);
			}
		}
	}
	LightConvertClass::ResetAll(); // 0x545000

	// The theater INI.
	char iniName[0x20];
	std::snprintf(iniName, sizeof iniName, "%sMD.INI", control); // 0x8295E8
	CCFileClass iniFile(iniName);
	ini.ReadCCFile(&iniFile, false, false); // 0x4741F0

	// The [General] set keys (default -1, DestroyableCliffs -2), each paired
	// with the global the set's first tile goes into.
	struct SetKey
	{
		char const * Key;
		int * Global;
		int Initial;
		int Set;
	};
	SetKey keys[] = {
		{"RampBase", &RampBase, -1, 0},                 // 0xABC1D8
		{"RampSmooth", &RampSmooth, -1, 0},             // 0xAA1058
		{"MMRampBase", &MMRampBase, -1, 0},             // 0xAA109C
		{"ClearTile", &ClearTile, -1, 0},               // 0xAA10B0
		{"RoughTile", &RoughTile, -1, 0},               // 0xABC2B8
		{"SandTile", &SandTile, -1, 0},                 // 0xABB104
		{"GreenTile", &GreenTile, -1, 0},               // 0xAA0E18
		{"PaveTile", &PaveTile, -1, 0},                 // 0xABC2B0
		{"MiscPaveTile", &MiscPaveTile, -1, 0},         // 0xAA10A4
		{"ClearToRoughLat", &ClearToRoughLat, -1, 0},   // 0xAA1134
		{"ClearToSandLat", &ClearToSandLat, -1, 0},     // 0xAA0E24
		{"ClearToGreenLat", &ClearToGreenLat, -1, 0},   // 0xAA0748
		{"ClearToPaveLat", &ClearToPaveLat, -1, 0},     // 0xAA10A8
		{"HeightBase", &HeightBase, -1, 0},             // 0xAA0744
		{"BlackTile", &BlackTile, -1, 0},               // 0xABC2CC
		{"BridgeSet", &BridgeSet, -1, 0},               // 0xAA0E28
		{"WoodBridgeSet", &WoodBridgeSet, -1, 0},       // 0xABAD1C
		{"CliffSet", &CliffSet, -1, 0},                 // 0xAA1020
		{"ShorePieces", &ShorePieces, -1, 0},           // 0xABAD28
		{"WaterSet", &WaterSet, -1, 0},                 // 0xAA0738
		{"SlopeSetPieces", &SlopeSetPieces, -1, 0},     // 0xABC1F8
		{"SlopeSetPieces2", &SlopeSetPieces2, -1, 0},   // 0xAA1098
		{"MonorailSlopes", &MonorailSlopes, -1, 0},     // 0xAA1024
		{"Tunnels", &Tunnels, -1, 0},                   // 0xAA1054
		{"TrackTunnels", &TrackTunnels, -1, 0},         // 0xABB108
		{"DirtTunnels", &DirtTunnels, -1, 0},           // 0xAA10B4
		{"DirtTrackTunnels", &DirtTrackTunnels, -1, 0}, // 0xABAD2C
		{"WaterfallEast", &WaterfallEast, -1, 0},       // 0xAA073C
		{"WaterfallWest", &WaterfallWest, -1, 0},       // 0xABB110
		{"WaterfallNorth", &WaterfallNorth, -1, 0},     // 0xAA10A0
		{"WaterfallSouth", &WaterfallSouth, -1, 0},     // 0xAA1050
		{"CliffRamps", &CliffRamps, -1, 0},             // 0xABBEBC
		{"PavedRoads", &PavedRoads, -1, 0},             // 0xABBEC8
		{"PavedRoadEnds", &PavedRoadEnds, -1, 0},       // 0xABBEC4
		{"Medians", &Medians, -1, 0},                   // 0xAA0E20
		{"RoughGround", &RoughGround, -1, 0},           // 0xAA0E1C
		{"DirtRoadJunction", &DirtRoadJunction, -1, 0}, // 0xABAD20
		{"DirtRoadCurve", &DirtRoadCurve, -1, 0},       // 0xABC1D4
		{"DirtRoadStraight", &DirtRoadStraight, -1, 0}, // 0xAA10AC
		{"DestroyableCliffs", &DestroyableCliffs, -2, 0}, // 0xABC2C8
		{"WaterCaves", &WaterCaves, -1, 0},             // 0xABAD24
		{"WaterCliffs", &WaterCliffs, -1, 0},           // 0xAA101C
		{"PavedRoadSlopes", &PavedRoadSlopes, -1, 0},   // 0xAA1094
		{"DirtRoadSlopes", &DirtRoadSlopes, -1, 0},     // 0xABBEC0
		{"Rocks", &Rocks, -1, 0},                       // 0xABB10C
		{"WaterBridge", &WaterBridge, -1, 0},           // 0xAA1090
	};
	// All keys are read first (0x5276D0, section "General" 0x826278), then
	// every global set to its initial value.
	for (SetKey & key : keys) {
		key.Set = ini.ReadInteger("General", key.Key, key.Initial);
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 snowmd.ini Medians=71 (0.1): when not given.
		for (SetKey & key : keys) {
			if (key.Global == &Medians) {
				key.Set = Library::Gamma1::Theater_Medians(theater, ini, key.Set);
			}
		}
	}
	for (SetKey const & key : keys) {
		*key.Global = key.Initial;
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 TrainBridgeSet (1.05): the rail bridge set.
		Library::Alpha2::Read_Theater_Sets(ini);
	}
	BridgeTopLeft1 = ini.ReadInteger("General", "BridgeTopLeft1", -1);         // 0xABC2B4
	BridgeTopLeft2 = ini.ReadInteger("General", "BridgeTopLeft2", -1);         // 0xAA1130
	BridgeBottomRight1 = ini.ReadInteger("General", "BridgeBottomRight1", -1); // 0xABC1E8
	BridgeBottomRight2 = ini.ReadInteger("General", "BridgeBottomRight2", -1); // 0xAA0E38
	BridgeTopRight1 = ini.ReadInteger("General", "BridgeTopRight1", -1);       // 0xAA1548
	BridgeTopRight2 = ini.ReadInteger("General", "BridgeTopRight2", -1);       // 0xAA0740
	BridgeBottomLeft1 = ini.ReadInteger("General", "BridgeBottomLeft1", -1);   // 0xABC1D0
	BridgeBottomLeft2 = ini.ReadInteger("General", "BridgeBottomLeft2", -1);   // 0xAA1540
	BridgeMiddle1 = ini.ReadInteger("General", "BridgeMiddle1", -1);           // 0xABAD30
	BridgeMiddle2 = ini.ReadInteger("General", "BridgeMiddle2", -1);           // 0xAA1028
	SetCount = 0;

	poll.StartTime = static_cast<int>(SystemTimer::GetTime());
	poll.TimeLeft = 4;
	int made = 0;  // the tiles made so far (the next one's ArrayIndex)
	int saved = 0; // the same in the numbering of saved maps (see TileInsertType)
	for (int set = 0;; ++set) {
		if (poll.GetSystemTimeLeft() == 0) {
			Game::CallBack(); // 0x48D080
			poll.StartTime = static_cast<int>(SystemTimer::GetTime());
			poll.TimeLeft = 4;
		}
		// The set's first tile, written unchecked (the set's tiles take it
		// from here, as the original reads back what it wrote).
		int const setStart = made;
		bool store = true;
		if constexpr (Fixes::Enabled) {
			// FIX IsoTileSetStartsBound: the executable writes the places
			// past 256 on into the globals behind the table; this writes
			// none of them.
			store = SetCount >= 0 && SetCount < 256;
		}
		if (store) {
			SetStarts[SetCount] = made;
		}
		++SetCount;
		for (SetKey const & key : keys) {
			if (set == key.Set) {
				*key.Global = made;
			}
		}
		if constexpr (Library::Points) {
			Library::Alpha2::Place_Theater_Set(set, made);
		}

		char section[0x20];
		std::snprintf(section, sizeof section, "TileSet%04d", set); // 0x8292A8
		ini.Reset(); // 0x526B00
		int const tiles = ini.ReadInteger(section, "TilesInSet", -1);
		if (tiles == -1) {
			break;
		}
		int const last = ini.ReadInteger(section, "LastTilesInSet", -1);
		if (last == -1 || last == tiles) {
			saved += tiles;
		} else {
			TileInsertType * const insert = new TileInsertType; // operator new(8)
			insert->Position = saved + last;
			insert->Count = tiles - last;
			// DynamicVectorClass::AddItem inlined. When the vector cannot
			// grow the original loses the insert (a leak); freed here.
			if (!TileInserts.AddItem(insert)) {
				delete insert;
			}
			saved += last;
		}

		char setName[0x40];
		char fileName[0x40];
		ini.ReadString(section, "SetName", "No Name", setName, sizeof setName); // 0x528A10
		ini.ReadString(section, "FileName", "TILE", fileName, sizeof fileName);
		int const marbleMadness = ini.ReadInteger(section, "MarbleMadness", 0xFFFF);
		int const nonMarbleMadness = ini.ReadInteger(section, "NonMarbleMadness", 0xFFFF);
		bool const morphable = ini.ReadBool(section, "Morphable", false); // 0x5295F0
		bool const allowToPlace = ini.ReadBool(section, "AllowToPlace", true);
		bool const allowBurrowing = ini.ReadBool(section, "AllowBurrowing", true);
		bool const allowTiberium = ini.ReadBool(section, "AllowTiberium", false);
		bool const requiredForRmg = ini.ReadBool(section, "RequiredForRMG", false);
		int const toSnow = ini.ReadInteger(section, "ToSnowTheater", -1);
		int const toTemperate = ini.ReadInteger(section, "ToTemperateTheater", -1);
		bool const shadowCaster = ini.ReadBool(section, "ShadowCaster", false);
		if (shadowCaster) {
			bool store = true;
			if constexpr (Fixes::Enabled) {
				// FIX IsoTileCasterSetsBound: the executable writes a sixth
				// caster set and more on past the five places; this writes
				// none of them.
				store = shadowSets < 5;
			}
			if (store) {
				ShadowCasterSets[shadowSets] = made;
			}
			++shadowSets;
		}
		int shadowTiles = 0;
		if (shadowCaster) {
			shadowTiles = ini.ReadInteger(section, "ShadowTiles", 0);
		}
		bool const animated = ini.GetSection(setName) != nullptr; // 0x526810

		for (int tile = 0; tile < tiles; ++tile) {
			int mainIndex = made - 1;
			int variant = 0;
			IsometricTileTypeClass * first = nullptr;
			IsometricTileTypeClass * previous = nullptr;
			IsometricTileTypeClass * current = nullptr;
			void * data = nullptr;
			bool found = false;
			do {
				// <FileName><tt>, then a letter from 'a' on for the tiles
				// after the first ('`' + n).
				char suffix[2] = {};
				if (variant != 0) {
					suffix[0] = static_cast<char>(static_cast<char>(variant) + '`');
				}
				char number[0x10];
				std::snprintf(number, sizeof number, "%02d", tile + 1); // 0x8291B0
				std::strcat(number, suffix);
				char base[0x80];
				std::strcpy(base, fileName);
				std::strcat(base, number);
				char display[0x80];
				std::snprintf(display, sizeof display, "%.28s %02d", setName, tile + 1); // 0x8291A4

				if (variant == 0) {
					current = new IsometricTileTypeClass(made, -65, 0, base, false); // 0x30C bytes; 0x5447C0
					++made;
					++mainIndex;
					SetName(current, display);
					current->MarbleMadnessTile = marbleMadness;       // +0x298
					current->NonMarbleMadnessTile = nonMarbleMadness; // +0x29C
					current->AllowToPlace = allowToPlace;             // +0x2E2
					current->Morphable = morphable;                   // +0x2E0
					current->RequiredByRMG = requiredForRmg;          // +0x2E3
					current->AllowBurrowing = allowBurrowing;         // +0x305
					current->AllowTiberium = allowTiberium;           // +0x306
					current->Image = nullptr;                         // +0xA4
					current->ImageAllocated = false;                  // +0xA8
					current->ToSnowTheater = toSnow;                  // +0x2C0
					current->ToTemperateTheater = toTemperate;        // +0x2C4
					if (shadowCaster && shadowTiles != 0) {
						current->ShadowCaster = shadowCaster;         // +0x2E1
					}
					if (demandLoad) {
						current->DemandLoad = true;                   // +0x2F4
					}
					current->unknown_2A0 = setStart; // 0xAA113C[SetCount]
					current->CellColors.Clear();     // +0x2A4, slot 3
					first = current;
					previous = current;
					if (animated) {
						char key[0x20];
						char animName[0x80];
						std::snprintf(key, sizeof key, "Tile%02dAnim", tile + 1); // 0x829194
						if (ini.ReadString(setName, key, "", animName, sizeof animName) != 0) { // 0x889F64
							AnimTypeClass * const anim = AnimTypeClass::FindOrAllocate(animName); // 0x428B80
							if (anim != nullptr) {
								current->TileAnimIndex = anim->GetArrayIndex(); // slot 16; +0x2C8
								std::snprintf(key, sizeof key, "Tile%02dXOffset", tile + 1);
								current->TileOffset.X = ini.ReadInteger(setName, key, current->TileOffset.X); // +0x2CC
								std::snprintf(key, sizeof key, "Tile%02dYOffset", tile + 1);
								current->TileOffset.Y = ini.ReadInteger(setName, key, current->TileOffset.Y); // +0x2D0
								std::snprintf(key, sizeof key, "Tile%02dAttachesTo", tile + 1);
								current->TileAttachesTo = ini.ReadInteger(setName, key, current->TileAttachesTo); // +0x2D4
								std::snprintf(key, sizeof key, "Tile%02dZAdjust", tile + 1);
								current->TileZAdjust = ini.ReadInteger(setName, key, current->TileZAdjust); // +0x2D8
							}
						}
					}
				}

				// The file: from the archives, or (with `demandLoad`) only
				// whether it exists, the first tile keeping the name found.
				char path[0x100];
				auto look = [&]() {
					if (!demandLoad) {
						data = MixFileClass::Retrieve(path, false); // 0x5B40B0
						found = data != nullptr;
						return found;
					}
					CCFileClass file(path);
					found = file.Exists(false);
					if (found && variant == 0) {
						std::strncpy(current->FileName, path, 0xE); // +0x2F5
					}
					return found;
				};
				data = nullptr;
				found = false;
				MakePath(path, base, extension);
				if (!look() && nonMarbleMadness != 0) {
					MakePath(path, base, theater == -1 ? ".MMT" : mmExtension); // 0x829148
					if (!look()) {
						MakePath(path, base, ".TEM"); // 0x829140
						if (!look()) {
							MakePath(path, base, ".URB"); // 0x829138
							look();
						}
					}
				}

				if (variant == 0) {
					TakeImage(current, data, path, true);
				} else {
					if (data == nullptr && !found) {
						break;
					}
					current = new IsometricTileTypeClass(mainIndex, -65, 0, base, true);
					SetName(current, display);
					current->NonMarbleMadnessTile = nonMarbleMadness;
					current->MarbleMadnessTile = marbleMadness;
					current->AllowBurrowing = allowBurrowing;
					current->Morphable = morphable;
					current->AllowToPlace = allowToPlace;
					current->AllowTiberium = allowTiberium;
					current->RequiredByRMG = requiredForRmg;
					if (demandLoad) {
						current->DemandLoad = true;
						std::strncpy(current->FileName, path, 0xE);
					}
					if (shadowCaster && shadowTiles != 0) {
						current->ShadowCaster = shadowCaster;
					}
					current->unknown_2A0 = setStart;
					previous->NextVariant = current; // +0x2BC
					current->CellColors.Clear();
					previous = current;
					if (data != nullptr) {
						TakeImage(current, data, path, false);
					}
				}
				++variant;
			} while (data != nullptr || found);

			// The chain's counts from its first tile on (the count as a
			// signed char); the last keeps the constructor's 1.
			int count = static_cast<signed char>(variant);
			if (variant > 1 && count > 1) {
				IsometricTileTypeClass * link = first;
				for (int left = count - 1; left != 0; --left) {
					link->VariantCount = count; // +0x2F0
					link = link->NextVariant;
					--count;
				}
			}
		}
	}

	// The marble madness tiles: a set number becomes the set's first tile
	// plus the tile's place in its own set, the table read unchecked.
	auto const inTable = [](int set) {
		if constexpr (Fixes::Enabled) {
			// FIX IsoTileMarbleMadnessBound: the executable reads beside
			// the table for a set number outside 0 to 255 (garbage); this
			// leaves such a number as it is.
			return set >= 0 && set < 256;
		}
		return true;
	};
	for (int index = 0; index < Array.Count; ++index) {
		IsometricTileTypeClass * const tile = Array.Items[index];
		int const offset = tile->ArrayIndex - tile->unknown_2A0; // +0x294, +0x2A0
		if (tile->MarbleMadnessTile != 0xFFFF && inTable(tile->MarbleMadnessTile)) {
			tile->MarbleMadnessTile = SetStarts[tile->MarbleMadnessTile] + offset;
		}
		if (tile->NonMarbleMadnessTile != 0xFFFF && inTable(tile->NonMarbleMadnessTile)) {
			tile->NonMarbleMadnessTile = SetStarts[tile->NonMarbleMadnessTile] + offset;
		}
	}
	// LIBRARY Delta4 ApplyLunarFixes= (Phobos 0.4): the sets kept.
	if (theater == 5 && !(Library::Points && Library::Delta4::Lunar_Fixes(&ini))) {
		ShorePieces = -1;
		WaterSet = -1;
		CliffSet = -1;
		WaterCliffs = -1;
		WaterBridge = -1;
		BridgeSet = -1;
		WoodBridgeSet = -1;
		if constexpr (Library::Points) {
			Library::Alpha2::Clear_Theater_Sets();
		}
	}
	// The files' and the INI's destructors (0x43AE50, 0x431B80; 0x5256F0).
}
