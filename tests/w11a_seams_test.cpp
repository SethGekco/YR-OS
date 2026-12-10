// VERIFIES 0x5F4160 (ObjectClass::DropAsBomb, slot 59)
// VERIFIES 0x5864A0 (MapClass::IsLocationGapCovered)
// VERIFIES 0x655C50 (RadarClass::RedrawPixel)
// VERIFIES 0x657CE0 (RadarClass::sub_657CE0)
// Expected values by hand from the disassembly. The colours are packed
// with the 565 shifts (red 11 / 3, green 5 / 2, blue 0 / 3) set here.
//
// Not pinned: RedrawPixel's colour for a disguised object without a
// disguise house (the "LightGrey" scheme's shade index).
#include "w10a_world.h"

#include "display/displayclass.h"
#include "housetype/housetypeclass.h"
#include "locomotion/locomotionclass.h"
#include "session/sessionclass.h"
#include "unittype/unittypeclass.h"
#include "runtime/fixes.h"

#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// --- DropAsBomb ------------------------------------------------------------

struct Step
{
	MarkType Mark;
	bool Falling;
	bool Bomb;
	bool OnBridge;
	Layer LastLayer;
};

// A techno that records each Mark with the flags at that moment.
struct Faller : FakeTechno
{
	bool Mark(MarkType mark) override
	{
		Steps.push_back(Step{mark, IsFallingDown, IsABomb, OnBridge, LastLayer});
		return true;
	}
	std::vector<Step> Steps;
};

struct FallingFoot : FakeFoot
{
	using FakeFoot::FakeFoot;
	bool Mark(MarkType mark) override
	{
		Steps.push_back(Step{mark, IsFallingDown, IsABomb, OnBridge, LastLayer});
		return true;
	}
	std::vector<Step> Steps;
};

// A locomotor that says whether it moves and records the occupation call.
struct Mover : FakeLocomotion
{
	bool OPENYR_SYSTEM_CALL Is_Moving() override
	{
		++Asked;
		return Moving;
	}
	void OPENYR_SYSTEM_CALL Mark_All_Occupation_Bits(MarkType mark) override
	{
		++Marked;
		LastMark = mark;
	}
	bool Moving = false;
	int Asked = 0;
	int Marked = 0;
	MarkType LastMark = MarkType::Down;
};

void TestDropAsBomb()
{
	// Not a foot: the flags, off the cells, to the layer of an object
	// that is not on a bridge, back on the cells.
	{
		Faller object;
		object.OnBridge = true;
		object.LastLayer = Layer::None;
		object.ObjectClass::DropAsBomb();
		Check("drop: marked up, then down", object.Steps.size() == 2 && object.Steps[0].Mark == MarkType::Up
			&& object.Steps[1].Mark == MarkType::Down);
		if (object.Steps.size() == 2) {
			Check("drop: falling and a bomb before the first mark", object.Steps[0].Falling && object.Steps[0].Bomb
				&& object.Steps[0].OnBridge);
			Check("drop: off the bridge and in a layer before the second", !object.Steps[1].OnBridge
				&& object.Steps[1].LastLayer == object.InWhichLayer());
		}
		Check("drop: the flags stay", object.IsFallingDown && object.IsABomb && !object.OnBridge);
		Check("drop: a non-foot keeps its occupation bits", object.Unmarks == 0);
		DisplayClass::Instance.Remove(&object);
		Check("drop: it was in its layer", object.LastLayer == Layer::None);
	}

	// A foot that stands still gives up the bits at its own position.
	{
		FallingFoot foot(AbstractType::Unit);
		Mover mover;
		foot.Locomotor = &mover;
		foot.Location = CoordStruct{1408, 1408, 416};
		foot.ObjectClass::DropAsBomb();
		Check("drop: a standing foot unmarks where it is", mover.Asked == 1 && mover.Marked == 0 && foot.Unmarks == 1
			&& foot.LastUnmarked.X == 1408 && foot.LastUnmarked.Y == 1408 && foot.LastUnmarked.Z == 416);
		Check("drop: after both marks", foot.Steps.size() == 2);

		// A moving one leaves that to its locomotor (slot 39 with Up).
		mover.Moving = true;
		mover.Asked = 0;
		foot.ObjectClass::DropAsBomb();
		Check("drop: a moving foot tells its locomotor", mover.Asked == 1 && mover.Marked == 1
			&& mover.LastMark == MarkType::Up && foot.Unmarks == 1);

		// No locomotor: the executable raises a COM error; with the fix
		// the foot counts as standing still.
		if constexpr (Fixes::Enabled) {
			foot.Locomotor = nullptr;
			foot.ObjectClass::DropAsBomb();
			Check("drop: a foot without a locomotor unmarks where it is (fix)", foot.Unmarks == 2);
		}
		DisplayClass::Instance.Remove(&foot);
	}
}

