// Wave 21b (middle range): the main menu's VQA movie animation (MSVQAnim,
// shell/msanim): the constructor, the destructor and the slots 4 to 8.
//
// Expected values by hand from the disassembly. The movie is a real one
// (tests/w16m_vqafixture.h: a blank 200 x 100 picture, three frames)
// played through the converted VQA player and library, on a stepped clock
// put in the movie's handle after the open (a tick each reading); the
// frames the library draws follow its own rules (every frame of a movie
// that is never late), so the test counts the frames shown and checks
// there are three. The ".PCX" pictures are real files read by
// Read_PCX_File (an 8-bit, one-plane PCX whose every pixel is 0x10); their
// deletion is seen by the global operator delete. The surfaces record
// their copies (CopyFromPart); another animation in the list records its
// Draw calls. Files are written in this test's own directory
// w21m_msvqanim.d.
// VERIFIES 0x5CCC30
// VERIFIES 0x5CCE40
// VERIFIES 0x5CECB0
// VERIFIES 0x5CCE90
// VERIFIES 0x5CD0E0
// VERIFIES 0x5CD290
// VERIFIES 0x5CD320
// VERIFIES 0x5CD240
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "movie/movie.h"
#include "movie/vqaclass.h"
#include "movie/vqalibrary.h"
#include "movie/vqaplayer.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "shell/msanim.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include "w16m_vqafixture.h"

// The pictures Read_PCX_File hands out are real surfaces: their deletion
// is noted here by address (a fixed table, so the noting allocates
// nothing).
namespace {
void * watchedPictures[4] = {};
int picturesDeleted = 0;
void Note_Free(void * block)
{
	for (void *& watched : watchedPictures) {
		if (block != nullptr && watched == block) {
			++picturesDeleted;
			watched = nullptr;
		}
	}
}
} // namespace

void operator delete(void * block) noexcept
{
	Note_Free(block);
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	Note_Free(block);
	std::free(block);
}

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
	RecSurface(int width, int height)
		: Surface(width, height), Pixels(static_cast<std::size_t>(width) * height * 2)
	{}
	void * Lock(int, int) override
	{
		++Locks;
		return Pixels.data();
	}
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
	int GetPitch() const override { return Width * 2; }
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool a,
		bool b) override
	{
		Blits.push_back(Blit{*toRect, source, *fromRect, a, b});
		return true;
	}
	std::vector<unsigned char> Pixels;
	std::vector<Blit> Blits;
	int Locks = 0;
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

RecSurface Background(640, 480); // DSurface::Alternate
RecSurface Hidden(800, 600);     // DSurface::Hidden
RecSurface Screen(640, 480);
RecSurface Target(640, 480);

// Source: 640 x 400 centred on the 640 x 480 target; Area: 640 x 400
// centred on the 800 x 600 hidden surface.
RectangleStruct const SourceRect{0, 40, 640, 400};
RectangleStruct const AreaRect{80, 100, 640, 400};
RectangleStruct const PictureRect{0, 0, 30, 20};

void ClearBlits()
{
	for (RecSurface * surface : {&Background, &Hidden, &Screen, &Target}) {
		surface->Blits.clear();
	}
}

// --- files -------------------------------------------------------------------

// An 8-bit, one-plane PCX of `width` x `height`, every pixel 0x10.
void WritePicture(char const * name, int width, int height)
{
	std::FILE * file = std::fopen(name, "wb");
	if (file == nullptr) {
		Check("pcx: scratch file", false);
		return;
	}
	unsigned char header[128] = {};
	header[0] = 10; // ZSoft
	header[1] = 5;  // version
	header[2] = 1;  // run-length
	header[3] = 8;  // bits a pixel
	header[8] = static_cast<unsigned char>(width - 1);   // XMax
	header[10] = static_cast<unsigned char>(height - 1); // YMax
	header[0x41] = 1;                                    // planes
	header[0x42] = static_cast<unsigned char>(width);    // bytes a line
	std::fwrite(header, 1, sizeof(header), file);
	std::vector<unsigned char> pixels(static_cast<std::size_t>(width * height), 0x10);
	std::fwrite(pixels.data(), 1, pixels.size(), file);
	std::fclose(file);
}

