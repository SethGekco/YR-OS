// The main menu's animation objects (wave 13a, surface pass): MSAnim's
// timer slots, MSShapeAnim, MSFadeAnim and MSOverlayAnim, with a shape file
// of three frames written to the working directory for the constructors to
// load, recorder surfaces of no size (the shape drawer asks the surface for
// its rectangle and stops there, so a draw shows as two GetRect calls) and
// recorder animations in the list of others.
// VERIFIES 0x4A3970
// VERIFIES 0x5CB6C0
// VERIFIES 0x5CEB60
// VERIFIES 0x5CEAC0
// VERIFIES 0x5CEAD0
// VERIFIES 0x5CEB20
// VERIFIES 0x5CEB40
// VERIFIES 0x5CEB50
// VERIFIES 0x5CB6D0
// VERIFIES 0x5CEB80
// VERIFIES 0x5CB750
// VERIFIES 0x5CC2F0
// VERIFIES 0x5CBCB0
// VERIFIES 0x5CB880
// VERIFIES 0x5CBB80
// VERIFIES 0x5CB790
// VERIFIES 0x5CB840
// VERIFIES 0x5CB860
// VERIFIES 0x5CBD20
// VERIFIES 0x5CEBD0
// VERIFIES 0x5CBDA0
// VERIFIES 0x5CC110
// VERIFIES 0x5CC250
// VERIFIES 0x5CEC20
// VERIFIES 0x5CC330
// VERIFIES 0x5CC550
// VERIFIES 0x5CC740
// VERIFIES 0x5CC6C0
// VERIFIES 0x5CC690
// VERIFIES 0x5CC6A0
// VERIFIES 0x5D2A10
// VERIFIES 0x5CE4A0
// VERIFIES 0x5CE640
// VERIFIES 0x5CED70
// VERIFIES 0x5CE7B0
// VERIFIES 0x5CE7D0
// VERIFIES 0x5CE8C0
// VERIFIES 0x5CEA80
// VERIFIES 0x5CEAB0
// VERIFIES 0x5CEA40
// VERIFIES 0x5CD330
// VERIFIES 0x5CED10
// VERIFIES 0x5CD3A0
// VERIFIES 0x5CD3C0
// VERIFIES 0x5CD410
// VERIFIES 0x5CD4D0
// VERIFIES 0x5CD3D0
// VERIFIES 0x5CD400
// VERIFIES 0x5CED40
// VERIFIES 0x5CDC50
// VERIFIES 0x5CDEE0
// VERIFIES 0x5CE2B0
// VERIFIES 0x5CE300
//
// Expected values by hand from the disassembly. MSPCXAnim's callee
// Read_PCX_File (0x630310, converted in wave 13b) reads a real picture the
// test writes (an 8-bit PCX of the size wanted, or a file whose header is
// not a PCX's); the pictures' deletion is seen by the global operator
// delete, which this test replaces to note the addresses it watches. The
// file name is joined by the real Wstring::operator+ (0x7B4DA0, converted
// in wave 13b).
#include "bitfont/bitfont.h"
#include "file/ccfileclass.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "runtime/vectorclass.h"
#include "runtime/wstring.h"
#include "shell/msanim.h"
#include "shell/msfont.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

// The pictures Read_PCX_File hands out are real surfaces: their deletion
// is noted here by address (a fixed table, so the noting allocates
// nothing).
namespace {
void * watchedPictures[8] = {};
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

bool Same(RectangleStruct const & a, int x, int y, int w, int h)
{
	return a.X == x && a.Y == y && a.Width == w && a.Height == h;
}

// A surface (of no size unless given one) that records the copies made
// onto it and counts the rectangle questions and the locks (no pixels).
struct Recorder : Surface
{
	Recorder() : Surface(0, 0) {}
	Recorder(int width, int height) : Surface(width, height) {}
	void * Lock(int, int) override
	{
		++Locks;
		return nullptr;
	}
	bool Unlock() override
	{
		++Unlocks;
		return true;
	}
	int Locks = 0;
	int Unlocks = 0;
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool unknown1,
		bool unknown2) override
	{
		Copies.push_back(Copy{*toRect, source, *fromRect, unknown1, unknown2});
		return true;
	}
	RectangleStruct * GetRect(RectangleStruct * rect) const override
	{
		++Rects;
		return Surface::GetRect(rect);
	}
	struct Copy
	{
		RectangleStruct To;
		Surface * Source;
		RectangleStruct From;
		bool Unknown1;
		bool Unknown2;
	};
	std::vector<Copy> Copies;
	mutable int Rects = 0;
};

// An animation of the list of others that records its draws.
struct Probe : MSAnim
{
	void Draw(Surface * surface, RectangleStruct const * clip) override
	{
		++Draws;
		LastSurface = surface;
		LastClip = clip != nullptr ? *clip : RectangleStruct{-1, -1, -1, -1};
	}
	int Draws = 0;
	Surface * LastSurface = nullptr;
	RectangleStruct LastClip{0, 0, 0, 0};
};

char const * const ShapeName = "w13s_msanim_shape.shp";

