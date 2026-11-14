// The player's pause (wave 14b, upper range): ScenarioClass::PauseGame and
// ResumeGame. Expected values by hand from the disassembly. Every callee is
// converted and seen by its effect: the announcer's pause count (Audio::Pause
// and Resume), the paused-game level set's target, the radar movie's pause
// flag, the tool tip manager's state, the band selection, the map's cursor
// (the mouse's SetCursor) and the order of the mouse's calls around the
// redraw (a fake that logs them). The screen drawn by Render is kept short:
// with the chrono screen effect up the tactical and tab passes are skipped
// (tests/w14a_render_test.cpp checks Render); the window's client rectangle
// ask (Render's slot 17) answers 0.
// VERIFIES 0x683EB0
// VERIFIES 0x683FB0
#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "audio/vocclass.h"
#include "audio/volumestruct.h"
#include "audio/voxclass.h"
#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "movie/movie.h"
#include "movie/moviehandle.h"
#include "platform/windowops.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "super/chronoscreeneffect.h"
#include "tactical/tacticalclass.h"
#include "ui/tooltipmanager.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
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

std::vector<std::string> events;

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int frame) override
	{
		events.push_back("set cursor " + std::to_string(frame));
	}
	void HideCursor() override { events.push_back("hide"); }
	void ShowCursor() override { events.push_back("show"); }
	void func_3C(Surface *, bool) override { events.push_back("draw cursor"); }
	void func_40(Surface *, bool) override { events.push_back("restore"); }
};

class Movie : public MovieHandle
{
public:
	bool AdvanceFrame() override { return true; }
	bool Waiting() override { return false; }
	void Pause(int pause) override { LastPause = pause; }
	void Stop() override {}
	bool FramesLeft() override { return false; }
	void SetPosition(int, int) override {}
	void SeekToFrame(int) override {}
	void InitSubtitles(SubtitleCallback) override {}
	int Timing() override { return 0; }
	void Blit() override {}
	int LastPause = -1;
};

} // namespace

