// WWMouseClass members of wave 27, batch b23: the kept pictures made
// (0x7B8C60), the cursor frame drawn on a surface (0x7B93F0), the capture
// (0x7B9A60, slot 6) and the mutex taken (0x7BA2C0). Expected values by
// hand from the disassembly:
// - AllocateBuffers: false (AL only) without an image. Each of the three
//   pictures +0x44, +0x58, +0x6C in turn, when there is one, has its width
//   asked (slot 31); narrower than the image (+0x02, a signed word) it is
//   deleted (slot 0 with 1) and nulled without the height being asked;
//   otherwise the height (slot 32) is asked against the image's (+0x04),
//   shorter is deleted. Only then, with a draw surface (+0x24), each null
//   picture in the same order becomes a new 0x20-byte BSurface of the
//   image's size and the draw surface's bytes a pixel (slot 28 asked once
//   per picture made) with its own block of width * height * bpp. The
//   answer is 1 when all three are there, else 0.
// - DrawCursorOn: nothing without an image, a surface or the mouse palette
//   0x87F6C8. Otherwise the frame's pixels (0x69E740 with +0x08) are
//   wrapped as a BSurface of one byte a pixel and of the size kept in
//   SavedRect (+0x50, +0x54), not the frame's, and handed to 0x4AF2A0:
//   the rectangle (0, 0, w, h) of it, put at SavedRect's corner plus
//   (x, y), clipped by ConfiningRect (+0x2C) when the surface is the draw
//   surface, else by what its slot 30 answers; no remap, no blitter, depth
//   0, no gradient, brightness 1000, no tint. Through 0x4AF2A0 that is one
//   Blit_Copy a row of the no-flags blitter of the palette, the row placed
//   at the clip's corner plus the point.
// - CaptureMouse: nothing when slot 7 answers captured (the null test of
//   `this` cannot be reached from C++). Otherwise (the "Capture_Mouse()"
//   print is the empty 0x4068E0) the mutex is taken, +0x10 set, and when
//   slot 2 does not answer hidden the cursor is put on in line: the mutex
//   again, AllocateBuffers, with a draw surface the frame bounds under the
//   mutex (0x7BA2C0 ... ReleaseMutex) moved by Unknown_14 - XY2 into
//   SavedRect and the screen under it (moved by ConfiningRect's corner)
//   copied into +0x44 (slot 2, (0,0,w,h), false, true), then DrawCursorOn
//   (draw surface, 0, 0) and the mutex released. Then ShowCursor(FALSE)
//   and the first mutex released.
// - LockMutex: WaitForSingleObject(0xB78168, 10000); a timeout (0x102)
//   only prints (0x4068E0, empty). The shim never times out.
#include "ui/wwmouseclass.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "graphics/blitters.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "platform/mouse.h"

#include <cstddef>
#include <cstdio>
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

bool Is(RectangleStruct const & r, int x, int y, int w, int h)
{
	return r.X == x && r.Y == y && r.Width == w && r.Height == h;
}

std::vector<std::string> events;

// A surface that logs the questions AllocateBuffers asks (named by `Tag`)
// and its own deletion, and records CopyFromPart (slot 2).
class Picture : public Surface
{
public:
	Picture(char const * tag, int width, int height, int bytesPerPixel = 1)
		: Surface(width, height), Tag(tag), Bytes(bytesPerPixel)
	{}
	~Picture() override { events.push_back(std::string("D") + Tag); }
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetWidth() const override
	{
		events.push_back(std::string("W") + Tag);
		return Width;
	}
	int GetHeight() const override
	{
		events.push_back(std::string("H") + Tag);
		return Height;
	}
	int GetBytesPerPixel() const override
	{
		events.push_back(std::string("B") + Tag);
		return Bytes;
	}
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool unknown1,
		bool unknown2) override
	{
		++Copies;
		To = *toRect;
		From = *fromRect;
		Source = source;
		Flag1 = unknown1;
		Flag2 = unknown2;
		LockDepthAtCopy = Platform::Mouse_LockDepth;
		DisplayCountAtCopy = Platform::Mouse_CursorDisplayCount;
		return true;
	}
	char const * Tag;
	int Bytes;
	int Copies = 0;
	RectangleStruct To{};
	RectangleStruct From{};
	Surface * Source = nullptr;
	bool Flag1 = true;
	bool Flag2 = false;
	int LockDepthAtCopy = -1;
	int DisplayCountAtCopy = 99;
};

