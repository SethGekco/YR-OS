// TechnoClass slot 276 (wave 14b, upper range): the pip-scale pips under
// the health bar. Expected values by hand from the disassembly of
// 0x709A90: a building's pips from (X + 6, Y - 1), 4 right and 2 down
// each, in PIPS.SHP; anything else's from (X - 5, Y), 4 right each, in
// PIPS2.SHP, an infantry's 11 further right; the spawns (docked frame 1);
// a building's occupants (frame 6 empty); the cargo row (from the last
// place back: an infantry's Pip, a vehicle's 5 with Size - 1 places of 3
// below it; an absorber's from the first place: Pip or 4); MindControl
// (frame 1 filled, the overload pip 3 or 4); Tiberium (the gems' and the
// others' shares of the pips each rounded: frame 5, then 2); Ammo (PIPS2
// frame 13 three higher, or per PipWrap place 15 plus the highest row
// still loaded, 14 for none); the self-heal sign (PIPS frame 13 or 20 at
// (+38, -32) for a vehicle, (+19, -35) for an infantry, darkened in the
// first 6 frames of the heal period while hurt); the group digit in a
// black box outlined in the owner's colour, printed through 0x4A66D0
// (converted, wave 15a: read back off the surface's pixels).
// The draws go through the converted CC_Draw_Shape onto a 2-byte surface
// with recorder blitters; each frame of a test shape is one pixel at its
// own place in the shape's data, so a run's source names the shape and
// frame and its destination the point.
// VERIFIES 0x709A90
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "bitfont/bitfont.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/blitters.h"
#include "graphics/pipshapes.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "rules/rulesclass.h"
#include "spawn/spawnmanagerclass.h"
#include "types/weapontypeclass.h"
#include "ui/shapebuttonclass.h"
#include "w15a_ownedfont.h"

#include <algorithm>
#include <cstdint>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

constexpr int Side = 128;
constexpr int Frames = 24;
constexpr int PixelBase = 0x400;

struct Pip
{
	int Shape; // 0 PIPS.SHP, 1 PIPS2.SHP
	int Frame;
	int X;
	int Y;
	bool Dark;
};

std::vector<Pip> pips;

// A shape of 24 one-pixel frames, each frame's pixel at its own offset.
struct TestShape
{
	TestShape()
	{
		SHPStruct * const shape = Shape();
		shape->Type = 0;
		shape->Width = 1;
		shape->Height = 1;
		shape->Frames = Frames;
		for (int i = 0; i < Frames; ++i) {
			SHPFrame * const frame = SHPStruct::FrameHeader(shape, i);
			frame->Left = 0;
			frame->Top = 0;
			frame->Width = 1;
			frame->Height = 1;
			frame->Flags = 0;
			frame->Offset = PixelBase + i;
			Bytes[PixelBase + i] = static_cast<unsigned char>(i + 1);
		}
	}
	SHPStruct * Shape() { return reinterpret_cast<SHPStruct *>(Bytes); }
	alignas(8) unsigned char Bytes[PixelBase + Frames] = {};
};

TestShape pipsShape;
TestShape pips2Shape;

struct Box
{
	RectangleStruct Rect;
	unsigned Color;
	bool Outline;
};

// The drawing surface: 2 bytes a pixel; its fills and outlines recorded.
struct TestSurface final : BSurface
{
	TestSurface() : BSurface(Side, Side, 2, nullptr) {}
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Boxes.push_back(Box{rect, color, false});
		return true;
	}
	bool DrawRect(RectangleStruct const * rect, unsigned color) override
	{
		Boxes.push_back(Box{*rect, color, true});
		return true;
	}
	std::vector<Box> Boxes;
};

TestSurface * screen = nullptr;

