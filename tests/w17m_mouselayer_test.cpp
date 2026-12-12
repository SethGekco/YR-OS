// VERIFIES 0x5BDF30 (MouseClass::One_Time, the map object's slot 5)
// VERIFIES 0x5BDDC0 (MouseClass::Update, slot 10)
// VERIFIES 0x5BDAB0 (MouseClass::UpdateCursorMinimapState, slot 21)
// VERIFIES 0x5BDB90 (the cursor's first frame)
// VERIFIES 0x5BE940 (the mouse shape given up)
//
// The mouse layer of the map object, wave 17b (middle range). Expected
// values by hand from the disassembly; the cursor rows are the executable's
// data (DisplayClass::Cursors). The mouse is a recorder of slot 1. The two
// callees of the upper range (SidebarClass::One_Time 0x6A5000 and
// ScrollClass::Update 0x6922E0) are real since wave 18g: the scroll layer's
// update is held to what shows it was reached with the key and the mouse
// (W18gLayers::Quiet: the options key asks for the options dialog, the
// bottom strip under the mouse shows the cursor), the layers' One_Time is
// shown by the radar's (+0x11EC set to 0x30) and runs on the stage of
// tests/w18g_layerart_test.cpp.
// The timer is on the real system clock: a running timer is started far in
// the past or the future so that the test does not depend on how fast it
// runs. MOUSE.SHA is a loose file in the test's own directory.
#include "w15a_videostage.h"
#include "w18g_layerupdate.h"

#include "display/displayclass.h"
#include "file/rawfileclass.h"
#include "graphics/shpstruct.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mix/mixfileclass.h"
#include "radar/radarclass.h"
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "tactical/tacticalclass.h"
#include "ui/wwmouseclass.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <string>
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

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const * hotSpot, SHPStruct * image, int frame) override
	{
		++Calls;
		Hot = *hotSpot;
		Image = image;
		Frame = frame;
	}
	int Calls = 0;
	Point2D Hot{-1, -1};
	SHPStruct * Image = nullptr;
	int Frame = -1;
};

// Whether the scroll layer's update was reached with the options key (the
// radar's answer, Game::SpecialDialog 1), cleared for the next.
bool Scrolled()
{
	bool const reached = Game::SpecialDialog == 1;
	Game::SpecialDialog = 0;
	return reached;
}

// Whether the layers' One_Time ran down to the radar's, marked for the
// next.
bool LayersOnce()
{
	bool const ran = RadarClass::Instance.unknown_11EC == 0x30; // +0x11EC
	RadarClass::Instance.unknown_11EC = 0;
	return ran;
}

void TestFirstFrame()
{
	// Row 0 (0, 1, 0, 1, 1): its minimap form is frame 1; row 4 has none
	// (-1); row 85 (504, ..., 512, ...).
	Check("first: row 0", MapClass::MouseCursorFirstFrame(0, false) == 0);
	Check("first: row 0 minimap", MapClass::MouseCursorFirstFrame(0, true) == 1);
	Check("first: row 4 minimap falls back", MapClass::MouseCursorFirstFrame(4, true) == 5);
	Check("first: row 85", MapClass::MouseCursorFirstFrame(85, false) == 504
		&& MapClass::MouseCursorFirstFrame(85, true) == 512);
}

