// VERIFIES 0x4D98C0
// VERIFIES 0x44D760
// VERIFIES 0x660B80
// VERIFIES 0x70AA60
// VERIFIES 0x4A59E0
// Expected values by hand from the disassembly (wave 13a): the Destroyed
// slot (238) of FootClass and BuildingClass, the ring of last radar
// events, the labels a techno draws over itself (slot 278) and the box of
// a text. The radar event made is the real RadarEventClass::Create's
// (separately verified); the EVA line finds no speech stream and stays
// silent. The labels print through the real Simple_Text_Print_Wide
// (separately verified) with a made-up font (every glyph one pixel wide,
// no spacing, 4 high, one pixel in the top row): what each case should
// print is that function called by the test on a second canvas with the
// arguments read from the disassembly; the box drawn round it is recorded
// by the canvas's FillRect and DrawRect slots.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "bitfont/bitfont.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "drawing/drawing.h"
#include "drawing/textprint.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "radar/radarclass.h"
#include "radar/radareventclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "w15a_ownedfont.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

void DropEvents(int from)
{
	while (RadarEventClass::Array.Count > from) {
		delete RadarEventClass::Array.Items[RadarEventClass::Array.Count - 1];
		--RadarEventClass::Array.Count;
	}
}

bool Same(CellStruct const & a, int x, int y)
{
	return a.X == x && a.Y == y;
}

// --- 0x660B80 ---------------------------------------------------------------

void TestRing()
{
	RadarEventClass::LastEventIndex = 6;
	RadarEventClass::LastEventCursor = 0;
	RadarEventClass::NoteLastEventCell(CellStruct{3, 4});
	Check("ring: the next slot", RadarEventClass::LastEventIndex == 7 && RadarEventClass::LastEventCursor == 7
		&& Same(RadarEventClass::LastEventCells[7], 3, 4));
	RadarEventClass::NoteLastEventCell(CellStruct{-5, 9});
	Check("ring: wraps to 0", RadarEventClass::LastEventIndex == 0 && RadarEventClass::LastEventCursor == 0
		&& Same(RadarEventClass::LastEventCells[0], -5, 9));
	// (A negative index would give a negative slot, written before the
	// ring in the executable; nothing makes the index negative.)
	RadarEventClass::LastEventIndex = 0;
	RadarEventClass::LastEventCursor = 0;
}

// --- 0x4D98C0, 0x44D760 -----------------------------------------------------

struct Killed : FakeBuilding
{
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass * docker) const override
	{
		++Asked;
		LastDocker = docker;
		*result = Point;
		return result;
	}
	CoordStruct Point{0, 0, 0};
	mutable int Asked = 0;
	mutable TechnoClass * LastDocker = reinterpret_cast<TechnoClass *>(1);
};

void TestDestroyed()
{
	world->Reset();
	RadarClass & radar = RadarClass::Instance;
	radar.RadarSizeFactor = 1.0f;
	radar.unknown_rect_149C = RectangleStruct{10, 30, 300, 200};
	int const savedMode = SessionClass::Instance.GameMode;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	SessionClass::Instance.GameMode = 1;
	HouseClass mine;
	HouseClass theirs;
	HouseClass::CurrentPlayer = &mine;
	static UnitTypeClass type;
	FakeUnit unit;
	unit.Type = &type;
	unit.Owner = &mine;
	Place(unit, CoordStruct{5 * 256 + 10, 9 * 256 + 200, 0});
	FakeTechno killer(AbstractType::Unit);
	int const before = RadarEventClass::Array.Count;

	unit.FootClass::Destroyed(&killer);
	Check("unit lost: a radar event of kind 7 at its cell", RadarEventClass::Array.Count == before + 1
		&& RadarEventClass::Array.Items[before]->Type == 7 && Same(RadarEventClass::Array.Items[before]->MapCoords, 5, 9));
	DropEvents(before);
	unit.FootClass::Destroyed(nullptr);
	Check("unit lost: the killer is not read", RadarEventClass::Array.Count == before + 1);
	DropEvents(before);
	type.Spawned = true;
	unit.FootClass::Destroyed(&killer);
	Check("unit lost: a spawned unit, nothing", RadarEventClass::Array.Count == before);
	type.Spawned = false;
	unit.Owner = &theirs;
	unit.FootClass::Destroyed(&killer);
	Check("unit lost: not the player's, nothing", RadarEventClass::Array.Count == before);
	unit.Owner = &mine;

	static BuildingTypeClass buildingType;
	buildingType.Strength = 100;
	Killed building;
	building.Type = &buildingType;
	building.Owner = &mine;
	building.Point = CoordStruct{12 * 256 + 255, 3 * 256, 0};
	RadarEventClass::LastEventIndex = 2;
	building.BuildingClass::Destroyed(nullptr);
	Check("building lost: no killer, nothing", building.Asked == 0 && RadarEventClass::LastEventIndex == 2);
	building.Owner = &theirs;
	building.BuildingClass::Destroyed(&killer);
	Check("building lost: not the player's, nothing", building.Asked == 0 && RadarEventClass::LastEventIndex == 2);
	building.Owner = &mine;
	building.BuildingClass::Destroyed(&killer);
	Check("building lost: its destination point's cell noted", building.Asked == 1 && building.LastDocker == nullptr
		&& RadarEventClass::LastEventIndex == 3 && RadarEventClass::LastEventCursor == 3
		&& Same(RadarEventClass::LastEventCells[3], 12, 3) && RadarEventClass::Array.Count == before);
	// Negative leptons divide toward zero.
	building.Point = CoordStruct{-300, -10, 0};
	building.BuildingClass::Destroyed(&killer);
	Check("building lost: toward zero", Same(RadarEventClass::LastEventCells[4], -1, 0));
	RadarEventClass::LastEventIndex = 0;
	RadarEventClass::LastEventCursor = 0;
	Retire(building);
	SessionClass::Instance.GameMode = savedMode;
	HouseClass::CurrentPlayer = savedPlayer;
}

