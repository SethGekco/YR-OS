// The VQA player's movie callbacks, which read the playing player
// (Game::CurrentVQA, 0xABF3F4): LockTarget (0x5BF850), UnlockTarget
// (0x5BF8B0), BlitFrame (0x5BF8C0) and FlipFrame (0x5BF950). Expected
// values by hand from the disassembly:
// - LockTarget: the target (+0x08) locked at (0, 0) (slot 23), then asked
//   its height (slot 32), pitch (slot 29) and bytes a pixel (slot 28), in
//   that order; the movie (+0x00) gets the draw buffer (0x759EB0) with no
//   buffer, the pitch over the bytes a pixel (idiv: toward zero), the
//   height and Source's corner (+0x24, +0x28); the lock's pixels are the
//   answer whatever the draw buffer answered.
// - UnlockTarget: a jump to the target's unlock (slot 24), nothing else.
// - BlitFrame: nothing with option 15; else the window's client corner
//   (GetClientRect on 0xB73550, ClientToScreen of the rectangle's first two
//   ints) and the primary surface (0x887308) given Source (the player's
//   own rectangle, +0x24) of the target at Area (+0x34) moved by the
//   corner, flags 0 and 1 (slot 2).
// - FlipFrame: nothing with option 15; else the hidden surface (0x88730C)
//   given Source of the target at Source (the same rectangle passed as
//   both, flags 0 and 1); then, with subtitles (+0x48) that have lines
//   (+0x00), their picture (+0x10) asked its rectangle (slot 30) and
//   copied onto the hidden surface at ((hidden width - its width) / 2,
//   rounded toward zero by cdq/sub/sar; hidden height - its height),
//   flags 1 and 1, the hidden surface asked its width (slot 31) before its
//   height (slot 32); last the hidden surface's Source copied to Area at
//   the corner on the primary surface, as BlitFrame does.
// The surfaces record what they are asked in one list, in turn. The movie
// LockTarget points at the draw buffer is a w16m plain movie
// (tests/w16m_vqafixture.h) opened from memory (its draw buffer needs the
// library's handle): its 8 x 4 picture is in 8-bit colour, so the draw
// offset is y times the width plus x.
// VERIFIES 0x5BF850
// VERIFIES 0x5BF8B0
// VERIFIES 0x5BF8C0
// VERIFIES 0x5BF950
#include "game/globals.h"
#include "graphics/surface.h"
#include "movie/movie.h"
#include "movie/moviesubtitles.h"
#include "movie/vqaclass.h"
#include "movie/vqalibrary.h"
#include "movie/vqaplayer.h"
#include "platform/windowops.h"
#include "runtime/vectorclass.h"

#include "w16m_vqafixture.h"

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

using Names = std::vector<std::string>;

// What the surfaces and the window were asked, in turn.
Names Order;

struct Blit
{
	RectangleStruct To;
	RectangleStruct const * ToPointer;
	Surface * Source;
	RectangleStruct From;
	RectangleStruct const * FromPointer;
	bool A;
	bool B;
};

bool Same(RectangleStruct const & r, int x, int y, int w, int h)
{
	return r.X == x && r.Y == y && r.Width == w && r.Height == h;
}

// A surface that records what it is asked; its pitch, bytes a pixel, lock
// answer and rectangle are the test's.
struct RecSurface : Surface
{
	RecSurface(char const * name, int width, int height) : Surface(width, height), Name(name) {}
	void * Lock(int x, int y) override
	{
		Order.push_back(Name + " lock " + std::to_string(x) + " " + std::to_string(y));
		return LockAnswer;
	}
	bool Unlock() override
	{
		Order.push_back(Name + " unlock");
		return true;
	}
	int GetBytesPerPixel() const override
	{
		Order.push_back(Name + " bytes");
		return Bytes;
	}
	int GetPitch() const override
	{
		Order.push_back(Name + " pitch");
		return Pitch;
	}
	int GetWidth() const override
	{
		Order.push_back(Name + " width");
		return Width;
	}
	int GetHeight() const override
	{
		Order.push_back(Name + " height");
		return Height;
	}
	RectangleStruct * GetRect(RectangleStruct * rect) const override
	{
		Order.push_back(Name + " rect");
		*rect = Rect;
		return rect;
	}
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool a,
		bool b) override
	{
		Order.push_back(Name + " copy");
		Blits.push_back(Blit{*toRect, toRect, source, *fromRect, fromRect, a, b});
		return true;
	}
	bool Fill(unsigned) override
	{
		Order.push_back(Name + " fill");
		return true;
	}
	std::string Name;
	int Pitch = 0;
	int Bytes = 0;
	void * LockAnswer = nullptr;
	RectangleStruct Rect{0, 0, 0, 0};
	std::vector<Blit> Blits;
};

// The window: GetClientRect answers ClientArea, ClientToScreen moves the
// point by (100, 50); both note the window and the point.
int TheWindow = 0;
LTRBStruct ClientArea{3, 4, 803, 604};

int ClientRect(void * window, LTRBStruct * rect)
{
	Order.push_back(window == &TheWindow ? "client rect" : "client rect of another window");
	*rect = ClientArea;
	return 1;
}

