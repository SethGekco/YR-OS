// The map object in a saved game (wave 19g): MouseClass::Save writing the
// one object (the layers' saves, the theater, the 0x556C-byte image, the
// per-cell arrays, the zone connections, the cells, the tagged cells) and
// MouseClass::Load reading it back over the object, with the loading
// constructors of the layers (MapClass, DisplayClass, SidebarClass,
// MouseClass) run over the image; the system-clock timer constructor, the
// subzone trackers' vector constructor and the radar layer's
// CreateEmptyMap.
//
// VERIFIES 0x5BE6D0
// VERIFIES 0x5BDF70
// VERIFIES 0x5BE9B0
// VERIFIES 0x6A4F20
// VERIFIES 0x6AC840
// VERIFIES 0x565190
// VERIFIES 0x4F1B00
// VERIFIES 0x653F50
// VERIFIES 0x58AE60
//
// Expected values by hand from the disassembly: the order and sizes of the
// writes and reads, the image's offsets, what the loading constructors
// reset. The writers of other classes (the layers' Save, 0x6AC5E0, and the
// cells' OleSaveToStream) are converted and tested elsewhere: their bytes
// here are what each writes on its own. The map's cell maker (0x565C10,
// MapClass::CreateEmptyMap) is real since wave 19b (its own test is
// tests/w19m_emptymap_test.cpp); here it is seen by its effects: the
// bounds it sets, the invalid cell it makes anew, the cells it makes in a
// lent table. The tile loader (IsometricTileTypeClass::LoadTiles, 0x545150) is
// real since wave 19b: the theater's INI (URBANNMD.INI, theater 4, written
// for the load; tests/w19l_tileloader.h) names one tile set, the clear
// tile, so the loader leaves one tile of the set's FileName, loading on
// demand, ClearTile 0, after deleting the lent clear tile (made with new;
// its destructor, 0x544A70 through slot 8, 0x54A170, is real since wave
// 20a: the watch hears it announced). The cells the save walks
// are the ones MapClass::CellIteratorNext visits for a map 2 cells wide:
// (1,2), (2,1), (2,2), then (2,3), which is empty and ends the walk (worked
// out by hand from 0x578290).
#include "cell/cellclass.h"
#include "game/globals.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapzonetables.h"
#include "map/mouseclass.h"
#include "mapseed/rmgcells.h"
#include "platform/com.h"
#include "platform/storage.h"
#include "runtime/classfactories.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "theater/theater.h"
#include "trigger/triggerimage.h"

#include "w12a_typerules.h"
#include "w19l_callbackprobe.h"
#include "w19l_tileloader.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using Bytes = std::vector<unsigned char>;

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

long const Fail = static_cast<long>(static_cast<int>(0x80004005u));

