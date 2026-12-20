// Three movie starters of movie/movie.h no caller in the executable
// reaches: Game::PlayMovie with five arguments (0x5BED20), the movie
// played on the hidden surface (0x5BF180) and the sidebar movie by name
// (0x5BF2B0). Expected values by hand from the disassembly:
// - 0x5BED20 pushes 1 and its three stack arguments in their places and
//   calls 0x5BED40 with ECX (the name) and EDX (the theme) as they came:
//   PlayMovie(name, theme, a, b, c, 1). setState1 1 makes the Bink player
//   not skippable (its +0x00), so Escape does not end a Bink movie; the
//   third argument (1) clears the hidden surface after the play, the fifth
//   (not 0) before it; the theme and the fourth (stretch, 1) reach the VQA
//   path.
// - 0x5BF180: a player made on the hidden surface (0x5C07D0 with
//   0x88730C, no rectangle); none: nothing. Then the hidden surface filled
//   with 0 (slot 6) and shown (0x4F4780, the mouse captured), the input
//   queue cleared (0x54F720), the audio held unless it is (0xABF35C; the
//   body of 0x5BF580 in line), the movie played through (slot 4), the
//   audio let go when held (0x5BF530's body), the queue cleared again and
//   the player deleted (slot 0 with 1). No mouse hiding, no sound format.
// - 0x5BF2B0: nothing outside a campaign (0xA8B238 not 0) or without a
//   player (0x5C07D0 with the sidebar surface, 0x887300); else the player
//   placed at the radar's corner (0x8809D8, 0x8809DC) less (3, 1) (slot
//   6), given 0x5BF360 for its subtitles (slot 8) and the flag (DL) at
//   +0x04, then added to the in-game movies (0xB45B58) in line: a full
//   list grows by its increment (slot 2) unless it is a fixed block
//   (+0x0D clear, capacity not 0) or the increment is not positive; then
//   nothing is added and the player is not freed.
// The movie files are in the test's own directory: a Bink file (one byte;
// the Bink shim's handlers stand for Bink: three frames, the shown frame
// from 1, a frame due at every other wait) and a VQA movie of 320 x 8
// (tests/w16m_vqafixture.h, three frames, real time). The surfaces, the
// mouse, Bink and the primary sound buffer note what they are asked in one
// list.
// VERIFIES 0x5BED20
// VERIFIES 0x5BF180
// VERIFIES 0x5BF2B0
#include "audio/audiocontroller.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "library/library.h"
#include "movie/binkmoviehandle.h"
#include "movie/binkplayer.h"
#include "movie/movie.h"
#include "movie/moviehandle.h"
#include "movie/moviesubtitles.h"
#include "movie/vqaclass.h"
#include "platform/bink.h"
#include "platform/dsound.h"
#include "platform/time.h"
#include "platform/windowops.h"
#include "radar/radarclass.h"
#include "runtime/tickclock.h"
#include "session/sessionclass.h"
#include "theme/themeclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include "w16m_vqafixture.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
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

using Names = std::vector<std::string>;

Names Order;

void Note(std::string const & what)
{
	Order.push_back(what);
}

bool Same(RectangleStruct const & r, int x, int y, int w, int h)
{
	return r.X == x && r.Y == y && r.Width == w && r.Height == h;
}

struct Copy
{
	RectangleStruct To;
	Surface * Source;
};

// A surface of two bytes a pixel that notes its fills (and whether the
// audio was held then) and its copies.
struct RecSurface : Surface
{
	RecSurface(char const * name, int width, int height)
		: Surface(width, height), Name(name), Pixels(static_cast<std::size_t>(width) * height * 2)
	{}
	void * Lock(int, int) override { return Pixels.data(); }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
	int GetPitch() const override { return Width * 2; }
	bool Fill(unsigned) override
	{
		Note("fill " + Name + (Game::AudioHeldForMovie ? " (held)" : ""));
		return true;
	}
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const *, bool, bool) override
	{
		Copies.push_back(Copy{*toRect, source});
		return true;
	}
	std::string Name;
	std::vector<char> Pixels;
	std::vector<Copy> Copies;
};