// A shape of 20 x 10 with three frames: (1, 2) 5 x 4, (2, 3) 1 x 1 and an
// empty one.
bool WriteShape()
{
	unsigned char bytes[8 + 3 * 0x18] = {};
	auto put16 = [&](int at, int value) {
		bytes[at] = static_cast<unsigned char>(value & 0xFF);
		bytes[at + 1] = static_cast<unsigned char>((value >> 8) & 0xFF);
	};
	put16(0, 0);
	put16(2, 20);
	put16(4, 10);
	put16(6, 3);
	int const frames[3][4] = {{1, 2, 5, 4}, {2, 3, 1, 1}, {0, 0, 0, 0}};
	for (int i = 0; i < 3; ++i) {
		for (int j = 0; j < 4; ++j) {
			put16(8 + i * 0x18 + j * 2, frames[i][j]);
		}
	}
	std::FILE * file = std::fopen(ShapeName, "wb");
	if (file == nullptr) {
		return false;
	}
	std::fwrite(bytes, 1, sizeof(bytes), file);
	std::fclose(file);
	return true;
}

void Due(MSAnim & anim)
{
	anim.Timer.StartTime = -1;
	anim.Timer.TimeLeft = 0;
}

void Base()
{
	MSAnim anim;
	anim.SetVisible(true);
	Check("base: shown", anim.Visible);
	anim.SetVisible(false);
	Check("base: hidden", !anim.Visible);
	Check("base: never done", !anim.IsDone());
	anim.DrawToBackground(7);
	RectangleStruct dirty{1, 2, 3, 4};
	Recorder screen;
	Check("base: update stub", !anim.Update(&screen, &dirty) && Same(dirty, 1, 2, 3, 4));
	Check("base: rect stub", anim.GetRect(&dirty) == nullptr);

	// Pause: a stopped timer is left alone; a run-out one keeps 0; a
	// running one keeps what it has left.
	anim.Timer.StartTime = -1;
	anim.Timer.TimeLeft = 9;
	anim.Pause();
	Check("pause: stopped stays", anim.Timer.StartTime == -1 && anim.Timer.TimeLeft == 9);
	int const now = static_cast<int>(SystemTimer::GetTime());
	anim.Timer.StartTime = now - 100;
	anim.Timer.TimeLeft = 50;
	anim.Pause();
	Check("pause: run out", anim.Timer.StartTime == -1 && anim.Timer.TimeLeft == 0);
	anim.Timer.StartTime = now;
	anim.Timer.TimeLeft = 1000000;
	anim.Pause();
	Check("pause: running", anim.Timer.StartTime == -1 && anim.Timer.TimeLeft <= 1000000
		&& anim.Timer.TimeLeft >= 1000000 - 10);

	// Resume: a stopped timer starts now; a running one is left alone.
	anim.Resume();
	int const later = static_cast<int>(SystemTimer::GetTime());
	Check("resume: started", anim.Timer.StartTime >= now && anim.Timer.StartTime <= later);
	anim.Timer.StartTime = 5;
	anim.Resume();
	Check("resume: running stays", anim.Timer.StartTime == 5);

	// The deleting destructor through the base.
	MSAnim * const heap = new MSAnim();
	delete heap;
}

