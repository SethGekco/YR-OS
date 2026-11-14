// The VQA movie player (movie/vqaplayer.h), the two movie handles
// (movie/vqmoviehandle.h, movie/binkmoviehandle.h), the handle maker
// OwnerDraw::InitMovieHandle and the full-screen and sidebar movie starters
// of movie/movie.h, wave 15b, middle range. The VQA library's open, close,
// play and seek and the VQA movie's play and next frame are pending seams
// whose handlers record what they get (in Order, with the mouse's hides and
// shows and the surfaces' fills); the Bink shim's handlers stand for Bink.
// The subtitles are real (wave 16v; no subtitles file: no lines) and the
// sound format goes to a fake DirectSound primary buffer (platform/
// dsound.h) that records it. Movie files are empty files in the
// working directory (removed at the end). Expected values by hand from the
// disassembly (the centring and clipping sums in the comments); the
// stretched height by a small Python model of the chopped x87 sums
// (fractions, each step cut toward zero to 53 bits).
#include "audio/audiocontroller.h"
#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "movie/binkmoviehandle.h"
#include "movie/binkplayer.h"
#include "movie/movie.h"
#include "movie/moviesubtitles.h"
#include "movie/moviehandle.h"
#include "movie/vqaclass.h"
#include "movie/vqalibrary.h"
#include "movie/vqaplayer.h"
#include "movie/vqmoviehandle.h"
#include "platform/bink.h"
#include "platform/dsound.h"
#include "platform/windowops.h"
#include "radar/radarclass.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <cstring>
#include <deque>
#include <new>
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

using Names = std::vector<std::string>;

// What was asked, in order.
Names Order;

bool Same(RectangleStruct const & r, int x, int y, int w, int h)
{
	return r.X == x && r.Y == y && r.Width == w && r.Height == h;
}

// --- Surfaces and the mouse ----------------------------------------------------

struct Blit
{
	RectangleStruct To;
	Surface * Source;
	RectangleStruct From;
	bool A;
	bool B;
};

// A surface of the size given, two bytes a pixel, that records its locks,
// copies and fills.
struct RecSurface : Surface
{
	RecSurface(char const * name, int width, int height) : Surface(width, height), Name(name) {}
	void * Lock(int x, int y) override
	{
		(void)x;
		(void)y;
		++Locks;
		return Pixels;
	}
	bool Unlock() override
	{
		++Unlocks;
		return true;
	}
	int GetBytesPerPixel() const override { return 2; }
	int GetPitch() const override { return Width * 2; }
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool a,
		bool b) override
	{
		Blits.push_back(Blit{*toRect, source, *fromRect, a, b});
		return true;
	}
	bool Fill(unsigned color) override
	{
		Fills.push_back(color);
		Order.push_back(std::string("fill ") + Name);
		return true;
	}
	bool FillRect(RectangleStruct const &, unsigned) override
	{
		++FillRects;
		return true;
	}
	std::string Name;
	char Pixels[16] = {};
	int Locks = 0;
	int Unlocks = 0;
	int FillRects = 0;
	std::vector<Blit> Blits;
	std::vector<unsigned> Fills;
};

struct RecMouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override { Order.push_back("hide"); }
	void ShowCursor() override { Order.push_back("show"); }
};

// --- The seams ------------------------------------------------------------------

struct PlayCall
{
	VQAClass * Movie;
	int End;
	bool CannotSkip;
	void * CurrentVQA;
	MovieHandle * CurrentMovie;
	RectangleStruct Area;
	VQAClass::FrameCallback OnFrame;
};

struct SeamLog
{
	bool Accept = true;
	Names Opened;
	int OpenedVolume = 0;
	// VQAClass::Play's answers in turn (0 once they run out).
	std::deque<int> PlayAnswers;
	std::vector<PlayCall> Plays;
	std::vector<void *> AdvancedWith;
	char DoneAnswer = 0;
	bool AdvanceAnswer = true;
	std::vector<VQAHandle *> Closes;
	std::vector<int> Seeks;
	std::vector<int> LibraryPlays;
	std::vector<int> Format;
	bool HeldDuringFormat = false;
	int Restores = 0;
};

SeamLog Log;

// The movie the library opens: 200 x 100, 50 frames.
VQAHandle TheHandle;

struct Seams
{
	Seams()
	{
		Log = SeamLog{};
		TheHandle = VQAHandle{};
		TheHandle.Width = 200;
		TheHandle.Height = 100;
		TheHandle.Frames = 50;
		TheHandle.HeaderFrames = 50;
		Order.clear();
	}
	Pending::Handler Open{0x7C2590, [](char const * name, VQAConfig * config, VQAHandle ** handle) -> int {
		Log.Opened.push_back(name);
		Log.OpenedVolume = config->Volume;
		Order.push_back("open");
		if (!Log.Accept) {
			return 0;
		}
		*handle = &TheHandle;
		return -1;
	}};
	Pending::Handler Close{0x7C2C60, [](VQAHandle * handle) {
		Log.Closes.push_back(handle);
		Order.push_back("close");
	}};
	Pending::Handler Seek{0x7C30D0, [](VQAHandle *, int frame, int) -> int {
		Log.Seeks.push_back(frame);
		return 0;
	}};
	Pending::Handler LibraryPlay{0x7C2D00, [](VQAHandle *, int mode, int) -> int {
		Log.LibraryPlays.push_back(mode);
		return 0;
	}};
	Pending::Handler Play{0x759940, [](VQAClass * movie, int end, bool cannotSkip) -> int {
		auto const * const player = static_cast<VQAPlayer const *>(Game::CurrentVQA);
		Log.Plays.push_back(PlayCall{movie, end, cannotSkip, Game::CurrentVQA, Game::CurrentMovie,
			player != nullptr ? player->Area : RectangleStruct{-1, -1, -1, -1}, movie->OnFrame});
		Order.push_back("play");
		if (Log.PlayAnswers.empty()) {
			return 0;
		}
		int const answer = Log.PlayAnswers.front();
		Log.PlayAnswers.pop_front();
		return answer;
	}};
	Pending::Handler Advance{0x759C30, [](VQAClass *, char * done) -> bool {
		Log.AdvancedWith.push_back(Game::CurrentVQA);
		*done = Log.DoneAnswer;
		return Log.AdvanceAnswer;
	}};
};