// A shape of two 12 x 10 frames; frame 1 is stored at (2, 3), 7 x 6, with
// its pixels numbered 0, 1, 2, ... after the headers.
struct Shape
{
	SHPStruct Head{0, 12, 10, 2};
	SHPFrame Frames[2]{};
	unsigned char Pixels[64]{};
	Shape()
	{
		Frames[1].Left = 2;
		Frames[1].Top = 3;
		Frames[1].Width = 7;
		Frames[1].Height = 6;
		Frames[1].Offset = static_cast<int>(offsetof(Shape, Pixels));
		for (int i = 0; i < 64; ++i) {
			Pixels[i] = static_cast<unsigned char>(i);
		}
	}
};
static_assert(offsetof(Shape, Head) == 0);

// One row a call of whichever blitter entry was chosen.
struct Row
{
	int Entry;
	unsigned char * Dst;
	unsigned char * Src;
	int Length;
	int Alvl;
	bool Tinted;
	bool Move;
};
std::vector<Row> rows;

struct Spy final : Blitter
{
	int Entry = -1;
	void Note(void * dst, unsigned char * src, int len, int alvl, bool tinted, bool move)
	{
		rows.push_back(Row{Entry, static_cast<unsigned char *>(dst), src, len, alvl, tinted, move});
	}
	void Blit_Copy(void * dst, unsigned char * src, int len, int, unsigned short *, unsigned short *, int alvl,
		int) override
	{
		Note(dst, src, len, alvl, false, false);
	}
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int, unsigned short *, unsigned short *, int alvl,
		int, unsigned short) override
	{
		Note(dst, src, len, alvl, true, false);
	}
	void Blit_Move(void * dst, unsigned char * src, int len, int, unsigned short *, unsigned short *, int alvl) override
	{
		Note(dst, src, len, alvl, false, true);
	}
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int, unsigned short *, unsigned short *, int alvl,
		unsigned short) override
	{
		Note(dst, src, len, alvl, true, true);
	}
};

// A palette whose every plain blitter entry is a spy telling its index.
struct Palette
{
	Palette() : Convert(BytePalette{}, BytePalette{}, &Screen, 1, true)
	{
		int i = 0;
		for (Blitter *& entry : Convert.Blitters) {
			Spies[i].Entry = i;
			entry = &Spies[i];
			++i;
		}
		for (RLEBlitter *& entry : Convert.RLEBlitters) {
			entry = nullptr;
		}
	}
	~Palette()
	{
		for (Blitter *& entry : Convert.Blitters) {
			entry = nullptr;
		}
	}
	BSurface Screen{1, 1, 1, nullptr};
	Spy Spies[sizeof(ConvertClass::Blitters) / sizeof(Blitter *)];
	ConvertClass Convert;
};

unsigned char * const Sentinel = reinterpret_cast<unsigned char *>(0x5151);