void Shape(ConvertClass * convert)
{
	Wstring const name(ShapeName);
	int const before = static_cast<int>(SystemTimer::GetTime());
	MSShapeAnim anim(name, 100, 50, convert, 6, false, 0);
	Check("shape: loaded from the archive cache", anim.Shape != nullptr && !anim.ShapeAllocated);
	Check("shape: frames 0 to 2", anim.Frame == 0 && anim.FirstFrame == 0 && anim.LastFrame == 2);
	Check("shape: fields", anim.X == 100 && anim.Y == 50 && anim.Convert == convert && anim.Delay == 6 && !anim.Loop
		&& anim.Flags == 0 && anim.Visible);
	Check("shape: due at once", anim.Timer.TimeLeft == 0 && anim.Timer.StartTime >= before);

	// GetRect, plain and centred (half of 20 x 10).
	RectangleStruct rect;
	Check("rect: frame 0", anim.GetRect(&rect) == &rect && Same(rect, 101, 52, 5, 4));
	anim.Flags = 0x200;
	anim.GetRect(&rect);
	Check("rect: centred", Same(rect, 91, 47, 5, 4));
	anim.Flags = 0;

	Recorder screen;
	Recorder background;
	Surface * const savedAlternate = DSurface::Alternate;
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Alternate = &background;
	DSurface::Hidden = &background;

	// Not shown, then not due: nothing, `dirty` all zero.
	RectangleStruct dirty{9, 9, 9, 9};
	anim.Visible = false;
	Due(anim);
	Check("update: hidden", !anim.Update(&screen, &dirty) && Same(dirty, 0, 0, 0, 0) && screen.Copies.empty());
	anim.Visible = true;
	anim.Timer.StartTime = -1;
	anim.Timer.TimeLeft = 3;
	dirty = RectangleStruct{9, 9, 9, 9};
	Check("update: not due", !anim.Update(&screen, &dirty) && Same(dirty, 0, 0, 0, 0) && screen.Copies.empty());

	// Due: the old frame restored from the background, frame 1 drawn, the
	// two rectangles joined with the extra pixel of the quirk (the true
	// union is 101, 52, 5 x 4).
	Due(anim);
	bool const finished = anim.Update(&screen, &dirty);
	Check("update: step", !finished && anim.Frame == 1);
	Check("update: restored", screen.Copies.size() == 1 && Same(screen.Copies[0].To, 101, 52, 5, 4)
		&& Same(screen.Copies[0].From, 101, 52, 5, 4) && screen.Copies[0].Source == &background
		&& !screen.Copies[0].Unknown1 && screen.Copies[0].Unknown2);
	Check("update: drawn", screen.Rects == 2);
	Check("update: dirty joined", Same(dirty, 101, 52, 6, 5));
	Check("update: timer restarted", anim.Timer.TimeLeft == 6 && anim.Timer.StartTime != -1);

	// Past the last frame without a loop: the old rectangle, finished; the
	// frame stays past the end and nothing is drawn.
	anim.Frame = 2;
	Due(anim);
	screen.Rects = 0;
	Check("update: finished", anim.Update(&screen, &dirty) && Same(dirty, 100, 50, 0, 0) && anim.Frame == 3
		&& screen.Rects == 0);

	// Looping: back to the first frame; an empty old rectangle leaves the
	// new one as it is.
	anim.Loop = true;
	anim.FirstFrame = 1;
	anim.Frame = 2;
	Due(anim);
	Check("update: loops", !anim.Update(&screen, &dirty) && anim.Frame == 1 && Same(dirty, 102, 53, 1, 1)
		&& screen.Rects == 2);

	// Draw: shown, hidden, a clip it misses and one it overlaps.
	screen.Rects = 0;
	anim.Draw(&screen, nullptr);
	Check("draw: shown", screen.Rects == 2);
	anim.Visible = false;
	anim.Draw(&screen, nullptr);
	Check("draw: hidden", screen.Rects == 2);
	anim.Visible = true;
	RectangleStruct const away{0, 0, 10, 10};
	anim.Draw(&screen, &away);
	Check("draw: clip missed", screen.Rects == 2);
	RectangleStruct const over{100, 50, 10, 10};
	anim.Draw(&screen, &over);
	Check("draw: clip overlapped", screen.Rects == 4);

	// SetFrame: the rectangle changes (frame 5 has none: 100, 50, 0 x 0),
	// so the old one is restored on Hidden; the frame is cut to 2.
	background.Copies.clear();
	anim.SetFrame(5);
	Check("set frame: restored", background.Copies.size() == 1 && Same(background.Copies[0].To, 102, 53, 1, 1)
		&& background.Copies[0].Source == &background);
	Check("set frame: cut", anim.Frame == 2);
	anim.SetFrame(2);
	Check("set frame: same rectangle", background.Copies.size() == 1 && anim.Frame == 2);
	anim.SetFirstFrame(7);
	Check("first frame: cut", anim.FirstFrame == 2);
	anim.SetFirstFrame(1);
	Check("first frame", anim.FirstFrame == 1);
	anim.SetLastFrame(9);
	Check("last frame: cut", anim.LastFrame == 2);
	anim.SetLastFrame(0);
	Check("last frame", anim.LastFrame == 0);

	// A missing file: the executable reads its frame count through null;
	// FIX MSShapeAnimNoShape makes it a shape of no frames.
	if constexpr (Fixes::Enabled) {
		Wstring const missing("w13s_msanim_missing.shp");
		MSShapeAnim none(missing, 0, 0, convert, 1, true, 0);
		Check("missing: no shape (fix)", none.Shape == nullptr && !none.ShapeAllocated && none.LastFrame == 0xFFFFFFFFu);
		none.GetRect(&rect);
		Check("missing: empty rectangle (fix)", Same(rect, 0, 0, 0, 0));
	}

	// The deleting destructor through the base.
	MSAnim * const heap = new MSShapeAnim(name, 1, 2, convert, 3, false, 0);
	delete heap;

	DSurface::Alternate = savedAlternate;
	DSurface::Hidden = savedHidden;
}