int ClientToScreen(void * window, Point2D * point)
{
	Order.push_back(std::string(window == &TheWindow ? "to screen " : "to screen of another window ")
		+ std::to_string(point->X) + " " + std::to_string(point->Y));
	point->X += 100;
	point->Y += 50;
	return 1;
}

// The surfaces the callbacks reach, lent for the test.
struct Scope
{
	Scope()
	{
		std::memcpy(SavedOptions, VQAClass::Options, sizeof(SavedOptions));
		VQAClass::ClearOptions();
		DSurface::Primary = &Primary;
		DSurface::Hidden = &Hidden;
		Game::hWnd = &TheWindow;
		Platform::ClientRectHandler = &ClientRect;
		Platform::ClientToScreenHandler = &ClientToScreen;
		Game::CurrentVQA = &Player;
		Player.Target = &Target;
		Player.Source = RectangleStruct{30, 10, 100, 50};
		Player.Area = RectangleStruct{200, 120, 100, 50};
		Order.clear();
	}
	~Scope()
	{
		std::memcpy(VQAClass::Options, SavedOptions, sizeof(SavedOptions));
		DSurface::Primary = SavedPrimary;
		DSurface::Hidden = SavedHidden;
		Game::hWnd = SavedWnd;
		Platform::ClientRectHandler = nullptr;
		Platform::ClientToScreenHandler = nullptr;
		Game::CurrentVQA = nullptr;
		// Neither is the player's to free.
		Player.Movie = nullptr;
		Player.Subtitles = nullptr;
	}
	unsigned char SavedOptions[3];
	Surface * SavedPrimary = DSurface::Primary;
	Surface * SavedHidden = DSurface::Hidden;
	void * SavedWnd = Game::hWnd;
	RecSurface Primary{"primary", 800, 600};
	RecSurface Hidden{"hidden", 641, 400};
	RecSurface Target{"target", 641, 400};
	VQAPlayer Player;
};

// --- 0x5BF850, 0x5BF8B0 -------------------------------------------------------------

void TestLock()
{
	Scope scope;
	// The movie: opened from memory (its handle is what the draw buffer
	// is set on).
	W16m::Use(W16m::Plain(5).Build());
	VQAClass movie("W27B25.VQA", 0, nullptr, nullptr, nullptr, -1, -1);
	movie.Config.StreamHandler = &W16m::StreamHandler;
	movie.Config.Unknown48 = 3;
	if (!movie.Open()) {
		Check("lock: the movie opened", false);
		return;
	}
	VQAHandle * const handle = movie.Handle;
	scope.Player.Movie = &movie;
	char pixels[16];
	RecSurface & target = scope.Target;
	target.LockAnswer = pixels;
	target.Pitch = 1282;
	target.Bytes = 2;
	Order.clear();
	// 1,282 / 2 = 641 across, 400 down, from (30, 10): the place inside,
	// so the handle takes the size and the offset 10 x 641 + 30 = 6,440.
	Check("lock: the pixels", VQAPlayer::LockTarget() == pixels);
	Check("lock: locked at (0, 0), then height, pitch, bytes",
		Order == Names{"target lock 0 0", "target height", "target pitch", "target bytes"});
	Check("lock: the movie's draw size", movie.DrawWidth == 641 && movie.DrawHeight == 400);
	Check("lock: the handle's place and size", handle->DrawX == 30 && handle->DrawY == 10 && handle->DrawWidth == 641
		&& handle->DrawHeight == 400 && handle->DrawOffset == 6440);
	// 1,000 / 3 is 333 (toward zero); Source at x 700, outside 333: the
	// draw buffer refuses the place (the handle keeps it, not the size),
	// and the pixels are the answer all the same.
	target.Pitch = 1000;
	target.Bytes = 3;
	scope.Player.Source = RectangleStruct{700, 5, 10, 10};
	Check("lock: refused place, the pixels still", VQAPlayer::LockTarget() == pixels);
	Check("lock: 333 across", movie.DrawWidth == 333 && movie.DrawHeight == 400 && handle->DrawX == 700
		&& handle->DrawY == 5 && handle->DrawWidth == 641 && handle->DrawOffset == 6440);
	// A lock that fails: null answered; the size is still asked and given
	// (a pitch of -801 bytes: -400 across, idiv toward zero).
	target.LockAnswer = nullptr;
	target.Pitch = -801;
	target.Bytes = 2;
	scope.Player.Source = RectangleStruct{1, 2, 3, 4};
	Order.clear();
	Check("lock: failed, null", VQAPlayer::LockTarget() == nullptr);
	Check("lock: failed, the rest the same",
		Order == Names{"target lock 0 0", "target height", "target pitch", "target bytes"}
		&& movie.DrawWidth == -400 && movie.DrawHeight == 400);
	Check("lock: the other surfaces untouched", scope.Primary.Blits.empty() && scope.Hidden.Blits.empty());

	// Unlock: the target's, nothing more.
	Order.clear();
	VQAPlayer::UnlockTarget();
	Check("unlock: the target", Order == Names{"target unlock"});
	scope.Player.Movie = nullptr;
	movie.Close();
}

