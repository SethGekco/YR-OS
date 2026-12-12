// The map object's layers, state pack and planning cursor, and the
// scenario's cell lighting walk (wave 27b, batch 11). Expected values by
// hand from the disassembly:
// - DisplayClass::Remove (0x4A9770): nothing for a null object or one
//   whose LastLayer (+0x94) is -1. Else the layer LastLayer names
//   (LayerArray, 0x8A0360, 0x18 bytes each) searched through its
//   FindItemIndex (slot 4): found below Count, that one entry removed
//   (Count less one, the rest moved down) and LastLayer -1. Not found
//   there: every layer from the first sheds every entry of the object
//   (the search again after each removal), then LastLayer -1.
// - DisplayClass::Pack_State (0x4ADA30): the scenario's Theater
//   (+0x1258), MapRect (+0xEC) and VisibleRect (+0xFC) at 0, 4 and 0x14;
//   at 0x28 each waypoint 0 .. 701 IsDefinedWaypoint (0x68BD80) answers
//   yes for, as its number and X + Y * 1000 (GetWaypointCoords 0x68BCC0,
//   twice), their count at 0x24; then a word for the cell count and, for
//   each cell of the walk (0x578350, 0x578290), 21 bytes: MapCoords
//   (+0x24), IsoTileTypeIndex (+0x38), SubTileIndex, Level, SlopeIndex
//   (+0x11A..+0x11C), OverlayTypeIndex (+0x44), OverlayData (+0x11E),
//   IsIceGrowthAllowed (+0x119), the tag's type (+0x3C, +0x24; 0 without
//   either); the count; answers the bytes written. The second stack
//   argument (ret 8) is not read.
// - DisplayClass::Unpack_State (0x4ADBA0): the reverse: Theater, the two
//   rectangles, each listed waypoint set (SetWaypoint 0x68BF50) with X the
//   remainder and Y the quotient of a signed division by 1000 (idiv: toward
//   zero); the cell count passed over; each cell of the walk takes its
//   fields from its record in order (not MapCoords, not the tag).
// - DisplayClass::PlanningAction (0x4AE9B0): the action as given when
//   the player has no planning waypoint at the cell (0x5023B0); else the
//   jump table at 0x4AE9F8 through the index bytes at 0x4AEA08
//   (00 00 01 03 02 02 03 03 01 03 01 for actions 1 .. 11, read from the
//   executable): 1, 2 -> 0x2D; 3, 9, 11 -> 0x32; 5, 6 -> 0x31; the rest the
//   action.
// - ScenarioClass::UpdateCellLighting (0x4AE4C0): the map's cell walk,
//   CellClass::UpdateCellLighting (0x484680) on each cell until the walk
//   answers null; checked against twin cells given the same call.
// - DisplayClass::CursorTimer exit routine (0x5BDA20): only a once-only
//   guard bit (0xABF250, bit 0) set; the timer (a CDTimerClass) has
//   nothing to destroy.
// The walk with MapRect.Width 2 visits (1, 2), (2, 1), (2, 2), then
// (2, 3) (MapClass::CellIteratorNext, pinned by its own test): a null
// pointer at (2, 3) ends it after three cells.
// VERIFIES 0x4A9770
// VERIFIES 0x4ADA30
// VERIFIES 0x4ADBA0
// VERIFIES 0x4AE9B0
// VERIFIES 0x4AE4C0
// VERIFIES 0x5BDA20
#include "fakes.h"

#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "house/houseclass.h"
#include "layer/layerclass.h"
#include "map/mapclass.h"
#include "map/waypointpathclass.h"
#include "scenario/scenarioclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// --- Remove ----------------------------------------------------------------

std::vector<ObjectClass *> Items(LayerClass const & layer)
{
	return std::vector<ObjectClass *>(layer.Items, layer.Items + layer.Count);
}

void Fill(int index, std::vector<ObjectClass *> const & objects)
{
	LayerClass & layer = LayerArray[index];
	layer.Count = 0;
	for (ObjectClass * object : objects) {
		layer.AddItem(object);
	}
}