struct Recorder final : Blitter
{
	explicit Recorder(bool dark) : Dark(dark) {}
	void Note(void * dst, unsigned char * src)
	{
		unsigned char * const base = static_cast<unsigned char *>(screen->Buffer.Block);
		int const at = static_cast<int>(static_cast<unsigned char *>(dst) - base) / 2;
		int shape = 0;
		int frame = static_cast<int>(src - pipsShape.Bytes) - PixelBase;
		if (frame < 0 || frame >= Frames) {
			shape = 1;
			frame = static_cast<int>(src - pips2Shape.Bytes) - PixelBase;
		}
		pips.push_back(Pip{shape, frame, at % Side, at / Side, Dark});
	}
	void Blit_Copy(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int, int) override
	{
		Note(dst, src);
	}
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int, int,
		unsigned short) override
	{
		Note(dst, src);
	}
	void Blit_Move(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int) override
	{
		Note(dst, src);
	}
	void Blit_Move_Tinted(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int,
		unsigned short) override
	{
		Note(dst, src);
	}
	bool Dark;
};

// The palette's blitters: all the plain recorder but the one the darkened
// flags (0x601) select, which records the pip as darkened.
struct Palette
{
	Palette(Blitter * plain, Blitter * dark) : Convert(BytePalette{}, BytePalette{}, &Screen, 2, true)
	{
		int const count = static_cast<int>(sizeof(Convert.Blitters) / sizeof(Convert.Blitters[0]));
		for (int i = 0; i < count; ++i) {
			Convert.Blitters[i] = reinterpret_cast<Blitter *>(static_cast<std::uintptr_t>(0x1000 + 0x10 * i));
		}
		auto indexOf = [&](unsigned flags) {
			Blitter * const chosen = Convert.SelectPlainBlitter(static_cast<BlitterFlags>(flags));
			return static_cast<int>((reinterpret_cast<std::uintptr_t>(chosen) - 0x1000) / 0x10);
		};
		PlainIndex = indexOf(0x600);
		DarkIndex = indexOf(0x601);
		for (int i = 0; i < count; ++i) {
			Convert.Blitters[i] = i == DarkIndex ? dark : plain;
		}
		for (RLEBlitter *& entry : Convert.RLEBlitters) {
			entry = nullptr;
		}
	}
	~Palette()
	{
		for (Blitter *& entry : Convert.Blitters) {
			entry = nullptr;
		}
	}
	BSurface Screen{1, 1, 2, nullptr};
	ConvertClass Convert;
	int PlainIndex = 0;
	int DarkIndex = 0;
};

// The font: every digit 7 wide and 3 high, a box whose middle row holds
// the digit's value in its pixels 1 to 4 (bit 0 leftmost); lines 12 high.
std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[10 * 4] = {};
BitFont::InternalData fontData{};

void MakeFont(BitFont & font)
{
	fontData.SymbolDataSize = 4;
	fontData.FontHeight = 3;
	fontData.SymbolTable = symbols.data();
	fontData.Bitmaps = bitmaps;
	for (int d = 0; d < 10; ++d) {
		symbols[static_cast<std::size_t>(u'0' + d)] = static_cast<unsigned short>(d + 1);
		unsigned char * const glyph = &bitmaps[d * 4];
		glyph[0] = 7;
		glyph[1] = 0xFE;
		glyph[2] = static_cast<unsigned char>(0x82 | (d & 1) << 6 | (d & 2) << 4 | (d & 4) << 2 | (d & 8));
		glyph[3] = 0xFE;
	}
	// Data of its own: the destructor frees it.
	W15aFont::Own(font, fontData, sizeof bitmaps);
	font.GlyphRowBytes = 1;
	font.LineHeight = 12;
	font.TabWidth = 8;
	font.CharSpacing = 1;
}

// The group digit, printed (0x4A66D0) into the surface's pixels; Draw
// fills them with Blank first (black ink is 0).
constexpr unsigned short Blank = 0xBEEF;

unsigned short PixelAt(int x, int y)
{
	return static_cast<unsigned short const *>(screen->Buffer.Block)[y * Side + x];
}

