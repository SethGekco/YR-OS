// Wave 21b (middle range): the main menu's Bink movie animation
// (MSBinkAnim, shell/msanim): the constructor, the destructor and the
// slots 4 to 8.
//
// Expected values by hand from the disassembly. The movie goes through the
// platform's Bink stand-ins: BinkOpen answers a three-frame movie of 100 x
// 60 (the file is a loose one, written in this test's own directory
// w21m_msbinkanim.d), BinkWait answers from a list (1, too early, when it
// is empty), BinkNextFrame steps the frame number, BinkClose is counted.
// The surfaces record their copies (CopyFromPart) and the frames copied
// into them; another animation in the list records its Draw calls.
// VERIFIES 0x5CC760
// VERIFIES 0x5CC820
// VERIFIES 0x5CEC70
// VERIFIES 0x5CC8A0
// VERIFIES 0x5CC970
// VERIFIES 0x5CC850
// VERIFIES 0x5CC880
// VERIFIES 0x5CCA10
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "movie/binkplayer.h"
#include "platform/bink.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "shell/msanim.h"

#include <cstdint>
#include <cstdio>
#include <deque>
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

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

// --- Bink ---------------------------------------------------------------------

Platform::BinkMovie Movie{100, 60, 3, 1, 0, 30, 1};
std::deque<int> Waits;
int Opens = 0;
int Closes = 0;
std::vector<unsigned> CopiedFrames; // BinkCopyToBuffer: the frame number
std::vector<unsigned> CopiedAt;     // and x, y

void InstallBink()
{
	Platform::BinkOpenHandler = [](void const *, unsigned) -> Platform::BinkMovie * {
		++Opens;
		return &Movie;
	};
	Platform::BinkCloseHandler = [](Platform::BinkMovie *) { ++Closes; };
	Platform::BinkGetErrorHandler = []() -> char const * { return "none"; };
	Platform::BinkSetVolumeHandler = [](Platform::BinkMovie *, int) {};
	Platform::BinkDDSurfaceTypeHandler = [](void *) -> int { return 10; };
	Platform::BinkPauseHandler = [](Platform::BinkMovie *, int pause) -> int { return pause; };
	Platform::BinkNextFrameHandler = [](Platform::BinkMovie * movie) { ++movie->FrameNum; };
	Platform::BinkCopyToBufferHandler = [](Platform::BinkMovie * movie, void *, int, unsigned, unsigned x, unsigned y,
											unsigned) -> int {
		CopiedFrames.push_back(movie->FrameNum);
		CopiedAt.push_back(x);
		CopiedAt.push_back(y);
		return 0;
	};
	Platform::BinkDoFrameHandler = [](Platform::BinkMovie *) -> int { return 0; };
	Platform::BinkWaitHandler = [](Platform::BinkMovie *) -> int {
		if (Waits.empty()) {
			return 1;
		}
		int const answer = Waits.front();
		Waits.pop_front();
		return answer;
	};
}

// --- surfaces and another animation ---------------------------------------------

struct Blit
{
	RectangleStruct To;
	Surface * Source;
	RectangleStruct From;
	bool A;
	bool B;
};

struct RecSurface : Surface
{
	RecSurface(int width, int height) : Surface(width, height) {}
	void * Lock(int, int) override { return Pixels; }
	bool Unlock() override { return true; }
	int GetPitch() const override { return Width * 2; }
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool a,
		bool b) override
	{
		Blits.push_back(Blit{*toRect, source, *fromRect, a, b});
		return true;
	}
	char Pixels[16] = {};
	std::vector<Blit> Blits;
};

struct Other : MSAnim
{
	std::vector<RectangleStruct> Clips;
	std::vector<Surface *> Surfaces;
	void Draw(Surface * surface, RectangleStruct const * clip) override
	{
		Surfaces.push_back(surface);
		Clips.push_back(clip != nullptr ? *clip : RectangleStruct{-1, -1, -1, -1});
	}
};

RecSurface Background(640, 480);
RecSurface Screen(640, 480);
RecSurface Target(640, 480);

void TestNoMovie()
{
	DynamicVectorClass<MSAnim *> others;
	RectangleStruct const rect{10, 20, 100, 60};
	MSBinkAnim anim(Wstring(""), &Target, &others, rect, false);
	Check("no movie: fields", anim.Player == nullptr && anim.X == 10 && anim.Y == 20 && anim.Visible
		&& anim.Target == &Target && Same(anim.Rect, rect) && anim.Others == &others && !anim.Keep
		&& anim.Timer.TimeLeft == 0 && anim.Timer.StartTime >= 0 && Opens == 0);
	RectangleStruct dirty{1, 2, 3, 4};
	Check("no movie: update answers true", anim.Update(&Screen, &dirty) && Same(dirty, RectangleStruct{1, 2, 3, 4}));
	Check("no movie: null surface answers false", !anim.Update(nullptr, &dirty));
	Check("no movie: done", anim.IsDone());
	RectangleStruct got{};
	Check("rect", anim.GetRect(&got) == &got && Same(got, rect));
	Screen.Blits.clear();
	RectangleStruct const clip{500, 400, 5, 5};
	anim.Draw(&Screen, &clip);
	Check("draw: the rectangle from the background, whatever the clip", Screen.Blits.size() == 1
		&& Same(Screen.Blits[0].To, rect) && Screen.Blits[0].Source == &Background && Same(Screen.Blits[0].From, rect)
		&& !Screen.Blits[0].A && Screen.Blits[0].B);
	Screen.Blits.clear();
	Background.Blits.clear();
	anim.DrawToBackground(0);
	Check("draw to background: nothing", Screen.Blits.empty() && Background.Blits.empty());
}