void ClearLayers()
{
	for (LayerClass & layer : LayerArray) {
		layer.Count = 0;
	}
}

void TestRemove()
{
	DisplayClass & map = DisplayClass::Instance;
	FakeObject a;
	FakeObject b;
	FakeObject c;
	FakeObject subject;

	ClearLayers();
	map.Remove(nullptr);
	Check("remove: null, nothing", LayerArray[0].Count == 0);

	// No layer recorded: nothing, wherever it is.
	Fill(2, {&a, &subject, &b});
	subject.LastLayer = Layer::None;
	map.Remove(&subject);
	Check("remove: no layer, left where it is", Items(LayerArray[2]) == std::vector<ObjectClass *>{&a, &subject, &b});

	// Found in its layer: the first entry there removed, the rest kept,
	// other layers left alone.
	Fill(0, {&subject, &c});
	Fill(2, {&a, &subject, &b, &subject});
	subject.LastLayer = Layer::Ground; // 2
	map.Remove(&subject);
	Check("remove: the first entry of its layer", Items(LayerArray[2]) == std::vector<ObjectClass *>{&a, &b, &subject});
	Check("remove: other layers untouched", Items(LayerArray[0]) == std::vector<ObjectClass *>{&subject, &c});
	Check("remove: no layer after", subject.LastLayer == Layer::None);

	// Last in its layer.
	Fill(4, {&a, &subject});
	subject.LastLayer = Layer::Top; // 4
	map.Remove(&subject);
	Check("remove: the last entry", Items(LayerArray[4]) == std::vector<ObjectClass *>{&a}
		&& subject.LastLayer == Layer::None);

	// Not in the layer it names: every layer loses every entry of it.
	Fill(0, {&subject, &a, &subject});
	Fill(1, {&b});
	Fill(2, {&subject, &subject});
	Fill(3, {&c});
	Fill(4, {&a, &subject, &b, &subject, &subject});
	subject.LastLayer = Layer::Air; // 3, which does not hold it
	map.Remove(&subject);
	Check("remove: astray, layer 0 cleared of it", Items(LayerArray[0]) == std::vector<ObjectClass *>{&a});
	Check("remove: astray, layers 1 and 3 kept", Items(LayerArray[1]) == std::vector<ObjectClass *>{&b}
		&& Items(LayerArray[3]) == std::vector<ObjectClass *>{&c});
	Check("remove: astray, layer 2 emptied", LayerArray[2].Count == 0);
	Check("remove: astray, layer 4 cleared of it", Items(LayerArray[4]) == std::vector<ObjectClass *>{&a, &b});
	Check("remove: astray, no layer after", subject.LastLayer == Layer::None);

	// Astray and nowhere: only the layer forgotten.
	Fill(1, {&a});
	subject.LastLayer = Layer::Surface;
	map.Remove(&subject);
	Check("remove: nowhere", subject.LastLayer == Layer::None && Items(LayerArray[1]) == std::vector<ObjectClass *>{&a});
	ClearLayers();
}

// --- The map state ---------------------------------------------------------

struct Board
{
	Board() : Pointers(0x40000, nullptr)
	{
		MapClass::Instance.Cells.Items = Pointers.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Pointers.size());
	}
	~Board()
	{
		for (CellClass * cell : Made) {
			cell->AttachedTag = nullptr;
			delete cell;
		}
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass * Put(int x, int y)
	{
		auto * const cell = new CellClass;
		cell->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		Pointers[static_cast<std::size_t>(y * 512 + x)] = cell;
		Made.push_back(cell);
		return cell;
	}
	std::vector<CellClass *> Pointers;
	std::vector<CellClass *> Made;
};

struct Bytes
{
	std::vector<unsigned char> Data;
	void Int(std::uint32_t value)
	{
		for (int i = 0; i < 4; ++i) {
			Data.push_back(static_cast<unsigned char>(value >> (8 * i)));
		}
	}
	void Byte(unsigned value) { Data.push_back(static_cast<unsigned char>(value)); }
	void Rect(int x, int y, int w, int h)
	{
		Int(static_cast<std::uint32_t>(x));
		Int(static_cast<std::uint32_t>(y));
		Int(static_cast<std::uint32_t>(w));
		Int(static_cast<std::uint32_t>(h));
	}
};