void TestMinimapState(Mouse & mouse, SHPStruct * shape)
{
	DisplayClass & display = DisplayClass::Instance;
	MapClass & map = MapClass::Instance;

	// Row 4 (frame 5, no minimap form, right and bottom): the flag is
	// stored all the same, the picture is the normal one plus the current
	// frame, the hot spot the shape's whole size.
	display.MouseCursorIndex = 4;
	display.MouseCursorIsMini = false;
	display.MouseCursorCurrentFrame = 2;
	DisplayClass::CursorTimer.StartTime = 77;
	DisplayClass::CursorTimer.TimeLeft = 3;
	mouse.Calls = 0;
	map.MouseUpdateCursorMinimapState(true);
	Check("minimap: stored without a form", display.MouseCursorIsMini && mouse.Calls == 1);
	Check("minimap: the picture", mouse.Frame == 7 && mouse.Image == shape && mouse.Hot.X == 41 && mouse.Hot.Y == 30);
	Check("minimap: the timer untouched", DisplayClass::CursorTimer.StartTime == 77
		&& DisplayClass::CursorTimer.TimeLeft == 3 && display.MouseCursorCurrentFrame == 2);
	map.MouseUpdateCursorMinimapState(true);
	Check("minimap: the same state does nothing", mouse.Calls == 1);
	map.MouseUpdateCursorMinimapState(false);
	Check("minimap: back", !display.MouseCursorIsMini && mouse.Calls == 2 && mouse.Frame == 7);

	// Row 85 (504 / 512, centre and middle): 41 / 2 = 20, 30 / 2 = 15.
	display.MouseCursorIndex = 85;
	display.MouseCursorCurrentFrame = 3;
	map.MouseUpdateCursorMinimapState(true);
	Check("minimap: row 85", mouse.Calls == 3 && mouse.Frame == 515 && mouse.Hot.X == 20 && mouse.Hot.Y == 15);
	map.MouseUpdateCursorMinimapState(false);
	Check("minimap: row 85 normal", mouse.Calls == 4 && mouse.Frame == 507);

	// Row 0 (left and top).
	display.MouseCursorIndex = 0;
	display.MouseCursorCurrentFrame = 0;
	map.MouseUpdateCursorMinimapState(true);
	Check("minimap: row 0", mouse.Calls == 5 && mouse.Frame == 1 && mouse.Hot.X == 0 && mouse.Hot.Y == 0);
	display.MouseCursorIsMini = false;
}

