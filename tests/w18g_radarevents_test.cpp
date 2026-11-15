// The radar events' steps, squares and removal (wave 18g). The radar's
// surface is a DSurface that records its gradient lines (slot 36) and its
// plotted lines (slot 17, whose plotter it calls with each line's start).
// Expected values by hand from the disassembly:
//  - a square of Speed 10 at angle 0 has the corners (10, 0), (0, 10),
//    (-10, 0), (0, -10); at pi / 4 each coordinate is 7.07, so 7;
//  - at the radar pixel (50, 40) the corners are (60, 40), (50, 50),
//    (40, 40), (50, 30); the gradient's step is 20 * 0.7071 / 10 * 0.05
//    = 0.0707107;
//  - with the radar picture at (200, 300) the pixels marked are those
//    corners moved by it, and the area grows as Drawing::Union grows it
//    (one more row or column whenever a pixel lies below or right of it):
//    {260, 340, 1, 1}, {250, 340, 11, 12}, {240, 340, 21, 12}, then
//    {240, 330, 21, 22};
//  - Update with the default rules (speed 1.0, radius 5, turning 0.1,
//    colour 0.05): Speed 20 becomes 19; at the radius the turn past the
//    quarter is (angle + pi / 4) - 1 * pi / 2, 0.0146018 for 0.8 (short of
//    0.1: it stops) and 0.2146018 for 1.0 (it turns on, its speed 0.098).
// VERIFIES 0x65FB60
// VERIFIES 0x65FD50
// VERIFIES 0x65FDD0
// VERIFIES 0x65FE00
// VERIFIES 0x660000
// VERIFIES 0x660050
// VERIFIES 0x6603B0
// VERIFIES 0x660460
// VERIFIES 0x660530
// VERIFIES 0x660540
// VERIFIES 0x660730
// VERIFIES 0x660B00
#include "w12a_typerules.h"

#include "game/globals.h"
#include "graphics/surface.h"
#include "radar/radarclass.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"

#include <cmath>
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

bool Near(double a, double b)
{
	return std::fabs(a - b) < 1e-6;
}

bool Same(Point2D const & a, int x, int y)
{
	return a.X == x && a.Y == y;
}

bool Same(RectangleStruct const & a, int x, int y, int width, int height)
{
	return a.X == x && a.Y == y && a.Width == width && a.Height == height;
}

bool Same(ColorStruct const & a, int r, int g, int b)
{
	return a.R == r && a.G == g && a.B == b;
}

struct Line
{
	RectangleStruct Clip;
	Point2D Start;
	Point2D End;
	ColorStruct From;
	ColorStruct To;
	float * Step;
	float * Amount;
	float StepValue;
	float AmountValue;
};

// The radar's surface: 100 x 80, no pixels.
struct Pane : DSurface
{
	Pane()
	{
		Width = 100;
		Height = 80;
	}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool DrawGradientLine(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
		ColorStruct const * from, ColorStruct const * to, float * step, float * amount) override
	{
		Gradients.push_back(Line{*clip, *start, *end, *from, *to, step, amount, *step, *amount});
		*amount += 1.0f; // the next side must start from here
		return true;
	}
	bool PlotLine(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
		bool (*plot)(Point2D * point)) override
	{
		Plots.push_back(Line{*clip, *start, *end, ColorStruct{0, 0, 0}, ColorStruct{0, 0, 0}, nullptr, nullptr, 0, 0});
		Point2D first = *start;
		plot(&first);
		return true;
	}
	std::vector<Line> Gradients;
	std::vector<Line> Plots;
};

Pane * pane = nullptr;
unsigned char queued[1000] = {};

void Reset()
{
	pane->Gradients.clear();
	pane->Plots.clear();
	RadarClass & radar = RadarClass::Instance;
	radar.unknown_rect_120C = RectangleStruct{0, 0, 0, 0};
	radar.unknown_points_125C.Clear();
	radar.unknown_bool_14D9 = false;
	for (unsigned char & bits : queued) {
		bits = 0;
	}
}

// An event as the constructor makes it, then placed by the test.
RadarEventClass * Event(int type, int radarX, int radarY, float speed, float angle)
{
	RadarEventClass * const event = new RadarEventClass(type, CellStruct{0, 0});
	event->RadarX = radarX;
	event->RadarY = radarY;
	event->Speed = speed;
	event->RotationValue = angle;
	return event;
}