// The primary buffer (Audio::SetPrimaryFormat 0x40A7C0 and
// RestorePrimaryFormat 0x40A850 set its format): 44,100 Hz is the movie's
// format ("format"), anything else the device's own ("restore").
struct FakePrimary : Platform::IDirectSoundBuffer
{
	unsigned Release() override { return 0; }
	int GetStatus(unsigned * status) override
	{
		*status = 0;
		return 0;
	}
	int Play(unsigned, unsigned, unsigned flags) override
	{
		Plays.push_back(flags);
		return 0;
	}
	int SetFormat(Platform::WaveFormatEx const * format) override
	{
		if (format->SamplesPerSec == 0xAC44) {
			Log.Format = {static_cast<int>(format->SamplesPerSec), format->BitsPerSample, format->Channels};
			Log.HeldDuringFormat = Game::AudioHeldForMovie;
			Order.push_back("format");
		} else {
			++Log.Restores;
			Restored = *format;
			Order.push_back("restore");
		}
		return 0;
	}
	int SetVolume(int) override { return 0; }
	int SetPan(int) override { return 0; }
	int SetFrequency(unsigned) override { return 0; }
	int Stop() override
	{
		++Stops;
		return 0;
	}
	int Restore() override { return 0; }
	std::vector<unsigned> Plays;
	int Stops = 0;
	Platform::WaveFormatEx Restored;
};

// The line callback the subtitles are given.
void LineCallback(SubTitle const *) {}

// --- The Bink shim ----------------------------------------------------------------

struct Copy
{
	unsigned X;
	unsigned Y;
	unsigned Flags;
};

struct BinkLog
{
	Platform::BinkMovie Movie{};
	bool OpenAnswers = true;
	int Opens = 0;
	std::string OpenedName;
	int Closes = 0;
	std::vector<MovieHandle *> ErrorsDuring;
	std::vector<int> Pauses;
	std::vector<unsigned> Gotos;
	std::deque<int> Waits;
	int WaitCalls = 0;
	int DoFrames = 0;
	std::vector<Copy> Copies;
};

BinkLog Bink;

void InstallBink()
{
	Bink = BinkLog{};
	// 100 x 60, 3 frames, at frame 1, 30 a second.
	Bink.Movie = Platform::BinkMovie{100, 60, 3, 1, 0, 30, 1};
	Platform::BinkOpenHandler = [](void const * source, unsigned) -> Platform::BinkMovie * {
		++Bink.Opens;
		Bink.OpenedName = static_cast<char const *>(source);
		return Bink.OpenAnswers ? &Bink.Movie : nullptr;
	};
	Platform::BinkCloseHandler = [](Platform::BinkMovie *) { ++Bink.Closes; };
	Platform::BinkGetErrorHandler = []() -> char const * {
		Bink.ErrorsDuring.push_back(Game::CurrentMovie);
		return "none";
	};
	Platform::BinkSetVolumeHandler = [](Platform::BinkMovie *, int) {};
	Platform::BinkDDSurfaceTypeHandler = [](void *) -> int { return 10; };
	Platform::BinkGotoHandler = [](Platform::BinkMovie *, unsigned frame, int flags) {
		Bink.Gotos.push_back(frame);
		Bink.Gotos.push_back(static_cast<unsigned>(flags));
	};
	Platform::BinkPauseHandler = [](Platform::BinkMovie *, int pause) -> int {
		Bink.Pauses.push_back(pause);
		return pause;
	};
	Platform::BinkNextFrameHandler = [](Platform::BinkMovie * movie) { ++movie->FrameNum; };
	Platform::BinkCopyToBufferHandler = [](Platform::BinkMovie *, void *, int, unsigned, unsigned x, unsigned y,
											unsigned flags) -> int {
		Bink.Copies.push_back(Copy{x, y, flags});
		return 0;
	};
	Platform::BinkDoFrameHandler = [](Platform::BinkMovie *) -> int {
		++Bink.DoFrames;
		return 0;
	};
	Platform::BinkWaitHandler = [](Platform::BinkMovie *) -> int {
		++Bink.WaitCalls;
		if (Bink.Waits.empty()) {
			return 1;
		}
		int const answer = Bink.Waits.front();
		Bink.Waits.pop_front();
		return answer;
	};
}

void RemoveBink()
{
	Platform::BinkOpenHandler = nullptr;
	Platform::BinkCloseHandler = nullptr;
	Platform::BinkGetErrorHandler = nullptr;
	Platform::BinkSetVolumeHandler = nullptr;
	Platform::BinkDDSurfaceTypeHandler = nullptr;
	Platform::BinkGotoHandler = nullptr;
	Platform::BinkPauseHandler = nullptr;
	Platform::BinkNextFrameHandler = nullptr;
	Platform::BinkCopyToBufferHandler = nullptr;
	Platform::BinkDoFrameHandler = nullptr;
	Platform::BinkWaitHandler = nullptr;
}

// --- Everything the movie code reads that other code owns -------------------------

RecMouse TheMouse;
InputManagerClass TheInput;
RecSurface ThePrimary("primary", 800, 600);
RecSurface TheAlternate("alternate", 640, 400);
RecSurface TheHidden("hidden", 640, 400);
RecSurface TheSidebar("sidebar", 168, 400);

