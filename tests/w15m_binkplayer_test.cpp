// The Bink movie player (movie/binkplayer.h), wave 15b, middle range, over
// the Bink shim's handlers (platform/bink.h): a fake movie whose frame
// number BinkNextFrame moves on (back to 1 after the last, as Bink does),
// surfaces that record their locks, copies and fills, and the real
// subtitles (movie/moviesubtitles.h, wave 16v: a subtitles file written in
// the test's own directory, or lines and a picture given to the object
// Load made). Expected values by hand from the disassembly (the centring
// and clipping sums are worked in the comments).
#include "w13s_ddraw.h"

#include "audio/audiocontroller.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "mix/mixfileclass.h"
#include "movie/binkplayer.h"
#include "movie/moviesubtitles.h"
#include "platform/bink.h"
#include "platform/com.h"
#include "platform/dsound.h"
#include "platform/file.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "ui/inputmanagerclass.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <new>
#include <string>
#include <vector>

#include <sys/stat.h>
#include <unistd.h>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// --- The Bink shim's handlers ------------------------------------------------

struct Copy
{
	void * Dest;
	int Pitch;
	unsigned Height;
	unsigned X;
	unsigned Y;
	unsigned Flags;
	unsigned Frame;
};

struct BinkLog
{
	Platform::BinkMovie Movie{};
	bool OpenAnswers = true;
	std::string OpenedName;
	void const * OpenedSource = nullptr;
	unsigned OpenFlags = 0;
	int Opens = 0;
	int Closes = 0;
	int Errors = 0;
	std::vector<int> Volumes;
	void * TypeAskedOf = reinterpret_cast<void *>(1);
	int SoundSystems = 0;
	void * (*SoundOpen)(unsigned long) = nullptr;
	unsigned long SoundParam = 0;
	std::vector<unsigned> Gotos;
	std::vector<int> Pauses;
	int DoFrames = 0;
	std::vector<Copy> Copies;
	// BinkWait's answers in turn; 1 (too early) once they run out.
	std::deque<int> Waits;
	int WaitCalls = 0;
	// Called by BinkDoFrame (the Escape key put in during a play).
	void (*OnFrame)() = nullptr;
	// Bytes read from the handle BinkOpen got (the mix path).
	std::string ReadAtHandle;
};

BinkLog Log;

void InstallBink()
{
	Log = BinkLog{};
	Log.Movie = Platform::BinkMovie{100, 60, 3, 1, 0, 30, 1};
	Platform::BinkOpenHandler = [](void const * source, unsigned flags) -> Platform::BinkMovie * {
		++Log.Opens;
		Log.OpenedSource = source;
		Log.OpenFlags = flags;
		if ((flags & Platform::BinkFileHandle) != 0) {
			int const handle = static_cast<int>(reinterpret_cast<std::intptr_t>(source));
			char bytes[4] = {};
			unsigned got = 0;
			Platform::File_Read(handle, bytes, 3, got);
			Log.ReadAtHandle.assign(bytes, got);
		} else {
			Log.OpenedName = static_cast<char const *>(source);
		}
		return Log.OpenAnswers ? &Log.Movie : nullptr;
	};
	Platform::BinkCloseHandler = [](Platform::BinkMovie * movie) {
		Check("close: the movie opened", movie == &Log.Movie);
		++Log.Closes;
	};
	Platform::BinkGetErrorHandler = []() -> char const * {
		++Log.Errors;
		return "none";
	};
	Platform::BinkSetSoundSystemHandler = [](void * (*open)(unsigned long), unsigned long param) -> int {
		++Log.SoundSystems;
		Log.SoundOpen = open;
		Log.SoundParam = param;
		return 1;
	};
	Platform::BinkSetVolumeHandler = [](Platform::BinkMovie *, int volume) { Log.Volumes.push_back(volume); };
	Platform::BinkDDSurfaceTypeHandler = [](void * surface) -> int {
		Log.TypeAskedOf = surface;
		return 10;
	};
	Platform::BinkGotoHandler = [](Platform::BinkMovie *, unsigned frame, int flags) {
		Log.Gotos.push_back(frame);
		Log.Gotos.push_back(static_cast<unsigned>(flags));
	};
	Platform::BinkPauseHandler = [](Platform::BinkMovie *, int pause) -> int {
		Log.Pauses.push_back(pause);
		return pause;
	};
	Platform::BinkNextFrameHandler = [](Platform::BinkMovie * movie) {
		movie->FrameNum = movie->FrameNum >= movie->Frames ? 1 : movie->FrameNum + 1;
	};
	Platform::BinkCopyToBufferHandler = [](Platform::BinkMovie * movie, void * dest, int pitch, unsigned height,
											unsigned x, unsigned y, unsigned flags) -> int {
		Log.Copies.push_back(Copy{dest, pitch, height, x, y, flags, movie->FrameNum});
		return 0;
	};
	Platform::BinkDoFrameHandler = [](Platform::BinkMovie *) -> int {
		++Log.DoFrames;
		if (Log.OnFrame != nullptr) {
			Log.OnFrame();
		}
		return 0;
	};
	Platform::BinkWaitHandler = [](Platform::BinkMovie *) -> int {
		++Log.WaitCalls;
		if (Log.Waits.empty()) {
			return 1;
		}
		int const answer = Log.Waits.front();
		Log.Waits.pop_front();
		return answer;
	};
}

void RemoveBink()
{
	Platform::BinkOpenHandler = nullptr;
	Platform::BinkCloseHandler = nullptr;
	Platform::BinkGetErrorHandler = nullptr;
	Platform::BinkSetSoundSystemHandler = nullptr;
	Platform::BinkSetVolumeHandler = nullptr;
	Platform::BinkDDSurfaceTypeHandler = nullptr;
	Platform::BinkGotoHandler = nullptr;
	Platform::BinkPauseHandler = nullptr;
	Platform::BinkNextFrameHandler = nullptr;
	Platform::BinkCopyToBufferHandler = nullptr;
	Platform::BinkDoFrameHandler = nullptr;
	Platform::BinkWaitHandler = nullptr;
}

// --- Surfaces ----------------------------------------------------------------

struct Blit
{
	RectangleStruct To;
	Surface * Source;
	RectangleStruct From;
	bool A;
	bool B;
};

