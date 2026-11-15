// The radar picture's turn (wave 18g): RadarClass::DrawPicture on the wave
// 10a world. The middle of the tactical view (320, 200) is on cell (12, 1)
// (TacticalClass::CoordsToCell, converted and verified earlier; checked
// first here). With RadarSizeFactor 2, the picture at {100, 50, 200, 160},
// unknown_1490 9 and unknown_1498 -2 the box's middle is (2 * 20 + 100,
// 2 * 15 + 50) = (140, 80); the box is 1280 / 30 + 1 -> 43 wide and 800 /
// 15 -> 53 high, its corner (140 - 21, 80 - 26) = (119, 54). Expected
// values by hand from the disassembly; the rectangles of the moved case
// with a small Python model of Drawing::Union and RedrawPixel's join
// (/tmp/w18g/w18g_union.py: the old box's border drawn afresh joins to
// {110, 60, 5, 3}, with the old box {110, 60, 6, 3}, with the new box
// {110, 54, 52, 53}). The radar's surface and its terrain picture are
// w15a_textspy.h pages (the surface records the pixels set and the
// copies, the picture answers y << 8 | x for a pixel); RedrawPixel,
// RefreshCrd, DrawQueuedCells and sub_6547C0 are the real ones, and so
// (since wave 18b) are the beacon manager's two calls: one beacon of the
// player's at (2560, 1280), 1 x 1, shown on frame 1 of a period of 4 (one
// frame, so its shape is not drawn); its radar pixel is (28, 34): column
// (9 * 256 - 1280 + 2560) * 2 / 256, row (1280 + 512 + 2560) * 2 / 256
// (by hand).
// VERIFIES 0x656EC0
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w15l_radartiles.h"

#include "beacon/beaconclass.h"
#include "beacon/beaconmanagerclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "radar/radarclass.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "ui/ownerdraw.h"
#include "w12u_shapespy.h"
#include "w15a_textspy.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W10a;

namespace {

struct Copy
{
	RectangleStruct To;
	Surface * Source;
	RectangleStruct From;
	bool Unknown1;
	bool Unknown2;
};

struct Set
{
	Point2D Point;
	unsigned Color;
};

// A page that records the pixels set, the copies and the rectangles
// drawn; its Lock answers the pixel asked for. As the terrain picture it
// answers y << 8 | x for a pixel.
struct Pane : W15aText::Page
{
	Pane(int width, int height) : Page(width, height) {}
	void * Lock(int x, int y) override { return &Pixels[static_cast<std::size_t>(y * Width + x)]; }
	bool SetPixel(Point2D const * point, unsigned color) override
	{
		Sets.push_back(Set{*point, color});
		return true;
	}
	unsigned GetPixel(Point2D const * point) override
	{
		return static_cast<unsigned>(point->Y << 8 | point->X);
	}
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect,
		bool unknown1, bool unknown2) override
	{
		Copies.push_back(Copy{*toRect, source, *fromRect, unknown1, unknown2});
		return true;
	}
	bool DrawRect(RectangleStruct const * rect, unsigned color) override
	{
		Rects.push_back(*rect);
		RectColors.push_back(color);
		return true;
	}
	Point2D PixelOf(void const * at) const
	{
		int const index = static_cast<int>(static_cast<unsigned short const *>(at) - Pixels.data());
		return Point2D{index % Width, index / Width};
	}
	void Forget()
	{
		Sets.clear();
		Copies.clear();
		Rects.clear();
		RectColors.clear();
	}

	std::vector<Set> Sets;
	std::vector<Copy> Copies;
	std::vector<RectangleStruct> Rects;
	std::vector<unsigned> RectColors;
};

bool RectIs(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

bool SetIs(Set const & set, int x, int y)
{
	return set.Point.X == x && set.Point.Y == y && set.Color == static_cast<unsigned>(y << 8 | x);
}

constexpr std::size_t BitBytes = 200 * 160 / 8 + 1;

bool BitsClear(RadarClass const & radar)
{
	for (std::size_t i = 0; i < BitBytes; ++i) {
		if (radar.unknown_1274[i] != 0) {
			return false;
		}
	}
	return true;
}

// The border of the old box {110, 60, 4, 3}, in the picture's coordinates,
// as RefreshCrd queues it (its columns row by row, then its rows; each
// pixel once).
Point2D const Border[10] = {{10, 10}, {13, 10}, {10, 11}, {13, 11}, {10, 12}, {13, 12}, {11, 10}, {11, 12},
	{12, 10}, {12, 12}};

} // namespace