void TestCorners()
{
	RadarEventClass * const event = Event(1, 0, 0, 10.0f, 0.0f);
	Point2D corners[4];
	event->GetCorners(corners);
	Check("corners: angle 0", Same(corners[0], 10, 0) && Same(corners[1], 0, 10) && Same(corners[2], -10, 0)
		&& Same(corners[3], 0, -10));
	event->RotationValue = 0.7853982f;
	event->GetCorners(corners);
	Check("corners: an eighth of a turn", Same(corners[0], 7, 7) && Same(corners[1], -7, 7) && Same(corners[2], -7, -7)
		&& Same(corners[3], 7, -7));
	RadarEventClass::FreeAll();
}

void TestDraw()
{
	RadarClass & radar = RadarClass::Instance;
	RadarEventClass * const event = Event(1, 50, 40, 10.0f, 0.0f);
	event->ColorValue = 0.25f;
	event->ColorSpeed = 0.05f;

	Reset();
	event->Draw();
	std::vector<Line> const & lines = pane->Gradients;
	bool sides = lines.size() == 4;
	int const ends[5][2] = {{60, 40}, {50, 50}, {40, 40}, {50, 30}, {60, 40}};
	for (std::size_t i = 0; sides && i < 4; ++i) {
		sides = Same(lines[i].Start, ends[i][0], ends[i][1]) && Same(lines[i].End, ends[i + 1][0], ends[i + 1][1])
			&& Same(lines[i].Clip, 0, 0, 100, 80) && Same(lines[i].From, 255, 255, 0) && Same(lines[i].To, 128, 128, 0);
	}
	Check("draw: four sides, yellow to olive, clipped to the surface", sides);
	Check("draw: one step and one running colour", sides && lines[0].Step == lines[3].Step
		&& lines[0].Amount == lines[3].Amount && Near(lines[0].StepValue, 0.0707107) && Near(lines[0].AmountValue, 0.25)
		&& Near(lines[3].AmountValue, 3.25));
	Check("draw: the event's own colour untouched", Near(event->ColorValue, 0.25));
	Check("draw: the corners marked in the radar picture", Same(radar.unknown_rect_120C, 240, 330, 21, 22));

	// Kinds 0, 3, 4 magenta, 5 cyan; 6 to 10 and 13 on draw nothing.
	int const shown[4] = {0, 3, 4, 5};
	for (int type : shown) {
		Reset();
		event->Type = type;
		event->Draw();
		bool const magenta = pane->Gradients.size() == 4 && Same(pane->Gradients[0].From, 255, 0, 255)
			&& Same(pane->Gradients[0].To, 128, 0, 128);
		bool const cyan = pane->Gradients.size() == 4 && Same(pane->Gradients[0].From, 0, 255, 255)
			&& Same(pane->Gradients[0].To, 0, 128, 128);
		Check("draw: the kind's colours", type == 5 ? cyan : magenta);
	}
	int const hidden[4] = {6, 10, 13, 16};
	for (int type : hidden) {
		Reset();
		event->Type = type;
		event->Draw();
		Check("draw: black draws nothing", pane->Gradients.empty() && Same(radar.unknown_rect_120C, 0, 0, 0, 0));
	}

	// Past the right edge: the first corner is clipped to (99, 46) before
	// it is marked; {299, 346, 1, 1}, {295, 346, 5, 6}, {285, 340, 15, 12},
	// {285, 330, 15, 22}.
	Reset();
	event->Type = 2;
	event->RadarX = 95;
	event->Draw();
	Check("draw: past the edge, drawn as it is", pane->Gradients.size() == 4 && Same(pane->Gradients[0].Start, 105, 40));
	Check("draw: past the edge, marked where clipped", Same(radar.unknown_rect_120C, 285, 330, 15, 22));

	// The radar not up: drawn, nothing marked.
	Reset();
	event->RadarX = 50;
	radar.unknown_14AC = 0;
	event->Draw();
	Check("draw: radar not up", pane->Gradients.size() == 4 && Same(radar.unknown_rect_120C, 0, 0, 0, 0));
	radar.unknown_14AC = 1;
	RadarEventClass::FreeAll();
}