struct FillCall
{
	RectangleStruct Rect;
	unsigned Color;
};

// A surface of the size given that records its locks, copies and fills.
struct RecSurface : Surface
{
	RecSurface(int width, int height) : Surface(width, height) {}
	void * Lock(int x, int y) override
	{
		++Locks;
		LockedAt = Point2D{x, y};
		return LockFails ? nullptr : Pixels;
	}
	bool Unlock() override
	{
		++Unlocks;
		return true;
	}
	int GetPitch() const override { return Width * 2; }
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool a,
		bool b) override
	{
		Blits.push_back(Blit{*toRect, source, *fromRect, a, b});
		return true;
	}
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Fills.push_back(FillCall{rect, color});
		return true;
	}
	char Pixels[16] = {};
	bool LockFails = false;
	int Locks = 0;
	int Unlocks = 0;
	Point2D LockedAt{-1, -1};
	std::vector<Blit> Blits;
	std::vector<FillCall> Fills;
};

// The primary surface: a DSurface over a host-memory DirectDraw surface
// that records the copies made onto it.
struct RecPrimary : DSurface
{
	explicit RecPrimary(FakeDDSurface * surface) : DSurface(surface) {}
	void * Lock(int x, int y) override
	{
		(void)x;
		(void)y;
		++Locks;
		return Pixels;
	}
	bool Unlock() override { return true; }
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool a,
		bool b) override
	{
		Blits.push_back(Blit{*toRect, source, *fromRect, a, b});
		return true;
	}
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Fills.push_back(FillCall{rect, color});
		return true;
	}
	char Pixels[16] = {};
	int Locks = 0;
	std::vector<Blit> Blits;
	std::vector<FillCall> Fills;
};

bool Same(RectangleStruct const & r, int x, int y, int w, int h)
{
	return r.X == x && r.Y == y && r.Width == w && r.Height == h;
}

// --- The subtitles ----------------------------------------------------------------

// The subtitles file (in the test's own directory, see main): `text` in
// UTF-16LE after the byte-order mark.
void WriteSubtitles(char const * text)
{
	std::FILE * const file = std::fopen("subtitlemd.txt", "wb");
	if (file == nullptr) {
		std::printf("FAIL cannot write subtitlemd.txt\n");
		++failures;
		return;
	}
	unsigned char const mark[2] = {0xFF, 0xFE};
	std::fwrite(mark, 1, 2, file);
	for (char const * c = text; *c != 0; ++c) {
		unsigned char const unit[2] = {static_cast<unsigned char>(*c), 0};
		std::fwrite(unit, 1, 2, file);
	}
	std::fclose(file);
}

// One line of `LooseName`'s entry, shown at once.
char const LooseSubtitles[] = "BeginMovie w15mloose\n<Time=00:00:00:00, Text=\"Hi\">\nEndMovie\n";

// A line of `time` (1/60 s) appended to `lines` (the subtitles free it).
SubTitle * AddLine(DynamicVectorClass<SubTitle *> * lines, unsigned time)
{
	SubTitle * const line = new SubTitle;
	line->Time = time;
	lines->AddItem(line);
	return line;
}

// Lines (a new, empty vector: the player's Free deletes it), a picture
// and the two rectangles given to the subtitles Load made for `player`
// (no subtitles file: none of their own). The picture is the test's: it
// is taken back before the player frees the subtitles.
struct Given
{
	Given(BinkPlayer & player, Surface * picture, RectangleStruct drawn, RectangleStruct previous)
		: Player(player)
	{
		MovieSubtitles * const subtitles = player.Subtitles;
		if (subtitles == nullptr) {
			std::printf("FAIL no subtitles to give to\n");
			++failures;
			return;
		}
		subtitles->Lines = new DynamicVectorClass<SubTitle *>(0, nullptr);
		Lines = subtitles->Lines;
		subtitles->Picture = picture;
		subtitles->Drawn = drawn;
		subtitles->Previous = previous;
	}
	~Given()
	{
		if (Player.Subtitles != nullptr) {
			Player.Subtitles->Picture = nullptr;
			Player.Subtitles->Lines = Lines;
		}
	}
	Given(Given const &) = delete;
	Given & operator=(Given const &) = delete;
	BinkPlayer & Player;
	DynamicVectorClass<SubTitle *> * Lines = nullptr;
};

// The callback the subtitles are given.
void LineCallback(SubTitle const *) {}

// The primary surface Open reads unchecked (its DirectDraw surface, +0x1C:
// a null primary faults in the executable): one without a DirectDraw
// surface, so the type is asked of null.
DSurface NoScreen(static_cast<Platform::IDirectDrawSurface *>(nullptr));

// Everything the player reads that other code owns, saved and restored.
struct Scope
{
	Scope()
	{
		InstallBink();
		DSurface::Primary = &NoScreen;
		DSurface::Hidden = nullptr;
		DSurface::IsFocused = true;
		GameOptionsClass::Instance.VoiceVolume = 0.5f;
		BinkPlayer::LastVolume = 0.0f;
		Audio::Device = nullptr;
		Game::hWnd = nullptr;
		Platform::ClientRectHandler = nullptr;
		Platform::ClientToScreenHandler = nullptr;
	}
	~Scope()
	{
		RemoveBink();
		DSurface::Primary = SavedPrimary;
		DSurface::Hidden = SavedHidden;
		DSurface::IsFocused = SavedFocus;
		GameOptionsClass::Instance.VoiceVolume = SavedVoice;
		Audio::Device = SavedDevice;
		Game::hWnd = SavedWindow;
		Platform::ClientRectHandler = nullptr;
		Platform::ClientToScreenHandler = nullptr;
		Platform::PeekWindowMessageHandler = nullptr;
		Platform::SleepHandler = nullptr;
		InputManagerClass::Instance = SavedInput;
	}
	Surface * SavedPrimary = DSurface::Primary;
	Surface * SavedHidden = DSurface::Hidden;
	bool SavedFocus = DSurface::IsFocused;
	float SavedVoice = GameOptionsClass::Instance.VoiceVolume;
	AudioDeviceTag * SavedDevice = Audio::Device;
	void * SavedWindow = Game::hWnd;
	InputManagerClass * SavedInput = InputManagerClass::Instance;
};

// A loose movie file in the working directory (removed at the end).
char const LooseName[] = "w15mloose.bik";
char const MixName[] = "w15mbink.mix";