// The digit whose box has its top left at (x, y), drawn in `color`; -1
// when there is no whole box in that colour there.
int DigitAt(int x, int y, unsigned color)
{
	unsigned short const ink = static_cast<unsigned short>(color);
	for (int i = 0; i < 7; ++i) {
		if (PixelAt(x + i, y) != ink || PixelAt(x + i, y + 2) != ink) {
			return -1;
		}
	}
	if (PixelAt(x, y + 1) != ink || PixelAt(x + 6, y + 1) != ink) {
		return -1;
	}
	int digit = 0;
	for (int bit = 0; bit < 4; ++bit) {
		if (PixelAt(x + 1 + bit, y + 1) == ink) {
			digit |= 1 << bit;
		}
	}
	return digit;
}

// Whether nothing was printed (the pixels all Blank, as Draw left them).
bool NothingPrinted()
{
	unsigned short const * const pixels = static_cast<unsigned short const *>(screen->Buffer.Block);
	for (int i = 0; i < Side * Side; ++i) {
		if (pixels[i] != Blank) {
			return false;
		}
	}
	return true;
}

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

bool Is(Pip const & pip, int shape, int frame, int x, int y, bool dark = false)
{
	return pip.Shape == shape && pip.Frame == frame && pip.X == x && pip.Y == y && pip.Dark == dark;
}

// A row of pips of one shape: frames[i] at (x + i * dx, y + i * dy).
bool Row(std::size_t from, int shape, std::vector<int> const & frames, int x, int y, int dx, int dy)
{
	if (pips.size() < from + frames.size()) {
		return false;
	}
	for (std::size_t i = 0; i < frames.size(); ++i) {
		int const n = static_cast<int>(i);
		if (!Is(pips[from + i], shape, frames[i], x + n * dx, y + n * dy)) {
			return false;
		}
	}
	return true;
}

RectangleStruct const whole{0, 0, Side, Side};

void Draw(TechnoClass const & techno, Point2D const & location, RectangleStruct const * bounds = &whole)
{
	pips.clear();
	unsigned short * const pixels = static_cast<unsigned short *>(screen->Buffer.Block);
	std::fill(pixels, pixels + Side * Side, Blank);
	screen->Boxes.clear();
	Point2D const original{location.X + 10, location.Y - 10};
	techno.TechnoClass::DrawPipScalePips(&location, &original, bounds);
}