void TestUpdate(Mouse & mouse, SHPStruct * shape)
{
	DisplayClass & display = DisplayClass::Instance;
	MapClass & map = MapClass::Instance;
	CDTimerClass & timer = DisplayClass::CursorTimer;
	int const key = W18gLayers::OptionsKey;
	Point2D const where{100, 200};
	W18gLayers::Quiet layers(true);
	Game::SpecialDialog = 0;

	// Row 0 has no interval: no step; the scroll layer all the same.
	display.MouseCursorIndex = 0;
	display.MouseCursorCurrentFrame = 0;
	timer.StartTime = -1;
	timer.TimeLeft = 0;
	mouse.Calls = 0;
	map.MouseUpdate(key, where);
	Check("update: no interval", mouse.Calls == 0 && display.MouseCursorCurrentFrame == 0 && timer.StartTime == -1);
	Check("update: the scroll layer", Scrolled());

	// Row 17 (18, 13 frames, interval 4, centre and middle). A stopped
	// timer with time left: no step.
	display.MouseCursorIndex = 17;
	display.MouseCursorCurrentFrame = 12;
	timer.StartTime = -1;
	timer.TimeLeft = 3;
	map.MouseUpdate(key, where);
	Check("update: stopped with time left", mouse.Calls == 0 && display.MouseCursorCurrentFrame == 12
		&& Scrolled());

	// Stopped with none: the step, 13 % 13 = 0; the timer restarted with
	// the interval; frame 18 + 0.
	timer.TimeLeft = 0;
	unsigned const before = SystemTimer::GetTime();
	map.MouseUpdate(key, where);
	unsigned const after = SystemTimer::GetTime();
	Check("update: the step wraps", display.MouseCursorCurrentFrame == 0 && mouse.Calls == 1 && mouse.Frame == 18);
	Check("update: the hot spot", mouse.Hot.X == 20 && mouse.Hot.Y == 15 && mouse.Image == shape);
	Check("update: the timer", timer.TimeLeft == 4 && static_cast<unsigned>(timer.StartTime) >= before
		&& static_cast<unsigned>(timer.StartTime) <= after);
	Check("update: then the scroll layer", Scrolled());

	// Running, started in the future: time left, no step.
	timer.StartTime = static_cast<int>(SystemTimer::GetTime()) + 100000;
	timer.TimeLeft = 4;
	map.MouseUpdate(key, where);
	Check("update: running", mouse.Calls == 1 && display.MouseCursorCurrentFrame == 0);

	// Running, started long ago: run out, the step (0 -> 1).
	timer.StartTime = static_cast<int>(SystemTimer::GetTime()) - 100000;
	map.MouseUpdate(key, where);
	Check("update: run out", mouse.Calls == 2 && display.MouseCursorCurrentFrame == 1 && mouse.Frame == 19);

	// Row 18 (31, 10 frames, interval 4, minimap 42 with 10) with the
	// flag: 9 + 1 = 10 % 10 = 0, frame 42.
	display.MouseCursorIndex = 18;
	display.MouseCursorIsMini = true;
	display.MouseCursorCurrentFrame = 9;
	timer.StartTime = -1;
	timer.TimeLeft = 0;
	map.MouseUpdate(key, where);
	Check("update: the minimap form", mouse.Calls == 3 && display.MouseCursorCurrentFrame == 0 && mouse.Frame == 42);

	// The flag on a row without a minimap form (row 17: MiniCount -1):
	// 5 + 1 = 6 % -1 = 0, the normal frame 18.
	display.MouseCursorIndex = 17;
	display.MouseCursorCurrentFrame = 5;
	timer.StartTime = -1;
	timer.TimeLeft = 0;
	map.MouseUpdate(key, where);
	Check("update: the minimap count without a form", mouse.Calls == 4 && display.MouseCursorCurrentFrame == 0
		&& mouse.Frame == 18 && display.MouseCursorIsMini);
	display.MouseCursorIsMini = false;
	display.MouseCursorIndex = 0;
	timer.StartTime = -1;
	timer.TimeLeft = 0;

	// Library Alpha 2 (RockPatch 1.05): the paradrop's cursor (47: 259,
	// 10 frames) steps every 4 (the executable's has no interval); a
	// custom cursor (86 on) shows its first frame, without a step or a
	// minimap form.
	{
		display.MouseCursorIndex = 47;
		display.MouseCursorCurrentFrame = 0;
		mouse.Calls = 0;
		map.MouseUpdate(key, where);
		Check("paradrop: no step", mouse.Calls == 0 && display.MouseCursorCurrentFrame == 0);
		Library::Select(Library::Id::Alpha2);
		map.MouseUpdate(key, where);
		Check("alpha2 paradrop: the step", mouse.Calls == 1 && display.MouseCursorCurrentFrame == 1 && mouse.Frame == 260
			&& timer.TimeLeft == 4);
		CCINIClass pointers;
		pointers.WriteString("MousePointers", "NewPara", "300,10,4,516,-1");
		Library::Alpha2::Read_General(&pointers);
		Check("alpha2 custom: its first frame", MapClass::MouseCursorFirstFrame(86, false) == 300
			&& MapClass::MouseCursorFirstFrame(86, true) == 300);
		display.MouseCursorIndex = 86;
		display.MouseCursorCurrentFrame = 0;
		timer.StartTime = -1;
		timer.TimeLeft = 0;
		mouse.Calls = 0;
		map.MouseUpdate(key, where);
		Check("alpha2 custom: no step", mouse.Calls == 0 && display.MouseCursorCurrentFrame == 0);
		DisplayClass::CursorShown = false;
		Check("alpha2 custom: shown", display.UpdateCursor(86, true) && mouse.Calls == 1 && mouse.Frame == 300
			&& display.MouseCursorIndex == 86 && !display.MouseCursorIsMini && mouse.Hot.X == 20 && mouse.Hot.Y == 15);
		Library::Clear();
		display.MouseCursorIndex = 0;
		display.MouseCursorCurrentFrame = 0;
		timer.StartTime = -1;
		timer.TimeLeft = 0;
	}

	// The mouse handed on: the bottom strip (as wide as the view) put
	// under it, the cursor shown again (row 0, the normal form: frame 0).
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	layers.Strip = RectangleStruct{100, 200, 640, 32};
	DisplayClass::CursorShown = false;
	mouse.Calls = 0;
	map.MouseUpdate(key, where);
	Check("update: the mouse handed on", DisplayClass::CursorShown && mouse.Calls == 1 && mouse.Frame == 0);
	layers.Strip = RectangleStruct{101, 200, 640, 32};
	DisplayClass::CursorShown = false;
	map.MouseUpdate(key, where);
	Check("update: the strip right of the mouse", !DisplayClass::CursorShown && mouse.Calls == 1);
	DSurface::ViewBounds = savedView;
	Game::SpecialDialog = 0;
}