void TestState()
{
	Board board;
	DisplayClass & map = DisplayClass::Instance;
	map.MapRect = RectangleStruct{0, 0, 2, 2};
	map.VisibleRect = RectangleStruct{-3, 4, 5, 6};

	ScenarioClass * const scenario = new ScenarioClass();
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = scenario;
	scenario->Theater = 3;
	for (CellStruct & waypoint : scenario->Waypoints) {
		waypoint = UndefinedWaypointCell;
	}
	scenario->Waypoints[0] = CellStruct{3, 4};
	scenario->Waypoints[5] = CellStruct{10, 0};    // Y 0, X not: defined
	scenario->Waypoints[701] = CellStruct{511, 300}; // the last one asked

	auto * const type = new TagTypeClass; // never destroyed (see w23l_displayini)
	auto * const tag = new TagClass;
	tag->Type = type;
	auto * const untyped = new TagClass;

	CellClass * const first = board.Put(1, 2);
	first->IsoTileTypeIndex = 0x11223344;
	first->SubTileIndex = 5;
	first->Level = 3;
	first->SlopeIndex = 7;
	first->OverlayTypeIndex = 0x55;
	first->OverlayData = 9;
	first->IsIceGrowthAllowed = true;
	first->AttachedTag = tag;
	CellClass * const second = board.Put(2, 1);
	second->IsoTileTypeIndex = 0xFFFF;
	second->SubTileIndex = -1;
	second->Level = -2;
	second->SlopeIndex = 0;
	second->OverlayTypeIndex = -1;
	second->OverlayData = 0;
	second->AttachedTag = untyped;
	CellClass * const third = board.Put(2, 2);
	third->IsoTileTypeIndex = 0x20;
	third->SubTileIndex = 0;
	third->Level = 0;
	third->SlopeIndex = 0xC8;
	third->OverlayTypeIndex = 0x1234;
	third->OverlayData = 0xFE;
	CellClass * const away = board.Put(5, 5); // past the walk's end at (2, 3)
	away->IsoTileTypeIndex = 77;

	Bytes expected;
	expected.Int(3);
	expected.Rect(0, 0, 2, 2);
	expected.Rect(-3, 4, 5, 6);
	expected.Int(3); // three waypoints
	expected.Int(0);
	expected.Int(4003);
	expected.Int(5);
	expected.Int(10);
	expected.Int(701);
	expected.Int(300511);
	expected.Int(3); // three cells
	auto cell = [&](int x, int y, std::uint32_t tile, unsigned sub, unsigned level, unsigned slope,
		std::uint32_t overlay, unsigned data, unsigned ice, std::uint32_t tagType) {
		expected.Int(static_cast<std::uint32_t>(x) | (static_cast<std::uint32_t>(y) << 16));
		expected.Int(tile);
		expected.Byte(sub);
		expected.Byte(level);
		expected.Byte(slope);
		expected.Int(overlay);
		expected.Byte(data);
		expected.Byte(ice);
		expected.Int(tagType);
	};
	cell(1, 2, 0x11223344, 5, 3, 7, 0x55, 9, 1,
		static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(type)));
	cell(2, 1, 0xFFFF, 0xFF, 0xFE, 0, 0xFFFFFFFF, 0, 0, 0);
	cell(2, 2, 0x20, 0, 0, 0xC8, 0x1234, 0xFE, 0, 0);

	std::vector<unsigned char> buffer(0x400, 0xCC);
	int const written = map.Pack_State(buffer.data());
	Check("pack: the bytes written", written == static_cast<int>(expected.Data.size()));
	Check("pack: the layout", std::memcmp(buffer.data(), expected.Data.data(), expected.Data.size()) == 0);
	Check("pack: nothing after it", buffer[expected.Data.size()] == 0xCC);

	// Unpack: a buffer of its own. A waypoint at 2005 and one at -1500
	// (idiv: -500, -1); the count word is not read (written 99 here); the
	// walk's three cells take records 1 .. 3; MapCoords and the tag are
	// passed over.
	Bytes in;
	in.Int(5);
	in.Rect(1, 2, 3, 4);
	in.Rect(5, 6, 7, 8);
	in.Int(2);
	in.Int(7);
	in.Int(2005);
	in.Int(9);
	in.Int(static_cast<std::uint32_t>(-1500));
	in.Int(99);
	auto record = [&](std::uint32_t tile, unsigned sub, unsigned level, unsigned slope, std::uint32_t overlay,
		unsigned data, unsigned ice) {
		in.Int(0x00630063); // MapCoords (99, 99), not read
		in.Int(tile);
		in.Byte(sub);
		in.Byte(level);
		in.Byte(slope);
		in.Int(overlay);
		in.Byte(data);
		in.Byte(ice);
		in.Int(0xDEADBEEF); // the tag's type, not read
	};
	record(0x40, 1, 2, 3, 0x70, 4, 0);
	record(0x41, 0x80, 0xFF, 0x14, 0xFFFFFFFF, 0xAA, 1);
	record(0x42, 6, 0, 0, 0x33, 0, 2); // ice 2 copied as a byte: true
	scenario->Waypoints[0] = CellStruct{3, 4};
	map.Unpack_State(in.Data.data());
	Check("unpack: the theater", scenario->Theater == 5);
	Check("unpack: the rectangles", map.MapRect.X == 1 && map.MapRect.Y == 2 && map.MapRect.Width == 3
		&& map.MapRect.Height == 4 && map.VisibleRect.X == 5 && map.VisibleRect.Y == 6 && map.VisibleRect.Width == 7
		&& map.VisibleRect.Height == 8);
	Check("unpack: waypoint 7 at (5, 2)", scenario->Waypoints[7].X == 5 && scenario->Waypoints[7].Y == 2);
	Check("unpack: waypoint 9 at (-500, -1)", scenario->Waypoints[9].X == -500 && scenario->Waypoints[9].Y == -1);
	Check("unpack: unlisted waypoints kept", scenario->Waypoints[0].X == 3 && scenario->Waypoints[0].Y == 4
		&& scenario->Waypoints[701].X == 511);
	// The walk is reset after the rectangles are read: Width 3 starts at
	// (1, 3), which holds no cell, so no cell changed.
	Check("unpack: a walk over the new width finds no cell", first->IsoTileTypeIndex == 0x11223344
		&& second->IsoTileTypeIndex == 0xFFFF && third->IsoTileTypeIndex == 0x20);

	// Again with Width 2 in the buffer: the three cells take their records.
	Bytes again;
	again.Int(5);
	again.Rect(0, 0, 2, 2);
	again.Rect(5, 6, 7, 8);
	again.Int(0);
	again.Int(3);
	again.Data.insert(again.Data.end(), in.Data.begin() + 0x3C, in.Data.end());
	map.Unpack_State(again.Data.data());
	Check("unpack: first cell", first->IsoTileTypeIndex == 0x40 && first->SubTileIndex == 1 && first->Level == 2
		&& first->SlopeIndex == 3 && first->OverlayTypeIndex == 0x70 && first->OverlayData == 4
		&& !first->IsIceGrowthAllowed);
	Check("unpack: second cell", second->IsoTileTypeIndex == 0x41 && second->SubTileIndex == static_cast<char>(0x80)
		&& second->Level == -1 && second->SlopeIndex == 0x14 && second->OverlayTypeIndex == -1
		&& second->OverlayData == 0xAA && second->IsIceGrowthAllowed);
	Check("unpack: third cell", third->IsoTileTypeIndex == 0x42 && third->SubTileIndex == 6 && third->Level == 0
		&& third->SlopeIndex == 0 && third->OverlayTypeIndex == 0x33 && third->OverlayData == 0
		&& third->IsIceGrowthAllowed);
	Check("unpack: coordinates and tags kept", first->MapCoords.X == 1 && first->MapCoords.Y == 2
		&& first->AttachedTag == tag && second->AttachedTag == untyped && third->AttachedTag == nullptr);
	Check("unpack: the cell past the walk untouched", away->IsoTileTypeIndex == 77);

	ScenarioClass::Instance = savedScenario;
	delete scenario;
	map.MapRect = RectangleStruct{};
	map.VisibleRect = RectangleStruct{};
}