void TestSpawnsAndOccupants(HouseClass & house)
{
	// A vehicle at (20, 40): the row from (15, 40) in PIPS2, 4 apart.
	static UnitTypeClass type;
	type.Strength = 100;
	type.SpawnsNumber = 3;
	FakeUnit unit;
	unit.Type = &type;
	unit.Owner = &house;
	unit.Health = 100;
	unit.Group = -1;
	SpawnManagerClass manager{};
	LentNodes<SpawnControl *> lent{manager.SpawnedNodes};
	SpawnControl nodes[2]{};
	SpawnControl * items[2] = {&nodes[0], &nodes[1]};
	manager.SpawnedNodes.Items = items;
	manager.SpawnedNodes.Count = 2;
	nodes[0].Status = SpawnControl::Idle;
	nodes[1].Status = SpawnControl::Reloading;
	unit.SpawnManager = &manager;
	Draw(unit, Point2D{20, 40});
	Check("spawns: two docked of three", pips.size() == 3 && Row(0, 1, {1, 1, 0}, 15, 40, 4, 0));
	nodes[1].Status = SpawnControl::Attacking;
	Draw(unit, Point2D{20, 40});
	Check("spawns: one docked", pips.size() == 3 && Row(0, 1, {1, 0, 0}, 15, 40, 4, 0));
	// Deliberate change: without a manager none counts as docked.
	unit.SpawnManager = nullptr;
	Draw(unit, Point2D{20, 40});
	Check("spawns: no manager, none docked", pips.size() == 3 && Row(0, 1, {0, 0, 0}, 15, 40, 4, 0));
	type.SpawnsNumber = 0;

	// A building at (60, 30): the row from (66, 29) in PIPS, 4 right and
	// 2 down each. Three places, one occupied.
	static BuildingTypeClass buildingType;
	buildingType.Strength = 100;
	buildingType.MaxNumberOccupants = 3;
	buildingType.ShowOccupantPips = true;
	static InfantryTypeClass occupantType;
	occupantType.OccupyPip = 7; // +0xE00
	int const occupied = 7;
	FakeInfantry occupant;
	occupant.Type = &occupantType;
	FakeBuilding building;
	building.Type = &buildingType;
	building.Owner = &house;
	building.Health = 100;
	building.Group = -1;
	building.Occupants.AddItem(&occupant);
	Draw(building, Point2D{60, 30});
	Check("occupants: the occupant's pip, then two empty", pips.size() == 3
		&& Row(0, 0, {occupied, 6, 6}, 66, 29, 4, 2));
	buildingType.ShowOccupantPips = false;
	Draw(building, Point2D{60, 30});
	Check("occupants: not shown", pips.empty());
	buildingType.ShowOccupantPips = true;
	// Spawns on a building: PIPS, its step; without a manager, frame 0.
	buildingType.SpawnsNumber = 2;
	Draw(building, Point2D{60, 30});
	Check("building spawns, then occupants from the same start", pips.size() == 5
		&& Row(0, 0, {0, 0}, 66, 29, 4, 2) && Row(2, 0, {occupied, 6, 6}, 66, 29, 4, 2));
	// A Tiberium building (PipScale 2) draws nothing at all.
	buildingType.PipScale = 2;
	Draw(building, Point2D{60, 30});
	Check("building with Tiberium pips: nothing", pips.empty());
	buildingType.PipScale = 0;
	buildingType.SpawnsNumber = 0;
	buildingType.MaxNumberOccupants = 0;
	building.Occupants.Clear();

	// An absorber's cargo from the first place: an infantry's Pip, 4 for a
	// vehicle; more passengers than places are not all drawn, and do not
	// stop the drawing (deliberate change: the original writes past the
	// row).
	buildingType.UnitAbsorb = true;
	buildingType.Passengers = 3;
	buildingType.PipScale = 3;
	static InfantryTypeClass riderType;
	riderType.Pip = 2;
	riderType.TechnoTypeClass::Size = 1.0;
	static UnitTypeClass carType;
	carType.TechnoTypeClass::Size = 2.0;
	FakeInfantry rider1;
	FakeInfantry rider2;
	FakeUnit car1;
	FakeUnit car2;
	rider1.Type = &riderType;
	rider2.Type = &riderType;
	car1.Type = &carType;
	car2.Type = &carType;
	building.Passengers.FirstPassenger = &rider1;
	rider1.NextObject = &car1;
	building.Passengers.NumPassengers = 2;
	Draw(building, Point2D{60, 30});
	Check("absorber: infantry pip, then 4, then empty", pips.size() == 3 && Row(0, 0, {2, 4, 0}, 66, 29, 4, 2));
	car1.NextObject = &rider2;
	rider2.NextObject = &car2;
	building.Passengers.NumPassengers = 4;
	Draw(building, Point2D{60, 30});
	Check("absorber: four passengers, three places", pips.size() == 3 && Row(0, 0, {2, 4, 2}, 66, 29, 4, 2));
	building.Passengers.FirstPassenger = nullptr;
	building.Passengers.NumPassengers = 0;
	rider1.NextObject = car1.NextObject = rider2.NextObject = nullptr;
	Retire(building);
}