// --- 0x70AA60, 0x4A59E0 -----------------------------------------------------

using Word = unsigned short;

struct Canvas : Surface
{
	static constexpr int W = 96;
	static constexpr int H = 32;
	Canvas() : Surface(W, H) { Clear(); }
	void Clear()
	{
		for (Word & pixel : Pixels) {
			pixel = 0;
		}
		Fills.clear();
		Frames.clear();
	}
	void * Lock(int, int) override { return Pixels; }
	bool Unlock() override { return true; }
	int GetPitch() const override { return W * 2; }
	int GetWidth() const override { return W; }
	int GetHeight() const override { return H; }
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Fills.push_back(Painted{rect, color});
		return true;
	}
	bool DrawRect(RectangleStruct const * rect, unsigned color) override
	{
		Frames.push_back(Painted{*rect, color});
		return true;
	}
	struct Painted
	{
		RectangleStruct Rect;
		unsigned Color;
	};
	bool SamePixels(Canvas const & other) const { return std::memcmp(Pixels, other.Pixels, sizeof Pixels) == 0; }
	int Count() const
	{
		int n = 0;
		for (Word pixel : Pixels) {
			n += pixel != 0;
		}
		return n;
	}
	Word Pixels[W * H];
	std::vector<Painted> Fills;
	std::vector<Painted> Frames;
};

bool Box(RectangleStruct const & box, int x, int y, int width, int height)
{
	return box.X == x && box.Y == y && box.Width == width && box.Height == height;
}

std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[2] = {1, 0x80}; // the one glyph: one pixel wide, its top row inked
BitFont::InternalData data{};
BitFont font;
Canvas canvas;
Canvas reference;

struct Table
{
	Table()
	{
		std::memset(labels, 0, sizeof labels);
		char const * const names[3] = {"TXT_POWER_DRAIN2", "TXT_PRI", "TXT_PRIMARY"};
		for (int i = 0; i < 3; ++i) {
			std::strcpy(labels[i].Name, names[i]);
			labels[i].NumValues = 1;
			labels[i].FirstValueIndex = i;
			extras[i] = nullptr;
		}
		values[0] = const_cast<WideChar *>(u"%d/%d");
		values[1] = const_cast<WideChar *>(u"PRI");
		values[2] = const_cast<WideChar *>(u"PRIMARY");
		StringTable::Labels = labels;
		StringTable::Values = values;
		StringTable::ExtraValues = extras;
		StringTable::LabelCount = 3;
		StringTable::ValueCount = 3;
	}
	~Table()
	{
		StringTable::Labels = nullptr;
		StringTable::Values = nullptr;
		StringTable::ExtraValues = nullptr;
		StringTable::LabelCount = 0;
		StringTable::ValueCount = 0;
	}
	CSFLabel labels[3];
	WideChar * values[3];
	char * extras[3];
};

void TestTextBox()
{
	RectangleStruct box{};
	RectangleStruct * const returned = Drawing::GetTextDimensions(&box, u"ABCDE", Point2D{50, 20}, 0x100, 4, 2);
	Check("text box: centred (5 wide: 50 - 2), padded", returned == &box && Box(box, 44, 18, 13, 8));
	Drawing::GetTextDimensions(&box, u"ABCD", Point2D{-7, 20}, 0x100, 0, 0);
	Check("text box: centred, even", Box(box, -9, 20, 4, 4));
	Drawing::GetTextDimensions(&box, u"ABC", Point2D{-7, 20}, 0x100, 1, 1);
	Check("text box: half the width toward zero", Box(box, -9, 19, 5, 6));
	Drawing::GetTextDimensions(&box, u"ABCDE", Point2D{50, 20}, 0x200, 0, 3);
	Check("text box: ending at the point", Box(box, 45, 17, 5, 10));
	Drawing::GetTextDimensions(&box, u"ABCDE", Point2D{50, 20}, 0x300, 0, 0);
	Check("text box: centring wins over 0x200", Box(box, 48, 20, 5, 4));
	Drawing::GetTextDimensions(&box, u"ABCDE", Point2D{50, 20}, 0x49, -1, 0);
	Check("text box: at the point (other flags not read)", Box(box, 51, 20, 3, 4));
}

