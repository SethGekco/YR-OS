// TechnoClass::DrawTargetLine (wave 21a, foundation pass): the dotted line
// from a techno's turret to where it aims. Expected values by hand from the
// disassembly of 0x6FF960, the client points from TacticalClass::
// CoordsToClient's formula on the wave 10a view as wave 17a's line test
// has them: (1920, 640, 0) is (150, 150) and the centre of cell (8, 1),
// (2176, 384, 0), is (210, 150); ViewBounds' Y (20) moves both down. The
// boxes are 3 x 3 at the points less 2; the colour is PALETTE_PAL's entry
// 8; the pattern alternates; its offset is (frame * 7) % 16, signed.
// TechnoClass::Draw_Quarter_Line (0x6F6030): one line from an end a
// quarter of the way toward the other ((3 * end + other) / 4 toward zero),
// from its higher end, depth not written; and the coordinate division
// (0x710700), toward zero, by 0 the zero vector.
// TechnoClass::DrawBehind (0x6F60D0): a selected building's five bracket
// edges from the corner less half its extent (toward zero), each through
// Draw_Quarter_Lines (two lines each, from the higher end), in palette
// colour 15, or 12 more than 4 below the ground.
// VERIFIES 0x6FF960
// VERIFIES 0x6F60D0
// VERIFIES 0x6F6030
// VERIFIES 0x710700
#include "w12n_common.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "graphics/surface.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "unittype/unittypeclass.h"
#include "ui/shapebuttonclass.h"

#include <cstdio>
#include <vector>

using namespace W12n;

namespace {

struct Event
{
	char Kind = 0; // 'F' FillRect, 'D' DrawDashedLine
	Point2D A{};
	Point2D B{};
	RectangleStruct Rect{};
	unsigned Color = 0;
	bool const * Pattern = nullptr;
	int Offset = 0;
};

struct Pen : Surface
{
	Pen() : Surface(640, 400) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Event event;
		event.Kind = 'F';
		event.Rect = rect;
		event.Color = color;
		Events.push_back(event);
		return true;
	}
	int DrawDashedLine(Point2D const * start, Point2D const * end, int color, bool const * pattern, int offset) override
	{
		Event event;
		event.Kind = 'D';
		event.A = *start;
		event.B = *end;
		event.Color = static_cast<unsigned>(color);
		event.Pattern = pattern;
		event.Offset = offset;
		Events.push_back(event);
		return 0;
	}
	std::vector<Event> Events;
};

bool IsFill(Event const & event, RectangleStruct rect, unsigned color)
{
	return event.Kind == 'F' && event.Rect.X == rect.X && event.Rect.Y == rect.Y && event.Rect.Width == rect.Width
		&& event.Rect.Height == rect.Height && event.Color == color;
}

bool IsDots(Event const & event, Point2D a, Point2D b, unsigned color, int offset)
{
	if (event.Kind != 'D' || event.A.X != a.X || event.A.Y != a.Y || event.B.X != b.X || event.B.Y != b.Y
		|| event.Color != color || event.Offset != offset || event.Pattern == nullptr) {
		return false;
	}
	for (int i = 0; i < 16; ++i) {
		if (event.Pattern[i] != (i % 2 == 0)) {
			return false;
		}
	}
	return true;
}

// A vehicle whose turret sits at a set place.
struct Gunner : FakeUnit
{
	CoordStruct * vt_entry_300(CoordStruct * result, int weaponIndex) const override
	{
		Weapons.push_back(weaponIndex);
		*result = Turret;
		return result;
	}
	CoordStruct Turret{1920, 640, 0};
	mutable std::vector<int> Weapons;
};