struct Scope
{
	Scope()
	{
		std::memcpy(SavedOptions, VQAClass::Options, sizeof(SavedOptions));
		VQAClass::ClearOptions();
		WWMouseClass::Instance = &TheMouse;
		InputManagerClass::Instance = &TheInput;
		Game::CurrentVQA = nullptr;
		Game::CurrentMovie = nullptr;
		SessionClass::Instance.GameMode = 0;
		for (RecSurface * surface : {&ThePrimary, &TheAlternate, &TheHidden, &TheSidebar}) {
			surface->Blits.clear();
			surface->Fills.clear();
			surface->Locks = 0;
			surface->Unlocks = 0;
		}
		DSurface::Primary = &ThePrimary;
		DSurface::Alternate = &TheAlternate;
		DSurface::Hidden = &TheHidden;
		DSurface::Sidebar = &TheSidebar;
		DSurface::IsFocused = true;
		Audio::Device = nullptr;
		Drawing::ColorMode = 2;
		VQAPlayer::UnknownABF3FC = 0;
		Game::CanStretchBlit = false;
		Game::hWnd = nullptr;
		GameOptionsClass::Instance.VoiceVolume = 0.5f;
		GameOptionsClass::Instance.StretchMovies = false;
		Platform::ClientRectHandler = nullptr;
		Platform::ClientToScreenHandler = nullptr;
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
		Audio::Device = SavedDevice;
		Drawing::ColorMode = SavedColorMode;
		VQAPlayer::UnknownABF3FC = 0;
		Game::CanStretchBlit = false;
		Game::hWnd = SavedWnd;
		GameOptionsClass::Instance.VoiceVolume = SavedVoice;
		GameOptionsClass::Instance.StretchMovies = SavedStretch;
		MapClass::Instance.Redraws = SavedRedraws;
		MapClass::Instance.RedrawBitfield = SavedBitfield;
		RadarClass::Instance.unknown_11F0 = SavedRadarX;
		RadarClass::Instance.unknown_11F4 = SavedRadarY;
		Platform::ClientRectHandler = nullptr;
		Platform::ClientToScreenHandler = nullptr;
		RemoveBink();
	}
	unsigned char SavedOptions[3];
	WWMouseClass * SavedMouse = WWMouseClass::Instance;
	InputManagerClass * SavedInput = InputManagerClass::Instance;
	int SavedMode = SessionClass::Instance.GameMode;
	Surface * SavedPrimary = DSurface::Primary;
	Surface * SavedAlternate = DSurface::Alternate;
	Surface * SavedHidden = DSurface::Hidden;
	Surface * SavedSidebar = DSurface::Sidebar;
	bool SavedFocus = DSurface::IsFocused;
	RectangleStruct SavedWindow = DSurface::WindowBounds;
	AudioDeviceTag * SavedDevice = Audio::Device;
	int SavedColorMode = Drawing::ColorMode;
	void * SavedWnd = Game::hWnd;
	float SavedVoice = GameOptionsClass::Instance.VoiceVolume;
	bool SavedStretch = GameOptionsClass::Instance.StretchMovies;
	unsigned char SavedRedraws = MapClass::Instance.Redraws;
	int SavedBitfield = MapClass::Instance.RedrawBitfield;
	int SavedRadarX = RadarClass::Instance.unknown_11F0;
	int SavedRadarY = RadarClass::Instance.unknown_11F4;
};

// The movie files: a VQA movie and a Bink one.
char const ClipName[] = "w15mclip.VQA";
char const SideName[] = "w15mside.BIK";

void WriteFile(char const * name)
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

// --- 0x5BFAA0, 0x5C01F0, 0x5BFF00 ---------------------------------------------------

void TestCreate()
{
	Scope scope;
	Seams seams;
	RecSurface surface("target", 640, 400);
	RectangleStruct const none{0, 0, 0, 0};
	Check("create: no file", VQAPlayer::Create("w15mnone.vqa", &surface, none, none, 0xFF, 0) == nullptr
		&& Log.Opened.empty());
	// The library refuses: null (the player and its movie deleted).
	Log.Accept = false;
	Check("create: refused", VQAPlayer::Create(ClipName, &surface, none, none, 0xFF, 0) == nullptr
		&& Log.Opened == Names{ClipName});
	Check("create: no sound device, option 3", VQAClass::Option(3));

	// Accepted: the whole picture centred on the surface, (640 - 200) / 2 =
	// 220 across and (400 - 100) / 2 = 150 down.
	Log.Accept = true;
	TheHandle.ColorMode = 4;
	VQAPlayer * const player = VQAPlayer::Create(ClipName, &surface, none, none, 0x80, 1);
	Check("create: made", player != nullptr);
	if (player == nullptr) {
		return;
	}
	VQAClass * const movie = player->Movie;
	Check("create: the movie opened", movie->Handle == &TheHandle && movie->IsOpen && Log.OpenedVolume == 0x80
		&& movie->Flags == 0 && movie->Config.StreamHandler == &VQAClass::FileStream);
	Check("create: the callbacks", movie->Lock == &VQAPlayer::LockTarget && movie->Unlock == &VQAPlayer::UnlockTarget
		&& movie->OnFrame == &VQAPlayer::FlipFrame);
	Check("create: source and area", Same(player->Source, 0, 0, 200, 100) && Same(player->Area, 220, 150, 200, 100));
	Check("create: 16-bit, the display's pixel format", movie->PixelFormat == 2);
	// The pitch 1280 over two bytes: 640 across, 400 down, at (0, 0).
	Check("create: the draw buffer", movie->DrawWidth == 640 && movie->DrawHeight == 400 && TheHandle.DrawWidth == 640
		&& TheHandle.DrawHeight == 400 && TheHandle.DrawX == 0 && TheHandle.DrawY == 0);
	// No subtitles file: subtitles without lines.
	Check("create: the subtitles", player->Subtitles != nullptr && player->Subtitles->Lines == nullptr
		&& movie->Subtitles == player->Subtitles);
	Check("create: the rest", player->Target == &surface && player->Opened && player->Unknown04 == -1
		&& player->LoopCount == 1 && player->Mode == 0 && player->Marker == 0);
	// The destructor: the movie closed, the subtitles freed.
	delete player;
	Check("unmake: closed", Log.Closes == std::vector<VQAHandle *>{&TheHandle});

	// From an archive (option 0), flag 2 (the int at 0xABF3FC), with a
	// sound device (option 3 stays clear); the source cut to the picture,
	// (50, 20, 300, 300) to (50, 20, 150, 80); the surface cut to the area
	// (600, -10, 100, 100): from x 600, 640 - 600 = 40 across, from y 0,
	// -10 + 100 = 90 down.
	VQAClass::ClearOptions();
	VQAClass::SetOption(0);
	VQAPlayer::UnknownABF3FC = 1;
	static int device;
	Audio::Device = reinterpret_cast<AudioDeviceTag *>(&device);
	TheHandle.ColorMode = 0;
	VQAPlayer * const other = VQAPlayer::Create(ClipName, &surface, RectangleStruct{50, 20, 300, 300},
		RectangleStruct{600, -10, 100, 100}, 0xFF, 0);
	Audio::Device = nullptr;
	VQAPlayer::UnknownABF3FC = 0;
	if (other == nullptr) {
		Check("create: made again", false);
		return;
	}
	Check("create: flags 1 and 2", other->Movie->Flags == 3 && other->Movie->Config.StreamHandler == &VQAClass::MixStream
		&& !VQAClass::Option(3));
	Check("create: no frame callback", other->Movie->OnFrame == nullptr);
	Check("create: the rectangles cut", Same(other->Source, 50, 20, 150, 80) && Same(other->Area, 600, 0, 40, 90));
	Check("create: 8-bit, no pixel format", other->Movie->PixelFormat == -1);
	// Free: the movie closed and deleted, the subtitles freed, all nulled.
	VQAPlayer::Free(other);
	Check("free: freed", other->Movie == nullptr && other->Subtitles == nullptr && !other->Opened
		&& Log.Closes.size() == 2);
	VQAPlayer::Free(nullptr);
	delete other;
	Check("free: nothing more", Log.Closes.size() == 2);
}

