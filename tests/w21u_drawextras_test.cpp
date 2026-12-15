// TechnoClass::DrawExtras (wave 21b, upper range): what is drawn over a
// techno. Nothing while sinking; the Ivan bomb's cursor (BOMBCURS.SHP, the
// bomb's frame: 12 for a death bomb) and the wrench over a building being
// repaired (WRENCH.SHP; frame (frame count % rate) * 6 / (rate - 1), rate
// GetAnimSpeed(14) / 4, at least 2), each through the mouse's palette at the
// screen point of the drawing place unless the cell is shrouded (the bomb's
// cut to the view, the wrench's to `bounds`); the veterancy chevron unless
// disguised to the player or hidden; a selected building's front bracket
// lines (Draw_Quarter_Lines four times, then three single quarter lines
// toward the near top corner), slot 274 while alive and allied (or with
// EnemyHealth) and the health bar; the hovered object's health bar; the
// talk bubble through PALETTE_PAL at `location` while its timer runs.
// Expected values by hand from the disassembly. The shapes go through the
// converted CC_Draw_Shape onto a byte surface with recorder blitters (one
// one-pixel frame each, as w13u_healthbar_test does): a run's source names
// the shape and frame, its destination the point. The drawing place
// (512, 0, 0) is the client point (60, 30) on the world's view (x: 512 *
// 60 / 2 / 256; y: 512 * 30 / 2 / 256). The slots the function calls are
// recorders of the test's techno.
// VERIFIES 0x6F5190
#include "w12n_common.h"

#include "bomb/bombclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "game/gameoptionsclass.h"
#include "graphics/blitters.h"
#include "graphics/pipshapes.h"
#include "graphics/shpstruct.h"
#include "library/library.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace W12n;