void TestErase()
{
	RadarClass & radar = RadarClass::Instance;
	RadarEventClass * const event = Event(7, 50, 40, 10.0f, 0.0f); // any kind is erased
	Reset();
	event->Erase();
	std::vector<Line> const & lines = pane->Plots;
	bool sides = lines.size() == 4;
	int const ends[5][2] = {{60, 40}, {50, 50}, {40, 40}, {50, 30}, {60, 40}};
	for (std::size_t i = 0; sides && i < 4; ++i) {
		sides = Same(lines[i].Start, ends[i][0], ends[i][1]) && Same(lines[i].End, ends[i + 1][0], ends[i + 1][1])
			&& Same(lines[i].Clip, 0, 0, 100, 80);
	}
	Check("erase: four sides plotted", sides);
	// The plotter hands each point to RefreshCrd: here each side's start.
	DynamicVectorClass<RadarClass::Pixel> const & points = radar.unknown_points_125C;
	Check("erase: the points refreshed", points.Count == 4 && Same(points.Items[0], 60, 40) && Same(points.Items[1], 50, 50)
		&& Same(points.Items[2], 40, 40) && Same(points.Items[3], 50, 30) && radar.unknown_bool_14D9);
	Check("erase: the corners marked", Same(radar.unknown_rect_120C, 240, 330, 21, 22));
	RadarEventClass::FreeAll();
}

void TestUpdate()
{
	Unsorted::CurrentFrame = 1000;
	RadarEventClass * const event = Event(1, 50, 40, 20.0f, 0.5f);
	event->RotationSpeed = 0.1f;
	event->ColorValue = 0.25f;
	event->ColorSpeed = 0.05f;

	// Not visible: nothing.
	Reset();
	event->Visible = false;
	event->Update();
	Check("update: not visible", pane->Plots.empty() && event->Speed == 20.0f && event->RotationValue == 0.5f);
	event->Visible = true;

	// Turning, far out: erased where it stood ((17.55, 9.59) from the
	// centre), closer by 1, turned by 0.1, the colour on by 0.05.
	Reset();
	event->Update();
	Check("update: erased first", pane->Plots.size() == 4 && Same(pane->Plots[0].Start, 67, 49));
	Check("update: closing in and turning", event->Speed == 19.0f && Near(event->RotationValue, 0.6)
		&& Near(event->ColorValue, 0.3) && event->Rotating && event->Visible);

	// At the radius, the turn past the quarter short of the speed: settles.
	event->Speed = 6.0f;
	event->RotationValue = 0.8f;
	event->Update();
	Check("update: settled", event->Speed == 5.0f && Near(event->RotationValue, 0.8146018) && !event->Rotating);
	Check("update: the kind's timers", event->VisibilityTimer.StartTime == 1000 && event->VisibilityTimer.TimeLeft == 200
		&& event->DurationTimer.StartTime == 1000 && event->DurationTimer.TimeLeft == 400);

	// At the radius, still a way to go: turns on, slower.
	event->Rotating = true;
	event->RotationValue = 1.0f;
	event->RotationSpeed = 0.1f;
	event->Update();
	Check("update: turning on, slower", Near(event->RotationValue, 1.1) && Near(event->RotationSpeed, 0.098)
		&& event->Rotating);
	// Not below a third of the rules' speed.
	event->RotationValue = 1.0f;
	event->RotationSpeed = 0.034f;
	event->Update();
	Check("update: a third at least", Near(event->RotationSpeed, 0.0333333));

	// A whole turn is taken off.
	event->Speed = 20.0f;
	event->RotationValue = 6.25f;
	event->RotationSpeed = 0.1f;
	event->Update();
	Check("update: a whole turn off", Near(event->RotationValue, 6.35 - 6.283185307179586));

	// The colour turns at 1 and at 0; below 0 going up it is left.
	event->ColorValue = 0.98f;
	event->ColorSpeed = 0.05f;
	event->Update();
	Check("update: the colour turns at 1", event->ColorValue == 1.0f && event->ColorSpeed == -0.05f);
	event->ColorValue = 0.02f;
	event->Update();
	Check("update: the colour turns at 0", event->ColorValue == 0.0f && event->ColorSpeed == 0.05f);
	event->ColorValue = -0.5f;
	event->Update();
	Check("update: below 0 going up", Near(event->ColorValue, -0.45) && event->ColorSpeed == 0.05f);

	// Settled and seen long enough: invisible, still erased and moved.
	Reset();
	event->Rotating = false;
	event->VisibilityTimer.StartTime = 700;
	event->VisibilityTimer.TimeLeft = 300;
	event->Speed = 20.0f;
	event->Update();
	Check("update: seen long enough", !event->Visible && pane->Plots.size() == 4 && event->Speed == 19.0f);
	// One frame earlier it stays.
	event->Visible = true;
	event->VisibilityTimer.StartTime = 701;
	event->Update();
	Check("update: still seen", event->Visible);
	RadarEventClass::FreeAll();
}