// VERIFIES 0x7B8C60
void TestAllocateBuffers()
{
	Shape shape;
	{
		WWMouseClass mouse;
		Picture * const kept = new Picture("44", 1, 1);
		mouse.SavedBackground = kept;
		events.clear();
		Check("allocate: no image, false", !mouse.AllocateBuffers());
		Check("allocate: no image, nothing asked or freed", events.empty() && mouse.SavedBackground == kept);
		mouse.SavedBackground = nullptr;
		delete kept;
	}
	{
		// +0x44 wide enough but short: asked both, deleted. +0x58 exactly
		// the image's size: kept. +0x6C narrow: deleted, its height never
		// asked. Then two new pictures, the draw surface asked once each.
		WWMouseClass mouse;
		Picture screen("S", 640, 480, 2);
		mouse.Image = &shape.Head;
		mouse.DrawSurface = &screen;
		Picture * const p44 = new Picture("44", 13, 9);
		Picture * const p58 = new Picture("58", 12, 10);
		Picture * const p6C = new Picture("6C", 11, 50);
		mouse.SavedBackground = p44;
		mouse.Buffer58 = p58;
		mouse.Buffer6C = p6C;
		events.clear();
		bool const answer = mouse.AllocateBuffers();
		std::vector<std::string> const expected{"W44", "H44", "D44", "W58", "H58", "W6C", "D6C", "BS", "BS"};
		Check("allocate: the questions and deletions in order", events == expected);
		Check("allocate: all three there, true", answer);
		Check("allocate: +0x58 kept", mouse.Buffer58 == p58);
		auto const * const made44 = dynamic_cast<BSurface const *>(mouse.SavedBackground);
		auto const * const made6C = dynamic_cast<BSurface const *>(mouse.Buffer6C);
		Check("allocate: +0x44 and +0x6C new BSurfaces", made44 != nullptr && made6C != nullptr);
		if (made44 != nullptr && made6C != nullptr) {
			Check("allocate: the image's size, two bytes a pixel", made44->Width == 12 && made44->Height == 10
				&& made44->BytesPerPixel == 2 && made6C->Width == 12 && made6C->Height == 10
				&& made6C->BytesPerPixel == 2);
			Check("allocate: their own blocks of 12 * 10 * 2", made44->Buffer.Block != nullptr
				&& made44->Buffer.Size == 240 && made44->Buffer.IsAllocated && made6C->Buffer.Block != nullptr
				&& made6C->Buffer.Size == 240 && made6C->Buffer.IsAllocated);
		}
		// A second call: everything fits, nothing made.
		events.clear();
		Check("allocate again: true", mouse.AllocateBuffers());
		Check("allocate again: only the kept one's questions logged", events == std::vector<std::string>{"W58", "H58"});
		delete mouse.SavedBackground;
		delete mouse.Buffer58;
		delete mouse.Buffer6C;
		mouse.SavedBackground = nullptr;
		mouse.Buffer58 = nullptr;
		mouse.Buffer6C = nullptr;
		mouse.DrawSurface = nullptr;
		mouse.Image = nullptr;
	}
	{
		// No draw surface: the small ones go and none is made; false.
		WWMouseClass mouse;
		mouse.Image = &shape.Head;
		Picture * const p58 = new Picture("58", 12, 9);
		Picture * const p6C = new Picture("6C", 40, 40);
		mouse.Buffer58 = p58;
		mouse.Buffer6C = p6C;
		events.clear();
		Check("allocate without a surface: false", !mouse.AllocateBuffers());
		Check("allocate without a surface: the short one deleted", events
			== std::vector<std::string>{"W58", "H58", "D58", "W6C", "H6C"});
		Check("allocate without a surface: none made", mouse.SavedBackground == nullptr && mouse.Buffer58 == nullptr
			&& mouse.Buffer6C == p6C);
		mouse.Buffer6C = nullptr;
		delete p6C;
		mouse.Image = nullptr;
	}
}