void Watch(Surface * picture)
{
	for (void *& watched : watchedPictures) {
		if (watched == nullptr) {
			watched = picture;
			return;
		}
	}
}

// --- the movie's clock and memory handler ------------------------------------------

unsigned Ticks = 0;
unsigned SteppedClock(VQAHandle *)
{
	return Ticks++;
}

int HandlesFreed = 0;
void * CountingMemory(VQAHandle * handle, int command, void * block, int size)
{
	if (command == 3 && block == handle) {
		++HandlesFreed;
	}
	return VQAClass::Memory(handle, command, block, size);
}

// The stepped clock and the counting memory handler in the movie's handle.
void Hold(MSVQAnim & anim)
{
	if (anim.Player != nullptr && anim.Player->Movie != nullptr && anim.Player->Movie->Handle != nullptr) {
		anim.Player->Movie->Handle->Config.Timer = &SteppedClock;
		anim.Player->Movie->Handle->Config.MemoryHandler = &CountingMemory;
	}
}

// --- tests ---------------------------------------------------------------------

void TestNoName()
{
	DynamicVectorClass<MSAnim *> others;
	// A null name: no movie, no picture asked for.
	MSVQAnim anim(Wstring(), &Target, &others, false);
	Check("no name: fields", anim.Player == nullptr && anim.Image == nullptr && anim.Target == &Target
		&& anim.Others == &others && !anim.Keep && !anim.Done && anim.X == 0 && anim.Y == 0 && !anim.Visible
		&& anim.Timer.TimeLeft == 0);
	// A name and no target: neither the movie nor the picture.
	MSVQAnim untargeted(Wstring("w21m_intro.vqa"), nullptr, &others, false);
	Check("no target: nothing", untargeted.Player == nullptr && untargeted.Image == nullptr);
	// Update without a movie or a picture: over at once, nothing drawn,
	// `dirty` not written.
	ClearBlits();
	RectangleStruct dirty{1, 2, 3, 4};
	Check("no name: over", anim.Update(&Screen, &dirty) && anim.IsDone() && Same(dirty, RectangleStruct{1, 2, 3, 4})
		&& Screen.Blits.empty() && Target.Blits.empty());
	RectangleStruct rect{9, 9, 9, 9};
	Check("no movie: the zero rectangle", anim.GetRect(&rect) == &rect && Same(rect, RectangleStruct{0, 0, 0, 0}));
}

void TestStill()
{
	Other before;
	DynamicVectorClass<MSAnim *> others;
	// No movie file: no player (VQAPlayer::Create answers null), the
	// picture "w21m_still" + ".PCX" read all the same.
	auto * const anim = new MSVQAnim(Wstring("w21m_still.vqa"), &Target, &others, false);
	others.AddItem(&before);
	others.AddItem(anim);
	Watch(anim->Image);
	Check("still: the picture", anim->Player == nullptr && anim->Image != nullptr && anim->Image->GetWidth() == 30
		&& anim->Image->GetHeight() == 20);
	ClearBlits();
	anim->Draw(&Screen, nullptr);
	Check("still: draw: nothing without a movie", Screen.Blits.empty());
	anim->DrawToBackground(0);
	Check("still: background: nothing", Target.Blits.empty());
	// Update: the picture onto the target at its own rectangle, nothing on
	// the screen, `dirty` the picture's rectangle, the others redrawn in
	// it; over.
	RectangleStruct dirty{0, 0, 0, 0};
	Check("still: update over", anim->Update(&Screen, &dirty) && anim->IsDone());
	Check("still: the picture copied", Target.Blits.size() == 1 && Same(Target.Blits[0].To, PictureRect)
		&& Target.Blits[0].Source == anim->Image && Same(Target.Blits[0].From, PictureRect) && !Target.Blits[0].A
		&& Target.Blits[0].B && Screen.Blits.empty());
	Check("still: dirty, the others redrawn", Same(dirty, PictureRect) && before.Clips.size() == 1
		&& Same(before.Clips[0], PictureRect) && before.Surfaces[0] == &Screen);
	// Over: nothing more.
	ClearBlits();
	Check("still: again", anim->Update(&Screen, &dirty) && Target.Blits.empty() && before.Clips.size() == 1);
	anim->Keep = true;
	Check("still: kept", !anim->Update(&Screen, &dirty));
	// Deleted through the base: the picture deleted.
	MSAnim * const base = anim;
	delete base;
	Check("still: the picture deleted", picturesDeleted == 1);
}