void WriteFile(char const * name, char const * bytes)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file == nullptr) {
		std::printf("FAIL cannot write %s\n", name);
		++failures;
		return;
	}
	std::fwrite(bytes, 1, std::strlen(bytes), file);
	std::fclose(file);
}

// The client corner (0, 0) of an 800 x 600 client area, on the screen at
// (100, 50).
void WindowAt100x50()
{
	Platform::ClientRectHandler = [](void *, LTRBStruct * rect) -> int {
		*rect = LTRBStruct{0, 0, 800, 600};
		return 1;
	};
	Platform::ClientToScreenHandler = [](void *, Point2D * point) -> int {
		point->X += 100;
		point->Y += 50;
		return 1;
	};
}

// --- 0x432690 ----------------------------------------------------------------

// No handler opens a movie: the shim's "no movie" answer.
void TestNoMovie()
{
	Scope scope;
	RemoveBink();
	BinkPlayer player("w15mnone.bik");
	Check("no movie: nothing open", player.Movie == nullptr && player.File == -1 && player.Subtitles == nullptr);
	Check("no movie: the fields as constructed", !player.CannotSkip && player.Target == nullptr
		&& Same(player.Area, 0, 0, 0, 0) && player.Playing && !player.FrameDue && player.LastFrame == 0);
	// Play answers at once (InputManagerClass::Instance null: untouched).
	InputManagerClass::Instance = nullptr;
	int const pumped = MessagePumpCount;
	player.Play();
	Check("no movie: Play does nothing", MessagePumpCount == pumped);

	// With handlers: the reason asked, no subtitles read.
	InstallBink();
	Log.OpenAnswers = false;
	BinkPlayer failed("w15mnone.bik");
	Check("no movie: the error asked", Log.Errors == 1 && failed.Subtitles == nullptr && Log.Volumes.empty());
	failed.Play();
	Check("no movie: Play asks the error again", Log.Errors == 2);
}

// Centred: on Hidden with lines to show, else on the window's client area.
void TestCentred()
{
	Scope scope;
	RecSurface hidden(301, 201);
	DSurface::Hidden = &hidden;

	// Lines (the subtitles file has the movie's entry): (301 - 100) / 2 =
	// 100, (201 - 60) / 2 = 70.
	WriteSubtitles(LooseSubtitles);
	{
		BinkPlayer player(LooseName);
		Check("centred: on Hidden", player.Target == &hidden && Same(player.Area, 100, 70, 100, 60));
		Check("centred: the subtitles read for the name", player.Subtitles != nullptr
			&& player.Subtitles->Lines != nullptr && player.Subtitles->Lines->Count == 1
			&& player.Subtitles->Picture != nullptr);
		Check("centred: a primary surface without a DirectDraw surface, the type asked of null",
			Log.TypeAskedOf == nullptr && player.SurfaceType == 10);
	}

	// Hidden smaller than the movie: (50 - 100) / 2 = -25 and (40 - 60) / 2
	// = -10, clipped to {0, 0, 50, 40}.
	RecSurface small(50, 40);
	DSurface::Hidden = &small;
	{
		BinkPlayer player(LooseName);
		Check("centred: clipped to Hidden", player.Target == &small && Same(player.Area, 0, 0, 50, 40));
	}

	// Subtitles without lines, and none: the primary surface, centred in
	// the client area {10, 20, 810, 620}: (800 - 100) / 2 = 350,
	// (600 - 60) / 2 = 270.
	FakeDDSurface screen(640, 480);
	RecPrimary primary(&screen);
	DSurface::Primary = &primary;
	Platform::ClientRectHandler = [](void *, LTRBStruct * rect) -> int {
		*rect = LTRBStruct{10, 20, 810, 620};
		return 1;
	};
	// (Subtitles without lines: Load answers an object for every name.)
	std::remove("subtitlemd.txt");
	{
		BinkPlayer player(LooseName);
		Check("centred: no lines, on the screen", player.Target == &primary && Same(player.Area, 350, 270, 100, 60)
			&& player.Subtitles != nullptr && player.Subtitles->Lines == nullptr);
		Check("centred: the primary surface's type", Log.TypeAskedOf == &screen && player.SurfaceType == 10);
	}
	// No client area (GetClientRect fails): the executable reads the
	// stack's words. Only FIX BinkClientRectZero takes the area as empty:
	// (0 - 100) / 2 = -50 and (0 - 60) / 2 = -30, clipped: width 100 - 50 =
	// 50, height 60 - 30 = 30.
	if constexpr (Fixes::Enabled) {
		// FIX BinkClientRectZero
		Platform::ClientRectHandler = nullptr;
		BinkPlayer player(LooseName);
		Check("centred: no client area", Same(player.Area, 0, 0, 50, 30));
	}
}

// --- 0x4326C0, 0x432750 --------------------------------------------------------

void TestOpenLoose()
{
	Scope scope;
	static AudioDeviceTag device;
	struct FakeDirectSound : Platform::IDirectSound
	{
		unsigned Release() override { return 0; }
		int CreateSoundBuffer(Platform::BufferDesc const *, Platform::IDirectSoundBuffer **, void *) override { return 0; }
		int GetCaps(Platform::Caps *) override { return 0; }
		int SetCooperativeLevel(void *, unsigned) override { return 0; }
	};
	static FakeDirectSound directSound;
	Audio::Device = &device;
	Platform::DirectSound = &directSound; // Audio::DirectSound (0x40A7A0) answers it
	Log.Movie.FrameRate = 2997;
	Log.Movie.FrameRateDiv = 100;
	RecSurface target(640, 400);
	BinkPlayer player(LooseName, &target);
	Check("loose: opened by name", Log.Opens == 1 && Log.OpenedName == LooseName && Log.OpenFlags == 0
		&& player.Movie == &Log.Movie && player.File == -1);
	Check("loose: the sound through DirectSound", Log.SoundSystems == 1
		&& Log.SoundOpen == &Platform::Bink_Open_Direct_Sound
		&& Log.SoundParam == reinterpret_cast<unsigned long>(static_cast<Platform::IDirectSound *>(&directSound)));
	// 0.5 * 32768.
	Check("loose: the voice volume", Log.Volumes.size() == 1 && Log.Volumes[0] == 16384
		&& BinkPlayer::LastVolume == 0.5f);
	// 2997 / 100 = 29 frames a second: 60 / 29 = 2.
	Check("loose: the frame time", player.FrameTime == 2);
	Check("loose: at the surface's corner", player.Target == &target && Same(player.Area, 0, 0, 100, 60));
	Check("loose: the surface type", player.SurfaceType == 10 && Log.TypeAskedOf == nullptr);

	// Opened again: what was open is closed first, LastFrame forgotten.
	player.LastFrame = 9;
	Log.Movie.Width = 700;
	Log.Movie.Height = 500;
	Check("loose: again", player.Open(LooseName) && Log.Closes == 1 && Log.Opens == 2 && player.LastFrame == 0);
	Check("loose: clipped to the surface", Same(player.Area, 0, 0, 640, 400));

	// Without a sound device no sound system is set.
	Audio::Device = nullptr;
	Check("loose: no device", Log.SoundSystems == 2 && player.Open(LooseName) && Log.SoundSystems == 2);
	Platform::DirectSound = nullptr;
}