// A stream in memory: writes appended, reads from Position; a read past
// the end fails. WritesLeft / ReadsLeft (when not negative) count down the
// calls that may still succeed.
struct Tape final : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (ReadsLeft == 0 || Position + count > Data.size()) {
			return Fail;
		}
		if (ReadsLeft > 0) {
			--ReadsLeft;
		}
		if (count != 0) {
			std::memcpy(buffer, Data.data() + Position, count);
		}
		Position += count;
		if (read != nullptr) {
			*read = count;
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		++Writes;
		if (WritesLeft == 0) {
			return Fail;
		}
		if (WritesLeft > 0) {
			--WritesLeft;
		}
		unsigned char const * const at = static_cast<unsigned char const *>(buffer);
		Data.insert(Data.end(), at, at + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	Bytes Data;
	std::size_t Position = 0;
	int ReadsLeft = -1;
	int WritesLeft = -1;
	int Writes = 0;
};

void Append(Bytes & bytes, Bytes const & more)
{
	bytes.insert(bytes.end(), more.begin(), more.end());
}

void Put(Bytes & bytes, unsigned value)
{
	unsigned char word[4];
	TriggerImage::Put32(word, 0, value);
	bytes.insert(bytes.end(), word, word + 4);
}

unsigned Word(Bytes const & bytes, std::size_t at)
{
	return TriggerImage::Get32(bytes.data(), static_cast<int>(at));
}

template<class T>
T * Fake(std::uintptr_t id)
{
	return reinterpret_cast<T *>(id);
}

MouseClass & Map()
{
	return MouseClass::Instance;
}

CellClass *& Slot(int x, int y)
{
	return Map().Cells.Items[y * 0x200 + x];
}

// Objects the swizzle manager hands back.
int TargetA = 0;
int TargetB = 0;
int TargetC = 0;
CellStruct FoundationData[2] = {{1, 1}, {2, 2}};

// The map as the save finds it: values in every layer, three cells, the
// per-cell arrays, zone tables and lists.
void Prepare()
{
	MouseClass & map = Map();
	map.MaxNumCells = 0x40000; // +0x154
	map.AllocateCells();
	map.MapRect = RectangleStruct{0, 0, 2, 3};
	int const places[3][2] = {{1, 2}, {2, 1}, {2, 2}};
	for (int i = 0; i < 3; ++i) {
		auto * const cell = new CellClass;
		cell->MapCoords = CellStruct{static_cast<short>(places[i][0]), static_cast<short>(places[i][1])};
		cell->IsoTileTypeIndex = 0; // the clear tile
		cell->OverlayTypeIndex = 40 + i;
		Slot(places[i][0], places[i][1]) = cell;
	}

	// MapClass.
	map.ScreenShakeX = 3;
	map.ScreenShakeY = -4;
	map.RedrawBitfield = 5;
	map.unknown_10 = 0x12345678u;
	map.somecount_4C = 2;
	map.ValidMapCellCount = 4;
	map.unknown_74 = 7;
	map.unknown_78 = 8;
	map.unknown_7C = 9;
	map.VisibleRect = RectangleStruct{1, 2, 3, 4};
	map.ZoneIterator_X = 11;
	map.ZoneIterator_Y = 12;
	map.MapCoordBounds = LTRBStruct{13, 14, 15, 16};
	map.unknown_134 = 17;
	map.Crates[5].CrateTimer.StartTime = 100;
	map.Crates[5].CrateTimer.Clock = 0x55;
	map.Crates[5].CrateTimer.TimeLeft = 200;
	map.Crates[5].Location = CellStruct{6, 7};
	map.Redraws = 0x21;

	auto * const passability = static_cast<CellLevelPassabilityStruct *>(::operator new(4 * sizeof(CellLevelPassabilityStruct)));
	for (int i = 0; i < 4; ++i) {
		passability[i].CellPassability = static_cast<char>(i + 1);
		passability[i].CellLevel = static_cast<char>(i + 5);
		passability[i].ZoneArrayIndex = static_cast<unsigned short>(0x101 * (i + 1));
	}
	map.LevelAndPassability = passability;
	map.LevelAndPassabilityStruct2pointer_70 = static_cast<LevelAndPassabilityStruct2 *>(::operator new(4 * 10));
	for (int i = 0; i < 13; ++i) {
		map.MovementZones[i] = new unsigned short[2]{static_cast<unsigned short>(i * 2), static_cast<unsigned short>(i * 2 + 1)};
	}
	map.unknown_pointer_14 = MapZoneTables::Make<unsigned>();
	for (int level = 0; level < 3; ++level) {
		map.unknown_80[level] = MapZoneTables::Make<SubzoneConnectionStruct>();
		map.SubzoneTracking[level].Clear();
		map.SubzoneTracking[level].AddItem(SubzoneTrackingStruct{});
	}
	map.ZoneConnections.Clear();
	map.ZoneConnections.AddItem(ZoneConnectionClass(CellStruct{3, 4}, CellStruct{5, 6}, true, nullptr));
	map.ZoneConnections.AddItem(ZoneConnectionClass()); // the constructor's -1 cell word
	map.ZoneConnections.Items[1].FromMapCoords = CellStruct{7, 8};
	map.ZoneConnections.Items[1].ToMapCoords = CellStruct{9, 10};
	CellClass::TaggedCells.Clear();
	CellClass::TaggedCells.AddItem(CellStruct{3, 4});
	CellClass::TaggedCells.AddItem(CellStruct{5, 6});
	map.CellStructs1.Clear();
	map.CellStructs1.AddItem(CellStruct{7, 8});

	// DisplayClass (and MouseClass's part).
	map.CurrentFoundation_CenterCell = CellStruct{1, 2};
	map.CurrentFoundation_Data = FoundationData;
	map.PlacementNearBase = true;
	map.CurrentBuildingOwnerArrayIndex = 3;
	map.RepairMode = true;
	map.CurrentSWTypeIndex = 4;
	map.MovedWaypointStart = WaypointClass{5, 6, 7};
	map.SavedMouseColor = ColorStruct{1, 2, 3};
	map.DraggingRectangle = true;
	map.unknown_11D4 = Point2D{8, 9};
	map.unknown_11BC = Fake<WaypointClass>(0x9990);
	map.ObjectToFollow = Fake<ObjectClass>(0x1230);
	map.CurrentBuilding = Fake<ObjectClass>(0x2340);
	map.CurrentBuildingType = nullptr;
	map.MouseCursorIsMini = true;
	map.MouseCursorIndex = 10;
	map.MouseCursorLastIndex = 11;
	map.MouseCursorCurrentFrame = 12;

	// RadarClass.
	map.unknown_11E4 = 21;
	map.unknown_rect_120C = RectangleStruct{22, 23, 24, 25};
	map.RadarSizeFactor = 1.5f;
	map.unknown_int_148C = 30; // +0x148C, declared in wave 20a
	map.unknown_14AC = 31;
	map.unknown_14B0 = 32;
	map.unknown_14B4 = 33;
	map.unknown_14B8 = 34;
	map.IsAvailableNow = true;
	map.unknown_14C0.Unused = 0x77;
	map.unknown_timer_1500.StartTime = 41;
	map.unknown_timer_1500.Clock = 42;
	map.unknown_timer_1500.TimeLeft = 43;
	map.unknown_points_125C.Clear();
	RadarClass::Pixel pixel;
	pixel.X = 44;
	pixel.Y = 45;
	map.unknown_points_125C.AddItem(pixel);
	map.unknown_cells_1224.Clear();
	map.unknown_cells_1224.AddItem(CellStruct{46, 47});
	map.FoundationTypePixels[3].Clear();
	map.FoundationTypePixels[3].AddItem(Point2D{48, 49});

	// PowerClass.
	map.PowerOutput = 51;
	map.PowerDrain = 52;
	map.unknown_timer_1510.StartTime = 53;
	map.unknown_timer_1510.Clock = 54;
	map.unknown_timer_1510.TimeLeft = 55;
	map.unknown_timer_1520.StartTime = 56;
	map.unknown_timer_1520.Clock = 57;
	map.unknown_timer_1520.TimeLeft = 58;
	map.unknown_151C = 59;

	// SidebarClass.
	StripClass & strip = map.Tabs[2];
	strip.Progress.Value = 61;
	strip.Progress.HasChanged = true;
	strip.Progress.Timer.StartTime = 62;
	strip.Progress.Timer.Clock = 63;
	strip.Progress.Timer.TimeLeft = 64;
	strip.Progress.Rate = 65;
	strip.Progress.Step = 66;
	strip.TopRowIndex = 67;
	strip.CameoCount = 2;
	BuildType & cameo = strip.Cameos[1];
	cameo.ItemIndex = 68;
	cameo.ItemType = AbstractType::BuildingType;
	cameo.IsAlt = 5;
	cameo.Progress.Value = 69;
	cameo.Progress.Timer.Clock = 70;
	cameo.Progress.Rate = 3;
	cameo.FlashEndFrame = 71;
	map.Tabs[1].Cameos[2].CurrentFactory = Fake<FactoryClass>(0x3450);
	map.ActiveTabIndex = 2;
	map.DiplomacyKills[3] = 72;
	map.unknown_54EC[7] = 73;
	map.DiplomacyNumHouses = 2;
	map.DiplomacyHouses[0] = Fake<HouseClass>(0x4560);

	// TabClass and ScrollClass.
	map.TabData.TargetValue = 81;
	map.TabData.LastValue = 82;
	map.TabData.NeedsRedraw = true;
	map.TabData.ValueDelta = 3;
	map.unknown_timer_552C.StartTime = 84;
	map.unknown_timer_552C.Clock = 85;
	map.unknown_timer_552C.TimeLeft = 86;
	map.ThumbActive = true;
	map.unknown_int_5548 = 91;
	map.unknown_int_5554 = 92;
	map.unknown_byte_5559 = true;

	// The cell walk run once: its words in the image are then the ones the
	// walk leaves (as after the load's own walk, LoadMapTiles).
	map.CellIteratorReset();
	while (map.CellIteratorNext() != nullptr) {
	}
}

// The image words the load does not give back as saved, zeroed in both
// images compared: what the loading constructors and the load make anew,
// and the pointers the swizzle manager holds.
void Mask(Bytes & image)
{
	auto zero = [&](int from, int count) { std::memset(image.data() + from, 0, static_cast<std::size_t>(count)); };
	auto stage = [&](int at) {
		zero(at + 0x00, 8);   // Value, HasChanged
		zero(at + 0x08, 4);   // the timer's start
		zero(at + 0x10, 12);  // its time left, Rate, Step
	};
	zero(0x10, 1);       // unknown_10's low byte
	zero(0x14, 0x38);    // the zone table, the 13 zone arrays
	zero(0x50, 0x18);    // ZoneConnections
	zero(0x68, 4);       // the passability array
	zero(0x70, 4);       // the second per-cell array
	zero(0x80, 0x6C);    // the subzone tables and trackers, CellStructs1
	zero(0x118, 4);      // the walk's cell pointer
	zero(0x134, 0x14);   // unknown_134 (InitCells), the cell vector
	for (int i = 0; i < 0x100; ++i) {
		zero(0x158 + i * 0x10 + 0xC, 4); // each crate's cell
	}
	zero(0x115C, 0x18);  // the tagged cells
	zero(0x11A0, 0xC);   // the three swizzled pointers
	zero(0x11BC, 4);     // unknown_11BC
	zero(0x11CC, 3);     // the saved mouse colour
	zero(0x1224, 0x18);  // the radar's lists
	zero(0x125C, 0x18);
	zero(0x1278, 0x210);
	zero(0x14C0, 0x10);  // the sound handle but its last word
	zero(0x1500, 4);     // the two system-clock timers' start and time left
	zero(0x1508, 4);
	zero(0x1520, 4);
	zero(0x1528, 4);
	for (int s = 0; s < 4; ++s) {
		int const strip = 0x1544 + s * 0xF94;
		stage(strip);
		for (int c = 0; c < 75; ++c) {
			int const at = strip + 0x58 + c * 0x34;
			zero(at + 0x0C, 4); // the factory
			stage(at + 0x14);
		}
	}
}

void TestImage()
{
	MouseClass & map = Map();
	Bytes image(MouseClass::ImageSize, 0xEE);
	map.Pack_Image(image.data());
	Check("image: the vtables", Word(image, 0) == 0x7E1964 && Word(image, 0x5518) == 0x7E195C);
	Check("image: MapClass's words", Word(image, 0x04) == 3 && Word(image, 0x08) == 0xFFFFFFFCu
		&& Word(image, 0x0C) == 5 && Word(image, 0x10) == 0x12345678u && Word(image, 0x4C) == 2
		&& Word(image, 0x6C) == 4 && Word(image, 0x74) == 7 && Word(image, 0x7C) == 9);
	Check("image: the rectangles", Word(image, 0xEC) == 0 && Word(image, 0xF4) == 2 && Word(image, 0xF8) == 3
		&& Word(image, 0xFC) == 1 && Word(image, 0x108) == 4);
	Check("image: the bounds, the zone walk", Word(image, 0x11C) == 11 && Word(image, 0x120) == 12
		&& Word(image, 0x124) == 13 && Word(image, 0x130) == 16 && Word(image, 0x134) == 17);
	Check("image: a vector's words (ZoneConnections: items, capacity, flags, count, step)",
		Word(image, 0x54) == TriggerImage::IdOf(map.ZoneConnections.Items)
		&& Word(image, 0x58) == static_cast<unsigned>(map.ZoneConnections.Capacity) && image[0x5C] == 1
		&& image[0x5D] == 1 && Word(image, 0x60) == 2 && Word(image, 0x64) == 10 && Word(image, 0x50) == 0);
	Check("image: the cells' vector", Word(image, 0x13C) == TriggerImage::IdOf(map.Cells.Items)
		&& Word(image, 0x140) == 0x40000 && image[0x144] == 1 && image[0x145] == 1 && Word(image, 0x154) == 0x40000);
	Check("image: crate 5", Word(image, 0x158 + 0x50) == 100 && Word(image, 0x158 + 0x54) == 0x55
		&& Word(image, 0x158 + 0x58) == 200 && Word(image, 0x158 + 0x5C) == 0x00070006u && image[0x1158] == 0x21);
	Check("image: the tagged cells' count", Word(image, 0x116C) == 2);
	Check("image: DisplayClass's", Word(image, 0x1174) == 0x00020001u
		&& Word(image, 0x117C) == TriggerImage::IdOf(FoundationData) && image[0x1180] == 1
		&& Word(image, 0x11A0) == 0x1230 && Word(image, 0x11A4) == 0x2340 && Word(image, 0x11A8) == 0
		&& Word(image, 0x11AC) == 3 && image[0x11B0] == 1 && Word(image, 0x11B8) == 4
		&& Word(image, 0x11BC) == 0x9990 && Word(image, 0x11C0) == 5 && Word(image, 0x11C8) == 7
		&& image[0x11CC] == 1 && image[0x11CE] == 3 && image[0x11CF] == 1 && Word(image, 0x11D4) == 8);
	Check("image: RadarClass's", Word(image, 0x11E4) == 21 && Word(image, 0x120C) == 22
		&& Word(image, 0x1218) == 25 && Word(image, 0x1488) == 0x3FC00000u && Word(image, 0x148C) == 30 && Word(image, 0x14AC) == 31
		&& Word(image, 0x14B8) == 34 && image[0x14D8] == 1 && Word(image, 0x14D0) == 0x77
		&& Word(image, 0x1500) == 41 && Word(image, 0x1504) == 42 && Word(image, 0x1508) == 43
		&& Word(image, 0x126C) == 1 && Word(image, 0x1234) == 1);
	Check("image: PowerClass's", Word(image, 0x153C) == 51 && Word(image, 0x1540) == 52
		&& Word(image, 0x1514) == 54 && Word(image, 0x151C) == 59 && Word(image, 0x1528) == 58);
	int const strip = 0x1544 + 2 * 0xF94;
	int const cameo = strip + 0x58 + 0x34;
	Check("image: the strip", Word(image, strip) == 61 && image[strip + 4] == 1 && Word(image, strip + 8) == 62
		&& Word(image, strip + 0xC) == 63 && Word(image, strip + 0x10) == 64 && Word(image, strip + 0x14) == 65
		&& Word(image, strip + 0x18) == 66 && Word(image, strip + 0x44) == 67 && Word(image, strip + 0x54) == 2);
	Check("image: the cameo", Word(image, cameo) == 68 && Word(image, cameo + 4) == 7 && Word(image, cameo + 8) == 5
		&& Word(image, cameo + 0x14) == 69 && Word(image, cameo + 0x20) == 70 && Word(image, cameo + 0x28) == 3
		&& Word(image, cameo + 0x30) == 71);
	Check("image: a factory's id", Word(image, 0x1544 + 0xF94 + 0x58 + 2 * 0x34 + 0xC) == 0x3450);
	Check("image: SidebarClass's", Word(image, 0x539C) == 2 && Word(image, 0x53CC + 12) == 72
		&& Word(image, 0x54EC + 28) == 73 && Word(image, 0x5510) == 2 && Word(image, 0x53AC) == 0x4560);
	Check("image: TabClass's and ScrollClass's", Word(image, 0x551C) == 81 && Word(image, 0x5520) == 82
		&& image[0x5524] == 1 && Word(image, 0x5528) == 3 && Word(image, 0x552C) == 84 && Word(image, 0x5534) == 86
		&& image[0x5544] == 1 && Word(image, 0x5548) == 91 && Word(image, 0x5554) == 92 && image[0x5559] == 1);
	Check("image: the cursor", image[0x555C] == 1 && Word(image, 0x5560) == 10 && Word(image, 0x5564) == 11
		&& Word(image, 0x5568) == 12);
	Check("image: undeclared bytes 0", image[0x5C + 2] == 0 && image[0x146] == 0
		&& image[0x14BE] == 0 && image[0x5547] == 0 && image[0x556B] == 0);
}

void TestRoundTrip()
{
	MouseClass & map = Map();
	ScenarioClass::Instance->Theater = 2;

	// What the writer puts out, by its parts.
	Bytes expected;
	{
		Tape layers;
		map.SidebarClass::Save(&layers); // 0x6AC5E0, real
		Append(expected, layers.Data);
	}
	Put(expected, 2); // the theater
	Bytes image(MouseClass::ImageSize);
	map.Pack_Image(image.data());
	std::size_t const imageAt = expected.size();
	Append(expected, image);
	for (int i = 0; i < 4; ++i) {
		CellLevelPassabilityStruct const & entry = map.LevelAndPassability[i];
		expected.push_back(static_cast<unsigned char>(entry.CellPassability));
		expected.push_back(static_cast<unsigned char>(entry.CellLevel));
		expected.push_back(static_cast<unsigned char>(entry.ZoneArrayIndex));
		expected.push_back(static_cast<unsigned char>(entry.ZoneArrayIndex >> 8));
	}
	for (int i = 0; i < 13; ++i) {
		Append(expected, Bytes{static_cast<unsigned char>(i * 2), 0, static_cast<unsigned char>(i * 2 + 1), 0});
	}
	Put(expected, 2);
	Append(expected, Bytes{3, 0, 4, 0, 5, 0, 6, 0, 1, 0, 0, 0, 0, 0, 0, 0});
	Append(expected, Bytes{7, 0, 8, 0, 9, 0, 10, 0, 0, 0, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF});
	Put(expected, 3); // the cells, in the walk's order
	for (CellClass * const cell : {Slot(1, 2), Slot(2, 1), Slot(2, 2)}) {
		Tape own;
		Platform_OleSaveToStream(cell, &own);
		Append(expected, own.Data);
	}
	Put(expected, 2);
	Append(expected, Bytes{3, 0, 4, 0, 5, 0, 6, 0});
	Put(expected, 1);
	Append(expected, Bytes{7, 0, 8, 0});

	Tape saved;
	Check("save: 0", map.Save(&saved) == 0);
	Check("save: the bytes, part by part", saved.Data == expected);

	// Changed since: what the load reads back or makes anew.
	ScenarioClass::Instance->Theater = 4; // the saved theater (2) is read and not used
	Theater::LastTheater = 9;
	map.ScreenShakeX = 0;
	map.PowerOutput = -1;
	map.ActiveTabIndex = 0;
	map.TabData.TargetValue = 0;
	map.MouseCursorIndex = 0;
	map.Crates[5].CrateTimer.Clock = 0;
	map.Tabs[2].Progress.Timer.Clock = 0;
	Unsorted::CurrentFrame = 1234;
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
	// Marks CreateEmptyMap (0x565C10) undoes: the invalid cell's tile (its
	// constructor puts 0xFFFF back) and the generator's copy of the size.
	MapClass::InvalidCell.IsoTileTypeIndex = 7;
	RMG::MapWidth = -1;
	RMG::MapLimit = -1;
	TileLoader::WorkDir workDir("w19g_mousesave.d");
	TileLoader::TheaterFile theaterIni("URBANNMD.INI",
		"[General]\nClearTile=0\n[TileSet0000]\nTilesInSet=1\nFileName=W19GMS\n");
	TileLoader::DeleteWatch tileDeletes;
	TileLoader::Screen screen; // for the plain light the loader makes
	IsometricTileTypeClass * const lentClear = IsometricTileTypeClass::Array.Items[0];

	unsigned const before = SystemTimer::GetTime();
	Check("load: 0", map.Load(&saved) == 0);
	unsigned const after = SystemTimer::GetTime();
	Check("load: everything read", saved.Position == saved.Data.size());

	// Every image word as saved but those made anew (Mask).
	Bytes again(MouseClass::ImageSize);
	map.Pack_Image(again.data());
	Bytes savedImage(saved.Data.begin() + static_cast<long>(imageAt), saved.Data.begin() + static_cast<long>(imageAt) + MouseClass::ImageSize);
	Mask(savedImage);
	Mask(again);
	// MapCoordBounds (+0x124) as CreateEmptyMap sets them: 1, 1 and
	// Height - 1 + Width = 4 twice (the saved 13 .. 16 dropped).
	Check("load: the map's bounds from its rectangle (0x565C10)", map.MapCoordBounds.Left == 1
		&& map.MapCoordBounds.Top == 1 && map.MapCoordBounds.Right == 4 && map.MapCoordBounds.Bottom == 4);
	std::memset(savedImage.data() + 0x124, 0, 0x10);
	std::memset(again.data() + 0x124, 0, 0x10);
	std::size_t first = 0;
	while (first < again.size() && again[first] == savedImage[first]) {
		++first;
	}
	char where[32];
	std::snprintf(where, sizeof where, " (first at +0x%zX)", first);
	Check(std::string("load: the image as saved") + (first < again.size() ? where : ""), first == again.size());

	// CreateEmptyMap (slot 28, 0x653F50, 0x565C10) on the map's own
	// rectangle: the size copied for the generator (2, 2 + 2 x 3), the
	// invalid cell made anew; the cells it made (the 2 x 3 diamond) are
	// deleted by the load before the saved ones are read (checked below:
	// only the three, (2,3) empty).
	Check("load: the cells made for the map's rectangle (slot 28, 0x653F50, 0x565C10)", map.MapRect.X == 0
		&& map.MapRect.Y == 0 && map.MapRect.Width == 2 && map.MapRect.Height == 3 && RMG::MapWidth == 2
		&& RMG::MapLimit == 8 && MapClass::InvalidCell.IsoTileTypeIndex == 0xFFFF);
	DynamicVectorClass<IsometricTileTypeClass *> const & tileTypes = IsometricTileTypeClass::Array;
	Check("load: the tiles read anew for the scenario's theater (0x545150): the lent tile out, the set's tile in",
		tileDeletes.Deleted.size() == 1 && tileDeletes.Deleted[0] == lentClear && tileTypes.Count == 1
		&& std::strcmp(tileTypes.Items[0]->ID, "W19GMS01") == 0 && tileTypes.Items[0]->DemandLoad
		&& IsometricTileTypeClass::ClearTile == 0);
	Check("load: the scenario's theater the last loaded", Theater::LastTheater == 4);

	// The loading constructors.
	Check("load: unknown_10's low byte cleared", map.unknown_10 == 0x12345600u);
	Check("load: the crate's cell zero, its timer kept", map.Crates[5].Location.X == 0 && map.Crates[5].Location.Y == 0
		&& map.Crates[5].CrateTimer.StartTime == 100 && map.Crates[5].CrateTimer.Clock == 0x55
		&& map.Crates[5].CrateTimer.TimeLeft == 200);
	Check("load: the saved mouse colour zero", map.SavedMouseColor.R == 0 && map.SavedMouseColor.G == 0
		&& map.SavedMouseColor.B == 0);
	Check("load: the radar's lists made empty (what its own load read is dropped)",
		map.unknown_points_125C.Count == 0 && map.unknown_points_125C.Items == nullptr
		&& map.unknown_points_125C.CapacityIncrement == 10 && map.unknown_cells_1224.Count == 0
		&& map.FoundationTypePixels[3].Count == 0 && map.FoundationTypePixels[3].Items == nullptr);
	Check("load: the radar's step timer started on the system clock, its clock word kept",
		static_cast<unsigned>(map.unknown_timer_1500.StartTime) >= before
		&& static_cast<unsigned>(map.unknown_timer_1500.StartTime) <= after && map.unknown_timer_1500.TimeLeft == 0
		&& map.unknown_timer_1500.Clock == 42);
	Check("load: the power bar's timer likewise", static_cast<unsigned>(map.unknown_timer_1520.StartTime) >= before
		&& static_cast<unsigned>(map.unknown_timer_1520.StartTime) <= after && map.unknown_timer_1520.TimeLeft == 0
		&& map.unknown_timer_1520.Clock == 57 && map.unknown_timer_1510.StartTime == 53);
	Check("load: the sound handle new, its last word kept", map.unknown_14C0.Event == nullptr
		&& map.unknown_14C0.Unused == 0x77);
	StageClass const & stage = map.Tabs[2].Progress;
	Check("load: the strip's stage restarted this frame, its clock word kept", stage.Value == 0 && !stage.HasChanged
		&& stage.Timer.StartTime == 1234 && stage.Timer.Clock == 63 && stage.Timer.TimeLeft == 0 && stage.Rate == 0
		&& stage.Step == 1 && map.Tabs[2].TopRowIndex == 67 && map.Tabs[2].CameoCount == 2);
	BuildType const & cameo = map.Tabs[2].Cameos[1];
	Check("load: the cameo's stage too, the rest as saved", cameo.Progress.Value == 0
		&& cameo.Progress.Timer.StartTime == 1234 && cameo.Progress.Timer.Clock == 70 && cameo.Progress.Rate == 0
		&& cameo.Progress.Step == 1 && cameo.ItemIndex == 68 && cameo.ItemType == AbstractType::BuildingType
		&& cameo.IsAlt == 5 && cameo.FlashEndFrame == 71);
	Check("load: scalars back", map.ScreenShakeX == 3 && map.PowerOutput == 51 && map.ActiveTabIndex == 2
		&& map.TabData.TargetValue == 81 && map.MouseCursorIndex == 10 && map.RadarSizeFactor == 1.5f);
	Check("load: unknown_11BC null, the foundation's data kept", map.unknown_11BC == nullptr
		&& map.CurrentFoundation_Data == FoundationData && map.DiplomacyHouses[0] == Fake<HouseClass>(0x4560));
	Check("load: unknown_134 cleared (InitCells)", map.unknown_134 == 0);

	// The swizzle manager: the factory, CurrentBuilding, ObjectToFollow
	// (CurrentBuildingType null: nothing asked).
	DynamicVectorClass<SwizzlePointerClass> const & asked = SwizzleManagerClass::Instance.Swizzles_Old;
	Check("load: three pointers handed to the swizzle manager, in order", asked.Count == 3
		&& asked.Items[0].ID == 0x3450 && asked.Items[0].Pointer == &map.Tabs[1].Cameos[2].CurrentFactory
		&& asked.Items[1].ID == 0x2340 && asked.Items[1].Pointer == &map.CurrentBuilding
		&& asked.Items[2].ID == 0x1230 && asked.Items[2].Pointer == &map.ObjectToFollow);
	Check("load: the pointers null until the swizzle", map.ObjectToFollow == nullptr && map.CurrentBuilding == nullptr
		&& map.Tabs[1].Cameos[2].CurrentFactory == nullptr);
	Check("load: the three cells announced themselves", SwizzleManagerClass::Instance.Swizzles_New.Count == 3);
	SwizzleManagerClass::Instance.Here_I_Am(0x1230, &TargetA);
	SwizzleManagerClass::Instance.Here_I_Am(0x2340, &TargetB);
	SwizzleManagerClass::Instance.Here_I_Am(0x3450, &TargetC);
	SwizzleManagerClass::Instance.Reset();
	Check("load: swizzled", map.ObjectToFollow == reinterpret_cast<ObjectClass *>(&TargetA)
		&& map.CurrentBuilding == reinterpret_cast<ObjectClass *>(&TargetB)
		&& map.Tabs[1].Cameos[2].CurrentFactory == reinterpret_cast<FactoryClass *>(&TargetC));
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();

	// The cells, the per-cell arrays, the zone tables and the lists.
	Check("load: the cell vector anew", map.Cells.Capacity == 0x40000 && map.Cells.IsAllocated);
	Check("load: the three cells read back in their places", Slot(1, 2) != nullptr && Slot(2, 1) != nullptr
		&& Slot(2, 2) != nullptr && Slot(2, 3) == nullptr && Slot(1, 2)->OverlayTypeIndex == 40
		&& Slot(2, 1)->OverlayTypeIndex == 41 && Slot(2, 2)->OverlayTypeIndex == 42 && Slot(2, 2)->MapCoords.X == 2
		&& Slot(2, 2)->MapCoords.Y == 2);
	bool passable = map.LevelAndPassability != nullptr;
	for (int i = 0; passable && i < 4; ++i) {
		CellLevelPassabilityStruct const & entry = map.LevelAndPassability[i];
		passable = entry.CellPassability == i + 1 && entry.CellLevel == i + 5 && entry.ZoneArrayIndex == 0x101 * (i + 1);
	}
	Check("load: the passability array read back", passable && map.LevelAndPassabilityStruct2pointer_70 != nullptr);
	bool zones = true;
	for (int i = 0; i < 13; ++i) {
		zones = zones && map.MovementZones[i] != nullptr && map.MovementZones[i][0] == i * 2 && map.MovementZones[i][1] == i * 2 + 1;
	}
	Check("load: the 13 zone arrays read back", zones);
	Check("load: the zone connections read back", map.ZoneConnections.Count == 2
		&& map.ZoneConnections.Items[0].FromMapCoords.X == 3 && map.ZoneConnections.Items[0].ToMapCoords.Y == 6
		&& map.ZoneConnections.Items[0].unknown_bool_08 && map.ZoneConnections.Items[0].Cell == nullptr
		&& map.ZoneConnections.Items[1].FromMapCoords.Y == 8 && map.ZoneConnections.Items[1].ToMapCoords.X == 9
		&& !map.ZoneConnections.Items[1].unknown_bool_08
		&& map.ZoneConnections.Items[1].Cell == reinterpret_cast<CellClass *>(static_cast<std::intptr_t>(-1)));
	bool tables = map.unknown_pointer_14 != nullptr && map.unknown_pointer_14->BucketCount == 0x100
		&& map.unknown_pointer_14->BucketGrowthStep == 0x14 && map.unknown_pointer_14->Buckets != nullptr
		&& map.unknown_pointer_14->Buckets[0].CapacityIncrement == 0x14
		&& map.unknown_pointer_14->BucketHashFunction == &MapClass::ZoneConnectionHash;
	int const steps[3] = {6, 1, 0}; // 2 x 3 x 4 over 4, 16, 64
	for (int level = 0; level < 3; ++level) {
		tables = tables && map.unknown_80[level] != nullptr && map.unknown_80[level]->BucketCount == 0x100
			&& map.unknown_80[level]->Buckets[0xFF].CapacityIncrement == 0x14 && map.SubzoneTracking[level].Count == 0
			&& map.SubzoneTracking[level].CapacityIncrement == steps[level];
	}
	Check("load: the zone tables anew, the trackers empty with their steps", tables);
	Check("load: the tagged cells and CellStructs1 read back", CellClass::TaggedCells.Count == 2
		&& CellClass::TaggedCells.Items[1].X == 5 && CellClass::TaggedCells.Items[1].Y == 6
		&& map.CellStructs1.Count == 1 && map.CellStructs1.Items[0].X == 7 && map.CellStructs1.Items[0].Y == 8);
}

void TestFailures()
{
	MouseClass & map = Map();
	ScenarioClass::Instance->Theater = 2;
	Tape layers;
	map.SidebarClass::Save(&layers);

	// The theater's write failing: its answer, nothing after the layers.
	Tape writing;
	writing.WritesLeft = layers.Writes;
	Check("save: the theater's write failing answered", map.Save(&writing) == Fail
		&& writing.Data == layers.Data && writing.Writes == layers.Writes + 1);

	// The image's read failing: its answer (the layers and the theater
	// read, the image missing).
	Tape reading;
	reading.Data = layers.Data;
	Put(reading.Data, 2);
	// CreateEmptyMap (0x565C10) not reached: the invalid cell's mark kept.
	MapClass::InvalidCell.IsoTileTypeIndex = 7;
	Check("load: the image's read failing answered", map.Load(&reading) == Fail
		&& MapClass::InvalidCell.IsoTileTypeIndex == 7 && reading.Position == reading.Data.size());
	MapClass::InvalidCell.IsoTileTypeIndex = 0xFFFF;
	// The layers' load failing: its answer, nothing more read.
	Tape nothing;
	Check("load: the layers' read failing answered", map.Load(&nothing) == Fail && nothing.Position == 0);
}

void TestTimerAndVector()
{
	// 0x4F1B00: the start on the system clock, the time left; the clock
	// word untouched.
	CDTimerClass timer;
	timer.StartTime = -5;
	timer.Clock = 77;
	timer.TimeLeft = 9;
	unsigned const before = SystemTimer::GetTime();
	ConstructSystemTimer(timer, 33);
	unsigned const after = SystemTimer::GetTime();
	Check("system timer: started now, 33 left, the clock word kept", static_cast<unsigned>(timer.StartTime) >= before
		&& static_cast<unsigned>(timer.StartTime) <= after && timer.TimeLeft == 33 && timer.Clock == 77);

	// 0x58AE60: no capacity, nothing; a buffer given, the elements built in
	// it, not owned; none given, storage of its own.
	VectorClass<SubzoneTrackingStruct> none(0, nullptr);
	Check("trackers' vector: capacity 0", none.Items == nullptr && none.Capacity == 0 && none.IsInitialized
		&& !none.IsAllocated);
	SubzoneTrackingStruct buffer[2];
	buffer[1].unknown_dword_1C = 9;
	{
		VectorClass<SubzoneTrackingStruct> lent(2, buffer);
		Check("trackers' vector: the caller's buffer, built anew, not owned", lent.Items == buffer && lent.Capacity == 2
			&& !lent.IsAllocated && buffer[1].unknown_dword_1C == 0 && buffer[1].SubzoneConnections.CapacityIncrement == 10);
	}
	VectorClass<SubzoneTrackingStruct> own(3, nullptr);
	Check("trackers' vector: its own storage", own.Items != nullptr && own.Capacity == 3 && own.IsAllocated
		&& own.Items[2].unknown_word_18 == 0 && own.Items[2].SubzoneConnections.Count == 0
		&& own.Items[2].SubzoneConnections.CapacityIncrement == 10);

	// Not reused over a map without cells, the executable reads the old
	// walk's first cell through null (a fault): under FIX
	// MapEmptyMapNoCells only.
	if constexpr (Fixes::Enabled) {
		// 0x653F50: the map layer's CreateEmptyMap (0x565C10, real since wave
		// 19b) with the same arguments, seen by its effects on a lent cell
		// table (the map has none yet, nor a size: the old walk finds no cell):
		// the rectangle {1, 2, 2, 3} kept as {0, 0, 2, 3}, the bounds 1, 1, 4,
		// 4 (3 - 1 + 2); the diamond's nine cells (X + Y 3 .. 8, |X - Y| < 2)
		// made at level 3; not reused, so the band at the edges made blank
		// (here every cell: X - Y > 1 + (0 - 1 - 2) x 2) and the sidebar
		// redrawn (Redraws one more, the bitfield 2); unknown false, so no
		// pathfinding (the passability array as it was).
		MouseClass & map = Map();
		std::vector<CellClass *> table(0x40000, nullptr);
		CellClass ** const lentItems = map.Cells.Items;
		int const lentCapacity = map.Cells.Capacity;
		map.Cells.Items = table.data();
		map.Cells.Capacity = 0x40000;
		map.MapRect = RectangleStruct{0, 0, 0, 0};
		map.Redraws = 0;
		map.RedrawBitfield = 0;
		CellLevelPassabilityStruct * const passability = map.LevelAndPassability;
		RadarClass::Instance.CreateEmptyMap(RectangleStruct{1, 2, 2, 3}, false, 3, false);
		Check("radar's CreateEmptyMap: the map's rectangle and bounds (fix)", map.MapRect.X == 0 && map.MapRect.Y == 0
			&& map.MapRect.Width == 2 && map.MapRect.Height == 3 && map.MapCoordBounds.Left == 1
			&& map.MapCoordBounds.Top == 1 && map.MapCoordBounds.Right == 4 && map.MapCoordBounds.Bottom == 4);
		int const diamond[9][2] = {{1, 2}, {2, 1}, {2, 2}, {2, 3}, {3, 2}, {3, 3}, {3, 4}, {4, 3}, {4, 4}};
		bool made = true;
		for (auto const & at : diamond) {
			CellClass const * const cell = table[static_cast<std::size_t>(at[1] * 0x200 + at[0])];
			made = made && cell != nullptr && cell->MapCoords.X == at[0] && cell->MapCoords.Y == at[1]
				&& cell->Level == 3 && cell->IsoTileTypeIndex == 0xFFFF && cell->OverlayTypeIndex == -1;
		}
		int count = 0;
		for (CellClass * cell : table) {
			count += cell != nullptr ? 1 : 0;
		}
		Check("radar's CreateEmptyMap: the nine cells at level 3, blank (fix)", made && count == 9);
		Check("radar's CreateEmptyMap: not reused (the sidebar redrawn), no pathfinding (fix)", map.Redraws == 1
			&& map.RedrawBitfield == 2 && map.LevelAndPassability == passability);
		for (CellClass *& cell : table) {
			delete cell;
			cell = nullptr;
		}
		map.Cells.Items = lentItems;
		map.Cells.Capacity = lentCapacity;
	}
}

} // namespace