void TestLists()
{
	Unsorted::CurrentFrame = 1000;
	Check("empty: none", RadarEventClass::IsEmpty() && RadarEventClass::Array.Count == 0);

	// UpdateAll: each visible one steps.
	RadarEventClass * const seen = Event(1, 50, 40, 20.0f, 0.0f);
	RadarEventClass * const unseen = Event(1, 50, 40, 20.0f, 0.0f);
	unseen->Visible = false;
	Check("empty: two", !RadarEventClass::IsEmpty());
	Reset();
	RadarEventClass::UpdateAll();
	Check("update all", seen->Speed == 19.0f && unseen->Speed == 20.0f && pane->Plots.size() == 4);

	// DrawAll: turning, or settled with time left; not one seen long enough.
	RadarEventClass * const settled = Event(2, 50, 40, 10.0f, 0.0f);
	settled->Rotating = false;
	settled->VisibilityTimer.StartTime = 990;
	settled->VisibilityTimer.TimeLeft = 20;
	unseen->Rotating = false;
	unseen->VisibilityTimer.StartTime = 980;
	unseen->VisibilityTimer.TimeLeft = 20;
	Reset();
	RadarEventClass::DrawAll();
	Check("draw all: the turning one and the settled one with time left", pane->Gradients.size() == 8);

	// RemoveFinished: settled with its duration run out.
	seen->DurationTimer.StartTime = 0;
	seen->DurationTimer.TimeLeft = 5; // run out, but still turning
	settled->DurationTimer.StartTime = 990;
	settled->DurationTimer.TimeLeft = 10; // run out, settled
	unseen->DurationTimer.StartTime = 995;
	unseen->DurationTimer.TimeLeft = 10; // time left
	RadarEventClass::RemoveFinished();
	DynamicVectorClass<RadarEventClass *> const & events = RadarEventClass::Array;
	Check("remove finished", events.Count == 2 && events.Items[0] == seen && events.Items[1] == unseen);
	// A stopped timer with nothing on it has run out too.
	unseen->DurationTimer.StartTime = -1;
	unseen->DurationTimer.TimeLeft = 0;
	RadarEventClass::RemoveFinished();
	Check("remove finished: a stopped timer", events.Count == 1 && events.Items[0] == seen);

	// IsSuppressed: kind 0 keeps 8 cells; kind 1 does not care; kind 16
	// (the table's last row) keeps 8 too.
	seen->Type = 0;
	seen->MapCoords = CellStruct{10, 10};
	Check("suppressed: 5 cells", RadarEventClass::IsSuppressed(0, CellStruct{15, 10}));
	Check("suppressed: 8 cells", !RadarEventClass::IsSuppressed(0, CellStruct{18, 10}));
	Check("suppressed: 6 and 5 (7.8)", RadarEventClass::IsSuppressed(0, CellStruct{16, 15}));
	Check("suppressed: another kind", !RadarEventClass::IsSuppressed(3, CellStruct{10, 10}));
	seen->Type = 1;
	Check("suppressed: a kind that does not", !RadarEventClass::IsSuppressed(1, CellStruct{10, 10}));
	seen->Type = 16;
	Check("suppressed: kind 16", RadarEventClass::IsSuppressed(16, CellStruct{12, 12}));

	// FreeAll and its twin: every event, a null entry left.
	RadarEventClass::Array.AddItem(nullptr);
	Event(4, 0, 0, 10.0f, 0.0f);
	RadarEventClass::FreeAll();
	Check("free all: the null entry left", events.Count == 1 && events.Items[0] == nullptr);
	Event(4, 0, 0, 10.0f, 0.0f);
	Event(5, 0, 0, 10.0f, 0.0f);
	RadarEventClass::FreeAllAgain();
	Check("free all again", events.Count == 1 && events.Items[0] == nullptr);
	RadarEventClass::Array.Clear();
	Check("empty again", RadarEventClass::IsEmpty());
}

} // namespace

int main()
{
	RulesToTheEnd();
	Pane surface;
	pane = &surface;
	RadarClass & radar = RadarClass::Instance;
	radar.unknown_121C = &surface;
	radar.unknown_1274 = queued;
	radar.unknown_rect_149C = RectangleStruct{200, 300, 100, 80};
	radar.unknown_14AC = 1;
	radar.unknown_14B0 = 1;

	TestCorners();
	TestDraw();
	TestErase();
	TestUpdate();
	TestLists();

	radar.unknown_points_125C.Clear();
	radar.unknown_121C = nullptr;
	radar.unknown_1274 = nullptr;
	radar.unknown_14AC = 0;
	radar.unknown_14B0 = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
