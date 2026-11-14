// The tactical view's constructor and its slot 23, Update (wave 14a).
// Expected values by hand from the disassembly (the matrix rows are the
// executable's float bit patterns; the moves are LerpPoint and
// ClampTacticalPos, both real, over a map large enough to leave the
// points alone).
// VERIFIES 0x6D1C20
// VERIFIES 0x6D2540
#include "game/globals.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/systemtimer.h"
#include "graphics/surface.h"
#include "tactical/tacticalclass.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned Bits(float value)
{
	unsigned bits;
	std::memcpy(&bits, &value, sizeof(bits));
	return bits;
}

void TestConstructor()
{
	TacticalClass::OffViewCoords = CoordStruct{-7, 9, 0};
	alignas(TacticalClass) static unsigned char raw[sizeof(TacticalClass)];
	std::memset(raw, 0x5A, sizeof(raw));
	unsigned const before = SystemTimer::GetTime();
	TacticalClass * const view = new (raw) TacticalClass;
	unsigned const after = SystemTimer::GetTime();
	Check("ctor: the instance", TacticalClass::Instance == view);
	Check("ctor: frames", view->LastAIFrame == -1 && view->EndGameGraphicsFrame == -1 && view->ScreenText[0] == 0);
	Check("ctor: flags", !view->field_AC && !view->field_AD && view->field_D7C && !view->Redrawing);
	Check("ctor: positions", view->TacticalPos.X == 0 && view->TacticalPos.Y == 0 && view->LastTacticalPos.X == 0
		&& view->TacticalCoord1.X == 0 && view->TacticalCoord2.Y == 0 && view->field_D6C == 0 && view->field_D70 == 0);
	Check("ctor: the move points are OffViewCoords", view->Point_C8.X == -7 && view->Point_C8.Y == 9
		&& view->Point_D0.X == -7 && view->Point_D0.Y == 9 && view->field_D8 == 0.0f && view->field_DC == 0.0f);
	Check("ctor: zoom", view->ZoomInFactor == 1.0);
	Check("ctor: cleared lists", view->VisibleCellCount == 0 && view->VisibleCells[0] == nullptr
		&& view->VisibleCells[799] == nullptr && view->SelectableCount == 0 && view->MouseFrameIndex == 0);
	Check("ctor: the map rectangle and band", view->ContainingMapCoords.X == 0 && view->ContainingMapCoords.Width == 0
		&& view->Band.Left == 0 && view->Band.Bottom == 0);
	Check("ctor: the countdown started with nothing left", static_cast<unsigned>(view->StartTime.StartTime) >= before
		&& static_cast<unsigned>(view->StartTime.StartTime) <= after && view->StartTime.TimeLeft == 0);
	Matrix3D const & iso = view->IsoTransformMatrix;
	Check("ctor: the isometric rows", Bits(iso.row[0][0]) == 0x408888CEu && Bits(iso.row[0][1]) == 0x410888CEu
		&& iso.row[0][2] == 0.0f && iso.row[0][3] == 0.0f && Bits(iso.row[1][0]) == 0xC08888CEu
		&& Bits(iso.row[1][1]) == 0x410888CEu && iso.row[1][3] == 0.0f && iso.row[2][0] == 0.0f
		&& iso.row[2][2] == 1.0f && iso.row[2][3] == 0.0f);
	// The unused matrix: X turned 60 degrees, then Z 45, scaled by
	// 60 / 362.04 = 0.16573; roughly (the exact floats are the helpers',
	// and 0xB0CD78 is the game's square root of 131072).
	Matrix3D const & unused = view->Unused_Matrix3D;
	double const scale = 60.0 / std::sqrt(131072.0);
	Check("ctor: the unused matrix", std::fabs(unused.row[2][2] - scale * 0.5) < 1e-4
		&& std::fabs(unused.row[0][0] - scale * std::sqrt(0.5)) < 1e-4
		&& std::fabs(unused.row[0][1] + scale * std::sqrt(0.5)) < 1e-4 && unused.row[0][2] == 0.0f
		&& unused.row[0][3] == 0.0f && unused.row[2][3] == 0.0f);
	view->~TacticalClass();
	TacticalClass::Instance = nullptr;
	TacticalClass::OffViewCoords = CoordStruct{0, 0, 0};
}