int main()
{
	RulesToTheEnd();
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	ClassID cellId{};
	{
		CellClass probe;
		probe.GetClassID(&cellId);
	}
	Platform_RegisterComClass(cellId, TClassFactory<CellClass>::Create_Instance);
	// The map's tiles (LoadMapTiles at the end of the load) count each
	// visited cell for its tile: one clear tile, nothing to read. The
	// load's tile loader deletes it.
	IsometricTileTypeClass * const clear = new IsometricTileTypeClass;
	clear->VariantCount = 1;
	clear->DemandLoad = false;
	IsometricTileTypeClass * tiles[1] = {clear};
	DynamicVectorClass<IsometricTileTypeClass *> & array = IsometricTileTypeClass::Array;
	IsometricTileTypeClass ** const savedItems = array.Items;
	int const savedCount = array.Count;
	int const savedCapacity = array.Capacity;
	bool const savedAllocated = array.IsAllocated;
	array.Items = tiles;
	array.Count = 1;
	array.Capacity = 1;
	array.IsAllocated = false;
	int const savedClear = IsometricTileTypeClass::ClearTile;
	IsometricTileTypeClass::ClearTile = 0;
	// LoadMapTiles runs Game::CallBack when the system clock says so;
	// its sound service (0x406F70) is real since wave 19b; the probe
	// (tests/w19l_callbackprobe.h) only watches.
	CallBackProbe::Probe sound([] {});

	TestTimerAndVector();
	Prepare();
	TestImage();
	TestRoundTrip();
	TestFailures();

	array.Items = savedItems;
	array.Count = savedCount;
	array.Capacity = savedCapacity;
	array.IsAllocated = savedAllocated;
	IsometricTileTypeClass::ClearTile = savedClear;
	Platform_ClearComClasses();
	ScenarioClass::Instance = savedScenario;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w19g_mousesave: all passed\n");
	return 0;
}