// --- 0x5BFF60, 0x5C0080 -----------------------------------------------------------

void TestPlay()
{
	Scope scope;
	Seams seams;
	RecSurface surface("target", 640, 400);
	RectangleStruct const none{0, 0, 0, 0};
	VQAPlayer * const player = VQAPlayer::Create(ClipName, &surface, none, none, 0xFF, 0);
	if (player == nullptr) {
		Check("play: made", false);
		return;
	}
	// Once through, the mouse hidden meanwhile, the player CurrentVQA.
	player->Opened = false;
	Order.clear();
	player->Play(true, -1, true);
	Check("play: once", Log.Plays.size() == 1 && Log.Plays[0].Movie == player->Movie && Log.Plays[0].End == -1
		&& Log.Plays[0].CannotSkip && Log.Plays[0].CurrentVQA == player);
	Check("play: the mouse hidden meanwhile", Order == Names{"hide", "play", "show"});
	Check("play: reset after, opened, CurrentVQA cleared", TheHandle.Marker == -1 && TheHandle.StopFrame == 49
		&& player->Opened && Game::CurrentVQA == nullptr && Log.Seeks.empty());
	// Another playing: nothing.
	static int another;
	Game::CurrentVQA = &another;
	player->Play(false, -1, false);
	Check("play: another playing", Log.Plays.size() == 1 && Game::CurrentVQA == &another);
	Game::CurrentVQA = nullptr;
	// Option 2, mode 2: a seek to frame 5, frames to 40, twice; the second
	// time the movie is at 5 already.
	VQAClass::SetOption(2);
	player->Mode = 2;
	player->UseRange = 1;
	player->StartFrame = 5;
	player->EndFrame = 40;
	player->LoopCount = 2;
	Order.clear();
	player->Play(false, -1, false);
	Check("play: 5 to 40 twice", Log.Plays.size() == 3 && Log.Plays[1].End == 40 && Log.Plays[2].End == 40
		&& Log.Seeks == std::vector<int>{5} && Order == Names{"play", "play"});
	// Mode 1, a marker (frames 12 .. 30): queued before the play; nothing
	// loops yet, so the library seeks to its start. One play whatever the
	// count.
	VQAMarker markers[2] = {{3, 9}, {12, 30}};
	TheHandle.Markers = markers;
	TheHandle.MarkerCount = 2;
	player->Mode = 1;
	player->UseRange = 0;
	player->Marker = 1;
	player->StartFrame = 0;
	player->EndFrame = -1;
	player->LoopCount = 4;
	Log.Seeks.clear();
	player->Play(false, -1, false);
	Check("play: the marker queued, once", Log.Plays.size() == 4 && Log.Plays[3].End == -1
		&& Log.Seeks == std::vector<int>{12});
	// Mode 1, a range: queued (the library's mode 0), then a seek to the
	// start frame.
	player->UseRange = 1;
	player->StartFrame = 7;
	player->EndFrame = 20;
	Log.Seeks.clear();
	player->Play(false, -1, false);
	Check("play: the range queued", Log.Plays.size() == 5 && Log.Plays[4].End == 20 && Log.Seeks == std::vector<int>{7}
		&& TheHandle.Marker == -1);
	// Forever (a negative count) until Escape (Play's 1).
	player->Mode = 0;
	player->StartFrame = 0;
	player->EndFrame = -1;
	player->LoopCount = -1;
	Log.PlayAnswers = {0, 0, 1};
	player->Play(false, -1, false);
	Check("play: until Escape", Log.Plays.size() == 8);
	// Without option 2 the player's frames and count are not read: once.
	VQAClass::ClearOptions();
	player->LoopCount = 5;
	player->Play(false, -1, false);
	Check("play: option 2 clear, once", Log.Plays.size() == 9);

	// The next frame, the player CurrentVQA meanwhile.
	Log.DoneAnswer = 1;
	char done = 0;
	Check("advance: the movie's answer", player->AdvanceFrame(&done) && done == 1
		&& Log.AdvancedWith == std::vector<void *>{player} && Game::CurrentVQA == nullptr);
	Game::CurrentVQA = &another;
	Check("advance: another playing", !player->AdvanceFrame(&done) && Log.AdvancedWith.size() == 1);
	Game::CurrentVQA = nullptr;
	Log.AdvanceAnswer = false;
	Check("advance: false passed on", !player->AdvanceFrame(&done) && Log.AdvancedWith.size() == 2);

	// The movie's callbacks (not ledger functions): the target locked and
	// the movie pointed at it from Source's corner, unlocked; the frame
	// copied through the hidden surface to the screen.
	player->Source = RectangleStruct{30, 10, 100, 50};
	player->Area = RectangleStruct{200, 120, 100, 50};
	Game::CurrentVQA = player;
	Check("lock: the target", VQAPlayer::LockTarget() == surface.Pixels && surface.Locks == 1 && TheHandle.DrawX == 30
		&& TheHandle.DrawY == 10);
	VQAPlayer::UnlockTarget();
	Check("unlock: the target", surface.Unlocks == 1);
	VQAPlayer::FlipFrame();
	Check("flip: to the hidden surface", TheHidden.Blits.size() == 1 && Same(TheHidden.Blits[0].To, 30, 10, 100, 50)
		&& TheHidden.Blits[0].Source == &surface && Same(TheHidden.Blits[0].From, 30, 10, 100, 50)
		&& !TheHidden.Blits[0].A && TheHidden.Blits[0].B);
	Check("flip: to the screen", ThePrimary.Blits.size() == 1 && Same(ThePrimary.Blits[0].To, 200, 120, 100, 50)
		&& ThePrimary.Blits[0].Source == &TheHidden && Same(ThePrimary.Blits[0].From, 30, 10, 100, 50));
	VQAClass::SetOption(0xF);
	VQAPlayer::FlipFrame();
	Check("flip: option 15, nothing", TheHidden.Blits.size() == 1 && ThePrimary.Blits.size() == 1);
	VQAClass::ClearOptions();
	Game::CurrentVQA = nullptr;
	delete player;
}