void TestCargo(HouseClass & house)
{
	// Four places; an infantry (Size 1, Pip 2) then a vehicle (Size 2):
	// the total size 3, from place 2 back: 2; then 3 and 5.
	static UnitTypeClass type;
	type.Strength = 100;
	type.Passengers = 4;
	type.PipScale = 3;
	static InfantryTypeClass riderType;
	riderType.Pip = 2;
	riderType.TechnoTypeClass::Size = 1.0;
	static UnitTypeClass carType;
	carType.TechnoTypeClass::Size = 2.0;
	FakeUnit unit;
	unit.Type = &type;
	unit.Owner = &house;
	unit.Health = 100;
	unit.Group = -1;
	FakeInfantry rider;
	FakeUnit car;
	FakeUnit car2;
	rider.Type = &riderType;
	car.Type = &carType;
	car2.Type = &carType;
	unit.Passengers.FirstPassenger = &rider;
	rider.NextObject = &car;
	unit.Passengers.NumPassengers = 2;
	Draw(unit, Point2D{20, 40});
	Check("cargo: 5, 3, 2, empty", pips.size() == 4 && Row(0, 1, {5, 3, 2, 0}, 15, 40, 4, 0));
	// A Gunner type: the first place at the start, the rest two places on.
	type.Gunner = true;
	Draw(unit, Point2D{20, 40});
	Check("gunner: the first place, then a gap of two", pips.size() == 4 && Is(pips[0], 1, 5, 15, 40)
		&& Row(1, 1, {3, 2, 0}, 27, 40, 4, 0));
	type.Gunner = false;
	// An infantry carrier: 11 further right.
	static InfantryTypeClass carrierType;
	carrierType.Strength = 100;
	carrierType.Passengers = 4;
	carrierType.PipScale = 3;
	FakeInfantry carrier;
	carrier.Type = &carrierType;
	carrier.Owner = &house;
	carrier.Health = 100;
	carrier.Group = -1;
	carrier.Passengers.FirstPassenger = &rider;
	carrier.Passengers.NumPassengers = 2;
	Draw(carrier, Point2D{20, 40});
	Check("infantry carrier: from (26, 40)", pips.size() == 4 && Row(0, 1, {5, 3, 2, 0}, 26, 40, 4, 0));
	carrier.Passengers.FirstPassenger = nullptr;
	carrier.Passengers.NumPassengers = 0;
	// Total size 5 in four places: nothing more is drawn, not even the
	// self-heal sign or the group.
	car.NextObject = &car2;
	unit.Passengers.NumPassengers = 3;
	house.UnitsSelfHeal = 1;
	unit.Group = 3;
	Draw(unit, Point2D{20, 40});
	Check("cargo too large: nothing", pips.empty() && NothingPrinted() && screen->Boxes.empty());
	// Exactly full (size 4: two infantry and a vehicle) still draws.
	FakeInfantry rider2;
	rider2.Type = &riderType;
	car.NextObject = &rider2;
	Draw(unit, Point2D{20, 40});
	Check("cargo exactly full: drawn, then the rest", pips.size() == 5 && Row(0, 1, {2, 5, 3, 2}, 15, 40, 4, 0)
		&& Is(pips[4], 0, 20, 15 + 38, 40 - 32)
		&& DigitAt(16, 4, Drawing::RGB_To_Int(house.Color.R, house.Color.G, house.Color.B)) == 4);
	house.UnitsSelfHeal = 0;
	unit.Group = -1;
	unit.Passengers.FirstPassenger = nullptr;
	unit.Passengers.NumPassengers = 0;
	rider.NextObject = car.NextObject = nullptr;
}