void Fade(ConvertClass * convert)
{
	Wstring const name(ShapeName);
	Probe first;
	Probe last;
	DynamicVectorClass<MSAnim *> others;
	MSFadeAnim anim(name, 100, 50, convert, 4, 0, &others);
	MSAnim * const self = &anim;
	MSAnim * const firstAnim = &first;
	MSAnim * const lastAnim = &last;
	others.AddItem(firstAnim);
	others.AddItem(self);
	others.AddItem(lastAnim);
	Check("fade: fields", anim.Others == &others && anim.Step == 0 && !anim.Loop && anim.LastFrame == 2
		&& anim.Delay == 4 && anim.Visible);
	Check("fade: finds itself", others.FindItemIndex(self) == 1);

	Recorder screen;
	Recorder background;
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &background;

	RectangleStruct dirty{9, 9, 9, 9};
	Due(anim);
	Check("fade: step", !anim.Update(&screen, &dirty) && anim.Frame == 1 && anim.Step == 1);
	Check("fade: restored", screen.Copies.size() == 1 && Same(screen.Copies[0].To, 101, 52, 5, 4)
		&& screen.Copies[0].Source == &background);
	Check("fade: others redrawn", first.Draws == 1 && last.Draws == 1 && first.LastSurface == &screen
		&& Same(first.LastClip, 101, 52, 5, 4) && Same(last.LastClip, 101, 52, 5, 4));
	Check("fade: drawn", screen.Rects == 2);
	Check("fade: dirty joined", Same(dirty, 101, 52, 6, 5));

	// Finished: `dirty` all zero, the step not counted.
	anim.Frame = 2;
	Due(anim);
	Check("fade: finished", anim.Update(&screen, &dirty) && Same(dirty, 0, 0, 0, 0) && anim.Step == 1
		&& first.Draws == 2);

	// Not due.
	anim.Timer.StartTime = -1;
	anim.Timer.TimeLeft = 2;
	dirty = RectangleStruct{9, 9, 9, 9};
	Check("fade: not due", !anim.Update(&screen, &dirty) && Same(dirty, 0, 0, 0, 0));

	// Draw: quirk, drawn while hidden too; a missed clip draws nothing.
	anim.Frame = 0;
	anim.Visible = false;
	screen.Rects = 0;
	anim.Draw(&screen, nullptr);
	Check("fade draw: hidden too", screen.Rects == 2);
	RectangleStruct const away{0, 0, 10, 10};
	anim.Draw(&screen, &away);
	Check("fade draw: clip missed", screen.Rects == 2);

	DSurface::Alternate = savedAlternate;
}

void Overlay(ConvertClass * convert)
{
	Wstring const name(ShapeName);
	Probe other;
	DynamicVectorClass<MSAnim *> others;
	MSOverlayAnim solid(name, 100, 50, convert, 5, &others, true, 1, false);
	Check("overlay: solid", solid.Step == 4 && solid.Frame == 1 && solid.Keep && solid.Flags == 0 && !solid.Loop
		&& solid.Others == &others && solid.LastFrame == 2);
	MSOverlayAnim anim(name, 100, 50, convert, 5, &others, false, 0, true);
	Check("overlay: fading", anim.Step == 0 && anim.Frame == 0 && !anim.Keep);
	MSAnim * const self = &anim;
	MSAnim * const otherAnim = &other;
	others.AddItem(self);
	others.AddItem(otherAnim);

	Recorder screen;
	Recorder background;
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &background;

	// Quirk: due with the fade over, false and `dirty` not written.
	RectangleStruct dirty{9, 9, 9, 9};
	Due(solid);
	Check("overlay: over", !solid.Update(&screen, &dirty) && Same(dirty, 9, 9, 9, 9) && solid.Timer.TimeLeft == 5);

	// A step: restored, drawn, the others redrawn over it; finished
	// (true) since it does not keep.
	Due(anim);
	Check("overlay: step", anim.Update(&screen, &dirty) && anim.Step == 1 && Same(dirty, 101, 52, 5, 4));
	Check("overlay: restored", screen.Copies.size() == 1 && Same(screen.Copies[0].To, 101, 52, 5, 4)
		&& screen.Copies[0].Source == &background);
	Check("overlay: other redrawn", other.Draws == 1 && Same(other.LastClip, 101, 52, 5, 4));
	Check("overlay: drawn, not yet on the background", screen.Rects == 2 && background.Rects == 0);
	Check("overlay: not done", !anim.IsDone());

	// The last step also draws the solid frame onto the background.
	anim.Step = 3;
	anim.Keep = true;
	Due(anim);
	screen.Rects = 0;
	Check("overlay: kept", !anim.Update(&screen, &dirty) && anim.Step == 4);
	Check("overlay: onto the background", screen.Rects == 3 && background.Rects == 1);
	Check("overlay: done", anim.IsDone());
	anim.Restart();
	Check("overlay: restart", anim.Step == 0 && !anim.IsDone());
	anim.Restart(2);
	Check("overlay: restart at", anim.Step == 0 && anim.Frame == 2);
	anim.Visible = false;
	Check("overlay: hidden is done", anim.IsDone());

	// Draw and DrawToBackground: nothing while hidden.
	screen.Rects = 0;
	background.Rects = 0;
	anim.Draw(&screen, nullptr);
	anim.DrawToBackground(0);
	Check("overlay: hidden draws nothing", screen.Rects == 0 && background.Rects == 0);
	anim.Visible = true;
	anim.Frame = 0;
	anim.Draw(&screen, nullptr);
	Check("overlay draw", screen.Rects == 2);
	RectangleStruct const away{0, 0, 10, 10};
	anim.Draw(&screen, &away);
	Check("overlay draw: clip missed", screen.Rects == 2);
	anim.DrawToBackground(0);
	Check("overlay onto the background", background.Rects == 2 && screen.Rects == 2);

	// Not shown: `dirty` all zero.
	anim.Visible = false;
	Due(anim);
	dirty = RectangleStruct{9, 9, 9, 9};
	Check("overlay: hidden update", !anim.Update(&screen, &dirty) && Same(dirty, 0, 0, 0, 0));

	DSurface::Alternate = savedAlternate;
}

char const * const PictureName = "w13s_msanim_pic.PCX";

