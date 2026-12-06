// Three EBolt functions nothing calls by address (wave 27b, batch 11).
// Expected values by hand from the disassembly:
// - EBolt::Draw_Line (0x4C1E70, ret 0x24): `from` and `to` to screen
//   points (TacticalClass::CoordsToClient 0x6D2140 on 0x887324, `from`
//   first), each end's depth its lift less AdjustForZ (0x6D20E0) of its Z,
//   less 2; the colour the display palette's (0x87F6C4) entry `colorIndex`,
//   a byte when its BytesPerPixel (+0x04) is 1, else a word of PaletteData
//   (+0x174); then DSurface::Composite (0x88731C) slot 13 (+0x34) with
//   &DSurface::ViewBounds (0x886FA0), the `from` point, the `to` point,
//   the colour, the `from` depth, the `to` depth and 0. With
//   HeightToPixelFactor 1.0, AdjustForZ is the height for heights below
//   728 and one more from 728 (its flag), truncated after + 0.5.
// - EBolt::GetSourceCoords (0x4C2B40): with an owner (+0x20), its slot 44
//   (+0xB0, GetFLH) with a local, WeaponSlot (+0x24) and a zero base, the
//   three words it answers copied into `result`; without, the CoordStruct
//   at 0x8A0E50 (zero); `result` answered.
// - EBolt::~EBolt (0x4C2C10): with an owner, the owner's ElectricBolt
//   (+0x6DC) set to 0 whatever it held, and Owner 0.
// VERIFIES 0x4C1E70
// VERIFIES 0x4C2B40
// VERIFIES 0x4C2C10
#include "fakes.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "ebolt/ebolt.h"
#include "graphics/surface.h"
#include "tactical/tacticalclass.h"
#include "ui/shapebuttonclass.h"

#include <cstdio>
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

struct Line
{
	RectangleStruct const * Clip;
	Point2D Start;
	Point2D End;
	unsigned Color;
	unsigned StartDepth;
	unsigned EndDepth;
	bool WriteDepth;
};

struct LineRecorder : BSurface
{
	LineRecorder() : BSurface(8, 8) {}
	bool DrawLineColor_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end, unsigned color,
		unsigned startDepth, unsigned endDepth, bool writeDepth) override
	{
		Lines.push_back(Line{clip, *start, *end, color, startDepth, endDepth, writeDepth});
		return true;
	}
	std::vector<Line> Lines;
};

Point2D Screen(CoordStruct const & coords)
{
	Point2D point{};
	TacticalClass::Instance->CoordsToClient(&coords, &point); // pinned by its own test
	return point;
}

bool Same(Point2D const & a, Point2D const & b)
{
	return a.X == b.X && a.Y == b.Y;
}