int main()
{
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	Mouse mouse;
	WWMouseClass::Instance = &mouse;
	BSurface composite(4, 4);
	DSurface::Composite = &composite;
	TacticalClass::Instance = nullptr;
	ChronoScreenEffect::Status = 1; // Render skips the tactical and tab passes
	Platform::ClientRectHandler = [](void *, LTRBStruct *) {
		events.push_back("slot17");
		return 0;
	};
	// The sound: no device, no streams; the announcer's pause count shows
	// Audio::Pause and Resume.
	AudioEventTag::List.InitHead();
	VocClass::TrackedList.InitHead();
	Audio::Device = nullptr;
	AudioStream::Instance = nullptr;
	VoxClass::Stream = nullptr;
	VoxClass::PauseCount = 0;
	static AudioLevelsTag levels{};
	SessionClass::PausedLevels = &levels;
	levels.Volume.Set(0x1234);
	Movie movie;
	Game::InGameMovies.AddItem(&movie);
	static ToolTipManager tips{};
	tips.IsActive = true;
	ToolTipManager::GameInstance = &tips;
	GameOptionsClass::Instance.Tooltips = true;
	DisplayClass::Instance.DraggingRectangle = true;
	DisplayClass::BandJustEnded = false;
	DisplayClass::CursorShown = false;
	DisplayClass::Instance.MouseCursorIndex = 5;
	MapClass::Instance.RedrawBitfield = 0;

	// A campaign game with its elapsed timer running.
	SessionClass::Instance.GameMode = 0;
	scenario.ElapsedTimer.StartTime = 10;
	scenario.ElapsedTimer.TimeLeft = 40;
	int const redraws = MapClass::Instance.Redraws;
	int const before = static_cast<int>(SystemTimer::GetTime());
	ScenarioClass::PauseGame();
	int const after = static_cast<int>(SystemTimer::GetTime());
	Check("pause: the sound paused", VoxClass::PauseCount == 1);
	Check("pause: the level set's target kept, turned up to full", ScenarioClass::VolumeBeforePause == 0x1234
		&& levels.Volume.GetTarget() == 0x4000);
	Check("pause: the elapsed timer stopped, its ticks gathered", scenario.ElapsedTimer.StartTime == -1
		&& scenario.ElapsedTimer.TimeLeft >= 40 + before - 10 && scenario.ElapsedTimer.TimeLeft <= 40 + after - 10);
	Check("pause: the radar movie paused", movie.LastPause == 1);
	Check("pause: the tool tips off", !tips.IsActive);
	Check("pause: the band cancelled", !DisplayClass::Instance.DraggingRectangle && DisplayClass::BandJustEnded);
	Check("pause: cursor 0 on the map", DisplayClass::Instance.MouseCursorIndex == 0
		&& !DisplayClass::Instance.MouseCursorIsMini && DisplayClass::CursorShown);
	// The cursor set, then the mouse hidden around a full redraw (Render
	// clears the bitfield RedrawSidebar(2) set).
	using V = std::vector<std::string>;
	V const paused{"set cursor " + std::to_string(DisplayClass::Cursors[0].Frame), "hide", "restore", "draw cursor",
		"slot17", "show"};
	Check("pause: the mouse's calls in order", events == paused);
	Check("pause: the sidebar redrawn in full", MapClass::Instance.Redraws == static_cast<unsigned char>(redraws + 1)
		&& MapClass::Instance.RedrawBitfield == 0);

	// Resume: the last cursor back, the timer started, the tool tips as
	// the options say, the level set's target given back.
	events.clear();
	DisplayClass::CursorShown = false;
	DisplayClass::Instance.MouseCursorLastIndex = 2;
	int const resumeBefore = static_cast<int>(SystemTimer::GetTime());
	ScenarioClass::ResumeGame();
	int const resumeAfter = static_cast<int>(SystemTimer::GetTime());
	Check("resume: the last cursor back", DisplayClass::Instance.MouseCursorIndex == 2
		&& events == V{"set cursor " + std::to_string(DisplayClass::Cursors[2].Frame)});
	Check("resume: the elapsed timer started", scenario.ElapsedTimer.StartTime >= resumeBefore
		&& scenario.ElapsedTimer.StartTime <= resumeAfter);
	Check("resume: the tool tips on", tips.IsActive);
	Check("resume: the level set's target given back", levels.Volume.GetTarget() == 0x1234
		&& ScenarioClass::VolumeBeforePause == 0x4000);
	Check("resume: the radar movie resumed", movie.LastPause == 0);
	Check("resume: the sound resumed", VoxClass::PauseCount == 0);

	// A multiplayer game keeps its elapsed timer running through the
	// pause; a stopped one is started on resume all the same, and the
	// options' Tooltips off keeps the tips off.
	SessionClass::Instance.GameMode = 3;
	scenario.ElapsedTimer.StartTime = 10;
	scenario.ElapsedTimer.TimeLeft = 40;
	ScenarioClass::PauseGame();
	Check("multiplayer pause: the elapsed timer runs on", scenario.ElapsedTimer.StartTime == 10
		&& scenario.ElapsedTimer.TimeLeft == 40);
	GameOptionsClass::Instance.Tooltips = false;
	ScenarioClass::ResumeGame();
	Check("multiplayer resume: a running timer kept, the tips off", scenario.ElapsedTimer.StartTime == 10
		&& !tips.IsActive && VoxClass::PauseCount == 0);
	scenario.ElapsedTimer.StartTime = -1;
	ScenarioClass::ResumeGame();
	Check("multiplayer resume: a stopped timer started", scenario.ElapsedTimer.StartTime != -1);
	// (Resume without a pause: the announcer's count stays at 0.)

	// No tool tip manager, no level set: both passed over.
	ToolTipManager::GameInstance = nullptr;
	SessionClass::PausedLevels = nullptr;
	ScenarioClass::VolumeBeforePause = 0x777;
	ScenarioClass::PauseGame();
	Check("no level set: the kept volume untouched", ScenarioClass::VolumeBeforePause == 0x777);
	ScenarioClass::ResumeGame();
	Check("no level set: reset to full all the same", ScenarioClass::VolumeBeforePause == 0x4000);

	Game::InGameMovies.Clear();
	ChronoScreenEffect::Status = 0;
	Platform::ClientRectHandler = nullptr;
	DSurface::Composite = nullptr;
	WWMouseClass::Instance = nullptr;
	ScenarioClass::Instance = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