// The picture file the constructors read (their name shows the real
// join): an 8-bit, one-plane PCX of `width` x `height` whose every pixel
// is the literal byte 0x10; a width of 0 writes a header that is not a
// PCX's, which Read_PCX_File refuses (null).
void WritePicture(int width, int height)
{
	std::FILE * file = std::fopen(PictureName, "wb");
	if (file == nullptr) {
		Check("pcx: scratch file", false);
		return;
	}
	unsigned char header[128] = {};
	if (width > 0) {
		header[0] = 10; // ZSoft
		header[1] = 5;  // version
		header[2] = 1;  // run-length
		header[3] = 8;  // bits a pixel
		header[8] = static_cast<unsigned char>(width - 1); // XMax
		header[10] = static_cast<unsigned char>(height - 1); // YMax
		header[0x41] = 1; // planes
		header[0x42] = static_cast<unsigned char>(width); // bytes a line
	}
	std::fwrite(header, 1, sizeof(header), file);
	std::vector<unsigned char> pixels(static_cast<std::size_t>(width > 0 ? width * height : 0), 0x10);
	if (!pixels.empty()) {
		std::fwrite(pixels.data(), 1, pixels.size(), file);
	}
	std::fclose(file);
}

// The picture of `anim` is a real surface of `width` x `height`; its
// deletion is watched.
bool Picture(MSPCXAnim const & anim, int width, int height)
{
	if (anim.Image == nullptr || dynamic_cast<BSurface *>(anim.Image) == nullptr) {
		return false;
	}
	for (void *& watched : watchedPictures) {
		if (watched == nullptr) {
			watched = anim.Image;
			break;
		}
	}
	return anim.Image->GetWidth() == width && anim.Image->GetHeight() == height;
}

void Pcx()
{
	WritePicture(30, 20);

	Surface * const savedAlternate = DSurface::Alternate;
	Recorder background;
	background.Width = 100;
	background.Height = 51;
	DSurface::Alternate = &background;
	DynamicVectorClass<MSAnim *> others;
	Probe probe;

	{
		// At a position: the token "w13s_msanim_pic" and ".PCX".
		MSPCXAnim anim(Wstring("w13s_msanim_pic.shp"), &others, Point2D{5, 7}, false);
		Check("pcx: name built, the picture read", Picture(anim, 30, 20));
		Check("pcx: placed", Same(anim.Rect, 5, 7, 30, 20));
		Check("pcx: background asked", background.Rects == 1);
		Check("pcx: fields", anim.Background == &background && anim.Others == &others && anim.Image != nullptr
			&& !anim.Keep && !anim.Shown && anim.Visible && anim.X == 0 && anim.Y == 0 && anim.Timer.TimeLeft == 0);
		RectangleStruct rect{9, 9, 9, 9};
		Check("pcx: rect", anim.GetRect(&rect) == &rect && Same(rect, 5, 7, 30, 20));
		Check("pcx: not done", !anim.IsDone());

		// Draw: a clip that misses draws nothing; one that touches, or
		// none, copies the whole picture.
		Recorder screen;
		RectangleStruct const away{35, 0, 10, 10};
		anim.Draw(&screen, &away);
		Check("pcx: draw clipped away", screen.Copies.empty());
		RectangleStruct const corner{34, 26, 10, 10};
		anim.Draw(&screen, &corner);
		anim.Draw(&screen, nullptr);
		Check("pcx: draws", screen.Copies.size() == 2 && Same(screen.Copies[0].To, 5, 7, 30, 20)
			&& screen.Copies[0].Source == anim.Image && Same(screen.Copies[0].From, 0, 0, 30, 20)
			&& !screen.Copies[0].Unknown1 && screen.Copies[0].Unknown2);
		screen.Copies.clear();
		anim.Visible = false;
		anim.Draw(&screen, nullptr);
		Check("pcx: hidden draws nothing", screen.Copies.empty());

		// Update while hidden: nothing, not finished.
		RectangleStruct dirty{1, 1, 1, 1};
		Check("pcx: hidden update", !anim.Update(&screen, &dirty) && Same(dirty, 1, 1, 1, 1) && !anim.Shown);
		anim.DrawToBackground(0);
		Check("pcx: hidden background", background.Copies.empty());

		// Shown: onto the background, then the screen, the others redrawn
		// within the picture (itself left out), finished.
		anim.Visible = true;
		others.AddItem(&probe);
		others.AddItem(&anim);
		Check("pcx: update", anim.Update(&screen, &dirty));
		Check("pcx: dirty", Same(dirty, 5, 7, 30, 20));
		Check("pcx: onto background", background.Copies.size() == 1 && Same(background.Copies[0].To, 5, 7, 30, 20)
			&& background.Copies[0].Source == anim.Image);
		Check("pcx: onto screen", screen.Copies.size() == 1 && Same(screen.Copies[0].To, 5, 7, 30, 20));
		Check("pcx: others", probe.Draws == 1 && probe.LastSurface == &screen && Same(probe.LastClip, 5, 7, 30, 20));
		Check("pcx: done", anim.Shown && anim.IsDone());

		// Shown already: nothing more, `dirty` left alone; Draw does
		// nothing; DrawToBackground still copies.
		dirty = RectangleStruct{2, 2, 2, 2};
		Check("pcx: again", anim.Update(&screen, &dirty) && Same(dirty, 2, 2, 2, 2) && screen.Copies.size() == 1);
		anim.Draw(&screen, nullptr);
		Check("pcx: no draw once shown", screen.Copies.size() == 1);
		anim.DrawToBackground(3);
		Check("pcx: background again", background.Copies.size() == 2);
		anim.Keep = true;
		Check("pcx: kept", !anim.Update(&screen, &dirty));
		others.Clear();
	}
	Check("pcx: picture deleted", picturesDeleted == 1);

	// Centred: (100 - 30) / 2 and (51 - 20) / 2.
	background.Rects = 0;
	{
		MSPCXAnim anim(Wstring("w13s_msanim_pic"), nullptr, true);
		Check("pcx: centred", Same(anim.Rect, 35, 15, 30, 20) && anim.Keep && background.Rects == 1 && Picture(anim, 30, 20));
		// No list of others: the executable reads it through null (FIX
		// MSAnimNoOthers redraws nothing); the default build gives an
		// empty one.
		DynamicVectorClass<MSAnim *> nobody;
		if constexpr (!Fixes::Enabled) {
			anim.Others = &nobody;
		}
		RectangleStruct dirty;
		Recorder screen;
		Check("pcx: kept update", !anim.Update(&screen, &dirty) && anim.Shown && Same(dirty, 35, 15, 30, 20));
	}
	// A picture larger than the background: the halves round toward zero.
	WritePicture(30, 21);
	background.Width = 0;
	background.Height = 0;
	{
		MSPCXAnim anim(Wstring("w13s_msanim_pic.x.y"), nullptr, false);
		Check("pcx: centred negative", Same(anim.Rect, -15, -10, 30, 21) && Picture(anim, 30, 21));
	}
	Check("pcx: pictures deleted", picturesDeleted == 3);

	// No picture read: shown at once on the first update, nothing drawn.
	WritePicture(0, 0);
	{
		MSPCXAnim anim(Wstring("w13s_msanim_pic"), &others, Point2D{1, 1}, false);
		Check("pcx: no picture", anim.Image == nullptr && Same(anim.Rect, 0, 0, 0, 0));
		RectangleStruct dirty{4, 4, 4, 4};
		Recorder screen;
		Check("pcx: shown without picture", anim.Update(&screen, &dirty) && anim.Shown && Same(dirty, 4, 4, 4, 4)
			&& screen.Copies.empty());
	}

	// A missing file is not read; neither is a null name.
	{
		MSPCXAnim anim(Wstring("w13s_msanim_none.shp"), &others, Point2D{1, 1}, false);
		Check("pcx: missing file", anim.Image == nullptr);
	}
	{
		MSPCXAnim anim(Wstring(), &others, false);
		Check("pcx: null name", anim.Image == nullptr && anim.Visible);
	}

	std::remove(PictureName);
	DSurface::Alternate = savedAlternate;
}