// VERIFIES 0x7B93F0
void TestDrawCursorOn()
{
	Shape shape;
	static Palette palette;
	ConvertClass * const savedPalette = WWMouseClass::MousePalette;
	BSurface screen(64, 48, 1, nullptr);
	BSurface other(64, 48, 1, nullptr);
	unsigned char * const screenBase = static_cast<unsigned char *>(screen.Buffer.Block);
	unsigned char * const otherBase = static_cast<unsigned char *>(other.Buffer.Block);
	WWMouseClass mouse;
	mouse.Image = &shape.Head;
	mouse.ImageFrameIndex = 1;
	mouse.DrawSurface = &screen;
	mouse.ConfiningRect = RectangleStruct{10, 5, 40, 30};
	mouse.SavedRect = RectangleStruct{3, 4, 5, 4};

	// The three guards.
	WWMouseClass::MousePalette = nullptr;
	rows.clear();
	mouse.DrawCursorOn(&screen, 2, 1);
	Check("draw: no palette, nothing", rows.empty());
	WWMouseClass::MousePalette = &palette.Convert;
	palette.Convert.CurrentZRemap = Sentinel;
	mouse.DrawCursorOn(nullptr, 2, 1);
	Check("draw: no surface, nothing (the remap untouched)", rows.empty() && palette.Convert.CurrentZRemap == Sentinel);
	mouse.Image = nullptr;
	mouse.DrawCursorOn(&screen, 2, 1);
	Check("draw: no image, nothing", rows.empty() && palette.Convert.CurrentZRemap == Sentinel);
	mouse.Image = &shape.Head;

	// On the draw surface: clipped by ConfiningRect, so the rows land at
	// (10 + 3 + 2, 5 + 4 + 1) = (15, 10); 5 x 4 from SavedRect, the
	// source pitch 5 (not the frame's 7).
	Blitter * const noFlags = palette.Convert.SelectPlainBlitter(BlitterFlags::None);
	int const noFlagsEntry = static_cast<Spy *>(noFlags)->Entry;
	rows.clear();
	mouse.DrawCursorOn(&screen, 2, 1);
	Check("draw: no remap given", palette.Convert.CurrentZRemap == nullptr);
	bool rowsOk = rows.size() == 4;
	for (int r = 0; rowsOk && r < 4; ++r) {
		Row const & row = rows[static_cast<std::size_t>(r)];
		rowsOk = row.Entry == noFlagsEntry && row.Dst == screenBase + (10 + r) * 64 + 15
			&& row.Src == shape.Pixels + 5 * r && row.Length == 5 && row.Alvl == 1000 && !row.Tinted && !row.Move;
	}
	Check("draw: four rows of five through the no-flags blitter, brightness 1000", rowsOk);

	// Another surface: clipped by its own rectangle, so at (3 + 7, 4 - 2).
	rows.clear();
	mouse.DrawCursorOn(&other, 7, -2);
	rowsOk = rows.size() == 4;
	for (int r = 0; rowsOk && r < 4; ++r) {
		Row const & row = rows[static_cast<std::size_t>(r)];
		rowsOk = row.Dst == otherBase + (2 + r) * 64 + 10 && row.Src == shape.Pixels + 5 * r && row.Length == 5;
	}
	Check("draw: another surface, its whole rectangle as the clip", rowsOk);

	// A bigger kept rectangle: 8 x 2 from the same pixels, pitch 8.
	mouse.SavedRect = RectangleStruct{0, 0, 8, 2};
	rows.clear();
	mouse.DrawCursorOn(&screen, 0, 0);
	Check("draw: the size and pitch from SavedRect", rows.size() == 2 && rows[0].Dst == screenBase + 5 * 64 + 10
		&& rows[0].Length == 8 && rows[1].Src == shape.Pixels + 8 && rows[1].Dst == screenBase + 6 * 64 + 10);

	mouse.Image = nullptr;
	mouse.DrawSurface = nullptr;
	WWMouseClass::MousePalette = savedPalette;
}