void TestScales(HouseClass & house)
{
	static UnitTypeClass type;
	type.Strength = 100;
	FakeUnit unit;
	unit.Type = &type;
	unit.Owner = &house;
	unit.Health = 100;
	unit.Group = -1;

	// MindControl: four pips (the primary's Damage), two controlled.
	static WeaponTypeClass weapon;
	weapon.Damage = 4;
	type.Weapon[0].WeaponType = &weapon;
	type.PipScale = 5;
	CaptureManagerClass capture;
	ControlNode nodes[2];
	ControlNode * nodePointers[2] = {&nodes[0], &nodes[1]};
	capture.ControlNodes.SetCapacity(2, nodePointers);
	capture.ControlNodes.Count = 2;
	capture.MaxControlNodes = 3;
	unit.CaptureManager = &capture;
	Draw(unit, Point2D{20, 40});
	Check("mind control: two of four", pips.size() == 4 && Row(0, 1, {1, 1, 0, 0}, 15, 40, 4, 0));
	// Overloading (infinite and over the maximum): one more pip, frame 3
	// while the warning shows, else 4.
	capture.InfiniteMindControl = true;
	capture.MaxControlNodes = 1;
	capture.OverloadPipState = 2;
	Draw(unit, Point2D{20, 40});
	Check("mind control overloading, warning", pips.size() == 5 && Row(0, 1, {1, 1, 0, 0, 3}, 15, 40, 4, 0));
	capture.OverloadPipState = 0;
	Draw(unit, Point2D{20, 40});
	Check("mind control overloading", pips.size() == 5 && Row(0, 1, {1, 1, 0, 0, 4}, 15, 40, 4, 0));
	unit.CaptureManager = nullptr;
	capture.ControlNodes.Count = 0;
	type.Weapon[0].WeaponType = nullptr;

	// Tiberium: five pips, Storage 16. Gems 4 (1.25 + 0.5: one pip),
	// the rest 6 + 1 (2.1875 + 0.5: two).
	type.PipScale = 2;
	type.Storage = 16;
	unit.Tiberium.Tiberiums[0] = 6.0f;
	unit.Tiberium.Tiberiums[1] = 4.0f;
	unit.Tiberium.Tiberiums[2] = 1.0f;
	unit.Tiberium.Tiberiums[3] = 0.0f;
	Draw(unit, Point2D{20, 40});
	Check("tiberium: one gem pip, two others", pips.size() == 5 && Row(0, 1, {5, 2, 2, 0, 0}, 15, 40, 4, 0));
	// The rest 6 + 1 + 1 (2.5 + 0.5: three, the half rounds up); gems 6
	// (1.875 + 0.5: two).
	unit.Tiberium.Tiberiums[1] = 6.0f;
	unit.Tiberium.Tiberiums[3] = 1.0f;
	Draw(unit, Point2D{20, 40});
	Check("tiberium: two gem pips, three others", pips.size() == 5 && Row(0, 1, {5, 5, 2, 2, 2}, 15, 40, 4, 0));
	for (float & amount : unit.Tiberium.Tiberiums) {
		amount = 0.0f;
	}
	Draw(unit, Point2D{20, 40});
	Check("tiberium: empty", pips.size() == 5 && Row(0, 1, {0, 0, 0, 0, 0}, 15, 40, 4, 0));
	type.Storage = 0;

	// Ammo without PipWrap: PIPS2 frame 13, 3 higher, one per filled pip
	// (4 pips, 2 of 4 rounds: 2.5 truncated).
	type.PipScale = 1;
	type.Ammo = 4;
	unit.Ammo = 2;
	Draw(unit, Point2D{20, 40});
	Check("ammo: two of frame 13", pips.size() == 2 && Row(0, 1, {13, 13}, 15, 37, 4, 0));
	unit.Ammo = 0;
	Draw(unit, Point2D{20, 40});
	Check("ammo: none", pips.empty());
	// PipWrap 2 of 6: three rows; each place shows 15 plus the highest row
	// still loaded there, 14 for none.
	type.Ammo = 6;
	type.PipWrap = 2;
	unit.Ammo = 3;
	Draw(unit, Point2D{20, 40});
	Check("ammo wrap: 3 of 6", pips.size() == 2 && Row(0, 1, {16, 15}, 15, 37, 4, 0));
	unit.Ammo = 6;
	Draw(unit, Point2D{20, 40});
	Check("ammo wrap: full", pips.size() == 2 && Row(0, 1, {17, 17}, 15, 37, 4, 0));
	unit.Ammo = 0;
	Draw(unit, Point2D{20, 40});
	Check("ammo wrap: empty", pips.size() == 2 && Row(0, 1, {14, 14}, 15, 37, 4, 0));
	type.PipWrap = -1;
	unit.Ammo = 6;
	Draw(unit, Point2D{20, 40});
	Check("ammo wrap negative: nothing", pips.empty());
	type.PipWrap = 0;

	// A building's ammo: PIPS2 still, 3 higher, 2 down a place.
	static BuildingTypeClass buildingType;
	buildingType.Strength = 100;
	buildingType.PipScale = 1;
	buildingType.Ammo = 2;
	FakeBuilding building;
	building.Type = &buildingType;
	building.Owner = &house;
	building.Health = 100;
	building.Group = -1;
	building.Ammo = 2;
	Draw(building, Point2D{60, 30});
	Check("building ammo: from (66, 26)", pips.size() == 2 && Row(0, 1, {13, 13}, 66, 26, 4, 2));
	Retire(building);
	type.PipScale = 0;
	type.Ammo = 0;
	unit.Ammo = 0;
}

