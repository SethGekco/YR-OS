// The Tesla bolts' and the laser beams' lists (wave 15g): EBolt::DrawAll
// and DeleteAll, LaserDrawClass::DeleteAll and UpdateAll. Expected values
// by hand from the disassembly. EBolt::Draw (0x4C1F20) is converted since
// wave 15b (tests/w15l_ebolt_test.cpp pins it): the lines it draws on
// DSurface::Composite show which bolts were drawn, their colours and their
// ends.
// VERIFIES 0x4C2830
// VERIFIES 0x4C29E0
// VERIFIES 0x550000
// VERIFIES 0x550150
#include "fakes.h"

#include "ebolt/ebolt.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "convert/convertclass.h"
#include "convert/bytepalette.h"
#include "laserdraw/laserdrawclass.h"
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
	Point2D Start;
	Point2D End;
	unsigned Color;
};

// A surface that keeps every coloured line asked of it.
struct LineRecorder : BSurface
{
	LineRecorder() : BSurface(8, 8) {}
	bool DrawLineColor_AZ(RectangleStruct const *, Point2D const * start, Point2D const * end, unsigned color, unsigned,
		unsigned, bool) override
	{
		Lines.push_back(Line{*start, *end, color});
		return true;
	}
	std::vector<Line> Lines;
};

bool At(Point2D const & point, int x, int y)
{
	return point.X == x && point.Y == y;
}