void TestOpenMix()
{
	Scope scope;
	// The archive's body starts at 8; the movie at 4 in it: byte 12.
	WriteFile(MixName, "headers-....MOVIE-BYTES");
	CRCEngine crc;
	MixHeaderData headers[1] = {{static_cast<int>(crc("CLIP.BIK", 8)), 4, 11}};
	MixFileClass archive;
	archive.FileName = MixName;
	archive.CountFiles = 1;
	archive.Headers = headers;
	archive.FileStartOffset = 8;
	MixFileClass::MIXes.AddTail(&archive);

	RecSurface target(640, 400);
	{
		BinkPlayer player("clip.bik", &target);
		Check("mix: opened by handle", player.Movie == &Log.Movie && player.File != -1
			&& Log.OpenFlags == Platform::BinkFileHandle);
		Check("mix: the handle at the movie", Log.ReadAtHandle == "MOV"
			&& Log.OpenedSource == reinterpret_cast<void const *>(static_cast<std::intptr_t>(player.File)));
		player.Close();
		Check("mix: Close closes the handle", player.File == -1 && player.Movie == nullptr && Log.Closes == 1);
	}
	Check("mix: nothing left to close", Log.Closes == 1);

	// The archive's file missing: no handle, no movie.
	archive.FileName = "w15mnone.mix";
	{
		BinkPlayer player("clip.bik", &target);
		Check("mix: no archive file", player.Movie == nullptr && player.File == -1 && Log.Opens == 1
			&& Log.Errors == 1);
	}
	// In no archive and no file.
	{
		BinkPlayer player("other.bik", &target);
		Check("mix: nowhere", !player.Open("other.bik") && Log.Opens == 1 && Log.Errors == 3);
	}

	archive.Unlink();
	archive.FileName = nullptr;
	archive.Headers = nullptr;
	std::remove(MixName);
}

// --- 0x432700, 0x432A60 ----------------------------------------------------------

void TestCloseAndDestroy()
{
	Scope scope;
	RecSurface target(640, 400);
	{
		BinkPlayer player(LooseName, &target);
		Check("destroy: subtitles read", player.Subtitles != nullptr);
		AddLine(Given(player, nullptr, RectangleStruct{0, 0, 0, 0}, RectangleStruct{0, 0, 0, 0}).Lines, 0);
	}
	Check("destroy: the movie closed", Log.Closes == 1);

	BinkPlayer player(LooseName, &target);
	player.Close();
	Check("close: everything", player.Subtitles == nullptr && player.Movie == nullptr && player.File == -1
		&& Log.Closes == 2);
	player.Close();
	Check("close: twice is nothing", player.Subtitles == nullptr && Log.Closes == 2);
}

// --- 0x432AB0 --------------------------------------------------------------------

void TestSetPosition()
{
	Scope scope;
	RecSurface target(640, 400);
	BinkPlayer player(LooseName, &target);
	player.SetPosition(20, 30);
	Check("position: inside", Same(player.Area, 20, 30, 100, 60));
	// 100 + (-30 - 0) = 70, 60 + (-20 - 0) = 40.
	player.SetPosition(-30, -20);
	Check("position: left and top cut", Same(player.Area, 0, 0, 70, 40));
	// 640 - 600 = 40, 400 - 380 = 20.
	player.SetPosition(600, 380);
	Check("position: right and bottom cut", Same(player.Area, 600, 380, 40, 20));
	player.SetPosition(700, 10);
	Check("position: off the right", Same(player.Area, 0, 0, 0, 0));
	player.SetPosition(-100, 0);
	Check("position: off the left", Same(player.Area, 0, 0, 0, 0));
	player.SetPosition(10, -60);
	Check("position: off the top", Same(player.Area, 0, 0, 0, 0));
	player.SetPosition(639, 399);
	Check("position: one pixel", Same(player.Area, 639, 399, 1, 1));
	RecSurface empty(0, 400);
	player.Target = &empty;
	player.SetPosition(0, 0);
	Check("position: an empty surface", Same(player.Area, 0, 0, 0, 0));
}

// --- The small ones ------------------------------------------------------------------

void TestGoToFrame()
{
	Scope scope;
	RecSurface target(640, 400);
	BinkPlayer player(LooseName, &target);
	player.LastFrame = 5;
	player.GoToFrame(7);
	Check("goto: frame 7 with 1", Log.Gotos.size() == 2 && Log.Gotos[0] == 7 && Log.Gotos[1] == 1
		&& player.LastFrame == 0);
}

void TestFrameMilliseconds()
{
	Scope scope;
	RecSurface target(640, 400);
	BinkPlayer player(LooseName, &target);
	// 30 a second: 1000 / 30 = 33; 2997 / 100 = 29: 1000 / 29 = 34.
	Check("milliseconds: 30 a second", player.FrameMilliseconds() == 33);
	Log.Movie.FrameRate = 2997;
	Log.Movie.FrameRateDiv = 100;
	Check("milliseconds: 29.97 a second", player.FrameMilliseconds() == 34);
	// Below one frame a second the executable divides by zero.
	if constexpr (Fixes::Enabled) {
		// FIX BinkFrameMsZeroRate
		Log.Movie.FrameRate = 50;
		Check("milliseconds: half a frame a second, 0", player.FrameMilliseconds() == 0);
		Log.Movie.FrameRateDiv = 0;
		Check("milliseconds: no divisor, 0", player.FrameMilliseconds() == 0);
		Log.Movie.FrameRateDiv = 100;
	}
}