RecSurface TheHidden("hidden", 640, 400);
RecSurface TheAlternate("alternate", 640, 400);
RecSurface TheSidebar("sidebar", 168, 400);

// The primary surface: a DSurface (the Bink player reads its DirectDraw
// surface, none here) that notes the copies from the hidden surface.
struct RecPrimary : DSurface
{
	RecPrimary() : DSurface(static_cast<Platform::IDirectDrawSurface *>(nullptr)) {}
	void * Lock(int, int) override { return Pixels; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
	int GetPitch() const override { return 16; }
	bool Fill(unsigned) override { return true; }
	bool FillRectEx(RectangleStruct const &, RectangleStruct const &, unsigned) override { return true; }
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const *, bool, bool) override
	{
		if (source == &TheHidden) {
			Note("screen from hidden");
		}
		Copies.push_back(Copy{*toRect, source});
		return true;
	}
	char Pixels[64] = {};
	std::vector<Copy> Copies;
};

RecPrimary ThePrimary;

struct RecMouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override { Note("hide"); }
	void ShowCursor() override { Note("show"); }
};

RecMouse TheMouse;
InputManagerClass TheInput;

// The window: client area (0, 0, 800, 600), at (0, 0) on the screen.
int ClientRect(void *, LTRBStruct * rect)
{
	*rect = LTRBStruct{0, 0, 800, 600};
	return 1;
}

int ClientToScreen(void *, Point2D *)
{
	return 1;
}

// The primary sound buffer: 44,100 Hz is the movie's format ("format"),
// anything else the device's ("restore").
struct FakeSoundBuffer : Platform::IDirectSoundBuffer
{
	unsigned Release() override { return 0; }
	int GetStatus(unsigned * status) override
	{
		*status = 0;
		return 0;
	}
	int Play(unsigned, unsigned, unsigned) override { return 0; }
	int SetFormat(Platform::WaveFormatEx const * format) override
	{
		Note(format->SamplesPerSec == 0xAC44 ? "format" : "restore");
		return 0;
	}
	int SetVolume(int) override { return 0; }
	int SetPan(int) override { return 0; }
	int SetFrequency(unsigned) override { return 0; }
	int Stop() override { return 0; }
	int Restore() override { return 0; }
};

FakeSoundBuffer TheSoundBuffer;

// --- The Bink shim ----------------------------------------------------------------

struct BinkLog
{
	Platform::BinkMovie Movie{};
	int Opens = 0;
	std::string OpenedName;
	int Closes = 0;
	int Waits = 0;
	int Frames = 0;
	int EscapeAtFrame = 0; // Escape queued as this frame is decoded (0: never)
	std::vector<bool> HeldAtFrame;
	std::vector<MovieHandle *> PlayingAtFrame;
	std::vector<bool> BinkHandleAtFrame; // CurrentMovie a Bink handle then
};

BinkLog Bink;