// MSBitPrintAnim prints through BitText::DrawText (0x434CD0, real since
// wave 13b): each print sets the font's bounds, locks the surface (the
// bounds then cut to it), notes the box's x as the line start (field_20)
// and unlocks it. The font has no glyphs, so nothing is drawn and the
// centring flag shows nowhere.
void BitPrint()
{
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = nullptr;
	WideWstring const text(u"Hello");
	RectangleStruct const box{10, 20, 30, 40};
	MSBitPrintAnim anim(text, box, true);
	Check("bitprint: fields", anim.X == 10 && anim.Y == 20 && anim.Visible && !anim.Keep && anim.Centred
		&& Same(anim.Box, 10, 20, 30, 40) && anim.Timer.TimeLeft == 0
		&& std::u16string(anim.Text.PeekBuffer()) == u"Hello");
	RectangleStruct rect{0, 0, 0, 0};
	Check("bitprint: rect", anim.GetRect(&rect) == &rect && Same(rect, 10, 20, 30, 40));
	Check("bitprint: not done", !anim.IsDone());

	// No font: nothing printed, the box still dirty, finished.
	Recorder screen(800, 600);
	RectangleStruct dirty{1, 1, 1, 1};
	Check("bitprint: update without font", anim.Update(&screen, &dirty) && Same(dirty, 10, 20, 30, 40)
		&& screen.Locks == 0);
	anim.Draw(&screen, nullptr);
	Check("bitprint: draw without font", screen.Locks == 0);

	// With a font: the bounds are the box's last pixels, the text drawn
	// at the box's x; hidden makes no difference.
	BitFont font;
	BitFont::Instance = &font;
	anim.Visible = false;
	dirty = RectangleStruct{1, 1, 1, 1};
	Check("bitprint: update", anim.Update(&screen, &dirty) && Same(dirty, 10, 20, 30, 40) && screen.Locks == 1
		&& screen.Unlocks == 1);
	Check("bitprint: update text", font.field_20 == 10 && font.pGraphBuffer == nullptr);
	Check("bitprint: update bounds", font.Bounds.Left == 10 && font.Bounds.Top == 20 && font.Bounds.Right == 39
		&& font.Bounds.Bottom == 59);
	// Draw: the bounds from the clip, the text still in the box.
	RectangleStruct const clip{0, 5, 3, 2};
	font.field_20 = 0;
	anim.Draw(&screen, &clip);
	Check("bitprint: draw clip", font.Bounds.Left == 0 && font.Bounds.Top == 5 && font.Bounds.Right == 2
		&& font.Bounds.Bottom == 6 && font.field_20 == 10);
	anim.Draw(&screen, nullptr);
	Check("bitprint: draws", screen.Locks == 3 && screen.Unlocks == 3);
	Check("bitprint: draw box", font.Bounds.Left == 10 && font.Bounds.Bottom == 59);
	// Kept: never finished, done.
	anim.SetKeep(true);
	Check("bitprint: kept", !anim.Update(&screen, &dirty) && anim.IsDone() && anim.Keep);
	MSBitPrintAnim plain(text, box, false);
	plain.Update(&screen, &dirty);
	Check("bitprint: not centred", screen.Locks == 5);
	MSAnim * const heap = new MSBitPrintAnim(text, box, false);
	delete heap;
	BitFont::Instance = savedFont;
}