// --- Lighting --------------------------------------------------------------

void TestLighting()
{
	Board board;
	MapClass & map = MapClass::Instance;
	map.MapRect = RectangleStruct{0, 0, 2, 2};
	ScenarioClass * const scenario = new ScenarioClass();
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = scenario;
	scenario->AmbientCurrent = 40;
	scenario->NormalLighting.Level = 30;
	scenario->NormalLighting.Ground = 5;

	CellClass * const walked[3] = {board.Put(1, 2), board.Put(2, 1), board.Put(2, 2)};
	CellClass * const away = board.Put(3, 3); // (2, 3) is empty: the walk stops before it
	CellClass twins[3];
	for (int i = 0; i < 3; ++i) {
		walked[i]->Level = static_cast<char>(i + 1);
		walked[i]->Ambient = static_cast<unsigned short>(100 * i);
		walked[i]->Intensity = 0x10000; // 1.0
		walked[i]->Intensity_Normal = 0x7777;
		walked[i]->Color1_Blue = 0x7777;
		twins[i].Level = walked[i]->Level;
		twins[i].Ambient = walked[i]->Ambient;
		twins[i].Intensity = walked[i]->Intensity;
		twins[i].Intensity_Normal = 0x7777;
		twins[i].Color1_Blue = 0x7777;
		twins[i].UpdateCellLighting();
	}
	away->Intensity_Normal = 0x7777;
	away->Color1_Blue = 0x7777;
	ScenarioClass::UpdateCellLighting();
	for (int i = 0; i < 3; ++i) {
		Check("lighting: each walked cell lit", walked[i]->Intensity_Normal == twins[i].Intensity_Normal
			&& walked[i]->Color1_Blue == twins[i].Color1_Blue && walked[i]->Intensity_Normal != 0x7777);
	}
	Check("lighting: the cell past the walk untouched", away->Intensity_Normal == 0x7777 && away->Color1_Blue == 0x7777);

	ScenarioClass::Instance = savedScenario;
	delete scenario;
	map.MapRect = RectangleStruct{};
}

