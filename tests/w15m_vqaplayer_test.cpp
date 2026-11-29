// The VQA movie player (movie/vqaplayer.h), the two movie handles
// (movie/vqmoviehandle.h, movie/binkmoviehandle.h), the handle maker
// OwnerDraw::InitMovieHandle and the full-screen and sidebar movie starters
// of movie/movie.h, wave 15b, middle range. Since wave 16b the VQA library
// and the VQA movie's play loop and next frame are converted: the movie
// files are real movies (tests/w16m_vqafixture.h: blank pictures in 4 x 2
// blocks, 15 frames a second) played through them. Since wave 17b the
// movie's sound clock and sound handler (the lower range's 0x4116A0 and
// 0x411820) are the real ones: told at the open that there is no sound,
// the handler gives the movie the clock without sound (0x412540, the real
// time). A movie the test holds is recorded as opened (Opened: its name,
// volume and that clock) and then runs on a stepped clock (a tick each
// reading); the movies Game::PlayMovie makes play in real time (every
// frame is shown, so the frames drawn are the same; the name and volume
// are read at the first lock). The surfaces record their locks (each frame drawn: the frame,
// and for each run of frames who was playing where) and the mouse its
// hides and shows (in Order, with the surfaces' fills). The Bink shim's
// handlers stand for Bink. The subtitles are real (wave 16v; no subtitles
// file: no lines) and the sound format goes to a fake DirectSound primary
// buffer (platform/dsound.h) that records it. Expected values by hand from
// the disassembly (the centring and clipping sums in the comments; the
// frames each play draws from the library's stop and seek rules); the
// stretched height by a small Python model of the chopped x87 sums
// (fractions, each step cut toward zero to 53 bits).
#include "audio/audiocontroller.h"
#include "audio/vqasound.h"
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
#include "platform/time.h"
#include "platform/windowops.h"
#include "mix/mixfileclass.h"
#include "radar/radarclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "runtime/tickclock.h"
#include "session/sessionclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <cstring>
#include <deque>
#include <new>
#include <string>
#include <vector>

#include "w16m_vqafixture.h"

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

