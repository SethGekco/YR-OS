// The owner-drawn static control's window procedure (wave 25b). Expected
// values by hand from the disassembly; the centred PCX picture from a twin
// screen PCX::BlitToSurface (0x6BA580, verified) draws on, and the
// animation interval from Static_Animation_Interval (0x6033F0, verified).
// The movie is a recording stand-in (the players' slots are pure).
// VERIFIES 0x6153E0
#include "w25w_od_world.h"

#include "graphics/shpstruct.h"
#include "movie/moviehandle.h"
#include "platform/wintimer.h"
#include "ui/pcx.h"

#include <cstring>

namespace {

using W25wOd::Check;

int MoviesDeleted = 0;

class Movie : public MovieHandle
{
public:
	~Movie() override { ++MoviesDeleted; }
	bool AdvanceFrame() override { return ++Advances, Advanced; }
	bool Waiting() override { return false; }
	void Pause(int pause) override { LastPause = pause; }
	void Stop() override {}
	bool FramesLeft() override { return PlayedOut; }
	void SetPosition(int, int) override {}
	void SeekToFrame(int frame) override { LastFrame = frame; }
	void InitSubtitles(SubtitleCallback) override {}
	int Timing() override { return 0; }
	void Blit() override { ++Blits; }
	bool Advanced = false;
	bool PlayedOut = false;
	int Advances = 0;
	int LastPause = -1;
	int LastFrame = -1;
	int Blits = 0;
};

unsigned short PixelAt(Surface & surface, int x, int y)
{
	auto const * const pixels = static_cast<unsigned char const *>(surface.Lock(0, 0));
	unsigned short value;
	std::memcpy(&value, pixels + (y * surface.GetWidth() + x) * 2, 2);
	surface.Unlock();
	return value;
}

void Fill(Surface & surface, unsigned short color)
{
	auto * const pixels = static_cast<unsigned char *>(surface.Lock(0, 0));
	for (int i = 0; i < surface.GetWidth() * surface.GetHeight(); ++i) {
		std::memcpy(pixels + i * 2, &color, 2);
	}
	surface.Unlock();
}

bool Same(Surface & a, Surface & b)
{
	for (int y = 0; y < a.GetHeight(); ++y) {
		for (int x = 0; x < a.GetWidth(); ++x) {
			if (PixelAt(a, x, y) != PixelAt(b, x, y)) {
				return false;
			}
		}
	}
	return true;
}

std::intptr_t Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return OwnerDraw::StaticHandlerProc(window, message, wParam, lParam);
}

unsigned Tick()
{
	return 1000;
}