// --- 0x5BF8C0 ---------------------------------------------------------------------

void TestBlit()
{
	Scope scope;
	VQAClass::SetOption(0xF);
	VQAPlayer::BlitFrame();
	Check("blit: option 15, nothing", Order.empty());
	VQAClass::ClearOptions();
	// The corner: (3, 4) of the client area to the screen, (103, 54);
	// Area (200, 120) moved there.
	VQAPlayer::BlitFrame();
	Check("blit: the corner, then the copy", Order == Names{"client rect", "to screen 3 4", "primary copy"});
	Check("blit: one copy to the screen", scope.Primary.Blits.size() == 1 && scope.Hidden.Blits.empty());
	if (scope.Primary.Blits.size() == 1) {
		Blit const & blit = scope.Primary.Blits[0];
		Check("blit: Area at the corner", Same(blit.To, 303, 174, 100, 50));
		Check("blit: Source of the target, flags 0 and 1", blit.Source == &scope.Target
			&& blit.FromPointer == &scope.Player.Source && Same(blit.From, 30, 10, 100, 50) && !blit.A && blit.B);
	}
}

// --- 0x5BF950 ---------------------------------------------------------------------

void TestFlip()
{
	Scope scope;
	VQAClass::SetOption(0xF);
	VQAPlayer::FlipFrame();
	Check("flip: option 15, nothing", Order.empty());
	VQAClass::ClearOptions();

	// No subtitles: Source to the hidden surface, then the hidden
	// surface's Source to the screen.
	VQAPlayer::FlipFrame();
	Check("flip: no subtitles", Order == Names{"hidden copy", "client rect", "to screen 3 4", "primary copy"});
	if (scope.Hidden.Blits.size() == 1 && scope.Primary.Blits.size() == 1) {
		Blit const & first = scope.Hidden.Blits[0];
		Check("flip: Source to Source on the hidden surface", first.ToPointer == &scope.Player.Source
			&& first.FromPointer == &scope.Player.Source && first.Source == &scope.Target
			&& Same(first.To, 30, 10, 100, 50) && !first.A && first.B);
		Blit const & last = scope.Primary.Blits[0];
		Check("flip: the hidden surface to the screen", Same(last.To, 303, 174, 100, 50) && last.Source == &scope.Hidden
			&& last.FromPointer == &scope.Player.Source && !last.A && last.B);
	} else {
		Check("flip: two copies", false);
	}

	// Subtitles without lines: the same; the picture is not asked.
	RecSurface picture("picture", 640, 255);
	picture.Rect = RectangleStruct{3, 4, 100, 30};
	MovieSubtitles subtitles;
	subtitles.Picture = &picture;
	scope.Player.Subtitles = &subtitles;
	Order.clear();
	VQAPlayer::FlipFrame();
	Check("flip: no lines", Order == Names{"hidden copy", "client rect", "to screen 3 4", "primary copy"});

	// With lines: the picture's rectangle (3, 4, 100 x 30) at
	// ((641 - 100) / 2, 400 - 30) = (270, 370), between the two copies.
	DynamicVectorClass<SubTitle *> lines;
	subtitles.Lines = &lines;
	scope.Hidden.Blits.clear();
	scope.Primary.Blits.clear();
	Order.clear();
	VQAPlayer::FlipFrame();
	Check("flip: the lines' order", Order == Names{"hidden copy", "picture rect", "hidden width", "hidden height",
		"hidden copy", "client rect", "to screen 3 4", "primary copy"});
	if (scope.Hidden.Blits.size() == 2) {
		Blit const & lines = scope.Hidden.Blits[1];
		Check("flip: the picture centred at the bottom", Same(lines.To, 270, 370, 100, 30) && lines.Source == &picture
			&& Same(lines.From, 3, 4, 100, 30) && lines.A && lines.B);
	} else {
		Check("flip: the picture copied", false);
	}
	Check("flip: then the screen", scope.Primary.Blits.size() == 1 && Same(scope.Primary.Blits[0].To, 303, 174, 100, 50));

	// A picture wider and taller than the hidden surface (100 x 50):
	// (100 - 141) / 2 = -20 (toward zero), 50 - 60 = -10.
	scope.Hidden.Width = 100;
	scope.Hidden.Height = 50;
	picture.Rect = RectangleStruct{0, 0, 141, 60};
	scope.Hidden.Blits.clear();
	VQAPlayer::FlipFrame();
	Check("flip: negative places", scope.Hidden.Blits.size() == 2 && Same(scope.Hidden.Blits[1].To, -20, -10, 141, 60));

	// The corner is the window's at each call: another client corner.
	ClientArea = LTRBStruct{-7, 9, 0, 0};
	scope.Primary.Blits.clear();
	VQAPlayer::FlipFrame();
	Check("flip: the corner asked again", scope.Primary.Blits.size() == 1
		&& Same(scope.Primary.Blits[0].To, 293, 179, 100, 50));
	ClientArea = LTRBStruct{3, 4, 803, 604};
}

} // namespace

int main()
{
	TestLock();
	TestBlit();
	TestFlip();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