void WriteBytes(char const * name, void const * bytes, int size)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(bytes, size);
	file.Close();
}

void TestShape(SHPStruct * shape)
{
	// Not its own: let go, not freed; the flag cleared.
	DisplayClass::MouseShape = shape;
	MapClass::MouseShapeOwned = false;
	MapClass::FreeMouseShape();
	Check("free: borrowed", DisplayClass::MouseShape == nullptr && !MapClass::MouseShapeOwned && shape->Width == 41);
	// No shape: the flag stays as it is.
	MapClass::MouseShapeOwned = true;
	MapClass::FreeMouseShape();
	Check("free: none keeps the flag", DisplayClass::MouseShape == nullptr && MapClass::MouseShapeOwned);
	MapClass::MouseShapeOwned = false;

	// A block of its own: destroyed and freed, the flag cleared.
	SHPStruct * const own = static_cast<SHPStruct *>(::operator new(8));
	std::memset(static_cast<void *>(own), 0, 8);
	DisplayClass::MouseShape = own;
	MapClass::MouseShapeOwned = true;
	MapClass::FreeMouseShape();
	Check("free: its own", DisplayClass::MouseShape == nullptr && !MapClass::MouseShapeOwned);

	// One_Time: the layers below, then MOUSE.SHA read whole (Type 0,
	// 41 x 30, 2 frames). A loose file is found by MixFileClass::Retrieve,
	// which keeps it in the archives' cache: the shape is not its own.
	mkdir("w17m_mouselayer.d", 0755);
	if (chdir("w17m_mouselayer.d") != 0) {
		Check("cannot enter w17m_mouselayer.d", false);
		return;
	}
	short const header[4] = {0, 41, 30, 2};
	WriteBytes("MOUSE.SHA", header, sizeof(header));
	// The layers' One_Time down to the display's, which lays the view out
	// (the stage, a sidebar surface and a scenario; no tactical view).
	W15aVideo::Stage stage(true);
	DSurface::Sidebar = new BSurface(168, 400); // the stage deletes it
	static ScenarioClass theScenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &theScenario;
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = nullptr;
	RadarClass::Instance.unknown_11EC = 0;
	MapClass::MouseShapeOwned = true;
	MapClass::Instance.MouseOneTime();
	SHPStruct * const loaded = DisplayClass::MouseShape;
	Check("one time: the layers below", LayersOnce());
	Check("one time: the shape read", loaded != nullptr && loaded != shape && loaded->Type == 0 && loaded->Width == 41
		&& loaded->Height == 30 && loaded->Frames == 2 && !MapClass::MouseShapeOwned);
	Check("one time: from the cache", MixFileClass::Retrieve("MOUSE.SHA", false) == loaded);
	// Given up: the cache keeps it.
	MapClass::FreeMouseShape();
	Check("free: the cached shape let go", DisplayClass::MouseShape == nullptr && !MapClass::MouseShapeOwned
		&& MixFileClass::Retrieve("MOUSE.SHA", false) == loaded && loaded->Width == 41);

	// Without the file (and an empty cache): no shape, not its own.
	MixFileClass::DestroyCache();
	RawFileClass("MOUSE.SHA").DeleteFile();
	MapClass::MouseShapeOwned = true;
	MapClass::Instance.MouseOneTime();
	Check("one time: no file", DisplayClass::MouseShape == nullptr && !MapClass::MouseShapeOwned && LayersOnce());
	TacticalClass::Instance = savedTactical;
	ScenarioClass::Instance = savedScenario;
	if (chdir("..") == 0) {
		rmdir("w17m_mouselayer.d");
	}
}

} // namespace

int main()
{
	static Mouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	alignas(8) static unsigned char shapeBytes[8] = {};
	SHPStruct * const shape = reinterpret_cast<SHPStruct *>(shapeBytes);
	shape->Width = 41;
	shape->Height = 30;
	DisplayClass::MouseShape = shape;

	TestFirstFrame();
	TestMinimapState(mouse, shape);
	TestUpdate(mouse, shape);
	TestShape(shape);

	DisplayClass::MouseShape = nullptr;
	WWMouseClass::Instance = savedMouse;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17m_mouselayer: all passed\n");
	return 0;
}