void TestLine(World & world)
{
	BytePalette colours{};
	BSurface pixels{1, 1};
	ConvertClass palette{colours, colours, &pixels, 1, true};
	static_cast<unsigned short *>(palette.PaletteData)[8] = 0x5678;
	ConvertClass * const savedPal = ShapeButtonClass::PalettePal;
	ShapeButtonClass::PalettePal = &palette;
	Surface * const savedTemp = DSurface::Temp;
	Pen pen;
	DSurface::Temp = &pen;
	RectangleStruct const savedBounds = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{10, 20, 300, 200};
	int const savedFrame = Unsorted::CurrentFrame;

	Gunner gunner;
	gunner.DrawTargetLine();
	Check("no target: nothing", pen.Events.empty() && gunner.Weapons.empty());

	gunner.Target = &world.At(8, 1);
	Unsorted::CurrentFrame = 100;
	gunner.DrawTargetLine();
	Check("the turret asked for weapon 0", gunner.Weapons == std::vector<int>{0});
	Check("two boxes, then the dots (700 % 16 = 12)", pen.Events.size() == 3
		&& IsFill(pen.Events[0], RectangleStruct{148, 168, 3, 3}, 0x5678)
		&& IsFill(pen.Events[1], RectangleStruct{208, 168, 3, 3}, 0x5678)
		&& IsDots(pen.Events[2], {150, 170}, {210, 170}, 0x5678, 12));

	// A negative frame: -21 % 16 is -5.
	pen.Events.clear();
	Unsorted::CurrentFrame = -3;
	gunner.DrawTargetLine();
	Check("a negative frame: offset -5", pen.Events.size() == 3
		&& IsDots(pen.Events[2], {150, 170}, {210, 170}, 0x5678, -5));

	// The view left of both ends: the boxes cut to nothing, no line.
	pen.Events.clear();
	DSurface::ViewBounds = RectangleStruct{10, 20, 100, 200};
	gunner.DrawTargetLine();
	Check("out of view: empty boxes, no line", pen.Events.size() == 2
		&& IsFill(pen.Events[0], RectangleStruct{0, 0, 0, 0}, 0x5678)
		&& IsFill(pen.Events[1], RectangleStruct{0, 0, 0, 0}, 0x5678));

	gunner.Target = nullptr;
	Unsorted::CurrentFrame = savedFrame;
	DSurface::ViewBounds = savedBounds;
	DSurface::Temp = savedTemp;
	ShapeButtonClass::PalettePal = savedPal;
}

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