void TestSetSubtitleCallback()
{
	Scope scope;
	RecSurface target(640, 400);
	BinkPlayer bare(LooseName, &target);
	bare.Subtitles->Free();
	delete bare.Subtitles;
	bare.Subtitles = nullptr;
	bare.SetSubtitleCallback(&LineCallback);
	Check("callback: without subtitles nothing", bare.Subtitles == nullptr);
	BinkPlayer player(LooseName, &target);
	player.SetSubtitleCallback(&LineCallback);
	Check("callback: given to the subtitles", player.Subtitles != nullptr
		&& player.Subtitles->Callback == &LineCallback);
}

void TestPause()
{
	Scope scope;
	RecSurface target(640, 400);
	BinkPlayer player(LooseName, &target);
	player.Pause(true);
	player.Pause(false);
	Check("pause: 1 then 0", Log.Pauses.size() == 2 && Log.Pauses[0] == 1 && Log.Pauses[1] == 0);
}

void TestIsDone()
{
	Scope scope;
	RecSurface target(640, 400);
	BinkPlayer player(LooseName, &target);
	Log.Movie.FrameNum = 2;
	player.LastFrame = 1;
	Check("done: frame 2 of 3", !player.IsDone());
	Log.Movie.FrameNum = 3;
	Check("done: the frame count reached", player.IsDone());
	Log.Movie.FrameNum = 1;
	player.LastFrame = 3;
	Check("done: back below the last shown", player.IsDone());
	player.LastFrame = 1;
	Check("done: the same frame again", !player.IsDone());
}

void TestCheckFrameDue()
{
	Scope scope;
	RecSurface target(640, 400);
	BinkPlayer player(LooseName, &target);
	Log.Waits = {1};
	Check("due: Bink's answer passed on", player.CheckFrameDue() == 1);
	Check("due: too early", !player.FrameDue);
	Log.Waits = {0};
	Check("due: Bink's 0 passed on", player.CheckFrameDue() == 0);
	Check("due: set", player.FrameDue);
	Log.Waits = {1};
	player.CheckFrameDue();
	Check("due: never cleared here", player.FrameDue);
}

// --- 0x432E40 ------------------------------------------------------------------------

void TestDrawFrame()
{
	Scope scope;
	RecSurface target(640, 400);
	BinkPlayer player(LooseName, &target);
	player.SetPosition(20, 30);
	Log.Volumes.clear();

	// Too early: nothing.
	Log.Waits = {1};
	Check("frame: too early", !player.DrawFrame(&target, 5, 6) && Log.DoFrames == 0 && target.Locks == 0);
	Check("frame: the volume unchanged", Log.Volumes.empty());

	// Due: one frame decoded and copied at (5, 6), the next one too early.
	Log.Waits = {0, 1};
	Check("frame: drawn", player.DrawFrame(&target, 5, 6));
	Check("frame: one decoded", Log.DoFrames == 1 && Log.Copies.size() == 1);
	Copy const & copy = Log.Copies[0];
	Check("frame: copied into the locked pixels", copy.Dest == target.Pixels && copy.Pitch == 1280
		&& copy.Height == 400 && copy.X == 5 && copy.Y == 6 && copy.Flags == 10 && copy.Frame == 1);
	Check("frame: locked at the corner, unlocked", target.Locks == 1 && target.LockedAt.X == 0
		&& target.LockedAt.Y == 0 && target.Unlocks == 1);
	Check("frame: the last frame shown, the next one on", player.LastFrame == 1 && Log.Movie.FrameNum == 2);

	// Two frames due: both, the last shown is the second.
	Log.Waits = {0, 0, 1};
	Check("frame: two", player.DrawFrame(&target, 5, 6) && Log.DoFrames == 3 && player.LastFrame == 3
		&& Log.Movie.FrameNum == 1);

	// FrameDue: no first wait asked, the flag cleared.
	player.FrameDue = true;
	int const waits = Log.WaitCalls;
	Log.Waits = {1};
	Check("frame: due already", player.DrawFrame(&target, 5, 6) && !player.FrameDue && Log.DoFrames == 4
		&& Log.WaitCalls == waits + 1);

	// The voice volume changed: 0.25 * 32768 = 8192, stored.
	GameOptionsClass::Instance.VoiceVolume = 0.25f;
	Log.Waits = {1};
	player.DrawFrame(&target, 5, 6);
	Check("frame: the new volume", Log.Volumes.size() == 1 && Log.Volumes[0] == 8192
		&& BinkPlayer::LastVolume == 0.25f);

	// The lock fails: nothing copied, the frame still moves on.
	target.LockFails = true;
	Log.Waits = {0, 1};
	std::size_t const copies = Log.Copies.size();
	unsigned const before = Log.Movie.FrameNum;
	Check("frame: no pixels", player.DrawFrame(&target, 5, 6) && Log.Copies.size() == copies
		&& target.Unlocks == 4 && player.LastFrame == before);
	target.LockFails = false;
}

void TestDrawFrameFocus()
{
	Scope scope;
	RecSurface target(640, 400);
	BinkPlayer player(LooseName, &target);
	player.SetPosition(20, 30);

	// The focus lost: paused once.
	DSurface::IsFocused = false;
	Log.Waits = {1};
	player.DrawFrame(&target, 0, 0);
	Check("focus: lost, paused", !player.Playing && Log.Pauses.size() == 1 && Log.Pauses[0] == 1);
	Log.Waits = {1};
	player.DrawFrame(&target, 0, 0);
	Check("focus: still lost, nothing more", Log.Pauses.size() == 1 && Log.Copies.empty());

	// Back: resumed, the current frame copied whole at the area's corner.
	DSurface::IsFocused = true;
	Log.Waits = {1};
	player.DrawFrame(&target, 0, 0);
	Check("focus: back, resumed", player.Playing && Log.Pauses.size() == 2 && Log.Pauses[1] == 0);
	Check("focus: the frame again", Log.Copies.size() == 1 && Log.Copies[0].X == 20 && Log.Copies[0].Y == 30
		&& Log.Copies[0].Flags == (10u | Platform::BinkCopyAll) && Log.DoFrames == 0);

	// On the primary surface: at the window's place, (100, 50) further.
	FakeDDSurface screen(640, 480);
	RecPrimary primary(&screen);
	DSurface::Primary = &primary;
	player.Target = &primary;
	WindowAt100x50();
	player.Playing = false;
	Log.Waits = {1};
	player.DrawFrame(&primary, 0, 0);
	Check("focus: on the screen", Log.Copies.size() == 2 && Log.Copies[1].X == 120 && Log.Copies[1].Y == 80
		&& Log.Copies[1].Dest == primary.Pixels);
}