void TestMessages()
{
	W25wOd::Reset();
	Platform::TickCountHandler = Tick;
	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 100, 100));
	W19a::Add(W19a::Handle(0), "Static", 0, W19a::Box(4, 2, 30, 20));
	void * const dialog = W19a::Handle(0);
	void * const label = W19a::Handle(1);
	Check(Send(label, 0x497, 0, 0) == 0 && W19a::Log.empty(), "not in Dialogs: 0, nothing");
	W25wOd::Enter(dialog, 0);
	OwnerDrawDialogElement * const element = W25wOd::Enter(label, 0);
	OwnerDraw::DialogProcs.Insert(label, std::uintptr_t{0x5150});

	element->StaticDrawMode = 3;
	Check(Send(label, 0x497, 0, 0) == 0 && element->StaticDrawMode == 0 && element->Word(0xAC) == 0xC
			&& element->Word(0xEC) == static_cast<int>(OwnerDraw::PrimaryTextColor),
		"0x497: text, 0xC, the primary colour");
	W19a::Log.clear();
	Send(label, 0x498, 0, 0x123456);
	Check(element->Word(0xEC) == 0x123456 && W19a::Since(0) == "invalidate w1 all 0\n", "0x498: a colour, invalidated");
	W19a::Log.clear();
	Send(label, 0x498, 0, 0x123456);
	Check(W19a::Log.empty(), "0x498: the same colour, not invalidated");
	Send(label, 0x498, 0, -1);
	Check(element->Word(0xEC) == static_cast<int>(OwnerDraw::PrimaryTextColor), "0x498: -1 is the primary colour");
	Send(label, 0x4B1, 0, 0x0000FF);
	Check(element->Byte(0xB4) == 1 && element->Word(0xB8) == 0xFF, "0x4B1: a background colour");
	W19a::Log.clear();
	Check(Send(label, 0x4B2, 0, 0) == 1 && W19a::Log.empty(), "0x4B2 without a picture: 1, nothing");

	// The animated shape (mode 4).
	SHPStruct shape{};
	shape.Frames = 7;
	Check(Send(label, 0x4D3, 0, 0) == 0 && !element->StaticAnimationRunning(), "0x4D3 without a shape: nothing");
	element->StaticShape = &shape;
	element->StaticDrawMode = 4;
	int const sets = Platform::Timer_Sets;
	Send(label, 0x4D3, 0, 0);
	Check(element->StaticAnimationRunning() && Platform::Timer_Sets == sets + 1 && Platform::Timer_Window == label
			&& Platform::Timer_ID == 0
			&& Platform::Timer_Delay == static_cast<unsigned>(OwnerDraw::Static_Animation_Interval(dialog, label)),
		"0x4D3: started on the dialog's interval");
	Send(label, 0x4D3, 0, 0);
	Check(Platform::Timer_Sets == sets + 1, "0x4D3: once");
	W19a::Log.clear();
	Send(label, 0x4D5, 0, 3);
	Check(element->StaticCurrentFrame() == 3 && W19a::Since(0) == "invalidate w1 all 1\n" && Send(label, 0x4D6, 0, 0) == 3,
		"0x4D5, 0x4D6: the frame");
	Send(label, 0x4D7, 0, reinterpret_cast<std::intptr_t>(dialog));
	Check(element->StaticFrameListener == dialog, "0x4D7: the listener");

	// The timer of a running shape: redrawn, the frame count known.
	element->SetStaticFrameCount(7);
	element->SetStaticLastFrameTick(0);
	element->SetStaticFrameDelayMs(999);
	W19a::Log.clear();
	Send(label, 0x113, 0, 0);
	Check(W19a::Since(0) == "invalidate w1 all 1\n", "timer, mode 4 running: redrawn");
	element->SetStaticFrameDelayMs(1000);
	W19a::Log.clear();
	Send(label, 0x113, 0, 0);
	Check(W19a::Log.empty(), "timer: not before the frame delay has passed");
	element->SetStaticFrameDelayMs(999);
	int const kills = Platform::Timer_Kills;
	Send(label, 0x4D4, 0, 0);
	Check(!element->StaticAnimationRunning() && Platform::Timer_Kills == kills + 1, "0x4D4: stopped");
	// Stopped with no frame count: the timer again, the frame count as its
	// elapse (quirk kept).
	element->SetStaticFrameCount(0);
	W19a::Log.clear();
	Send(label, 0x113, 0, 0);
	Check(W19a::Log.empty() && element->StaticFrameCount() == 7 && Platform::Timer_Kills == kills + 2
			&& Platform::Timer_Delay == 7,
		"timer, mode 4 stopped: the frame count kept and used as the elapse");
	element->StaticDrawMode = 2;
	Send(label, 0x4D5, 0, 5);
	Check(element->StaticCurrentFrame() == 3 && Send(label, 0x4D6, 0, 0) == -1, "0x4D5, 0x4D6 only in mode 4");
	W19a::Log.clear();
	Send(label, 0x113, 0, 0);
	Check(W19a::Since(0) == "invalidate w1 all 1\n" && Platform::Timer_Kills == kills + 3, "timer, mode 2: redrawn once");
	element->StaticShape = nullptr;

	// The typewriter (mode 1).
	element->StaticDrawMode = 1;
	element->StaticTextRevealDelay = 40;
	W19a::Log.clear();
	Send(label, 0x4EE, 0, 0);
	Check(element->StaticAnimationRunning() && element->StaticTextRevealCount == 1 && Platform::Timer_Delay == 40
			&& W19a::Since(0) == "invalidate w1 all 0\n",
		"0x4EE: the typewriter started");
	W19a::Log.clear();
	Send(label, 0x113, 0, 0);
	Check(W19a::Since(0) == "invalidate w1 all 1\n", "timer, mode 1: the next step");

	// The movie messages.
	auto * movie = new Movie;
	element->StaticMovie = movie;
	Send(label, 0x4E0, 0, 0);
	Check(movie->LastPause == 1, "0x4E0: paused");
	Send(label, 0x4E1, 0, 0);
	Check(movie->LastPause == 0, "0x4E1: going on");
	Send(label, 0x4F0, 0, 0);
	Check(movie->Blits == 1, "0x4F0: blitted");
	Send(label, 0x4E3, 1, 0);
	Check(element->StaticLoopMovie == 1, "0x4E3: looping");
	movie->Advanced = true;
	W19a::Log.clear();
	Send(label, 0x113, 0x65, 0);
	Check(movie->Advances == 1 && W19a::Since(0) == "invalidate w1 all 0\n" && element->StaticMovie == movie,
		"movie timer: a frame, invalidated");
	movie->PlayedOut = true;
	movie->Advanced = false;
	W19a::Log.clear();
	Send(label, 0x113, 0x65, 0);
	Check(movie->LastFrame == 1 && W19a::Log.empty() && element->StaticMovie == movie, "movie timer: looped to frame 1");
	Send(label, 0x4E3, 0, 0);
	int const killsBefore = Platform::Timer_Kills;
	Send(label, 0x113, 0x65, 0);
	Check(MoviesDeleted == 1 && element->StaticMovie == nullptr && Platform::Timer_Kills == killsBefore + 1,
		"movie timer: played out, deleted");
	element->StaticMovie = new Movie;
	element->StaticMovieAuxHandle = new Movie;
	Send(label, 0x4E2, 0, 0);
	Check(MoviesDeleted == 3 && element->StaticMovie == nullptr && element->StaticMovieAuxHandle == nullptr, "0x4E2: both deleted");
	// A movie that cannot be found: the timer killed before and after.
	BSurface screen(60, 40);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &screen;
	int const killsNow = Platform::Timer_Kills;
	element->StaticMovie = new Movie;
	Send(label, 0x4E4, 0, reinterpret_cast<std::intptr_t>("w25w_none.vqa"));
	Check(MoviesDeleted == 4 && element->StaticMovie == nullptr && Platform::Timer_Kills == killsNow + 2,
		"0x4E4: no such movie");
	Send(label, 0x4DF, static_cast<std::uintptr_t>(-1), 0);
	Check(Platform::Timer_Kills == killsNow + 2, "0x4DF: a negative index refused");
	DSurface::Alternate = savedAlternate;

	// Other messages go to the control's own procedure.
	W19a::Log.clear();
	Send(label, 0x4E5, 2, 0);
	Send(label, 0x201, 1, 0);
	Check(W19a::Since(0) == "call 0x5150 w1 0x4E5 0x2\ncall 0x5150 w1 0x201 0x1\n", "others: the old procedure");

	// WM_DESTROY: the timers and movies, then the old procedure.
	element->StaticDrawMode = 4;
	element->StaticMovie = new Movie;
	int const killsAtEnd = Platform::Timer_Kills;
	W19a::Log.clear();
	Send(label, 2, 0, 0);
	Check(MoviesDeleted == 5 && Platform::Timer_Kills == killsAtEnd + 2 && W19a::Since(0) == "call 0x5150 w1 0x2 0x0\n",
		"WM_DESTROY: the frame timer, the movie, the old procedure");
	element->StaticDrawMode = 1;
	element->SetStaticAnimationRunning(false);
	Send(label, 2, 0, 0);
	Check(Platform::Timer_Kills == killsAtEnd + 3, "WM_DESTROY: a stopped typewriter's timer not killed");

	Platform::TickCountHandler = nullptr;
	W25wOd::Uninstall();
}

