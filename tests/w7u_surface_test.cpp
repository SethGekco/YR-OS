// VERIFIES 0x7BB050 (XSurface::FillRectEx(RectangleStruct const &, RectangleStruct const &, unsigned))
// VERIFIES 0x7BB020 (XSurface::FillRect(RectangleStruct const &, unsigned))
// VERIFIES 0x7BBAB0 (XSurface::Fill(unsigned))
// VERIFIES 0x7BAF90 (XSurface::PutPixelClip(Point2D const &, unsigned short, RectangleStruct const &))
// VERIFIES 0x7BAF10 (XSurface::GetPixelClip(Point2D const &, RectangleStruct const &))
// VERIFIES 0x7BC970 (ZBuffer::ZBuffer(RectangleStruct))
// VERIFIES 0x7BCA50 (ZBuffer::BlitTo(Surface*, int, int, int, int))
//
// Expected values by hand, read off the pseudocode and the disassembly:
// which pixels each fill covers (drawn below as rows of '#' and '.'), the
// words the paired stores of FillRectEx leave for a colour above 0xFFFF
// (colour << 16 | colour: 0x00011234 gives the dword 0x12351234, low word
// first), and the order BlitTo reads the ring in.
#include "graphics/surface.h"
#include "graphics/zbuffer.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A surface over the test's own bytes: any bytes per pixel, any pitch, and
// a first pixel at any offset into dword-aligned storage (so the three
// 16-bit loops of FillRectEx, picked by the address, can each be reached).
class MemorySurface : public XSurface
{
public:
	MemorySurface(int width, int height, int bytesPerPixel, int pitch, int offset)
		: XSurface(width, height), Pitch(pitch), Offset(offset)
	{
		BytesPerPixel = bytesPerPixel;
		std::memset(Storage, 0, sizeof Storage);
	}

	void * Lock(int x, int y) override
	{
		++LockLevel;
		return Storage + Offset + Pitch * y + BytesPerPixel * x;
	}
	int GetBytesPerPixel() const override { return BytesPerPixel; }
	int GetPitch() const override { return Pitch; }

	unsigned short Word(int x, int y) const
	{
		unsigned short value;
		std::memcpy(&value, Storage + Offset + Pitch * y + 2 * x, sizeof value);
		return value;
	}
	unsigned char Byte(int x, int y) const { return Storage[Offset + Pitch * y + x]; }

	alignas(4) unsigned char Storage[256];
	int Pitch;
	int Offset;
};

// A BSurface that records what reaches slot 4 instead of filling.
class CountingSurface : public BSurface
{
public:
	using BSurface::BSurface;

	bool FillRectEx(RectangleStruct const & clip, RectangleStruct const & rect, unsigned color) override
	{
		++Calls;
		LastClip = clip;
		LastRect = rect;
		LastColor = color;
		return Answer;
	}

	int Calls = 0;
	RectangleStruct LastClip{};
	RectangleStruct LastRect{};
	unsigned LastColor = 0;
	bool Answer = true;
};

void Clear(BSurface & surface)
{
	std::memset(surface.Buffer.Block, 0, static_cast<unsigned>(surface.Buffer.Size));
}

unsigned short Word(BSurface const & surface, int x, int y)
{
	unsigned short value;
	std::memcpy(&value, static_cast<char const *>(surface.Buffer.Block) + (y * surface.Width + x) * 2, sizeof value);
	return value;
}

// Whether the surface holds `color` exactly where `rows` has a '#', and 0
// everywhere else.
bool Shows(BSurface const & surface, char const * const * rows, unsigned short color)
{
	for (int y = 0; y < surface.Height; ++y) {
		for (int x = 0; x < surface.Width; ++x) {
			unsigned short const expected = rows[y][x] == '#' ? color : static_cast<unsigned short>(0);
			if (Word(surface, x, y) != expected) {
				std::printf("  pixel (%d, %d) is %04X, expected %04X\n", x, y, Word(surface, x, y), expected);
				return false;
			}
		}
	}
	return true;
}