void TestMovie()
{
	Other before;
	Other after;
	DynamicVectorClass<MSAnim *> others;
	GameOptionsClass::Instance.SoundVolume = 0.5f;
	auto * const anim = new MSVQAnim(Wstring("w21m_intro.vqa"), &Target, &others, false);
	others.AddItem(&before);
	others.AddItem(anim);
	others.AddItem(&after);
	Hold(*anim);
	Watch(anim->Image);
	// Made: the volume 0.5 x 255 = 127.5, cut to 127; Source and Area
	// centred.
	Check("movie: made", anim->Player != nullptr && anim->Player->Movie != nullptr && anim->Player->Target == &Target
		&& anim->Player->Movie->Config.Volume == 127);
	Check("movie: source and area", anim->Player != nullptr && Same(anim->Player->Source, SourceRect)
		&& Same(anim->Player->Area, AreaRect));
	Check("movie: the picture", anim->Image != nullptr && anim->Image->GetWidth() == 30);
	if (anim->Player == nullptr || anim->Image == nullptr) {
		return;
	}
	RectangleStruct rect{};
	Check("movie: rect is Area", anim->GetRect(&rect) == &rect && Same(rect, AreaRect));
	Check("movie: not done", !anim->IsDone());

	// Draw: Area of the background onto the screen at Source, unless the
	// clip misses Area.
	ClearBlits();
	anim->Draw(&Screen, nullptr);
	Check("draw: no clip", Screen.Blits.size() == 1 && Same(Screen.Blits[0].To, SourceRect)
		&& Screen.Blits[0].Source == &Background && Same(Screen.Blits[0].From, AreaRect) && !Screen.Blits[0].A
		&& Screen.Blits[0].B);
	RectangleStruct const inside{700, 480, 50, 50}; // overlaps 700..719 x 480..499
	anim->Draw(&Screen, &inside);
	Check("draw: clip overlaps", Screen.Blits.size() == 2);
	RectangleStruct const right{720, 100, 50, 50}; // starts where Area ends
	RectangleStruct const above{80, 50, 50, 50};   // ends where Area starts
	anim->Draw(&Screen, &right);
	anim->Draw(&Screen, &above);
	Check("draw: clip misses", Screen.Blits.size() == 2);
	ClearBlits();
	anim->DrawToBackground(0);
	Check("background: nothing before the end", Target.Blits.empty());

	// Another VQA plays: AdvanceFrame answers false, `done` stays 0.
	char otherPlayer = 0;
	Game::CurrentVQA = &otherPlayer;
	RectangleStruct dirty{1, 1, 1, 1};
	Check("busy: false", !anim->Update(&Screen, &dirty) && Screen.Blits.empty() && Same(dirty, RectangleStruct{1, 1, 1, 1})
		&& before.Clips.empty() && !anim->Done);
	Game::CurrentVQA = nullptr;

	// Played to the end: each frame shown (the screen gets Area of the
	// background at Source, `dirty` is Area, the others are redrawn
	// within it); at the end the picture goes onto the target at Source,
	// is shown the same way, and Update answers true.
	int shown = 0;
	int calls = 0;
	bool over = false;
	bool allShownRight = true;
	while (!over && calls < 400) {
		ClearBlits();
		std::size_t const redrawn = before.Clips.size();
		dirty = RectangleStruct{1, 1, 1, 1};
		over = anim->Update(&Screen, &dirty);
		++calls;
		if (over) {
			break;
		}
		if (!Screen.Blits.empty()) {
			++shown;
			allShownRight = allShownRight && Screen.Blits.size() == 1 && Same(Screen.Blits[0].To, SourceRect)
				&& Screen.Blits[0].Source == &Background && Same(dirty, AreaRect)
				&& before.Clips.size() == redrawn + 1 && Same(before.Clips.back(), AreaRect)
				&& after.Clips.size() == before.Clips.size() && Target.Blits.empty();
		} else {
			allShownRight = allShownRight && Same(dirty, RectangleStruct{1, 1, 1, 1}) && before.Clips.size() == redrawn;
		}
	}
	Check("play: three frames shown", shown == 3 && allShownRight);
	Check("play: over", over && anim->Done && anim->IsDone());
	Check("end: the picture onto the target at Source", Target.Blits.size() == 1 && Same(Target.Blits[0].To, SourceRect)
		&& Target.Blits[0].Source == anim->Image && Same(Target.Blits[0].From, PictureRect) && !Target.Blits[0].A
		&& Target.Blits[0].B);
	Check("end: shown, dirty, the others redrawn", Screen.Blits.size() == 1 && Same(Screen.Blits[0].To, SourceRect)
		&& Same(dirty, AreaRect) && Same(before.Clips.back(), AreaRect) && Same(after.Clips.back(), AreaRect));

	// Over: nothing drawn, the answer from Keep.
	ClearBlits();
	std::size_t const redrawn = before.Clips.size();
	Check("over: true", anim->Update(&Screen, &dirty) && Screen.Blits.empty() && Target.Blits.empty()
		&& before.Clips.size() == redrawn);
	anim->Keep = true;
	Check("over and kept: false", !anim->Update(&Screen, &dirty));
	anim->Keep = false;
	anim->Draw(&Screen, nullptr);
	Check("over: draw nothing", Screen.Blits.empty());
	// Slot 8 once over: the picture onto the target at Source.
	anim->DrawToBackground(0);
	Check("background: the picture", Target.Blits.size() == 1 && Same(Target.Blits[0].To, SourceRect)
		&& Target.Blits[0].Source == anim->Image && Same(Target.Blits[0].From, PictureRect));

	// Deleted through the base: the picture deleted, the movie's handle
	// given back.
	int const freedBefore = HandlesFreed;
	MSAnim * const base = anim;
	delete base;
	Check("movie: deleted", picturesDeleted == 2 && HandlesFreed == freedBefore + 1);
}

