// The sidebar movie's turn in the radar (wave 18g): RadarClass::UpdateMovie
// on the wave 10a world, with scripted movies. Expected values by hand
// from the disassembly. The frame the radar draws goes through the real
// CC_Draw_Shape onto a w15a_textspy.h page that is the sidebar surface
// (a w12u_shapespy.h palette and sprite tell the run); SetMode, the
// pauses (ScenarioClass::PauseFor / EndPause, the input already locked so
// the input manager is not told), the audio (no sound system: no sound
// plays) and the frame rate are the real ones, seen by their effects.
// VERIFIES 0x6579E0
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "audio/voxclass.h"
#include "game/fpscounter.h"
#include "graphics/surface.h"
#include "movie/movie.h"
#include "movie/moviehandle.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "ui/ownerdraw.h"
#include "ui/wwmouseclass.h"
#include "w12u_shapespy.h"
#include "w15a_textspy.h"

#include <cstdio>

using namespace W10a;

namespace {

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
};

// The sidebar surface: Lock answers the pixel asked for.
struct Board : W15aText::Page
{
	Board() : Page(800, 200) {}
	void * Lock(int x, int y) override { return &Pixels[static_cast<std::size_t>(y * Width + x)]; }
	Point2D PixelOf(void const * at) const
	{
		int const index = static_cast<int>(static_cast<unsigned short const *>(at) - Pixels.data());
		return Point2D{index % Width, index / Width};
	}
};

// A movie whose answers the test sets; it notes its calls and its end.
struct Movie : MovieHandle
{
	bool AdvanceFrame() override
	{
		++Advanced;
		return Draws;
	}
	bool Waiting() override { return false; }
	void Pause(int) override {}
	void Stop() override {}
	bool FramesLeft() override
	{
		++Asked;
		return Over;
	}
	void SetPosition(int, int) override {}
	void SeekToFrame(int) override {}
	void InitSubtitles(SubtitleCallback) override {}
	int Timing() override { return 0; }
	void Blit() override {}
	~Movie() override
	{
		if (Deleted != nullptr) {
			*Deleted = true;
		}
	}

	bool Draws = false;
	bool Over = false;
	int Advanced = 0;
	int Asked = 0;
	bool * Deleted = nullptr;
};