// The colours of `count` lines from `first`: each part's two side lines in
// `color`, then its middle line in 15 (the palette's word is 0x100 more).
bool Colours(std::vector<Line> const & lines, size_t first, size_t count, unsigned color)
{
	for (size_t i = 0; i < count; ++i) {
		unsigned const expected = (i % 3 == 2 ? 15 : color) + 0x100;
		if (first + i >= lines.size() || lines[first + i].Color != expected) {
			return false;
		}
	}
	return true;
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

EBolt * Bolt(CoordStruct from, CoordStruct to, int lifetime)
{
	auto * bolt = new EBolt;
	bolt->Point1 = from;
	bolt->Point2 = to;
	bolt->Lifetime = lifetime;
	InitialValues::EBolt_Array.AddItem(bolt);
	return bolt;
}

void TestBolts()
{
	static TacticalClass tactical{};
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = &tactical;
	tactical.TacticalPos = Point2D{0, 0};
	RectangleStruct const savedBound = TacticalClass::view_bound;
	RectangleStruct const savedView = DSurface::ViewBounds;
	TacticalClass::view_bound = RectangleStruct{0, 0, 640, 400};
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	// The lines go to a recorder; the display palette's word i is 0x100 + i.
	LineRecorder canvas;
	Surface * const savedComposite = DSurface::Composite;
	DSurface::Composite = &canvas;
	BSurface paletteScreen{1, 1, 2, nullptr};
	ConvertClass palette(BytePalette{}, BytePalette{}, &paletteScreen, 1, true);
	auto * const words = static_cast<unsigned short *>(palette.PaletteData); // 16 bits, one shade
	for (int i = 0; i < 256; ++i) {
		words[i] = static_cast<unsigned short>(0x100 + i);
	}
	ConvertClass * const savedPalette = ShapeButtonClass::PalettePal;
	ShapeButtonClass::PalettePal = &palette;
	std::vector<Line> const & drawn = canvas.Lines;
	DynamicVectorClass<EBolt *> & bolts = InitialValues::EBolt_Array;
	bolts.Clear();

	// On screen: (256, 0, 0) is (30, 15), (512, 0, 0) is (60, 30).
	CoordStruct const near{256, 0, 0};
	CoordStruct const nearer{512, 0, 0};
	// Far off: (0, 25600, 0) is (-3000, 1500).
	CoordStruct const far{0, 25600, 0};
	EBolt * plain = Bolt(near, nearer, 0x10000);
	EBolt * alternate = Bolt(near, nearer, 0x10000);
	alternate->AlternateColor = true;
	EBolt * away = Bolt(far, far, 0x10000);
	EBolt * last = Bolt(near, nearer, 1);
	EBolt * spent = Bolt(near, nearer, 0);
	// An owner at (768, 0, 0) moves the start there; one at the no-position
	// value (0, 0, 0) does not.
	FakeUnit tank;
	tank.Location = CoordStruct{768, 0, 0};
	plain->Owner = &tank;
	tank.ElectricBolt = plain;
	FakeUnit nowhere;
	nowhere.Location = CoordStruct{0, 0, 0};
	alternate->Owner = &nowhere;
	FakeUnit gunner;
	gunner.Location = CoordStruct{256, 256, 0};
	gunner.ElectricBolt = last;
	last->Owner = &gunner;

	EBolt::DrawAll();
	// From the last: spent (none left), last, away (off screen), alternate,
	// plain. The last bolt runs from its owner's (256, 256, 0), on screen
	// (0, 30), 362 leptons to (60, 30): three halvings, 8 parts of 3 lines.
	// The other two are 256 leptons long: two halvings, 4 parts. A bolt's
	// first line starts at its start; its last line ends at its end.
	Check("draw all: three drawn, from the last", drawn.size() == 48);
	Check("draw all: the colours", Colours(drawn, 0, 24, 10) && Colours(drawn, 24, 12, 5) && Colours(drawn, 36, 12, 10));
	Check("draw all: the last bolt's ends", drawn.size() == 48 && At(drawn[0].Start, 0, 30) && At(drawn[23].End, 60, 30));
	Check("draw all: the owner's position taken", drawn.size() == 48 && At(drawn[36].Start, 90, 45)
		&& Same(plain->Point1, CoordStruct{768, 0, 0}) && At(drawn[47].End, 60, 30));
	Check("draw all: the no-position value ignored", Same(alternate->Point1, near) && drawn.size() == 48
		&& At(drawn[24].Start, 30, 15) && At(drawn[35].End, 60, 30));
	Check("draw all: Random counted for every bolt with life", plain->Random == 1 && alternate->Random == 1
		&& away->Random == 1);
	Check("draw all: the lifetimes halved", plain->Lifetime == 0x8000 && away->Lifetime == 0x8000);
	Check("draw all: the spent bolts gone, their owner told", bolts.Count == 3 && bolts.FindItemIndex(last) == -1
		&& bolts.FindItemIndex(spent) == -1 && gunner.ElectricBolt == nullptr);
	Check("draw all: the order kept", bolts.Items[0] == plain && bolts.Items[1] == alternate && bolts.Items[2] == away);

	// Deleted: every bolt, owners told, the list emptied and freed.
	bolts.AddItem(nullptr);
	EBolt::DeleteAll();
	Check("delete all: emptied", bolts.Count == 0 && bolts.Items == nullptr && tank.ElectricBolt == nullptr);
	EBolt::DeleteAll();
	Check("delete all: an empty list", bolts.Count == 0);

	TacticalClass::view_bound = savedBound;
	DSurface::ViewBounds = savedView;
	TacticalClass::Instance = savedTactical;
	DSurface::Composite = savedComposite;
	ShapeButtonClass::PalettePal = savedPalette;
}

LaserDrawClass * Beam(int duration, bool blinks)
{
	return new LaserDrawClass(CoordStruct{0, 0, 0}, CoordStruct{1, 1, 1}, 0, 0, ColorStruct{}, ColorStruct{}, ColorStruct{},
		duration, blinks, false, 1.0f, 0.0f);
}

void TestLasers()
{
	DynamicVectorClass<LaserDrawClass *> & beams = LaserDrawClass::Array;
	beams.Clear();
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 100;
	// Made at frame 100: one step a frame, value 0.
	LaserDrawClass * longer = Beam(3, true);
	LaserDrawClass * shorter = Beam(1, false);
	LaserDrawClass * still = Beam(5, false);
	still->Progress.Rate = 0; // a stopped counter never steps

	// Same frame: the timer has not run out, nothing steps.
	LaserDrawClass::UpdateAll();
	Check("update: no step yet", longer->Progress.Value == 0 && !longer->Progress.HasChanged && longer->BlinkState
		&& beams.Count == 3);

	// A frame later: each running counter steps by 1 and starts again; a
	// beam whose value reached its duration is deleted.
	Unsorted::CurrentFrame = 101;
	LaserDrawClass::UpdateAll();
	Check("update: stepped", longer->Progress.Value == 1 && longer->Progress.HasChanged
		&& longer->Progress.Timer.StartTime == 101 && longer->Progress.Timer.TimeLeft == 1);
	Check("update: blinking flips", !longer->BlinkState && !still->BlinkState);
	Check("update: the stopped counter stays", still->Progress.Value == 0 && !still->Progress.HasChanged);
	Check("update: the short beam gone", beams.Count == 2 && beams.FindItemIndex(shorter) == -1
		&& beams.Items[0] == longer && beams.Items[1] == still);
	Unsorted::CurrentFrame = 102;
	LaserDrawClass::UpdateAll();
	Unsorted::CurrentFrame = 103;
	LaserDrawClass::UpdateAll();
	Check("update: the long beam gone at its duration", beams.Count == 1 && beams.Items[0] == still);

	// Every beam deleted.
	Beam(9, false);
	LaserDrawClass::DeleteAll();
	Check("delete all: none left", beams.Count == 0);
	LaserDrawClass::DeleteAll();
	Check("delete all: again, nothing", beams.Count == 0);
	beams.Clear();
	Unsorted::CurrentFrame = savedFrame;
}

} // namespace

int main()
{
	TestBolts();
	TestLasers();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