// The subtitles around a frame. The area {20, 30, 100, 60}; the picture
// 80 x 16; the line drawn at {5, 2, 40, 10} of it, the line before at
// {3, 1, 50, 12}.
void TestDrawFrameSubtitles()
{
	Scope scope;
	RecSurface picture(80, 16);
	RecSurface target(640, 400);
	BinkPlayer player(LooseName, &target);
	Given given(player, &picture, RectangleStruct{5, 2, 40, 10}, RectangleStruct{3, 1, 50, 12});
	// A line due at 2 (shown at frame 1 times FrameTime 2) and one at 5
	// (not yet at frame 2's 4). Without a font the line drawn only fills
	// the old place on the picture (MovieSubtitles::DrawLine): Drawn and
	// Previous stay.
	SubTitle * const first = AddLine(given.Lines, 2);
	AddLine(given.Lines, 5);
	player.SetPosition(20, 30);

	// The picture changed: the old line erased at {3 + (100 - 80) / 2 +
	// 20, 1 + (60 - 16) + 30} = {33, 75}, the frame copied whole, the new
	// line drawn at {20 + 5 + 10, 30 + 2 + 44} = {35, 76}.
	Log.Waits = {0, 1};
	player.DrawFrame(&target, 0, 0);
	Check("subtitles: the line due at time 2", player.Subtitles->NextLine == 1
		&& player.Subtitles->CurrentLine == first && picture.Fills.size() == 1
		&& Same(picture.Fills[0].Rect, 5, 2, 40, 10));
	Check("subtitles: erased", target.Fills.size() == 1 && Same(target.Fills[0].Rect, 33, 75, 50, 12)
		&& target.Fills[0].Color == 0);
	Check("subtitles: the whole frame", Log.Copies.size() == 1
		&& Log.Copies[0].Flags == (10u | Platform::BinkCopyAll));
	Check("subtitles: drawn", target.Blits.size() == 1 && Same(target.Blits[0].To, 35, 76, 40, 10)
		&& target.Blits[0].Source == &picture && Same(target.Blits[0].From, 5, 2, 40, 10) && target.Blits[0].A
		&& target.Blits[0].B);

	// Unchanged: not erased, the changes copied, drawn again. Frame 2:
	// time 4, before the next line.
	Log.Waits = {0, 1};
	player.DrawFrame(&target, 0, 0);
	Check("subtitles: unchanged", player.Subtitles->NextLine == 1 && target.Fills.size() == 1
		&& Log.Copies.size() == 2 && Log.Copies[1].Flags == 10 && target.Blits.size() == 2);
}

// --- 0x433040 ------------------------------------------------------------------------

void TestUpdate()
{
	Scope scope;
	RecSurface target(640, 400);
	BinkPlayer player(LooseName, &target);
	player.SetPosition(20, 30);
	Log.Waits = {0, 1};
	Check("update: drawn at the area", player.Update() && Log.Copies.size() == 1 && Log.Copies[0].X == 20
		&& Log.Copies[0].Y == 30 && target.Locks == 1);
	Log.Waits = {1};
	Check("update: too early", !player.Update() && Log.Copies.size() == 1);
}

// --- 0x433060 ------------------------------------------------------------------------

void TestRedraw()
{
	Scope scope;
	RecSurface picture(80, 16);
	RecSurface target(640, 400);
	BinkPlayer player(LooseName, &target);
	Given given(player, &picture, RectangleStruct{5, 2, 40, 10}, RectangleStruct{3, 1, 50, 12});
	player.SetPosition(20, 30);
	player.Redraw();
	Check("redraw: erased, copied whole, drawn", target.Fills.size() == 1 && Log.Copies.size() == 1
		&& Log.Copies[0].X == 20 && Log.Copies[0].Y == 30 && Log.Copies[0].Flags == (10u | Platform::BinkCopyAll)
		&& target.Unlocks == 1 && target.Blits.size() == 1);
	Check("redraw: no frame decoded", Log.DoFrames == 0 && Log.Movie.FrameNum == 1);

	// The lock fails: erased and drawn all the same.
	target.LockFails = true;
	player.Redraw();
	Check("redraw: no pixels", Log.Copies.size() == 1 && target.Fills.size() == 2 && target.Blits.size() == 2);

	// On the primary surface: the window's place, the subtitles there.
	FakeDDSurface screen(640, 480);
	RecPrimary primary(&screen);
	DSurface::Primary = &primary;
	player.Target = &primary;
	WindowAt100x50();
	player.Redraw();
	Check("redraw: on the screen", Log.Copies.size() == 2 && Log.Copies[1].X == 120 && Log.Copies[1].Y == 80
		&& primary.Blits.size() == 1 && Same(primary.Blits[0].To, 35, 76, 40, 10));
}

// --- 0x4331F0 ------------------------------------------------------------------------

void TestDrawCurrent()
{
	Scope scope;
	RecSurface picture(80, 16);
	RecSurface target(640, 400);
	RecSurface other(320, 200);
	BinkPlayer player(LooseName, &target);
	Given given(player, &picture, RectangleStruct{5, 2, 40, 10}, RectangleStruct{3, 1, 50, 12});
	player.DrawCurrent(&other, 7, 8, false);
	Check("current: the changes at (7, 8), not erased", Log.Copies.size() == 1 && Log.Copies[0].X == 7
		&& Log.Copies[0].Y == 8 && Log.Copies[0].Flags == 10 && Log.Copies[0].Height == 200
		&& Log.Copies[0].Pitch == 640 && other.Fills.empty() && other.Blits.size() == 1 && target.Locks == 0);
	player.DrawCurrent(&other, 7, 8, true);
	Check("current: whole, erased", Log.Copies.size() == 2 && Log.Copies[1].Flags == (10u | Platform::BinkCopyAll)
		&& other.Fills.size() == 1 && other.Blits.size() == 2);
}