// --- IsLocationGapCovered --------------------------------------------------

void TestGapCovered()
{
	world.Reset();
	MapClass & map = MapClass::Instance;
	int const savedLevelHeight = MapClass::LevelHeight;
	MapClass::LevelHeight = 104;
	CoordStruct at{5 * 256 + 128, 5 * 256 + 128, 0};

	// On the ground: the cell itself.
	Check("gap: none", !map.IsLocationGapCovered(at));
	world.At(5, 5).unknown_13C = 1;
	Check("gap: the cell under the position", map.IsLocationGapCovered(at));
	world.At(5, 5).unknown_13C = -1;
	Check("gap: a count below one is none", !map.IsLocationGapCovered(at));
	world.At(5, 5).unknown_13C = 0;

	// One level up (odd): one cell up the map and its south-eastern
	// neighbour, both.
	at.Z = 104;
	world.At(4, 4).unknown_13C = 1;
	Check("gap: odd level, only the cell up the map", !map.IsLocationGapCovered(at));
	world.At(5, 5).unknown_13C = 2;
	Check("gap: odd level, both cells", map.IsLocationGapCovered(at));
	world.At(4, 4).unknown_13C = 0;
	Check("gap: odd level, only the neighbour", !map.IsLocationGapCovered(at));

	// Two levels up (even): one cell up the map alone.
	at.Z = 208;
	Check("gap: even level, the cell up the map is not covered", !map.IsLocationGapCovered(at));
	world.At(4, 4).unknown_13C = 1;
	world.At(5, 5).unknown_13C = 0;
	Check("gap: even level, that cell alone decides", map.IsLocationGapCovered(at));
	// Three levels: two cells up and the neighbour of that.
	at.Z = 312;
	Check("gap: three levels look two cells up", !map.IsLocationGapCovered(at));
	world.At(3, 3).unknown_13C = 1;
	Check("gap: three levels, both", map.IsLocationGapCovered(at));
	world.At(3, 3).unknown_13C = 0;
	world.At(4, 4).unknown_13C = 0;
	MapClass::LevelHeight = savedLevelHeight;
}

// --- the radar -------------------------------------------------------------

// A surface of 32-bit cells that records what it is asked.
struct Picture : Surface
{
	Picture(int width, int height) : Pixels(static_cast<std::size_t>(width * height), 0u)
	{
		Width = width;
		Height = height;
	}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool SetPixel(Point2D const * point, unsigned color) override
	{
		++Sets;
		Order.push_back(*point);
		Pixels[static_cast<std::size_t>(point->Y * Width + point->X)] = color;
		return true;
	}
	unsigned GetPixel(Point2D const * point) override
	{
		return Pixels[static_cast<std::size_t>(point->Y * Width + point->X)];
	}
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool unknown1,
		bool unknown2) override
	{
		++Copies;
		LastTo = *toRect;
		LastFrom = *fromRect;
		LastSource = source;
		LastUnknown1 = unknown1;
		LastUnknown2 = unknown2;
		return true;
	}
	unsigned & At(int x, int y) { return Pixels[static_cast<std::size_t>(y * Width + x)]; }
	std::vector<unsigned> Pixels;
	std::vector<Point2D> Order;
	int Sets = 0;
	int Copies = 0;
	RectangleStruct LastTo{};
	RectangleStruct LastFrom{};
	Surface * LastSource = nullptr;
	bool LastUnknown1 = true;
	bool LastUnknown2 = false;
};

// A techno whose disguise the test sets.
struct Blip : FakeTechno
{
	bool IsDisguised() const override { return Masked; }
	HouseClass * GetDisguiseHouse(bool) const override { return Mask; }
	bool Masked = false;
	HouseClass * Mask = nullptr;
};