void InstallBink()
{
	Bink = BinkLog{};
	Platform::BinkOpenHandler = [](void const * source, unsigned) -> Platform::BinkMovie * {
		++Bink.Opens;
		Bink.OpenedName = static_cast<char const *>(source);
		// 100 x 60, three frames (the shown one from 1), 30 a second.
		Bink.Movie = Platform::BinkMovie{100, 60, 3, 1, 0, 30, 1};
		return &Bink.Movie;
	};
	Platform::BinkCloseHandler = [](Platform::BinkMovie *) {
		++Bink.Closes;
		Note("close");
	};
	Platform::BinkGetErrorHandler = []() -> char const * { return ""; };
	Platform::BinkSetVolumeHandler = [](Platform::BinkMovie *, int) {};
	Platform::BinkDDSurfaceTypeHandler = [](void *) -> int { return 0; };
	Platform::BinkPauseHandler = [](Platform::BinkMovie *, int) -> int { return 0; };
	Platform::BinkNextFrameHandler = [](Platform::BinkMovie * movie) { ++movie->FrameNum; };
	Platform::BinkCopyToBufferHandler = [](Platform::BinkMovie *, void *, int, unsigned, unsigned, unsigned,
		unsigned) -> int { return 0; };
	Platform::BinkDoFrameHandler = [](Platform::BinkMovie *) -> int {
		++Bink.Frames;
		Note("frame");
		Bink.HeldAtFrame.push_back(Game::AudioHeldForMovie);
		Bink.PlayingAtFrame.push_back(Game::CurrentMovie);
		Bink.BinkHandleAtFrame.push_back(dynamic_cast<BinkMovieHandle *>(Game::CurrentMovie) != nullptr);
		if (Bink.Frames == Bink.EscapeAtFrame) {
			InputManagerClass::Instance->Put(0x81B);
		}
		return 0;
	};
	// A frame is due at every other wait: one frame each time the player
	// draws.
	Platform::BinkWaitHandler = [](Platform::BinkMovie *) -> int { return (Bink.Waits++ & 1) != 0 ? 1 : 0; };
}

void RemoveBink()
{
	Platform::BinkOpenHandler = nullptr;
	Platform::BinkCloseHandler = nullptr;
	Platform::BinkGetErrorHandler = nullptr;
	Platform::BinkSetVolumeHandler = nullptr;
	Platform::BinkDDSurfaceTypeHandler = nullptr;
	Platform::BinkPauseHandler = nullptr;
	Platform::BinkNextFrameHandler = nullptr;
	Platform::BinkCopyToBufferHandler = nullptr;
	Platform::BinkDoFrameHandler = nullptr;
	Platform::BinkWaitHandler = nullptr;
}

// --- Everything the movie code reads that other code owns --------------------------

struct Scope
{
	Scope()
	{
		VQAClass::ClearOptions();
		WWMouseClass::Instance = &TheMouse;
		InputManagerClass::Instance = &TheInput;
		Game::CurrentVQA = nullptr;
		Game::CurrentMovie = nullptr;
		Game::AudioHeldForMovie = false;
		SessionClass::Instance.GameMode = 0;
		DSurface::Primary = &ThePrimary;
		DSurface::Alternate = &TheAlternate;
		DSurface::Hidden = &TheHidden;
		DSurface::Sidebar = &TheSidebar;
		DSurface::IsFocused = true;
		DSurface::WindowBounds = RectangleStruct{0, 0, 800, 600};
		Unsorted::TacticalActive = false;
		Game::CanStretchBlit = false;
		Game::hWnd = nullptr;
		GameOptionsClass::Instance.VoiceVolume = 0.5f;
		GameOptionsClass::Instance.StretchMovies = false;
		Platform::ClientRectHandler = &ClientRect;
		Platform::ClientToScreenHandler = &ClientToScreen;
		Platform::PrimaryBuffer = &TheSoundBuffer;
		Audio::Device = nullptr;
		InstallBink();
		Order.clear();
	}
	~Scope()
	{
		std::memcpy(VQAClass::Options, SavedOptions, sizeof(SavedOptions));
		WWMouseClass::Instance = SavedMouse;
		InputManagerClass::Instance = SavedInput;
		Game::CurrentVQA = nullptr;
		Game::CurrentMovie = nullptr;
		SessionClass::Instance.GameMode = SavedMode;
		DSurface::Primary = SavedPrimary;
		DSurface::Alternate = SavedAlternate;
		DSurface::Hidden = SavedHidden;
		DSurface::Sidebar = SavedSidebar;
		DSurface::IsFocused = SavedFocus;
		DSurface::WindowBounds = SavedWindow;
		Unsorted::TacticalActive = SavedActive;
		Game::CanStretchBlit = false;
		Game::hWnd = SavedWnd;
		GameOptionsClass::Instance.VoiceVolume = SavedVoice;
		GameOptionsClass::Instance.StretchMovies = SavedStretch;
		Platform::ClientRectHandler = nullptr;
		Platform::ClientToScreenHandler = nullptr;
		Platform::PrimaryBuffer = nullptr;
		Audio::Device = SavedDevice;
		RadarClass::Instance.unknown_11F0 = SavedRadarX;
		RadarClass::Instance.unknown_11F4 = SavedRadarY;
		RemoveBink();
	}
	unsigned char SavedOptions[3] = {VQAClass::Options[0], VQAClass::Options[1], VQAClass::Options[2]};
	WWMouseClass * SavedMouse = WWMouseClass::Instance;
	InputManagerClass * SavedInput = InputManagerClass::Instance;
	int SavedMode = SessionClass::Instance.GameMode;
	Surface * SavedPrimary = DSurface::Primary;
	Surface * SavedAlternate = DSurface::Alternate;
	Surface * SavedHidden = DSurface::Hidden;
	Surface * SavedSidebar = DSurface::Sidebar;
	bool SavedFocus = DSurface::IsFocused;
	RectangleStruct SavedWindow = DSurface::WindowBounds;
	bool SavedActive = Unsorted::TacticalActive;
	void * SavedWnd = Game::hWnd;
	float SavedVoice = GameOptionsClass::Instance.VoiceVolume;
	bool SavedStretch = GameOptionsClass::Instance.StretchMovies;
	AudioDeviceTag * SavedDevice = Audio::Device;
	int SavedRadarX = RadarClass::Instance.unknown_11F0;
	int SavedRadarY = RadarClass::Instance.unknown_11F4;
};