void TestExtraInfo()
{
	world->Reset();
	Table table;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &canvas;
	HouseClass house;
	house.Color = ColorStruct{255, 0, 0};
	house.PowerOutput = 40;
	house.PowerDrain = 125;
	unsigned const red = Drawing::RGB_To_Int(255, 0, 0);
	Check("labels: the colour packs (set up)", red == 0xF800);
	static BuildingTypeClass type;
	type.Strength = 100;
	FakeBuilding building;
	building.Type = &type;
	building.Owner = &house;
	RectangleStruct const bounds{2, 1, 90, 30};
	Point2D const ignored{-1000, -1000};
	Point2D const at{50, 20};

	// What a label should look like: the box round the text, black and
	// outlined, then the text centred on the point.
	auto const expect = [&](WideChar const * text) {
		RectangleStruct dims{};
		Drawing::GetTextDimensions(&dims, text, at, 0x149, 4, 2);
		RectangleStruct box{};
		Drawing::Intersect(&box, dims, bounds, nullptr, nullptr);
		reference.Clear();
		Point2D printed;
		Simple_Text_Print_Wide(&printed, text, &reference, &bounds, &at, red, 0, 0x149, true);
		return box;
	};
	auto const drew = [&](RectangleStruct const & box) {
		return canvas.Fills.size() == 1 && canvas.Frames.size() == 1 && Box(canvas.Fills[0].Rect, box.X, box.Y,
			box.Width, box.Height) && canvas.Fills[0].Color == 0 && Box(canvas.Frames[0].Rect, box.X, box.Y,
			box.Width, box.Height) && canvas.Frames[0].Color == red && canvas.SamePixels(reference)
			&& canvas.Count() > 0;
	};

	type.Power = 0;
	canvas.Clear();
	building.TechnoClass::DrawExtraInfo(&ignored, &at, &bounds);
	Check("labels: no power, not primary: nothing", canvas.Fills.empty() && canvas.Frames.empty() && canvas.Count() == 0);

	type.Power = 50;
	canvas.Clear();
	building.TechnoClass::DrawExtraInfo(&ignored, &at, &bounds);
	RectangleStruct box = expect(u"40/125");
	Check("labels: a power plant, output then drain", drew(box) && Box(box, 50 - 3 - 4, 18, 14, 8));

	building.IsPrimaryFactory = true;
	canvas.Clear();
	type.Shape = static_cast<Foundation>(1);
	Check("labels: two cells wide (set up)", type.GetFoundationWidth() == 2);
	building.TechnoClass::DrawExtraInfo(&ignored, &at, &bounds);
	box = expect(u"PRIMARY");
	Check("labels: a primary factory, no power line", drew(box));
	type.Shape = static_cast<Foundation>(0);
	canvas.Clear();
	building.TechnoClass::DrawExtraInfo(&ignored, &at, &bounds);
	box = expect(u"PRI");
	Check("labels: one cell wide, the short word", drew(box));

	// The box is cut to the bounds.
	RectangleStruct const narrow{48, 1, 40, 30};
	canvas.Clear();
	building.TechnoClass::DrawExtraInfo(&ignored, &at, &narrow);
	// "PRI" is 3 wide: the box from 45, 11 wide, cut at 48.
	Check("labels: the box cut to the bounds", canvas.Fills.size() == 1 && Box(canvas.Fills[0].Rect, 48, 18, 8, 8)
		&& Box(canvas.Frames[0].Rect, 48, 18, 8, 8));

	// Another kind of techno: the long word.
	FakeUnit unit;
	unit.Owner = &house;
	unit.IsPrimaryFactory = true;
	canvas.Clear();
	unit.TechnoClass::DrawExtraInfo(&ignored, &at, &bounds);
	box = expect(u"PRIMARY");
	Check("labels: a primary vehicle", drew(box));
	unit.IsPrimaryFactory = false;
	canvas.Clear();
	unit.TechnoClass::DrawExtraInfo(&ignored, &at, &bounds);
	Check("labels: a vehicle, nothing", canvas.Fills.empty() && canvas.Count() == 0);

	building.IsPrimaryFactory = false;
	type.Power = 0;
	Retire(building);
	DSurface::Temp = savedTemp;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	data.SymbolDataSize = 2;
	data.FontHeight = 1;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	for (WideChar c : u"0123456789/ABCDEIMPRY") {
		if (c != 0) {
			symbols[c] = 1;
		}
	}
	// Data of its own: the destructor frees it.
	W15aFont::Own(font, data, sizeof bitmaps);
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 0;
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;

	TestRing();
	TestDestroyed();
	TestTextBox();
	TestExtraInfo();
	BitFont::Instance = savedFont;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