// --- 0x433270 ------------------------------------------------------------------------

void TestDrawSubtitles()
{
	Scope scope;
	RecSurface picture(80, 16);
	RecSurface target(640, 400);
	BinkPlayer player(LooseName, &target);
	Given given(player, &picture, RectangleStruct{5, 2, 40, 10}, RectangleStruct{0, 0, 0, 0});
	player.SetPosition(20, 30);
	MovieSubtitles & fields = *player.Subtitles;

	player.DrawSubtitles(&target);
	Check("draw: centred at the bottom", target.Blits.size() == 1 && Same(target.Blits[0].To, 35, 76, 40, 10));
	// 81 wide: (100 - 81) / 2 = 9; 121 wide: (100 - 121) / 2 = -10 (toward
	// zero, not -11).
	RecSurface odd(81, 16);
	fields.Picture = &odd;
	player.DrawSubtitles(&target);
	RecSurface wide(121, 16);
	fields.Picture = &wide;
	player.DrawSubtitles(&target);
	Check("draw: halves toward zero", target.Blits.size() == 3 && target.Blits[1].To.X == 34
		&& target.Blits[2].To.X == 15 && target.Blits[2].Source == &wide);
	fields.Drawn.Width = 0;
	player.DrawSubtitles(&target);
	fields.Drawn = RectangleStruct{5, 2, 40, 0};
	player.DrawSubtitles(&target);
	fields.Drawn = RectangleStruct{5, 2, 40, 10};
	fields.Lines = nullptr;
	player.DrawSubtitles(&target);
	Check("draw: nothing drawn, no line or no lines", target.Blits.size() == 3);

	BinkPlayer bare(LooseName, &target);
	bare.DrawSubtitles(&target);
	Check("draw: subtitles without lines", target.Blits.size() == 3);
	bare.Subtitles->Free();
	delete bare.Subtitles;
	bare.Subtitles = nullptr;
	bare.DrawSubtitles(&target);
	Check("draw: without subtitles", target.Blits.size() == 3);
}

// --- 0x433330 ------------------------------------------------------------------------

void TestEraseSubtitles()
{
	Scope scope;
	RecSurface picture(80, 16);
	RecSurface target(640, 400);
	BinkPlayer player(LooseName, &target);
	Given given(player, &picture, RectangleStruct{0, 0, 0, 0}, RectangleStruct{3, 1, 50, 12});
	player.SetPosition(20, 30);
	MovieSubtitles & fields = *player.Subtitles;

	player.EraseSubtitles(&target);
	Check("erase: filled with 0", target.Fills.size() == 1 && Same(target.Fills[0].Rect, 33, 75, 50, 12)
		&& target.Fills[0].Color == 0 && target.Blits.empty());
	RecSurface wide(121, 20);
	fields.Picture = &wide;
	player.EraseSubtitles(&target);
	// 3 - 10 + 20 = 13; 1 + 40 + 30 = 71.
	Check("erase: a wider picture", target.Fills.size() == 2 && Same(target.Fills[1].Rect, 13, 71, 50, 12));
	fields.Previous.Height = 0;
	player.EraseSubtitles(&target);
	fields.Previous = RectangleStruct{3, 1, 0, 12};
	player.EraseSubtitles(&target);
	fields.Previous = RectangleStruct{3, 1, 50, 12};
	fields.Lines = nullptr;
	player.EraseSubtitles(&target);
	Check("erase: nothing to erase", target.Fills.size() == 2);
}

// --- 0x432C70 ------------------------------------------------------------------------

// The window's messages: those queued are answered by PeekMessage (taken
// when asked to remove).
std::deque<Platform::Message> Queue;

void InstallQueue()
{
	Queue.clear();
	Platform::PeekWindowMessageHandler = [](Platform::Message * message, void *, unsigned, unsigned,
											 unsigned remove) -> int {
		if (Queue.empty()) {
			return 0;
		}
		*message = Queue.front();
		if ((remove & 1) != 0) {
			Queue.pop_front();
		}
		return 1;
	};
	Platform_TranslatedMessages().clear();
	Platform_DispatchedMessages().clear();
}

// Bink says each frame is due once, then too early: one frame per
// DrawFrame.
void OneFramePerStep()
{
	Platform::BinkWaitHandler = [](Platform::BinkMovie *) -> int { return Log.WaitCalls++ % 2; };
}