void TestDrawLine()
{
	static TacticalClass tactical{};
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = &tactical;
	tactical.TacticalPos = Point2D{100, 50};
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 1.0;
	LineRecorder canvas;
	Surface * const savedComposite = DSurface::Composite;
	DSurface::Composite = &canvas;
	BSurface paletteScreen{1, 1, 2, nullptr};
	ConvertClass palette(BytePalette{}, BytePalette{}, &paletteScreen, 1, true);
	auto * const words = static_cast<unsigned short *>(palette.PaletteData);
	for (int i = 0; i < 256; ++i) {
		words[i] = static_cast<unsigned short>(0x100 + i);
	}
	ConvertClass * const savedPalette = ShapeButtonClass::PalettePal;
	ShapeButtonClass::PalettePal = &palette;

	CoordStruct const from{1000, 2000, 50};
	CoordStruct const to{3000, 500, 800};
	EBolt::Draw_Line(from, to, 7, 10, 20);
	Check("line: one line", canvas.Lines.size() == 1);
	if (canvas.Lines.size() == 1) {
		Line const & line = canvas.Lines[0];
		Check("line: cut to the view", line.Clip == &DSurface::ViewBounds);
		Check("line: from the first point to the second", Same(line.Start, Screen(from)) && Same(line.End, Screen(to))
			&& !Same(line.Start, line.End));
		Check("line: the palette's word 7", line.Color == 0x107);
		// 10 - 50 - 2 and 20 - (800 + 1) - 2.
		Check("line: the depths", line.StartDepth == static_cast<unsigned>(-42)
			&& line.EndDepth == static_cast<unsigned>(-783));
		Check("line: the depth not written", !line.WriteDepth);
	}

	// An 8-bit palette: a byte of the table.
	unsigned char bytes[256];
	for (int i = 0; i < 256; ++i) {
		bytes[i] = static_cast<unsigned char>(0x40 + i);
	}
	void * const savedData = palette.PaletteData;
	int const savedBytes = palette.BytesPerPixel;
	palette.PaletteData = bytes;
	palette.BytesPerPixel = 1;
	canvas.Lines.clear();
	// Heights 0 and -10 (-10 + 0.5 truncates to -9).
	CoordStruct const low{500, 500, 0};
	CoordStruct const under{700, 300, -10};
	EBolt::Draw_Line(low, under, 0x21, 0, 5);
	Check("line: 8 bits, one line", canvas.Lines.size() == 1);
	if (canvas.Lines.size() == 1) {
		Line const & line = canvas.Lines[0];
		Check("line: 8 bits, the palette's byte 0x21", line.Color == 0x61);
		Check("line: 8 bits, the depths", line.StartDepth == static_cast<unsigned>(-2)
			&& line.EndDepth == static_cast<unsigned>(5 + 9 - 2));
		Check("line: 8 bits, the points", Same(line.Start, Screen(low)) && Same(line.End, Screen(under)));
	}
	palette.PaletteData = savedData;
	palette.BytesPerPixel = savedBytes;

	ShapeButtonClass::PalettePal = savedPalette;
	DSurface::Composite = savedComposite;
	TacticalClass::HeightToPixelFactor = savedFactor;
	TacticalClass::Instance = savedTactical;
}

// A vehicle whose firing position (slot 44) the test sets and watches.
class Gunner : public FakeUnit
{
public:
	CoordStruct * GetFLH(CoordStruct * result, int weaponIndex, CoordStruct base) const override
	{
		++Asked;
		AskedWeapon = weaponIndex;
		AskedBase = base;
		*result = Answer;
		return result;
	}
	CoordStruct Answer{};
	mutable int Asked = 0;
	mutable int AskedWeapon = -1;
	mutable CoordStruct AskedBase{-1, -1, -1};
};

void TestSource()
{
	Gunner gunner;
	gunner.Answer = CoordStruct{11, -22, 33};
	EBolt bolt;
	CoordStruct result{9, 9, 9};
	Check("source: no owner, zero, result answered", bolt.GetSourceCoords(&result) == &result
		&& result.X == 0 && result.Y == 0 && result.Z == 0 && gunner.Asked == 0);
	bolt.Owner = &gunner;
	bolt.WeaponSlot = 1;
	result = CoordStruct{9, 9, 9};
	Check("source: the owner's firing position", bolt.GetSourceCoords(&result) == &result
		&& result.X == 11 && result.Y == -22 && result.Z == 33);
	Check("source: asked once, weapon 1, a zero base", gunner.Asked == 1 && gunner.AskedWeapon == 1
		&& gunner.AskedBase.X == 0 && gunner.AskedBase.Y == 0 && gunner.AskedBase.Z == 0);
	bolt.Owner = nullptr;
}

void TestDestructor()
{
	FakeUnit tank;
	{
		EBolt bolt;
		bolt.Owner = &tank;
		tank.ElectricBolt = &bolt;
	}
	Check("destructor: the owner forgets the bolt", tank.ElectricBolt == nullptr);
	EBolt other;
	{
		EBolt bolt;
		bolt.Owner = &tank;
		tank.ElectricBolt = &other; // another bolt: cleared all the same
	}
	Check("destructor: whatever the owner held", tank.ElectricBolt == nullptr);
	tank.ElectricBolt = &other;
	{
		EBolt bolt; // no owner
	}
	Check("destructor: no owner, nothing", tank.ElectricBolt == &other);
	tank.ElectricBolt = nullptr;
}

} // namespace

int main()
{
	TestDrawLine();
	TestSource();
	TestDestructor();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