// VERIFIES 0x7B9A60
void TestCaptureMouse()
{
	Shape shape;
	static Palette palette;
	ConvertClass * const savedPalette = WWMouseClass::MousePalette;
	WWMouseClass::MousePalette = &palette.Convert;
	Picture screen("S", 640, 480, 1);
	Picture background("44", 640, 480);
	Picture kept58("58", 640, 480);
	Picture kept6C("6C", 640, 480);
	WWMouseClass mouse;
	mouse.Image = &shape.Head;
	mouse.ImageFrameIndex = 1;
	mouse.XY2 = Point2D{3, 4};
	mouse.Unknown_14 = Point2D{100, 50};
	mouse.ConfiningRect = RectangleStruct{40, 30, 300, 200};
	mouse.DrawSurface = &screen;
	mouse.SavedBackground = &background;
	mouse.Buffer58 = &kept58;
	mouse.Buffer6C = &kept6C;

	// Captured already: nothing.
	mouse.Captured = true;
	int locks = Platform::Mouse_LocksTaken;
	int const display = Platform::Mouse_CursorDisplayCount;
	palette.Convert.CurrentZRemap = Sentinel;
	mouse.CaptureMouse();
	Check("capture: already captured, nothing", Platform::Mouse_LocksTaken == locks
		&& Platform::Mouse_CursorDisplayCount == display && background.Copies == 0
		&& palette.Convert.CurrentZRemap == Sentinel);

	// Hidden (RefCount below 0): captured, the system cursor hidden, the
	// picture not put on; one lock.
	mouse.Captured = false;
	mouse.RefCount = -1;
	locks = Platform::Mouse_LocksTaken;
	mouse.CaptureMouse();
	Check("capture hidden: captured", mouse.Captured);
	Check("capture hidden: one lock, released", Platform::Mouse_LocksTaken == locks + 1
		&& Platform::Mouse_LockDepth == 0);
	Check("capture hidden: ShowCursor(FALSE) once", Platform::Mouse_CursorDisplayCount == display - 1);
	Check("capture hidden: nothing saved or drawn", background.Copies == 0
		&& palette.Convert.CurrentZRemap == Sentinel);
	Platform::Mouse_ShowCursor(true);

	// Shown: the frame bounds (2, 3, 7, 6) moved by (100 - 3, 50 - 4):
	// (99, 49); on the screen moved by (40, 30): (139, 79). Three locks:
	// its own, the put-on's, the bounds'.
	mouse.Captured = false;
	mouse.RefCount = 0;
	locks = Platform::Mouse_LocksTaken;
	mouse.CaptureMouse();
	Check("capture: captured", mouse.Captured);
	Check("capture: SavedRect", Is(mouse.SavedRect, 99, 49, 7, 6));
	Check("capture: the screen under it saved", background.Copies == 1 && Is(background.To, 0, 0, 7, 6)
		&& Is(background.From, 139, 79, 7, 6) && background.Source == &screen && !background.Flag1
		&& background.Flag2);
	Check("capture: saved under two locks, before the system cursor is hidden", background.LockDepthAtCopy == 2
		&& background.DisplayCountAtCopy == display);
	Check("capture: the frame drawn on the draw surface (no remap given)", palette.Convert.CurrentZRemap == nullptr);
	Check("capture: three locks, all released", Platform::Mouse_LocksTaken == locks + 3
		&& Platform::Mouse_LockDepth == 0);
	Check("capture: ShowCursor(FALSE) once", Platform::Mouse_CursorDisplayCount == display - 1);
	Check("capture: the kept pictures still the same", mouse.SavedBackground == &background
		&& mouse.Buffer58 == &kept58 && mouse.Buffer6C == &kept6C);
	Platform::Mouse_ShowCursor(true);

	// No image: AllocateBuffers answers false, so no bounds, no copy and
	// (DrawCursorOn still called) nothing drawn; two locks.
	mouse.Captured = false;
	mouse.Image = nullptr;
	palette.Convert.CurrentZRemap = Sentinel;
	locks = Platform::Mouse_LocksTaken;
	mouse.CaptureMouse();
	Check("capture without an image: two locks", Platform::Mouse_LocksTaken == locks + 2
		&& Platform::Mouse_LockDepth == 0);
	Check("capture without an image: AllocateBuffers false, no copy", background.Copies == 1
		&& palette.Convert.CurrentZRemap == Sentinel && mouse.Captured);
	Platform::Mouse_ShowCursor(true);

	mouse.DrawSurface = nullptr;
	mouse.SavedBackground = nullptr;
	mouse.Buffer58 = nullptr;
	mouse.Buffer6C = nullptr;
	WWMouseClass::MousePalette = savedPalette;
}

// VERIFIES 0x7BA2C0
void TestLockMutex()
{
	WWMouseClass mouse;
	int const locks = Platform::Mouse_LocksTaken;
	int const depth = Platform::Mouse_LockDepth;
	mouse.LockMutex();
	Check("lock: one wait on the mutex, held", Platform::Mouse_LocksTaken == locks + 1
		&& Platform::Mouse_LockDepth == depth + 1);
	mouse.LockMutex();
	Check("lock: nested", Platform::Mouse_LocksTaken == locks + 2 && Platform::Mouse_LockDepth == depth + 2);
	Platform::Mouse_Unlock();
	Platform::Mouse_Unlock();
	Check("lock: released by the caller", Platform::Mouse_LockDepth == depth);
}

} // namespace

int main()
{
	TestAllocateBuffers();
	TestDrawCursorOn();
	TestCaptureMouse();
	TestLockMutex();
	if (failures == 0) {
		std::printf("w27b23 wwmouse: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