// What a lock records (below, with the library's stand-ins).
void Recorded_Lock();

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
	RecSurface(char const * name, int width, int height)
		: Surface(width, height), Name(name), Pixels(static_cast<std::size_t>(width) * height * 2)
	{}
	void * Lock(int x, int y) override
	{
		(void)x;
		(void)y;
		++Locks;
		Recorded_Lock();
		return Pixels.data();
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
	std::vector<char> Pixels; // two bytes a pixel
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

// --- The library's stand-ins ------------------------------------------------------

// Who was playing where when a run of drawn frames began, with the
// playing movie's name (the handle's last 31 characters) and volume.
struct Run
{
	void * CurrentVQA;
	MovieHandle * CurrentMovie;
	RectangleStruct Area;
	std::string Name;
	int Volume;
};

struct LibraryLog
{
	// The movies opened (the names' last 31 characters, as the handle
	// keeps them) and the volume of the last.
	Names Opened;
	int OpenedVolume = 0;
	// The clock, TickStep ticks a reading.
	unsigned Ticks = 0;
	unsigned TickStep = 1;
	// The frames drawn (at each lock of a playing movie's target), in turn.
	std::vector<int> Drawn;
	std::vector<Run> Runs;
	int LockCount = 0;
	// Escape is queued at this lock (0: never).
	int EscapeAtLock = 0;
	// The movies' handles given back (through Count's memory handler).
	int HandlesFreed = 0;
	std::vector<int> Format;
	bool HeldDuringFormat = false;
	int Restores = 0;
};

LibraryLog Log;

void Recorded_Lock()
{
	++Log.LockCount;
	auto const * const player = static_cast<VQAPlayer const *>(Game::CurrentVQA);
	if (player != nullptr && player->Movie != nullptr && player->Movie->Handle != nullptr
		&& player->Movie->Handle->DrawNode != nullptr) {
		Log.Drawn.push_back(player->Movie->Handle->DrawNode->Frame);
	}
	if (Order.empty() || Order.back() != "draw") {
		Order.push_back("draw");
		bool const known = player != nullptr && player->Movie != nullptr && player->Movie->Handle != nullptr;
		Log.Runs.push_back(Run{Game::CurrentVQA, Game::CurrentMovie,
			player != nullptr ? player->Area : RectangleStruct{-1, -1, -1, -1},
			known ? std::string(player->Movie->Handle->NameTail) : std::string(),
			known ? static_cast<int>(player->Movie->Handle->Config.Volume) : -1});
	}
	if (Log.EscapeAtLock != 0 && Log.LockCount == Log.EscapeAtLock) {
		InputManagerClass::Instance->Put(0x81B);
	}
}

// The log starts over.
struct Library
{
	Library()
	{
		Log = LibraryLog{};
		Order.clear();
	}
};

// The stepped clock: TickStep ticks a reading.
unsigned SteppedClock(VQAHandle *)
{
	unsigned const now = Log.Ticks;
	Log.Ticks += Log.TickStep;
	return now;
}

// A movie the test holds, opened: when the sound handler had told it there
// is no sound (the clock without sound, 60 a second), its name and volume
// recorded (and "open" in Order); the stepped clock in that clock's place.
void Opened(VQAPlayer * player)
{
	if (player == nullptr || player->Movie == nullptr || player->Movie->Handle == nullptr) {
		return;
	}
	VQAHandle * const handle = player->Movie->Handle;
	if (handle->Config.Timer == &VQASound::NoSoundClock && handle->Config.TimerRate == 60) {
		Log.Opened.push_back(handle->NameTail);
		Log.OpenedVolume = handle->Config.Volume;
		Order.push_back("open");
	}
	handle->Config.Timer = &SteppedClock;
}

// The movie's memory handler, counting the handle given back.
void * CountingMemory(VQAHandle * handle, int command, void * block, int size)
{
	if (command == 3 && block == handle) {
		++Log.HandlesFreed;
	}
	return VQAClass::Memory(handle, command, block, size);
}

// The player's movie handle counted when it is given back.
void Count(VQAPlayer * player)
{
	player->Movie->Handle->Config.MemoryHandler = &CountingMemory;
}

// Frames `first` .. `last`.
std::vector<int> Frames(int first, int last)
{
	std::vector<int> frames;
	for (int f = first; f <= last; ++f) {
		frames.push_back(f);
	}
	return frames;
}

std::vector<int> operator+(std::vector<int> a, std::vector<int> const & b)
{
	a.insert(a.end(), b.begin(), b.end());
	return a;
}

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

// The game's window: its client area, corner (0, 0), as GetClientRect
// answers it (without one the executable reads the stack's words as the
// corner; FIX WindowCornerNoClient).
int GameClientRect(void *, LTRBStruct * rect)
{
	*rect = LTRBStruct{0, 0, 800, 600};
	return 1;
}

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
		Platform::ClientRectHandler = &GameClientRect;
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

// The movie files: VQA movies (200 x 100, 50 frames; the same 16-bit;
// 15 frames each below, at and above 320 x 200; one that is not a movie)
// and a Bink one; and an archive holding the first VQA movie.
char const ClipName[] = "w15mclip.VQA";
char const DeepName[] = "w15mdeep.VQA";
char const SmallName[] = "w15msmall.VQA";
char const FullName[] = "w15mfull.VQA";
char const WideName[] = "w15mwide.VQA";
char const BadName[] = "w15mbad.VQA";
char const SideName[] = "w15mside.BIK";
char const ArchiveName[] = "w15mclip.mix";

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

void WriteMovie(char const * name, W16m::Movie movie)
{
	if (!W16m::WriteMovie(name, movie.Build())) {
		std::printf("FAIL cannot write %s\n", name);
		++failures;
	}
}

int Id(char const * upperName)
{
	CRCEngine crc;
	return static_cast<int>(crc(upperName, static_cast<int>(std::strlen(upperName))));
}

// --- 0x5BFAA0, 0x5C01F0, 0x5BFF00 ---------------------------------------------------

void TestCreate()
{
	Scope scope;
	Library library;
	RecSurface surface("target", 640, 400);
	RectangleStruct const none{0, 0, 0, 0};
	Check("create: no file", VQAPlayer::Create("w15mnone.vqa", &surface, none, none, 0xFF, 0) == nullptr
		&& Log.Opened.empty());
	// The library refuses a file that is not a movie: null (the player and
	// its movie deleted).
	Check("create: refused", VQAPlayer::Create(BadName, &surface, none, none, 0xFF, 0) == nullptr && Log.Opened.empty());
	Check("create: no sound device, option 3", VQAClass::Option(3));

	// Accepted: the whole picture centred on the surface, (640 - 200) / 2 =
	// 220 across and (400 - 100) / 2 = 150 down. The 16-bit movie (colour
	// mode 4).
	VQAPlayer * const player = VQAPlayer::Create(DeepName, &surface, none, none, 0x80, 1);
	Check("create: made", player != nullptr);
	if (player == nullptr) {
		return;
	}
	VQAClass * const movie = player->Movie;
	VQAHandle * const handle = movie->Handle;
	Opened(player);
	Count(player);
	Check("create: the movie opened", handle != nullptr && movie->IsOpen && Log.Opened == Names{DeepName}
		&& Log.OpenedVolume == 0x80 && movie->Flags == 0 && movie->Config.StreamHandler == &VQAClass::FileStream);
	Check("create: the callbacks", movie->Lock == &VQAPlayer::LockTarget && movie->Unlock == &VQAPlayer::UnlockTarget
		&& movie->OnFrame == &VQAPlayer::FlipFrame);
	Check("create: source and area", Same(player->Source, 0, 0, 200, 100) && Same(player->Area, 220, 150, 200, 100));
	Check("create: 16-bit, the display's pixel format", movie->GetColorMode() == 4 && movie->PixelFormat == 2);
	// The pitch 1280 over two bytes: 640 across, 400 down, at (0, 0).
	Check("create: the draw buffer", movie->DrawWidth == 640 && movie->DrawHeight == 400 && handle->DrawWidth == 640
		&& handle->DrawHeight == 400 && handle->DrawX == 0 && handle->DrawY == 0);
	// No subtitles file: subtitles without lines.
	Check("create: the subtitles", player->Subtitles != nullptr && player->Subtitles->Lines == nullptr
		&& movie->Subtitles == player->Subtitles);
	Check("create: the rest", player->Target == &surface && player->Opened && player->Unknown04 == -1
		&& player->LoopCount == 1 && player->Mode == 0 && player->Marker == 0);
	// The destructor: the movie closed (its handle given back), the
	// subtitles freed.
	delete player;
	Check("unmake: closed", Log.HandlesFreed == 1);

	// From an archive (option 0; the movie 2 bytes into the archive's
	// file), flag 2 (the int at 0xABF3FC), with a sound device (option 3
	// stays clear); the source cut to the picture, (50, 20, 300, 300) to
	// (50, 20, 150, 80); the surface cut to the area (600, -10, 100, 100):
	// from x 600, 640 - 600 = 40 across, from y 0, -10 + 100 = 90 down.
	W16m::ByteList bytes = {'a', 'b'};
	W16m::ByteList const clip = W16m::Blank(200, 100, 50).Build();
	bytes.insert(bytes.end(), clip.begin(), clip.end());
	W16m::WriteMovie(ArchiveName, bytes);
	MixHeaderData header{Id("W15MCLIP.VQA"), 0, static_cast<int>(clip.size())};
	MixFileClass archive;
	archive.FileName = ArchiveName;
	archive.CountFiles = 1;
	archive.Headers = &header;
	archive.FileStartOffset = 2;
	MixFileClass::MIXes.AddTail(&archive);
	VQAClass::ClearOptions();
	VQAClass::SetOption(0);
	VQAPlayer::UnknownABF3FC = 1;
	static int device;
	Audio::Device = reinterpret_cast<AudioDeviceTag *>(&device);
	VQAPlayer * const other = VQAPlayer::Create(ClipName, &surface, RectangleStruct{50, 20, 300, 300},
		RectangleStruct{600, -10, 100, 100}, 0xFF, 0);
	Audio::Device = nullptr;
	VQAPlayer::UnknownABF3FC = 0;
	if (other == nullptr) {
		Check("create: made again", false);
	} else {
		Opened(other);
		Count(other);
		Check("create: flags 1 and 2", other->Movie->Flags == 3 && other->Movie->Config.StreamHandler == &VQAClass::MixStream
			&& !VQAClass::Option(3) && Log.Opened.size() == 2 && Log.Opened[1] == ClipName);
		Check("create: no frame callback", other->Movie->OnFrame == nullptr);
		Check("create: the rectangles cut", Same(other->Source, 50, 20, 150, 80) && Same(other->Area, 600, 0, 40, 90));
		Check("create: 8-bit, no pixel format", other->Movie->PixelFormat == -1);
		// Free: the movie closed and deleted, the subtitles freed, all nulled.
		VQAPlayer::Free(other);
		Check("free: freed", other->Movie == nullptr && other->Subtitles == nullptr && !other->Opened
			&& Log.HandlesFreed == 2);
		VQAPlayer::Free(nullptr);
		delete other;
		Check("free: nothing more", Log.HandlesFreed == 2);
	}
	archive.Unlink();
	archive.FileName = nullptr;
	archive.Headers = nullptr;
	std::remove(ArchiveName);
}

// --- 0x5BFF60, 0x5C0080 -----------------------------------------------------------

void TestPlay()
{
	Scope scope;
	Library library;
	RecSurface surface("target", 640, 400);
	RectangleStruct const none{0, 0, 0, 0};
	VQAPlayer * const player = VQAPlayer::Create(ClipName, &surface, none, none, 0xFF, 0);
	if (player == nullptr) {
		Check("play: made", false);
		return;
	}
	Opened(player);
	VQAHandle * const handle = player->Movie->Handle;
	// Once through (frames 0 .. 49), the mouse hidden meanwhile, the player
	// CurrentVQA.
	player->Opened = false;
	Order.clear();
	player->Play(true, -1, true);
	Check("play: once", Log.Drawn == Frames(0, 49) && Log.Runs.size() == 1 && Log.Runs[0].CurrentVQA == player);
	Check("play: the mouse hidden meanwhile", Order == Names{"hide", "draw", "show"});
	// The movie reset after.
	Check("play: reset after, opened, CurrentVQA cleared", handle->Marker == -1 && handle->StopFrame == 49
		&& player->Opened && Game::CurrentVQA == nullptr && player->Movie->CurrentFrame == 50);
	// Another playing: nothing.
	static int another;
	Game::CurrentVQA = &another;
	player->Play(false, -1, false);
	Check("play: another playing", Log.Drawn.size() == 50 && Game::CurrentVQA == &another);
	Game::CurrentVQA = nullptr;
	// Option 2, mode 2: a seek to frame 5, frames to 40, twice (the movie
	// at 41 after the first, so the seek again).
	VQAClass::SetOption(2);
	player->Mode = 2;
	player->UseRange = 1;
	player->StartFrame = 5;
	player->EndFrame = 40;
	player->LoopCount = 2;
	Log.Drawn.clear();
	player->Play(false, -1, false);
	Check("play: 5 to 40 twice", Log.Drawn == Frames(5, 40) + Frames(5, 40) && player->Movie->CurrentFrame == 41);
	// Mode 1, a marker (frames 12 .. 30): asked before the play; nothing
	// loops yet, so the library seeks to its start (its stop, 30, then
	// moved to the last frame by the movie's play). One play whatever the
	// count.
	VQAMarker markers[2] = {{3, 9}, {12, 30}};
	handle->Markers = markers;
	handle->MarkerCount = 2;
	player->Mode = 1;
	player->UseRange = 0;
	player->Marker = 1;
	player->StartFrame = 0;
	player->EndFrame = -1;
	player->LoopCount = 4;
	Log.Drawn.clear();
	player->Play(false, -1, false);
	Check("play: the marker's start, once", Log.Drawn == Frames(12, 49) && handle->Marker == -1);
	// Mode 1, a range (7 .. 20): handed to the library (its mode 0), then
	// the seek to the start frame and the play to the end frame.
	player->UseRange = 1;
	player->StartFrame = 7;
	player->EndFrame = 20;
	Log.Drawn.clear();
	player->Play(false, -1, false);
	Check("play: the range", Log.Drawn == Frames(7, 20) && handle->Marker == -1);
	handle->Markers = nullptr;
	handle->MarkerCount = 0;
	// Forever (a negative count) until Escape (the movie's play answers
	// 1): mode 2 seeks to the start each time; Escape comes with the 101st
	// frame drawn.
	player->Mode = 2;
	player->StartFrame = 0;
	player->EndFrame = -1;
	player->LoopCount = -1;
	Log.Drawn.clear();
	Log.EscapeAtLock = Log.LockCount + 101;
	player->Play(false, -1, false);
	Check("play: until Escape", Log.Drawn == Frames(0, 49) + Frames(0, 49) + Frames(0, 0));
	Log.EscapeAtLock = 0;
	// Without option 2 the player's frames and count are not read: from 0
	// (mode 2), once.
	VQAClass::ClearOptions();
	player->LoopCount = 5;
	Log.Drawn.clear();
	player->Play(false, -1, false);
	Check("play: option 2 clear, once", Log.Drawn == Frames(0, 49));

	// The next frame, the player CurrentVQA meanwhile: from frame 0, the
	// clock stopped.
	Log.TickStep = 0;
	player->Movie->GoToFrame(0);
	Log.Drawn.clear();
	Log.Runs.clear();
	Order.clear();
	char done = 9;
	Check("advance: a frame", player->AdvanceFrame(&done) && done == 0 && Log.Drawn == Frames(0, 0)
		&& Log.Runs.size() == 1 && Log.Runs[0].CurrentVQA == player && Game::CurrentVQA == nullptr);
	Game::CurrentVQA = &another;
	Check("advance: another playing", !player->AdvanceFrame(&done) && Log.Drawn.size() == 1);
	Game::CurrentVQA = nullptr;
	// Too early (frame 1 is due four ticks after frame 0): false, not done.
	Check("advance: false passed on", !player->AdvanceFrame(&done) && done == 0 && Log.Drawn.size() == 1);
	Log.TickStep = 1;

	// The movie's callbacks (not ledger functions): the target locked and
	// the movie pointed at it from Source's corner, unlocked; the frame
	// copied through the hidden surface to the screen.
	player->Source = RectangleStruct{30, 10, 100, 50};
	player->Area = RectangleStruct{200, 120, 100, 50};
	Game::CurrentVQA = player;
	int const locks = surface.Locks;
	int const unlocks = surface.Unlocks;
	TheHidden.Blits.clear();
	ThePrimary.Blits.clear();
	Check("lock: the target", VQAPlayer::LockTarget() == surface.Pixels.data() && surface.Locks == locks + 1
		&& handle->DrawX == 30 && handle->DrawY == 10);
	VQAPlayer::UnlockTarget();
	Check("unlock: the target", surface.Unlocks == unlocks + 1);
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
	Library library;
	RecSurface surface("target", 640, 400);
	RectangleStruct const none{0, 0, 0, 0};
	VQAPlayer * const player = VQAPlayer::Create(ClipName, &surface, none, none, 0xFF, 0);
	if (player == nullptr) {
		Check("handle: made", false);
		return;
	}
	Opened(player);
	Count(player);
	VQAHandle * const library_handle = player->Movie->Handle;
	VQMovieHandle * const handle = new VQMovieHandle(player);
	MovieHandle & movie = *handle;
	Check("handle: the movie's size", movie.Width == 200 && movie.Height == 100 && movie.Player == player
		&& !handle->Done);
	// The next frame (VQAPlayer::AdvanceFrame): frame 0; Done from the
	// movie: not yet.
	Check("advance: a frame", movie.AdvanceFrame() && Log.Drawn == Frames(0, 0) && Log.Runs[0].CurrentVQA == player);
	Check("frames left: not yet", !movie.FramesLeft());
	player->Movie->Paused = true;
	Check("advance: paused", !movie.AdvanceFrame() && Log.Drawn.size() == 1);
	player->Movie->Paused = false;
	player->Opened = false;
	Check("advance: not opened", !movie.AdvanceFrame() && Log.Drawn.size() == 1);
	player->Opened = true;
	Check("waiting: never", !movie.Waiting());
	// The low byte decides; the library paused (0x40).
	movie.Pause(1);
	Check("pause: the library's pause", player->Movie->Paused && (library_handle->Flags & 0x40) != 0);
	movie.Pause(0x100);
	Check("pause: 0x100 resumes", !player->Movie->Paused);
	// Played through with this handle CurrentMovie, the mouse hidden: the
	// library resumes after frame 0, frames 1 .. 49. (The subtitles' next
	// line set to 5: the reset after rewinds them.)
	Order.clear();
	Log.Runs.clear();
	player->Subtitles->NextLine = 5;
	movie.Stop();
	Check("stop: played", Log.Drawn == Frames(0, 49) && Log.Runs.size() == 1 && Log.Runs[0].CurrentMovie == handle
		&& Log.Runs[0].CurrentVQA == player && Game::CurrentMovie == nullptr && Order == Names{"hide", "draw", "show"}
		&& player->Subtitles->NextLine == 0);
	movie.SetPosition(7, 9);
	Check("position: the source moved, the area the same", Same(player->Source, 7, 9, 200, 100)
		&& Same(player->Area, 7, 9, 200, 100));
	// Reset (the subtitles rewound), then the seek.
	library_handle->Marker = 3;
	player->Subtitles->NextLine = 5;
	movie.SeekToFrame(12);
	Check("seek: reset, then moved", library_handle->Marker == -1 && player->Subtitles->NextLine == 0
		&& library_handle->DrawNode->Frame == 12 && player->Movie->CurrentFrame == 12);
	// From frame 12 to the end (the clock moving) Done comes: frames 12 ..
	// 49 drawn, then the end.
	Log.Drawn.clear();
	for (int i = 0; i < 1000 && !movie.FramesLeft(); ++i) {
		movie.AdvanceFrame();
	}
	Check("frames left: done at the end", movie.FramesLeft() && Log.Drawn == Frames(12, 49));
	movie.InitSubtitles(&LineCallback);
	Check("subtitles: the callback", player->Subtitles->Callback == &LineCallback);
	Check("timing: 0x21", movie.Timing() == 0x21);
	// Blit: nothing while no VQA movie plays.
	TheAlternate.Fills.clear();
	ThePrimary.Blits.clear();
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
	if constexpr (Fixes::Enabled) {
		// FIX WindowCornerNoClient: without a client area (GetClientRect
		// fails) the corner is (0, 0); the executable reads its stack.
		Platform::ClientRectHandler = nullptr;
		movie.Blit();
		Check("blit: no client area, the corner (0, 0) (fix)", ThePrimary.Blits.size() == 2
			&& Same(ThePrimary.Blits[1].To, 300, 200, 100, 50));
		ThePrimary.Blits.pop_back();
		TheAlternate.Fills.pop_back();
		Platform::ClientRectHandler = &GameClientRect;
	}
	// At the window's corner (100, 50).
	Platform::ClientToScreenHandler = [](void *, Point2D * point) -> int {
		point->X += 100;
		point->Y += 50;
		return 1;
	};
	// With the window on the screen UpdatePrimarySurface shows the cleared
	// alternate surface there first (both of its window calls answer).
	movie.Blit();
	Check("blit: at the window's corner", ThePrimary.Blits.size() == 3
		&& ThePrimary.Blits[1].Source == &TheAlternate && Same(ThePrimary.Blits[1].To, 100, 50, 640, 400)
		&& Same(ThePrimary.Blits[2].To, 400, 250, 100, 50));
	VQAClass::SetOption(0xF);
	movie.Blit();
	Check("blit: option 15, only the cleared alternate", TheAlternate.Fills.size() == 3 && ThePrimary.Blits.size() == 4
		&& ThePrimary.Blits[3].Source == &TheAlternate);
	VQAClass::ClearOptions();
	Game::CurrentVQA = nullptr;
	// Without a player, or without its movie, Pause does nothing.
	VQMovieHandle * const stray = new VQMovieHandle(player);
	stray->Player = nullptr;
	library_handle->Flags &= ~0x40u;
	stray->Pause(1);
	Check("pause: no player", !player->Movie->Paused && (library_handle->Flags & 0x40) == 0);
	delete static_cast<MovieHandle *>(stray);
	VQMovieHandle * const emptied = new VQMovieHandle(player);
	// The destructor: the player freed (closed, its subtitles freed), not
	// deleted.
	delete static_cast<MovieHandle *>(handle);
	Check("unmake: freed", Log.HandlesFreed == 1 && player->Subtitles == nullptr && player->Movie == nullptr
		&& !player->Opened);
	// Without subtitles the executable writes the callback through null;
	// with the fix it goes nowhere.
	if constexpr (Fixes::Enabled) {
		emptied->InitSubtitles(&LineCallback);
	}
	emptied->Pause(1);
	delete static_cast<MovieHandle *>(emptied); // VQAPlayer::Free again: nothing left
	Check("unmake: nothing left to free", Log.HandlesFreed == 1);
	delete player;
}

// --- The Bink movie handle --------------------------------------------------------

void TestBinkHandle()
{
	Scope scope;
	Library library;
	InstallBink();
	// The Bink player asks Bink the primary surface's pixel format, read
	// unchecked through DSurface::Primary (a null one faults in the
	// executable): a DSurface without a DirectDraw surface here.
	DSurface noScreen(static_cast<Platform::IDirectDrawSurface *>(nullptr));
	DSurface::Primary = &noScreen;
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
	// (The handle reads the movie's size unchecked, FIX BinkHandleNoMovie:
	// only with the fix is a handle made for it.)
	Bink.OpenAnswers = false;
	BinkPlayer * const failed = new BinkPlayer(SideName, &surface);
	BinkMovieHandle * stray = nullptr;
	if constexpr (Fixes::Enabled) {
		stray = new BinkMovieHandle(failed);
		Check("bink handle: no movie, no size (fix)", stray->Width == 0 && stray->Height == 0);
		stray->Stop();
		Check("stop: CurrentMovie meanwhile (fix)", Bink.ErrorsDuring.size() == 2 && Bink.ErrorsDuring[0] == nullptr
			&& Bink.ErrorsDuring[1] == stray && Game::CurrentMovie == nullptr);
	} else {
		Check("no movie: Bink's error asked", Bink.ErrorsDuring.size() == 1 && Bink.ErrorsDuring[0] == nullptr);
	}
	// The destructor: the player deleted (the movie closed, the subtitles
	// freed).
	delete static_cast<MovieHandle *>(handle);
	Check("unmake: closed", Bink.Closes == 1);
	if (stray != nullptr) {
		delete static_cast<MovieHandle *>(stray);
	} else {
		delete failed;
	}
	Check("unmake: nothing to close", Bink.Closes == 1);
}

// --- 0x5C07D0 ---------------------------------------------------------------------

void TestInitMovieHandle()
{
	Scope scope;
	Library library;
	InstallBink();
	// A primary DSurface without a DirectDraw surface (the Bink player reads
	// it unchecked).
	DSurface noScreen(static_cast<Platform::IDirectDrawSurface *>(nullptr));
	DSurface::Primary = &noScreen;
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
	Opened(vqa != nullptr ? static_cast<VQAPlayer *>(vqa->Player) : nullptr);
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
		Opened(player);
		Check("make: the area given", Same(player->Area, 10, 20, 30, 40));
		delete placed;
		delete player;
	} else {
		Check("make: placed", false);
	}
	// The library refuses a file that is not a movie: null.
	Check("make: refused", OwnerDraw::InitMovieHandle("w15mbad", &surface, nullptr) == nullptr && Log.Opened.size() == 2);
}