bool Same(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

void TestQuarterLine()
{
	TacticalClass * const saved = TacticalClass::Instance;
	LineView view;
	TacticalClass::Instance = &view;
	// (3 * (100, -7, 40) + (0, 9, 10)) / 4 = (75, -3, 32) (-12 / 4 is -3,
	// 130 / 4 is 32 toward zero): the end is higher, drawn from it.
	TechnoClass::Draw_Quarter_Line(CoordStruct{100, -7, 40}, CoordStruct{0, 9, 10}, 0x1234);
	// (3 * (0, 9, 10) + (100, -7, 40)) / 4 = (25, 5, 17): the point is
	// higher, drawn from it.
	TechnoClass::Draw_Quarter_Line(CoordStruct{0, 9, 10}, CoordStruct{100, -7, 40}, 0x55);
	// Equal heights: from the point.
	TechnoClass::Draw_Quarter_Line(CoordStruct{-9, 0, 8}, CoordStruct{3, 0, 8}, 1);
	Check("quarter: three lines", view.Lines.size() == 3);
	if (view.Lines.size() == 3) {
		Check("quarter: from the higher end", Same(view.Lines[0].From, 100, -7, 40)
			&& Same(view.Lines[0].To, 75, -3, 32) && view.Lines[0].Color == 0x1234 && !view.Lines[0].WriteDepth);
		Check("quarter: from the higher point", Same(view.Lines[1].From, 25, 5, 17)
			&& Same(view.Lines[1].To, 0, 9, 10) && view.Lines[1].Color == 0x55);
		// (3 * -9 + 3) / 4 = -24 / 4 = -6.
		Check("quarter: level, from the point", Same(view.Lines[2].From, -6, 0, 8) && Same(view.Lines[2].To, -9, 0, 8));
	}
	TacticalClass::Instance = saved;
}

// A techno that says it is a building, its height and type set.
struct Extent : UnitTypeClass
{
	CoordStruct * Dimension2(CoordStruct * result) const override
	{
		*result = Size;
		return result;
	}
	CoordStruct Size{0x300, 0x201, 208};
};

struct Builder : FakeUnit
{
	AbstractType WhatAmI() const override { return Kind; }
	int GetHeight() const override { return Rise; }
	TechnoTypeClass * GetTechnoType() const override { return Box; }
	AbstractType Kind = AbstractType::Building;
	int Rise = 0;
	TechnoTypeClass * Box = nullptr;
};

// The two lines Draw_Quarter_Lines makes for `from` and `to`: from each
// end a quarter of the way toward the other, from the higher end.
void Expect(std::vector<LineView::Line> & lines, CoordStruct from, CoordStruct to)
{
	auto const quarter = [](CoordStruct end, CoordStruct other) {
		return CoordStruct{(other.X + end.X * 3) / 4, (other.Y + end.Y * 3) / 4, (other.Z + end.Z * 3) / 4};
	};
	for (int i = 0; i < 2; ++i) {
		CoordStruct const end = i == 0 ? from : to;
		CoordStruct const point = quarter(end, i == 0 ? to : from);
		if (end.Z > point.Z) {
			lines.push_back(LineView::Line{end, point, 0, false});
		} else {
			lines.push_back(LineView::Line{point, end, 0, false});
		}
	}
}

bool SameLines(std::vector<LineView::Line> const & got, std::vector<LineView::Line> const & expected, unsigned color)
{
	if (got.size() != expected.size()) {
		return false;
	}
	for (std::size_t i = 0; i < got.size(); ++i) {
		CoordStruct const & a = expected[i].From;
		CoordStruct const & b = expected[i].To;
		if (!Same(got[i].From, a.X, a.Y, a.Z) || !Same(got[i].To, b.X, b.Y, b.Z) || got[i].Color != color
			|| got[i].WriteDepth) {
			return false;
		}
	}
	return true;
}

void TestBehind()
{
	BytePalette colours{};
	BSurface pixels{1, 1};
	ConvertClass palette{colours, colours, &pixels, 1, true};
	static_cast<unsigned short *>(palette.PaletteData)[15] = 0x0F0F;
	static_cast<unsigned short *>(palette.PaletteData)[12] = 0x0C0C;
	ConvertClass * const savedPal = ShapeButtonClass::PalettePal;
	ShapeButtonClass::PalettePal = &palette;
	TacticalClass * const saved = TacticalClass::Instance;
	LineView view;
	TacticalClass::Instance = &view;
	static Extent type;
	Builder building;
	building.Box = &type;
	building.Location = CoordStruct{1000, 2000, 300};

	building.DrawBehind(nullptr, nullptr);
	Check("behind: not selected, nothing", view.Lines.empty());
	building.IsSelected = true;
	building.Kind = AbstractType::Unit;
	building.DrawBehind(nullptr, nullptr);
	Check("behind: not a building, nothing", view.Lines.empty());
	building.Kind = AbstractType::Building;

	// Half the extent: 384 and 256 (513 / 2); the corner (616, 1744).
	building.DrawBehind(nullptr, nullptr);
	std::vector<LineView::Line> expected;
	CoordStruct const low{616, 1744, 300};
	CoordStruct const high{616, 1744, 508};
	Expect(expected, low, high);
	Expect(expected, low, CoordStruct{1384, 1744, 300});
	Expect(expected, low, CoordStruct{616, 2256, 300});
	Expect(expected, high, CoordStruct{616, 2256, 508});
	Expect(expected, high, CoordStruct{1384, 1744, 508});
	Check("behind: five edges, ten lines, colour 15", SameLines(view.Lines, expected, 0x0F0F));

	// 5 below the ground: colour 12. An odd negative extent across halves
	// toward zero: -769 / 2 = -384, the corner X 1384.
	view.Lines.clear();
	building.Rise = -5;
	type.Size = CoordStruct{-769, 0x201, 208};
	building.DrawBehind(nullptr, nullptr);
	expected.clear();
	CoordStruct const low2{1384, 1744, 300};
	CoordStruct const high2{1384, 1744, 508};
	Expect(expected, low2, high2);
	Expect(expected, low2, CoordStruct{616, 1744, 300});
	Expect(expected, low2, CoordStruct{1384, 2256, 300});
	Expect(expected, high2, CoordStruct{1384, 2256, 508});
	Expect(expected, high2, CoordStruct{616, 1744, 508});
	Check("behind: below the ground, colour 12; halves toward zero", SameLines(view.Lines, expected, 0x0C0C));
	// 4 below: still 15.
	view.Lines.clear();
	building.Rise = -4;
	building.DrawBehind(nullptr, nullptr);
	Check("behind: 4 below, colour 15", view.Lines.size() == 10 && view.Lines[0].Color == 0x0F0F);

	TacticalClass::Instance = saved;
	ShapeButtonClass::PalettePal = savedPal;
}

void TestDivide()
{
	CoordStruct const coords{-7, 9, 100};
	CoordStruct const half = coords / 2;
	Check("divide: toward zero", Same(half, -3, 4, 50));
	CoordStruct const none = coords / 0;
	Check("divide by 0: zero", Same(none, 0, 0, 0));
	CoordStruct const negative = coords / -4;
	Check("divide by -4", Same(negative, 1, -2, -25));
}

} // namespace

int main()
{
	static World world;
	TestLine(world);
	TestQuarterLine();
	TestDivide();
	TestBehind();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w21a_targetline: all passed\n");
	return 0;
}