void TestRadar()
{
	world.Reset();
	RadarClass & radar = RadarClass::Instance;
	static Picture picture(8, 6);
	static Picture terrain(8, 6);
	static DynamicVectorClass<RadarClass::TrackedObject> buckets[256];
	static RadarClass::TrackTable table;
	table.Buckets = buckets;
	radar.unknown_121C = &picture;
	radar.unknown_1220 = &terrain;
	radar.unknown_1258 = &table;
	radar.RadarSizeFactor = 1.0f;
	radar.unknown_1490 = 0;
	radar.unknown_1498 = 10;
	radar.unknown_rect_149C = RectangleStruct{100, 200, 8, 6};
	radar.unknown_rect_120C = RectangleStruct{0, 0, 0, 0};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 3; // "controlled by the player" is "is the player's house"
	int window = 0;
	void * const savedWindow = Game::hWnd;
	Game::hWnd = nullptr;
	world.Rules.FlashFrameTime = 2;

	static HouseTypeClass country;
	static HouseTypeClass passive;
	passive.MultiplayPassive = true;
	static HouseClass player, enemy, bystander;
	player.ArrayIndex = 0;
	enemy.ArrayIndex = 1;
	bystander.ArrayIndex = 2;
	player.Type = &country;
	enemy.Type = &country;
	bystander.Type = &passive;
	player.Color = ColorStruct{255, 128, 64};
	enemy.Color = ColorStruct{8, 4, 248};
	unsigned const playerColor = (64u >> 3) | ((128u >> 2) << 5) | ((255u >> 3) << 11); // 0xFC08
	unsigned const enemyColor = (248u >> 3) | ((4u >> 2) << 5) | ((8u >> 3) << 11);     // 0x083F
	static UnitTypeClass type;

	// Pixel (2, 2) is cell (7, 5): a = 2, b = 12; (b + a) / 2 + 0.5 = 7.5,
	// (b - a) / 2 + 0.5 = 5.5. Pixel (0, 0) is cell (5, 5).
	Point2D const point{2, 2};
	terrain.At(2, 2) = 0x1234;

	// No player: nothing.
	HouseClass::CurrentPlayer = nullptr;
	radar.RedrawPixel(&point);
	Check("pixel: nothing without a player", picture.Sets == 0 && radar.unknown_rect_120C.Width == 0);
	HouseClass::CurrentPlayer = &player;

	// Outside the surface: nothing.
	for (Point2D const outside : {Point2D{-1, 2}, Point2D{8, 2}, Point2D{2, -1}, Point2D{2, 6}}) {
		radar.RedrawPixel(&outside);
	}
	Check("pixel: nothing outside the surface", picture.Sets == 0 && radar.unknown_rect_120C.Width == 0);

	// Without a game window neither the shroud nor the gap counts: the
	// terrain's pixel is copied, and the pixel starts the redrawn
	// rectangle at the picture's corner plus the point.
	world.At(7, 5).unknown_13C = 1;
	radar.RedrawPixel(&point);
	Check("pixel: no window, the terrain's pixel", picture.Sets == 1 && picture.At(2, 2) == 0x1234);
	Check("pixel: starts the redrawn rectangle", radar.unknown_rect_120C.X == 102 && radar.unknown_rect_120C.Y == 202
		&& radar.unknown_rect_120C.Width == 1 && radar.unknown_rect_120C.Height == 1);

	// With a window: under the player's gap the terrain at half
	// brightness. 0x1234 is red 2, green 0x11, blue 0x14 in 565; as bytes
	// 0x10, 0x44, 0xA0; halved 0x08, 0x22, 0x50; packed 1, 8, 10.
	Game::hWnd = &window;
	radar.RedrawPixel(&point);
	Check("pixel: under the player's gap, half brightness", picture.At(2, 2) == ((1u << 11) | (8u << 5) | 10u));
	world.At(7, 5).unknown_13C = 0;

	// Under the shroud (the cell is not Mapped): black.
	radar.RedrawPixel(&point);
	Check("pixel: under the shroud, black", picture.At(2, 2) == 0);
	world.At(7, 5).AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
	radar.RedrawPixel(&point);
	Check("pixel: a mapped cell shows the terrain", picture.At(2, 2) == 0x1234);

	// The redrawn rectangle: a pixel to the right of it widens it one
	// further than the pixel (quirk), one left of or above it by the
	// difference.
	radar.unknown_rect_120C = RectangleStruct{102, 202, 1, 1};
	world.At(8, 5).AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
	world.At(7, 6).AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
	world.At(6, 5).AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
	world.At(7, 4).AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
	world.At(6, 4).AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
	Point2D const right{3, 2};
	radar.RedrawPixel(&right);
	Check("rect: a pixel right of it makes it three wide, not two", radar.unknown_rect_120C.X == 102
		&& radar.unknown_rect_120C.Width == 3 && radar.unknown_rect_120C.Height == 1);
	Point2D const below{2, 3};
	radar.RedrawPixel(&below);
	Check("rect: a pixel below it makes it three high", radar.unknown_rect_120C.Y == 202
		&& radar.unknown_rect_120C.Height == 3 && radar.unknown_rect_120C.Width == 3);
	Point2D const leftAbove{1, 1};
	radar.RedrawPixel(&leftAbove);
	Check("rect: a pixel left of and above it grows it by the difference", radar.unknown_rect_120C.X == 101
		&& radar.unknown_rect_120C.Y == 201 && radar.unknown_rect_120C.Width == 4 && radar.unknown_rect_120C.Height == 4);
	radar.RedrawPixel(&point);
	Check("rect: a pixel inside changes nothing", radar.unknown_rect_120C.X == 101 && radar.unknown_rect_120C.Width == 4
		&& radar.unknown_rect_120C.Height == 4);

	// Tracked objects: the bucket is the low byte of X - 5 Y; only an
	// entry at this very pixel counts.
	Blip foe;
	foe.TypePtr = &type;
	foe.Owner = &enemy;
	Blip own;
	own.TypePtr = &type;
	own.Owner = &player;
	DynamicVectorClass<RadarClass::TrackedObject> & bucket = buckets[(2 - 2 * 5) & 0xFF];
	bucket.AddItem(RadarClass::TrackedObject{&foe, Point2D{7, 3}, &foe}); // same bucket, another pixel
	radar.RedrawPixel(&point);
	Check("object: another pixel of the same bucket does not count", picture.At(2, 2) == 0x1234);
	bucket.AddItem(RadarClass::TrackedObject{&foe, point, &foe});
	bucket.AddItem(RadarClass::TrackedObject{&own, point, &own});
	radar.RedrawPixel(&point);
	Check("object: the first listed gives the colour", picture.At(2, 2) == enemyColor);

	// Under the shroud only the player's own objects show.
	world.At(7, 5).AltFlags = 0;
	radar.RedrawPixel(&point);
	Check("object: under the shroud the enemy is passed over", picture.At(2, 2) == playerColor);
	world.At(7, 5).AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);

	// A RadarInvisible type shows only to its allies.
	type.RadarInvisible = true;
	radar.RedrawPixel(&point);
	Check("object: RadarInvisible, not allied: passed over; the player's own shows", picture.At(2, 2) == playerColor);
	player.Allies = 1u << 1;
	radar.RedrawPixel(&point);
	Check("object: RadarInvisible shows to an ally", picture.At(2, 2) == enemyColor);
	player.Allies = 0;
	type.RadarInvisible = false;

	// An Insignificant type shows when RadarVisible, or when its owner's
	// country takes part.
	type.Insignificant = true;
	radar.RedrawPixel(&point);
	Check("object: Insignificant of a country that takes part shows", picture.At(2, 2) == enemyColor);
	foe.Owner = &bystander;
	own.Owner = &bystander;
	radar.RedrawPixel(&point);
	Check("object: Insignificant of a passive country does not", picture.At(2, 2) == 0x1234);
	type.RadarVisible = true;
	bystander.Color = ColorStruct{0, 255, 0};
	radar.RedrawPixel(&point);
	Check("object: unless the type is RadarVisible", picture.At(2, 2) == ((255u >> 2) << 5));
	type.RadarVisible = false;
	type.Insignificant = false;
	foe.Owner = &enemy;
	own.Owner = &player;

	// A disguised object shows its disguise house's colour.
	foe.Masked = true;
	foe.Mask = &player;
	radar.RedrawPixel(&point);
	Check("object: the disguise house's colour", picture.At(2, 2) == playerColor);
	foe.Masked = false;

	// The flash: inverted while the timer is in an odd FlashFrameTime
	// step, for the player's own object only.
	bucket.Count = 0;
	bucket.AddItem(RadarClass::TrackedObject{&own, point, &own});
	own.RadarFlashTimer.StartTime = -1;
	own.RadarFlashTimer.TimeLeft = 5; // (5 - 1) / 2 = 2: even
	radar.RedrawPixel(&point);
	Check("flash: an even step is plain", picture.At(2, 2) == playerColor);
	own.RadarFlashTimer.TimeLeft = 4; // (4 - 1) / 2 = 1: odd
	radar.RedrawPixel(&point);
	Check("flash: an odd step is inverted", picture.At(2, 2) == ~playerColor);
	own.RadarFlashTimer.StartTime = Unsorted::CurrentFrame - 2; // 2 of 4 used: (2 - 1) / 2 = 0
	radar.RedrawPixel(&point);
	Check("flash: the frames gone by count", picture.At(2, 2) == playerColor);
	own.RadarFlashTimer.StartTime = Unsorted::CurrentFrame - 1; // 3 left: (3 - 1) / 2 = 1
	radar.RedrawPixel(&point);
	Check("flash: odd again", picture.At(2, 2) == ~playerColor);
	own.RadarFlashTimer.StartTime = Unsorted::CurrentFrame - 4; // used up
	radar.RedrawPixel(&point);
	Check("flash: a timer that ran out is plain", picture.At(2, 2) == playerColor);
	own.RadarFlashTimer.StartTime = -1;
	own.RadarFlashTimer.TimeLeft = 0;
	radar.RedrawPixel(&point);
	Check("flash: nothing left is plain", picture.At(2, 2) == playerColor);
	// Another house's object never flashes.
	own.Owner = &enemy;
	own.RadarFlashTimer.TimeLeft = 4;
	radar.RedrawPixel(&point);
	Check("flash: not for another house's object", picture.At(2, 2) == enemyColor);
	// FIX RadarFlashZeroTime: a FlashFrameTime of 0 is no flash (the
	// executable divides by zero; SIGFPE by default).
	own.Owner = &player;
	if constexpr (Fixes::Enabled) {
		world.Rules.FlashFrameTime = 0;
		radar.RedrawPixel(&point);
		Check("flash: a step of 0 frames is plain", picture.At(2, 2) == playerColor);
	}
	world.Rules.FlashFrameTime = 2;
	own.RadarFlashTimer.TimeLeft = 0;
	bucket.Count = 0;

	// sub_657CE0 with a window: every pixel, row by row.
	picture.Sets = 0;
	picture.Order.clear();
	radar.sub_657CE0();
	bool rowByRow = picture.Order.size() == 48;
	for (std::size_t i = 0; rowByRow && i < picture.Order.size(); ++i) {
		rowByRow = picture.Order[i].X == static_cast<int>(i % 8) && picture.Order[i].Y == static_cast<int>(i / 8);
	}
	Check("redraw: with a window every pixel is drawn, row by row", picture.Sets == 48 && rowByRow && picture.Copies == 0);
	Check("redraw: shrouded pixels are black, mapped ones the terrain's", picture.At(0, 0) == 0 && picture.At(2, 2) == 0x1234);

	// Without one: the terrain picture is copied whole (slot 2 with both
	// surfaces' rectangles, false, true), no pixel is drawn.
	Game::hWnd = nullptr;
	picture.Sets = 0;
	radar.sub_657CE0();
	Check("redraw: without a window one whole copy", picture.Copies == 1 && picture.Sets == 0
		&& picture.LastSource == &terrain && picture.LastTo.Width == 8 && picture.LastTo.Height == 6
		&& picture.LastFrom.Width == 8 && picture.LastFrom.Height == 6 && !picture.LastUnknown1 && picture.LastUnknown2);

	radar.unknown_121C = nullptr;
	radar.unknown_1220 = nullptr;
	radar.unknown_1258 = nullptr;
	Game::hWnd = savedWindow;
	SessionClass::Instance.GameMode = savedMode;
	HouseClass::CurrentPlayer = nullptr;
	for (DynamicVectorClass<RadarClass::TrackedObject> & each : buckets) {
		each.Clear();
	}
}

} // namespace

int main()
{
	World theWorld;
	worldPointer = &theWorld;

	TestDropAsBomb();
	TestGapCovered();
	TestRadar();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