void TestMovie()
{
	Other before;
	Other after;
	DynamicVectorClass<MSAnim *> others;
	RectangleStruct const rect{40, 30, 100, 60};
	auto * const anim = new MSBinkAnim(Wstring("w21m_intro.bik"), &Target, &others, rect, false);
	others.AddItem(&before);
	others.AddItem(anim);
	others.AddItem(&after);
	Check("movie: opened onto the target at the corner", Opens == 1 && anim->Player != nullptr
		&& anim->Player->Target == &Target && anim->Player->Area.X == 40 && anim->Player->Area.Y == 30
		&& anim->Player->Area.Width == 100 && anim->Player->Area.Height == 60);
	Check("movie: not done", !anim->IsDone());

	// Too early: nothing drawn, not done.
	Screen.Blits.clear();
	RectangleStruct dirty{0, 0, 0, 0};
	Check("too early: false", !anim->Update(&Screen, &dirty) && Screen.Blits.empty() && CopiedFrames.empty()
		&& Same(dirty, RectangleStruct{0, 0, 0, 0}) && before.Clips.empty());

	// A frame due: decoded onto the target at the rectangle's corner, the
	// rectangle drawn on the screen, `dirty` set, the others redrawn
	// within it (not itself).
	Waits = {0, 1};
	Check("frame: still running", !anim->Update(&Screen, &dirty));
	Check("frame: decoded", CopiedFrames.size() == 1 && CopiedFrames[0] == 1 && CopiedAt.size() == 2
		&& CopiedAt[0] == 40 && CopiedAt[1] == 30 && Movie.FrameNum == 2);
	Check("frame: drawn", Screen.Blits.size() == 1 && Same(Screen.Blits[0].To, rect) && Screen.Blits[0].Source == &Background
		&& Same(dirty, rect));
	Check("frame: the others redrawn", before.Clips.size() == 1 && Same(before.Clips[0], rect)
		&& before.Surfaces[0] == &Screen && after.Clips.size() == 1 && Same(after.Clips[0], rect));

	// The next frame (2 of 3): drawn, then over (the frame number reaches
	// the count): true (not kept).
	Waits = {0, 1};
	Screen.Blits.clear();
	Check("last frame: true", anim->Update(&Screen, &dirty) && Screen.Blits.size() == 1 && Movie.FrameNum == 3
		&& CopiedFrames.size() == 2 && CopiedFrames[1] == 2);
	Check("last frame: done", anim->IsDone());
	// Over: nothing more is drawn; kept: false.
	Screen.Blits.clear();
	anim->Keep = true;
	Check("over and kept: false", !anim->Update(&Screen, &dirty) && Screen.Blits.empty());
	anim->Keep = false;
	Check("over: true", anim->Update(&Screen, &dirty) && Screen.Blits.empty());

	// A null list: the executable reads it through null; FIX
	// MSAnimNoOthers does not look at it.
	if constexpr (Fixes::Enabled) {
		Movie.FrameNum = 1;
		anim->Player->LastFrame = 0;
		anim->Others = nullptr;
		Waits = {0, 1};
		Check("no list: drawn (fix)", !anim->Update(&Screen, &dirty) && Screen.Blits.size() == 1);
	}

	// Deleted through the base: the movie closed.
	MSAnim * const base = anim;
	delete base;
	Check("deleted: the movie closed", Closes == 1);
}

} // namespace

int main()
{
	mkdir("w21m_msbinkanim.d", 0755);
	if (chdir("w21m_msbinkanim.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	if (FILE * const file = std::fopen("w21m_intro.bik", "wb")) {
		std::fputs("BIK", file);
		std::fclose(file);
	}
	DSurface::Alternate = &Background;
	// The Bink player reads the primary surface's DirectDraw surface
	// unchecked (a null primary faults in the executable): one without a
	// DirectDraw surface.
	DSurface noScreen(static_cast<Platform::IDirectDrawSurface *>(nullptr));
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Primary = &noScreen;
	DSurface::IsFocused = true;
	GameOptionsClass::Instance.VoiceVolume = 0.5f;
	InstallBink();

	TestNoMovie();
	TestMovie();

	DSurface::Alternate = nullptr;
	DSurface::Primary = savedPrimary;
	std::remove("w21m_intro.bik");
	if (chdir("..") != 0) {
		std::printf("FAIL chdir back\n");
		return 1;
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