// --- The VQA movie handle --------------------------------------------------------

void TestVQHandle()
{
	Scope scope;
	Seams seams;
	RecSurface surface("target", 640, 400);
	RectangleStruct const none{0, 0, 0, 0};
	VQAPlayer * const player = VQAPlayer::Create(ClipName, &surface, none, none, 0xFF, 0);
	if (player == nullptr) {
		Check("handle: made", false);
		return;
	}
	VQMovieHandle * const handle = new VQMovieHandle(player);
	MovieHandle & movie = *handle;
	Check("handle: the movie's size", movie.Width == 200 && movie.Height == 100 && movie.Player == player
		&& !handle->Done);
	// The next frame (VQAPlayer::AdvanceFrame), Done from the movie.
	Log.DoneAnswer = 1;
	Check("advance: a frame", movie.AdvanceFrame() && Log.AdvancedWith == std::vector<void *>{player});
	Check("frames left: done", movie.FramesLeft());
	player->Movie->Paused = true;
	Check("advance: paused", !movie.AdvanceFrame() && Log.AdvancedWith.size() == 1);
	player->Movie->Paused = false;
	player->Opened = false;
	Check("advance: not opened", !movie.AdvanceFrame() && Log.AdvancedWith.size() == 1);
	player->Opened = true;
	Check("waiting: never", !movie.Waiting());
	// The low byte decides.
	movie.Pause(1);
	Check("pause: the library's pause", player->Movie->Paused && Log.LibraryPlays == std::vector<int>{2});
	movie.Pause(0x100);
	Check("pause: 0x100 resumes", !player->Movie->Paused && Log.LibraryPlays.size() == 1);
	// Played through with this handle CurrentMovie, the mouse hidden.
	// (The subtitles' next line set to 5: the reset rewinds them.)
	Order.clear();
	player->Subtitles->NextLine = 5;
	movie.Stop();
	Check("stop: played", Log.Plays.size() == 1 && Log.Plays[0].CurrentMovie == handle
		&& Log.Plays[0].CurrentVQA == player && !Log.Plays[0].CannotSkip && Log.Plays[0].End == -1
		&& Game::CurrentMovie == nullptr && Order == Names{"hide", "play", "show"}
		&& player->Subtitles->NextLine == 0);
	movie.SetPosition(7, 9);
	Check("position: the source moved, the area the same", Same(player->Source, 7, 9, 200, 100)
		&& Same(player->Area, 7, 9, 200, 100));
	// Reset (the subtitles rewound), then the seek.
	TheHandle.Marker = 3;
	player->Subtitles->NextLine = 5;
	movie.SeekToFrame(12);
	Check("seek: reset, then moved", TheHandle.Marker == -1 && player->Subtitles->NextLine == 0
		&& Log.Seeks == std::vector<int>{12} && player->Movie->CurrentFrame == 12);
	movie.InitSubtitles(&LineCallback);
	Check("subtitles: the callback", player->Subtitles->Callback == &LineCallback);
	Check("timing: 0x21", movie.Timing() == 0x21);
	// Blit: nothing while no VQA movie plays.
	movie.Blit();
	Check("blit: none playing", TheAlternate.Fills.empty() && ThePrimary.Blits.empty());
	Game::CurrentVQA = player;
	player->Source = RectangleStruct{10, 20, 100, 50};
	player->Area = RectangleStruct{300, 200, 100, 50};
	movie.Blit();
	Check("blit: the alternate surface cleared", TheAlternate.Fills == std::vector<unsigned>{0});
	Check("blit: the target to the screen", ThePrimary.Blits.size() == 1 && Same(ThePrimary.Blits[0].To, 300, 200, 100, 50)
		&& ThePrimary.Blits[0].Source == &surface && Same(ThePrimary.Blits[0].From, 10, 20, 100, 50)
		&& !ThePrimary.Blits[0].A && ThePrimary.Blits[0].B);
	// At the window's corner (100, 50).
	Platform::ClientToScreenHandler = [](void *, Point2D * point) -> int {
		point->X += 100;
		point->Y += 50;
		return 1;
	};
	movie.Blit();
	Check("blit: at the window's corner", ThePrimary.Blits.size() == 2 && Same(ThePrimary.Blits[1].To, 400, 250, 100, 50));
	VQAClass::SetOption(0xF);
	movie.Blit();
	Check("blit: option 15, only cleared", TheAlternate.Fills.size() == 3 && ThePrimary.Blits.size() == 2);
	VQAClass::ClearOptions();
	Game::CurrentVQA = nullptr;
	// Without a player, or without its movie, Pause does nothing.
	VQMovieHandle * const stray = new VQMovieHandle(player);
	stray->Player = nullptr;
	stray->Pause(1);
	Check("pause: no player", Log.LibraryPlays.size() == 1);
	delete static_cast<MovieHandle *>(stray);
	VQMovieHandle * const emptied = new VQMovieHandle(player);
	// The destructor: the player freed (closed, its subtitles freed), not
	// deleted.
	delete static_cast<MovieHandle *>(handle);
	Check("unmake: freed", Log.Closes.size() == 1 && player->Subtitles == nullptr && player->Movie == nullptr
		&& !player->Opened);
	// Without subtitles the callback goes nowhere (deliberate guard).
	emptied->InitSubtitles(&LineCallback);
	emptied->Pause(1);
	Check("pause: no movie", Log.LibraryPlays.size() == 1);
	delete static_cast<MovieHandle *>(emptied); // VQAPlayer::Free again: nothing left
	Check("unmake: nothing left to free", Log.Closes.size() == 1);
	delete player;
}