// --- 0x5BED40 ---------------------------------------------------------------------

// The blits to the screen at `area` from the hidden surface (FlipFrame's).
int Flips(RectangleStruct const & area)
{
	int count = 0;
	for (Blit const & blit : ThePrimary.Blits) {
		if (blit.Source == &TheHidden && Same(blit.To, area.X, area.Y, area.Width, area.Height)) {
			++count;
		}
	}
	return count;
}

void TestPlayMovie()
{
	Scope scope;
	Library library;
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
	// The movies PlayMovie makes run on the clock without sound (0x412540)
	// in real time: its base a second back, so the clock is past it.
	unsigned const savedBase = TickClock::Base;
	TickClock::Base = Platform_TimeGetTime() - 1000u;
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

	// A VQA movie below 320 x 200 both ways (319 x 199): made and freed
	// (the movie's destructor frees the colour table built here), not
	// played.
	Order.clear();
	VQA::BuildColorTable(0);
	Game::PlayMovie("w15msmall", -1, 1, 1, 1, 0);
	Check("movie: VQA too small", Order.empty() && VQA::ColorTable == nullptr && Log.Drawn.empty());
	// 320 x 200 (15 frames) on the alternate surface (640 x 400): centred
	// at (160, 100). The mouse is hidden by PlayMovie and again by the
	// player's Play; each frame flipped to the screen there.
	Order.clear();
	Log.Runs.clear();
	ThePrimary.Blits.clear();
	Game::PlayMovie("w15mfull", -1, 1, 1, 1, 0);
	Check("movie: VQA", Order == Names{"hide", "fill hidden", "format", "hide", "draw", "show", "restore",
		"fill hidden", "show"});
	// The voice volume 0.5 times 255.0 = 127.5, chopped.
	Check("movie: the name and the voice volume", Log.Runs.size() == 1 && Log.Runs[0].Name == FullName
		&& Log.Runs[0].Volume == 127);
	RectangleStruct const centred{160, 100, 320, 200};
	Check("movie: played full screen", Log.Drawn == Frames(0, 14) && Log.Runs.size() == 1
		&& Log.Runs[0].CurrentVQA != nullptr && Same(Log.Runs[0].Area, 160, 100, 320, 200) && Flips(centred) == 15
		&& Game::CurrentVQA == nullptr);
	// Stretched in an 800 x 600 window: 800 / 320 = 2.5, 200 * 2.5 = 500
	// down, (600 - 500) / 2 = 50 from the top.
	Game::CanStretchBlit = true;
	GameOptionsClass::Instance.StretchMovies = true;
	DSurface::WindowBounds = RectangleStruct{0, 0, 800, 600};
	Game::PlayMovie("w15mfull", -1, 0, 1, 0, 0);
	Check("movie: stretched", Log.Runs.size() == 2 && Same(Log.Runs[1].Area, 0, 50, 800, 500));
	// 336 x 210 in 1024 x 768: 1024 / 336 chopped, times 210 chopped is
	// just below 640 (the model: 639.9999999999999), 639 down; (768 - 639)
	// / 2 = 64.
	DSurface::WindowBounds = RectangleStruct{0, 0, 1024, 768};
	Game::PlayMovie("w15mwide", -1, 0, 1, 0, 0);
	Check("movie: stretched, chopped", Log.Runs.size() == 3 && Same(Log.Runs[2].Area, 0, 64, 1024, 639));
	// Not asked (the fourth argument not 1), not allowed by the options, not
	// smaller than the window, or no stretching blit: centred.
	DSurface::WindowBounds = RectangleStruct{0, 0, 800, 600};
	Game::PlayMovie("w15mfull", -1, 0, 2, 0, 0);
	GameOptionsClass::Instance.StretchMovies = false;
	Game::PlayMovie("w15mfull", -1, 0, 1, 0, 0);
	GameOptionsClass::Instance.StretchMovies = true;
	DSurface::WindowBounds = RectangleStruct{0, 0, 320, 600};
	Game::PlayMovie("w15mfull", -1, 0, 1, 0, 0);
	DSurface::WindowBounds = RectangleStruct{0, 0, 800, 600};
	Game::CanStretchBlit = false;
	Game::PlayMovie("w15mfull", -1, 0, 1, 0, 0);
	Check("movie: not stretched", Log.Runs.size() == 7 && Same(Log.Runs[3].Area, 160, 100, 320, 200)
		&& Same(Log.Runs[4].Area, 160, 100, 320, 200) && Same(Log.Runs[5].Area, 160, 100, 320, 200)
		&& Same(Log.Runs[6].Area, 160, 100, 320, 200));
	// The library refuses a file that is not a movie: nothing more.
	Order.clear();
	Game::PlayMovie("w15mbad", -1, 1, 1, 1, 0);
	Check("movie: VQA refused", Order.empty());
	// The device's format back: 2 x 2 = 4 bytes a block, 4 x 22,050 =
	// 88,200 a second, 2 x 8 = 16 bits; each format change stops the
	// buffer and plays it again, looping.
	Check("movie: the device's format", primaryBuffer.Restored.FormatTag == 1 && primaryBuffer.Restored.Channels == 2
		&& primaryBuffer.Restored.SamplesPerSec == 22050 && primaryBuffer.Restored.BlockAlign == 4
		&& primaryBuffer.Restored.AvgBytesPerSec == 88200 && primaryBuffer.Restored.BitsPerSample == 16
		&& primaryBuffer.Stops == 2 * Log.Restores && primaryBuffer.Plays.size() == static_cast<std::size_t>(primaryBuffer.Stops)
		&& primaryBuffer.Plays[0] == Platform::DSBPLAY_LOOPING);
	Platform::PrimaryBuffer = nullptr;
	TickClock::Base = savedBase;
}