bool RectIs(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World theWorld;
	Mouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;

	Board board;
	Surface * const savedSidebar = DSurface::Sidebar;
	DSurface::Sidebar = &board;
	ShapeSpy::Palette radarPalette;
	ShapeSpy::Sprite sprite(4, 2, 0x21);
	ConvertClass * const savedConvert = OwnerDraw::RadarConvert;
	OwnerDraw::RadarConvert = radarPalette.Get();
	void * const savedShape = RadarClass::AnimationShape;
	RadarClass::AnimationShape = sprite.Get();

	RadarClass & radar = RadarClass::Instance;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	radar.unknown_11E4 = 600;
	radar.unknown_11EC = 20;
	radar.unknown_14AC = 3;
	radar.unknown_14B0 = 3;
	radar.unknown_14B4 = 3; // the mode put off is the one shown: SetMode leaves everything
	radar.unknown_14FC = 0;
	scenario.UserInputLocked = true;
	scenario.PauseCount = 0;
	int const pausesBefore = VoxClass::PauseCount;
	unsigned const savedRate = Detail::MinFrameRate;

	bool aGone = false;
	bool bGone = false;
	auto * a = new Movie;
	auto * b = new Movie;
	a->Deleted = &aGone;
	b->Deleted = &bGone;
	MovieHandle * listed[2] = {a, b};

	{
		LentArray<MovieHandle *> movies(Game::InGameMovies, listed, 1);

		// The art set, no movie running: the frame drawn (one run of frame
		// 0x20 at the corner) and the whole radar redrawn ({600, 20, 168,
		// 110}); the movie draws no frame and plays on: the movie running,
		// no pause.
		radar.unknown_bool_14DA = true;
		radar.unknown_bool_14BD = false;
		radar.unknown_bool_14BC = false;
		radar.unknown_bool_14D9 = true;
		radar.unknown_rect_120C = RectangleStruct{};
		ShapeSpy::Runs().clear();
		radar.UpdateMovie();
		bool frameOk = ShapeSpy::Runs().size() == 1;
		if (frameOk) {
			int frame = -1;
			int column = -1;
			Point2D const pixel = board.PixelOf(ShapeSpy::Runs()[0].Dst);
			frameOk = sprite.Owns(ShapeSpy::Runs()[0].Src, frame, column) && frame == 0x20 && pixel.X == 600
				&& pixel.Y == 20 && ShapeSpy::Runs()[0].Owner == &radarPalette;
		}
		Check("start: the frame drawn", frameOk);
		Check("start: the whole radar redrawn", RectIs(radar.unknown_rect_120C, 600, 20, 168, 110));
		Check("start: the movie asked once", a->Advanced == 1 && a->Asked == 1);
		Check("start: running, nothing queued", radar.unknown_bool_14BD && !radar.unknown_bool_14D9
			&& !radar.unknown_bool_14BC && scenario.PauseCount == 0);
		Check("start: the list and the state kept", Game::InGameMovies.Count == 1 && !aGone && radar.unknown_14AC == 3);

		// Running: no frame; the movie draws one (the whole radar again)
		// and wants the game paused: paused once.
		a->Draws = true;
		a->State = true;
		radar.unknown_rect_120C = RectangleStruct{};
		ShapeSpy::Runs().clear();
		radar.UpdateMovie();
		Check("running: no frame", ShapeSpy::Runs().empty());
		Check("running: a drawn frame redraws the radar", RectIs(radar.unknown_rect_120C, 600, 20, 168, 110));
		Check("running: paused", radar.unknown_bool_14BC && scenario.PauseCount == 1 && radar.unknown_bool_14BD);

		// The first movie played out with a second behind it: it leaves
		// the list and is deleted, MovieOn and the switch animation (state
		// 4, frame 0x19); not running; the pause it wanted is the one
		// there.
		Game::InGameMovies.Count = 2;
		a->Draws = false;
		a->Over = true;
		radar.unknown_rect_120C = RectangleStruct{};
		radar.UpdateMovie();
		Check("next: the first gone", aGone && Game::InGameMovies.Count == 1 && Game::InGameMovies.Items[0] == b);
		Check("next: no redraw without a frame", RectIs(radar.unknown_rect_120C, 0, 0, 0, 0));
		Check("next: the switch animation", radar.unknown_14AC == 4 && radar.unknown_14FC == 0x19);
		Check("next: not running, still paused", !radar.unknown_bool_14BD && radar.unknown_bool_14BC
			&& scenario.PauseCount == 1 && !radar.unknown_bool_14D9);

		// The last movie played out without a pause: state 5, the mode put
		// off (the one shown: nothing more), the audio let go, the normal
		// frame rate (the rules' 15), a redraw queued, the pause ended.
		radar.unknown_bool_14DA = false;
		b->Over = true;
		b->State = false;
		Game::AudioHeldForMovie = true;
		Detail::MinFrameRate = 20;
		radar.UpdateMovie();
		Check("done: the last gone", bGone && Game::InGameMovies.Count == 0);
		Check("done: state 5, the mode kept", radar.unknown_14AC == 5 && radar.unknown_14B0 == 3);
		Check("done: the audio let go, the frame rate", !Game::AudioHeldForMovie
			&& Detail::MinFrameRate == static_cast<unsigned>(RulesClass::Instance->DetailMinFrameRateNormal)
			&& Detail::MinFrameRate == 15);
		Check("done: queued, not running, the pause ended", radar.unknown_bool_14D9 && !radar.unknown_bool_14BD
			&& !radar.unknown_bool_14BC && scenario.PauseCount == 0);

		// No movie at all, the art set: the frame and the redraw, then
		// done again; the movie counts as running (nothing played out).
		radar.unknown_bool_14DA = true;
		radar.unknown_14AC = 3;
		radar.unknown_bool_14D9 = false;
		radar.unknown_rect_120C = RectangleStruct{};
		ShapeSpy::Runs().clear();
		radar.UpdateMovie();
		Check("none: the frame and the redraw", ShapeSpy::Runs().size() == 1
			&& RectIs(radar.unknown_rect_120C, 600, 20, 168, 110));
		Check("none: done", radar.unknown_14AC == 5 && radar.unknown_bool_14D9 && radar.unknown_bool_14BD
			&& scenario.PauseCount == 0);

		// An empty first entry counts as played out but stays listed: the
		// switch animation for the "next" one.
		listed[0] = nullptr;
		Game::InGameMovies.Count = 1;
		radar.unknown_14AC = 3;
		radar.unknown_14FC = 0;
		ShapeSpy::Runs().clear();
		radar.UpdateMovie();
		Check("empty entry: no frame (running)", ShapeSpy::Runs().empty());
		Check("empty entry: kept, the switch animation", Game::InGameMovies.Count == 1 && radar.unknown_14AC == 4
			&& radar.unknown_14FC == 0x19 && !radar.unknown_bool_14BD && !radar.unknown_bool_14D9);
	}

	radar.unknown_bool_14DA = false;
	radar.unknown_bool_14BD = false;
	radar.unknown_bool_14BC = false;
	radar.unknown_bool_14D9 = false;
	radar.unknown_rect_120C = RectangleStruct{};
	radar.unknown_14AC = 0;
	radar.unknown_14B0 = 0;
	radar.unknown_14B4 = 0;
	radar.unknown_14FC = 0;
	scenario.UserInputLocked = false;
	Game::AudioHeldForMovie = false;
	Detail::MinFrameRate = savedRate;
	Check("the sound pauses balanced", VoxClass::PauseCount == pausesBefore);
	RadarClass::AnimationShape = savedShape;
	OwnerDraw::RadarConvert = savedConvert;
	DSurface::Sidebar = savedSidebar;
	WWMouseClass::Instance = savedMouse;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