// --- Planning --------------------------------------------------------------

void TestPlanning()
{
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass player;
	HouseClass::CurrentPlayer = &player;
	player.EnsurePlanningPathExists(2);
	player.PlanningPaths[2]->Waypoints.AddItem(WaypointClass{7 * 256 + 10, 8 * 256 + 20, 0});
	CellStruct const marked{7, 8};
	CellStruct const empty{7, 9};
	int const onWaypoint[13] = {0, 0x2D, 0x2D, 0x32, 4, 0x31, 0x31, 7, 8, 0x32, 10, 0x32, 12};
	for (int action = 0; action < 13; ++action) {
		Check("planning: on a waypoint, the table", DisplayClass::PlanningAction(action, &marked) == onWaypoint[action]);
		Check("planning: no waypoint, the action", DisplayClass::PlanningAction(action, &empty) == action);
	}
	Check("planning: past the table", DisplayClass::PlanningAction(0x2C, &marked) == 0x2C
		&& DisplayClass::PlanningAction(-1, &marked) == -1);
	HouseClass::CurrentPlayer = savedPlayer;
}

} // namespace

int main()
{
	Check("cursor timer: nothing to destroy", std::is_trivially_destructible_v<decltype(DisplayClass::CursorTimer)>
		&& std::is_same_v<decltype(DisplayClass::CursorTimer), CDTimerClass>);
	TestRemove();
	TestState();
	TestLighting();
	TestPlanning();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