// --- The Bink movie handle --------------------------------------------------------

void TestBinkHandle()
{
	Scope scope;
	Seams seams;
	InstallBink();
	// The Bink player asks Bink the primary surface's pixel format; none
	// here.
	DSurface::Primary = nullptr;
	RecSurface surface("target", 640, 400);
	BinkPlayer * const player = new BinkPlayer(SideName, &surface);
	BinkMovieHandle * const handle = new BinkMovieHandle(player);
	MovieHandle & movie = *handle;
	Check("bink handle: the movie's size", movie.Width == 100 && movie.Height == 60 && movie.Player == player
		&& Bink.OpenedName == SideName);
	// Bink's wait as a bool; 0 makes the next frame due.
	Bink.Waits = {0};
	Check("waiting: due", !movie.Waiting() && player->FrameDue);
	Check("waiting: too early", movie.Waiting() && Bink.WaitCalls == 2);
	// The due frame drawn at the area's corner (0, 0); then too early.
	Check("advance: drawn", movie.AdvanceFrame() && Bink.DoFrames == 1 && Bink.Copies.size() == 1
		&& Bink.Copies[0].X == 0 && Bink.Copies[0].Y == 0 && Bink.Movie.FrameNum == 2);
	Check("advance: too early", !movie.AdvanceFrame() && Bink.DoFrames == 1);
	// The low byte decides.
	movie.Pause(1);
	movie.Pause(0x100);
	Check("pause: Bink's pause", Bink.Pauses == std::vector<int>{1, 0});
	// Frame 2 of 3, after frame 1: not over.
	Check("frames left: not over", !movie.FramesLeft());
	// The area anew, cut to the surface: 640 - 600 = 40 across, 400 - 380 =
	// 20 down.
	movie.SetPosition(600, 380);
	Check("position: cut to the surface", Same(player->Area, 600, 380, 40, 20));
	// Bink's goto (flag 1), the last frame forgotten.
	movie.SeekToFrame(2);
	Check("seek: Bink's goto", Bink.Gotos == std::vector<unsigned>{2, 1} && player->LastFrame == 0);
	Bink.Movie.FrameNum = 3;
	Check("frames left: the last reached", movie.FramesLeft());
	movie.InitSubtitles(&LineCallback);
	Check("subtitles: the callback", player->Subtitles != nullptr && player->Subtitles->Callback == &LineCallback);
	// 1000 / (30 / 1), whole.
	Check("timing: 33", movie.Timing() == 33);
	// The whole frame again at the area's corner.
	movie.Blit();
	Check("blit: redrawn", Bink.Copies.size() == 2 && Bink.Copies[1].X == 600 && Bink.Copies[1].Y == 380
		&& (Bink.Copies[1].Flags & Platform::BinkCopyAll) != 0);
	// The movie over: Play draws nothing; CurrentMovie cleared after.
	movie.Stop();
	Check("stop: over already", Bink.Copies.size() == 2 && Game::CurrentMovie == nullptr);
	// A player whose movie did not open: no size; Play asks Bink's error
	// at once, this handle CurrentMovie meanwhile.
	Bink.OpenAnswers = false;
	BinkPlayer * const failed = new BinkPlayer(SideName, &surface);
	BinkMovieHandle * const stray = new BinkMovieHandle(failed);
	Check("bink handle: no movie, no size", stray->Width == 0 && stray->Height == 0);
	stray->Stop();
	Check("stop: CurrentMovie meanwhile", Bink.ErrorsDuring.size() == 2 && Bink.ErrorsDuring[0] == nullptr
		&& Bink.ErrorsDuring[1] == stray && Game::CurrentMovie == nullptr);
	// The destructor: the player deleted (the movie closed, the subtitles
	// freed).
	delete static_cast<MovieHandle *>(handle);
	Check("unmake: closed", Bink.Closes == 1);
	delete static_cast<MovieHandle *>(stray);
	Check("unmake: nothing to close", Bink.Closes == 1);
}

// --- 0x5C07D0 ---------------------------------------------------------------------

void TestInitMovieHandle()
{
	Scope scope;
	Seams seams;
	InstallBink();
	DSurface::Primary = nullptr;
	RecSurface surface("target", 640, 400);
	Check("make: no surface", OwnerDraw::InitMovieHandle("w15mclip", nullptr, nullptr) == nullptr && Log.Opened.empty());
	Check("make: no file", OwnerDraw::InitMovieHandle("w15mnone", &surface, nullptr) == nullptr && Log.Opened.empty()
		&& Bink.Opens == 0);
	// A Bink file: the Bink player on the surface.
	MovieHandle * const bink = OwnerDraw::InitMovieHandle("w15mside", &surface, nullptr);
	Check("make: Bink", dynamic_cast<BinkMovieHandle *>(bink) != nullptr && Bink.OpenedName == SideName
		&& bink->Width == 100 && static_cast<BinkPlayer *>(bink->Player)->Target == &surface && Log.Opened.empty());
	delete bink;
	// A VQA file (the first '.' ends the name): the VQA player, the whole
	// picture, the surface's rectangle as the area, volume 0xFF, no flip.
	MovieHandle * const vqa = OwnerDraw::InitMovieHandle("w15mclip.anything", &surface, nullptr);
	Check("make: VQA", dynamic_cast<VQMovieHandle *>(vqa) != nullptr && Log.Opened == Names{ClipName}
		&& Log.OpenedVolume == 0xFF);
	if (vqa != nullptr) {
		auto * const player = static_cast<VQAPlayer *>(vqa->Player);
		Check("make: the whole picture on the whole surface", Same(player->Source, 0, 0, 200, 100)
			&& Same(player->Area, 0, 0, 640, 400) && player->Movie->OnFrame == nullptr && vqa->Width == 200
			&& vqa->Height == 100 && player->Target == &surface);
		delete vqa;
		delete player;
	}
	// An area given: the surface cut to it.
	RectangleStruct area{10, 20, 30, 40};
	MovieHandle * const placed = OwnerDraw::InitMovieHandle("w15mclip", &surface, &area);
	if (placed != nullptr) {
		auto * const player = static_cast<VQAPlayer *>(placed->Player);
		Check("make: the area given", Same(player->Area, 10, 20, 30, 40));
		delete placed;
		delete player;
	} else {
		Check("make: placed", false);
	}
	// The library refuses: null.
	Log.Accept = false;
	Check("make: refused", OwnerDraw::InitMovieHandle("w15mclip", &surface, nullptr) == nullptr && Log.Opened.size() == 3);
}