// --- 0x5BF390 ---------------------------------------------------------------------

void TestSidebarMovie()
{
	Scope scope;
	Library library;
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
		Opened(player);
		Check("sidebar: a VQA movie on the sidebar surface", dynamic_cast<VQMovieHandle *>(movie) != nullptr
			&& player->Target == &TheSidebar && Log.Opened == Names{ClipName});
		Check("sidebar: placed", Same(player->Source, 597, 299, 200, 100) && Same(player->Area, 597, 299, 200, 100));
		Check("sidebar: the line callback", player->Subtitles != nullptr
			&& player->Subtitles->Callback == &Game::ShowSubtitleLine);
		Check("sidebar: pausing", movie->State);
	}
	Game::PlayMovieInSidebar(1, false);
	if (Game::InGameMovies.Count == 2) {
		Opened(static_cast<VQAPlayer *>(Game::InGameMovies.Items[1]->Player));
	}
	Check("sidebar: a second, not pausing", Game::InGameMovies.Count == 2 && !Game::InGameMovies.Items[1]->State
		&& Log.Opened.size() == 2);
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
	WriteMovie(ClipName, W16m::Blank(200, 100, 50));
	WriteMovie(DeepName, W16m::Blank(200, 100, 50, 4));
	WriteMovie(SmallName, W16m::Blank(0x13F, 0xC7, 15));
	WriteMovie(FullName, W16m::Blank(0x140, 0xC8, 15));
	WriteMovie(WideName, W16m::Blank(336, 210, 15));
	WriteFile(BadName);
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
	for (char const * name : {ClipName, DeepName, SmallName, FullName, WideName, BadName, SideName}) {
		std::remove(name);
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