char const BinkName[] = "w27b25bink.BIK";
char const VQAName[] = "w27b25wide.VQA";

// --- 0x5BED20 ---------------------------------------------------------------------

void TestPlayMovie()
{
	Scope scope;
	unsigned char const redraws = MapClass::Instance.Redraws;
	// No file: nothing.
	Game::PlayMovie("w27b25none", 7, 1, 1, 1);
	Check("play: no file", Order.empty() && Bink.Opens == 0);

	// The Bink movie, Escape queued with the first frame: not skippable
	// (setState1 1), both frames shown. The third argument 1: the hidden
	// surface cleared and shown after the play; the fifth 0: not before.
	Bink.EscapeAtFrame = 1;
	Game::PlayMovie("w27b25bink", 7, 1, 0, 0);
	Check("play: the name", Bink.Opens == 1 && Bink.OpenedName == BinkName);
	Check("play: not skippable, cleared after", Order == Names{"hide", "format", "frame", "frame", "fill hidden",
		"screen from hidden", "show", "close"});
	Check("play: the sidebar redrawn", MapClass::Instance.Redraws == static_cast<unsigned char>(redraws + 1));
	// The same call with setState1 0: Escape ends the movie after the
	// first frame.
	InstallBink();
	Bink.EscapeAtFrame = 1;
	Order.clear();
	Game::PlayMovie("w27b25bink", 7, 1, 0, 0, 0);
	Check("play: setState1 0, skipped", Order == Names{"hide", "format", "frame", "fill hidden", "screen from hidden",
		"show", "close"});
	// And with setState1 1 the six-argument call is the five-argument one.
	InstallBink();
	Bink.EscapeAtFrame = 1;
	Order.clear();
	Game::PlayMovie("w27b25bink", 7, 1, 0, 0, 1);
	Check("play: setState1 1, the same", Order == Names{"hide", "format", "frame", "frame", "fill hidden",
		"screen from hidden", "show", "close"});
	// The fifth argument not 0, the third not 1: cleared before only.
	InstallBink();
	Bink.EscapeAtFrame = 1;
	Order.clear();
	Game::PlayMovie("w27b25bink", -1, 0, 0, 1);
	Check("play: cleared before", Order == Names{"hide", "fill hidden", "screen from hidden", "format", "frame",
		"frame", "show", "close"});
	Check("play: the audio held for the frames only", Bink.HeldAtFrame == std::vector<bool>{true, true}
		&& !Game::AudioHeldForMovie);

	// The VQA movie (320 x 8, so not too small: only both sides short
	// drops it) with a sound device: the theme queued (ThemeClass::Queue
	// needs the device, music files and the music on), and the fourth
	// argument 1 with stretching allowed and possible: 800 / 320 = 2.5,
	// 8 x 2.5 = 20 down, (600 - 20) / 2 = 290 from the top. Each frame
	// goes to the screen there (FlipFrame, from the hidden surface).
	static AudioDeviceTag device;
	device.Channels.InitHead();
	device.Format.SampleRate = 22050;
	device.Format.NumChannels = 2;
	device.Format.BytesPerSample = 2;
	Audio::Device = &device;
	VQAClass::SetOption(3); // one frame buffer: the movie has three frames
	bool const savedScores = ThemeClass::ScoresPresent;
	bool const savedMusicOff = ThemeClass::MusicOff;
	ThemeClass::ScoresPresent = true;
	ThemeClass::MusicOff = false;
	ThemeClass::Instance.QueuedTheme = 0;
	ThemeClass::Instance.LastTheme = 0;
	AudioStream * const savedStream = ThemeClass::Instance.Stream;
	ThemeClass::Instance.Stream = nullptr;
	unsigned const savedBase = TickClock::Base;
	TickClock::Base = Platform_TimeGetTime() - 1000u;
	Game::CanStretchBlit = true;
	GameOptionsClass::Instance.StretchMovies = true;
	ThePrimary.Copies.clear();
	Order.clear();
	Game::PlayMovie("w27b25wide", 7, 0, 1, 0);
	Check("play: VQA, the theme queued", ThemeClass::Instance.QueuedTheme == 7);
	int stretched = 0;
	for (Copy const & copy : ThePrimary.Copies) {
		stretched += copy.Source == &TheHidden && Same(copy.To, 0, 290, 800, 20) ? 1 : 0;
	}
	Check("play: VQA, stretched", stretched == 3 && ThePrimary.Copies.size() == 3);
	Check("play: VQA, the sound around it, no clearing", !Order.empty() && Order.front() == "hide"
		&& Order[1] == "format" && Order.back() == "show" && Order[Order.size() - 2] == "restore");
	// No theme (-1): nothing queued; the fourth argument 2: not stretched,
	// centred on the alternate surface ((640 - 320) / 2, (400 - 8) / 2).
	ThemeClass::Instance.QueuedTheme = 0;
	ThePrimary.Copies.clear();
	Game::PlayMovie("w27b25wide", -1, 0, 2, 0);
	int centred = 0;
	for (Copy const & copy : ThePrimary.Copies) {
		centred += copy.Source == &TheHidden && Same(copy.To, 160, 196, 320, 8) ? 1 : 0;
	}
	Check("play: VQA, no theme, centred", ThemeClass::Instance.QueuedTheme == 0 && centred == 3
		&& ThePrimary.Copies.size() == 3);
	TickClock::Base = savedBase;
	ThemeClass::Instance.Stream = savedStream;
	ThemeClass::ScoresPresent = savedScores;
	ThemeClass::MusicOff = savedMusicOff;
}