// --- 0x5BED40 ---------------------------------------------------------------------

void TestPlayMovie()
{
	Scope scope;
	Seams seams;
	// The sound: the primary buffer, and a device (no channels) mixing at
	// 22,050 Hz, two channels of two bytes, whose format comes back.
	FakePrimary primaryBuffer;
	Platform::PrimaryBuffer = &primaryBuffer;
	static AudioDeviceTag device;
	device.Channels.InitHead();
	device.Format.SampleRate = 22050;
	device.Format.NumChannels = 2;
	device.Format.BytesPerSample = 2;
	Audio::Device = &device;
	unsigned char const redraws = MapClass::Instance.Redraws;
	Game::PlayMovie("w15mnone", -1, 1, 0, 1, 0);
	Check("movie: no file", Order.empty());
	SessionClass::Instance.GameMode = 1;
	Game::PlayMovie("w15mclip", -1, 1, 0, 1, 0);
	Check("movie: not a campaign", Order.empty() && Log.Opened.empty());
	SessionClass::Instance.GameMode = 0;
	// A Bink movie (no Bink handlers: it opens nothing and plays nothing):
	// the mouse hidden, the hidden surface cleared before (the fifth
	// argument) and after (the third), the sound held around the play.
	Game::PlayMovie("w15mside", -1, 1, 0, 1, 1);
	Check("movie: Bink", Order == Names{"hide", "fill hidden", "format", "restore", "fill hidden", "show"});
	Check("movie: the sound", Log.Format == std::vector<int>{0xAC44, 16, 2} && Log.HeldDuringFormat
		&& !Game::AudioHeldForMovie && Log.Restores == 1);
	Check("movie: the sidebar redrawn", MapClass::Instance.Redraws == static_cast<unsigned char>(redraws + 1));
	Order.clear();
	Game::PlayMovie("w15mside", -1, 0, 0, 0, 0);
	Check("movie: Bink, no clearing", Order == Names{"hide", "format", "restore", "show"});
	// The third must be 1, the fifth anything but 0.
	Order.clear();
	Game::PlayMovie("w15mside", -1, 2, 0, 2, 0);
	Check("movie: Bink, 2 and 2", Order == Names{"hide", "fill hidden", "format", "restore", "show"});

	// A VQA movie below 320 x 200 both ways: made and freed, not played.
	Order.clear();
	TheHandle.Width = 0x13F;
	TheHandle.Height = 0xC7;
	Game::PlayMovie("w15mclip", -1, 1, 1, 1, 0);
	Check("movie: VQA too small", Order == Names{"open", "close"} && Log.Plays.empty());
	// The voice volume 0.5 times 255.0 = 127.5, chopped.
	Check("movie: the voice volume", Log.OpenedVolume == 127);
	// 320 x 200 on the alternate surface (640 x 400): centred at (160, 100).
	// The mouse is hidden by PlayMovie and again by the player's Play.
	Order.clear();
	TheHandle.Width = 0x140;
	TheHandle.Height = 0xC8;
	Game::PlayMovie("w15mclip", -1, 1, 1, 1, 0);
	Check("movie: VQA", Order == Names{"open", "hide", "fill hidden", "format", "hide", "play", "show", "restore", "close",
		"fill hidden", "show"});
	Check("movie: played full screen", Log.Plays.size() == 1 && Log.Plays[0].End == -1 && !Log.Plays[0].CannotSkip
		&& Log.Plays[0].CurrentVQA != nullptr && Same(Log.Plays[0].Area, 160, 100, 320, 200)
		&& Log.Plays[0].OnFrame == &VQAPlayer::FlipFrame && Game::CurrentVQA == nullptr);
	// Stretched in an 800 x 600 window: 800 / 320 = 2.5, 200 * 2.5 = 500
	// down, (600 - 500) / 2 = 50 from the top.
	Game::CanStretchBlit = true;
	GameOptionsClass::Instance.StretchMovies = true;
	DSurface::WindowBounds = RectangleStruct{0, 0, 800, 600};
	Game::PlayMovie("w15mclip", -1, 0, 1, 0, 0);
	Check("movie: stretched", Log.Plays.size() == 2 && Same(Log.Plays[1].Area, 0, 50, 800, 500));
	// 336 x 210 in 1024 x 768: 1024 / 336 chopped, times 210 chopped is
	// just below 640 (the model: 639.9999999999999), 639 down; (768 - 639)
	// / 2 = 64.
	TheHandle.Width = 336;
	TheHandle.Height = 210;
	DSurface::WindowBounds = RectangleStruct{0, 0, 1024, 768};
	Game::PlayMovie("w15mclip", -1, 0, 1, 0, 0);
	Check("movie: stretched, chopped", Log.Plays.size() == 3 && Same(Log.Plays[2].Area, 0, 64, 1024, 639));
	// Not asked (the fourth argument not 1), not allowed by the options, not
	// smaller than the window, or no stretching blit: centred.
	TheHandle.Width = 0x140;
	TheHandle.Height = 0xC8;
	DSurface::WindowBounds = RectangleStruct{0, 0, 800, 600};
	Game::PlayMovie("w15mclip", -1, 0, 2, 0, 0);
	GameOptionsClass::Instance.StretchMovies = false;
	Game::PlayMovie("w15mclip", -1, 0, 1, 0, 0);
	GameOptionsClass::Instance.StretchMovies = true;
	DSurface::WindowBounds = RectangleStruct{0, 0, 320, 600};
	Game::PlayMovie("w15mclip", -1, 0, 1, 0, 0);
	DSurface::WindowBounds = RectangleStruct{0, 0, 800, 600};
	Game::CanStretchBlit = false;
	Game::PlayMovie("w15mclip", -1, 0, 1, 0, 0);
	Check("movie: not stretched", Log.Plays.size() == 7 && Same(Log.Plays[3].Area, 160, 100, 320, 200)
		&& Same(Log.Plays[4].Area, 160, 100, 320, 200) && Same(Log.Plays[5].Area, 160, 100, 320, 200)
		&& Same(Log.Plays[6].Area, 160, 100, 320, 200));
	// The library refuses: nothing more.
	Log.Accept = false;
	Order.clear();
	Game::PlayMovie("w15mclip", -1, 1, 1, 1, 0);
	Check("movie: VQA refused", Order == Names{"open"});
	// The device's format back: 2 x 2 = 4 bytes a block, 4 x 22,050 =
	// 88,200 a second, 2 x 8 = 16 bits; each format change stops the
	// buffer and plays it again, looping.
	Check("movie: the device's format", primaryBuffer.Restored.FormatTag == 1 && primaryBuffer.Restored.Channels == 2
		&& primaryBuffer.Restored.SamplesPerSec == 22050 && primaryBuffer.Restored.BlockAlign == 4
		&& primaryBuffer.Restored.AvgBytesPerSec == 88200 && primaryBuffer.Restored.BitsPerSample == 16
		&& primaryBuffer.Stops == 2 * Log.Restores && primaryBuffer.Plays.size() == static_cast<std::size_t>(primaryBuffer.Stops)
		&& primaryBuffer.Plays[0] == Platform::DSBPLAY_LOOPING);
	Platform::PrimaryBuffer = nullptr;
}