int main()
{
	RulesToTheEnd();
	static World theWorld;
	RadarClass & radar = RadarClass::Instance;

	// The middle's cell.
	Point2D const middle{320, 200};
	CellStruct found;
	CellStruct const * const at = TacticalClass::Instance->CoordsToCell(&found, &middle);
	Check("the view's middle on (12, 1)", at->X == 12 && at->Y == 1);

	HouseClass player;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;

	// The radar: its surface and picture 200 x 160 at {100, 50}, the
	// buffer 100 x 80 (scale 2), the bits, an empty track table.
	Pane surface(200, 160);
	Pane terrain(200, 160);
	Pane sidebar(800, 600);
	Surface * const savedSidebar = DSurface::Sidebar;
	DSurface::Sidebar = &sidebar;
	radar.unknown_121C = &surface;
	radar.unknown_1220 = &terrain;
	radar.RadarSizeFactor = 2.0f;
	radar.unknown_rect_149C = RectangleStruct{100, 50, 200, 160};
	radar.unknown_1490 = 9;
	radar.unknown_1498 = -2;
	radar.unknown_1240 = 100;
	radar.unknown_1244 = 80;
	radar.unknown_123C = static_cast<unsigned char *>(::operator new(100 * 80 * 3));
	std::memset(radar.unknown_123C, 0, 100 * 80 * 3);
	radar.unknown_1274 = static_cast<unsigned char *>(::operator new(BitBytes));
	auto * table = new RadarClass::TrackTable;
	table->Buckets = new DynamicVectorClass<RadarClass::TrackedObject>[256];
	table->BucketCount = 256;
	RadarClass::TrackTable * const savedTable = radar.unknown_1258;
	radar.unknown_1258 = table;
	radar.unknown_1208 = 0x1234;
	radar.unknown_11E4 = 30;
	radar.unknown_11EC = 40;
	radar.unknown_points_125C.Clear();
	radar.unknown_cells_1224.Clear();

	// The radar's frame shape, for the case with the art set.
	ShapeSpy::Palette radarPalette;
	ShapeSpy::Sprite sprite(4, 2, 0x21);
	ConvertClass * const savedConvert = OwnerDraw::RadarConvert;
	OwnerDraw::RadarConvert = radarPalette.Get();
	void * const savedShape = RadarClass::AnimationShape;
	RadarClass::AnimationShape = sprite.Get();

	// The beacon manager: the player's beacon, hidden while none is
	// allocated.
	BeaconManagerClass & beacons = BeaconManagerClass::Instance;
	HouseClass * houses[1] = {&player};
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	HouseClass::ArrayItems = houses;
	player.ArrayIndex = 0;
	static BeaconClass beacon;
	beacon.SetCoordAndHouse(CoordStruct{2560, 1280, 0}, 0);
	beacons.Beacons[0][0] = &beacon;
	beacons.RadarBeaconSize = Point2D{1, 1};
	beacons.RadarBeaconFrameCount = 1;
	beacons.RadarBeaconAnimPeriod = 4;
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 1;
	beacons.AllocatedCount = 0;

	// 1. Nothing to do: the box worked out and counted as drawn (the art
	// set), the beacon asked, nothing drawn; the bits cleared, the redrawn
	// part as it was.
	radar.unknown_14B0 = 0;
	radar.unknown_14AC = 0;
	radar.unknown_bool_14DA = true;
	radar.unknown_bool_14D9 = false;
	radar.unknown_rect_14EC = RectangleStruct{1, 1, 1, 1};
	radar.unknown_rect_120C = RectangleStruct{1, 2, 3, 4};
	std::memset(radar.unknown_1274, 0xFF, BitBytes);
	radar.DrawPicture();
	Check("idle: the box", RectIs(radar.unknown_rect_14DC, 119, 54, 43, 53));
	Check("idle: counted as drawn", RectIs(radar.unknown_rect_14EC, 119, 54, 43, 53));
	Check("idle: nothing drawn", radar.unknown_points_125C.Count == 0 && surface.Sets.empty()
		&& surface.Copies.empty() && sidebar.Copies.empty() && sidebar.Rects.empty());
	Check("idle: the bits cleared", BitsClear(radar));
	Check("idle: the redrawn part kept", RectIs(radar.unknown_rect_120C, 1, 2, 3, 4));

	// 2. A beacon shows: the drawing runs (nothing queued), the beacon
	// drawn on the radar (its pixel queued for a redraw); not open in
	// mode 1: nothing onto the sidebar, the redrawn part given back.
	beacons.AllocatedCount = 1;
	radar.unknown_rect_1248 = RectangleStruct{5, 5, 5, 5};
	radar.DrawPicture();
	Check("beacon: its pixel queued", radar.unknown_points_125C.Count == 1 && radar.unknown_points_125C.Items[0].X == 28
		&& radar.unknown_points_125C.Items[0].Y == 34 && radar.unknown_bool_14D9);
	Check("beacon: nothing else drawn", surface.Sets.empty() && surface.Copies.empty() && sidebar.Copies.empty()
		&& sidebar.Rects.empty());
	Check("beacon: the cells' part from DrawQueuedCells (none)", RectIs(radar.unknown_rect_1248, 0, 0, 0, 0));
	Check("beacon: the redrawn part given back", RectIs(radar.unknown_rect_120C, 1, 2, 3, 4));
	beacons.AllocatedCount = 0;
	radar.unknown_points_125C.Clear();
	radar.unknown_bool_14D9 = false;

	// 3. The box moved (the art not set): the old
	// box's border queued and drawn afresh from the last queued, the queue
	// emptied, the redraw request left set (not open in mode 1); the box
	// now the one drawn.
	radar.unknown_bool_14DA = false;
	radar.unknown_rect_14EC = RectangleStruct{110, 60, 4, 3};
	radar.DrawPicture();
	bool order = surface.Sets.size() == 10;
	for (std::size_t i = 0; order && i < 10; ++i) {
		order = SetIs(surface.Sets[i], Border[9 - i].X, Border[9 - i].Y);
	}
	Check("moved: the old border drawn afresh, from the last", order);
	Check("moved: the queue emptied, the request set", radar.unknown_points_125C.Count == 0 && radar.unknown_bool_14D9);
	Check("moved: the box drawn", RectIs(radar.unknown_rect_14EC, 119, 54, 43, 53));
	Check("moved: nothing onto the sidebar, the redrawn part given back", sidebar.Copies.empty()
		&& sidebar.Rects.empty() && RectIs(radar.unknown_rect_120C, 1, 2, 3, 4) && BitsClear(radar));
	surface.Forget();

	// 4. Open in mode 1 with a queued cell, the art not set: the request
	// cleared; cell (5, 5) at column 9, row 12 (two pixels of the buffer)
	// draws picture pixels {18, 24, 5, 3}: copied from the picture onto
	// the surface, joined to the (empty) redrawn part on the screen
	// ({118, 74, 5, 3}) and each drawn afresh column by column; then that
	// part copied onto the sidebar, the box and the frame drawn.
	ScenarioClass::Instance->Theater = 0;
	W15l::RadarTiles tiles;
	tiles.Give(theWorld.At(5, 5), ColorStruct{40, 50, 60});
	radar.unknown_14B0 = 1;
	radar.unknown_14AC = 1;
	radar.unknown_bool_14D9 = true;
	radar.unknown_rect_120C = RectangleStruct{0, 0, 0, 0};
	radar.unknown_cells_1224.AddItem(CellStruct{5, 5});
	radar.DrawPicture();
	unsigned char const * const pixel = radar.unknown_123C + (100 * 12 + 9) * 3;
	Check("cell: laid into the buffer", pixel[0] == 40 && pixel[1] == 50 && pixel[2] == 60 && pixel[3] == 40
		&& pixel[4] == 50 && pixel[5] == 60);
	Check("cell: the queue emptied, the request cleared", radar.unknown_cells_1224.Count == 0 && !radar.unknown_bool_14D9);
	Check("cell: the picture's part copied onto the surface", surface.Copies.size() == 1
		&& RectIs(surface.Copies[0].To, 18, 24, 5, 3) && RectIs(surface.Copies[0].From, 18, 24, 5, 3)
		&& surface.Copies[0].Source == &terrain && !surface.Copies[0].Unknown1 && surface.Copies[0].Unknown2);
	bool pixels = surface.Sets.size() == 15;
	for (int i = 0; pixels && i < 15; ++i) {
		pixels = SetIs(surface.Sets[static_cast<std::size_t>(i)], 18 + i / 3, 24 + i % 3);
	}
	Check("cell: its pixels drawn afresh column by column", pixels);
	Check("cell: the part forgotten", RectIs(radar.unknown_rect_1248, 0, 0, 0, 0));
	Check("cell: the redrawn part on the screen", RectIs(radar.unknown_rect_120C, 118, 74, 5, 3));
	Check("cell: copied onto the sidebar", sidebar.Copies.size() == 1 && RectIs(sidebar.Copies[0].To, 118, 74, 5, 3)
		&& RectIs(sidebar.Copies[0].From, 18, 24, 5, 3) && sidebar.Copies[0].Source == &surface
		&& !sidebar.Copies[0].Unknown1 && sidebar.Copies[0].Unknown2);
	Check("cell: the box and the frame", sidebar.Rects.size() == 2 && RectIs(sidebar.Rects[0], 119, 54, 43, 53)
		&& RectIs(sidebar.Rects[1], 99, 49, 202, 162) && sidebar.RectColors[0] == 0x1234
		&& sidebar.RectColors[1] == 0x1234);
	surface.Forget();
	sidebar.Forget();

	// 5. Open in mode 1 with the art set: the whole picture is the
	// redrawn part, the frame drawn (frame 0x20 at (30, 40)), the whole
	// surface copied onto the sidebar.
	radar.unknown_bool_14DA = true;
	radar.unknown_bool_14D9 = true;
	radar.unknown_rect_120C = RectangleStruct{0, 0, 0, 0};
	ShapeSpy::Runs().clear();
	radar.DrawPicture();
	bool frameOk = ShapeSpy::Runs().size() == 1;
	if (frameOk) {
		int frame = -1;
		int column = -1;
		Point2D const where = sidebar.PixelOf(ShapeSpy::Runs()[0].Dst);
		frameOk = sprite.Owns(ShapeSpy::Runs()[0].Src, frame, column) && frame == 0x20 && where.X == 30 && where.Y == 40;
	}
	Check("art: the frame drawn", frameOk);
	Check("art: the whole picture", RectIs(radar.unknown_rect_120C, 100, 50, 200, 160) && sidebar.Copies.size() == 1
		&& RectIs(sidebar.Copies[0].To, 100, 50, 200, 160) && RectIs(sidebar.Copies[0].From, 0, 0, 200, 160));
	Check("art: the box and the frame", sidebar.Rects.size() == 2);
	sidebar.Forget();

	// 6. Open in mode 1, the box moved: the old border drawn afresh joins
	// the redrawn part ({110, 60, 5, 3}), which is copied onto the
	// sidebar; then the old box and the new one join it.
	radar.unknown_bool_14DA = false;
	radar.unknown_bool_14D9 = false;
	radar.unknown_rect_14EC = RectangleStruct{110, 60, 4, 3};
	radar.unknown_rect_120C = RectangleStruct{0, 0, 0, 0};
	ShapeSpy::Runs().clear();
	radar.DrawPicture();
	Check("moved, open: the border drawn afresh", surface.Sets.size() == 10);
	Check("moved, open: the redrawn part copied", sidebar.Copies.size() == 1
		&& RectIs(sidebar.Copies[0].To, 110, 60, 5, 3) && RectIs(sidebar.Copies[0].From, 10, 10, 5, 3));
	Check("moved, open: the boxes joined", RectIs(radar.unknown_rect_120C, 110, 54, 52, 53));
	Check("moved, open: no frame, the box drawn", ShapeSpy::Runs().empty()
		&& RectIs(radar.unknown_rect_14EC, 119, 54, 43, 53));

	radar.unknown_14B0 = 0;
	radar.unknown_14AC = 0;
	radar.unknown_bool_14DA = false;
	radar.unknown_bool_14D9 = false;
	radar.unknown_rect_120C = RectangleStruct{};
	radar.unknown_rect_14DC = RectangleStruct{};
	radar.unknown_rect_14EC = RectangleStruct{};
	radar.unknown_121C = nullptr;
	radar.unknown_1220 = nullptr;
	::operator delete(radar.unknown_123C);
	radar.unknown_123C = nullptr;
	::operator delete(radar.unknown_1274);
	radar.unknown_1274 = nullptr;
	delete[] table->Buckets;
	delete table;
	radar.unknown_1258 = savedTable;
	radar.unknown_1240 = 0;
	radar.unknown_1244 = 0;
	radar.unknown_1490 = 0;
	radar.unknown_1498 = 0;
	radar.RadarSizeFactor = 0.0f;
	RadarClass::AnimationShape = savedShape;
	OwnerDraw::RadarConvert = savedConvert;
	DSurface::Sidebar = savedSidebar;
	HouseClass::CurrentPlayer = savedPlayer;
	HouseClass::ArrayItems = savedHouses;
	beacons.Beacons[0][0] = nullptr;
	beacons.RadarBeaconSize = Point2D{};
	beacons.RadarBeaconFrameCount = 0;
	beacons.RadarBeaconAnimPeriod = 0;
	Unsorted::CurrentFrame = savedFrame;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