void TestPaint()
{
	W25wOd::Reset();
	Platform::TickCountHandler = Tick;
	W19a::Add(nullptr, "Static", 0, W19a::Box(4, 2, 19, 9)); // the client area 19 by 9
	void * const label = W19a::Handle(0);
	OwnerDrawDialogElement * element = W25wOd::Enter(label, 0);
	BSurface screen(40, 30);
	BSurface twin(40, 30);
	for (int y = 0; y < 30; ++y) {
		for (int x = 0; x < 40; ++x) {
			unsigned short const value = static_cast<unsigned short>(y * 40 + x);
			auto * const pixels = static_cast<unsigned char *>(screen.Lock(0, 0));
			std::memcpy(pixels + (y * 40 + x) * 2, &value, 2);
			screen.Unlock();
		}
	}
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &screen;

	element->SetSkipDraw(true);
	Check(Send(label, 0xF, 0, 0) == 0 && W19a::Since(0) == "validate w0 all\n" && element->CacheSurface == nullptr,
		"SkipDraw: validated only");
	element->SetSkipDraw(false);
	auto * const movie = new Movie;
	element->StaticMovie = movie;
	W19a::Log.clear();
	Check(Send(label, 0xF, 0, 0) == 0 && W19a::Since(0) == "validate w0 all\n" && element->CacheSurface == nullptr,
		"a movie: validated only");
	delete movie;
	element->StaticMovie = nullptr;

	// Mode 0 without text: the screen under the control kept (the client
	// area's ends plus one: 20 by 10 from 4,2), nothing drawn.
	int const count = OwnerDraw::CacheSurfaceCount;
	W19a::Log.clear();
	Send(label, 0xF, 0, 0);
	Surface * const picture = element->CacheSurface;
	Check(picture != nullptr && picture->GetWidth() == 20 && picture->GetHeight() == 10
			&& OwnerDraw::CacheSurfaceCount == count + 1 && W19a::Since(0) == "validate w0 all\n",
		"paint: the picture made, 20 by 10");
	Check(PixelAt(*picture, 0, 0) == 2 * 40 + 4 && PixelAt(*picture, 19, 9) == 11 * 40 + 23, "paint: the screen under it");

	// The background colour of 0x4B1: the display rectangle (19 by 9)
	// filled with the pixel of blue 0xFF (5-6-5: 0x001F).
	element->SetByte(0xB4, 1);
	element->SetWord(0xB8, 0x00FF0000);
	Send(label, 0xF, 0, 0);
	Check(PixelAt(screen, 4, 2) == 0x001F && PixelAt(screen, 22, 10) == 0x001F && PixelAt(screen, 23, 10) == 10 * 40 + 23
			&& PixelAt(screen, 4, 11) == 11 * 40 + 4,
		"paint: the background filled");
	element->SetByte(0xB4, 0);

	// Mode 2: the saved picture back, the PCX picture (8 by 4) centred on
	// the place (19 by 9: 5 and 2 in), magenta its key.
	RectangleStruct const all{0, 0, 40, 30};
	twin.CopyFromPart(&all, &screen, &all, false, true);
	BSurface image(8, 4);
	Fill(image, 0x1234);
	unsigned short const magenta = 0xF81F;
	auto * const pixels = static_cast<unsigned char *>(image.Lock(0, 0));
	std::memcpy(pixels, &magenta, 2);
	image.Unlock();
	element->ControlImage = &image;
	element->StaticDrawMode = 2;
	element->SetStaticLastFrameTick(0);
	element->SetStaticFrameDelayMs(999);
	W19a::Log.clear();
	Send(label, 0xF, 0, 0);
	RectangleStruct const place{4, 2, 19, 9};
	RectangleStruct const saved{0, 0, 19, 9};
	twin.CopyFromPart(&place, picture, &saved, false, true);
	RectangleStruct const where{4 + 5, 2 + 2, 8, 4};
	PCX::Instance.BlitToSurface(&where, &twin, &image, magenta);
	Check(Same(screen, twin) && W19a::Since(0) == "validate w0 all\n", "paint mode 2: as the twin");
	Check(PixelAt(screen, 4, 2) == 2 * 40 + 4 && PixelAt(screen, 10, 4) == 0x1234 && PixelAt(screen, 9, 4) == PixelAt(*picture, 5, 2),
		"paint mode 2: the background back, the picture centred, its key left out");
	// Before the frame delay has passed nothing is drawn.
	element->SetStaticFrameDelayMs(1000);
	Fill(screen, 0x0F0F);
	Send(label, 0xF, 0, 0);
	Check(PixelAt(screen, 10, 4) == 0x0F0F, "paint mode 2: not before the delay");
	element->ControlImage = nullptr;

	// 0x4B2: the saved picture put back.
	W19a::Log.clear();
	Check(Send(label, 0x4B2, 0, 0) == 1 && PixelAt(screen, 4, 2) == 2 * 40 + 4 && PixelAt(screen, 23, 11) == 11 * 40 + 23
			&& PixelAt(screen, 24, 11) == 0x0F0F && W19a::Since(0) == "invalidate w0 all 0\n",
		"0x4B2: the picture back (20 by 10), 1");

	// WM_SIZE: the picture freed (made again at the next paint).
	W19a::Log.clear();
	Send(label, 5, 0, 0);
	Check(element->CacheSurface == nullptr && W19a::Since(0) == "invalidate w0 all 0\n", "WM_SIZE: the picture freed");
	OwnerDraw::CacheSurfaceCount = count;

	DSurface::Alternate = savedAlternate;
	Platform::TickCountHandler = nullptr;
	W25wOd::Uninstall();
}

} // namespace

int main()
{
	TestMessages();
	TestPaint();
	if (W25wOd::Failures != 0) {
		std::printf("%d failures\n", W25wOd::Failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