// --- 0x5BF390 ---------------------------------------------------------------------

void TestSidebarMovie()
{
	Scope scope;
	Seams seams;
	Check("sidebar: no movies yet", Game::InGameMovies.Count == 0);
	MovieInfo::Array.AddItem("w15mnone");
	MovieInfo::Array.AddItem("w15mclip");
	RadarClass::Instance.unknown_11F0 = 600;
	RadarClass::Instance.unknown_11F4 = 300;
	// Out of the list, no file, not a campaign: nothing.
	Game::PlayMovieInSidebar(-1, false);
	Game::PlayMovieInSidebar(2, false);
	Game::PlayMovieInSidebar(0, false);
	SessionClass::Instance.GameMode = 3;
	Game::PlayMovieInSidebar(1, false);
	SessionClass::Instance.GameMode = 0;
	Check("sidebar: nothing", Game::InGameMovies.Count == 0 && Log.Opened.empty());
	// The second: on the sidebar surface at the radar's corner moved by
	// (-3, -1), the subtitles' lines to the message list, pausing the game.
	Game::PlayMovieInSidebar(1, true);
	Check("sidebar: listed", Game::InGameMovies.Count == 1);
	if (Game::InGameMovies.Count == 1) {
		MovieHandle * const movie = Game::InGameMovies.Items[0];
		auto * const player = static_cast<VQAPlayer *>(movie->Player);
		Check("sidebar: a VQA movie on the sidebar surface", dynamic_cast<VQMovieHandle *>(movie) != nullptr
			&& player->Target == &TheSidebar && Log.Opened == Names{ClipName});
		Check("sidebar: placed", Same(player->Source, 597, 299, 200, 100) && Same(player->Area, 597, 299, 200, 100));
		Check("sidebar: the line callback", player->Subtitles != nullptr
			&& player->Subtitles->Callback == &Game::ShowSubtitleLine);
		Check("sidebar: pausing", movie->State);
	}
	Game::PlayMovieInSidebar(1, false);
	Check("sidebar: a second, not pausing", Game::InGameMovies.Count == 2 && !Game::InGameMovies.Items[1]->State);
	for (int i = 0; i < Game::InGameMovies.Count; ++i) {
		MovieHandle * const movie = Game::InGameMovies.Items[i];
		auto * const player = static_cast<VQAPlayer *>(movie->Player);
		delete movie;
		delete player;
	}
	Game::InGameMovies.Clear();
	MovieInfo::Array.Clear();
}

} // namespace

int main()
{
	WriteFile(ClipName);
	WriteFile(SideName);
	// VERIFIES 0x5BFAA0
	// VERIFIES 0x5C01F0
	// VERIFIES 0x5BFF00
	TestCreate();
	// VERIFIES 0x5BFF60
	// VERIFIES 0x5C0080
	TestPlay();
	// VERIFIES 0x5C02F0
	// VERIFIES 0x5C0330
	// VERIFIES 0x5C0280
	// VERIFIES 0x5C02C0
	// VERIFIES 0x5C02E0
	// VERIFIES 0x5C0340
	// VERIFIES 0x5C03A0
	// VERIFIES 0x5C0380
	// VERIFIES 0x5C03C0
	// VERIFIES 0x5C03D0
	// VERIFIES 0x5C09B0
	TestVQHandle();
	// VERIFIES 0x5C0A30
	// VERIFIES 0x5C0580
	// VERIFIES 0x5C0590
	// VERIFIES 0x5C0540
	// VERIFIES 0x5C0550
	// VERIFIES 0x5C0570
	// VERIFIES 0x5C05A0
	// VERIFIES 0x5C05D0
	// VERIFIES 0x5C05C0
	// VERIFIES 0x5C05E0
	// VERIFIES 0x5C05F0
	TestBinkHandle();
	// VERIFIES 0x5C07D0
	TestInitMovieHandle();
	// VERIFIES 0x5BED40
	TestPlayMovie();
	// VERIFIES 0x5BF390
	TestSidebarMovie();
	std::remove(ClipName);
	std::remove(SideName);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