void TestUpdate(RulesClass & rules)
{
	TacticalClass view;
	TacticalClass::Instance = &view;
	rules.WaypointAnimationSpeed = 12;
	Unsorted::CurrentFrame = 40;

	// A playback runs nothing.
	Unsorted::RecordingFlag = 2;
	view.Update();
	Check("update: not during a playback", view.LastAIFrame == -1 && view.MouseFrameIndex == 0);
	Unsorted::RecordingFlag = 1;

	// The countdown was started with 0 left: it restarts at once.
	view.Update();
	Check("update: the frame noted", view.LastAIFrame == 40);
	Check("update: the countdown restarted", view.MouseFrameIndex == 1 && view.StartTime.TimeLeft == 12);
	// Again in the same frame: nothing.
	view.StartTime.StartTime = -1;
	view.StartTime.TimeLeft = 0;
	view.Update();
	Check("update: once a frame", view.MouseFrameIndex == 1);
	// A stopped countdown with time left does not restart.
	Unsorted::CurrentFrame = 41;
	view.StartTime.TimeLeft = 5;
	view.Update();
	Check("update: a stopped countdown with time left", view.MouseFrameIndex == 1 && view.StartTime.TimeLeft == 5);
	// One that ran out long ago does.
	Unsorted::CurrentFrame = 42;
	view.StartTime.StartTime = static_cast<int>(SystemTimer::GetTime()) - 100;
	view.Update();
	Check("update: a countdown that ran out", view.MouseFrameIndex == 2 && view.StartTime.TimeLeft == 12);
	view.StartTime.StartTime = static_cast<int>(SystemTimer::GetTime());
	view.StartTime.TimeLeft = 1000;

	// TacticalCoord2 away from TacticalCoord1: the view goes there.
	Unsorted::CurrentFrame = 43;
	view.TacticalCoord2 = Point2D{3000, 1500};
	view.Redrawing = false;
	view.Update();
	Check("update: to TacticalCoord2", view.TacticalCoord1.X == 3000 && view.TacticalCoord1.Y == 1500
		&& view.TacticalCoord2.X == 3000 && view.Redrawing);
	Check("update: the origin follows", view.TacticalPos.X == 3000 - TacticalClass::view_bound.Width / 2
		&& view.TacticalPos.Y == 1500 - TacticalClass::view_bound.Height / 2);
	// The same frame again still follows TacticalCoord2.
	view.TacticalCoord2 = Point2D{3010, 1500};
	view.Update();
	Check("update: TacticalCoord2 in any frame", view.TacticalCoord1.X == 3010);

	// A move begun by FocusOn: only once the scenario has started.
	Unsorted::CurrentFrame = 44;
	view.Point_C8 = Point2D{3000, 1500};
	view.Point_D0 = Point2D{3400, 1700};
	view.field_D8 = 0.25f;
	view.field_DC = 0.0f;
	Game::ScenarioStarted = false;
	view.Update();
	Check("update: no move before the start", view.field_DC == 0.0f && view.TacticalCoord1.X == 3010);
	Game::ScenarioStarted = true;
	Unsorted::CurrentFrame = 45;
	view.Update();
	Check("update: a quarter of the way", view.field_DC == 0.25f && view.TacticalCoord1.X == 3100
		&& view.TacticalCoord1.Y == 1550 && view.TacticalCoord2.X == 3100);
	// The step overshoots: 1.0 at most, then the move is forgotten.
	Unsorted::CurrentFrame = 46;
	view.field_DC = 0.9f;
	view.Update();
	Check("update: the end of the move", view.TacticalCoord1.X == 3400 && view.TacticalCoord1.Y == 1700
		&& view.field_DC == 0.0f && view.field_D8 == 0.0f && view.Point_C8.X == 0 && view.Point_D0.Y == 0);
	// A target at OffViewCoords, or no step, is no move.
	Unsorted::CurrentFrame = 47;
	view.Point_D0 = Point2D{0, 0};
	view.field_D8 = 0.5f;
	view.Update();
	Check("update: the target is OffViewCoords", view.field_DC == 0.0f && view.TacticalCoord1.X == 3400);
	view.Point_D0 = Point2D{3500, 1700};
	view.field_D8 = 0.0f;
	Unsorted::CurrentFrame = 48;
	view.Update();
	Check("update: no step", view.field_DC == 0.0f && view.TacticalCoord1.X == 3400);
	view.field_D8 = std::nanf("");
	Unsorted::CurrentFrame = 49;
	view.Update();
	Check("update: a NaN step", view.TacticalCoord1.X == 3400);
	view.field_D8 = 0.0f;

	Game::ScenarioStarted = false;
	Unsorted::RecordingFlag = 0;
	Unsorted::CurrentFrame = 0;
	TacticalClass::Instance = nullptr;
}

} // namespace

int main()
{
	TestConstructor();
	static RulesClass rules;
	RulesClass::Instance = &rules;
	// A 640 x 400 view over a 200-cell map whose visible part starts 100
	// rows up: ClampTacticalPos keeps X in -5680 .. 5680 and Y in
	// 125 .. 5860, so the points below are left alone.
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	TacticalClass::view_bound = RectangleStruct{0, 0, 640, 400};
	MapClass::Instance.MapRect = RectangleStruct{0, 0, 200, 200};
	MapClass::Instance.VisibleRect = RectangleStruct{0, -100, 200, 200};
	TestUpdate(rules);
	RulesClass::Instance = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