void TestNoPicture()
{
	// A movie with no picture: at the end it is simply over. The
	// executable reads a null list of others through null (FIX
	// MSAnimNoOthers: not looked at); the default build gives an empty one.
	DynamicVectorClass<MSAnim *> nobody;
	MSVQAnim anim(Wstring("w21m_bare.vqa"), &Target, Fixes::Enabled ? nullptr : &nobody, false);
	Hold(anim);
	Check("bare: made", anim.Player != nullptr && anim.Image == nullptr);
	if (anim.Player == nullptr) {
		return;
	}
	RectangleStruct dirty{};
	int calls = 0;
	bool over = false;
	Target.Blits.clear();
	while (!over && calls < 400) {
		over = anim.Update(&Screen, &dirty);
		++calls;
	}
	Check("bare: over, nothing on the target", over && anim.Done && Target.Blits.empty());
	anim.DrawToBackground(0);
	Check("bare: background: nothing", Target.Blits.empty());
}

} // namespace

int main()
{
	mkdir("w21m_msvqanim.d", 0755);
	if (chdir("w21m_msvqanim.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	W16m::WriteMovie("w21m_intro.vqa", W16m::Blank(200, 100, 3).Build());
	W16m::WriteMovie("w21m_bare.vqa", W16m::Blank(200, 100, 3).Build());
	WritePicture("w21m_intro.PCX", 30, 20);
	WritePicture("w21m_still.PCX", 30, 20);
	DSurface::Alternate = &Background;
	DSurface::Hidden = &Hidden;
	DSurface::IsFocused = true;
	Game::CurrentVQA = nullptr;
	VQAClass::ClearOptions();

	TestNoName();
	TestStill();
	TestMovie();
	TestNoPicture();

	DSurface::Alternate = nullptr;
	DSurface::Hidden = nullptr;
	for (char const * name : {"w21m_intro.vqa", "w21m_bare.vqa", "w21m_intro.PCX", "w21m_still.PCX"}) {
		std::remove(name);
	}
	if (chdir("..") != 0) {
		std::printf("FAIL chdir back\n");
		return 1;
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