// --- 0x5BF180 ---------------------------------------------------------------------

void TestPlayInHidden()
{
	Scope scope;
	Game::PlayMovieInHidden("w27b25none");
	Check("hidden: no file, nothing", Order.empty() && Bink.Opens == 0);
	// Escape queued before: the queue is cleared, so both frames show.
	TheInput.Put(0x81B);
	TheHidden.Copies.clear();
	ThePrimary.Copies.clear();
	Game::PlayMovieInHidden("w27b25bink");
	Check("hidden: the name", Bink.Opens == 1 && Bink.OpenedName == BinkName);
	// The hidden surface cleared (the audio not held yet) and shown; each
	// frame drawn on the hidden surface and shown; the player deleted
	// last. No mouse hiding, no sound format.
	Check("hidden: the order", Order == Names{"fill hidden", "screen from hidden", "frame", "screen from hidden",
		"frame", "screen from hidden", "close"});
	Check("hidden: held while it plays, then let go", Bink.HeldAtFrame == std::vector<bool>{true, true}
		&& !Game::AudioHeldForMovie);
	Check("hidden: the handle playing meanwhile", Bink.PlayingAtFrame.size() == 2
		&& Bink.BinkHandleAtFrame == std::vector<bool>{true, true}
		&& Bink.PlayingAtFrame[1] == Bink.PlayingAtFrame[0] && Game::CurrentMovie == nullptr);
	// The player on the hidden surface, its frames at the movie's own
	// corner (0, 0) there: shown at (0, 0), 100 x 60.
	Check("hidden: drawn at the hidden surface's corner", ThePrimary.Copies.size() == 3
		&& Same(ThePrimary.Copies[1].To, 0, 0, 100, 60) && ThePrimary.Copies[1].Source == &TheHidden);
	Check("hidden: the queue empty after", TheInput.Check() == 0);
	// The audio already held: not held again, still let go after.
	InstallBink();
	Game::AudioHeldForMovie = true;
	Order.clear();
	Game::PlayMovieInHidden("w27b25bink");
	Check("hidden: held already", Order == Names{"fill hidden (held)", "screen from hidden", "frame",
		"screen from hidden", "frame", "screen from hidden", "close"} && !Game::AudioHeldForMovie);
}