void TestSelfHeal(HouseClass & house)
{
	static UnitTypeClass type;
	type.Strength = 100;
	FakeUnit unit;
	unit.Type = &type;
	unit.Owner = &house;
	unit.Health = 50;
	unit.Group = -1;
	RulesClass::Instance->SelfHealUnitFrames = 100;
	RulesClass::Instance->SelfHealInfantryFrames = 50;

	Draw(unit, Point2D{20, 40});
	Check("no self-heal: nothing", pips.empty());
	// A vehicle of a house that heals units: PIPS frame 20 at (15 + 38,
	// 40 - 32); darkened at frame 203 (3 <= 5) while hurt.
	house.UnitsSelfHeal = 1;
	Unsorted::CurrentFrame = 203;
	Draw(unit, Point2D{20, 40});
	Check("unit self-heal: darkened", pips.size() == 1 && Is(pips[0], 0, 20, 53, 8, true));
	Unsorted::CurrentFrame = 206;
	Draw(unit, Point2D{20, 40});
	Check("unit self-heal: frame 6 of the period, plain", pips.size() == 1 && Is(pips[0], 0, 20, 53, 8));
	Unsorted::CurrentFrame = 205;
	unit.Health = 100;
	Draw(unit, Point2D{20, 40});
	Check("unit self-heal: unhurt, plain", pips.size() == 1 && Is(pips[0], 0, 20, 53, 8));
	unit.Health = 50;
	// An Organic vehicle heals with the infantry: frame 13, the infantry's
	// period (205 % 50 = 5).
	type.Organic = true;
	Draw(unit, Point2D{20, 40});
	Check("organic unit, units healed: nothing", pips.empty());
	house.InfantrySelfHeal = 1;
	Draw(unit, Point2D{20, 40});
	Check("organic unit, infantry healed: frame 13 darkened", pips.size() == 1 && Is(pips[0], 0, 13, 53, 8, true));
	type.Organic = false;
	Draw(unit, Point2D{20, 40});
	Check("unit, both healed: frame 20", pips.size() == 1 && Is(pips[0], 0, 20, 53, 8, true));
	house.UnitsSelfHeal = 0;
	Draw(unit, Point2D{20, 40});
	Check("unit, infantry healed only: nothing", pips.empty());

	// An infantry: from (26, 40); the sign at (26 + 19, 40 - 35).
	static InfantryTypeClass infantryType;
	infantryType.Strength = 100;
	FakeInfantry soldier;
	soldier.Type = &infantryType;
	soldier.Owner = &house;
	soldier.Health = 100;
	soldier.Group = -1;
	Draw(soldier, Point2D{20, 40});
	Check("infantry self-heal: unhurt, plain", pips.size() == 1 && Is(pips[0], 0, 13, 45, 5));
	soldier.Health = 99;
	Unsorted::CurrentFrame = 256;
	Draw(soldier, Point2D{20, 40});
	Check("infantry self-heal: hurt, frame 6 of the period, plain", pips.size() == 1 && Is(pips[0], 0, 13, 45, 5));
	Unsorted::CurrentFrame = 250;
	Draw(soldier, Point2D{20, 40});
	Check("infantry self-heal: hurt, darkened", pips.size() == 1 && Is(pips[0], 0, 13, 45, 5, true));
	house.InfantrySelfHeal = 0;
	Unsorted::CurrentFrame = 0;
}