// A font whose characters are 10 wide ('W' 15), Width 4 and Height 12,
// that records the characters drawn. Made while another font is counted,
// so it loads nothing.
struct TypeFont : MSFont
{
	TypeFont() : MSFont(false)
	{
		Width = 4;
		Height = 12;
	}
	int GetCharWidth(WideChar character) override { return character == u'W' ? 15 : 10; }
	void DrawChar(Surface * surface, char character, int x, int y, int frameOffset, int unused) override
	{
		Drawn.push_back(Glyph{surface, character, x, y, frameOffset, unused});
	}
	struct Glyph
	{
		Surface * On;
		char Character;
		int X, Y, Frame, Unused;
	};
	std::vector<Glyph> Drawn;
};

// A recorder `height` pixels high (slot 32).
struct Tall : Recorder
{
	int GetHeight() const override { return High; }
	int High = 100;
};

bool GlyphIs(TypeFont const & font, std::size_t i, char character, int x, int y, int frame)
{
	return i < font.Drawn.size() && font.Drawn[i].Character == character && font.Drawn[i].X == x
		&& font.Drawn[i].Y == y && font.Drawn[i].Frame == frame && font.Drawn[i].Unused == 1;
}

void Print()
{
	MSFont::InstanceCount = 1;
	{
		TypeFont font;
		Tall screen;
		RectangleStruct dirty{9, 9, 9, 9};
		MSPrintAnim anim;
		anim.Text = WideWstring(u"AB\nCD");
		anim.X = 10;
		anim.Y = 20;
		anim.Visible = true;
		anim.Delay = 5;
		anim.Font = &font;
		anim.Rect = RectangleStruct{10, 20, 100, 30};

		// Not due, not shown: `dirty` cleared, nothing.
		anim.Timer.StartTime = -1;
		anim.Timer.TimeLeft = 5;
		Check("print: not due", !anim.Update(&screen, &dirty) && Same(dirty, 0, 0, 0, 0) && font.Drawn.empty());
		Due(anim);
		anim.Visible = false;
		Check("print: hidden", !anim.Update(&screen, &dirty) && font.Drawn.empty() && anim.Index == 0);
		anim.Visible = true;

		// One more character an update.
		Due(anim);
		Check("print: first", !anim.Update(&screen, &dirty) && Same(dirty, 10, 20, 100, 30) && anim.Index == 1
			&& font.Drawn.size() == 1 && GlyphIs(font, 0, 'A', 10, 20, 2) && font.Drawn[0].On == &screen
			&& anim.Timer.TimeLeft == 5 && anim.Timer.StartTime != -1 && screen.Copies.empty());
		for (int i = 0; i < 4; ++i) {
			font.Drawn.clear();
			Due(anim);
			anim.Update(&screen, &dirty);
		}
		// Index 4: A, B, the break, C, D.
		Check("print: lines", anim.Index == 5 && font.Drawn.size() == 4 && GlyphIs(font, 1, 'B', 20, 20, 2)
			&& GlyphIs(font, 2, 'C', 10, 32, 2) && GlyphIs(font, 3, 'D', 20, 32, 2));
		// The end: three updates count it, the fourth finishes.
		for (int i = 0; i < 3; ++i) {
			Due(anim);
			anim.Update(&screen, &dirty);
		}
		Check("print: counted", anim.EndCount == 3 && anim.Index == 8 && !anim.IsDone());
		font.Drawn.clear();
		Due(anim);
		Check("print: finished", anim.Update(&screen, &dirty) && Same(dirty, 0, 0, 0, 0) && font.Drawn.empty()
			&& anim.Index == 8);
		anim.Keep = true;
		Due(anim);
		Check("print: kept", !anim.Update(&screen, &dirty) && anim.IsDone());
		RectangleStruct rect{};
		Check("print: rect", anim.GetRect(&rect) == &rect && Same(rect, 10, 20, 100, 30));

		// Draw: up to Index (at most the length), frame 2.
		font.Drawn.clear();
		anim.Index = 4;
		anim.Draw(&screen, nullptr);
		Check("print: draw", font.Drawn.size() == 3 && GlyphIs(font, 0, 'A', 10, 20, 2) && GlyphIs(font, 2, 'C', 10, 32, 2));
		font.Drawn.clear();
		anim.Index = 9;
		RectangleStruct const touching{0, 0, 15, 25};
		anim.Draw(&screen, &touching);
		Check("print: draw all", font.Drawn.size() == 4 && GlyphIs(font, 3, 'D', 20, 32, 2));
		font.Drawn.clear();
		RectangleStruct const away{200, 200, 10, 10};
		anim.Draw(&screen, &away);
		Check("print: draw clipped", font.Drawn.empty());
		// The next line would reach the surface's bottom (32 + 12 >= 40).
		screen.High = 40;
		anim.Draw(&screen, nullptr);
		Check("print: draw short", font.Drawn.size() == 2);
		screen.High = 100;

		// Cursor: Rect restored first; the newest characters at frames 1
		// and 0.
		MSPrintAnim typed;
		typed.Text = WideWstring(u"ABC");
		typed.Visible = true;
		typed.Font = &font;
		typed.Cursor = true;
		typed.Rect = RectangleStruct{1, 2, 3, 4};
		typed.Index = 2;
		font.Drawn.clear();
		Due(typed);
		typed.Update(&screen, &dirty);
		Check("print: cursor", screen.Copies.size() == 1 && Same(screen.Copies[0].To, 1, 2, 3, 4)
			&& screen.Copies[0].Source == DSurface::Alternate && Same(screen.Copies[0].From, 1, 2, 3, 4)
			&& !screen.Copies[0].Unknown1 && screen.Copies[0].Unknown2 && GlyphIs(font, 0, 'A', 0, 0, 2)
			&& GlyphIs(font, 1, 'B', 10, 0, 1) && GlyphIs(font, 2, 'C', 20, 0, 0));

		// No room for the next line: the line is skipped past its break.
		MSPrintAnim tight;
		tight.Text = WideWstring(u"A\nB\nC");
		tight.Visible = true;
		tight.Font = &font;
		tight.Rect = RectangleStruct{0, 0, 100, 20};
		tight.Index = 4;
		font.Drawn.clear();
		Due(tight);
		tight.Update(&screen, &dirty);
		Check("print: skipped", tight.LineStart == 2 && tight.Index == 5 && font.Drawn.size() == 1);
		Due(tight);
		tight.Update(&screen, &dirty);
		Check("print: skipped again", tight.LineStart == 4 && font.Drawn.size() == 2 && GlyphIs(font, 1, 'B', 0, 0, 2));
		Due(tight);
		tight.Update(&screen, &dirty);
		Check("print: last line", tight.LineStart == 4 && tight.EndCount == 1 && GlyphIs(font, 2, 'C', 0, 0, 2));

		// Centred: (100 - 20 - 4) / 2 = 38 for "AB", (100 - 10 - 4) / 2 = 43
		// for "C"; a box 3 wide gives (3 - 20 - 4) / 2 = -10 and (3 - 10 -
		// 4) / 2 = -5 (truncated toward 0).
		MSPrintAnim centred;
		centred.Text = WideWstring(u"AB\nC");
		centred.X = 10;
		centred.Y = 20;
		centred.Visible = true;
		centred.Font = &font;
		centred.Centred = true;
		centred.Rect = RectangleStruct{10, 20, 100, 50};
		centred.Index = 3;
		font.Drawn.clear();
		Due(centred);
		centred.Update(&screen, &dirty);
		Check("print: centred", GlyphIs(font, 0, 'A', 48, 20, 2) && GlyphIs(font, 1, 'B', 58, 20, 2)
			&& GlyphIs(font, 2, 'C', 53, 32, 2) && centred.CentreOffset == 43);
		font.Drawn.clear();
		centred.Draw(&screen, nullptr);
		Check("print: centred draw", font.Drawn.size() == 3 && GlyphIs(font, 0, 'A', 48, 20, 2)
			&& GlyphIs(font, 2, 'C', 53, 32, 2));
		centred.Rect.Width = 3;
		font.Drawn.clear();
		centred.Draw(&screen, nullptr);
		Check("print: centred narrow", GlyphIs(font, 0, 'A', 0, 20, 2) && GlyphIs(font, 2, 'C', 5, 32, 2)
			&& centred.CentreOffset == -5);

		MSAnim * const heap = new MSPrintAnim();
		static_cast<MSPrintAnim *>(heap)->Text = WideWstring(u"x");
		delete heap;
	}
	MSFont::InstanceCount = 0;
}

} // namespace

int main()
{
	Base();
	if (!WriteShape()) {
		std::printf("FAIL shape file\n");
		return 1;
	}
	// The convert is not reached: the recorders have no size.
	ConvertClass * const convert = reinterpret_cast<ConvertClass *>(16);
	Shape(convert);
	Fade(convert);
	Overlay(convert);
	std::remove(ShapeName);
	Pcx();
	BitPrint();
	Print();

	bool allocated = true;
	Check("whole file: missing", FileSystem::LoadWholeFileEx(Wstring("w13s_msanim_missing.shp"), allocated) == nullptr
		&& !allocated);

	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w13s_msanim_test: all passed\n");
	return 0;
}