bool Same(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

void TestFillRectEx()
{
	BSurface surface(8, 4);
	RectangleStruct const whole{0, 0, 8, 4};
	// The loops are picked by the address of the first pixel; the checks
	// below name the loop they mean to reach, which holds when the buffer
	// starts on a dword boundary (every allocator's does).
	Check("the surface's buffer is dword-aligned", (reinterpret_cast<std::uintptr_t>(surface.Buffer.Block) & 3) == 0);

	// A rectangle inside the clip, from an odd column: one word, one pair.
	Clear(surface);
	Check("inner rectangle: filled", surface.FillRectEx(whole, RectangleStruct{1, 1, 3, 2}, 0x1234));
	{
		char const * const rows[] = {
			"........",
			".###....",
			".###....",
			"........",
		};
		Check("inner rectangle: pixels", Shows(surface, rows, 0x1234));
	}
	Check("inner rectangle: the lock is given back", surface.LockLevel == 0);

	// The rectangle is relative to the clip's corner.
	Clear(surface);
	Check("relative rectangle: filled", surface.FillRectEx(RectangleStruct{2, 1, 6, 3}, RectangleStruct{1, 1, 2, 1}, 0x00AA));
	{
		char const * const rows[] = {
			"........",
			"........",
			"...##...",
			"........",
		};
		Check("relative rectangle: pixels", Shows(surface, rows, 0x00AA));
	}

	// A rectangle larger than the clip is cut to it (even column: pairs).
	Clear(surface);
	Check("cut to the clip: filled", surface.FillRectEx(RectangleStruct{2, 1, 4, 2}, RectangleStruct{-1, -1, 10, 10}, 0x0F0F));
	{
		char const * const rows[] = {
			"........",
			"..####..",
			"..####..",
			"........",
		};
		Check("cut to the clip: pixels", Shows(surface, rows, 0x0F0F));
	}

	// A clip larger than the surface is cut to the surface.
	Clear(surface);
	Check("cut to the surface: filled",
		surface.FillRectEx(RectangleStruct{-4, -4, 100, 100}, RectangleStruct{10, 6, 50, 50}, 0x0101));
	{
		// The rectangle starts at (-4 + 10, -4 + 6) = (6, 2).
		char const * const rows[] = {
			"........",
			"........",
			"......##",
			"......##",
		};
		Check("cut to the surface: pixels", Shows(surface, rows, 0x0101));
	}

	// One pixel wide at an odd column (the loop of single words), and an
	// odd width from an even column (pairs and a last word).
	Clear(surface);
	Check("single column: filled", surface.FillRectEx(whole, RectangleStruct{5, 0, 1, 4}, 0x4321));
	{
		char const * const rows[] = {
			".....#..",
			".....#..",
			".....#..",
			".....#..",
		};
		Check("single column: pixels", Shows(surface, rows, 0x4321));
	}
	Clear(surface);
	Check("odd width: filled", surface.FillRectEx(whole, RectangleStruct{0, 3, 5, 1}, 0x4321));
	{
		char const * const rows[] = {
			"........",
			"........",
			"........",
			"#####...",
		};
		Check("odd width: pixels", Shows(surface, rows, 0x4321));
	}
	// Two pixels from an odd column: a word, no pair, a word.
	Clear(surface);
	Check("two from an odd column: filled", surface.FillRectEx(whole, RectangleStruct{3, 0, 2, 1}, 0x0BB0));
	{
		char const * const rows[] = {
			"...##...",
			"........",
			"........",
			"........",
		};
		Check("two from an odd column: pixels", Shows(surface, rows, 0x0BB0));
	}

	// Nothing to fill: an empty rectangle, a clip off the surface, a
	// rectangle outside its clip. No lock is taken.
	Clear(surface);
	char const * const blank[] = {"........", "........", "........", "........"};
	Check("empty: zero width", !surface.FillRectEx(whole, RectangleStruct{1, 1, 0, 2}, 0xFFFF));
	Check("empty: negative height", !surface.FillRectEx(whole, RectangleStruct{1, 1, 2, -1}, 0xFFFF));
	Check("empty: clip off the surface", !surface.FillRectEx(RectangleStruct{8, 0, 4, 4}, RectangleStruct{0, 0, 2, 2}, 0xFFFF));
	Check("empty: rectangle right of its clip", !surface.FillRectEx(RectangleStruct{0, 0, 4, 4}, RectangleStruct{4, 0, 2, 2}, 0xFFFF));
	Check("empty: nothing written, no lock", Shows(surface, blank, 0xFFFF) && surface.LockLevel == 0);

	// Quirk: a colour above 0xFFFF. The paired stores write the dword
	// 0x00011234 << 16 | 0x00011234 = 0x12351234, so the second pixel of
	// each pair gets 0x1235; the single words get 0x1234.
	Clear(surface);
	Check("wide colour from an even column: filled", surface.FillRectEx(whole, RectangleStruct{0, 0, 5, 1}, 0x00011234));
	Check("wide colour from an even column: pairs then a word", Word(surface, 0, 0) == 0x1234 && Word(surface, 1, 0) == 0x1235
		&& Word(surface, 2, 0) == 0x1234 && Word(surface, 3, 0) == 0x1235 && Word(surface, 4, 0) == 0x1234
		&& Word(surface, 5, 0) == 0);
	Check("wide colour from an odd column: filled", surface.FillRectEx(whole, RectangleStruct{1, 2, 4, 1}, 0x00011234));
	Check("wide colour from an odd column: word, pair, word", Word(surface, 0, 2) == 0 && Word(surface, 1, 2) == 0x1234
		&& Word(surface, 2, 2) == 0x1234 && Word(surface, 3, 2) == 0x1235 && Word(surface, 4, 2) == 0x1234
		&& Word(surface, 5, 2) == 0);

	// A first pixel at an odd address: the third loop stores the 16-bit
	// colour for every pixel, so a wide colour does not bleed there. The
	// rows advance by the pitch (20 bytes here, 8 pixels of 2 used).
	MemorySurface odd(8, 4, 2, 20, 1);
	Check("odd address: filled", odd.FillRectEx(whole, RectangleStruct{1, 1, 5, 2}, 0x00011234));
	bool oddRight = true;
	for (int y = 0; y < 4; ++y) {
		for (int x = 0; x < 8; ++x) {
			bool const inside = x >= 1 && x <= 5 && y >= 1 && y <= 2;
			oddRight = oddRight && odd.Word(x, y) == (inside ? 0x1234 : 0);
		}
	}
	Check("odd address: every pixel the 16-bit colour", oddRight);
	Check("odd address: the lock is given back", odd.LockLevel == 0);

	// One byte per pixel: the low byte of the colour, `width` bytes a row.
	MemorySurface bytes(8, 4, 1, 10, 0);
	Check("bytes: filled", bytes.FillRectEx(whole, RectangleStruct{2, 1, 5, 2}, 0x1AB));
	bool bytesRight = true;
	for (int y = 0; y < 4; ++y) {
		for (int x = 0; x < 10; ++x) {
			bool const inside = x >= 2 && x <= 6 && y >= 1 && y <= 2;
			bytesRight = bytesRight && bytes.Byte(x, y) == (inside ? 0xAB : 0);
		}
	}
	Check("bytes: the low byte, inside the rectangle only", bytesRight);
	Check("bytes: the lock is given back", bytes.LockLevel == 0);

	// A surface without pixels (XSurface's own Lock answers null): false,
	// and, quirk, the lock that failed is not given back.
	XSurface plain(8, 4);
	Check("no pixels: false", !plain.FillRectEx(whole, RectangleStruct{0, 0, 2, 2}, 1));
	Check("no pixels: the failed lock stays counted", plain.LockLevel == 1);
}

void TestFillRect()
{
	BSurface surface(8, 4);
	Clear(surface);
	Check("FillRect: filled", surface.FillRect(RectangleStruct{2, 1, 3, 2}, 0x0F0F));
	{
		char const * const rows[] = {
			"........",
			"..###...",
			"..###...",
			"........",
		};
		Check("FillRect: pixels", Shows(surface, rows, 0x0F0F));
	}
	Clear(surface);
	Check("FillRect past the far corner: filled", surface.FillRect(RectangleStruct{6, 3, 10, 10}, 0x0F0F));
	{
		char const * const rows[] = {
			"........",
			"........",
			"........",
			"......##",
		};
		Check("FillRect past the far corner: cut to the surface", Shows(surface, rows, 0x0F0F));
	}
	// Quirk: the rectangle handed to FillRectEx is the whole surface moved
	// to the given corner, so from (-2, -1) the fill ends at column
	// -2 + 8 = 6 and row -1 + 4 = 3, although the rectangle asked for
	// reaches column 7.
	Clear(surface);
	Check("FillRect from outside: filled", surface.FillRect(RectangleStruct{-2, -1, 10, 3}, 0x0F0F));
	{
		char const * const rows[] = {
			"######..",
			"######..",
			"........",
			"........",
		};
		Check("FillRect from outside: two columns short", Shows(surface, rows, 0x0F0F));
	}
	Clear(surface);
	Check("FillRect off the surface", !surface.FillRect(RectangleStruct{8, 0, 2, 2}, 0x0F0F)
		&& !surface.FillRect(RectangleStruct{0, 0, 0, 4}, 0x0F0F));

	// A surface without a size has nothing to fill (the surface's own
	// rectangle is the one checked for being empty).
	BSurface empty(0, 0);
	Check("FillRect on an empty surface", !empty.FillRect(RectangleStruct{0, 0, 4, 4}, 1));

	// FillRect calls XSurface's FillRectEx directly, not through slot 4.
	CountingSurface counting(8, 4);
	Clear(counting);
	Check("FillRect bypasses slot 4", counting.FillRect(RectangleStruct{0, 0, 2, 1}, 0x0777) && counting.Calls == 0
		&& Word(counting, 0, 0) == 0x0777 && Word(counting, 1, 0) == 0x0777 && Word(counting, 2, 0) == 0);
}

void TestFill()
{
	BSurface surface(8, 4);
	Clear(surface);
	Check("Fill: filled", surface.Fill(0x7777));
	{
		char const * const rows[] = {"########", "########", "########", "########"};
		Check("Fill: every pixel", Shows(surface, rows, 0x7777));
	}
	Check("Fill: the lock is given back", surface.LockLevel == 0);

	// Through slot 4, with the surface's rectangle as clip and rectangle.
	CountingSurface counting(8, 4);
	Check("Fill goes through slot 4", counting.Fill(0x00C0FFEE) && counting.Calls == 1 && Same(counting.LastClip, 0, 0, 8, 4)
		&& Same(counting.LastRect, 0, 0, 8, 4) && counting.LastColor == 0x00C0FFEE);
	counting.Answer = false;
	Check("Fill answers what slot 4 does", !counting.Fill(1) && counting.Calls == 2);

	XSurface plain(8, 4);
	Check("Fill without pixels", !plain.Fill(1) && plain.LockLevel == 1);
}

void TestPixels()
{
	BSurface surface(8, 4);
	Clear(surface);
	RectangleStruct const whole{0, 0, 8, 4};
	Check("put: inside", surface.PutPixelClip(Point2D(3, 2), 0xBEEF, whole));
	{
		char const * const rows[] = {
			"........",
			"........",
			"...#....",
			"........",
		};
		Check("put: that pixel only", Shows(surface, rows, 0xBEEF));
	}
	Check("put: the lock is given back", surface.LockLevel == 0);
	Check("get: inside", surface.GetPixelClip(Point2D(3, 2), whole) == 0xBEEF && surface.GetPixelClip(Point2D(2, 2), whole) == 0);
	Check("get: the lock is given back", surface.LockLevel == 0);

	// The clip's edges: the left and top ones are inside, the right and
	// bottom ones (corner plus size) are not.
	RectangleStruct const clip{2, 1, 3, 2};
	Clear(surface);
	Check("put: clip corner", surface.PutPixelClip(Point2D(2, 1), 0x0011, clip) && Word(surface, 2, 1) == 0x0011);
	Check("put: last column and row", surface.PutPixelClip(Point2D(4, 2), 0x0022, clip) && Word(surface, 4, 2) == 0x0022);
	Check("put: left of the clip", !surface.PutPixelClip(Point2D(1, 1), 0x0033, clip) && Word(surface, 1, 1) == 0);
	Check("put: right of the clip", !surface.PutPixelClip(Point2D(5, 1), 0x0033, clip) && Word(surface, 5, 1) == 0);
	Check("put: above the clip", !surface.PutPixelClip(Point2D(3, 0), 0x0033, clip) && Word(surface, 3, 0) == 0);
	Check("put: below the clip", !surface.PutPixelClip(Point2D(3, 3), 0x0033, clip) && Word(surface, 3, 3) == 0);
	Check("put: no lock for a pixel outside", surface.LockLevel == 0);
	Check("get: clip corner and last", surface.GetPixelClip(Point2D(2, 1), clip) == 0x0011
		&& surface.GetPixelClip(Point2D(4, 2), clip) == 0x0022);
	// (4, 2) holds 0x0022; through a clip that ends before it the answer is 0.
	Check("get: outside the clip", surface.GetPixelClip(Point2D(4, 2), RectangleStruct{0, 0, 4, 4}) == 0
		&& surface.GetPixelClip(Point2D(4, 2), RectangleStruct{0, 0, 8, 2}) == 0
		&& surface.GetPixelClip(Point2D(4, 2), RectangleStruct{5, 0, 3, 4}) == 0
		&& surface.GetPixelClip(Point2D(4, 2), RectangleStruct{0, 3, 8, 1}) == 0);

	// One byte per pixel: the low byte is written and read; the neighbour
	// keeps its value.
	MemorySurface bytes(8, 4, 1, 8, 0);
	bytes.Storage[8 * 1 + 4] = 0x55;
	Check("bytes: put", bytes.PutPixelClip(Point2D(3, 1), 0xBEEF, whole) && bytes.Byte(3, 1) == 0xEF && bytes.Byte(4, 1) == 0x55
		&& bytes.Byte(2, 1) == 0);
	Check("bytes: get", bytes.GetPixelClip(Point2D(3, 1), whole) == 0x00EF && bytes.GetPixelClip(Point2D(4, 1), whole) == 0x0055);
	Check("bytes: locks given back", bytes.LockLevel == 0);

	// No pixels: nothing, and the failed locks stay counted (as in
	// FillRectEx).
	XSurface plain(8, 4);
	Check("no pixels: put", !plain.PutPixelClip(Point2D(1, 1), 1, whole) && plain.LockLevel == 1);
	Check("no pixels: get", plain.GetPixelClip(Point2D(1, 1), whole) == 0 && plain.LockLevel == 2);
}

void TestZBuffer()
{
	// The tests' own buffers still start all zero.
	ZBuffer zero{};
	Check("ZBuffer{}: all zero", zero.Surface == nullptr && zero.BufferHead == nullptr && zero.BufferTail == nullptr
		&& zero.BufferSize == 0 && zero.BufferOffset == 0 && zero.Unknown24 == 0 && zero.Width == 0 && zero.Height == 0
		&& Same(zero.Bounds, 0, 0, 0, 0));

	ZBuffer buffer(RectangleStruct{3, 5, 6, 4});
	Check("constructor: bounds and size", Same(buffer.Bounds, 3, 5, 6, 4) && buffer.Width == 6 && buffer.Height == 4
		&& buffer.BufferSize == 6 * 4 * 2);
	Check("constructor: ring start and the word at +0x24", buffer.BufferOffset == 0 && buffer.Unknown24 == 0x8000);
	Check("constructor: a surface of the view's size", buffer.Surface != nullptr && buffer.Surface->GetWidth() == 6
		&& buffer.Surface->GetHeight() == 4 && buffer.Surface->GetBytesPerPixel() == 2 && buffer.Surface->GetPitch() == 12);
	BSurface * const depth = static_cast<BSurface *>(buffer.Surface);
	Check("constructor: head and tail", buffer.BufferHead == depth->Buffer.Block
		&& buffer.BufferTail == static_cast<char *>(depth->Buffer.Block) + 48);
	Check("constructor: the lock is given back", depth->LockLevel == 0 && !depth->IsLocked());
	bool farthest = true;
	for (int y = 0; y < 4; ++y) {
		for (int x = 0; x < 6; ++x) {
			farthest = farthest && Word(*depth, x, y) == 0xFFFF;
		}
	}
	Check("constructor: every depth word 0xFFFF", farthest);
	Check("constructor: GetBuffer of the first and last pixel", buffer.GetBuffer(0, 0) == buffer.BufferHead
		&& buffer.GetBuffer(5, 3) == static_cast<char *>(buffer.BufferHead) + 46);
	buffer.ReleaseSurface();
}

void TestBlitTo()
{
	// A 4 by 3 view whose ring holds the words 100 to 111 in order.
	ZBuffer buffer(RectangleStruct{0, 0, 4, 3});
	unsigned short * const ring = static_cast<unsigned short *>(buffer.BufferHead);
	for (int i = 0; i < 12; ++i) {
		ring[i] = static_cast<unsigned short>(100 + i);
	}

	// The whole view to (1, 1) of a 6 by 5 target.
	BSurface target(6, 5);
	Clear(target);
	buffer.BlitTo(&target, 1, 1, 4, 3);
	bool whole = true;
	for (int y = 0; y < 5; ++y) {
		for (int x = 0; x < 6; ++x) {
			bool const inside = x >= 1 && x <= 4 && y >= 1 && y <= 3;
			int const expected = inside ? 100 + (y - 1) * 4 + (x - 1) : 0;
			whole = whole && Word(target, x, y) == expected;
		}
	}
	Check("blit: the view, row by row", whole);
	Check("blit: the lock is given back", target.LockLevel == 0);

	// A ring that starts 5 words in: read from there, wrapping at the tail.
	buffer.BufferOffset = 10;
	Clear(target);
	buffer.BlitTo(&target, 0, 0, 4, 3);
	int const wrapped[12] = {105, 106, 107, 108, 109, 110, 111, 100, 101, 102, 103, 104};
	bool wraps = true;
	for (int y = 0; y < 3; ++y) {
		for (int x = 0; x < 6; ++x) {
			int const expected = x < 4 ? wrapped[y * 4 + x] : 0;
			wraps = wraps && Word(target, x, y) == expected;
		}
	}
	Check("blit: wraps at the tail", wraps && Word(target, 0, 3) == 0 && Word(target, 0, 4) == 0);

	// Narrower than the view: the ring is read as one run, the rest of a
	// view row is not skipped.
	Clear(target);
	buffer.BlitTo(&target, 2, 1, 2, 3);
	Check("blit: a narrow copy reads on", Word(target, 2, 1) == 105 && Word(target, 3, 1) == 106 && Word(target, 2, 2) == 107
		&& Word(target, 3, 2) == 108 && Word(target, 2, 3) == 109 && Word(target, 3, 3) == 110 && Word(target, 4, 1) == 0
		&& Word(target, 1, 1) == 0 && Word(target, 2, 4) == 0 && Word(target, 2, 0) == 0);

	// Nothing to copy: no rows, no columns. The lock is still paired.
	Clear(target);
	buffer.BlitTo(&target, 0, 0, 4, 0);
	buffer.BlitTo(&target, 0, 0, 0, 3);
	buffer.BlitTo(&target, 0, 0, -1, 3);
	bool untouched = true;
	for (int y = 0; y < 5; ++y) {
		for (int x = 0; x < 6; ++x) {
			untouched = untouched && Word(target, x, y) == 0;
		}
	}
	Check("blit: nothing for no rows or columns", untouched && target.LockLevel == 0);

	// A target without pixels: locked and unlocked, nothing read.
	XSurface plain(6, 5);
	buffer.BlitTo(&plain, 0, 0, 4, 3);
	Check("blit: a target that cannot be locked", plain.LockLevel == 0);
	buffer.ReleaseSurface();
}

} // namespace

int main()
{
	TestFillRectEx();
	TestFillRect();
	TestFill();
	TestPixels();
	TestZBuffer();
	TestBlitTo();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