namespace {

constexpr int Side = 64;
constexpr int Frames = 13;
constexpr int PixelBase = 0x200;

// A shape of 13 one-pixel frames, each frame's pixel at its own offset.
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

TestShape bombShape;
TestShape wrenchShape;
TestShape bubbleShape;
BSurface * screen = nullptr;

struct Drawn
{
	char Palette; // 'M' the mouse's, 'P' PALETTE_PAL
	char Shape;   // 'B' bomb, 'W' wrench, 'T' talk bubble
	int Frame;
	int X;
	int Y;
};

std::vector<Drawn> drawn;

struct Recorder final : Blitter
{
	explicit Recorder(char palette) : Palette(palette) {}
	void Note(void * dst, unsigned char * src)
	{
		unsigned char * const base = static_cast<unsigned char *>(screen->Buffer.Block);
		int const at = static_cast<int>(static_cast<unsigned char *>(dst) - base);
		char shape = '?';
		int frame = -1;
		for (auto const & [name, test] : {std::pair<char, TestShape *>{'B', &bombShape}, {'W', &wrenchShape},
				 {'T', &bubbleShape}}) {
			int const offset = static_cast<int>(src - test->Bytes) - PixelBase;
			if (offset >= 0 && offset < Frames) {
				shape = name;
				frame = offset;
			}
		}
		drawn.push_back(Drawn{Palette, shape, frame, at % Side, at / Side});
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
	char Palette;
};

struct Palette
{
	explicit Palette(Blitter * blitter) : Convert(BytePalette{}, BytePalette{}, &Screen, 1, true)
	{
		for (Blitter *& entry : Convert.Blitters) {
			entry = blitter;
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
	BSurface Screen{1, 1, 1, nullptr};
	ConvertClass Convert;
};

// The bracket lines drawn on the tactical view (DrawLineAZ, slot 24).
struct LineView : TacticalClass
{
	struct Line
	{
		CoordStruct From;
		CoordStruct To;
		unsigned Color;
		bool WriteDepth;
	};
	std::vector<Line> Lines;
	bool DrawLineAZ(CoordStruct const * from, CoordStruct const * to, unsigned color, bool writeDepth) override
	{
		Lines.push_back(Line{*from, *to, color, writeDepth});
		return true;
	}
};

// The slots DrawExtras calls, recorded (the location and bounds checked to
// be the ones given).
std::vector<std::string> calls;
Point2D const * givenLocation = nullptr;
RectangleStruct const * givenBounds = nullptr;

void Note(char const * what, Point2D const * location, RectangleStruct const * bounds)
{
	calls.emplace_back(location == givenLocation && bounds == givenBounds ? what : "wrong arguments");
}

template<class Base>
struct Extras : Base
{
	CoordStruct * GetRenderCoords(CoordStruct * result) const override
	{
		*result = Render;
		return result;
	}
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		*result = Centre;
		return result;
	}
	void DrawVeterancyPips(Point2D const * location, RectangleStruct const * bounds) const override
	{
		Note("pips", location, bounds);
	}
	void DrawHealthBar(Point2D const * location, RectangleStruct const * bounds, bool infoPanel) const override
	{
		Note(infoPanel ? "bar+" : "bar", location, bounds);
	}
	void vt_entry_448(Point2D const * location, RectangleStruct const * bounds) const override
	{
		Note("448", location, bounds);
	}
	bool IsDisguisedAs(HouseClass * house) const override
	{
		AskedHouse = house;
		return Disguised;
	}
	HouseClass * GetDisguiseHouse(bool disguisedAgainstAllies) const override
	{
		calls.emplace_back(disguisedAgainstAllies ? "house?" : "house? false");
		return DisguiseHouse;
	}
	int VisualCharacter(short specificOwner, HouseClass * whoIsAsking) const override
	{
		return specificOwner == 0 && whoIsAsking == nullptr ? Visual : -1;
	}
	int GetHeight() const override { return Rise; }
	CoordStruct Render{512, 0, 0};
	CoordStruct Centre{1000, 2000, 300};
	bool Disguised = false;
	HouseClass * DisguiseHouse = nullptr;
	mutable HouseClass * AskedHouse = nullptr;
	int Visual = 0;
	int Rise = 0;
};

using Car = Extras<FakeUnit>;
using Shed = Extras<FakeBuilding>;

// A building type whose extent the test chooses.
struct ExtentType : BuildingTypeClass
{
	CoordStruct * Dimension2(CoordStruct * result) const override
	{
		*result = Extent;
		return result;
	}
	CoordStruct Extent{0x300, 0x201, 208};
};

CellClass & CellAt(int x, int y)
{
	return *MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
}

void Map(bool mapped)
{
	CellClass & cell = CellAt(5, 5);
	if (mapped) {
		cell.AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
	} else {
		cell.AltFlags &= ~static_cast<unsigned>(AltCellFlag::Mapped);
	}
}

Point2D const location{10, 20};
RectangleStruct const whole{0, 0, Side, Side};
RectangleStruct const corner{0, 0, 8, 8};

void Run(TechnoClass const & techno, RectangleStruct const & bounds = whole)
{
	drawn.clear();
	calls.clear();
	givenLocation = &location;
	givenBounds = &bounds;
	techno.TechnoClass::DrawExtras(&location, &bounds);
}

bool Calls(std::vector<std::string> const & expected)
{
	if (calls != expected) {
		std::printf("  calls:");
		for (std::string const & call : calls) {
			std::printf(" %s", call.c_str());
		}
		std::printf("\n");
		return false;
	}
	return true;
}

bool One(char palette, char shape, int frame, int x, int y)
{
	return drawn.size() == 1 && drawn[0].Palette == palette && drawn[0].Shape == shape && drawn[0].Frame == frame
		&& drawn[0].X == x && drawn[0].Y == y;
}

void TestPlain(HouseClass & house)
{
	Car & car = *new Car;
	car.Owner = &house;
	car.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	HouseClass::CurrentPlayer = &house;

	Run(car);
	Check("plain: the chevron only", Calls({"pips"}) && drawn.empty() && car.AskedHouse == &house);
	car.Disguised = true;
	Run(car);
	Check("plain: disguised to the player: nothing", Calls({}));
	// Library Delta 4 (Phobos 0.4): the chevron's call under a disguise
	// too (delta4insignia.cpp draws the disguise's).
	Library::Select(Library::Id::Delta4);
	Run(car);
	Check("delta4: disguised to the player: the chevron", Calls({"pips"}));
	car.Visual = 5;
	Run(car);
	Check("delta4: disguised and hidden: nothing", Calls({}));
	car.Visual = 0;
	Library::Clear();
	car.Disguised = false;
	car.Visual = 5;
	Run(car);
	Check("plain: hidden: nothing", Calls({}));
	car.Visual = 4;
	Run(car);
	Check("plain: shadowy: the chevron", Calls({"pips"}));
	car.Visual = 0;

	// The bomb: a death bomb shows frame 12 at the drawing place's client
	// point, cut to the view (not `bounds`).
	BombClass & bomb = *new BombClass;
	bomb.DeathBomb = 1;
	car.AttachedBomb = &bomb;
	car.BombVisible = true;
	Map(true);
	Run(car, corner);
	Check("bomb: drawn at (60, 30) through the mouse's palette", One('M', 'B', 12, 60, 30) && Calls({"pips"}));
	Map(false);
	Run(car);
	Check("bomb: shrouded: not drawn", drawn.empty());
	Map(true);
	car.BombVisible = false;
	Run(car);
	Check("bomb: not in sight: not drawn", drawn.empty());
	car.BombVisible = true;
	car.AttachedBomb = nullptr;
	Run(car);
	Check("bomb: none: not drawn", drawn.empty());

	// Sinking: nothing at all, the bomb, selection and bubble included.
	car.AttachedBomb = &bomb;
	car.IsSelected = true;
	car.IsMouseHovering = true;
	car.IsSinking = true;
	TechnoClass::TalkBubbleObject = &car;
	TechnoClass::TalkBubbleKind = 2;
	TechnoClass::TalkBubbleTimer.StartTime = -1;
	TechnoClass::TalkBubbleTimer.TimeLeft = 50;
	Run(car);
	Check("sinking: nothing", drawn.empty() && Calls({}));
	car.IsSinking = false;
	car.AttachedBomb = nullptr;
	car.BombVisible = false;

	// The talk bubble: frame kind - 1 at `location` through PALETTE_PAL.
	// Selected (and hovered): the health bar without the panel; no lines
	// for a unit.
	LineView & view = static_cast<LineView &>(*TacticalClass::Instance);
	view.Lines.clear();
	Run(car);
	Check("selected unit: the chevron, the bar; the bubble", Calls({"pips", "bar"}) && One('P', 'T', 1, 10, 20)
		&& view.Lines.empty());
	TechnoClass::TalkBubbleTimer.TimeLeft = 0;
	Run(car);
	Check("bubble: the time up: not drawn", drawn.empty());
	TechnoClass::TalkBubbleTimer.TimeLeft = 50;
	TechnoClass::TalkBubbleKind = 0;
	Run(car);
	Check("bubble: kind 0: not drawn", drawn.empty());
	TechnoClass::TalkBubbleKind = 2;
	TechnoClass::TalkBubbleObject = nullptr;
	Run(car);
	Check("bubble: another object's: not drawn", drawn.empty());

	// Hovered and not selected: the bar with the panel, unless disguised
	// to the player without a house to show.
	car.IsSelected = false;
	Run(car);
	Check("hovered: the panel's bar", Calls({"pips", "bar+"}));
	car.Disguised = true;
	Run(car);
	Check("hovered, disguised, no house: nothing", Calls({"house?"}));
	car.DisguiseHouse = &house;
	Run(car);
	Check("hovered, disguised as a house: the panel's bar", Calls({"house?", "bar+"}));
	car.Disguised = false;
	car.DisguiseHouse = nullptr;
	car.IsMouseHovering = false;
}

// Draw_Quarter_Lines' two lines for `from` and `to` (from each end a
// quarter of the way toward the other, from the higher end), or with
// `single` the one from `from` only (Draw_Quarter_Line).
void Expect(std::vector<LineView::Line> & lines, CoordStruct from, CoordStruct to, bool single = false)
{
	auto const quarter = [](CoordStruct end, CoordStruct other) {
		return CoordStruct{(other.X + end.X * 3) / 4, (other.Y + end.Y * 3) / 4, (other.Z + end.Z * 3) / 4};
	};
	for (int i = 0; i < (single ? 1 : 2); ++i) {
		CoordStruct const end = i == 0 ? from : to;
		CoordStruct const point = quarter(end, i == 0 ? to : from);
		if (end.Z > point.Z) {
			lines.push_back(LineView::Line{end, point, 0, false});
		} else {
			lines.push_back(LineView::Line{point, end, 0, false});
		}
	}
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

bool SameLines(std::vector<LineView::Line> const & got, std::vector<LineView::Line> const & expected, unsigned color)
{
	if (got.size() != expected.size()) {
		std::printf("  %zu lines, expected %zu\n", got.size(), expected.size());
		return false;
	}
	for (std::size_t i = 0; i < got.size(); ++i) {
		if (!Same(got[i].From, expected[i].From) || !Same(got[i].To, expected[i].To) || got[i].Color != color
			|| got[i].WriteDepth) {
			std::printf("  line %zu: (%d, %d, %d) - (%d, %d, %d) colour %u\n", i, got[i].From.X, got[i].From.Y,
				got[i].From.Z, got[i].To.X, got[i].To.Y, got[i].To.Z, got[i].Color);
			return false;
		}
	}
	return true;
}

void TestBuilding(HouseClass & house, HouseClass & other)
{
	ExtentType & type = *new ExtentType;
	Shed & shed = *new Shed;
	shed.Type = &type;
	shed.Owner = &house;
	shed.Health = 10;
	shed.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	HouseClass::CurrentPlayer = &house;
	Map(true);

	// The wrench: speed 0, rate 14 * 8 / 1 = 112, a quarter 28; frame 100:
	// 100 % 28 = 16, 16 * 6 / 27 = 3. Cut to `bounds`.
	GameOptionsClass::Instance.GameSpeed = 0;
	Unsorted::CurrentFrame = 100;
	shed.IsBeingRepaired = true;
	Run(shed);
	Check("wrench: frame 3 at (60, 30) through the mouse's palette", One('M', 'W', 3, 60, 30) && Calls({"pips"}));
	Run(shed, corner);
	Check("wrench: cut to the bounds", drawn.empty());
	// Speed 20: 112 / 21 = 5, a quarter 1, at least 2; frame 101: 1 * 6 / 1.
	GameOptionsClass::Instance.GameSpeed = 20;
	Unsorted::CurrentFrame = 101;
	Run(shed);
	Check("wrench: the rate at least 2", One('M', 'W', 6, 60, 30));
	Map(false);
	Run(shed);
	Check("wrench: shrouded: not drawn", drawn.empty());
	Map(true);
	shed.IsBeingRepaired = false;
	Run(shed);
	Check("wrench: not being repaired: not drawn", drawn.empty());
	GameOptionsClass::Instance.GameSpeed = 0;
	Unsorted::CurrentFrame = 100;

	// Selected: the front of the box. Half the extent 384 and 256 (513 /
	// 2); left 616, right 1384, back 1744, front 2256, top 508. Palette
	// colour 15; slot 274 for an allied building with health; the bar.
	LineView & view = static_cast<LineView &>(*TacticalClass::Instance);
	view.Lines.clear();
	shed.IsSelected = true;
	Run(shed);
	std::vector<LineView::Line> expected;
	CoordStruct const nearGround{1384, 2256, 300};
	Expect(expected, nearGround, CoordStruct{616, 2256, 300});
	Expect(expected, nearGround, CoordStruct{1384, 1744, 300});
	Expect(expected, CoordStruct{616, 2256, 300}, CoordStruct{616, 2256, 508});
	Expect(expected, CoordStruct{1384, 1744, 300}, CoordStruct{1384, 1744, 508});
	CoordStruct const nearTop{1384, 2256, 508};
	Expect(expected, nearGround, nearTop, true);
	Expect(expected, CoordStruct{1384, 1744, 508}, nearTop, true);
	Expect(expected, CoordStruct{616, 2256, 508}, nearTop, true);
	Check("selected building: eleven lines in colour 15", SameLines(view.Lines, expected, 0xF5));
	Check("selected building: the chevron, slot 274, the bar", Calls({"pips", "448", "bar"}));

	// Five below the ground: colour 12. An enemy's building without
	// EnemyHealth: no slot 274; with it, slot 274.
	view.Lines.clear();
	shed.Rise = -5;
	HouseClass::CurrentPlayer = &other;
	RulesClass::Instance->EnemyHealth = false;
	Run(shed);
	Check("enemy building, below the ground: colour 12", view.Lines.size() == 11 && view.Lines[0].Color == 0xC2);
	Check("enemy building: no slot 274", Calls({"pips", "bar"}));
	RulesClass::Instance->EnemyHealth = true;
	Run(shed);
	Check("enemy building, EnemyHealth: slot 274", Calls({"pips", "448", "bar"}));
	HouseClass::CurrentPlayer = &house;
	shed.Rise = -4;
	shed.Health = 0;
	view.Lines.clear();
	Run(shed);
	Check("dead building: no slot 274; 4 below: colour 15", Calls({"pips", "bar"}) && view.Lines.size() == 11
		&& view.Lines[0].Color == 0xF5);
	shed.IsSelected = false;
}

} // namespace

int main()
{
	static World world;
	static BSurface surface(Side, Side, 1, nullptr);
	screen = &surface;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &surface;
	static Recorder mouseRecorder('M');
	static Recorder palRecorder('P');
	static Palette mouse(&mouseRecorder);
	static Palette pal(&palRecorder);
	static_cast<unsigned char *>(pal.Convert.PaletteData)[15] = 0xF5;
	static_cast<unsigned char *>(pal.Convert.PaletteData)[12] = 0xC2;
	ConvertClass * const savedMouse = WWMouseClass::MousePalette;
	ConvertClass * const savedPal = ShapeButtonClass::PalettePal;
	WWMouseClass::MousePalette = &mouse.Convert;
	ShapeButtonClass::PalettePal = &pal.Convert;
	RulesClass::Instance->BOMBCURS_SHP = bombShape.Shape();
	BuildingClass::WrenchShape = wrenchShape.Shape();
	FileSystem::TALKBUBL_SHP = bubbleShape.Shape();
	TacticalClass * const savedView = TacticalClass::Instance;
	static LineView view;
	view.TacticalPos = Point2D{0, 0};
	view.view_bound = RectangleStruct{0, 0, 640, 400};
	TacticalClass::Instance = &view;

	static HouseTypeClass houseType;
	static HouseTypeClass otherType;
	static HouseClass house;
	static HouseClass other;
	houseType.ArrayIndex = 2;
	otherType.ArrayIndex = 3;
	house.ArrayIndex = 1;
	house.Type = &houseType;
	other.ArrayIndex = 6;
	other.Type = &otherType;

	TestPlain(house);
	TestBuilding(house, other);

	TechnoClass::TalkBubbleObject = nullptr;
	TechnoClass::TalkBubbleKind = 0;
	TechnoClass::TalkBubbleTimer.TimeLeft = 0;
	HouseClass::CurrentPlayer = nullptr;
	house.Type = nullptr;
	other.Type = nullptr;
	RulesClass::Instance->BOMBCURS_SHP = nullptr;
	BuildingClass::WrenchShape = nullptr;
	FileSystem::TALKBUBL_SHP = nullptr;
	WWMouseClass::MousePalette = savedMouse;
	ShapeButtonClass::PalettePal = savedPal;
	TacticalClass::Instance = savedView;
	DSurface::Temp = savedTemp;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