void TestGroup(HouseClass & house, BitFont & font)
{
	static UnitTypeClass type;
	type.Strength = 100;
	FakeUnit unit;
	unit.Type = &type;
	unit.Owner = &house;
	unit.Health = 100;
	house.Color = ColorStruct{200, 100, 50};
	unsigned const color = Drawing::RGB_To_Int(200, 100, 50);
	WideChar const digit[2] = {u'3', 0};
	int const width = font.GetTextWidth(digit, 0);
	Check("a digit has a width", width > 0);

	// Group 2 shows "3" at (20 - 4, 40 - 36): measured with padding 2 and
	// -2, the box one pixel wider to the left: (16 - 2 - 1, 4 + 2,
	// width + 4 + 1, 12 - 4).
	unit.Group = 2;
	Draw(unit, Point2D{20, 40});
	RectangleStruct const box{13, 6, width + 5, 8};
	Check("group: the box filled black, outlined in the owner's colour", screen->Boxes.size() == 2
		&& Same(screen->Boxes[0].Rect, box) && screen->Boxes[0].Color == 0 && !screen->Boxes[0].Outline
		&& Same(screen->Boxes[1].Rect, box) && screen->Boxes[1].Color == color && screen->Boxes[1].Outline);
	// Printed at (16, 4) of the bounds, in the owner's colour (scheme -1),
	// one digit (the pixel after the box is clear).
	Check("group: printed", DigitAt(16, 4, color) == 3 && PixelAt(24, 4) == Blank && PixelAt(15, 4) == Blank);
	// Group 9 shows "0".
	unit.Group = 9;
	Draw(unit, Point2D{20, 40});
	Check("group 9: 0", DigitAt(16, 4, color) == 0);
	// Groups 10 and -1: nothing.
	unit.Group = 10;
	Draw(unit, Point2D{20, 40});
	Check("group 10: nothing", NothingPrinted() && screen->Boxes.empty());
	unit.Group = -1;
	Draw(unit, Point2D{20, 40});
	Check("no group: nothing", NothingPrinted() && screen->Boxes.empty());
	// The box cut to the bounds before it is widened: bounds from x 15.
	unit.Group = 0;
	RectangleStruct const cut{15, 0, 100, 100};
	Draw(unit, Point2D{20, 40}, &cut);
	RectangleStruct const cutBox{14, 6, width + 4 - 1 + 1, 8};
	// The print is given the bounds: (16, 4) of them is (31, 4).
	Check("group: the box cut, then widened", screen->Boxes.size() == 2 && Same(screen->Boxes[0].Rect, cutBox)
		&& DigitAt(31, 4, color) == 1 && DigitAt(16, 4, color) == -1);
	// An infantry's is 3 higher, and its row starts 11 further right (the
	// digit does not move right).
	static InfantryTypeClass infantryType;
	infantryType.Strength = 100;
	FakeInfantry soldier;
	soldier.Type = &infantryType;
	soldier.Owner = &house;
	soldier.Health = 100;
	soldier.Group = 4;
	Draw(soldier, Point2D{20, 40});
	Check("infantry group: 3 higher", DigitAt(16, 1, color) == 5);
	// A building's at the same place as a vehicle's.
	static BuildingTypeClass buildingType;
	buildingType.Strength = 100;
	FakeBuilding building;
	building.Type = &buildingType;
	building.Owner = &house;
	building.Health = 100;
	building.Group = 1;
	Draw(building, Point2D{20, 40});
	Check("building group", pips.empty() && DigitAt(16, 4, color) == 2);
	Retire(building);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	static TestSurface surface;
	screen = &surface;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &surface;
	static Recorder plain(false);
	static Recorder dark(true);
	static Palette palette(&plain, &dark);
	Check("the darkened flag picks its own blitter", palette.DarkIndex != palette.PlainIndex);
	ShapeButtonClass::PalettePal = &palette.Convert;
	FileSystem::PIPS_SHP = pipsShape.Shape();
	FileSystem::PIPS2_SHP = pips2Shape.Shape();
	static BitFont font;
	MakeFont(font);
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;

	static HouseClass house;

	TestSpawnsAndOccupants(house);
	TestCargo(house);
	TestScales(house);
	TestSelfHeal(house);
	TestGroup(house, font);

	BitFont::Instance = savedFont;
	FileSystem::PIPS_SHP = nullptr;
	FileSystem::PIPS2_SHP = nullptr;
	ShapeButtonClass::PalettePal = nullptr;
	DSurface::Temp = savedTemp;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