void TestPlay()
{
	Scope scope;
	static InputManagerClass input;
	InputManagerClass::Instance = &input;
	InstallQueue();
	FakeDDSurface screen(640, 480);
	RecPrimary primary(&screen);
	DSurface::Primary = &primary;
	WindowAt100x50();
	RecSurface target(640, 400);

	// To the end: frames 1 and 2 drawn, each copied to the screen; frame 3
	// is the frame count, which ends the play before it is drawn.
	{
		BinkPlayer player(LooseName, &target);
		player.SetPosition(20, 30);
		OneFramePerStep();
		input.Put(0x41);
		int const pumped = MessagePumpCount;
		player.Play();
		Check("play: two frames", Log.DoFrames == 2 && Log.Copies.size() == 2 && player.LastFrame == 2
			&& Log.Movie.FrameNum == 3);
		Check("play: copied to the screen", primary.Blits.size() == 2 && Same(primary.Blits[0].To, 120, 80, 100, 60)
			&& primary.Blits[0].Source == &target && Same(primary.Blits[0].From, 20, 30, 100, 60)
			&& !primary.Blits[0].A && primary.Blits[0].B);
		Check("play: the pump counted per step", MessagePumpCount == pumped + 2);
		Check("play: the keys cleared", input.Check() == 0);
	}

	// A message first: translated and dispatched, then the frames.
	{
		Log.Movie.FrameNum = 1;
		Log.DoFrames = 0;
		Log.WaitCalls = 0;
		Platform::Message message{};
		message.Id = 0x200;
		message.WParam = 7;
		Queue.push_back(message);
		BinkPlayer player(LooseName, &target);
		OneFramePerStep();
		int const pumped = MessagePumpCount;
		player.Play();
#ifndef _WIN32
	// Not on Windows (wave 28d): there the call is the real one (a null window, or real sockets).
		Check("play: the message handled", Queue.empty() && Platform_TranslatedMessages().size() == 1
			&& Platform_DispatchedMessages().size() == 1 && Platform_DispatchedMessages()[0].Id == 0x200
			&& Platform_DispatchedMessages()[0].WParam == 7);
#endif
		Check("play: then the frames", Log.DoFrames == 2 && MessagePumpCount == pumped + 3);
	}

	// WM_QUIT ends it before any frame.
	{
		Log.Movie.FrameNum = 1;
		Log.DoFrames = 0;
		Platform::Message quit{};
		quit.Id = 0x12;
		Queue.push_back(quit);
		BinkPlayer player(LooseName, &target);
		OneFramePerStep();
		player.Play();
#ifndef _WIN32
	// Not on Windows (wave 28d): there the call is the real one (a null window, or real sockets).
		Check("play: WM_QUIT", Log.DoFrames == 0 && Queue.empty() && Platform_DispatchedMessages().size() == 1);
#endif
	}

	// Escape (let go: 0x81B) during the first frame ends it after that
	// frame; not when the movie cannot be skipped.
	Log.OnFrame = []() {
		if (Log.DoFrames == 1) {
			InputManagerClass::Instance->Put(0x81B);
		}
	};
	{
		Log.Movie.FrameNum = 1;
		Log.DoFrames = 0;
		Log.WaitCalls = 0;
		BinkPlayer player(LooseName, &target);
		OneFramePerStep();
		player.Play();
		Check("play: Escape", Log.DoFrames == 1 && player.LastFrame == 1 && input.Check() == 0);
	}
	{
		Log.Movie.FrameNum = 1;
		Log.DoFrames = 0;
		Log.WaitCalls = 0;
		BinkPlayer player(LooseName, &target);
		player.CannotSkip = true;
		OneFramePerStep();
		player.Play();
		Check("play: Escape ignored", Log.DoFrames == 2 && player.LastFrame == 2 && input.Check() == 0);
	}
	Log.OnFrame = nullptr;

	// Another key is taken and the play goes on.
	{
		Log.Movie.FrameNum = 1;
		Log.DoFrames = 0;
		Log.WaitCalls = 0;
		Log.OnFrame = []() {
			if (Log.DoFrames == 1) {
				InputManagerClass::Instance->Put(0x41);
			}
		};
		BinkPlayer player(LooseName, &target);
		OneFramePerStep();
		player.Play();
		Check("play: another key", Log.DoFrames == 2);
		Log.OnFrame = nullptr;
	}

	// On the primary surface: drawn at the window's place, nothing copied.
	{
		Log.Movie.FrameNum = 1;
		Log.DoFrames = 0;
		Log.WaitCalls = 0;
		Log.Copies.clear();
		primary.Blits.clear();
		BinkPlayer player(LooseName, &primary);
		player.SetPosition(20, 30);
		OneFramePerStep();
		player.Play();
		Check("play: on the screen", Log.Copies.size() == 2 && Log.Copies[0].X == 120 && Log.Copies[0].Y == 80
			&& Log.Copies[0].Dest == primary.Pixels && primary.Blits.empty());
	}

	// The focus lost during the first frame (four frames this time): step
	// 2 pauses the movie and draws frame 2; step 3 waits 33 ms first, then
	// draws frame 3, the movie still paused.
	{
		static std::vector<unsigned> sleeps;
		sleeps.clear();
		Platform::SleepHandler = [](unsigned milliseconds) { sleeps.push_back(milliseconds); };
		Log.Movie.FrameNum = 1;
		Log.Movie.Frames = 4;
		Log.DoFrames = 0;
		Log.WaitCalls = 0;
		Log.Pauses.clear();
		Log.OnFrame = []() { DSurface::IsFocused = false; };
		BinkPlayer player(LooseName, &target);
		OneFramePerStep();
		player.Play();
		Check("play: the focus lost", Log.Pauses.size() == 1 && Log.Pauses[0] == 1 && sleeps.size() == 1
			&& sleeps[0] == 33 && !player.Playing && Log.DoFrames == 3);
		Log.OnFrame = nullptr;
		Log.Movie.Frames = 3;
		DSurface::IsFocused = true;
	}
}

} // namespace

int main()
{
	// The test's files in a directory of its own: the subtitles file has a
	// fixed name that other tests write too.
	mkdir("w15m_binkplayer.d", 0755);
	if (chdir("w15m_binkplayer.d") != 0) {
		std::printf("FAIL cannot enter w15m_binkplayer.d\n");
		return 1;
	}
	WriteFile(LooseName, "BIK");

	// VERIFIES 0x432690
	TestNoMovie();
	TestCentred();
	// VERIFIES 0x4326C0
	TestOpenLoose();
	// VERIFIES 0x432750
	TestOpenMix();
	// VERIFIES 0x432700
	// VERIFIES 0x432A60
	TestCloseAndDestroy();
	// VERIFIES 0x432AB0
	TestSetPosition();
	// VERIFIES 0x432BD0
	TestGoToFrame();
	// VERIFIES 0x432BF0
	TestFrameMilliseconds();
	// VERIFIES 0x432C10
	TestSetSubtitleCallback();
	// VERIFIES 0x432C30
	TestPause();
	// VERIFIES 0x432C50
	TestIsDone();
	// VERIFIES 0x433020
	TestCheckFrameDue();
	// VERIFIES 0x432E40
	TestDrawFrame();
	TestDrawFrameFocus();
	if constexpr (Fixes::Enabled) {
		// FIX SubtitleDrawNoFont: without a font the executable calls
		// through null; the case is the fixed build's.
		TestDrawFrameSubtitles();
	}
	// VERIFIES 0x433040
	TestUpdate();
	// VERIFIES 0x433060
	TestRedraw();
	// VERIFIES 0x4331F0
	TestDrawCurrent();
	// VERIFIES 0x433270
	TestDrawSubtitles();
	// VERIFIES 0x433330
	TestEraseSubtitles();
	// VERIFIES 0x432C70
	TestPlay();

	std::remove(LooseName);
	std::remove("subtitlemd.txt");
	if (chdir("..") == 0) {
		rmdir("w15m_binkplayer.d");
	}
	return failures == 0 ? 0 : 1;
}