// --- 0x5BF2B0 ---------------------------------------------------------------------

BinkPlayer * PlayerOf(MovieHandle * movie)
{
	return static_cast<BinkPlayer *>(movie->Player);
}

void TestSidebar()
{
	Scope scope;
	DynamicVectorClass<MovieHandle *> & list = Game::InGameMovies;
	Check("sidebar: no movies yet", list.Count == 0 && list.Capacity == 0);
	RadarClass::Instance.unknown_11F0 = 50;
	RadarClass::Instance.unknown_11F4 = 30;
	// Not a campaign, or no file: nothing.
	SessionClass::Instance.GameMode = 3;
	Game::PlayMovieInSidebar("w27b25bink", true);
	SessionClass::Instance.GameMode = 0;
	Game::PlayMovieInSidebar("w27b25none", true);
	Check("sidebar: nothing", list.Count == 0 && Bink.Opens == 0);
	// The Bink movie on the sidebar surface at (50 - 3, 30 - 1), its
	// subtitles' lines for the message list, the flag kept; the list grown
	// by its increment (10).
	Game::PlayMovieInSidebar("w27b25bink", true);
	Check("sidebar: listed", list.Count == 1 && list.Capacity == 10 && list.IsAllocated && Bink.Opens == 1
		&& Bink.OpenedName == BinkName);
	if (list.Count == 1) {
		MovieHandle * const movie = list.Items[0];
		BinkPlayer * const player = PlayerOf(movie);
		Check("sidebar: on the sidebar surface, placed", dynamic_cast<BinkMovieHandle *>(movie) != nullptr
			&& player->Target == &TheSidebar && Same(player->Area, 47, 29, 100, 60));
		Check("sidebar: the line callback", player->Subtitles != nullptr
			&& player->Subtitles->Callback == &Game::ShowSubtitleLine);
		Check("sidebar: the flag", movie->State);
	}
	// The flag clear; the radar's corner elsewhere (130, 2): 127 across
	// leaves 168 - 127 = 41 of the sidebar.
	RadarClass::Instance.unknown_11F0 = 130;
	RadarClass::Instance.unknown_11F4 = 2;
	Game::PlayMovieInSidebar("w27b25bink", false);
	Check("sidebar: a second, the flag clear", list.Count == 2 && !list.Items[1]->State
		&& Same(PlayerOf(list.Items[1])->Area, 127, 1, 41, 60));
	Check("sidebar: nothing played or freed", Bink.Frames == 0 && Bink.Closes == 0);

	// A full list it cannot grow: a fixed block (not allocated, capacity
	// not 0), or no increment. Nothing added; the player is not freed.
	MovieHandle * const savedItems[2] = {list.Items[0], list.Items[1]};
	MovieHandle * * const savedBlock = list.Items;
	int const savedCapacity = list.Capacity;
	MovieHandle * fixed[2] = {savedItems[0], savedItems[1]};
	list.Items = fixed;
	list.Capacity = 2;
	list.IsAllocated = false;
	Game::PlayMovieInSidebar("w27b25bink", false);
	Check("sidebar: a fixed full block, nothing added", list.Count == 2 && list.Capacity == 2 && list.Items == fixed
		&& Bink.Opens == 3 && Bink.Closes == 0);
	list.IsAllocated = true;
	int const savedIncrement = list.CapacityIncrement;
	list.CapacityIncrement = 0;
	Game::PlayMovieInSidebar("w27b25bink", false);
	Check("sidebar: no increment, nothing added", list.Count == 2 && list.Capacity == 2 && list.Items == fixed
		&& Bink.Opens == 4 && Bink.Closes == 0);
	list.CapacityIncrement = savedIncrement;
	list.Items = savedBlock;
	list.Capacity = savedCapacity;

	for (int i = 0; i < list.Count; ++i) {
		delete list.Items[i]; // the handle deletes its player
	}
	list.Clear();
	Check("sidebar: the players closed", Bink.Closes == 2);

	// By index (trigger actions 100 and 117): only in a campaign; LIBRARY
	// Delta6 (Phobos 0.5's fix): in any game mode.
	DynamicVectorClass<char const *> & names = MovieInfo::Array;
	int const savedNames = names.Count;
	names.AddItem("w27b25bink");
	int const index = names.Count - 1;
	SessionClass::Instance.GameMode = 3;
	Game::PlayMovieInSidebar(index, true);
	Check("sidebar by index: not a campaign, nothing", list.Count == 0);
	Library::Select(Library::Id::Delta6);
	Game::PlayMovieInSidebar(index, true);
	Library::Clear();
	Check("sidebar by index, delta6: a skirmish, listed", list.Count == 1 && list.Items[0]->State);
	SessionClass::Instance.GameMode = 0;
	Game::PlayMovieInSidebar(index, false);
	Check("sidebar by index: a campaign, listed", list.Count == 2 && !list.Items[1]->State);
	for (int i = 0; i < list.Count; ++i) {
		delete list.Items[i];
	}
	list.Clear();
	names.Count = savedNames;
}

void WriteByte(char const * name)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file == nullptr) {
		std::printf("FAIL cannot write %s\n", name);
		++failures;
		return;
	}
	std::fputc('x', file);
	std::fclose(file);
}

} // namespace

int main()
{
	mkdir("w27b25_movieplay.d", 0755);
	if (chdir("w27b25_movieplay.d") != 0) {
		std::printf("FAIL the test's directory\n");
		return 1;
	}
	WriteByte(BinkName);
	if (!W16m::WriteMovie(VQAName, W16m::Blank(320, 8, 3).Build())) {
		std::printf("FAIL cannot write %s\n", VQAName);
		return 1;
	}
	TestPlayMovie();
	TestPlayInHidden();
	TestSidebar();
	std::remove(BinkName);
	std::remove(VQAName);
	if (chdir("..") != 0) {
		std::printf("FAIL back from the test's directory\n");
		++failures;
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
